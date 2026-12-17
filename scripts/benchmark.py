"""Benchmark 9 thuật toán đồ thị và Heapsort.

Chạy:  python scripts/benchmark.py [--exe PATH] [--reps R] [--seed S]

Mỗi thuật toán được chạy R lần, lấy thời gian NHỎ NHẤT (giảm nhiễu). Chương
trình C++ tự đối chiếu kết quả của 9 thuật toán và báo "SAI KET QUA" nếu lệch.
Thời gian đo bên trong C++ nên không tính I/O và khởi động tiến trình.
"""
import argparse
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import find_exe, graph_input, run_exe  # noqa: E402


def random_connected_graph(n, m, max_w):
    """Cây khung ngẫu nhiên (đảm bảo liên thông) + cạnh ngẫu nhiên."""
    edges = []
    for v in range(2, n + 1):
        edges.append((random.randint(1, v - 1), v, random.randint(1, max_w)))
    while len(edges) < m:
        u, v = random.randint(1, n), random.randint(1, n)
        if u != v:
            edges.append((u, v, random.randint(1, max_w)))
    return edges


def bench_graph(exe, name, n, m, max_w, reps):
    edges = random_connected_graph(n, m, max_w)
    code, out = run_exe(exe, graph_input(3, n, 1, n, edges, extra=str(reps)), timeout=600)
    print(f"\n[DO THI - {name}] n={n}, m={m}, max_w={max_w}")
    print(out.strip())
    return code == 0


def bench_sort(exe, name, n):
    arr = [random.randint(-10**9, 10**9) for _ in range(n)]
    code, out = run_exe(exe, f"4\n{n}\n{' '.join(map(str, arr))}\n", timeout=600)
    print(f"[MANG - {name}] {out.strip()}")
    return code == 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe")
    ap.add_argument("--reps", type=int, default=5)
    ap.add_argument("--seed", type=int, default=1)
    args = ap.parse_args()
    random.seed(args.seed)
    exe = find_exe(args.exe)

    print("=" * 70)
    print("  BENCHMARK: 9 THUAT TOAN DUONG DI NGAN NHAT + HEAPSORT")
    print("=" * 70)
    ok = True
    ok &= bench_graph(exe, "Thua, trong so nho", 10000, 40000, 10, args.reps)
    ok &= bench_graph(exe, "Thua, trong so lon", 10000, 40000, 100000, args.reps)
    ok &= bench_graph(exe, "Day", 2000, 400000, 1000, args.reps)
    ok &= bench_graph(exe, "Lon", 200000, 1000000, 1000, max(1, args.reps // 2))

    print("\n--- HEAPSORT ---")
    for name, n in [("nho", 1000), ("vua", 100000), ("lon", 1000000)]:
        ok &= bench_sort(exe, name, n)
    print("=" * 70)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
