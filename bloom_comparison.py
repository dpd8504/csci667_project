#!/usr/bin/env python3
"""Bloom filters versus blocked Bloom filters"""

import argparse
import csv
import hashlib
import math
import platform
import random
import statistics
import struct
import time
from collections import Counter
from pathlib import Path




class BloomFilter:
    """Packed standard Bloom filter for bytes keys; supports add and `key in f`."""

    def __init__(self, num_bits, num_hashes, seed=0):
        if num_bits < 8 or num_bits % 8 or num_hashes < 1:
            raise ValueError("num_bits must be a positive multiple of 8; hashes >= 1")
        self.num_bits = num_bits
        self.num_hashes = num_hashes
        self.bits = bytearray(num_bits // 8)
        self.salt = str(seed).encode() + b":"
        self.unpack = struct.Struct("<" + "Q" * (num_hashes + 1))

    def hash_words(self, key):
        return self.unpack.unpack(
            hashlib.shake_256(self.salt + key).digest(self.unpack.size))

    def positions(self, key):
        # Generate the same extra word as the blocked version for fair hashing cost.
        return (h % self.num_bits for h in self.hash_words(key)[1:])

    def add(self, key):
        for position in self.positions(key):
            self.bits[position >> 3] |= 1 << (position & 7)

    def __contains__(self, key):
        for position in self.positions(key):
            if not self.bits[position >> 3] & (1 << (position & 7)):
                return False
        return True


class BlockedBloomFilter(BloomFilter):
    """The first hash chooses a block; all k bit hashes stay inside it."""

    def __init__(self, num_bits, num_hashes, block_bits=512, seed=0):
        super().__init__(num_bits, num_hashes, seed)
        if block_bits < 8 or block_bits % 8 or num_bits % block_bits:
            raise ValueError("block_bits must be byte-aligned and divide num_bits")
        self.block_bits = block_bits
        self.num_blocks = num_bits // block_bits

    def positions(self, key):
        words = self.hash_words(key)
        base = (words[0] % self.num_blocks) * self.block_bits
        return (base + h % self.block_bits for h in words[1:])


def load_fpr(x, bits, k):
    return (-math.expm1(k * x * math.log1p(-1.0 / bits))) ** k


def predicted_fpr(n, m, k, block_bits=None):
    """Approximate bit independence, averaged over binomial block loads."""
    if block_bits is None or block_bits == m:
        return load_fpr(n, m, k)
    blocks = m // block_bits
    p = 1.0 / blocks
    mean = n * p
    radius = math.ceil(12 * math.sqrt(mean * (1 - p)) + 40)
    low, high = max(0, int(mean) - radius), min(n, int(mean) + radius)
    # Relative probabilities from the mode avoid factorial overflow/cancellation.
    mode = min(n, int((n + 1) * p))
    weights = {mode: 1.0}
    weight = 1.0
    for x in range(mode, high):
        weight *= (n - x) / (x + 1) * p / (1 - p)
        weights[x + 1] = weight
    weight = 1.0
    for x in range(mode, low, -1):
        weight *= x / (n - x + 1) * (1 - p) / p
        weights[x - 1] = weight
    total = math.fsum(weights.values())
    # Endpoint mass provides a practical truncation check for this unimodal PMF.
    if low > 0 and weights[low] / total > 1e-12:
        raise ArithmeticError("Lower binomial tail was truncated too early")
    if high < n and weights[high] / total > 1e-12:
        raise ArithmeticError("Upper binomial tail was truncated too early")
    return math.fsum(w * load_fpr(x, block_bits, k)
                     for x, w in weights.items()) / total


POPCOUNT = tuple(bin(i).count("1") for i in range(256))


def diagnostics(f, keys):
    """Outside timed sections; do not inflate the filter with persistent counters."""
    b = getattr(f, "block_bits", f.num_bits)
    width = b // 8
    counts = [sum(POPCOUNT[v] for v in f.bits[i:i + width])
              for i in range(0, len(f.bits), width)]
    occupancy_fpr = statistics.mean((s / b) ** f.num_hashes for s in counts)
    blocks = len(counts)
    if blocks == 1:
        cv = 0.0
    else:
        loads = Counter(f.hash_words(key)[0] % blocks for key in keys)
        mean = len(keys) / blocks
        variance = sum(x * x for x in loads.values()) / blocks - mean * mean
        cv = math.sqrt(max(0, variance)) / mean
    return occupancy_fpr, sum(counts) / f.num_bits, cv


def run_trial(f, inserted, absent):
    start = time.perf_counter()
    for key in inserted:
        f.add(key)
    insert_seconds = time.perf_counter() - start
    start = time.perf_counter()
    positives = sum(key in f for key in inserted)
    hit_seconds = time.perf_counter() - start
    if positives != len(inserted):
        raise AssertionError("False negative: implementation is incorrect")
    start = time.perf_counter()
    false_positives = sum(key in f for key in absent)
    miss_seconds = time.perf_counter() - start
    occupancy, fill, cv = diagnostics(f, inserted)
    return dict(insert_ns=insert_seconds * 1e9 / len(inserted),
                hit_ns=hit_seconds * 1e9 / len(inserted),
                miss_ns=miss_seconds * 1e9 / len(absent),
                false_positives=false_positives,
                measured_fpr=false_positives / len(absent),
                occupancy_fpr=occupancy, fill_fraction=fill, load_cv=cv,
                false_negatives=len(inserted) - positives)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--items", type=int, default=50000)
    parser.add_argument("--queries", type=int, default=100000,
                        help="number of known-absent queries per trial")
    parser.add_argument("--bits-per-item", type=float, default=10)
    parser.add_argument("--hashes", type=int, default=None)
    parser.add_argument("--blocks", type=int, nargs="+",
                        default=[64, 128, 256, 512, 1024, 4096], help="block sizes in bits")
    parser.add_argument("--trials", type=int, default=3)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--csv", type=Path, default=Path("bloom_results.csv"))
    args = parser.parse_args()
    if min(args.items, args.queries, args.trials) < 1:
        parser.error("items, queries, and trials must be positive")
    if not math.isfinite(args.bits_per_item) or args.bits_per_item <= 0:
        parser.error("bits-per-item must be finite and positive")
    if args.hashes is not None and args.hashes < 1:
        parser.error("hashes must be positive")
    if any(b < 8 or b % 8 for b in args.blocks):
        parser.error("block sizes must be positive multiples of 8")
    sizes = sorted(set(args.blocks))
    alignment = math.lcm(*sizes)
    requested = math.ceil(args.items * args.bits_per_item)
    m = math.ceil(requested / alignment) * alignment
    k = args.hashes if args.hashes is not None else max(1, round(m / args.items * math.log(2)))
    print(f"Python {platform.python_version()} | {platform.platform()}")
    print(f"n={args.items:,}; absent queries={args.queries:,}; trials={args.trials}")
    print(f"m={m:,} bits ({m//8:,} bytes); actual bits/item={m/args.items:.4f}; k={k}")
    print("Total bits rounded UP to a common multiple of every block size.")
    print("Times include hashing; lower ns/op is better. FPR values are percentages.")
    inserted = [f"insert:{i}".encode() for i in range(args.items)]
    absent = [f"absent:{i}".encode() for i in range(args.queries)]
    configs = [None] + sizes
    predictions = {b: predicted_fpr(args.items, m, k, b) for b in configs}
    rows = []
    # Small warmup, separate from measured filters.
    warm = BloomFilter(8192, k, args.seed)
    run_trial(warm, inserted[:min(1000, len(inserted))], absent[:min(1000, len(absent))])
    for trial in range(args.trials):
        seed = args.seed + trial
        order = configs.copy()
        random.Random(seed).shuffle(order)
        for b in order:
            f = (BloomFilter(m, k, seed) if b is None
                 else BlockedBloomFilter(m, k, b, seed))
            result = run_trial(f, inserted, absent)
            rows.append(dict(trial=trial + 1, seed=seed,
                             scheme="standard" if b is None else "blocked",
                             block_bits=b or 0, total_bits=m, memory_bytes=m // 8,
                             items=args.items, queries=args.queries, hashes=k,
                             predicted_fpr=predictions[b], **result))
            del f
        print(f"Completed trial {trial + 1}/{args.trials}", flush=True)
    print("\nMedian times; mean FPR across trials (SD is between-trial variation):")
    print(f"{'Filter':<16} {'Add ns':>9} {'Hit ns':>9} {'Miss ns':>9} "
          f"{'FPR %':>8} {'SD pp':>8} {'Model %':>8} {'Occ. %':>8} {'Load CV':>8}")
    for b in configs:
        group = [r for r in rows if r['block_bits'] == (b or 0)]
        label = "Standard" if b is None else f"Blocked {b}b"
        med = [statistics.median(r[field] for r in group)
               for field in ('insert_ns', 'hit_ns', 'miss_ns')]
        rates = [r['measured_fpr'] for r in group]
        sd = statistics.stdev(rates) * 100 if len(rates) > 1 else float('nan')
        print(f"{label:<16} {med[0]:9.0f} {med[1]:9.0f} {med[2]:9.0f} "
              f"{statistics.mean(rates)*100:8.3f} {sd:8.3f} {predictions[b]*100:8.3f} "
              f"{statistics.mean(r['occupancy_fpr'] for r in group)*100:8.3f} "
              f"{statistics.mean(r['load_cv'] for r in group):8.3f}")
    args.csv.parent.mkdir(parents=True, exist_ok=True)
    with args.csv.open('w', newline='', encoding='utf-8') as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print(f"\nPer-trial results saved to {args.csv.resolve()}")
    print("All inserted-key checks passed: zero false negatives.")
    print("Occ. = prediction from actual bit occupancy. SD pp = percentage points.")


if __name__ == "__main__":
    main()
