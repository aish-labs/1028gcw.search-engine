#ifndef PERSIST_H
#define PERSIST_H

#include "file.h"
#include "index.h"

#define DEFAULT_INDEX_FILE "index.dat"

// Save file list and index data to a binary file.
//
// Errors:
//   -1 => invalid arguments or file write failed.
//
int index_save(const char *path, const char *root,
               const FileEntry files[], const size_t doc_words[], size_t file_count,
               size_t total_words, const Index *index);

// Load file list and index data from a binary file.
//
// Errors:
//   -1 => invalid arguments or file open failed;
//   -2 => memory allocation failed;
//   -3 => bad file format or file read failed.
//
int index_load(const char *path, char **root,
               FileEntry *files[], size_t *doc_words[], size_t *file_count,
               size_t *total_words, Index *index);

#endif
