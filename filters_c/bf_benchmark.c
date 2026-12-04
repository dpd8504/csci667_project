/* Batch benchmark: optional arguments are items, absent queries, trials. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "bloom.h"
#include "blocked.h"

static double now(void) {
#ifdef _WIN32
    LARGE_INTEGER counter, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
#endif
}

static size_t positive_number(const char* text) {
    char* end;
    errno = 0;
    unsigned long long value = strtoull(text, &end, 10);
    if (errno || text[0] < '0' || text[0] > '9' || *end ||
        value == 0 || value > SIZE_MAX) {
        fprintf(stderr, "Expected a positive integer: %s\n", text);
        exit(EXIT_FAILURE);
    }
    return (size_t)value;
}

int main(int argc, char** argv) {
    if (argc > 4) {
        fprintf(stderr, "Usage: %s [items] [absent_queries] [trials]\n", argv[0]);
        return EXIT_FAILURE;
    }
    size_t n = argc > 1 ? positive_number(argv[1]) : 1000000;
    size_t q = argc > 2 ? positive_number(argv[2]) : 100000;
    size_t trials = argc > 3 ? positive_number(argv[3]) : 3;
    if (n > (SIZE_MAX - 511) / 10 || n > SIZE_MAX / 32 || q > SIZE_MAX / 32) {
        fprintf(stderr, "Requested size is too large.\n");
        return EXIT_FAILURE;
    }
    size_t m = ((n * 10 + 511) / 512) * 512;
    size_t k = 7;
    char (*keys)[32] = malloc(n * sizeof(*keys));
    char (*absent)[32] = malloc(q * sizeof(*absent));
    if (!keys || !absent) {
        fprintf(stderr, "Could not allocate benchmark keys.\n");
        free(keys);
        free(absent);
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < n; i++) snprintf(keys[i], 32, "insert:%zu", i);
    for (size_t i = 0; i < q; i++) snprintf(absent[i], 32, "absent:%zu", i);

    puts("items,queries,trial,scheme,hashes,block_bits,filter_bytes,insert_ns,hit_ns,miss_ns,false_positives,fpr_percent,false_negatives");
    for (size_t trial = 0; trial < trials; trial++) {
        for (size_t j = 0; j < 2; j++) {
            int blocked = (int)((j + trial) % 2);
            size_t hits = 0, fp = 0;
            double start, added, found, missed;
            if (blocked) {
                BlockedStruct f = bbf_create(m / 512, k);
                start = now();
                for (size_t i = 0; i < n; i++) bbf_insert(f, keys[i]);
                added = now();
                for (size_t i = 0; i < n; i++) hits += bbf_lookup(f, keys[i]);
                found = now();
                for (size_t i = 0; i < q; i++) fp += bbf_lookup(f, absent[i]);
                missed = now();
                bbf_destroy(f);
            } else {
                BloomStruct f = bf_create(m, k);
                start = now();
                for (size_t i = 0; i < n; i++) bf_insert(f, keys[i]);
                added = now();
                for (size_t i = 0; i < n; i++) hits += bf_lookup(f, keys[i]);
                found = now();
                for (size_t i = 0; i < q; i++) fp += bf_lookup(f, absent[i]);
                missed = now();
                bf_destroy(f);
            }
            printf("%zu,%zu,%zu,%s,%zu,%d,%zu,%.3f,%.3f,%.3f,%zu,%.6f,%zu\n",
                   n, q, trial + 1, blocked ? "blocked" : "standard", k,
                   blocked ? 512 : 0, m / 8, (added - start) * 1e9 / n,
                   (found - added) * 1e9 / n, (missed - found) * 1e9 / q,
                   fp, 100.0 * fp / q, n - hits);
            if (hits != n) {
                fprintf(stderr, "ERROR: false negatives detected.\n");
                free(keys);
                free(absent);
                return EXIT_FAILURE;
            }
        }
    }
    free(keys);
    free(absent);
    return EXIT_SUCCESS;
}
