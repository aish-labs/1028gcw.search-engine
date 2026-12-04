#ifndef BENCH_H
#define BENCH_H

#include "engine.h"
#include <stddef.h>

// Run linear-scan vs inverted-index benchmark and write `benchmark.csv`.
// Builds the index only if `!engine->index_built`.
// If `queries` is NULL / `query_count == 0`, representative queries are sampled from the index.
// Errors: -1 => invalid/empty collection; -2 => build or OOM failed.
int bench_run(Engine *engine, const char *const *queries, size_t query_count);

#endif
