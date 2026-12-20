#!/usr/bin/env python3
"""Runs the 48 experiment runs from section 6 of the brief.

Writes:
  results/results.csv            one row per run
  results/fig_buffer_traces.png  hit ratio by policy for the 3 buffer traces
  results/fig_index_runs.png     hit ratio by policy for the index runs

Usage: python scripts/run_experiments.py   (after building into build/)
Set PAGEFORGE_BUILD_DIR if the programs are somewhere else.
"""
import csv
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
EXE = ".exe" if sys.platform == "win32" else ""
POLICIES = ["lru", "clock", "lru2", "arc"]
FRAMES = [32, 128]
TRACES = ["zipf_reads", "scan_pollution", "mixed"]
INDEX_RUNS = [("idx_point", "hash"), ("idx_point", "btree"), ("idx_range", "btree")]


def find_program(name):
    """Looks in PAGEFORGE_BUILD_DIR, then build/ and build/Release (Visual Studio)."""
    folders = []
    if os.environ.get("PAGEFORGE_BUILD_DIR"):
        folders.append(pathlib.Path(os.environ["PAGEFORGE_BUILD_DIR"]))
    folders += [ROOT / "build", ROOT / "build" / "Release"]
    for folder in folders:
        path = folder / (name + EXE)
        if path.exists():
            return path
    sys.exit(f"could not find {name}{EXE}, build the project first or set PAGEFORGE_BUILD_DIR")


def run(args):
    result = subprocess.run([str(a) for a in args], cwd=ROOT, check=True, capture_output=True, text=True)
    return result.stdout.strip().splitlines()


def parse_pool_line(line):
    policy, frames, hits, misses, evictions, writebacks, ratio = line.split(",")
    return {"policy": policy, "frames": int(frames), "hits": int(hits), "misses": int(misses),
            "evictions": int(evictions), "writebacks": int(writebacks), "hit_ratio": ratio}


def run_all():
    sim = find_program("sim")
    index_sim = find_program("index_sim")
    rows = []
    for trace in TRACES:
        for frames in FRAMES:
            for policy in POLICIES:
                line = run([sim, ROOT / "traces" / f"{trace}.trace", frames, policy])[0]
                rows.append({"workload": trace, "index": "", "structure": "", **parse_pool_line(line)})
    for ops, index in INDEX_RUNS:
        for frames in FRAMES:
            for policy in POLICIES:
                structure, line = run([index_sim, ROOT / "traces" / f"{ops}.ops", index, frames, policy])[-2:]
                rows.append({"workload": ops, "index": index, "structure": structure, **parse_pool_line(line)})
    return rows


def write_csv(rows, path):
    fields = ["workload", "index", "frames", "policy", "hits", "misses", "evictions", "writebacks",
              "hit_ratio", "structure"]
    with open(path, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)


def bar_chart(ax, rows, title):
    """Grouped bars: one group per policy, one bar per frame count."""
    width = 0.38
    for i, frames in enumerate(FRAMES):
        values = [float(next(r["hit_ratio"] for r in rows if r["frames"] == frames and r["policy"] == p))
                  for p in POLICIES]
        xs = [x + (i - 0.5) * width for x in range(len(POLICIES))]
        bars = ax.bar(xs, values, width, label=f"{frames} frames")
        for bar, v in zip(bars, values):
            ax.text(bar.get_x() + bar.get_width() / 2, v + 0.015, f"{v:.2f}", ha="center", fontsize=6.5)
    ax.set_xticks(range(len(POLICIES)))
    ax.set_xticklabels(["LRU", "Clock", "LRU-2", "ARC"])
    ax.set_ylim(0, 1)
    ax.set_ylabel("Hit ratio")
    ax.set_title(title, fontsize=10)
    ax.grid(axis="y", alpha=0.3)
    ax.set_axisbelow(True)


def draw_figures(rows, out):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, axes = plt.subplots(1, 3, figsize=(10, 2.75))
    for ax, trace in zip(axes, TRACES):
        bar_chart(ax, [r for r in rows if r["workload"] == trace], f"{trace}.trace")
    axes[0].legend(fontsize=7, loc="upper left")
    fig.tight_layout()
    fig.savefig(out / "fig_buffer_traces.png", dpi=200)
    plt.close(fig)

    fig, axes = plt.subplots(1, 3, figsize=(10, 2.75))
    titles = {("idx_point", "hash"): "idx_point, extendible hash",
              ("idx_point", "btree"): "idx_point, B+tree",
              ("idx_range", "btree"): "idx_range, B+tree"}
    for ax, (ops, index) in zip(axes, INDEX_RUNS):
        bar_chart(ax, [r for r in rows if r["workload"] == ops and r["index"] == index], titles[(ops, index)])
    axes[0].legend(fontsize=7, loc="upper left")
    fig.tight_layout()
    fig.savefig(out / "fig_index_runs.png", dpi=200)
    plt.close(fig)


def main():
    rows = run_all()
    out = ROOT / "results"
    out.mkdir(exist_ok=True)
    write_csv(rows, out / "results.csv")
    draw_figures(rows, out)
    print(f"{len(rows)} runs written to {out / 'results.csv'}")


if __name__ == "__main__":
    main()
