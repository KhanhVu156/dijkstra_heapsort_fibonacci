"""RQ1b: phân tích results/rq1b -> bảng Markdown + biểu đồ.

Câu hỏi: trên CÙNG cấu trúc đồ thị, trọng số thực để lại bao nhiêu khoảng
trống beyond-worst-case so với trọng số đối nghịch?
  R_TS = Σlog2(1+TS)/Σlog2(1+S) (TS+1 = working-set size W theo Haeupler et al.)
  "Mồi nhử" (decoy) tổng quát hoá ví dụ comb trong bài gốc.
"""
import csv
import math
import os
import re
import statistics
import sys
from collections import defaultdict

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "rq1"))
from analyze_rq1 import MIN_REACHED, ci95  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RES = os.path.join(ROOT, "results", "rq1b")


def short(w):
    """Chuẩn hoá mô tả trọng số -> (họ, tham số p, h)."""
    m = re.match(r"(decoy|bimodal)\(p=([\d.e-]+);h=([\d.e-]+)\)", w)
    if m:
        return m.group(1), float(m.group(2)), float(m.group(3))
    m = re.match(r"pareto\(a=([\d.]+);", w)
    if m:
        return f"pareto{float(m.group(1)):g}", None, None
    for k in ("uniform", "exp"):
        if w.startswith(k):
            return k, None, None
    return w, None, None


def load():
    with open(os.path.join(RES, "ws_summary.csv"), newline="") as f:
        rows = [r for r in csv.DictReader(f) if int(r["reached"]) >= MIN_REACHED]
    agg = defaultdict(lambda: {"R": [], "lS": [], "lT": []})
    graphs = []
    for r in rows:
        if r["graph"] not in graphs:
            graphs.append(r["graph"])
        key = (r["graph"],) + short(r["weights"])
        S, T, pops = float(r["sum_log_S"]), float(r["sum_log_TS"]), int(r["pops"])
        agg[key]["R"].append(T / S)
        agg[key]["lS"].append(S / pops)
        agg[key]["lT"].append(T / pops)
    return agg, graphs


def stat(agg, key):
    d = agg.get(key)
    if not d:
        return None
    m, c = ci95(d["R"])
    return m, c, statistics.fmean(d["lS"]), statistics.fmean(d["lT"])


def best(agg, g, fam):
    cands = [(stat(agg, k)[0], k) for k in agg if k[0] == g and k[1] == fam]
    return min(cands) if cands else None


def main():
    agg, graphs = load()
    cols = ["real", "real-time", "shuffle", "unit", "uniform", "exp", "pareto1.5", "pareto1.1"]
    head = ["| Cấu trúc | " + " | ".join(cols) + " | decoy tốt nhất (p, h) | bimodal tốt nhất (p, h) |",
            "|---|" + "---|" * (len(cols) + 2)]
    lines = list(head)
    gap_rows = []
    for g in graphs:
        cells = []
        for c in cols:
            st = stat(agg, (g, c, None, None))
            cells.append(f"{st[0]:.3f}" if st else "–")
        bd, bb = best(agg, g, "decoy"), best(agg, g, "bimodal")
        cells.append(f"**{bd[0]:.3f}** ({bd[1][2]:g}, {'∞' if bd[1][3] == 0 else f'{bd[1][3]:g}×'})" if bd else "–")
        cells.append(f"{bb[0]:.3f} ({bb[1][2]:g}, {'∞' if bb[1][3] == 0 else f'{bb[1][3]:g}×'})" if bb else "–")
        lines.append(f"| {g} | " + " | ".join(cells) + " |")
        real = stat(agg, (g, "real", None, None))
        if real and bd:
            sd = stat(agg, bd[1])
            gap_rows.append((g, real, sd, bd[1]))
    table1 = "\n".join(lines)

    lines = ["| Cấu trúc | Trọng số | R_TS (95% CI) | log₂(1+S)/pop (binary heap) | log₂(1+TS)/pop (working-set) | Chi phí binary / working-set |",
             "|---|---|---|---|---|---|"]
    for g, real, adv, k in gap_rows:
        for name, st in (("thực", real), (f"decoy p={k[2]:g}" + (" h=∞" if k[3] == 0 else f" h={k[3]:g}"), adv)):
            lines.append(f"| {g} | {name} | {st[0]:.3f} ± {st[1]:.3f} | {st[2]:.2f} | {st[3]:.2f} | {st[2] / st[3]:.2f}× |")
    table2 = "\n".join(lines)

    figs = []
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        fig, axes = plt.subplots(1, 2, figsize=(12, 4.5), sharey=True)
        for ax, h, title in ((axes[0], 0.0, "decoy, cung nặng = ∞ (1e9 + w)"), (axes[1], 10.0, "decoy, cung nặng = 10 × w")):
            for i, g in enumerate(graphs):
                ks = sorted((k for k in agg if k[0] == g and k[1] == "decoy" and k[3] == h), key=lambda k: k[2])
                if not ks:
                    continue
                line, = ax.plot([k[2] for k in ks], [stat(agg, k)[0] for k in ks], marker="o", ms=3, label=g)
                real = stat(agg, (g, "real", None, None))
                if real:
                    ax.axhline(real[0], color=line.get_color(), ls=":", lw=0.8)
            ax.set_xscale("log")
            ax.set_xlabel("p (tỷ lệ đỉnh mồi)")
            ax.set_title(title)
            ax.grid(alpha=0.3)
        axes[0].set_ylabel("R_TS  (đường chấm = trọng số thực)")
        axes[0].legend(fontsize=8)
        fig.tight_layout()
        p = os.path.join(RES, "fig_decoy_sweep.png")
        fig.savefig(p, dpi=130)
        plt.close(fig)
        figs.append(p)
    except ImportError:
        print("(khong co matplotlib)")

    md = ["# RQ1b — Trọng số thực vs trọng số đối nghịch trên cùng cấu trúc (tự sinh)", "",
          f"dk model, nguồn tới được ≥ {MIN_REACHED} đỉnh. Giá trị: R_TS trung bình qua các nguồn.", "",
          "## R_TS theo mô hình trọng số", "", table1, "",
          "## Trọng số thực vs mồi nhử mạnh nhất", "", table2, ""]
    md += [f"![{os.path.basename(f)}]({os.path.basename(f)})" for f in figs]
    with open(os.path.join(RES, "rq1b_results.md"), "w") as f:
        f.write("\n".join(md) + "\n")
    print(table1)
    print()
    print(table2)


if __name__ == "__main__":
    main()
