# PageForge Lite experiment report

## Experiment results

The CSV contains every numeric result. Ratios are printed to four decimals, matching the simulator. The 48 runs cover the three supplied traces, both indexes for point lookups, and the B+tree for range operations.

### Zipf point trace

| frames | policy | hits | misses | hit_ratio | writebacks |
|---|---|---|---|---|---|
| 32 | lru | 2350 | 2650 | 0.4700 | 0 |
| 32 | clock | 2249 | 2751 | 0.4498 | 0 |
| 32 | lru2 | 2859 | 2141 | 0.5718 | 0 |
| 32 | arc | 2836 | 2164 | 0.5672 | 0 |
| 128 | lru | 3616 | 1384 | 0.7232 | 0 |
| 128 | clock | 3565 | 1435 | 0.7130 | 0 |
| 128 | lru2 | 3803 | 1197 | 0.7606 | 0 |
| 128 | arc | 3793 | 1207 | 0.7586 | 0 |

![Zipf point trace hit ratios](zipf_reads_hit_ratio.png)

### Scan pollution trace

| frames | policy | hits | misses | hit_ratio | writebacks |
|---|---|---|---|---|---|
| 32 | lru | 850 | 1650 | 0.3400 | 0 |
| 32 | clock | 850 | 1650 | 0.3400 | 0 |
| 32 | lru2 | 970 | 1530 | 0.3880 | 0 |
| 32 | arc | 970 | 1530 | 0.3880 | 0 |
| 128 | lru | 850 | 1650 | 0.3400 | 0 |
| 128 | clock | 850 | 1650 | 0.3400 | 0 |
| 128 | lru2 | 970 | 1530 | 0.3880 | 0 |
| 128 | arc | 970 | 1530 | 0.3880 | 0 |

![Scan pollution trace hit ratios](scan_pollution_hit_ratio.png)

### Mixed trace

| frames | policy | hits | misses | hit_ratio | writebacks |
|---|---|---|---|---|---|
| 32 | lru | 1711 | 3789 | 0.3111 | 326 |
| 32 | clock | 1663 | 3837 | 0.3024 | 331 |
| 32 | lru2 | 2277 | 3223 | 0.4140 | 162 |
| 32 | arc | 2270 | 3230 | 0.4127 | 188 |
| 128 | lru | 2475 | 3025 | 0.4500 | 205 |
| 128 | clock | 2394 | 3106 | 0.4353 | 251 |
| 128 | lru2 | 2872 | 2628 | 0.5222 | 88 |
| 128 | arc | 2766 | 2734 | 0.5029 | 187 |

![Mixed trace hit ratios](mixed_hit_ratio.png)

### Point index workload

| index | frames | policy | hits | misses | hit_ratio | writebacks | pages | accesses |
|---|---|---|---|---|---|---|---|---|
| hash | 32 | lru | 9780 | 5052 | 0.6594 | 2347 | 710 | 14832 |
| hash | 32 | clock | 9717 | 5115 | 0.6551 | 2347 | 710 | 14832 |
| hash | 32 | lru2 | 9398 | 5434 | 0.6336 | 2653 | 710 | 14832 |
| hash | 32 | arc | 10128 | 4704 | 0.6828 | 2356 | 710 | 14832 |
| hash | 128 | lru | 11299 | 3533 | 0.7618 | 1753 | 710 | 14832 |
| hash | 128 | clock | 11265 | 3567 | 0.7595 | 1753 | 710 | 14832 |
| hash | 128 | lru2 | 10445 | 4387 | 0.7042 | 1883 | 710 | 14832 |
| hash | 128 | arc | 11442 | 3390 | 0.7714 | 1751 | 710 | 14832 |
| btree | 32 | lru | 18057 | 18602 | 0.4926 | 3541 | 936 | 36659 |
| btree | 32 | clock | 17351 | 19308 | 0.4733 | 3550 | 936 | 36659 |
| btree | 32 | lru2 | 15240 | 21419 | 0.4157 | 3316 | 936 | 36659 |
| btree | 32 | arc | 21564 | 15095 | 0.5882 | 3458 | 936 | 36659 |
| btree | 128 | lru | 27202 | 9457 | 0.7420 | 2769 | 936 | 36659 |
| btree | 128 | clock | 26831 | 9828 | 0.7319 | 2797 | 936 | 36659 |
| btree | 128 | lru2 | 19650 | 17009 | 0.5360 | 2437 | 936 | 36659 |
| btree | 128 | arc | 28998 | 7661 | 0.7910 | 2607 | 936 | 36659 |

