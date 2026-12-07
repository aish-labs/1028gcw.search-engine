#include "report.h"

#include <inttypes.h>
#include <stdio.h>

static void print_table(FILE *out, const SearchResult results[], size_t count)
{
    fprintf(out, "\nRank  Score  Doc ID            Path\n");
    fprintf(out, "----  -----  ----------------  ----------------------------------------\n");
    if (count == 0) {
        fprintf(out, "(no results)\n");
        return;
    }
    for (size_t i = 0; i < count; i++) {
        fprintf(out, "%4zu  %5zu  %016" PRIx64 "  %s\n",
                results[i].rank, results[i].score, results[i].doc_id, results[i].path);
    }
}

void report_print_results(const SearchResult results[], size_t count)
{
    print_table(stdout, results, count);
}

void report_print_stats(const Engine *engine, size_t preview_limit)
{
    if (engine == NULL || engine->file_count == 0) {
        printf("No collection loaded.\n");
        return;
    }

    printf("\nCollection:      %s\n", engine->root != NULL ? engine->root : "(none)");
    printf("Documents:       %zu\n", engine->file_count);
    if (!engine->index_built) {
        printf("Index:           not built\n");
        return;
    }

    printf("Total words:     %zu\n", engine->total_words);
    printf("Unique terms:    %zu\n", engine->index.word_count);
    printf("Posting entries: %zu\n", engine->index.posting_count);
    printf("Avg words/doc:   %.1f\n", (double)engine->total_words / (double)engine->file_count);
    printf("Index memory:    %.2f KB\n", (double)engine_memory_bytes(engine) / 1024.0);

    size_t shown = engine->file_count;
    if (preview_limit > 0 && preview_limit < shown) {
        shown = preview_limit;
    }

    printf("\nDocuments (showing %zu of %zu):\n", shown, engine->file_count);
    printf("%-5s %-16s %8s  %s\n", "#", "Doc ID", "Words", "Path");
    for (size_t i = 0; i < shown; i++) {
        printf("%-5zu %016" PRIx64 " %8zu  %s\n",
               i + 1, engine->files[i].hash, engine->doc_words[i], engine->files[i].path);
    }
}

int report_write_txt(const char *path, const Engine *engine,
                     const char *query, const SearchResult results[], size_t count)
{
    if (path == NULL || engine == NULL) {
        return -1;
    }

    FILE *f = fopen(path, "w");
    if (f == NULL) {
        return -1;
    }

    fprintf(f, "COMP1028 Document Search Report\n");
    fprintf(f, "Collection:      %s\n", engine->root != NULL ? engine->root : "(none)");
    fprintf(f, "Documents:       %zu\n", engine->file_count);
    if (engine->index_built) {
        fprintf(f, "Total words:     %zu\n", engine->total_words);
        fprintf(f, "Unique terms:    %zu\n", engine->index.word_count);
        fprintf(f, "Posting entries: %zu\n", engine->index.posting_count);
    }
    if (query != NULL) {
        fprintf(f, "\nQuery: %s\n", query);
        print_table(f, results, count);
    }

    if (ferror(f) || fclose(f) != 0) {
        return -1;
    }
    return 0;
}

int report_write_csv(const char *path, const SearchResult results[], size_t count)
{
    if (path == NULL) {
        return -1;
    }

    FILE *f = fopen(path, "w");
    if (f == NULL) {
        return -1;
    }

    fprintf(f, "rank,score,doc_id,path\n");
    for (size_t i = 0; i < count; i++) {
        fprintf(f, "%zu,%zu,%016" PRIx64 ",\"",
                results[i].rank, results[i].score, results[i].doc_id);
        for (const char *p = results[i].path; *p != '\0'; p++) {
            if (*p == '"') {
                fputc('"', f);
            }
            fputc(*p, f);
        }
        fprintf(f, "\"\n");
    }

    if (ferror(f) || fclose(f) != 0) {
        return -1;
    }
    return 0;
}
