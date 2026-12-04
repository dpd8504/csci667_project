#ifndef BLOOM_H_
#define BLOOM_H_

typedef struct bfStruct *BloomStruct;

#include <stdbool.h>
#include <stddef.h>

BloomStruct bf_create(size_t size, size_t hashes);
void bf_insert(BloomStruct bf, const char* element);
bool bf_lookup(BloomStruct bf, const char* element);
void bf_clear(BloomStruct bf);
void bf_destroy(BloomStruct bf);

#endif