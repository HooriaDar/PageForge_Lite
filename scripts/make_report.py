#!/usr/bin/env python3
"""Builds the report from results/results.csv.

The text is in report/template.html. Every number in it is a {placeholder}
that this script fills from the results, so the report never goes out of date
when the code changes. The script also checks that the comparisons written in
the text (for example "ARC was best on all index runs") are still true and
prints a WARNING if one is not.

Output: report/report.html and report/PageForge_Lite_Report.pdf (printed with
Microsoft Edge or Chrome in headless mode).

Usage: python scripts/make_report.py   (run run_experiments.py first)
"""
import csv
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from run_experiments import ROOT, find_program  # noqa: E402

REPORT_DATE = "December 20, 2026"
POLICIES = ["lru", "clock", "lru2", "arc"]
POLICY_NAMES = {"lru": "LRU", "clock": "Clock", "lru2": "LRU-2", "arc": "ARC"}
# short names used in the placeholders, e.g. {zipf_32_arc}
SHORT = {("zipf_reads", ""): "zipf", ("scan_pollution", ""): "scan", ("mixed", ""): "mixed",
         ("idx_point", "hash"): "pth", ("idx_point", "btree"): "ptb", ("idx_range", "btree"): "rng"}


def run(args):
    out = subprocess.run([str(a) for a in args], cwd=ROOT, check=True, capture_output=True, text=True)
    return out.stdout.strip().splitlines()


