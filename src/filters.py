import hashlib

def _hashes(key, n=3):
    digest = hashlib.blake2b(key.encode(), digest_size=8 * n).digest()
    return [int.from_bytes(digest[8*i:8*i+8], "big") for i in range(n)]

class BloomFilter:
    def __init__(self, m, k):
        self.m = m
        self.k = k
        self.bits = bytearray(m)

    def positions(self, key):
        h1, h2, _ = _hashes(key)
        return [(h1 + i * h2) % self.m for i in range(self.k)]

    def add(self, key):
        for p in self.positions(key):
            self.bits[p] = 1

    def might_contain(self, key):
        return all(self.bits[p] for p in self.positions(key))


class BlockedBloomFilter:
    def __init__(self, m, k, block_size):
        self.k = k
        self.B = block_size
        self.num_blocks = m // block_size
        self.bits = bytearray(self.num_blocks * block_size)

    def positions(self, key):
        h1, h2, h3 = _hashes(key)
        # pick a block
        block = h1 % self.num_blocks
        start = block * self.B
        return [start + (h2 + i * h3) % self.B
                for i in range(self.k)]

    def add(self, key):
        for p in self.positions(key):
            self.bits[p] = 1

    def might_contain(self, key):
        return all(self.bits[p] for p in self.positions(key))