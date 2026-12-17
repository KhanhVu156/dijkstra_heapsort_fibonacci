"""RQ2: phân tích results/rq2/bench.csv -> bảng Markdown + biểu đồ.

Với mỗi (đồ thị, trọng số, workload): thời gian trung vị của từng heap, chuẩn
hoá theo heap NHANH NHẤT (1.00 = nhanh nhất) và theo binary heap (dary2).
Đồng thời báo ns / lần pop.
"""
import csv
import os
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RES = os.path.join(ROOT, "results", "rq2")
ORDER = ["binary", "binary_csr", "dary4", "stdpq", "radix", "pairing_lazy",
         "pairing", "fib", "hollow", "relaxed", "ts_pairing", "ts_fib"]


def main():
    with open(os.path.join(RES, "bench.csv"), newline="") as f:
        rows = list(csv.DictReader(f))
    groups = defaultdict(dict)
    keys = []
    for r in rows:
        k = (r["graph"], r["weights"], r["workload"], int(r["settle"]))
        if k not in groups:
            keys.append(k)
        groups[k][r["heap"]] = r
    heaps = [h for h in ORDER if any(h in g for g in groups.values())]

    out = ["| Đồ thị | Trọng số | Workload | " + " | ".join(heaps) + " |",
           "|---|---|---|" + "---|" * len(heaps)]
    for k in keys:
        g = groups[k]
        best = min(float(r["t_med_ms"]) for r in g.values())
        cells = []
        for h in heaps:
            if h not in g:
                cells.append("–")
                continue
            rel = float(g[h]["t_med_ms"]) / best
            cells.append(f"**{rel:.2f}**" if rel == 1.0 else f"{rel:.2f}")
        wl = "SSSP" if k[2] == "sssp" else f"local {k[3]}"
        out.append(f"| {k[0]} | {k[1]} | {wl} | " + " | ".join(cells) + " |")
    rel_table = "\n".join(out)

    out = ["| Đồ thị | Trọng số | Workload | binary (ns/pop) | tốt nhất (ns/pop) | ts_pairing / binary | ts_fib / binary | pairing_lazy / binary |",
           "|---|---|---|---|---|---|---|---|"]
    for k in keys:
        g = groups[k]
        if "binary" not in g:
            continue
        b = g["binary"]
        bt = float(b["t_med_ms"])
        nsb = bt * 1e6 / max(1, int(b["pops"]))
        bh = min(g.values(), key=lambda r: float(r["t_med_ms"]))
        nsbest = float(bh["t_med_ms"]) * 1e6 / max(1, int(bh["pops"]))
        ratio = lambda h: f"{float(g[h]['t_med_ms']) / bt:.2f}×" if h in g else "–"
        wl = "SSSP" if k[2] == "sssp" else f"local {k[3]}"
        out.append(f"| {k[0]} | {k[1]} | {wl} | {nsb:.1f} | {nsbest:.1f} ({bh['heap']}) | "
                   f"{ratio('ts_pairing')} | {ratio('ts_fib')} | {ratio('pairing_lazy')} |")
    ts_table = "\n".join(out)

    md = ["# RQ2 — Thời gian thật của các hàng đợi ưu tiên (tự sinh)", "",
          "Giá trị = thời gian trung vị / thời gian của heap nhanh nhất trong cùng hàng (1.00 = nhanh nhất).", "",
          rel_table, "", "## Heap timestamp-optimal so với binary heap", "", ts_table, ""]
    with open(os.path.join(RES, "rq2_results.md"), "w") as f:
        f.write("\n".join(md) + "\n")
    print(rel_table)
    print()
    print(ts_table)


if __name__ == "__main__":
    main()
