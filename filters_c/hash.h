#ifndef HASH_H_
#define HASH_H_

#include <stdint.h>

// constants for generating 64-bit value with FNV-1a:
#define FNV_PRIME 1099511628211
#define FNV_OFFSET_BASIS 14695981039346656037ULL

uint64_t fnv_1a(const char* str);

#endif