def load_results():
    with open(ROOT / "results" / "results.csv", encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    for r in rows:
        for key in ("frames", "hits", "misses", "evictions", "writebacks"):
            r[key] = int(r[key])
        r["ratio"] = float(r["hit_ratio"])
    if len(rows) != 48:
        sys.exit(f"expected 48 runs in results.csv, found {len(rows)}")
    return rows


def lru2_victim_stats(accesses, frames):
    """Replays the LRU-2 rules on an access list and counts how often the
    victim is the page that was loaded on the miss just before."""
    history = {}  # page -> (prev, last)
    evictions = just_loaded = 0
    last_loaded = None
    for t, page in enumerate(accesses):
        if page in history:
            history[page] = (history[page][1], t)
            continue
        if len(history) == frames:
            def key(p):
                prev, last = history[p]
                return (0, prev) if prev == last else (1, prev)  # one access -> evicted first
            victim = min(history, key=key)
            evictions += 1
            just_loaded += victim == last_loaded
            del history[victim]
        history[page] = (t, t)
        last_loaded = page
    return evictions, just_loaded


def inserts_only_accesses(index_sim, ops_file, index):
    """Page accesses made by only the inserts of an ops file."""
    with tempfile.NamedTemporaryFile("w", suffix=".ops", delete=False) as tmp:
        for line in open(ops_file):
            if line.startswith("I "):
                tmp.write(line)
        name = tmp.name
    try:
        structure = run([index_sim, name, index, 32, "lru"])[0]
    finally:
        os.remove(name)
    return int(structure.split(",")[-1])


def lookup_phase(index_sim, ops_file, index, frames, policy):
    """Hits and misses during only the lookups that come after the inserts.
    The pool sees the same accesses in the same order for the inserts in both
    runs, so (full run) - (inserts-only run) gives the lookup part."""
    lines = [line for line in open(ops_file) if line.strip() and not line.startswith("#")]
    first_get = next(i for i, line in enumerate(lines) if not line.startswith("I "))
    if any(line.startswith("I ") for line in lines[first_get:]):
        sys.exit("lookup_phase needs all inserts before the lookups")
    with tempfile.NamedTemporaryFile("w", suffix=".ops", delete=False) as tmp:
        tmp.writelines(lines[:first_get])
        name = tmp.name
    try:
        full = run([index_sim, ops_file, index, frames, policy])[-1].split(",")
        ins = run([index_sim, name, index, frames, policy])[-1].split(",")
    finally:
        os.remove(name)
    hits, misses = int(full[2]) - int(ins[2]), int(full[3]) - int(ins[3])
    return hits, misses


def count_ops(ops_file, kind):
    return sum(1 for line in open(ops_file) if line.startswith(kind + " "))


def collect_values(rows):
    v = {"report_date": REPORT_DATE}
    for r in rows:
        name = f"{SHORT[(r['workload'], r['index'])]}_{r['frames']}_{r['policy']}"
        v[name] = r["hit_ratio"]
        v[name + "_hits"] = r["hits"]
        v[name + "_miss"] = f"{r['misses']:,}"
        v[name + "_wb"] = r["writebacks"]

    def structure(workload, index):
        line = next(r["structure"] for r in rows if r["workload"] == workload and r["index"] == index)
        return [int(x) for x in line.split(",")[1:]]

    depth, buckets, splits, doublings, _, hash_acc = structure("idx_point", "hash")
    height, nodes, leaf_splits, int_splits, _, _, bt_acc = structure("idx_point", "btree")
    *_, rng_keys, rng_acc = structure("idx_range", "btree")
    v.update(hash_depth=depth, hash_buckets=buckets, hash_splits=splits, hash_doublings=doublings,
             hash_pages=buckets + 1, hash_acc=f"{hash_acc:,}", dir_entries=f"{2 ** depth:,}",
             bt_height=height, bt_nodes=nodes, bt_leaves=leaf_splits + 1,
             bt_internal=nodes - leaf_splits - 1, bt_acc=f"{bt_acc:,}", acc_ratio=f"{bt_acc / hash_acc:.1f}")

    sim = find_program("sim")  # noqa: F841 (checked so both programs exist)
    index_sim = find_program("index_sim")
    point_ops = ROOT / "traces" / "idx_point.ops"
    range_ops = ROOT / "traces" / "idx_range.ops"
    gets = count_ops(point_ops, "G")
    hash_ins = inserts_only_accesses(index_sim, point_ops, "hash")
    bt_ins = inserts_only_accesses(index_sim, point_ops, "btree")
    inserts = count_ops(point_ops, "I")
    v.update(hash_ins_per=f"{hash_ins / inserts:.1f}", bt_ins_per=f"{bt_ins / inserts:.1f}",
             hash_get_acc=f"{(hash_acc - hash_ins) / gets:.1f}", bt_get_acc=f"{(bt_acc - bt_ins) / gets:.1f}")

    # range scans: total accesses minus inserts and gets (every get reads `height` pages)
    scans = count_ops(range_ops, "S")
    rng_ins = inserts_only_accesses(index_sim, range_ops, "btree")
    scan_acc = rng_acc - rng_ins - count_ops(range_ops, "G") * height
    v.update(rng_keys_per=round(rng_keys / scans), rng_pages_per=round(scan_acc / scans))

    # lookup-only results on idx_point (used for the fast-lookup client)
    v["lk_gets"] = f"{gets:,}"
    for short, index in (("pth", "hash"), ("ptb", "btree")):
        for policy in POLICIES:
            hits, misses = lookup_phase(index_sim, point_ops, index, 128, policy)
            v[f"lk_{short}_128_{policy}"] = f"{hits / (hits + misses):.4f}"
            v[f"lk_{short}_128_{policy}_miss"] = f"{misses:,}"

    tiny = ROOT / "traces"
    v["tiny_hash"] = run([index_sim, tiny / "idx_tiny_hash.ops", "hash", 3, "lru"])[0]
    v["tiny_btree"] = run([index_sim, tiny / "idx_tiny_btree.ops", "btree", 3, "lru"])[0]

    dump = run([index_sim, point_ops, "btree", 128, "lru2", "--dump"])[:-2]
    evictions, just_loaded = lru2_victim_stats([int(line.split()[0]) for line in dump], 128)
    v.update(lru2_evictions=f"{evictions:,}", lru2_pct=f"{100 * just_loaded / evictions:.1f}%")

    def ratio(short, frames, policy):
        return float(v[f"{short}_{frames}_{policy}"])

    v["scan_extra_hits"] = v["scan_32_lru2_hits"] - v["scan_32_lru_hits"]
    for policy in POLICIES:
        v[f"edge_{policy}"] = f"{(ratio('zipf', 32, policy) + ratio('pth', 32, policy)) / 2:.4f}"
        v[f"fast_{policy}"] = f"{sum(ratio(s, 128, policy) for s in ('zipf', 'mixed', 'pth', 'ptb')) / 4:.4f}"
        v[f"ana_{policy}"] = f"{(ratio('scan', 128, policy) + ratio('rng', 128, policy)) / 2:.4f}"
    return v


def check_claims(v):
    """Comparisons written in template.html. Prints a warning for any that is no longer true."""
    def r(key):
        return float(v[key])

    def best(short, frames):
        return max(POLICIES, key=lambda p: (r(f"{short}_{frames}_{p}"), p == "arc"))

    claims = [
        ("LRU-2 best on zipf_reads and mixed", all(best(s, f) == "lru2" for s in ("zipf", "mixed") for f in (32, 128))),
        ("ARC best on all six index runs", all(best(s, f) == "arc" for s in ("pth", "ptb", "rng") for f in (32, 128))),
        ("LRU-2 worst on all index runs",
         all(min(POLICIES, key=lambda p: r(f"{s}_{f}_{p}")) == "lru2" for s in ("pth", "ptb", "rng") for f in (32, 128))),
        ("scan_pollution: LRU = Clock, LRU-2 = ARC, same at 32 and 128",
         all(v[f"scan_{f}_lru"] == v["scan_32_lru"] and v[f"scan_{f}_clock"] == v["scan_32_lru"]
             and v[f"scan_{f}_lru2"] == v["scan_32_lru2"] and v[f"scan_{f}_arc"] == v["scan_32_lru2"] for f in (32, 128))),
        ("scan_pollution extra hits are 30 pages x 4 rounds", v["scan_extra_hits"] == 120),
        ("Clock below LRU on every workload except scan_pollution",
         all(r(f"{s}_{f}_clock") < r(f"{s}_{f}_lru") for s in ("zipf", "mixed", "pth", "ptb", "rng") for f in (32, 128))),
        ("Clock most write-backs on mixed", all(v[f"mixed_{f}_clock_wb"] == max(v[f"mixed_{f}_{p}_wb"] for p in POLICIES) for f in (32, 128))),
        ("LRU-2 fewest write-backs on mixed", all(v[f"mixed_{f}_lru2_wb"] == min(v[f"mixed_{f}_{p}_wb"] for p in POLICIES) for f in (32, 128))),
        ("LRU second on index runs",
         all(sorted(POLICIES, key=lambda p: -r(f"{s}_{f}_{p}"))[1] == "lru" for s in ("pth", "ptb", "rng") for f in (32, 128))),
        ("ARC best average for edge, fast and analytics clients",
         all(max(POLICIES, key=lambda p: r(f"{c}_{p}")) == "arc" for c in ("edge", "fast", "ana"))),
        ("hash beats B+tree with ARC at 32 frames", r("pth_32_arc") > r("ptb_32_arc")),
        ("hash and B+tree close with ARC at 128 frames", abs(r("pth_128_arc") - r("ptb_128_arc")) < 0.02),
        ("B+tree has more misses than hash (ARC, 128)",
         int(v["ptb_128_arc_miss"].replace(",", "")) > int(v["pth_128_arc_miss"].replace(",", ""))),
        ("hash lookup reads 2 pages, B+tree reads height pages",
         float(v["hash_get_acc"]) == 2.0 and float(v["bt_get_acc"]) == float(v["bt_height"])),
        ("LRU-2 mostly evicts the page it just loaded", float(v["lru2_pct"].rstrip("%")) > 90),
        ("lookups only, 128 frames: ARC with the hash is best of all 8 pairs",
         max(((float(v[f"lk_{s}_128_{p}"]), s, p) for s in ("pth", "ptb") for p in POLICIES))[1:] == ("pth", "arc")),
        ("lookups only, ARC 128: hash has fewer misses than the B+tree",
         int(v["lk_pth_128_arc_miss"].replace(",", "")) < int(v["lk_ptb_128_arc_miss"].replace(",", ""))),
    ]
    failed = [name for name, ok in claims if not ok]
    for name in failed:
        print(f"WARNING: the report text says '{name}' but the results do not agree. Update template.html.")
    return not failed


def results_tables(rows):
    def table(subset, label_of, header):
        best = {}
        for r in subset:
            group = (r["workload"], r["index"], r["frames"])
            best[group] = max(best.get(group, 0.0), r["ratio"])
        html = ["<table><tr>" + "".join(f"<th>{h}</th>" for h in header) + "</tr>"]
        for i, r in enumerate(subset):
            group = (r["workload"], r["index"], r["frames"])
            ratio = f"<b>{r['hit_ratio']}</b>" if r["ratio"] == best[group] else r["hit_ratio"]
            first = i % 4 == 0
            label = label_of(r) if first else ""
            cls = ' class="group"' if first and i else ""
            html.append(f"<tr{cls}><td class='left'>{label}</td><td>{r['frames'] if first else ''}</td>"
                        f"<td class='left'>{POLICY_NAMES[r['policy']]}</td><td>{r['hits']}</td>"
                        f"<td>{r['misses']}</td><td>{ratio}</td><td>{r['writebacks']}</td></tr>")
        html.append("</table>")
        return "\n".join(html)

    buffer_rows = [r for r in rows if not r["index"]]
    index_rows = [r for r in rows if r["index"]]
    head = ["Trace", "Frames", "Policy", "Hits", "Misses", "Hit ratio", "WB"]
    left = table(buffer_rows, lambda r: f"<code>{r['workload']}</code>", head)
    right = table(index_rows, lambda r: f"<code>{r['workload']}</code> {'H' if r['index'] == 'hash' else 'B'}",
                  ["Ops file"] + head[1:])
    return left, right


def index_compare_table(v):
    rows = [
        ("Pages created", f"{v['hash_pages']} ({v['hash_buckets']} buckets + directory)",
         f"{v['bt_nodes']} ({v['bt_leaves']} leaves + {v['bt_internal']} internal)"),
        ("Shape at the end", f"global depth {v['hash_depth']}", f"height {v['bt_height']}"),
        ("Page accesses per lookup", v["hash_get_acc"], v["bt_get_acc"]),
        ("Page accesses per insert (average)", v["hash_ins_per"], v["bt_ins_per"]),
        ("Total page accesses", v["hash_acc"], v["bt_acc"]),
        ("Misses with ARC, 128 frames (whole file)", v["pth_128_arc_miss"], v["ptb_128_arc_miss"]),
        (f"Lookups only ({v['lk_gets']}), ARC, 128 frames", f"{v['lk_pth_128_arc']} ({v['lk_pth_128_arc_miss']} misses)",
         f"{v['lk_ptb_128_arc']} ({v['lk_ptb_128_arc_miss']} misses)"),
        ("Range scans", "not possible", "yes, through linked leaves"),
    ]
    html = ["<table class='small-table'><tr><th class='left'><code>idx_point</code></th><th>Extendible hash</th><th>B+tree</th></tr>"]
    html += [f"<tr><td>{a}</td><td>{b}</td><td>{c}</td></tr>" for a, b, c in rows]
    html.append("</table>")
    html.append("<p class='caption'>Table 2. The two indexes on <code>idx_point</code>.</p>")
    return "\n".join(html)


def recommend_table(v):
    rows = [
        ("Edge device", 32, "ARC", "Extendible hash", "<code>zipf_reads</code>, <code>idx_point</code> (hash)", v["edge_arc"]),
        ("Fast-lookup application", 128, "ARC", "Extendible hash", "<code>zipf_reads</code>, <code>mixed</code>, <code>idx_point</code> (both)", v["fast_arc"]),
        ("Analytics user", 128, "ARC", "B+tree", "<code>scan_pollution</code>, <code>idx_range</code>", v["ana_arc"]),
    ]
    html = ["<table><tr><th class='left'>Client</th><th>Frames</th><th>Policy</th><th>Index</th>"
            "<th class='left'>Workloads used</th><th>Average hit ratio</th></tr>"]
    html += [f"<tr><td class='left'>{c}</td><td>{f}</td><td>{p}</td><td>{i}</td><td class='left'>{w}</td><td>{a}</td></tr>"
             for c, f, p, i, w, a in rows]
    html.append("</table>")
    html.append("<p class='caption'>Table 3. Our recommendation for each client.</p>")
    return "\n".join(html)


def find_browser():
    names = [os.environ.get("PDF_BROWSER", ""),
             r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
             r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
             r"C:\Program Files\Google\Chrome\Application\chrome.exe",
             "microsoft-edge", "google-chrome", "chromium", "chromium-browser"]
    for name in names:
        if name and (pathlib.Path(name).exists() or shutil.which(name)):
            return name
    return None


def print_pdf(html_path, pdf_path):
    browser = find_browser()
    if not browser:
        print("no Edge or Chrome found, open report/report.html in a browser and print it to PDF")
        return
    with tempfile.TemporaryDirectory() as profile:
        subprocess.run([browser, "--headless", "--disable-gpu", "--no-pdf-header-footer",
                        "--print-to-pdf-no-header", f"--user-data-dir={profile}",
                        f"--print-to-pdf={pdf_path}", html_path.resolve().as_uri()],
                       check=True, capture_output=True, timeout=120)
    pages = len(re.findall(rb"/Type\s*/Page[^s]", pdf_path.read_bytes()))
    print(f"wrote {pdf_path} ({pages} pages)")
    if pages != 5:
        print("WARNING: the report should be 5 pages (cover + 4), check the layout")


def main():
    rows = load_results()
    v = collect_values(rows)
    v["buffer_table"], v["index_table"] = results_tables(rows)
    v["index_compare_table"] = index_compare_table(v)
    v["recommend_table"] = recommend_table(v)
    claims_ok = check_claims(v)

    template = (ROOT / "report" / "template.html").read_text(encoding="utf-8")
    html = template.format_map(v)
    html_path = ROOT / "report" / "report.html"
    html_path.write_text(html, encoding="utf-8")
    print(f"wrote {html_path}")
    print_pdf(html_path, ROOT / "report" / "PageForge_Lite_Report.pdf")
    if not claims_ok:
        sys.exit(1)


if __name__ == "__main__":
    main()
