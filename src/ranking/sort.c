#include "sort.h"
#include <stdlib.h>
#include <string.h>

static int compare_entry(const void *a, const void *b)
{
    const RankingEntry *x = a;
    const RankingEntry *y = b;

    // Higher score comes first.
    if (x->score != y->score)
    {
        return x->score < y->score ? 1 : -1;
    }

    // Break ties by smaller document ID.
    if (x->doc_id != y->doc_id)
    {
        return x->doc_id < y->doc_id ? -1 : 1;
    }

    return 0;
}

static int is_duplicate(char *const words[], size_t pos)
{
    size_t i;

    for (i = 0; i < pos; i++)
    {
        if (strcmp(words[i], words[pos]) == 0)
        {
            return 1;
        }
    }

    return 0;
}

static int accumulate(
    RankingEntry *array[],
    size_t *count,
    size_t *cap,
    uint64_t doc_id,
    size_t score)
{
    size_t i;
    size_t new_cap;
    RankingEntry *tmp;

    // Add to existing document score if already collected.
    for (i = 0; i < *count; i++)
    {
        if ((*array)[i].doc_id == doc_id)
        {
            (*array)[i].score += score;
            return 0;
        }
    }

    // Grow result array when full.
    if (*count == *cap)
    {
        new_cap = (*cap != 0) ? (*cap * 2) : 32;
        tmp = realloc(*array, new_cap * sizeof(RankingEntry));

        if (tmp == NULL)
            return -2;

        *array = tmp;
        *cap = new_cap;
    }

    (*array)[*count].doc_id = doc_id;
    (*array)[*count].score = score;
    (*count)++;

    return 0;
}

int search_terms(
    const Index *index,
    char *const words[],
    size_t word_count,
    RankingEntry *results[],
    size_t *result_count)
{
    RankingEntry *array = NULL;
    Posting *head;
    Posting *p;
    size_t count = 0;
    size_t cap = 0;
    size_t i;
    int error;

    // Check parameters.
    if (result_count == NULL || results == NULL)
        return -1;

    *results = NULL;
    *result_count = 0;

    if (index == NULL || (word_count > 0 && words == NULL))
        return -1;

    if (word_count == 0)
        return 0; // No query terms

    for (i = 0; i < word_count; i++)
    {
        // Skip empty or duplicate query terms.
        if (words[i] == NULL || words[i][0] == '\0' || is_duplicate(words, i))
        {
            continue;
        }

        // Look up one normalized word.
        head = NULL;
        error = index_lookup(index, words[i], &head);

        if (error != 0)
        {
            free(array);
            return error;
        }

        // Copy matching document IDs and accumulate word counts as scores.
        p = head;
        while (p != NULL)
        {
            error = accumulate(&array, &count, &cap, p->doc_id, p->count);

            if (error != 0)
            {
                free(array);
                return error;
            }

            p = p->next;
        }
    }

    // Sort by descending score.
    if (count > 1)
    {
        qsort(array, count, sizeof(RankingEntry), compare_entry);
    }

    // Return the allocated array and its length.
    *results = array;
    *result_count = count;

    return 0;
}

int search(
    const Index *index,
    const char *word,
    RankingEntry *results[],
    size_t *result_count)
{
    char *words[1];

    // Check parameters.
    if (result_count == NULL || results == NULL)
        return -1;

    *results = NULL;
    *result_count = 0;

    if (index == NULL || word == NULL || word[0] == '\0')
        return -1;

    words[0] = (char *)word;
    return search_terms(index, words, 1, results, result_count);
}

// Search ends here
void free_search_results(RankingEntry results[])
{
    free(results);
}
