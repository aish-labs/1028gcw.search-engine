#include "engine.h"
#include "index/persist.h"
#include "index/tokenizer.h"
#include "ranking/sort.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static char *copy_string(const char *s)
{
    size_t len = strlen(s);
    char *copy = malloc(len + 1);
    if (copy != NULL) {
        memcpy(copy, s, len + 1);
    }
    return copy;
}

static int is_txt_file(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (dot == NULL || strlen(dot) != 4) {
        return 0;
    }
    return tolower((unsigned char)dot[1]) == 't' &&
           tolower((unsigned char)dot[2]) == 'x' &&
           tolower((unsigned char)dot[3]) == 't';
}

static int cmp_file_path(const void *a, const void *b)
{
    const FileEntry *fa = a;
    const FileEntry *fb = b;
    return strcmp(fa->path, fb->path);
}

static int files_match(const FileEntry a[], size_t na, const FileEntry b[], size_t nb)
{
    if (na != nb) {
        return 0;
    }
    for (size_t i = 0; i < na; i++) {
        if (a[i].hash != b[i].hash || strcmp(a[i].path, b[i].path) != 0) {
            return 0;
        }
    }
    return 1;
}

static const FileEntry *find_file(const Engine *engine, uint64_t doc_id)
{
    for (size_t i = 0; i < engine->file_count; i++) {
        if (engine->files[i].hash == doc_id) {
            return &engine->files[i];
        }
    }
    return NULL;
}

void engine_init(Engine *engine)
{
    if (engine != NULL) {
        memset(engine, 0, sizeof *engine);
    }
}

void engine_free(Engine *engine)
{
    if (engine == NULL) {
        return;
    }
    free_index(&engine->index);
    free_entries(engine->files, engine->file_count);
    free(engine->doc_words);
    free(engine->root);
    memset(engine, 0, sizeof *engine);
}

int engine_load_collection(Engine *engine, const char *root)
{
    if (engine == NULL || root == NULL || root[0] == '\0') {
        return -1;
    }

    FileEntry *files = NULL;
    size_t raw = 0;
    int err = scan_dir(root, &files, &raw);
    if (err != 0) {
        return err == -1 ? -1 : -3;
    }

    size_t kept = 0;
    for (size_t i = 0; i < raw; i++) {
        if (is_txt_file(files[i].path)) {
            files[kept++] = files[i];
        } else {
            free(files[i].path);
        }
    }
    if (kept == 0) {
        free(files);
        return -2;
    }

    qsort(files, kept, sizeof(FileEntry), cmp_file_path);

    char *new_root = copy_string(root);
    if (new_root == NULL) {
        free_entries(files, kept);
        return -3;
    }

    engine_free(engine);
    engine->root = new_root;
    engine->files = files;
    engine->file_count = kept;

    /* Reuse persisted index if all file paths and hashes match. */
    char *c_root = NULL;
    FileEntry *c_files = NULL;
    size_t *c_words = NULL;
    size_t c_count = 0;
    size_t c_total = 0;
    Index c_index = {0};

    if (index_load(DEFAULT_INDEX_FILE, &c_root, &c_files, &c_words,
                   &c_count, &c_total, &c_index) == 0) {
        if (files_match(engine->files, engine->file_count, c_files, c_count)) {
            engine->doc_words = c_words;
            engine->total_words = c_total;
            engine->index = c_index;
            engine->index_built = 1;
            free(c_root);
            free_entries(c_files, c_count);
        } else {
            free(c_root);
            free_entries(c_files, c_count);
            free(c_words);
            free_index(&c_index);
        }
    }

    return 0;
}

