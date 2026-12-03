#include "bench.h"
#include "app.h"

#include <stdio.h>
#include <time.h>

#define REPS 10000

static double run_case(int indexed, const char *query)
{
    clock_t t0;
    clock_t t1;
    int i;
    int n;
    Result tmp[MAX_RESULTS];

    t0 = clock();
    for (i = 0; i < REPS; i++) {
        if (indexed) {
            app_index_search(query, tmp, MAX_RESULTS, &n);
        } else {
            app_linear_search(query, tmp, MAX_RESULTS, &n);
        }
    }
    t1 = clock();

    return 1000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC;
}

void bench_run(void)
{
    const char *queries[5] = {"energy", "solar", "policy", "grid", "clean"};
    int i;

    if (app_build_index() != 0) {
        printf("Benchmark: build index failed.\n");
        return;
    }

    printf("\nBenchmark (sample data, %d repeats per query)\n", REPS);
    printf("%-8s %-8s %10s %12s\n", "Query", "Method", "Total ms", "Avg ms");
    printf("----------------------------------------------------\n");

    for (i = 0; i < 5; i++) {
        double linear = run_case(0, queries[i]);
        double indexed = run_case(1, queries[i]);
        printf("%-8s %-8s %10.2f %12.4f\n",
               queries[i], "linear", linear, linear / REPS);
        printf("%-8s %-8s %10.2f %12.4f\n",
               queries[i], "index", indexed, indexed / REPS);
    }

    printf("\nSample data only: use 50 documents / ~100k words for the final run.\n");
}
