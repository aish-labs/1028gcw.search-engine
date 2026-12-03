#include "ui.h"
#include "app.h"
#include "report.h"
#include "bench.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int read_int(int min, int max)
{
    char line[64];
    char *end;
    long v;

    if (fgets(line, sizeof line, stdin) == NULL) {
        return -2; /* EOF */
    }

    errno = 0;
    v = strtol(line, &end, 10);

    while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r') {
        end++;
    }

    if (end == line || *end != '\0' || errno != 0 || v < min || v > max) {
        printf("Invalid input. Enter %d-%d.\n", min, max);
        return -1;
    }
    return (int)v;
}

void print_menu(void)
{
    printf("\n1. Load collection\n");
    printf("2. Build index\n");
    printf("3. Show statistics\n");
    printf("4. Search\n");
    printf("5. Benchmark\n");
    printf("0. Exit\n");
    printf("Choice: ");
}

static void strip_newline(char *s)
{
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

static void load_collection(void)
{
    if (app_load_collection() != 0) {
        printf("Load failed.\n");
        return;
    }
    printf("Loaded %d documents.\n", app_doc_count());
}

static void build_index(void)
{
    if (app_build_index() != 0) {
        printf("Build index failed.\n");
        return;
    }
    printf("Index built: %d terms.\n", app_term_count());
}

static void show_stats(void)
{
    if (app_show_stats() != 0) {
        printf("No statistics yet. Load first.\n");
    }
}

static void do_search(void)
{
    char query[128];
    Result results[MAX_RESULTS];
    int n = 0;

    printf("Query: ");
    if (fgets(query, sizeof query, stdin) == NULL) {
        return;
    }
    strip_newline(query);
    if (query[0] == '\0') {
        printf("Empty query.\n");
        return;
    }

    if (app_search(query, results, MAX_RESULTS, &n) != 0) {
        printf("Search failed.\n");
        return;
    }

    print_results(results, n);
    if (write_txt(query, results, n, app_doc_count(), app_term_count()) != 0) {
        printf("Could not write report.txt.\n");
    }
    if (write_csv(results, n) != 0) {
        printf("Could not write report.csv.\n");
    }
    printf("Saved report.txt and report.csv.\n");
}

static void run_benchmark(void)
{
    bench_run();
}

void run_menu(void)
{
    int c;

    while (1) {
        print_menu();
        c = read_int(0, 5);

        if (c == -2) {
            printf("Bye.\n");
            break;
        }
        if (c == -1) {
            continue;
        }

        switch (c) {
        case 1: load_collection(); break;
        case 2: build_index(); break;
        case 3: show_stats(); break;
        case 4: do_search(); break;
        case 5: run_benchmark(); break;
        case 0: printf("Bye.\n"); break;
        }

        if (c == 0) {
            break;
        }
    }
}
