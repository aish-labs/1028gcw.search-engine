#ifndef FNV1A_H
#define FNV1A_H

#include <stdint.h>

// The hash algorithm used to generate document IDs and detect file changes.
//
// File hash returns via `hash`.
//
// Errors:
//   -1 => invalid arguments or file read failed.
//
int fnv1a_file(const char *path, uint64_t *hash);

#endif
