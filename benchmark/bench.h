#ifndef BENCH_H
#define BENCH_H

#include "../src/engine.h"
#include <stddef.h>

// Compare linear scan speed with inverted index speed and write `benchmark.csv`.
// If `queries` is NULL or `query_count == 0`, pick test queries from the index automatically.
//
// Errors:
//   -1 => invalid or empty collection;
//   -2 => index build or memory allocation failed.
//
int run_benchmark(Engine *engine, const char *const queries[], size_t query_count);

#endif
