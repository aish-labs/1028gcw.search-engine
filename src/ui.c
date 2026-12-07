#include "ui.h"
#include "index/persist.h"
#include "report.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_BUF_SIZE 512
#define DEFAULT_TOP_K 10
#define MAX_TOP_K     1000
#define PREVIEW_LINES 40

typedef struct LastSearch {
    char *query;
    SearchResult *results;
    size_t count;
} LastSearch;

static void clear_last(LastSearch *last)
{
    free(last->query);
    free(last->results);
    memset(last, 0, sizeof *last);
}

static int read_line(char *buf, size_t size)
{
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0; /* EOF */
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[--len] = '\0';
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }

    while (len > 0 && (buf[len - 1] == '\r' || buf[len - 1] == ' ' || buf[len - 1] == '\t')) {
        buf[--len] = '\0';
    }
    return 1;
}

static int parse_size(const char *text, size_t min, size_t max, size_t *out)
{
    char *end = NULL;
    errno = 0;
    unsigned long long val = strtoull(text, &end, 10);

    if (end == text || text[0] == '-' || errno != 0 || val < min || val > max) {
        return 0;
    }
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    if (*end != '\0') {
        return 0;
    }

    *out = (size_t)val;
    return 1;
}

static void print_menu(void)
{
    printf("\n===== Menu =====\n");
    printf("1. Load collection\n");
    printf("2. Build index\n");
    printf("3. Show statistics\n");
    printf("4. Search\n");
    printf("5. View document\n");
    printf("6. Save results / report\n");
    printf("0. Exit\n");
    printf("Choice: ");
}

static void handle_load(Engine *engine, LastSearch *last)
{
    char line[LINE_BUF_SIZE];
    const char *fallback = engine->root != NULL ? engine->root : ".";

    printf("Collection folder [%s]: ", fallback);
    if (!read_line(line, sizeof line)) {
        return;
    }

    const char *target = line[0] != '\0' ? line : fallback;
    int err = engine_load_collection(engine, target);
    if (err == 0) {
        clear_last(last);
        printf("Loaded %zu .txt document(s) from %s.\n", engine->file_count, engine->root);
        if (engine->index_built) {
            printf("Loaded cached index from %s (%zu terms, %zu postings).\n",
                   DEFAULT_INDEX_FILE, engine->index.word_count, engine->index.posting_count);
        }
    } else if (err == -2) {
        printf("No .txt files in \"%s\".\n", target);
    } else {
        printf("Cannot open \"%s\".\n", target);
    }
}

static void handle_build(Engine *engine, LastSearch *last)
{
    if (engine->file_count == 0) {
        printf("Load a collection first.\n");
        return;
    }

    size_t skipped = 0;
    int err = engine_build_index(engine, &skipped);
    if (err == 0) {
        clear_last(last);
        printf("Index built: %zu unique term(s), %zu posting(s), %zu total word(s).\n",
               engine->index.word_count, engine->index.posting_count, engine->total_words);
        if (skipped > 0) {
            printf("Skipped %zu unreadable file(s).\n", skipped);
        }
    } else {
        printf("Build index failed (error %d).\n", err);
    }
}

static void handle_search(const Engine *engine, LastSearch *last)
{
    if (!engine->index_built) {
        printf("Build the index first.\n");
        return;
    }

    char query[LINE_BUF_SIZE];
    printf("Query: ");
    if (!read_line(query, sizeof query) || query[0] == '\0') {
        printf("Empty query.\n");
        return;
    }

    size_t top_k = DEFAULT_TOP_K;
    char line[64];
    printf("Top K (1-%d) [%d]: ", MAX_TOP_K, DEFAULT_TOP_K);
    if (read_line(line, sizeof line) && line[0] != '\0') {
        if (!parse_size(line, 1, MAX_TOP_K, &top_k)) {
            printf("Invalid number; using %d.\n", DEFAULT_TOP_K);
            top_k = DEFAULT_TOP_K;
        }
    }

    SearchResult *results = NULL;
    size_t count = 0;
    if (engine_search(engine, query, top_k, &results, &count) != 0) {
        printf("Search failed.\n");
        return;
    }

    report_print_results(results, count);
    if (count == 0) {
        printf("No document matched \"%s\".\n", query);
    }

    char *qcopy = malloc(strlen(query) + 1);
    if (qcopy != NULL) {
        strcpy(qcopy, query);
        clear_last(last);
        last->query = qcopy;
        last->results = results;
        last->count = count;
    } else {
        free(results);
    }
}

