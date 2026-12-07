#ifndef ENGINE_H
#define ENGINE_H

#include "index/file.h"
#include "index/index.h"

#include <stddef.h>
#include <stdint.h>

typedef struct SearchResult {
    size_t rank;
    size_t score;
    uint64_t doc_id;
    const char *path;
} SearchResult;

typedef struct Engine {
    char *root;
    FileEntry *files;
    size_t file_count;
    size_t *doc_words;
    size_t total_words;
    Index index;
    int index_built;
} Engine;

/* Initialize or release all heap resources held by an Engine instance. */
void engine_init(Engine *engine);
void engine_free(Engine *engine);

/* Load .txt files under root. If index.dat matches all loaded paths and
 * FNV-1a hashes, the cached index is reused automatically (index_built = 1).
 * Returns 0 on success, -1 on open/invalid args, -2 if no .txt files exist,
 * or -3 on allocation failure. */
int engine_load_collection(Engine *engine, const char *root);

/* Build (or rebuild) the inverted index and save it to index.dat.
 * Returns 0 on success, -1 if no collection is loaded, or -2 on out of memory. */
int engine_build_index(Engine *engine, size_t *skipped);

/* Run multi-term OR search over the built index (top_k == 0 returns all matches).
 * Caller must free(*out). Returns 0 on success, -1 if invalid or unbuilt,
 * or -2 on allocation failure. */
int engine_search(const Engine *engine, const char *query, size_t top_k,
                  SearchResult *out[], size_t *count);

/* Estimate heap memory in bytes currently held by the engine and index. */
size_t engine_memory_bytes(const Engine *engine);

#endif
