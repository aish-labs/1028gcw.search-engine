#ifndef EVAL_H
#define EVAL_H

#include "../src/engine.h"
#include <stddef.h>

// Calculate Precision@K, Recall@K, and MRR using `queries_path` and `qrels_path`,
// and save the report to `eval_report.txt`.
//
// Errors:
//   -1 => invalid arguments or file read failed;
//   -2 => memory allocation failed.
//
int run_evaluation(const Engine *engine, const char *queries_path, const char *qrels_path, size_t top_k);

#endif
