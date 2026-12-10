#include "bench.h"
#include "../src/index/tokenizer.h"
#include "../src/ranking/sort.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LINEAR_REPEAT_COUNT 3
#define INDEX_REPEAT_COUNT  1000
#define DEFAULT_TOP_K       10

static double get_time_ms(void) {
    struct timespec current_time;
    timespec_get(&current_time, TIME_UTC);
    return (double)current_time.tv_sec * 1000.0 + (double)current_time.tv_nsec / 1e6;
}

static int compare_ranking_entry(const void *first, const void *second) {
    const RankingEntry *entry_a = first;
    const RankingEntry *entry_b = second;
    if (entry_a->score != entry_b->score) {
        return entry_a->score < entry_b->score ? 1 : -1;
    }
    if (entry_a->doc_id != entry_b->doc_id) {
        return entry_a->doc_id < entry_b->doc_id ? -1 : 1;
    }
    return 0;
}

// read and tokenize every file one by one for each query
static int linear_search(const Engine *engine, const char *query) {
    Tokens *query_tokens = NULL;
    int error = tokenize_text(query, &query_tokens);
    if (error) return error;
    if (query_tokens->total_words == 0) {
        free_tokens(query_tokens);
        return 0;
    }

    RankingEntry *matched_files = malloc(engine->file_count * sizeof(RankingEntry));
    if (!matched_files) {
        free_tokens(query_tokens);
        return -2;
    }

    size_t matched_count = 0;
    for (size_t i = 0; i < engine->file_count; i++) {
        Tokens *doc_tokens = NULL;
        if (tokenize(engine->files[i].path, &doc_tokens) != 0) continue;

        size_t score = 0;
        for (size_t q = 0; q < query_tokens->total_words; q++) {
            int is_duplicate = 0;
            for (size_t k = 0; k < q; k++) {
                if (strcmp(query_tokens->words[k], query_tokens->words[q]) == 0) {
                    is_duplicate = 1;
                    break;
                }
            }
            if (is_duplicate) continue;

            for (size_t w = 0; w < doc_tokens->total_words; w++) {
                if (strcmp(doc_tokens->words[w], query_tokens->words[q]) == 0) {
                    score++;
                }
            }
        }
        free_tokens(doc_tokens);

        if (score > 0) {
            matched_files[matched_count].doc_id = engine->files[i].hash;
            matched_files[matched_count].score = score;
            matched_count++;
        }
    }
    free_tokens(query_tokens);

    if (matched_count > 1) {
        qsort(matched_files, matched_count, sizeof(RankingEntry), compare_ranking_entry);
    }
    free(matched_files);
    return 0;
}

static size_t pick_test_queries(const Index *index, const char *query_list[5], char combined_query[256]) {
    const char *most_common_word = NULL;
    const char *middle_word = NULL;
    const char *least_common_word = NULL;
    size_t max_doc_count = 0;
    size_t min_doc_count = SIZE_MAX;
    size_t term_index = 0;

    for (const Term *term = index->head; term; term = term->next, term_index++) {
        size_t doc_count = 0;
        for (const Posting *posting = term->head; posting; posting = posting->next) {
            doc_count++;
        }

        if (doc_count > max_doc_count) {
            max_doc_count = doc_count;
            most_common_word = term->word;
        }
        if (doc_count < min_doc_count) {
            min_doc_count = doc_count;
            least_common_word = term->word;
        }
        if (term_index == index->word_count / 2) {
            middle_word = term->word;
        }
    }

    size_t query_count = 0;
    const char *selected_words[3] = { most_common_word, middle_word, least_common_word };
    for (size_t i = 0; i < 3; i++) {
        if (!selected_words[i]) continue;

        int is_duplicate = 0;
        for (size_t j = 0; j < query_count; j++) {
            if (strcmp(query_list[j], selected_words[i]) == 0) {
                is_duplicate = 1;
                break;
            }
        }
        if (!is_duplicate) {
            query_list[query_count++] = selected_words[i];
        }
    }

    if (most_common_word && least_common_word &&
        strcmp(most_common_word, least_common_word) != 0) {
        snprintf(combined_query, 256, "%s %s", most_common_word, least_common_word);
        query_list[query_count++] = combined_query;
    }

    // add one word that does not exist in the files
    query_list[query_count++] = "notfoundword";
    return query_count;
}

