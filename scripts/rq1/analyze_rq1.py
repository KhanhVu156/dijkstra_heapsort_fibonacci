"""RQ1: phân tích results/rq1/*.csv -> bảng Markdown + biểu đồ.

Chạy:  python scripts/rq1/analyze_rq1.py   (cần matplotlib để vẽ hình)

Đại lượng chính cho mỗi (đồ thị, mô hình, nguồn):
  R_TS = Σ log2(1+TS) / Σ log2(1+S)   tiềm năng của heap timestamp-optimal
  R_LY = Σ log2(1+LY) / Σ log2(1+S)   cận dưới (lạc quan nhất) cho heap
                                      kiểu working-set
R = 1: không có lợi ích so với binary heap; R nhỏ: lợi ích lớn.
Báo cáo trung bình qua các nguồn kèm khoảng tin cậy 95% (phân phối t).
"""
import csv
import math
import os
import statistics
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RES = os.path.join(ROOT, "results", "rq1")

# t_{0.975, df}
T975 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306,
        9: 2.262, 10: 2.228, 11: 2.201, 12: 2.179, 13: 2.160, 14: 2.145, 15: 2.131,
        16: 2.120, 17: 2.110, 18: 2.101, 19: 2.093, 20: 2.086, 24: 2.064, 29: 2.045}


def ci95(xs):
    if len(xs) < 2:
        return statistics.fmean(xs), 0.0
    df = len(xs) - 1
    t = T975.get(df) or (T975[max(k for k in T975 if k <= df)] if df < 30 else 1.96)
    return statistics.fmean(xs), t * statistics.stdev(xs) / math.sqrt(len(xs))


MIN_REACHED = 1000  # loại nguồn "ngõ cụt" (đồ thị có hướng): tới < 1000 đỉnh


def read(name):
    with open(os.path.join(RES, name), newline="") as f:
        return list(csv.DictReader(f))


def summary_table(rows):
    groups = defaultdict(list)
    order = []
    for r in rows:
        k = (r["graph"], r["family"], r["model"])
        if k not in groups:
            order.append(k)
        groups[k].append(r)
    out = ["| Đồ thị | Họ | n | m | Mô hình | Nguồn dùng | Pop TB | log₂(1+S) TB/pop | log₂(1+TS) TB/pop | R_TS (95% CI) | R_LY (95% CI) |",
           "|---|---|---|---|---|---|---|---|---|---|---|"]
    records = []
    for k in order:
        total = len(groups[k])
        g = [r for r in groups[k] if int(r["reached"]) >= MIN_REACHED]
        if not g:
            continue
        n, m = int(g[0]["n"]), int(g[0]["m"])
        pops = [int(r["pops"]) for r in g]
        rts = [float(r["sum_log_TS"]) / float(r["sum_log_S"]) for r in g if float(r["sum_log_S"]) > 0]
        rly = [float(r["sum_log_LY"]) / float(r["sum_log_S"]) for r in g if float(r["sum_log_S"]) > 0]
        ls = statistics.fmean(float(r["sum_log_S"]) / int(r["pops"]) for r in g)
        lt = statistics.fmean(float(r["sum_log_TS"]) / int(r["pops"]) for r in g)
        mts, cts = ci95(rts)
        mly, cly = ci95(rly)
        out.append(f"| {k[0]} | {k[1]} | {n:,} | {m:,} | {k[2]} | {len(g)}/{total} | {statistics.fmean(pops):,.0f} | "
                   f"{ls:.2f} | {lt:.2f} | {mts:.3f} ± {cts:.3f} | {mly:.3f} ± {cly:.3f} |")
        records.append((k, mts, mly))
    return "\n".join(out), records


