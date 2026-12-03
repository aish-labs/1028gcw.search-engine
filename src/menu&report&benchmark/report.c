#include "report.h"

#include <stdio.h>
#include <string.h>

void print_results(const Result r[], int n)
{
    int i;

    printf("\nRank  Score  Doc ID            Path\n");
    if (n == 0) {
        printf("(no results)\n");
        return;
    }
    for (i = 0; i < n; i++) {
        printf("%4d  %5d  %016llx  %s\n",
               r[i].rank, r[i].score,
               (unsigned long long)r[i].doc_id, r[i].path);
    }
}

int write_txt(const char *query, const Result r[], int n, int docs, int terms)
{
    FILE *f;
    int i;

    f = fopen("report.txt", "w");
    if (f == NULL) {
        perror("report.txt");
        return -1;
    }

    fprintf(f, "Query: %s\n", query);
    fprintf(f, "Documents: %d   Terms: %d\n\n", docs, terms);
    fprintf(f, "Rank  Score  Doc ID            Path\n");

    for (i = 0; i < n; i++) {
        fprintf(f, "%4d  %5d  %016llx  %s\n",
                r[i].rank, r[i].score,
                (unsigned long long)r[i].doc_id, r[i].path);
    }

    fclose(f);
    return 0;
}

int write_csv(const Result r[], int n)
{
    FILE *f;
    int i;
    const char *p;

    f = fopen("report.csv", "w");
    if (f == NULL) {
        perror("report.csv");
        return -1;
    }

    fprintf(f, "rank,score,doc_id,path\n");

    for (i = 0; i < n; i++) {
        fprintf(f, "%d,%d,%016llx,\"",
                r[i].rank, r[i].score,
                (unsigned long long)r[i].doc_id);

        for (p = r[i].path; *p != '\0'; p++) {
            if (*p == '"') {
                fputc('"', f);
            }
            fputc(*p, f);
        }
        fprintf(f, "\"\n");
    }

    fclose(f);
    return 0;
}