static int measure_query_time(const Engine *engine, int use_index, const char *query,
                              size_t repeat_count, double *total_time_ms, double *max_time_ms) {
    *total_time_ms = 0.0;
    *max_time_ms = 0.0;

    for (size_t i = 0; i < repeat_count; i++) {
        double start_time_ms = get_time_ms();
        int error;

        if (use_index) {
            SearchResult *results = NULL;
            size_t result_count = 0;
            error = engine_search(engine, query, DEFAULT_TOP_K, &results, &result_count);
            free(results);
        } else {
            error = linear_search(engine, query);
        }

        double elapsed_ms = get_time_ms() - start_time_ms;
        if (error) return error;

        *total_time_ms += elapsed_ms;
        if (elapsed_ms > *max_time_ms) {
            *max_time_ms = elapsed_ms;
        }
    }

    return 0;
}

int run_benchmark(Engine *engine, const char *const queries[], size_t query_count) {
    if (!engine || engine->file_count == 0) return -1;

    double build_time_ms = -1.0;
    if (!engine->index_built) {
        double start_time_ms = get_time_ms();
        if (engine_build_index(engine, NULL) != 0) return -2;
        build_time_ms = get_time_ms() - start_time_ms;
    }

    const char *default_queries[5];
    char combined_query[256];
    if (!queries || query_count == 0) {
        query_count = pick_test_queries(&engine->index, default_queries, combined_query);
        queries = default_queries;
    }

    printf("\nBenchmark:       %s\n", engine->root);
    printf("Documents:       %zu  |  Total words: %zu  |  Terms: %zu  |  Postings: %zu\n",
           engine->file_count, engine->total_words,
           engine->index.word_count, engine->index.posting_count);
    printf("Index memory:    %.2f KB  |  Index build: ", (double)engine_memory_bytes(engine) / 1024.0);
    if (build_time_ms >= 0.0) {
        printf("%.2f ms\n", build_time_ms);
    } else {
        printf("cached (index.dat)\n");
    }

    printf("\n%-22s %-6s %5s %10s %10s %10s %11s\n",
           "Query", "Method", "Times", "Total ms", "Avg ms", "Max ms", "Queries/s");
    printf("---------------------- ------ ----- ---------- ---------- ---------- -----------\n");

    FILE *csv_file = fopen("benchmark.csv", "w");
    if (csv_file) {
        fprintf(csv_file, "query,method,times,total_ms,avg_ms,max_ms,queries_per_sec\n");
    }

    double slowest_index_query_ms = 0.0;
    int error = 0;
    for (size_t i = 0; i < query_count; i++) {
        double linear_total_ms;
        double linear_max_ms;
        double index_total_ms;
        double index_max_ms;

        error = measure_query_time(engine, 0, queries[i], LINEAR_REPEAT_COUNT,
                                   &linear_total_ms, &linear_max_ms);
        if (error) break;

        error = measure_query_time(engine, 1, queries[i], INDEX_REPEAT_COUNT,
                                   &index_total_ms, &index_max_ms);
        if (error) break;

        double linear_average_ms = linear_total_ms / LINEAR_REPEAT_COUNT;
        double linear_queries_per_sec = linear_total_ms > 0
                                            ? LINEAR_REPEAT_COUNT * 1000.0 / linear_total_ms
                                            : 0.0;
        double index_average_ms = index_total_ms / INDEX_REPEAT_COUNT;
        double index_queries_per_sec = index_total_ms > 0
                                           ? INDEX_REPEAT_COUNT * 1000.0 / index_total_ms
                                           : 0.0;

        printf("%-22.22s %-6s %5d %10.2f %10.4f %10.4f %11.1f\n",
               queries[i], "linear", LINEAR_REPEAT_COUNT,
               linear_total_ms, linear_average_ms, linear_max_ms, linear_queries_per_sec);
        printf("%-22.22s %-6s %5d %10.2f %10.4f %10.4f %11.1f\n",
               queries[i], "index", INDEX_REPEAT_COUNT,
               index_total_ms, index_average_ms, index_max_ms, index_queries_per_sec);

        if (csv_file) {
            fprintf(csv_file, "\"%s\",linear,%d,%.3f,%.6f,%.6f,%.1f\n",
                    queries[i], LINEAR_REPEAT_COUNT,
                    linear_total_ms, linear_average_ms, linear_max_ms, linear_queries_per_sec);
            fprintf(csv_file, "\"%s\",index,%d,%.3f,%.6f,%.6f,%.1f\n",
                    queries[i], INDEX_REPEAT_COUNT,
                    index_total_ms, index_average_ms, index_max_ms, index_queries_per_sec);
        }

        if (index_max_ms > slowest_index_query_ms) {
            slowest_index_query_ms = index_max_ms;
        }
    }

    printf("\nSlowest single indexed query: %.4f ms\n", slowest_index_query_ms);
    if (csv_file) {
        fclose(csv_file);
        printf("Saved benchmark.csv.\n");
    }

    return error;
}
