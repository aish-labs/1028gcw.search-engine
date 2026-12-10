#include "bench.h"
#include "eval.h"
#include "../src/engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *program_name) {
    printf("Usage:\n");
    printf("  %s <folder> [query ...]\n", program_name);
    printf("  %s eval <folder> <queries_file> <qrels_file> [top_k]\n", program_name);
}

int main(int argc, char *argv[]) {
    if (argc < 2 || !strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")) {
        print_usage(argv[0]);
        return argc < 2 ? 1 : 0;
    }

    Engine engine;
    engine_init(&engine);

    if (!strcmp(argv[1], "eval")) {
        if (argc < 5 || argc > 6) {
            print_usage(argv[0]);
            return 1;
        }

        size_t top_k = argc == 6 ? (size_t)strtoull(argv[5], NULL, 10) : 10;
        if (top_k == 0) top_k = 10;

        if (engine_load_collection(&engine, argv[2]) != 0) {
            fprintf(stderr, "Failed to load \"%s\".\n", argv[2]);
            return 1;
        }
        if (!engine.index_built && engine_build_index(&engine, NULL) != 0) {
            fprintf(stderr, "Failed to build index.\n");
            engine_free(&engine);
            return 1;
        }

        int result = run_evaluation(&engine, argv[3], argv[4], top_k);
        engine_free(&engine);
        return result == 0 ? 0 : 1;
    }

    int error = engine_load_collection(&engine, argv[1]);
    if (error == -2) {
        fprintf(stderr, "No .txt files in \"%s\".\n", argv[1]);
        return 1;
    } else if (error != 0) {
        fprintf(stderr, "Failed to open \"%s\".\n", argv[1]);
        return 1;
    }

    const char *const *queries = argc > 2 ? (const char *const *)&argv[2] : NULL;
    size_t query_count = argc > 2 ? (size_t)(argc - 2) : 0;
    int result = run_benchmark(&engine, queries, query_count);
    engine_free(&engine);
    return result == 0 ? 0 : 1;
}
