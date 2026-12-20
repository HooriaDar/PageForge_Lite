#!/usr/bin/env python3
"""Checks the tiny test cases from the brief.

- tiny.trace with 3 frames must match Table 5 for all four policies
- the --dump of both tiny index files must match expected/ line by line
- the structure lines must be hash,3,4,2,2,1,30 and btree,3,9,5,1,1,8,56
- index pool counters must match a replay of the reference page accesses for each policy

Usage: python scripts/verify_tiny.py   (after building into build/)
"""
import pathlib
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from run_experiments import ROOT, find_program  # noqa: E402

TABLE5 = {
    "lru": "lru,3,4,20,17,4,0.1667",
    "clock": "clock,3,3,21,18,4,0.1250",
    "lru2": "lru2,3,9,15,12,3,0.3750",
    "arc": "arc,3,6,18,15,4,0.2500",
}
INDEX_CASES = [
    ("hash", "idx_tiny_hash.ops", "idx_tiny_hash_page_accesses.txt", "hash,3,4,2,2,1,30"),
    ("btree", "idx_tiny_btree.ops", "idx_tiny_btree_page_accesses.txt", "btree,3,9,5,1,1,8,56"),
]


def run(args):
    out = subprocess.run([str(a) for a in args], cwd=ROOT, check=True, capture_output=True, text=True)
    return out.stdout.splitlines()


def main():
    sim = find_program("sim")
    index_sim = find_program("index_sim")
    failed = 0

    for policy, expected in TABLE5.items():
        got = run([sim, ROOT / "traces" / "tiny.trace", 3, policy])
        ok = got == [expected]
        failed += not ok
        print(f"{'PASS' if ok else 'FAIL'} tiny.trace {policy}: {got[0] if got else '(no output)'}")

    for index, ops, expected_file, structure in INDEX_CASES:
        reference = ROOT / "expected" / expected_file
        expected = [line.strip() for line in reference.read_text().splitlines()
                    if line.strip() and not line.startswith("#")]
        for policy in TABLE5:
            pool = run([sim, reference, 3, policy])
            got = run([index_sim, ROOT / "traces" / ops, index, 3, policy, "--dump"])
            ok = len(pool) == 1 and got == expected + [structure] + pool
            failed += not ok
            print(f"{'PASS' if ok else 'FAIL'} {ops} {policy}")
            if not ok:
                print(f"  expected {len(expected)} accesses followed by {[structure] + pool}")
                print(f"  received {len(got)} lines ending with {got[-2:]}")

    if failed:
        sys.exit(f"{failed} check(s) failed")
    print("all tiny checks passed")


if __name__ == "__main__":
    main()
