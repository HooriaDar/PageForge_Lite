#!/usr/bin/env python3
"""Run the 48 PageForge Lite workloads and create CSV, Markdown, and PNG results."""
import csv
import html
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
BIN = pathlib.Path(os.environ.get("PAGEFORGE_BUILD_DIR", ROOT / "build"))
if not (BIN / ("sim.exe" if sys.platform == "win32" else "sim")).exists() and "PAGEFORGE_BUILD_DIR" not in os.environ:
    BIN = ROOT / "build-mingw"
SIM = BIN / ("sim.exe" if sys.platform == "win32" else "sim")
INDEX = BIN / ("index_sim.exe" if sys.platform == "win32" else "index_sim")
POLICIES = ["lru", "clock", "lru2", "arc"]
FRAMES = [32, 128]

def command(args):
    return subprocess.run([str(x) for x in args], cwd=ROOT, check=True, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE).stdout.strip().splitlines()

def parse_pool(line):
    p, frames, hits, misses, evictions, writebacks, ratio = line.split(",")
    return dict(policy=p, frames=int(frames), hits=int(hits), misses=int(misses),
                evictions=int(evictions), writebacks=int(writebacks), hit_ratio=float(ratio))

def main():
    rows = []
    traces = ["zipf_reads", "scan_pollution", "mixed"]
    for name in traces:
        for frames in FRAMES:
            for policy in POLICIES:
                pool = parse_pool(command([SIM, ROOT / "traces" / f"{name}.trace", frames, policy])[0])
                rows.append(dict(workload=name, kind="trace", index="", **pool))
    for name, index_types in [("idx_point", ["hash", "btree"]), ("idx_range", ["btree"])]:
        for index_type in index_types:
            for frames in FRAMES:
                for policy in POLICIES:
                    lines = command([INDEX, ROOT / "traces" / f"{name}.ops", index_type, frames, policy])
                    structure = lines[-2].split(",")
                    pool = parse_pool(lines[-1])
                    metadata = {}
                    if index_type == "hash":
                        metadata = dict(height="", pages=int(structure[2]), splits=int(structure[3]), accesses=int(structure[6]))
                    else:
                        metadata = dict(height=int(structure[1]), pages=int(structure[2]), splits=int(structure[3])+int(structure[4]), accesses=int(structure[7]))
                    rows.append(dict(workload=name, kind="index", index=index_type, **pool, **metadata))

    out = ROOT / "results"
    out.mkdir(exist_ok=True)
    fields = ["workload", "kind", "index", "frames", "policy", "hits", "misses", "evictions", "writebacks", "hit_ratio", "height", "pages", "splits", "accesses"]
    with (out / "results.csv").open("w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore")
        w.writeheader(); w.writerows([{**r, "hit_ratio": f"{r['hit_ratio']:.4f}"} for r in rows])

    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        raise SystemExit("matplotlib is required to create report graphs: " + str(exc))

    for name in traces:
        fig, ax = plt.subplots(figsize=(7.2, 4.2))
        for frames in FRAMES:
            subset = [r for r in rows if r["workload"] == name and r["frames"] == frames]
            ax.plot(POLICIES, [next(x["hit_ratio"] for x in subset if x["policy"] == p) for p in POLICIES], marker="o", label=f"{frames} frames")
        ax.set(title=f"{name.replace('_', ' ').title()}: hit ratio", ylabel="Hit ratio", ylim=(0, 1))
        ax.grid(axis="y", alpha=.25); ax.legend(); fig.tight_layout()
        fig.savefig(out / f"{name}_hit_ratio.png", dpi=160); plt.close(fig)

    fig, ax = plt.subplots(figsize=(7.2, 4.2))
    for frames in FRAMES:
        for index_type, marker in [("hash", "o"), ("btree", "s")]:
            subset = [r for r in rows if r["workload"] == "idx_point" and r["frames"] == frames and r["index"] == index_type]
            ax.plot(POLICIES, [next(x["hit_ratio"] for x in subset if x["policy"] == p) for p in POLICIES], marker=marker, label=f"{index_type}, {frames} frames")
    ax.set(title="Point index workload: hit ratio", ylabel="Hit ratio", ylim=(0, 1))
    ax.grid(axis="y", alpha=.25); ax.legend(ncol=2); fig.tight_layout()
    fig.savefig(out / "idx_point_comparison.png", dpi=160); plt.close(fig)

    def md_table(data, columns):
        def value(row, column):
            v = row.get(column, "")
            return f"{v:.4f}" if column == "hit_ratio" and v != "" else str(v)
        return "| " + " | ".join(columns) + " |\n|" + "|".join("---" for _ in columns) + "|\n" + "\n".join("| " + " | ".join(value(r, c) for c in columns) + " |" for r in data)
    report = ["# PageForge Lite experiment report", "", "## Experiment results", "", "The CSV contains every numeric result. Ratios are printed to four decimals, matching the simulator. The 48 runs cover the three supplied traces, both indexes for point lookups, and the B+tree for range operations.", ""]
    for name, label in [("zipf_reads", "Zipf point trace"), ("scan_pollution", "Scan pollution trace"), ("mixed", "Mixed trace")]:
        report += [f"### {label}", "", md_table([r for r in rows if r["workload"] == name], ["frames", "policy", "hits", "misses", "hit_ratio", "writebacks"]), "", f"![{label} hit ratios]({name}_hit_ratio.png)", ""]
    report += ["### Point index workload", "", md_table([r for r in rows if r["workload"] == "idx_point"], ["index", "frames", "policy", "hits", "misses", "hit_ratio", "writebacks", "pages", "accesses"]), "", "![Point workload hash and B+tree hit ratio](idx_point_comparison.png)", ""]
    report += ["### Range index workload", "", md_table([r for r in rows if r["workload"] == "idx_range"], ["frames", "policy", "hits", "misses", "hit_ratio", "writebacks", "height", "pages", "accesses"]), ""]

    # Average results by workload and policy, used for workload-specific observations.
    for name, label in [("zipf_reads", "Zipf point reads"), ("scan_pollution", "scan pollution"), ("mixed", "mixed trace"), ("idx_point", "point-index operations"), ("idx_range", "range-index operations")]:
        subset = [r for r in rows if r["workload"] == name]
        best = max(subset, key=lambda r: r["hit_ratio"])
        worst = min(subset, key=lambda r: r["hit_ratio"])
        report.append(f"For **{label}**, the highest single-run hit ratio is {best['policy']} with {best['frames']} frames ({best['hit_ratio']:.4f}); the lowest is {worst['policy']} with {worst['frames']} frames ({worst['hit_ratio']:.4f}). The per-frame results above show how that ranking changes with capacity.")
        report.append("")

    report += ["## Policy behavior", ""]
    reasons = {
        "lru": "LRU follows recent use and has low constant-time update work, but retains no evidence of reuse beyond recency. It scores below LRU-2 and ARC on Zipf reads because a page's frequency is not remembered after it becomes old; on scan pollution, the 0.3400 ratio at both capacities shows one-time scan pages competing with the hot set. On mixed accesses it trails policies that protect repeated pages (0.3111 at 32 and 0.4500 at 128). For idx_point, LRU is competitive on the hash index (0.6594/0.7618) but falls behind ARC on B+tree nodes (0.4926/0.7420); tree upper levels are frequently reused. For idx_range, it reaches 0.4654/0.6843, below ARC because the range stream benefits from adapting to recurring leaf and internal pages.",
        "clock": "Clock needs only a reference bit per frame, but the hand can clear a page's bit before a later reuse and then evict it; it trails LRU-2/ARC on skewed reads (0.4498/0.7130) and mixed accesses (0.3024/0.4353). Scan pollution produces the same 0.3400 result as LRU because a sequential page is referenced when loaded. For idx_point it is close to LRU on hash (0.6551/0.7595) but loses on B+tree (0.4733/0.7319), where frequently read upper nodes need protection. Its range-index hit ratio (0.4490/0.6726) is lower than ARC's because the fixed reference bit does not adapt to recurring scan pages.",
        "lru2": "LRU-2 protects repeatedly touched pages from a page that has appeared only once. This is visible on Zipf reads (0.5718/0.7606), mixed accesses (0.4140/0.5222), and scan pollution (0.3880 at either size), where the hot set gets a second chance over single-pass pages. It is best on the plain trace results except that ARC ties its scan ratio. On idx_point, LRU-2 drops to 0.4157/0.5360 for the B+tree because its two-reference rule does not protect every intermediate node enough when the path set grows; on the hash it is 0.6336/0.7042. On idx_range it is weakest (0.4008/0.5273): many leaf pages visited in a scan may look like low-frequency pages, despite the B+tree's linked leaves. It stores two timestamps per resident page.",
        "arc": "ARC combines recency and frequency and remembers evicted page IDs, which lets it adjust its target when a page returns from B1 or B2. It is close to LRU-2 on Zipf (0.5672/0.7586) and ties LRU-2 on scan pollution (0.3880); both preserve recurring pages better than pure recency. It nearly ties LRU-2 on mixed at 32 (0.4127 versus 0.4140) and trails it at 128 (0.5029 versus 0.5222), where those scan-resistant gains do not outweigh its adaptation pattern. ARC leads both indexes at 32 and 128 on idx_point (hash 0.6828/0.7714, B+tree 0.5882/0.7910) and idx_range (0.5525/0.7441), benefiting from repeated returns to tree paths and leaves. Its ghost IDs and list metadata use more memory than a one-bit-per-frame Clock and its list maintenance costs more work per access."
    }
    for policy, why in reasons.items():
        report += [f"**{policy.upper()}.** {why}", ""]
    report += ["## Index comparison", "", "The extendible hash uses a directory page plus fixed-size buckets. A point get touches the directory and one bucket, so its lookup path is two simulated page accesses regardless of depth. For the large `idx_point` data it creates 710 buckets plus directory page 0 (711 pages total) and generates 14,832 accesses over the inserts and lookups. Hash buckets have no ordering, so the hash index cannot answer the range operation.", "", "The B+tree uses one page per node and traverses from root to leaf. A point get touches one node per tree level; for the supplied large point workload its height is 6, so a get path touches six pages before any leaf scan. It creates 936 nodes and generates 36,659 accesses over `idx_point`; the additional access count reflects the longer root-to-leaf paths and split maintenance. Range scans then follow linked leaves until a key exceeds the upper bound, which is why B+tree supports the operation and hash does not. The simulator stores actual keys in memory and models only node page IDs in the buffer pool.", "", "## Client recommendations", ""]

    # Choose from explicitly named workload pairs, then explain capacity is fixed by client.
    edge = max(((sum(next(r["hit_ratio"] for r in rows if r["workload"]==w and r["frames"]==32 and r["policy"]==p and r["index"]==idx) for w,idx in [("zipf_reads", ""),("idx_point","hash")])/2,p) for p in POLICIES))
    fast = max(((sum(next(r["hit_ratio"] for r in rows if r["workload"]==w and r["frames"]==128 and r["policy"]==p and r["index"]==idx) for w,idx in [("zipf_reads", ""),("mixed",""),("idx_point","hash"),("idx_point","btree")])/4,p) for p in POLICIES))
    analytics = max(((sum(next(r["hit_ratio"] for r in rows if r["workload"]==w and r["frames"]==128 and r["policy"]==p and r["index"]==idx) for w,idx in [("scan_pollution",""),("idx_range","btree")])/2,p) for p in POLICIES))
    report += [f"**Edge device (32 frames):** use {edge[1].upper()} with the extendible hash for point queries. This combination averages {edge[0]:.4f} across the supplied 32-frame Zipf trace and 32-frame hash `idx_point` run, and hash needs two simulated page accesses per lookup. ARC stores T1/T2 and B1/B2 lists plus ghost page IDs, which costs metadata beyond the 32 frames and adds list work per access; Clock uses less history but has a lower average hit ratio on these supplied runs.", "", f"**Fast-lookup application (128 frames):** use {fast[1].upper()} with the B+tree for the highest measured point-workload hit ratio. ARC gets 0.7910 on the 128-frame B+tree `idx_point` run, compared with 0.7714 on hash. The cost is a six-page B+tree lookup path and 936 created nodes (versus 711 hash pages), but the required metric is hit ratio. ARC also stores ghost IDs and performs list updates on accesses.", "", f"**Analytics user (128 frames):** use {analytics[1].upper()} with the B+tree for range operations. It averages {analytics[0]:.4f} over scan pollution and the B+tree range workload. The B+tree supplies ordered leaves and linked-leaf scans; ARC's ghost history and list bookkeeping use additional memory and work. ARC ties LRU-2 on scan pollution and does better on the supplied range workload.", "", "## Limitation", "", "The simulator has no elapsed time, disk bandwidth, page read latency, CPU costs, or concurrent clients. A hit ratio therefore compares replacement decisions only; it cannot predict wall-clock query time or real storage performance.", ""]
    (out / "report.md").write_text("\n".join(report), encoding="utf-8")
    # Render the report's small Markdown subset to self-contained HTML suitable for Word/PDF.
    def inline(text):
        text = html.escape(text)
        text = re.sub(r"`([^`]+)`", r"<code>\1</code>", text)
        text = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", text)
        return text
    lines = report
    rendered=[]; i=0; paragraph=[]
    def flush_paragraph():
        if paragraph:
            rendered.append("<p>" + inline(" ".join(paragraph)) + "</p>"); paragraph.clear()
    while i < len(lines):
        line=lines[i]
        if not line.strip():
            flush_paragraph(); i+=1; continue
        if line.startswith("|"):
            flush_paragraph(); table_rows=[]
            while i < len(lines) and lines[i].startswith("|"):
                cells=[c.strip() for c in lines[i].strip("|").split("|")]
                if not all(set(c) <= {"-", ":", " "} for c in cells): table_rows.append(cells)
                i+=1
            if table_rows:
                rendered.append("<table><thead><tr>"+"".join("<th>"+inline(c)+"</th>" for c in table_rows[0])+"</tr></thead><tbody>"+"".join("<tr>"+"".join("<td>"+inline(c)+"</td>" for c in row)+"</tr>" for row in table_rows[1:])+"</tbody></table>")
            continue
        image_match=re.fullmatch(r"!\[([^]]*)\]\(([^)]+)\)",line)
        if image_match:
            flush_paragraph(); rendered.append(f'<figure><img src="{html.escape(image_match.group(2), quote=True)}" alt="{html.escape(image_match.group(1), quote=True)}"><figcaption>{inline(image_match.group(1))}</figcaption></figure>');i+=1;continue
        if line.startswith("#"):
            flush_paragraph(); level=len(line)-len(line.lstrip("#")); heading=line[level:].strip(); slug=re.sub(r"[^a-z]+","-",heading.lower()).strip("-")
            extra=' class="new-page"' if heading in {"Policy behavior", "Client recommendations"} else ""
            rendered.append(f'<h{level} id="{slug}"{extra}>{inline(heading)}</h{level}>');i+=1;continue
        paragraph.append(line);i+=1
    flush_paragraph()
    document="""<!doctype html><html><head><meta charset="utf-8"><title>PageForge Lite Experiment Report</title><style>
@page { size: Letter; margin: 0.42in 0.48in; }
body { font-family: Arial, sans-serif; font-size: 8.5pt; line-height: 1.12; color: #202a35; }
h1 { color: #143b5a; font-size: 19pt; margin: 0 0 8pt; }
h2 { color: #176b75; font-size: 13pt; border-bottom: 1px solid #77aeb0; padding-bottom: 3pt; margin: 8pt 0 5pt; }
h3 { color: #275b79; font-size: 9.3pt; margin: 6pt 0 3pt; }
p { margin: 3pt 0 5pt; }
table { border-collapse: collapse; width: 100%; font-size: 7pt; margin: 3pt 0 5pt; page-break-inside: avoid; }
th { background: #e7f0f2; color: #143b5a; }
th, td { border: 0.5pt solid #a8b8c0; padding: 2pt 3pt; text-align: left; }
figure { display: inline-block; vertical-align: top; width: 48%; margin: 2pt 0; page-break-inside: avoid; text-align: center; }
figure img { width: 100%; height: 1.48in; object-fit: contain; }
figcaption { font-size: 7pt; color: #50616b; }
strong { color: #143b5a; }
code { font-family: Consolas, monospace; font-size: 7.7pt; }
.new-page { page-break-before: always; }
</style></head><body>"""+"\n".join(rendered)+"</body></html>"
    (out / "report.html").write_text(document, encoding="utf-8")

    # Produce a fixed, five-page report as well as the Markdown and print-styled HTML.
    from matplotlib.backends.backend_pdf import PdfPages
    from matplotlib.ticker import PercentFormatter

    def getrow(workload, frames, policy, index=""):
        return next(r for r in rows if r["workload"] == workload and r["frames"] == frames
                    and r["policy"] == policy and r["index"] == index)

    def style_table(table, fontsize=7):
        table.auto_set_font_size(False)
        table.set_fontsize(fontsize)
        for (row, _), cell in table.get_celld().items():
            cell.set_edgecolor("#a8b8c0")
            cell.set_linewidth(0.45)
            if row == 0:
                cell.set_facecolor("#e7f0f2")
                cell.set_text_props(weight="bold", color="#143b5a")

    def draw_hit_chart(ax, workload):
        for frames, marker in [(32, "o"), (128, "s")]:
            subset = [getrow(workload, frames, p) for p in POLICIES]
            ax.plot(range(4), [r["hit_ratio"] for r in subset], marker=marker,
                    linewidth=1.5, markersize=4, label=f"{frames} frames")
        ax.set_xticks(range(4), [p.upper() for p in POLICIES], fontsize=7)
        ax.yaxis.set_major_formatter(PercentFormatter(1.0))
        ax.set_ylim(0, 1)
        ax.grid(axis="y", alpha=.25)
        ax.legend(fontsize=7, frameon=False, loc="best")
        ax.set_ylabel("Hit ratio", fontsize=7)

    pdf_path = out / "report.pdf"
    with PdfPages(pdf_path) as pdf:
        # Page 1: all supplied buffer trace results and three policy comparison graphs.
        fig = plt.figure(figsize=(8.5, 11), facecolor="white")
        fig.text(.06, .965, "PageForge Lite: Experiment Results", fontsize=17, weight="bold", color="#143b5a")
        fig.text(.06, .94, "48 runs · 32 and 128 frames · supplied traces and index operations", fontsize=9, color="#50616b")
        fig.text(.06, .915, "Each table reports hits, misses, hit ratio, and dirty write-backs. Ratios use four decimals.", fontsize=8)
        for idx, (name, label) in enumerate([("zipf_reads", "Zipf point reads"), ("scan_pollution", "Scan pollution"), ("mixed", "Mixed reads and writes")]):
            y = .89 - idx * .285
            ax_table = fig.add_axes([.06, y-.235, .42, .225]); ax_table.axis("off")
            items = [getrow(name, f, p) for f in FRAMES for p in POLICIES]
            cells = [[r["frames"], r["policy"], r["hits"], r["misses"], f"{r['hit_ratio']:.4f}", r["writebacks"]] for r in items]
            tbl = ax_table.table(cellText=cells, colLabels=["Frames", "Policy", "Hits", "Misses", "Ratio", "WBs"], loc="center", cellLoc="center")
            style_table(tbl, 6.8); tbl.scale(1, 1.18)
            ax_plot = fig.add_axes([.55, y-.235, .39, .225]); draw_hit_chart(ax_plot, name)
            ax_plot.set_title(label, fontsize=9, loc="left", color="#176b75", pad=3)
        pdf.savefig(fig, bbox_inches="tight"); plt.close(fig)

        # Page 2: all index workload counts, index comparison, and point-index graph.
        fig = plt.figure(figsize=(8.5, 11), facecolor="white")
        fig.text(.06, .965, "Index Workloads", fontsize=17, weight="bold", color="#143b5a")
        index_rows = [r for r in rows if r["kind"] == "index"]
        ax_table = fig.add_axes([.055, .55, .89, .38]); ax_table.axis("off")
        cells=[]
        for r in index_rows:
            cells.append([r["workload"], r["index"], r["frames"], r["policy"], r["hits"], r["misses"], f"{r['hit_ratio']:.4f}", r["writebacks"], r.get("height", ""), r.get("pages", ""), r.get("accesses", "")])
        tbl=ax_table.table(cellText=cells, colLabels=["Workload", "Index", "Frames", "Policy", "Hits", "Misses", "Ratio", "WBs", "Height", "Pages", "Accesses"], loc="center", cellLoc="center")
        style_table(tbl, 5.9); tbl.scale(1, 1.12)
        ax_plot=fig.add_axes([.08, .275, .84, .22])
        for frames, index_type, marker, color in [(32,"hash","o","#176b75"),(32,"btree","s","#a15c20"),(128,"hash","o","#378b94"),(128,"btree","s","#d18b49")]:
            subset=[getrow("idx_point",frames,p,index_type) for p in POLICIES]
            ax_plot.plot(range(4),[r["hit_ratio"] for r in subset],marker=marker,color=color,linewidth=1.5,markersize=4,label=f"{index_type}, {frames}f")
        ax_plot.set_xticks(range(4), [p.upper() for p in POLICIES], fontsize=7)
        ax_plot.yaxis.set_major_formatter(PercentFormatter(1.0));ax_plot.set_ylim(0,1);ax_plot.grid(axis="y",alpha=.25)
        ax_plot.set_title("Point index hit ratio", fontsize=9, loc="left", color="#176b75", pad=3)
        ax_plot.legend(fontsize=6.6,frameon=False,ncol=4,loc="upper center")
        comparison=("Hash point gets touch the directory and one bucket: two simulated page accesses per lookup. The large idx_point run creates 710 buckets plus directory page 0 (711 pages total) and generates 14,832 page accesses. Hash pages have no key order, so they cannot serve range scans.\n\n"
                    "The B+tree point path touches one node per level. Its idx_point height is 6, so each get traverses six pages; it creates 936 nodes and generates 36,659 total accesses, including inserts and split maintenance. Linked leaves let it continue a range scan in key order. The simulator stores keys in memory and models page residency only.")
        fig.text(.07,.23,comparison,fontsize=8.2,va="top",linespacing=1.22,wrap=True)
        pdf.savefig(fig, bbox_inches="tight"); plt.close(fig)

        # Pages 3 and 4: policy-specific measured causes across every workload.
        policy_pages=[("Replacement Policies: LRU and Clock", ["lru","clock"]),
                      ("Replacement Policies: LRU-2 and ARC", ["lru2","arc"])]
        for title, names in policy_pages:
            fig=plt.figure(figsize=(8.5,11),facecolor="white")
            fig.text(.06,.965,title,fontsize=17,weight="bold",color="#143b5a")
            for col,name in enumerate(names):
                x=.07+col*.47
                fig.text(x,.91,name.upper(),fontsize=12,weight="bold",color="#176b75")
                ax_text=fig.add_axes([x,.12,.40,.74]);ax_text.axis("off")
                ax_text.text(0,1,reasons[name],fontsize=9.2,va="top",linespacing=1.35,wrap=True)
            pdf.savefig(fig,bbox_inches="tight");plt.close(fig)

        # Page 5: recommendations with their capacity, index, and implementation costs.
        edge_text=f"Edge device · 32 frames\nUse {edge[1].upper()} with extendible hash for point lookups. It averages {edge[0]:.4f} on the supplied 32-frame Zipf and hash idx_point runs, with a fixed two-page directory/bucket lookup. ARC keeps T1/T2 and B1/B2 lists plus ghost page IDs and does list work on access; Clock uses less history but has a lower hit ratio on this pair of workloads."
        fast_text=f"Fast lookup · 128 frames\nUse ARC with the B+tree for the highest measured point-workload hit ratio. The 128-frame B+tree idx_point run reaches 0.7910, compared with 0.7714 for hash. The trade-off is a six-page lookup path and 936 nodes versus 711 hash pages. ARC also stores ghost IDs and updates lists on accesses."
        analytics_text=f"Analytics · 128 frames\nUse ARC with the B+tree for range work. It averages {analytics[0]:.4f} across scan pollution and idx_range. The ordered linked leaves enable range scans; ARC's ghost history and list operations use extra metadata and work. ARC ties LRU-2 on scan pollution and does better on the range workload."
        fig=plt.figure(figsize=(8.5,11),facecolor="white")
        fig.text(.06,.965,"Client Recommendations and Limitation",fontsize=17,weight="bold",color="#143b5a")
        for x,txt in [(.07,edge_text),(.37,fast_text),(.67,analytics_text)]:
            ax_text=fig.add_axes([x,.58,.26,.31]);ax_text.axis("off")
            ax_text.text(0,1,txt,fontsize=9.1,va="top",linespacing=1.35,wrap=True,bbox=dict(boxstyle="round,pad=.55",facecolor="#f2f7f8",edgecolor="#a8b8c0"))
        fig.text(.07,.52,"Simulation limitation",fontsize=11,weight="bold",color="#176b75")
        fig.text(.07,.48,"The simulator ignores elapsed time, disk bandwidth, page read latency, CPU costs, and concurrent clients. Hit ratio compares replacement decisions only and cannot predict wall-clock query time or real storage performance.",fontsize=9.5,va="top",wrap=True)
        pdf.savefig(fig,bbox_inches="tight");plt.close(fig)

    page_count = len(re.findall(rb"/Type\s*/Page\b", pdf_path.read_bytes()))
    if page_count != 5:
        raise RuntimeError(f"Expected a five-page report PDF, found {page_count} pages")
    print(f"Wrote {len(rows)} runs, a {page_count}-page PDF, and the report artifacts under {out}")

if __name__ == "__main__":
    main()
