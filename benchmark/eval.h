#ifndef EVAL_H
#define EVAL_H

#include "engine.h"
#include <stddef.h>

// Evaluate Precision@K, Recall@K, and MRR against `queries_path` and `qrels_path`
// (supports 2-column `<qid> <doc>` and 4-column TREC `<qid> <iter> <doc> <rel>`).
// Writes results to stdout and `eval_report.txt`.
// Errors: -1 => invalid args or read failed; -2 => OOM.
int eval_run(const Engine *engine, const char *queries_path, const char *qrels_path, size_t top_k);

#endif
