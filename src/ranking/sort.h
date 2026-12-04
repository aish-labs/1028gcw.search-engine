#ifndef SORT_H
#define SORT_H

#include "../index/index.h"

typedef struct RankingEntry {
    uint64_t doc_id;
    size_t score;
} RankingEntry;

// Search one normalized word, score matches, and sort by descending score
// (ties broken by ascending doc_id).
//
// Results return via `results` and `result_count`.
//
// Errors:
//   -1 => invalid input
//   -2 => allocation failed
//
int search(const Index *index, const char *word, RankingEntry *results[], size_t *result_count);

// Search multiple normalized words (OR semantics, duplicate query terms ignored),
// sum term frequencies per document, and sort by descending score (tie: ascending doc_id).
//
// Errors:
//   -1 => invalid input
//   -2 => allocation failed
//
int search_terms(const Index *index, char *const words[], size_t word_count,
                 RankingEntry *results[], size_t *result_count);

// Free results returned by `search` or `search_terms`.
void free_search_results(RankingEntry results[]);

#endif
