"""RQ3: phân tích results/rq3/bench.csv -> results/rq3/rq3_results.md

Bảng 1 (thước đo của bài báo): số phép so sánh của LAPQ / binary heap.
Bảng 2 (thước đo thực tiễn): thời gian trung vị / heap nhanh nhất trong số
baseline + LAPQ (binary_cnt bị loại khỏi so sánh thời gian vì có chi phí đếm).
"""
import csv
import os
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RES = os.path.join(ROOT, "results", "rq3")
TIMED = ["binary", "dary4", "radix", "dial", "lapq_bsearch", "lapq_cdf", "lapq_oracle", "lapq_front", "lapq_plain"]
LAPQ = ["lapq_bsearch", "lapq_cdf", "lapq_oracle", "lapq_front", "lapq_plain"]


def wl_name(k):
    return "SSSP" if k[2] == "sssp" else f"local {k[3]}"


def main():
    with open(os.path.join(RES, "bench.csv"), newline="") as f:
        rows = list(csv.DictReader(f))
    groups, keys = defaultdict(dict), []
    for r in rows:
        k = (r["graph"], r["weights"], r["workload"], int(r["settle"]))
        if k not in groups:
            keys.append(k)
        groups[k][r["heap"]] = r

    t1 = ["| Đồ thị | Trọng số | Workload | binary (cmps/push) | " + " | ".join(LAPQ) + " |",
          "|---|---|---|---|" + "---|" * len(LAPQ)]
    for k in keys:
        g = groups[k]
        if "binary_cnt" not in g:
            continue
        bc = int(g["binary_cnt"]["cmps"])
        cells = [f"{bc / max(1, int(g['binary_cnt']['pushes'])):.1f}"]
        for h in LAPQ:
            cells.append(f"{int(g[h]['cmps']) / bc:.2f}" if h in g else "–")
        t1.append(f"| {k[0]} | {k[1]} | {wl_name(k)} | " + " | ".join(cells) + " |")

    heaps = [h for h in TIMED if any(h in g for g in groups.values())]
    t2 = ["| Đồ thị | Trọng số | Workload | ns/pop tốt nhất | " + " | ".join(heaps) + " |",
          "|---|---|---|---|" + "---|" * len(heaps)]
    wins = defaultdict(int)
    for k in keys:
        g = groups[k]
        present = [h for h in heaps if h in g]
        bh = min(present, key=lambda h: float(g[h]["t_med_ms"]))
        best = float(g[bh]["t_med_ms"])
        wins[bh] += 1
        cells = []
        for h in heaps:
            if h not in g:
                cells.append("–")
                continue
            rel = float(g[h]["t_med_ms"]) / best
            cells.append(f"**{rel:.2f}**" if h == bh else f"{rel:.2f}")
        nspop = best * 1e6 / max(1, int(g[bh]["pops"]))
        t2.append(f"| {k[0]} | {k[1]} | {wl_name(k)} | {nspop:.0f} ({bh}) | " + " | ".join(cells) + " |")

    md = ["# RQ3 — LAPQ đo bằng thời gian thật (tự sinh)", "",
          "## Bảng 1 — Số phép so sánh (thước đo của bài báo), chuẩn hoá theo binary heap", "",
          "\n".join(t1), "",
          "## Bảng 2 — Thời gian trung vị / nhanh nhất (1.00 = nhanh nhất)", "",
          "\n".join(t2), "",
          "Số lần nhanh nhất: " + ", ".join(f"{h} {c}" for h, c in sorted(wins.items(), key=lambda x: -x[1])), ""]
    with open(os.path.join(RES, "rq3_results.md"), "w") as f:
        f.write("\n".join(md))
    print("\n".join(md))


if __name__ == "__main__":
    main()
