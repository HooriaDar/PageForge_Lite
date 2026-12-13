# PageForge Lite

PageForge Lite is a C++17 simulator for database buffer pool replacement policies and page-backed indexes. It models page IDs, reads and writes; it does not model actual disk files or records.

## Requirements

- CMake 3.16 or later
- A C++17 compiler (GCC/MinGW, Clang, or MSVC)
- Python 3 and matplotlib to recreate the experiment tables and graphs

## Build

On Windows with MinGW installed, configure and build with:

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER=g++
cmake --build build --config Release
```

For a Visual Studio compiler, omit the `-G` and compiler arguments, or select the generator installed on your machine. The two programs are created in the build directory (`sim.exe` and `index_sim.exe` on Windows).

## Buffer pool simulator

```text
sim <trace_file> <frames> <policy>
```

The policy is `lru`, `clock`, `lru2`, or `arc`. A trace contains one `<page_id> <R|W>` access per line; lines beginning with `#` are ignored. A write marks the page dirty. Output is one CSV row:

```text
<policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>
```

For example:

```powershell
.\build\sim.exe .\traces\tiny.trace 3 lru
```

## Index simulator

```text
index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
```

An operations file contains `I <key>` (insert), `G <key>` (get), `D <key>` (delete), and `S <lo> <hi>` (inclusive range scan; B+tree only). Output contains the index structure summary followed by the buffer pool summary. With `--dump`, every index page access is printed before those two summary lines. The included `expected/` files contain the tiny access-stream references.

Examples:

```powershell
.\build\index_sim.exe .\traces\idx_tiny_hash.ops hash 3 lru --dump
.\build\index_sim.exe .\traces\idx_tiny_btree.ops btree 3 lru --dump
```

## Policies and indexes

- **LRU** evicts the least recently accessed resident page.
- **Clock** keeps one reference bit per frame and searches with a rotating hand.
- **LRU-2** evicts pages with fewer than two references first, then uses the oldest second-most-recent access.
- **ARC** adapts between recent and frequent pages using T1/T2 resident lists and B1/B2 ghost lists.
- **Extendible hash** starts with a directory and two buckets; full buckets split and the directory doubles when local depth reaches global depth.
- **B+tree** stores at most four keys per node, splits leaves and internal nodes as needed, links leaves for range scans, and lazily deletes keys.

Each bucket and node is a simulated page. Starting index pages are created without page accesses. Index operations generate page reads and writes; those accesses flow through the same buffer pool used by `sim`.

## Supplied data and verification

`traces/` contains the supplied trace and operation files. `expected/` contains the expected tiny index page-access streams. The tiny trace should produce these results with three frames:

| Policy | Hits | Misses | Evictions | Write-backs | Hit ratio |
| --- | ---: | ---: | ---: | ---: | ---: |
| LRU | 4 | 20 | 17 | 4 | 0.1667 |
| Clock | 3 | 21 | 18 | 4 | 0.1250 |
| LRU-2 | 9 | 15 | 12 | 3 | 0.3750 |
| ARC | 6 | 18 | 15 | 4 | 0.2500 |

The supplied tiny hash and B+tree dumps were also compared line by line with the generated streams. Their structure rows are `hash,3,4,2,2,1,30` and `btree,3,9,5,1,1,8,56`.

Run the same checks again with:

```powershell
python scripts/verify_tiny.py
```

Both Python scripts accept `PAGEFORGE_BUILD_DIR` if the executables are in a different build folder. To check with Microsoft AddressSanitizer, use a Visual Studio Developer PowerShell with Ninja available:

```powershell
cmake -S . -B build-asan -G Ninja -DCMAKE_CXX_COMPILER=cl -DCMAKE_CXX_FLAGS=/fsanitize=address -DCMAKE_EXE_LINKER_FLAGS=/fsanitize=address
cmake --build build-asan --config Release
$env:PAGEFORGE_BUILD_DIR = (Resolve-Path build-asan).Path
python scripts/verify_tiny.py
python scripts/run_experiments.py
```

The current MinGW environment does not include its AddressSanitizer runtime (`ld` reports `cannot find -lasan`), so AddressSanitizer execution could not be verified here. The normal CMake build and the supplied tiny trace and index checks pass.

## Recreate the report experiment

After building, run:

```powershell
python scripts/run_experiments.py
```

This executes the 48 runs specified in the brief and writes `results/results.csv`, `results/report.md`, `results/report.html`, and four PNG graphs. The HTML file is a print-friendly version of the report. The report records the measured results, policy and index discussion, client recommendations, and the simulation limitation. The large workload expected values are not included in the supplied files, so those results are reproducible measurements rather than comparisons against instructor reference numbers.
