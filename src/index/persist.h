#ifndef PERSIST_H
#define PERSIST_H

#include "file.h"
#include "index.h"

#define DEFAULT_INDEX_FILE "index.dat"

// Save collection metadata and inverted index to binary file `path`.
// Errors: -1 => I/O or invalid args; -2 => string too long.
int index_save(const char *path, const char *root,
               const FileEntry files[], const size_t doc_words[], size_t file_count,
               size_t total_words, const Index *index);

// Load collection metadata and inverted index from binary file `path`.
// Errors: -1 => open failed / invalid args; -2 => OOM; -3 => invalid/truncated file.
int index_load(const char *path, char **root,
               FileEntry *files[], size_t *doc_words[], size_t *file_count,
               size_t *total_words, Index *index);

#endif
