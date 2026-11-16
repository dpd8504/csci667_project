#include <stdlib.h>
#include <assert.h>
#include "blocked.h"
#include "hash.h"

// a 512 bit block
typedef struct Block {
    uint64_t bits[8];
} Block;

struct bbfStruct {
    Block* blocks;          // the array of blocks
    size_t hashes;          // number of hash functions
    size_t num_blocks;      // number of blocks
};

BlockedStruct bbf_create(size_t blocks, size_t hashes) {
    BlockedStruct bbf = malloc(sizeof(struct bbfStruct));
    assert(bbf != NULL);
    bbf->num_blocks = blocks;
    bbf->hashes = hashes;
    bbf->blocks = (Block*) malloc(sizeof(Block) * blocks);
    assert(bbf->blocks != NULL);
    return bbf;
}

void bbf_insert(BlockedStruct bbf, const char* element) {
    uint64_t fnv_output = fnv_1a(element);
    uint32_t a = (uint32_t)(fnv_output >> 32) & 0xFFFFFFFF;
    uint32_t b = (uint32_t)fnv_output & 0xFFFFFFFF;
    uint32_t hash = a % bbf->num_blocks; // initially i set to 0
    Block* block = &(bbf->blocks[hash]);
    for(size_t i = 1; i < bbf->hashes; i++) {
        hash = (a + b * i) % 512;
        block->bits[hash / 64] |= 1 << (hash % 64);
    }
}

bool bbf_lookup(BlockedStruct bbf, const char* element) {
    uint64_t fnv_output = fnv_1a(element);
    uint32_t a = (uint32_t)(fnv_output >> 32) & 0xFFFFFFFF;
    uint32_t b = (uint32_t)fnv_output & 0xFFFFFFFF;
    uint32_t hash = a % bbf->num_blocks; // initially i set to 0
    Block* block = &(bbf->blocks[hash]);
    for(size_t i = 1; i < bbf->hashes; i++) {
        hash = (a + b * i) % 512;
        if(!(block->bits[hash / 64] & (1 << (hash % 64)))) {
            return false;
        }
    }
    return true;
}

void bbf_clear(BlockedStruct bbf) {
    for (int i = 0; i < bbf->num_blocks; i++) {
        for (int j = 0; j < 8; j++) {
            bbf->blocks[i].bits[j] = 0;
        }
    }
}

void bbf_destroy(BlockedStruct bbf) {
    free(bbf->blocks);
    free(bbf);
}
