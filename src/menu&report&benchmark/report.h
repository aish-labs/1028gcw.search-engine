#ifndef REPORT_H
#define REPORT_H

#include "app.h"

void print_results(const Result r[], int n);
int write_txt(const char *query, const Result r[], int n, int docs, int terms);
int write_csv(const Result r[], int n);

#endif