![Point workload hash and B+tree hit ratio](idx_point_comparison.png)

### Range index workload

| frames | policy | hits | misses | hit_ratio | writebacks | height | pages | accesses |
|---|---|---|---|---|---|---|---|---|
| 32 | lru | 12196 | 14009 | 0.4654 | 3542 | 6 | 936 | 26205 |
| 32 | clock | 11766 | 14439 | 0.4490 | 3551 | 6 | 936 | 26205 |
| 32 | lru2 | 10503 | 15702 | 0.4008 | 3316 | 6 | 936 | 26205 |
| 32 | arc | 14479 | 11726 | 0.5525 | 3457 | 6 | 936 | 26205 |
| 128 | lru | 17933 | 8272 | 0.6843 | 2771 | 6 | 936 | 26205 |
| 128 | clock | 17626 | 8579 | 0.6726 | 2801 | 6 | 936 | 26205 |
| 128 | lru2 | 13819 | 12386 | 0.5273 | 2435 | 6 | 936 | 26205 |
| 128 | arc | 19500 | 6705 | 0.7441 | 2605 | 6 | 936 | 26205 |

For **Zipf point reads**, the highest single-run hit ratio is lru2 with 128 frames (0.7606); the lowest is clock with 32 frames (0.4498). The per-frame results above show how that ranking changes with capacity.

For **scan pollution**, the highest single-run hit ratio is lru2 with 32 frames (0.3880); the lowest is lru with 32 frames (0.3400). The per-frame results above show how that ranking changes with capacity.

For **mixed trace**, the highest single-run hit ratio is lru2 with 128 frames (0.5222); the lowest is clock with 32 frames (0.3024). The per-frame results above show how that ranking changes with capacity.

For **point-index operations**, the highest single-run hit ratio is arc with 128 frames (0.7910); the lowest is lru2 with 32 frames (0.4157). The per-frame results above show how that ranking changes with capacity.

For **range-index operations**, the highest single-run hit ratio is arc with 128 frames (0.7441); the lowest is lru2 with 32 frames (0.4008). The per-frame results above show how that ranking changes with capacity.

## Policy behavior

**LRU.** LRU follows recent use and has low constant-time update work, but retains no evidence of reuse beyond recency. It scores below LRU-2 and ARC on Zipf reads because a page's frequency is not remembered after it becomes old; on scan pollution, the 0.3400 ratio at both capacities shows one-time scan pages competing with the hot set. On mixed accesses it trails policies that protect repeated pages (0.3111 at 32 and 0.4500 at 128). For idx_point, LRU is competitive on the hash index (0.6594/0.7618) but falls behind ARC on B+tree nodes (0.4926/0.7420); tree upper levels are frequently reused. For idx_range, it reaches 0.4654/0.6843, below ARC because the range stream benefits from adapting to recurring leaf and internal pages.

**CLOCK.** Clock needs only a reference bit per frame, but the hand can clear a page's bit before a later reuse and then evict it; it trails LRU-2/ARC on skewed reads (0.4498/0.7130) and mixed accesses (0.3024/0.4353). Scan pollution produces the same 0.3400 result as LRU because a sequential page is referenced when loaded. For idx_point it is close to LRU on hash (0.6551/0.7595) but loses on B+tree (0.4733/0.7319), where frequently read upper nodes need protection. Its range-index hit ratio (0.4490/0.6726) is lower than ARC's because the fixed reference bit does not adapt to recurring scan pages.