static void handle_view(const Engine *engine, const LastSearch *last)
{
    if (engine->file_count == 0) {
        printf("No collection loaded.\n");
        return;
    }

    const char *path = NULL;
    uint64_t doc_id = 0;
    char line[64];
    size_t pick = 0;

    if (last->count > 0) {
        printf("Result rank (1-%zu): ", last->count);
        if (!read_line(line, sizeof line) || !parse_size(line, 1, last->count, &pick)) {
            printf("Invalid rank.\n");
            return;
        }
        path = last->results[pick - 1].path;
        doc_id = last->results[pick - 1].doc_id;
    } else {
        printf("Document # (1-%zu): ", engine->file_count);
        if (!read_line(line, sizeof line) || !parse_size(line, 1, engine->file_count, &pick)) {
            printf("Invalid document number.\n");
            return;
        }
        path = engine->files[pick - 1].path;
        doc_id = engine->files[pick - 1].hash;
    }

    FILE *f = fopen(path, "r");
    if (f == NULL) {
        printf("Cannot open \"%s\".\n", path);
        return;
    }

    printf("\n--- %s (doc_id: %016" PRIx64 ") ---\n", path, doc_id);
    char buf[LINE_BUF_SIZE];
    size_t lines = 0;
    int any = 0;

    while (fgets(buf, sizeof buf, f) != NULL) {
        if (lines >= PREVIEW_LINES) {
            printf("\n... (truncated after %d lines)\n", PREVIEW_LINES);
            break;
        }
        fputs(buf, stdout);
        any = 1;
        if (buf[strlen(buf) - 1] == '\n') {
            lines++;
        }
    }

    if (!any) {
        printf("(empty document)\n");
    } else {
        printf("\n");
    }
    fclose(f);
}

static void handle_save_report(const Engine *engine, const LastSearch *last)
{
    if (engine->file_count == 0) {
        printf("Nothing loaded to report.\n");
        return;
    }

    if (report_write_txt(DEFAULT_REPORT_TXT, engine, last->query, last->results, last->count) == 0) {
        printf("Saved %s.\n", DEFAULT_REPORT_TXT);
    } else {
        printf("Failed to write %s.\n", DEFAULT_REPORT_TXT);
    }

    if (last->query != NULL) {
        if (report_write_csv(DEFAULT_REPORT_CSV, last->results, last->count) == 0) {
            printf("Saved %s.\n", DEFAULT_REPORT_CSV);
        } else {
            printf("Failed to write %s.\n", DEFAULT_REPORT_CSV);
        }
    }
}

void ui_run(Engine *engine)
{
    if (engine == NULL) {
        return;
    }

    LastSearch last = {0};

    for (;;) {
        char line[64];
        size_t choice = 0;

        print_menu();
        if (!read_line(line, sizeof line)) {
            printf("Bye.\n");
            break;
        }
        if (!parse_size(line, 0, 6, &choice)) {
            printf("Invalid input. Enter 0-6.\n");
            continue;
        }

        switch (choice) {
        case 1: handle_load(engine, &last); break;
        case 2: handle_build(engine, &last); break;
        case 3: report_print_stats(engine, 10); break;
        case 4: handle_search(engine, &last); break;
        case 5: handle_view(engine, &last); break;
        case 6: handle_save_report(engine, &last); break;
        case 0:
            printf("Bye.\n");
            clear_last(&last);
            return;
        }
    }

    clear_last(&last);
}
