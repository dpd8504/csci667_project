#include <stdlib.h>
#include <assert.h>
#include "bloom.h"
#include "hash.h"

struct bfStruct {
    unsigned char* bits;    // the bit array
    size_t size;            // number of bits
    size_t hashes;          // number of hash functions
};

BloomStruct bf_create(size_t size, size_t hashes) {
    BloomStruct bf = malloc(sizeof(struct bfStruct));
    assert(bf != NULL);
    assert(size % sizeof(unsigned char) == 0);
    bf->size = size;
    bf->hashes = hashes;
    bf->bits = (unsigned char*) malloc(size);
    assert(bf->bits != NULL);
    return bf;
}

void bf_insert(BloomStruct bf, const char* element) {
    uint64_t fnv_output = fnv_1a(element);
    uint32_t a = (uint32_t)(fnv_output >> 32) & 0xFFFFFFFF;
    uint32_t b = (uint32_t)fnv_output & 0xFFFFFFFF;
    uint32_t hash;
    size_t ch_size = sizeof(unsigned char);
    for(size_t i = 0; i < bf->hashes; i++) {
        hash = (a + b * i) % bf->size;
        bf->bits[hash / ch_size] |= 1 << (hash % ch_size);
    }
}

bool bf_lookup(BloomStruct bf, const char* element) {
    uint64_t fnv_output = fnv_1a(element);
    uint32_t a = (uint32_t)(fnv_output >> 32) & 0xFFFFFFFF;
    uint32_t b = (uint32_t)fnv_output & 0xFFFFFFFF;
    uint32_t hash;
    size_t ch_size = sizeof(unsigned char);
    for(size_t i = 0; i < bf->hashes; i++) {
        hash = (a + b * i) % bf->size;
        if(!(bf->bits[hash / ch_size] & (1 << (hash % ch_size)))) {
            return false;
        }
    }
    return true;
}

void bf_clear(BloomStruct bf) {
    size_t size = bf->size / sizeof(unsigned char);
    for (size_t i = 0; i < size; i++) {
        bf->bits[i] = 0;
    }
}

void bf_destroy(BloomStruct bf) {
    free(bf->bits);
    free(bf);
}
