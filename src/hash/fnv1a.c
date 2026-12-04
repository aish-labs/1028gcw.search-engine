#include "fnv1a.h"
#include <stdio.h>

static uint64_t fnv1a_update(uint64_t h, const unsigned char *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        h ^= data[i];
        h *= 1099511628211ULL;
    }
    return h;
}

int fnv1a_file(const char *path, uint64_t *hash) {
    if (!path || !hash) return -1;

    FILE *file = fopen(path, "rb");
    if (!file) return -1;

    uint64_t h = 14695981039346656037ULL;

    // Include path and its NUL separator so identical contents at different paths don't collide.
    for (const unsigned char *p = (const unsigned char *)path; ; p++) {
        h ^= *p;
        h *= 1099511628211ULL;
        if (*p == '\0') break;
    }

    unsigned char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, file)) > 0) {
        h = fnv1a_update(h, buf, n);
    }

    int err = ferror(file);
    fclose(file);
    if (err) return -1;

    *hash = h;
    return 0;
}
