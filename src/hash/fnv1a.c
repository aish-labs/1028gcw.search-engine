#include "fnv1a.h"
#include <stdio.h>

static uint64_t fnv1a_update(uint64_t hash_value, const unsigned char *data, size_t length) {
    for (size_t i = 0; i < length; i++) {
        hash_value ^= data[i];
        hash_value *= 1099511628211ULL;
    }
    return hash_value;
}

int fnv1a_file(const char *path, uint64_t *hash) {
    if (!path || !hash) return -1;

    FILE *file = fopen(path, "rb");
    if (!file) return -1;

    uint64_t hash_value = 14695981039346656037ULL;

    // hash path and '\0' first so files with same content in different paths get different hashes
    for (const unsigned char *ch = (const unsigned char *)path; ; ch++) {
        hash_value ^= *ch;
        hash_value *= 1099511628211ULL;
        if (*ch == '\0') break;
    }

    unsigned char buffer[65536];
    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof buffer, file)) > 0) {
        hash_value = fnv1a_update(hash_value, buffer, bytes_read);
    }

    int has_error = ferror(file);
    fclose(file);
    if (has_error) return -1;

    *hash = hash_value;
    return 0;
}
