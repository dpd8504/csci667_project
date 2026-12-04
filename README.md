## Mathematical Explanation

| Symbol | Meaning |
|---|---|
| $n$ | Number of inserted keys |
| $m$ | Total number of bits |
| $k$ | Number of hash positions per key |
| $b$ | Number of bits per block |
| $B = m/b$ | Number of blocks |

All configurations use the same total number of bits $m$ and hash positions $k$.

### Standard Bloom Filter

Each hash selects one of the $m$ bits uniformly. Therefore, the probability that one hash avoids a particular bit is $1-1/m$. Inserting $n$ keys produces $kn$ hash selections, giving

$$
P(\text{bit is zero})=\left(1-\frac{1}{m}\right)^{kn}.
$$

Subtracting this probability from 1 gives the probability that the bit is set. An absent key produces a false positive when all $k$ queried positions are set. Treating their occupancies as independent gives

$$
f_{\text{standard}}
\approx
\left[1-\left(1-\frac{1}{m}\right)^{kn}\right]^k
\approx
\left(1-e^{-kn/m}\right)^k.
$$

The second approximation uses $(1-1/m)^{kn}\approx e^{-kn/m}$. Because bit occupancies are not completely independent, this is not an exact finite-size false-positive formula.

Increasing $k$ checks more positions, but also fills the filter faster during insertion. Minimizing the approximate false-positive rate with respect to $k$ balances these effects:

$$
k_{\text{optimal}}\approx\frac{m}{n}\ln 2.
$$

At this value, approximately half the bits are set. Since $k$ must be an integer, a nearby integer is used.

### Blocked Bloom Filter

Each inserted key independently chooses one of the $B$ blocks. For any particular block, each key has probability $1/B$ of being assigned to it. Its key count therefore follows a binomial distribution:

$$
X\sim\operatorname{Binomial}\left(n,\frac{1}{B}\right).
$$

Using the binomial mean $np$ and variance $np(1-p)$ gives

$$
E[X]=\lambda=\frac{n}{B},
$$

$$
\operatorname{Var}(X)=\lambda\left(1-\frac{1}{B}\right).
$$

Given that a block contains $x$ keys, it behaves like a smaller Bloom filter with $b$ bits and $kx$ hash selections. Substituting these values into the standard approximation gives

$$
f(x)\approx
\left[1-\left(1-\frac{1}{b}\right)^{kx}\right]^k.
$$

Blocks receive different numbers of keys, so the overall false-positive prediction must account for every possible load. By the law of total probability, we weight each conditional rate by the probability of that load:

$$
f_{\text{blocked}}
\approx
\sum_{x=0}^{n}P(X=x)
\left[1-\left(1-\frac{1}{b}\right)^{kx}\right]^k.
$$

The binomial probability used in this sum is

$$
P(X=x)=
\binom{n}{x}
\left(\frac{1}{B}\right)^x
\left(1-\frac{1}{B}\right)^{n-x}.
$$

Here, $\binom{n}{x}$ counts the ways to choose which $x$ keys enter the block; the remaining factors give the probability that those keys enter it and all other keys do not.

The code approximates the sum using a wide central window of the binomial distribution, checks the endpoint weights, and normalizes the retained weights.

At fixed $m$ and $n$, smaller blocks mean more blocks and greater relative load variation. Overloaded blocks often increase false positives at typical operating loads. However, this is not a universal consequence of Jensen’s inequality, because $f(x)$ is not convex everywhere.

As blocks become larger, relative load imbalance decreases, and accuracy tends toward that of the standard filter. When there is only one block, the two schemes coincide.

### Prediction from Actual Bit Occupancy

Let $s_j$ be the actual number of set bits in block $j$. A uniformly selected position in that block is set with probability $s_j/b$. With $k$ independent query positions, the probability that all are set is $(s_j/b)^k$.

Since a query selects each block with probability $1/B$, averaging over the blocks gives

$$
f_{\text{occupancy}}
=
\frac{1}{B}
\sum_{j=1}^{B}
\left(\frac{s_j}{b}\right)^k.
$$

For a standard Bloom filter with $s$ total set bits, the same reasoning gives

$$
f_{\text{occupancy, standard}}
=
\left(\frac{s}{m}\right)^k.
$$

Conditional on the stored bit array, these expressions are exact under independent, uniform query hashes that sample positions with replacement. Unlike the load-based approximation, they use the actual resulting occupancy rather than estimating it from the number of inserted keys.

### Space, Running Time, and Cache Locality

Both schemes use **$O(m)$ bits of storage** because they maintain a bit array of size $m$. Each insertion or lookup examines at most $k$ positions, giving **$O(k)$ worst-case work per operation**, excluding the cost of hashing the input key. Negative queries can stop at the first zero bit.

A standard insertion may access $k$ distant memory regions, whereas a blocked insertion keeps its bit-array accesses within $b/8$ bytes. This can improve cache locality, although Python interpreter overhead and hashing costs may hide the benefit.

Python’s `bytearray` is not guaranteed to be aligned to cache-line boundaries, so a 64-byte block may straddle two physical cache lines. The benchmark does not directly measure cache misses, and small filters may fit entirely in cache. Larger `--items` values can help explore the effects of increasing filter size.

The CSV field `memory_bytes` counts only the bit array. It excludes Python object overhead, benchmark keys, and diagnostic data. Timing results are machine-specific.

### Python vs. C Efficiency

We compared the Python implementation with the corrected C implementation using **1,000,000 inserted keys**, **100,000 absent queries**, **7 hash positions per key**, and **512-bit blocks**. Both programs ran on the same machine, and timings are medians across three trials. Timings include hashing.

| Implementation | Insertion (ns/key) | Present Lookup (ns/key) | Absent Lookup (ns/key) | False-Positive Rate |
|---|---:|---:|---:|---:|
| Python standard | 4,022 | 3,778 | 2,912 | 0.817% |
| C standard | 150.901 | 138.267 | 113.489 | 0.736% |
| Python blocked | 4,359 | 4,091 | 3,197 | 0.997% |
| C blocked | 107.191 | 93.169 | 100.330 | 3.593% |

Speedup is calculated as:

$$\text{Speedup}=\frac{T_{\text{Python}}}{T_{\text{C}}}$$

| C Speedup over Python | Insertion | Present Lookup | Absent Lookup |
|---|---:|---:|---:|
| Standard filter | 26.7× | 27.3× | 25.7× |
| Blocked filter | 40.7× | 43.9× | 31.9× |

C was substantially faster for every operation. Compiled C avoids much of the interpreter and object-handling overhead associated with Python loops and bit operations. However, the implementations also use different hashing methods: Python uses SHAKE-256, while C uses FNV-1a with double hashing. The speedups therefore reflect both implementation and hashing differences, rather than programming language alone.

Within C, blocking improved insertion speed by approximately **1.41×**, present lookups by **1.48×**, and absent lookups by **1.13×**. In this Python run, blocking was slightly slower than the standard filter.

The speed improvements also come with an accuracy tradeoff. The C blocked filter had a **3.593%** false-positive rate, compared with **0.997%** for Python’s blocked filter. Differences in hash distribution and correlations warrant further investigation. All inserted-key checks passed with zero false negatives.