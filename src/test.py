import random, string
from filters import BloomFilter, BlockedBloomFilter

def rand_key():
    return "".join(random.choices(string.ascii_letters, k=12))

n, m, k = 100000, 960000, 7
added = [rand_key() for _ in range(n)]
others = [rand_key() for _ in range(n)]

for name, f in [("regular", BloomFilter(m, k))] + \
               [(f"blocked-{B}", BlockedBloomFilter(m, k, B)) for B in (64, 128, 256, 512, 1024)]:
    for key in added:
        f.add(key)
    fp = sum(f.might_contain(key) for key in others) / len(others)
    print(f"{name:12s} false-positive rate = {fp:.4f}")