#ifndef REPORT_H
#define REPORT_H

#include "engine.h"

#define DEFAULT_REPORT_TXT "report.txt"
#define DEFAULT_REPORT_CSV "report.csv"

/* Print ranked search results or collection/index statistics to stdout. */
void report_print_results(const SearchResult results[], size_t count);
void report_print_stats(const Engine *engine, size_t preview_limit);

/* Write collection statistics (and optional search results) to a text report.
 * Returns 0 on success or -1 on error. */
int report_write_txt(const char *path, const Engine *engine,
                     const char *query, const SearchResult results[], size_t count);

/* Write ranked search results to a CSV file with escaped paths.
 * Returns 0 on success or -1 on error. */
int report_write_csv(const char *path, const SearchResult results[], size_t count);

#endif