**LRU2.** LRU-2 protects repeatedly touched pages from a page that has appeared only once. This is visible on Zipf reads (0.5718/0.7606), mixed accesses (0.4140/0.5222), and scan pollution (0.3880 at either size), where the hot set gets a second chance over single-pass pages. It is best on the plain trace results except that ARC ties its scan ratio. On idx_point, LRU-2 drops to 0.4157/0.5360 for the B+tree because its two-reference rule does not protect every intermediate node enough when the path set grows; on the hash it is 0.6336/0.7042. On idx_range it is weakest (0.4008/0.5273): many leaf pages visited in a scan may look like low-frequency pages, despite the B+tree's linked leaves. It stores two timestamps per resident page.

**ARC.** ARC combines recency and frequency and remembers evicted page IDs, which lets it adjust its target when a page returns from B1 or B2. It is close to LRU-2 on Zipf (0.5672/0.7586) and ties LRU-2 on scan pollution (0.3880); both preserve recurring pages better than pure recency. It nearly ties LRU-2 on mixed at 32 (0.4127 versus 0.4140) and trails it at 128 (0.5029 versus 0.5222), where those scan-resistant gains do not outweigh its adaptation pattern. ARC leads both indexes at 32 and 128 on idx_point (hash 0.6828/0.7714, B+tree 0.5882/0.7910) and idx_range (0.5525/0.7441), benefiting from repeated returns to tree paths and leaves. Its ghost IDs and list metadata use more memory than a one-bit-per-frame Clock and its list maintenance costs more work per access.

## Index comparison

The extendible hash uses a directory page plus fixed-size buckets. A point get touches the directory and one bucket, so its lookup path is two simulated page accesses regardless of depth. For the large `idx_point` data it creates 710 buckets plus directory page 0 (711 pages total) and generates 14,832 accesses over the inserts and lookups. Hash buckets have no ordering, so the hash index cannot answer the range operation.

The B+tree uses one page per node and traverses from root to leaf. A point get touches one node per tree level; for the supplied large point workload its height is 6, so a get path touches six pages before any leaf scan. It creates 936 nodes and generates 36,659 accesses over `idx_point`; the additional access count reflects the longer root-to-leaf paths and split maintenance. Range scans then follow linked leaves until a key exceeds the upper bound, which is why B+tree supports the operation and hash does not. The simulator stores actual keys in memory and models only node page IDs in the buffer pool.

## Client recommendations

**Edge device (32 frames):** use ARC with the extendible hash for point queries. This combination averages 0.6250 across the supplied 32-frame Zipf trace and 32-frame hash `idx_point` run, and hash needs two simulated page accesses per lookup. ARC stores T1/T2 and B1/B2 lists plus ghost page IDs, which costs metadata beyond the 32 frames and adds list work per access; Clock uses less history but has a lower average hit ratio on these supplied runs.

**Fast-lookup application (128 frames):** use ARC with the B+tree for the highest measured point-workload hit ratio. ARC gets 0.7910 on the 128-frame B+tree `idx_point` run, compared with 0.7714 on hash. The cost is a six-page B+tree lookup path and 936 created nodes (versus 711 hash pages), but the required metric is hit ratio. ARC also stores ghost IDs and performs list updates on accesses.

**Analytics user (128 frames):** use ARC with the B+tree for range operations. It averages 0.5660 over scan pollution and the B+tree range workload. The B+tree supplies ordered leaves and linked-leaf scans; ARC's ghost history and list bookkeeping use additional memory and work. ARC ties LRU-2 on scan pollution and does better on the supplied range workload.

## Limitation

The simulator has no elapsed time, disk bandwidth, page read latency, CPU costs, or concurrent clients. A hit ratio therefore compares replacement decisions only; it cannot predict wall-clock query time or real storage performance.
