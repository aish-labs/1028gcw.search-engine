#include "sort.h"
#include <stdlib.h>
#include <string.h>

static int compare_entry(const void *a, const void *b) {
    const RankingEntry *x = a;
    const RankingEntry *y = b;
    if (x->score != y->score) return x->score < y->score ? 1 : -1;
    if (x->doc_id != y->doc_id) return x->doc_id < y->doc_id ? -1 : 1;
    return 0;
}

static int is_duplicate(char *const words[], size_t pos) {
    for (size_t i = 0; i < pos; i++) {
        if (strcmp(words[i], words[pos]) == 0) return 1;
    }
    return 0;
}

static int accumulate(RankingEntry **array, size_t *count, size_t *cap,
                      uint64_t doc_id, size_t score) {
    for (size_t i = 0; i < *count; i++) {
        if ((*array)[i].doc_id == doc_id) {
            (*array)[i].score += score;
            return 0;
        }
    }

    if (*count == *cap) {
        size_t new_cap = *cap ? *cap * 2 : 32;
        RankingEntry *tmp = realloc(*array, new_cap * sizeof(RankingEntry));
        if (!tmp) return -2;
        *array = tmp;
        *cap = new_cap;
    }

    (*array)[*count].doc_id = doc_id;
    (*array)[*count].score = score;
    (*count)++;
    return 0;
}

int search_terms(const Index *index, char *const words[], size_t word_count,
                 RankingEntry *results[], size_t *result_count) {
    if (!results || !result_count) return -1;
    *results = NULL;
    *result_count = 0;
    if (!index || (word_count > 0 && !words)) return -1;
    if (word_count == 0) return 0;

    RankingEntry *array = NULL;
    size_t count = 0;
    size_t cap = 0;

    for (size_t i = 0; i < word_count; i++) {
        if (!words[i] || words[i][0] == '\0' || is_duplicate(words, i)) continue;

        Posting *head = NULL;
        int err = index_lookup(index, words[i], &head);
        if (err) { free(array); return err; }

        for (Posting *p = head; p; p = p->next) {
            err = accumulate(&array, &count, &cap, p->doc_id, p->count);
            if (err) { free(array); return err; }
        }
    }

    if (count > 1) qsort(array, count, sizeof(RankingEntry), compare_entry);

    *results = array;
    *result_count = count;
    return 0;
}

int search(const Index *index, const char *word, RankingEntry *results[], size_t *result_count) {
    if (!word || word[0] == '\0') {
        if (results) *results = NULL;
        if (result_count) *result_count = 0;
        return -1;
    }
    char *words[1] = { (char *)word };
    return search_terms(index, words, 1, results, result_count);
}

void free_search_results(RankingEntry results[]) {
    free(results);
}
