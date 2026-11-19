#include "hash.h"

uint64_t fnv_1a(const char* str) {
    uint64_t hash = FNV_OFFSET_BASIS;
    int i = 0;
    while(str[i]) {
        hash ^= (unsigned char)str[i];
        hash *= FNV_PRIME;
        i++;
    }
    return hash;
}
