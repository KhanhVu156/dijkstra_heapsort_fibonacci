"""Trực quan hoá đồ thị và đường đi ngắn nhất (NetworkX + Matplotlib).

Chạy:  python scripts/visualize.py              # mở cửa sổ từng hình
       python scripts/visualize.py --out figs   # lưu PNG, không mở cửa sổ
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import find_exe, graph_input, parse_path, parse_total, run_exe  # noqa: E402

TEST_CASES = [
    ("A01", 3, 1, 2, [(1, 2, 4), (1, 3, 1), (3, 2, 2)]),
    ("A02", 3, 1, 3, [(1, 2, 5)]),
    ("A03", 5, 2, 5, [(1, 2, 10), (1, 3, 5), (1, 4, 8), (1, 5, 2)]),
    ("A04", 4, 1, 4, [(1, 2, 2), (2, 3, 2), (3, 4, 2), (4, 1, 10)]),
    ("A05", 3, 2, 2, [(1, 2, 5), (2, 3, 6)]),
    ("A06", 3, 1, 3, [(1, 2, 0), (2, 3, 0), (1, 3, 5)]),
    ("A07", 1, 1, 1, []),
    ("A08", 3, 1, 3, [(1, 2, -5), (2, 3, 4)]),
    ("KT09", 2, 1, 2, [(1, 2, 10)]),
    ("KT10", 4, 1, 4, [(1, 2, 1), (2, 3, 1), (3, 4, 1)]),
    ("KT11", 3, 1, 3, [(1, 2, 100), (2, 3, 1), (1, 3, 50)]),
    ("KT12", 4, 1, 4, [(1, 2, 1), (1, 3, 5), (2, 3, 1), (2, 4, 5), (3, 4, 1)]),
]


def draw_graph(plt, nx, n, edges, path, subtitle, case_id, is_error, out_dir):
    G = nx.Graph()
    G.add_nodes_from(range(1, n + 1))
    for u, v, w in edges:
        if u != v:
            G.add_edge(u, v, weight=w)

    fig, ax = plt.subplots(figsize=(8, 6))
    pos = nx.spring_layout(G, seed=42, k=1.5, scale=1.2)
    nx.draw(G, pos, ax=ax, with_labels=True, node_color="lightblue",
            node_size=800, font_size=12, font_weight="bold")
    if G.number_of_edges():
        nx.draw_networkx_edge_labels(G, pos, edge_labels=nx.get_edge_attributes(G, "weight"),
                                     ax=ax, font_size=10)
    if len(path) > 1:
        nx.draw_networkx_edges(G, pos, edgelist=list(zip(path, path[1:])),
                               edge_color="red", width=3, ax=ax)
    if path:
        nx.draw_networkx_nodes(G, pos, nodelist=path, node_color="lightgreen",
                               node_size=800, ax=ax)

    fig.suptitle(f"Test Case: {case_id}", fontsize=16, fontweight="bold",
                 color="red" if is_error else "blue")
    ax.set_title(subtitle, fontsize=12, color="red" if is_error else "blue")
    fig.tight_layout()
    fig.subplots_adjust(top=0.85)
    if out_dir:
        fig.savefig(os.path.join(out_dir, f"{case_id}.png"), dpi=100)
        plt.close(fig)
    else:
        plt.show()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe")
    ap.add_argument("--out", help="thu muc luu PNG (khong mo cua so)")
    args = ap.parse_args()

    import matplotlib
    if args.out:
        matplotlib.use("Agg")
        os.makedirs(args.out, exist_ok=True)
    import matplotlib.pyplot as plt
    import networkx as nx

    exe = find_exe(args.exe)
    print("=== PIPELINE: TINH TOAN & TRUC QUAN HOA DO THI ===")
    for case_id, n, s, t, edges in TEST_CASES:
        print(f"Dang xu ly: {case_id} ...")
        code, out = run_exe(exe, graph_input(2, n, s, t, edges))
        if out.startswith("LOI:"):
            draw_graph(plt, nx, n, edges, [], out.strip()[5:], case_id, True, args.out)
        elif "KHONG CO DUONG" in out:
            draw_graph(plt, nx, n, edges, [], "Khong co duong di", case_id, True, args.out)
        else:
            draw_graph(plt, nx, n, edges, parse_path(out),
                       f"Tong trong so: {parse_total(out)}", case_id, False, args.out)
    print("\n=== HOAN TAT! ===")


if __name__ == "__main__":
    main()
