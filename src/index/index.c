#include "index.h"
#include <stdlib.h>
#include <string.h>

static Term *find_term(const Index *index, const char *word) {
    for (Term *term = index->head; term; term = term->next) {
        if (strcmp(term->word, word) == 0) return term;
    }
    return NULL;
}

int index_add_posting(Index *index, const char *word, uint64_t doc_id, size_t count) {
    if (!index || !word || word[0] == '\0' || count == 0) return -1;

    Term *term = find_term(index, word);
    if (term) {
        for (Posting *p = term->head; p; p = p->next) {
            if (p->doc_id == doc_id) {
                p->count += count;
                return 0;
            }
        }
    }

    Posting *p = malloc(sizeof *p);
    if (!p) return -2;

    if (!term) {
        term = malloc(sizeof *term);
        if (!term) { free(p); return -2; }

        term->word = malloc(strlen(word) + 1);
        if (!term->word) { free(term); free(p); return -2; }

        strcpy(term->word, word);
        term->head = NULL;
        term->next = index->head;
        index->head = term;
        index->word_count++;
    }

    p->doc_id = doc_id;
    p->count = count;
    p->next = term->head;
    term->head = p;
    index->posting_count++;

    return 0;
}

int index_add_term(Index *index, const char *word, uint64_t doc_id) {
    return index_add_posting(index, word, doc_id, 1);
}

int index_lookup(const Index *index, const char *word, Posting **out) {
    if (!out) return -1;
    *out = NULL;
    if (!index || !word || word[0] == '\0') return -1;

    Term *term = find_term(index, word);
    if (term) *out = term->head;
    return 0;
}

void free_index(Index *index) {
    if (!index) return;

    while (index->head) {
        Term *term = index->head;
        index->head = term->next;

        while (term->head) {
            Posting *p = term->head;
            term->head = p->next;
            free(p);
        }

        free(term->word);
        free(term);
    }

    index->word_count = 0;
    index->posting_count = 0;
}
