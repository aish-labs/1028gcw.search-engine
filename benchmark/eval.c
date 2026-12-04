#include "eval.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *a, *b; } Pair; // (qid, query) or (qid, doc)

static char *dup_str(const char *s) {
    size_t n = strlen(s);
    char *p = malloc(n + 1);
    if (p) memcpy(p, s, n + 1);
    return p;
}

static void free_pairs(Pair *p, size_t n) {
    for (size_t i = 0; i < n; i++) { free(p[i].a); free(p[i].b); }
    free(p);
}

static int push_pair(Pair **arr, size_t *n, size_t *cap, const char *a, const char *b) {
    if (*n == *cap) {
        size_t next = *cap ? *cap * 2 : 64;
        Pair *tmp = realloc(*arr, next * sizeof(Pair));
        if (!tmp) return -2;
        *arr = tmp;
        *cap = next;
    }
    char *ca = dup_str(a), *cb = dup_str(b);
    if (!ca || !cb) { free(ca); free(cb); return -2; }
    (*arr)[(*n)++] = (Pair){ ca, cb };
    return 0;
}

static char *trim_line(char *buf) {
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r' ||
                       buf[len - 1] == ' '  || buf[len - 1] == '\t')) buf[--len] = '\0';
    while (*buf == ' ' || *buf == '\t') buf++;
    return (*buf == '\0' || *buf == '#') ? NULL : buf;
}

static int load_pairs(const char *path, int is_qrels, Pair **out, size_t *count) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;

    Pair *arr = NULL;
    size_t n = 0, cap = 0;
    char buf[1024];

    while (fgets(buf, sizeof buf, f)) {
        char *line = trim_line(buf);
        if (!line) continue;

        if (!is_qrels) {
            char *sep = line;
            while (*sep && *sep != ' ' && *sep != '\t') sep++;
            if (!*sep) continue;
            *sep++ = '\0';
            while (*sep == ' ' || *sep == '\t') sep++;
            if (!*sep) continue;
            if (push_pair(&arr, &n, &cap, line, sep)) { fclose(f); free_pairs(arr, n); return -2; }
        } else {
            char c1[128], c2[128], c3[256];
            int rel = 1;
            int fields = sscanf(line, "%127s %127s %255s %d", c1, c2, c3, &rel);
            if (fields == 4 && rel > 0) {
                if (push_pair(&arr, &n, &cap, c1, c3)) { fclose(f); free_pairs(arr, n); return -2; }
            } else if (fields == 2) {
                if (push_pair(&arr, &n, &cap, c1, c2)) { fclose(f); free_pairs(arr, n); return -2; }
            }
        }
    }

    fclose(f);
    *out = arr;
    *count = n;
    return n > 0 ? 0 : -1;
}

static int ci_eq(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    }
    return *a == '\0' && *b == '\0';
}

static int doc_matches(const char *qdoc, const char *path) {
    const char *s = strrchr(path, '/'), *b = strrchr(path, '\\');
    const char *name = (s && b) ? (s > b ? s + 1 : b + 1) : (s ? s + 1 : (b ? b + 1 : path));
    if (ci_eq(qdoc, name)) return 1;

    size_t ql = strlen(qdoc), nl = strlen(name);
    if (nl == ql + 4 && ci_eq(name + ql, ".txt")) {
        for (size_t i = 0; i < ql; i++) {
            if (tolower((unsigned char)qdoc[i]) != tolower((unsigned char)name[i])) return 0;
        }
        return 1;
    }
    return 0;
}

int eval_run(const Engine *engine, const char *queries_path, const char *qrels_path, size_t top_k) {
    if (!engine || !engine->index_built || !queries_path || !qrels_path || top_k == 0) return -1;

    Pair *queries = NULL, *qrels = NULL;
    size_t nq = 0, nr = 0;
    int err = load_pairs(queries_path, 0, &queries, &nq);
    if (err) return err;
    err = load_pairs(qrels_path, 1, &qrels, &nr);
    if (err) { free_pairs(queries, nq); return err; }

    FILE *out = fopen("eval_report.txt", "w");
    size_t evaluated = 0, skipped = 0;
    double sum_p = 0.0, sum_r = 0.0, sum_rr = 0.0;

    printf("\nEvaluation (K = %zu)\n%-8s %-30s %5s %5s %7s %7s %7s\n",
           top_k, "QID", "Query", "Rel", "Hits", "P@K", "R@K", "RR");
    if (out) fprintf(out, "Evaluation (K = %zu)\nQID\tQuery\tRel\tHits\tP@K\tR@K\tRR\n", top_k);

    for (size_t i = 0; i < nq; i++) {
        size_t rel = 0;
        for (size_t j = 0; j < nr; j++) {
            if (ci_eq(qrels[j].a, queries[i].a)) rel++;
        }
        if (rel == 0) { skipped++; continue; }

        SearchResult *res = NULL;
        size_t n = 0;
        if (engine_search(engine, queries[i].b, top_k, &res, &n) != 0) continue;

        size_t hits = 0, first = 0;
        for (size_t r = 0; r < n; r++) {
            for (size_t j = 0; j < nr; j++) {
                if (ci_eq(qrels[j].a, queries[i].a) && doc_matches(qrels[j].b, res[r].path)) {
                    hits++;
                    if (!first) first = r + 1;
                    break;
                }
            }
        }
        free(res);

        double p = (double)hits / (double)top_k;
        double rec = (double)hits / (double)rel;
        double rr = first ? 1.0 / (double)first : 0.0;
        sum_p += p; sum_r += rec; sum_rr += rr;
        evaluated++;

        printf("%-8.8s %-30.30s %5zu %5zu %7.4f %7.4f %7.4f\n",
               queries[i].a, queries[i].b, rel, hits, p, rec, rr);
        if (out) fprintf(out, "%s\t%s\t%zu\t%zu\t%.4f\t%.4f\t%.4f\n",
                         queries[i].a, queries[i].b, rel, hits, p, rec, rr);
    }

    if (evaluated > 0) {
        printf("\nMean P@%zu = %.4f  |  Mean R@%zu = %.4f  |  MRR = %.4f  (eval=%zu, skip=%zu)\n",
               top_k, sum_p / evaluated, top_k, sum_r / evaluated, sum_rr / evaluated, evaluated, skipped);
        if (out) fprintf(out, "\nMean P@%zu=%.4f Mean R@%zu=%.4f MRR=%.4f\n",
                         top_k, sum_p / evaluated, top_k, sum_r / evaluated, sum_rr / evaluated);
    }

    if (out) { fclose(out); printf("Saved eval_report.txt.\n"); }
    free_pairs(queries, nq);
    free_pairs(qrels, nr);
    return evaluated > 0 ? 0 : -1;
}