int engine_build_index(Engine *engine, size_t *skipped)
{
    if (skipped != NULL) {
        *skipped = 0;
    }
    if (engine == NULL || engine->files == NULL || engine->file_count == 0) {
        return -1;
    }

    size_t *doc_words = calloc(engine->file_count, sizeof(size_t));
    if (doc_words == NULL) {
        return -2;
    }

    Index idx = {0};
    size_t total = 0;
    size_t skip = 0;

    for (size_t i = 0; i < engine->file_count; i++) {
        Tokens *tokens = NULL;
        int err = tokenize(engine->files[i].path, &tokens);
        if (err == -2) {
            free(doc_words);
            free_index(&idx);
            return -2;
        }
        if (err != 0) {
            skip++;
            continue;
        }

        doc_words[i] = tokens->total_words;
        total += tokens->total_words;

        for (size_t j = 0; j < tokens->total_words; j++) {
            if (index_add_term(&idx, tokens->words[j], engine->files[i].hash) != 0) {
                free_tokens(tokens);
                free(doc_words);
                free_index(&idx);
                return -2;
            }
        }
        free_tokens(tokens);
    }

    free_index(&engine->index);
    free(engine->doc_words);
    engine->index = idx;
    engine->doc_words = doc_words;
    engine->total_words = total;
    engine->index_built = 1;
    if (skipped != NULL) {
        *skipped = skip;
    }

    /* Best-effort cache write; search still works if directory is read-only. */
    index_save(DEFAULT_INDEX_FILE, engine->root != NULL ? engine->root : "",
               engine->files, engine->doc_words, engine->file_count,
               engine->total_words, &engine->index);
    return 0;
}

int engine_search(const Engine *engine, const char *query, size_t top_k,
                  SearchResult *out[], size_t *count)
{
    if (out == NULL || count == NULL) {
        return -1;
    }
    *out = NULL;
    *count = 0;

    if (engine == NULL || !engine->index_built || query == NULL || query[0] == '\0') {
        return -1;
    }

    Tokens *qtokens = NULL;
    int err = tokenize_text(query, &qtokens);
    if (err != 0) {
        return err == -2 ? -2 : -1;
    }
    if (qtokens->total_words == 0) {
        free_tokens(qtokens);
        return 0;
    }

    RankingEntry *ranked = NULL;
    size_t ranked_count = 0;
    err = search_terms(&engine->index, qtokens->words, qtokens->total_words,
                       &ranked, &ranked_count);
    free_tokens(qtokens);
    if (err != 0 || ranked_count == 0) {
        return err;
    }

    size_t limit = (top_k > 0 && top_k < ranked_count) ? top_k : ranked_count;
    SearchResult *res = malloc(limit * sizeof(SearchResult));
    if (res == NULL) {
        free_search_results(ranked);
        return -2;
    }

    size_t used = 0;
    for (size_t i = 0; i < ranked_count && used < limit; i++) {
        const FileEntry *f = find_file(engine, ranked[i].doc_id);
        if (f == NULL) {
            continue;
        }
        res[used].rank = used + 1;
        res[used].score = ranked[i].score;
        res[used].doc_id = ranked[i].doc_id;
        res[used].path = f->path;
        used++;
    }
    free_search_results(ranked);

    if (used == 0) {
        free(res);
        return 0;
    }

    *out = res;
    *count = used;
    return 0;
}

size_t engine_memory_bytes(const Engine *engine)
{
    if (engine == NULL) {
        return 0;
    }

    size_t bytes = sizeof(Engine);
    if (engine->root != NULL) {
        bytes += strlen(engine->root) + 1;
    }
    if (engine->files != NULL) {
        bytes += engine->file_count * sizeof(FileEntry);
        for (size_t i = 0; i < engine->file_count; i++) {
            if (engine->files[i].path != NULL) {
                bytes += strlen(engine->files[i].path) + 1;
            }
        }
    }
    if (engine->doc_words != NULL) {
        bytes += engine->file_count * sizeof(size_t);
    }
    for (const Term *t = engine->index.head; t != NULL; t = t->next) {
        bytes += sizeof(Term) + strlen(t->word) + 1;
        for (const Posting *p = t->head; p != NULL; p = p->next) {
            bytes += sizeof(Posting);
        }
    }
    return bytes;
}
