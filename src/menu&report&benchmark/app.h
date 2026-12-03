#ifndef APP_H
#define APP_H

#include <stdint.h>

#define MAX_RESULTS 10

typedef struct Result {
    int rank;
    int score;
    uint64_t doc_id;
    char path[128];
} Result;

/* These are the only calls the E layer makes into the rest of the system.
 * In the real project, app_* functions call A-D.
 * In the individual demo, demo_app.c supplies small sample data. */
int app_load_collection(void);
int app_build_index(void);
int app_show_stats(void);
int app_search(const char *query, Result out[], int max, int *n);
int app_linear_search(const char *query, Result out[], int max, int *n);
int app_index_search(const char *query, Result out[], int max, int *n);
int app_doc_count(void);
int app_term_count(void);

#endif
