#include "eval.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct QueryPair {
    char *query_id;
    char *text;
} QueryPair;

static char *copy_string(const char *source) {
    size_t length = strlen(source);
    char *copy = malloc(length + 1);
    if (copy) memcpy(copy, source, length + 1);
    return copy;
}

static void free_query_pairs(QueryPair pairs[], size_t pair_count) {
    if (!pairs) return;
    for (size_t i = 0; i < pair_count; i++) {
        free(pairs[i].query_id);
        free(pairs[i].text);
    }
    free(pairs);
}

static int add_query_pair(QueryPair *pairs[], size_t *pair_count, size_t *capacity,
                          const char *query_id, const char *text) {
    if (*pair_count == *capacity) {
        size_t new_capacity = *capacity ? *capacity * 2 : 64;
        QueryPair *new_array = realloc(*pairs, new_capacity * sizeof(QueryPair));
        if (!new_array) return -2;

        *pairs = new_array;
        *capacity = new_capacity;
    }

    char *id_copy = copy_string(query_id);
    char *text_copy = copy_string(text);
    if (!id_copy || !text_copy) {
        free(id_copy);
        free(text_copy);
        return -2;
    }

    (*pairs)[*pair_count].query_id = id_copy;
    (*pairs)[*pair_count].text = text_copy;
    (*pair_count)++;
    return 0;
}

static char *trim_line(char *buffer) {
    size_t length = strlen(buffer);
    while (length > 0 && isspace((unsigned char)buffer[length - 1])) {
        buffer[--length] = '\0';
    }
    while (isspace((unsigned char)*buffer)) buffer++;
    if (*buffer == '\0' || *buffer == '#') return NULL;
    return buffer;
}

static int load_pair_file(const char *path, int is_qrels_file,
                          QueryPair *pairs_out[], size_t *pair_count_out) {
    FILE *file = fopen(path, "r");
    if (!file) return -1;

    QueryPair *pairs = NULL;
    size_t pair_count = 0;
    size_t capacity = 0;
    int error = 0;
    char line_buffer[1024];

    while (fgets(line_buffer, sizeof line_buffer, file)) {
        char *line = trim_line(line_buffer);
        if (!line) continue;

        if (!is_qrels_file) {
            char *space_pos = line;
            while (*space_pos && !isspace((unsigned char)*space_pos)) space_pos++;
            if (!*space_pos) continue;

            *space_pos++ = '\0';
            while (isspace((unsigned char)*space_pos)) space_pos++;
            if (!*space_pos) continue;

            error = add_query_pair(&pairs, &pair_count, &capacity, line, space_pos);
        } else {
            char col1[128];
            char col2[128];
            char col3[256];
            int score = 1;
            int column_count = sscanf(line, "%127s %127s %255s %d", col1, col2, col3, &score);
            if (column_count == 4 && score > 0) {
                error = add_query_pair(&pairs, &pair_count, &capacity, col1, col3);
            } else if (column_count == 2) {
                error = add_query_pair(&pairs, &pair_count, &capacity, col1, col2);
            }
        }

        if (error) break;
    }

    fclose(file);
    if (error || pair_count == 0) {
        free_query_pairs(pairs, pair_count);
        return error ? error : -1;
    }

    *pairs_out = pairs;
    *pair_count_out = pair_count;
    return 0;
}

static int equals_ignore_case(const char *first, const char *second) {
    for (; *first && *second; first++, second++) {
        if (tolower((unsigned char)*first) != tolower((unsigned char)*second)) {
            return 0;
        }
    }
    return *first == '\0' && *second == '\0';
}

static int is_same_file_name(const char *expected_name, const char *file_path) {
    const char *file_name = file_path;
    for (const char *ch = file_path; *ch; ch++) {
        if (*ch == '/' || *ch == '\\') file_name = ch + 1;
    }

    if (equals_ignore_case(expected_name, file_name)) return 1;

    size_t expected_length = strlen(expected_name);
    size_t name_length = strlen(file_name);
    if (name_length == expected_length + 4 &&
        equals_ignore_case(file_name + expected_length, ".txt")) {
        for (size_t i = 0; i < expected_length; i++) {
            if (tolower((unsigned char)expected_name[i]) !=
                tolower((unsigned char)file_name[i])) {
                return 0;
            }
        }
        return 1;
    }

    return 0;
}

