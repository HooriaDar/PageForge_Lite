# PageForge Lite

Buffer pool and index simulator in C++17 for the Advanced DBMS project (GIKI, instructor Ahsan Shah).

| Name | Registration No. |
| --- | --- |
| Syeda Fatima tu Zahra | 2024625 |
| Hasnat Nawaz | 2024223 |
| Hooria Dar | 2024232 |

The report is in [report/PageForge_Lite_Report.pdf](report/PageForge_Lite_Report.pdf).

## Build

Needs CMake 3.16+ and a C++17 compiler. Only the STL is used (GoogleTest for the tests).

```
cmake -S . -B build
cmake --build build
```

This makes `sim` and `index_sim` in `build/` (on Visual Studio they go in `build/Release/` or `build/Debug/`).

Options:

| Option | What it does |
| --- | --- |
| `-DPAGEFORGE_BUILD_TESTS=ON` | builds the GoogleTest tests (downloads GoogleTest if it is not installed) |
| `-DPAGEFORGE_ASAN=ON` | builds with AddressSanitizer |

## Run

```
./build/sim <trace_file> <frames> <policy>
./build/index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
```

`policy` is one of `lru`, `clock`, `lru2`, `arc`. Example:

```
./build/sim traces/tiny.trace 3 lru
lru,3,4,20,17,4,0.1667
```

## Tests

```
cmake -S . -B build -DPAGEFORGE_BUILD_TESTS=ON -DPAGEFORGE_ASAN=ON
cmake --build build
cd build && ctest --output-on-failure
```

On Windows with Visual Studio (a multi-config generator), build and test from a
**Developer PowerShell for VS**, so the MSVC AddressSanitizer runtime DLL is on `PATH`, and pass the
configuration to CTest:

```
cmake -S . -B build -DPAGEFORGE_BUILD_TESTS=ON -DPAGEFORGE_ASAN=ON
cmake --build build --config RelWithDebInfo
ctest --test-dir build -C RelWithDebInfo --output-on-failure
```

The MSVC AddressSanitizer needs the "C++ AddressSanitizer" component of Visual Studio. The programs are then in
`build/RelWithDebInfo/`, so set `PAGEFORGE_BUILD_DIR` to that folder for the scripts.

The tests check `tiny.trace` against Table 5 of the brief, the tiny hash and B+tree `--dump` files against
`expected/`, and some edge cases (dirty write-backs, ARC ghost hits, range scan over an empty leaf, bad input).

`python scripts/verify_tiny.py` checks the built programs. For each index and policy it also runs
the reference page accesses through `sim` and checks that `index_sim` reports the same buffer pool counters.

## Experiments and report

```
python scripts/run_experiments.py   # 48 runs -> results/results.csv and the two graphs
python scripts/make_report.py       # fills report/template.html -> report/report.html and the PDF
```

The scripts look for the programs in `build/` or `build/Release/` (set `PAGEFORGE_BUILD_DIR` to use another
folder). The graphs need matplotlib. The PDF is printed with Microsoft Edge or Chrome in headless mode. All numbers
in the report come from `results/results.csv` or from running the programs again (for example the lookup-only
numbers), and `make_report.py` prints a warning if a comparison written in the text no longer matches the results.

## Code layout

| File | What is in it |
| --- | --- |
| `src/policy.hpp` | the policy interface (`RecordAccess`, `Evict`, `Remove`, `Size`) |
| `src/lru.cpp`, `clock.cpp`, `lru2.cpp`, `arc.cpp` | the four policies (classes in `policies.hpp`) |
| `src/buffer_pool.*` | the buffer pool loop: hits, misses, evictions, dirty pages, write-backs |
| `src/trace.*`, `src/ops.*` | readers for `.trace` and `.ops` files |
| `src/hash_index.*` | extendible hash (directory on page 0, 4 keys per bucket) |
| `src/btree_index.*` | B+tree (4 keys per node, linked leaves, lazy delete) |
| `src/sim_main.cpp`, `src/index_main.cpp` | the two programs |
| `tests/` | GoogleTest tests |

The interface has one extra hook, `BeforeMiss(page)`, that the pool calls on a miss before `Evict()`. Only ARC
uses it, because ARC has to change `p` and its ghost lists based on the page that is coming in. The other
policies leave it empty, so the main loop is the same for all four.
