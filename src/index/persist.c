#include "persist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char MAGIC[4] = { 'S', 'I', 'D', 'X' };

#define WRITE_VAL(f, v) (fwrite(&(v), sizeof(v), 1, (f)) == 1)
#define READ_VAL(f, v)  (fread(&(v), sizeof(v), 1, (f)) == 1)

static int write_str(FILE *f, const char *s) {
    size_t len = strlen(s);
    if (len > UINT32_MAX) return -2;
    uint32_t n = (uint32_t)len;
    if (!WRITE_VAL(f, n)) return -1;
    return (len == 0 || fwrite(s, 1, len, f) == len) ? 0 : -1;
}

static int read_str(FILE *f, char **out) {
    uint32_t len = 0;
    if (!READ_VAL(f, len) || len > 1048576u) return -3;
    char *buf = malloc((size_t)len + 1);
    if (!buf) return -2;
    if (len > 0 && fread(buf, 1, len, f) != len) { free(buf); return -3; }
    buf[len] = '\0';
    *out = buf;
    return 0;
}

int index_save(const char *path, const char *root,
               const FileEntry files[], const size_t doc_words[], size_t file_count,
               size_t total_words, const Index *index) {
    if (!path || !root || !index || (file_count > 0 && (!files || !doc_words))) return -1;

    FILE *f = fopen(path, "wb");
    if (!f) return -1;

    int rc = 0;
    uint64_t n_docs = file_count, n_words = total_words, n_terms = index->word_count;
    if (fwrite(MAGIC, 1, 4, f) != 4 || (rc = write_str(f, root)) ||
        !WRITE_VAL(f, n_docs) || !WRITE_VAL(f, n_words)) {
        if (!rc) rc = -1;
        goto done;
    }

    for (size_t i = 0; i < file_count; i++) {
        uint64_t dw = doc_words[i];
        if (!WRITE_VAL(f, files[i].hash) || !WRITE_VAL(f, dw) ||
            (rc = write_str(f, files[i].path))) {
            if (!rc) rc = -1;
            goto done;
        }
    }

    if (!WRITE_VAL(f, n_terms)) { rc = -1; goto done; }
    for (const Term *t = index->head; t; t = t->next) {
        if ((rc = write_str(f, t->word))) goto done;
        uint64_t n_post = 0;
        for (const Posting *p = t->head; p; p = p->next) n_post++;
        if (!WRITE_VAL(f, n_post)) { rc = -1; goto done; }
        for (const Posting *p = t->head; p; p = p->next) {
            uint64_t cnt = p->count;
            if (!WRITE_VAL(f, p->doc_id) || !WRITE_VAL(f, cnt)) { rc = -1; goto done; }
        }
    }

done:
    if (fclose(f) != 0 && !rc) rc = -1;
    return rc;
}

int index_load(const char *path, char **root,
               FileEntry *files[], size_t *doc_words[], size_t *file_count,
               size_t *total_words, Index *index) {
    if (!path || !root || !files || !doc_words || !file_count || !total_words || !index) return -1;

    FILE *f = fopen(path, "rb");
    if (!f) return -1;

    char magic[4], *new_root = NULL;
    FileEntry *new_files = NULL;
    size_t *new_words = NULL, loaded = 0;
    uint64_t n_docs = 0, n_words = 0, n_terms = 0;
    Index new_index = {0};
    int rc = -3;

    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, MAGIC, 4) != 0) goto fail;
    if ((rc = read_str(f, &new_root))) goto fail;
    if (!READ_VAL(f, n_docs) || !READ_VAL(f, n_words)) { rc = -3; goto fail; }
    if (n_docs > SIZE_MAX / sizeof(FileEntry)) { rc = -3; goto fail; }

    if (n_docs > 0) {
        new_files = calloc((size_t)n_docs, sizeof(FileEntry));
        new_words = calloc((size_t)n_docs, sizeof(size_t));
        if (!new_files || !new_words) { rc = -2; goto fail; }

        for (size_t i = 0; i < (size_t)n_docs; i++) {
            uint64_t dw = 0;
            if (!READ_VAL(f, new_files[i].hash) || !READ_VAL(f, dw)) { rc = -3; goto fail; }
            if ((rc = read_str(f, &new_files[i].path))) goto fail;
            new_words[i] = (size_t)dw;
            loaded = i + 1;
        }
    }

    if (!READ_VAL(f, n_terms)) { rc = -3; goto fail; }
    for (uint64_t i = 0; i < n_terms; i++) {
        char *word = NULL;
        uint64_t n_post = 0;
        if ((rc = read_str(f, &word))) goto fail;
        if (!READ_VAL(f, n_post)) { free(word); rc = -3; goto fail; }
        for (uint64_t j = 0; j < n_post; j++) {
            uint64_t doc_id = 0, cnt = 0;
            if (!READ_VAL(f, doc_id) || !READ_VAL(f, cnt)) { free(word); rc = -3; goto fail; }
            int err = index_add_posting(&new_index, word, doc_id, (size_t)cnt);
            if (err) { free(word); rc = (err == -2) ? -2 : -3; goto fail; }
        }
        free(word);
    }

    fclose(f);
    *root = new_root;
    *files = new_files;
    *doc_words = new_words;
    *file_count = (size_t)n_docs;
    *total_words = (size_t)n_words;
    *index = new_index;
    return 0;

fail:
    fclose(f);
    free(new_root);
    free_entries(new_files, loaded);
    free(new_words);
    free_index(&new_index);
    return rc;
}
