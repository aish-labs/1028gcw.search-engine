#ifndef SORT_H
#define SORT_H
#include "../index/index.h"

typedef struct RankingEntry {
    uint64_t doc_id;
    size_t score;
} RankingEntry;

// Searches one normalized word, scores matches,
// and sorts results (by descending score, tie-breaking by ascending doc_id).
int search(
    const Index *index,
    const char *word,
    RankingEntry *results[],
    size_t *result_count
);

// Searches multiple normalized words (ignoring duplicate query terms),
// sums term counts per document, and sorts results by descending score.
int search_terms(
    const Index *index,
    char *const words[],
    size_t word_count,
    RankingEntry *results[],
    size_t *result_count
);

void free_search_results(RankingEntry results[]);

#endif
