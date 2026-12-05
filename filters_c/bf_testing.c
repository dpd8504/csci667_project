#include <stdio.h>
#include <time.h>
#include "bloom.h"
#include "blocked.h"

// macros for regular and blocked bloom filter params
#define ARRAY_SIZE 65536
#define NUM_BLOCKS 128
#define NUM_HASHES 20

void bf_insert_time(BloomStruct bf, const char* element) {
    clock_t start = clock();
    bf_insert(bf, element);
    clock_t end = clock();
    double elapsed = ((double)(end - start)) / CLOCKS_PER_SEC;
    printf("'%s' was inserted into the bloom filter. Elapsed time: %f seconds\n", 
        element, elapsed);
}

void bf_lookup_time(BloomStruct bf, const char* element) {
    clock_t start = clock();
    bool found = bf_lookup(bf, element);
    clock_t end = clock();
    double elapsed = ((double)(end - start)) / CLOCKS_PER_SEC;
    printf("'%s' was%sfound in the bloom filter. Elapsed time: %f seconds\n", 
        element, found ? " " : " not ", elapsed);
}

void bbf_insert_time(BlockedStruct bbf, const char* element) {
    clock_t start = clock();
    bbf_insert(bbf, element);
    clock_t end = clock();
    double elapsed = ((double)(end - start)) / CLOCKS_PER_SEC;
    printf("'%s' was inserted into the blocked bloom filter. Elapsed time: %f seconds\n", 
        element, elapsed);
}

void bbf_lookup_time(BlockedStruct bbf, const char* element) {
    clock_t start = clock();
    bool found = bbf_lookup(bbf, element);
    clock_t end = clock();
    double elapsed = ((double)(end - start)) / CLOCKS_PER_SEC;
    printf("'%s' was%sfound in the blocked bloom filter. Elapsed time: %f seconds\n", 
        element, found ? " " : " not ", elapsed);
}

int bbf_main() {
    BloomStruct bf = bf_create(ARRAY_SIZE, NUM_HASHES);
    BlockedStruct bbf = bbf_create(NUM_BLOCKS, NUM_HASHES);

    // should find "Hello", but not "Goodbye"
    bf_insert_time(bf, "Hello");
    bf_lookup_time(bf, "Hello");
    bf_lookup_time(bf, "Goodbye");

    bbf_insert_time(bbf, "Hello");
    bbf_lookup_time(bbf, "Hello");
    bbf_lookup_time(bbf, "Goodbye");

    bf_clear(bf);
    bbf_clear(bbf);

    // shouldn't find "Hello" anymore
    bf_lookup_time(bf, "Hello");
    bbf_lookup_time(bbf, "Hello");

    bf_destroy(bf);
    bbf_destroy(bbf);

    return 0;
}