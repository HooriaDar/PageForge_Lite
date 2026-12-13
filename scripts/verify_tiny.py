#!/usr/bin/env python3
"""Check the exact tiny trace and index expectations supplied with the brief."""
import pathlib
import os
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = pathlib.Path(os.environ.get("PAGEFORGE_BUILD_DIR", ROOT / "build"))
if not (BUILD / ("sim.exe" if sys.platform == "win32" else "sim")).exists() and "PAGEFORGE_BUILD_DIR" not in os.environ:
    BUILD = ROOT / "build-mingw"
EXT = ".exe" if sys.platform == "win32" else ""

def run(*args):
    return subprocess.run([str(x) for x in args], cwd=ROOT, check=True,
                          text=True, capture_output=True).stdout.splitlines()

expected_trace = {
    "lru": "lru,3,4,20,17,4,0.1667",
    "clock": "clock,3,3,21,18,4,0.1250",
    "lru2": "lru2,3,9,15,12,3,0.3750",
    "arc": "arc,3,6,18,15,4,0.2500",
}
for policy, expected in expected_trace.items():
    actual = run(BUILD / f"sim{EXT}", ROOT / "traces/tiny.trace", 3, policy)
    if actual != [expected]:
        raise SystemExit(f"{policy}: expected {expected!r}, got {actual!r}")
    print(f"PASS tiny.trace {policy}")

for kind, ops, expected_file, summary in [
    ("hash", "idx_tiny_hash.ops", "idx_tiny_hash_page_accesses.txt", "hash,3,4,2,2,1,30"),
    ("btree", "idx_tiny_btree.ops", "idx_tiny_btree_page_accesses.txt", "btree,3,9,5,1,1,8,56"),
]:
    expected = [line.strip() for line in (ROOT / "expected" / expected_file).read_text(encoding="utf-8").splitlines()
                if line.strip() and not line.lstrip().startswith("#")]
    actual = run(BUILD / f"index_sim{EXT}", ROOT / "traces" / ops, kind, 3, "lru", "--dump")
    if actual[:len(expected)] != expected:
        mismatch = next((i for i, (a, b) in enumerate(zip(actual, expected), 1) if a != b), None)
        raise SystemExit(f"{kind}: page access dump differs at line {mismatch}")
    if actual[len(expected)] != summary:
        raise SystemExit(f"{kind}: expected structure {summary!r}, got {actual[len(expected)]!r}")
    print(f"PASS {kind} dump ({len(expected)} accesses) and structure")
