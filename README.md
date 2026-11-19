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

We compared the Python implementation with an alternate C implementation using **1,000,000 inserted keys**, **100,000 absent queries**, **7 hash positions per key**, and **512-bit blocks**. Both programs ran on the same machine, and timings were reported as medians across three trials.

| Implementation | Insertion (ns/key) | Present Lookup (ns/key) | Absent Lookup (ns/key) | False-Positive Rate |
|---|---:|---:|---:|---:|
| Python standard | 2,211 | 2,230 | 1,771 | 0.817% |
| C standard | 51.3 | 23.2 | 30.6 | 0.736% |
| Python blocked | 2,542 | 2,486 | 1,919 | 0.997% |
| C blocked | 21.0 | 18.7 | 29.9 | 3.593% |

Speedup is calculated as

$$
\text{Speedup} = \frac{T_{\text{Python}}}{T_{\text{C}}}.
$$

The C standard filter was approximately **43 times faster for insertion**, **96 times faster for present lookups**, and **58 times faster for absent lookups**. The C blocked filter was approximately **121, 133, and 64 times faster**, respectively, than its Python counterpart.

Both implementations perform $O(k)$ work per operation, but their constant costs differ. Compiled C executes loops, integer arithmetic, and bit operations directly as machine instructions. Python adds interpreter and object-handling overhead to these operations.

However, these results compare **two implementations, not just two programming languages**. The Python implementation uses SHAKE-256 to generate hash values, while the C implementation uses FNV-1a with double hashing. Hashing is included in the timings, so differences in hashing cost also contribute to the measured speedups.

The C implementation required corrections before benchmarking: zero-initializing the arrays, fixing bit packing, using a 64-bit shift operand, and ensuring the blocked filter uses all $k$ bit positions. Individual-operation timing was also replaced with batch timing. All inserted-key checks passed after these corrections.

Each corrected filter used **1,250,048 bytes for its bit array**. This excludes stored benchmark keys, object overhead, and diagnostic data, so it does not represent total program memory usage.

Within C, blocking improved insertion speed by approximately **2.44 times** and present-key lookup speed by **1.24 times**, while absent-key lookup times were nearly equal. However, the C blocked filter had a substantially higher false-positive rate than the Python blocked filter: **3.593% versus 0.997%**. This warrants further investigation of the C hash distribution and correlations before treating the implementations as equivalent in accuracy.

These measurements show that the corrected C implementation provides substantially higher throughput, while the Python implementation is useful for experimentation and mathematical analysis. Performance comparisons must account for both execution time and false-positive behavior.