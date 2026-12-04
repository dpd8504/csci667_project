#ifndef BLOCKED_H_
#define BLOCKED_H_

typedef struct bbfStruct *BlockedStruct;

#include <stdbool.h>
#include <stddef.h>

BlockedStruct bbf_create(size_t blocks, size_t hashes);

void bbf_insert(BlockedStruct bbf, const char* element);
bool bbf_lookup(BlockedStruct bbf, const char* element);
void bbf_clear(BlockedStruct bbf);
void bbf_destroy(BlockedStruct bbf);

#endif