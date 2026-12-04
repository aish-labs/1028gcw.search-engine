#include "bench.h"
#include "index/tokenizer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LINEAR_REPS 3
#define INDEX_REPS  1000
#define TOP_K       10

static double now_ms(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static int cmp_res(const void *a, const void *b) {
    const SearchResult *x = a, *y = b;
    if (x->score != y->score) return x->score < y->score ? 1 : -1;
    return (x->doc_id > y->doc_id) - (x->doc_id < y->doc_id);
}

// Baseline: scan and tokenize every document for each query.
static int linear_search(const Engine *engine, const char *query, size_t top_k) {
    Tokens *qt = NULL;
    int err = tokenize_text(query, &qt);
    if (err) return err == -2 ? -2 : -1;
    if (qt->total_words == 0) { free_tokens(qt); return 0; }

    SearchResult *hits = malloc(engine->file_count * sizeof(SearchResult));
    if (!hits) { free_tokens(qt); return -2; }

    size_t n = 0;
    for (size_t i = 0; i < engine->file_count; i++) {
        Tokens *doc = NULL;
        if (tokenize(engine->files[i].path, &doc) != 0) continue;

        size_t score = 0;
        for (size_t q = 0; q < qt->total_words; q++) {
            int dup = 0;
            for (size_t k = 0; k < q; k++) {
                if (strcmp(qt->words[k], qt->words[q]) == 0) { dup = 1; break; }
            }
            if (dup) continue;
            for (size_t w = 0; w < doc->total_words; w++) {
                if (strcmp(doc->words[w], qt->words[q]) == 0) score++;
            }
        }
        free_tokens(doc);
        if (score > 0) hits[n++] = (SearchResult){ 0, score, engine->files[i].hash, engine->files[i].path };
    }
    free_tokens(qt);

    if (n > 1) qsort(hits, n, sizeof(SearchResult), cmp_res);
    (void)top_k;
    free(hits);
    return 0;
}

static size_t sample_queries(const Index *index, const char *out[5], char multi[256]) {
    const char *common = NULL, *rare = NULL, *mid = NULL;
    size_t max_df = 0, min_df = SIZE_MAX, pos = 0;

    for (const Term *t = index->head; t; t = t->next, pos++) {
        size_t df = 0;
        for (const Posting *p = t->head; p; p = p->next) df++;
        if (df > max_df) { max_df = df; common = t->word; }
        if (df < min_df) { min_df = df; rare = t->word; }
        if (pos == index->word_count / 2) mid = t->word;
    }

    size_t n = 0;
    const char *picks[3] = { common, mid, rare };
    for (size_t i = 0; i < 3; i++) {
        if (!picks[i]) continue;
        int dup = 0;
        for (size_t j = 0; j < n; j++) {
            if (strcmp(out[j], picks[i]) == 0) { dup = 1; break; }
        }
        if (!dup) out[n++] = picks[i];
    }
    if (common && rare && strcmp(common, rare) != 0) {
        snprintf(multi, 256, "%s %s", common, rare);
        out[n++] = multi;
    }
    out[n++] = "quantumbanana";
    return n;
}

static int run_timed(const Engine *engine, int indexed, const char *query,
                     size_t reps, double *total, double *worst) {
    *total = 0.0;
    *worst = 0.0;
    for (size_t i = 0; i < reps; i++) {
        double t0 = now_ms();
        int err;
        if (indexed) {
            SearchResult *res = NULL;
            size_t cnt = 0;
            err = engine_search(engine, query, TOP_K, &res, &cnt);
            free(res);
        } else {
            err = linear_search(engine, query, TOP_K);
        }
        double dt = now_ms() - t0;
        if (err) return err;
        *total += dt;
        if (dt > *worst) *worst = dt;
    }
    return 0;
}

int bench_run(Engine *engine, const char *const *queries, size_t query_count) {
    if (!engine || engine->file_count == 0) return -1;

    double build_ms = -1.0;
    if (!engine->index_built) {
        double t0 = now_ms();
        if (engine_build_index(engine, NULL) != 0) return -2;
        build_ms = now_ms() - t0;
    }

    const char *auto_q[5];
    char multi_buf[256];
    if (!queries || query_count == 0) {
        query_count = sample_queries(&engine->index, auto_q, multi_buf);
        queries = auto_q;
    }

    printf("\nBenchmark:       %s\n", engine->root ? engine->root : "(loaded)");
    printf("Documents:       %zu  |  Total words: %zu  |  Terms: %zu  |  Postings: %zu\n",
           engine->file_count, engine->total_words,
           engine->index.word_count, engine->index.posting_count);
    printf("Index memory:    %.2f KB  |  Index build: ", (double)engine_memory_bytes(engine) / 1024.0);
    if (build_ms >= 0.0) printf("%.2f ms\n", build_ms);
    else printf("cached (index.dat)\n");

    printf("\n%-22s %-6s %5s %10s %10s %10s %11s\n",
           "Query", "Method", "Reps", "Total ms", "Avg ms", "Max ms", "Queries/s");
    printf("---------------------- ------ ----- ---------- ---------- ---------- -----------\n");

    FILE *csv = fopen("benchmark.csv", "w");
    if (csv) fprintf(csv, "query,method,reps,total_ms,avg_ms,max_ms,queries_per_sec\n");

    double worst_idx = 0.0;
    int rc = 0;
    for (size_t i = 0; i < query_count; i++) {
        double l_tot, l_max, i_tot, i_max;
        if ((rc = run_timed(engine, 0, queries[i], LINEAR_REPS, &l_tot, &l_max))) break;
        if ((rc = run_timed(engine, 1, queries[i], INDEX_REPS,  &i_tot, &i_max))) break;

        double l_avg = l_tot / LINEAR_REPS, l_qps = l_tot > 0 ? LINEAR_REPS * 1000.0 / l_tot : 0;
        double i_avg = i_tot / INDEX_REPS,  i_qps = i_tot > 0 ? INDEX_REPS  * 1000.0 / i_tot : 0;

        printf("%-22.22s %-6s %5d %10.2f %10.4f %10.4f %11.1f\n",
               queries[i], "linear", LINEAR_REPS, l_tot, l_avg, l_max, l_qps);
        printf("%-22.22s %-6s %5d %10.2f %10.4f %10.4f %11.1f\n",
               queries[i], "index",  INDEX_REPS,  i_tot, i_avg, i_max, i_qps);

        if (csv) {
            fprintf(csv, "\"%s\",linear,%d,%.3f,%.6f,%.6f,%.1f\n", queries[i], LINEAR_REPS, l_tot, l_avg, l_max, l_qps);
            fprintf(csv, "\"%s\",index,%d,%.3f,%.6f,%.6f,%.1f\n",  queries[i], INDEX_REPS,  i_tot, i_avg, i_max, i_qps);
        }
        if (i_max > worst_idx) worst_idx = i_max;
    }

    printf("\nWorst single indexed query: %.4f ms\n", worst_idx);
    if (csv) { fclose(csv); printf("Saved benchmark.csv.\n"); }
    return rc;
}