int run_evaluation(const Engine *engine, const char *queries_path, const char *qrels_path, size_t top_k) {
    if (!engine || !engine->index_built || !queries_path || !qrels_path || top_k == 0) {
        return -1;
    }

    QueryPair *queries = NULL;
    QueryPair *qrels = NULL;
    size_t query_count = 0;
    size_t qrel_count = 0;

    int error = load_pair_file(queries_path, 0, &queries, &query_count);
    if (error) return error;

    error = load_pair_file(qrels_path, 1, &qrels, &qrel_count);
    if (error) {
        free_query_pairs(queries, query_count);
        return error;
    }

    FILE *report_file = fopen("eval_report.txt", "w");
    size_t evaluated_count = 0;
    size_t skipped_count = 0;
    double total_precision = 0.0;
    double total_recall = 0.0;
    double total_reciprocal_rank = 0.0;

    printf("\nEvaluation (K = %zu)\n%-8s %-30s %5s %5s %7s %7s %7s\n",
           top_k, "QID", "Query", "Rel", "Hits", "P@K", "R@K", "RR");
    if (report_file) {
        fprintf(report_file, "Evaluation (K = %zu)\nQID\tQuery\tRel\tHits\tP@K\tR@K\tRR\n", top_k);
    }

    for (size_t i = 0; i < query_count; i++) {
        size_t relevant_count = 0;
        for (size_t j = 0; j < qrel_count; j++) {
            if (equals_ignore_case(qrels[j].query_id, queries[i].query_id)) {
                relevant_count++;
            }
        }
        if (relevant_count == 0) {
            skipped_count++;
            continue;
        }

        SearchResult *results = NULL;
        size_t result_count = 0;
        if (engine_search(engine, queries[i].text, top_k, &results, &result_count) != 0) {
            continue;
        }

        size_t matched_count = 0;
        size_t first_hit_rank = 0;
        for (size_t r = 0; r < result_count; r++) {
            for (size_t j = 0; j < qrel_count; j++) {
                if (equals_ignore_case(qrels[j].query_id, queries[i].query_id) &&
                    is_same_file_name(qrels[j].text, results[r].path)) {
                    matched_count++;
                    if (!first_hit_rank) first_hit_rank = r + 1;
                    break;
                }
            }
        }
        free(results);

        double precision = (double)matched_count / (double)top_k;
        double recall = (double)matched_count / (double)relevant_count;
        double reciprocal_rank = first_hit_rank ? 1.0 / (double)first_hit_rank : 0.0;

        total_precision += precision;
        total_recall += recall;
        total_reciprocal_rank += reciprocal_rank;
        evaluated_count++;

        printf("%-8.8s %-30.30s %5zu %5zu %7.4f %7.4f %7.4f\n",
               queries[i].query_id, queries[i].text,
               relevant_count, matched_count, precision, recall, reciprocal_rank);
        if (report_file) {
            fprintf(report_file, "%s\t%s\t%zu\t%zu\t%.4f\t%.4f\t%.4f\n",
                    queries[i].query_id, queries[i].text,
                    relevant_count, matched_count, precision, recall, reciprocal_rank);
        }
    }

    if (evaluated_count > 0) {
        double mean_precision = total_precision / evaluated_count;
        double mean_recall = total_recall / evaluated_count;
        double mean_rr = total_reciprocal_rank / evaluated_count;

        printf("\nMean P@%zu = %.4f  |  Mean R@%zu = %.4f  |  MRR = %.4f  (done=%zu, skipped=%zu)\n",
               top_k, mean_precision, top_k, mean_recall, mean_rr,
               evaluated_count, skipped_count);
        if (report_file) {
            fprintf(report_file, "\nMean P@%zu=%.4f Mean R@%zu=%.4f MRR=%.4f\n",
                    top_k, mean_precision, top_k, mean_recall, mean_rr);
        }
    }

    if (report_file) {
        fclose(report_file);
        printf("Saved eval_report.txt.\n");
    }

    free_query_pairs(queries, query_count);
    free_query_pairs(qrels, qrel_count);
    return evaluated_count > 0 ? 0 : -1;
}