def rank_table(rows, summary, model="dk"):
    ok = {(r["graph"], r["model"], r["source"]) for r in summary
          if int(r["reached"]) >= MIN_REACHED}
    acc = defaultdict(lambda: defaultdict(list))
    graphs = []
    for r in rows:
        if r["model"] != model or float(r["sum_log_S"]) <= 0:
            continue
        if (r["graph"], r["model"], r["source"]) not in ok:
            continue
        if r["graph"] not in graphs:
            graphs.append(r["graph"])
        acc[r["graph"]][int(r["rank"])].append(float(r["sum_log_TS"]) / float(r["sum_log_S"]))
    ranks = [6, 8, 10, 12, 14, 16, 18, 20]
    out = ["| Đồ thị | " + " | ".join(f"2^{r}" for r in ranks) + " |",
           "|---|" + "---|" * len(ranks)]
    for g in graphs:
        cells = []
        for r in ranks:
            xs = acc[g].get(r)
            cells.append(f"{statistics.fmean(xs):.3f}" if xs else "–")
        out.append(f"| {g} | " + " | ".join(cells) + " |")
    return "\n".join(out), acc, graphs


def plots(rank_acc, graphs, hist_rows):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("(khong co matplotlib: bo qua bieu do)")
        return []
    files = []
    fig, ax = plt.subplots(figsize=(8, 5))
    for g in graphs:
        rs = sorted(rank_acc[g])
        ax.plot(rs, [statistics.fmean(rank_acc[g][r]) for r in rs], marker="o", ms=3, label=g)
    ax.set_xlabel("Dijkstra rank r (truy vấn dừng ở lần pop thứ 2^r)")
    ax.set_ylabel("R_TS = Σlog(1+TS) / Σlog(1+S)")
    ax.axhline(1.0, color="gray", lw=0.8, ls="--")
    ax.set_title("Tiềm năng của heap timestamp-optimal theo độ cục bộ của truy vấn (mô hình dk)")
    ax.legend(fontsize=8, ncol=2)
    ax.grid(alpha=0.3)
    fig.tight_layout()
    p = os.path.join(RES, "fig_rank_RTS.png")
    fig.savefig(p, dpi=130)
    plt.close(fig)
    files.append(p)

    sel = [g for g in ("NY", "CAL", "youtube", "web-Google", "gnm") if g in graphs]
    if sel:
        fig, axes = plt.subplots(1, len(sel), figsize=(4 * len(sel), 3.5), sharey=False)
        axes = axes if len(sel) > 1 else [axes]
        for ax, g in zip(axes, sel):
            for metric, color in (("S", "tab:blue"), ("TS", "tab:orange"), ("LY", "tab:green")):
                hs = [r for r in hist_rows if r["graph"] == g and r["model"] == "dk" and r["metric"] == metric]
                tot = sum(int(r["count"]) for r in hs) or 1
                xs = [int(r["bucket"]) for r in hs]
                ys = [int(r["count"]) / tot for r in hs]
                ax.plot(xs, ys, marker=".", color=color, label=metric)
            ax.set_title(g)
            ax.set_xlabel("floor(log₂(1+x))")
            ax.grid(alpha=0.3)
        axes[0].set_ylabel("tỷ lệ số lần pop")
        axes[0].legend()
        fig.tight_layout()
        p = os.path.join(RES, "fig_hist.png")
        fig.savefig(p, dpi=130)
        plt.close(fig)
        files.append(p)
    return files


def main():
    summary = read("ws_summary.csv")
    summ, records = summary_table(summary)
    rank_md, rank_acc, graphs = rank_table(read("ws_rank.csv"), summary)
    figs = plots(rank_acc, graphs, read("ws_hist.csv"))
    md = ["# RQ1 — Kết quả đo working-set (tự sinh bởi analyze_rq1.py)", "",
          f"Loại các nguồn tới được < {MIN_REACHED} đỉnh (ngõ cụt trong đồ thị có hướng).", "",
          "## SSSP đầy đủ", "", summ, "",
          "## R_TS theo Dijkstra rank (mô hình dk; truy vấn điểm–điểm dừng ở lần pop thứ 2^r)", "",
          rank_md, ""]
    for f in figs:
        md.append(f"![{os.path.basename(f)}]({os.path.basename(f)})")
    path = os.path.join(RES, "rq1_results.md")
    with open(path, "w") as f:
        f.write("\n".join(md) + "\n")
    print(summ)
    print()
    print(rank_md)
    print(f"\n-> {path}")


if __name__ == "__main__":
    main()
