"""Kiểm thử hộp đen cho chương trình CLI.

Chạy:  python scripts/test_suite.py [--exe PATH] [--fuzz N] [--seed S]

- Ca tĩnh: so tổng trọng số chính xác và kiểm tra đường đi là đường ngắn nhất
  HỢP LỆ (khi có nhiều đường cùng độ dài, chấp nhận bất kỳ đường nào).
- Fuzzing: mode 5 chạy CẢ 9 thuật toán, đối chiếu với Dijkstra thuần Python
  (và NetworkX nếu có cài).
- Heapsort, xử lý lỗi đầu vào, stress test.
"""
import argparse
import os
import random
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import (find_exe, graph_input, parse_path, parse_total,  # noqa: E402
                    path_cost, reference_dijkstra, run_exe)

try:
    import networkx as nx
except ImportError:  # NetworkX là tuỳ chọn
    nx = None

ALGORITHMS = ["csr", "fib", "dial", "bidirectional", "astar",
              "pairing", "radix", "hollow", "relaxed", "dary4", "stdpq",
              "ts_fib", "ts_pairing"]

# (id, n, s, t, edges, tổng mong đợi)
STATIC_CASES = [
    ("TC01_Basic", 3, 1, 2, [(1, 2, 4), (1, 3, 1), (3, 2, 2)], 3),
    ("TC02_NoPath", 3, 1, 3, [(1, 2, 5)], -1),
    ("TC03_SingleNode", 1, 1, 1, [], 0),
    ("TC04_ZeroWeight", 3, 1, 3, [(1, 2, 0), (2, 3, 0), (1, 3, 5)], 0),
    ("TC05_Detour", 3, 1, 3, [(1, 3, 100), (1, 2, 10), (2, 3, 10)], 20),
    ("TC06_TieBreak", 4, 1, 4, [(1, 2, 1), (2, 4, 1), (1, 3, 1), (3, 4, 1)], 2),
    ("TC07_Line", 5, 1, 5, [(1, 2, 10), (2, 3, 10), (3, 4, 10), (4, 5, 10)], 40),
    ("TC08_Disconnected", 5, 1, 5, [(1, 2, 5), (3, 4, 5)], -1),
    ("TC09_Complete", 4, 1, 4, [(1, 2, 1), (1, 3, 2), (1, 4, 5), (2, 3, 1), (2, 4, 3), (3, 4, 1)], 3),
    ("TC10_SameNode", 5, 3, 3, [(1, 2, 10), (2, 3, 10), (3, 4, 10)], 0),
    ("TC11_LargeWeight", 2, 1, 2, [(1, 2, 1000000)], 1000000),
    ("TC12_Star", 5, 1, 5, [(1, 2, 1), (1, 3, 1), (1, 4, 1), (1, 5, 1)], 1),
    ("TC13_SelfLoop", 3, 1, 3, [(1, 1, 5), (1, 2, 2), (2, 3, 2)], 4),
    ("TC14_FullDisconnect", 4, 1, 4, [(1, 2, 2), (3, 4, 2)], -1),
    ("TC15_ParallelEdges", 3, 1, 3, [(1, 2, 9), (1, 2, 1), (2, 3, 1)], 2),
    ("TC16_ZeroWeightChain", 6, 1, 6, [(1, 2, 0), (2, 3, 0), (3, 4, 0), (4, 5, 0), (5, 6, 0), (1, 6, 1)], 0),
    ("TC17_IsolatedTarget", 4, 1, 4, [(1, 2, 1), (2, 3, 1)], -1),
]

# (id, input, phải chứa)
ERROR_CASES = [
    ("ERR_NegativeWeight", "2\n3 2\n1 2 -5\n2 3 4\n1 3\n", "trong so am"),
    ("ERR_VertexOutOfRange", "2\n3 1\n1 9 4\n1 3\n", "ngoai khoang"),
    ("ERR_SourceOutOfRange", "2\n3 1\n1 2 4\n0 3\n", "nguon/dich"),
    ("ERR_TargetOutOfRange", "2\n3 1\n1 2 4\n1 7\n", "nguon/dich"),
    ("ERR_Truncated", "2\n3 2\n1 2 4\n", "khong hop le"),
    ("ERR_Garbage", "2\nabc\n", "khong hop le"),
    ("ERR_ZeroVertices", "2\n0 0\n1 1\n", "n phai"),
    ("ERR_BadMode", "9\n", "Mode khong hop le"),
    ("ERR_Overflow", "2\n3 2\n1 2 700000000\n2 3 700000000\n1 3\n", "tran so"),
]


class Runner:
    def __init__(self, exe):
        self.exe = exe
        self.passed = 0
        self.failed = 0

    def check(self, name, ok, detail=""):
        if ok:
            self.passed += 1
        else:
            self.failed += 1
            print(f"[FAIL] {name} {detail}")
        return ok

    # -- Dijkstra mode 2 -----------------------------------------------------
    def test_static(self):
        print(f"--- KIEM THU TINH ({len(STATIC_CASES)} ca, mode 2 + mode 5) ---")
        for cid, n, s, t, edges, expected in STATIC_CASES:
            code, out = run_exe(self.exe, graph_input(2, n, s, t, edges))
            if expected == -1:
                ok = code == 0 and "KHONG CO DUONG" in out
            else:
                path = parse_path(out)
                ok = (code == 0 and parse_total(out) == expected and path
                      and path[0] == s and path[-1] == t
                      and path_cost(path, edges) == expected)
            if self.check(cid, ok, f"\n   expected tong={expected}\n   output: {out.strip()}"):
                print(f"[PASS] {cid}")
            self._check_all_algorithms(cid, n, s, t, edges, expected)

    def _check_all_algorithms(self, cid, n, s, t, edges, expected):
        code, out = run_exe(self.exe, graph_input(5, n, s, t, edges))
        lines = [ln for ln in out.splitlines() if ln.startswith("algo=")]
        ok = code == 0 and len(lines) == len(ALGORITHMS)
        for ln in lines:
            name = ln.split()[0][5:]
            total = parse_total(ln)
            path = parse_path(ln)
            if total != expected:
                ok = False
                print(f"   {cid}/{name}: tong={total}, mong doi {expected}")
            elif expected >= 0 and (not path or path[0] != s or path[-1] != t
                                    or path_cost(path, edges) != expected):
                ok = False
                print(f"   {cid}/{name}: duong di khong hop le {path}")
            elif expected < 0 and path:
                ok = False
        self.check(f"{cid} (tat ca thuat toan)", ok)
        return ok

    # -- Fuzzing ---------------------------------------------------------------
    def test_fuzzing(self, num_tests):
        ref_name = "Python heapq" + (" + NetworkX" if nx else "")
        print(f"\n--- FUZZING: tat ca thuat toan vs {ref_name} ({num_tests} ca) ---")
        failures_before = self.failed
        for i in range(num_tests):
            n = random.randint(1, 30)
            m = random.randint(0, 3 * n)
            max_w = random.choice([1, 5, 100, 10000])
            edges = [(random.randint(1, n), random.randint(1, n), random.randint(0, max_w))
                     for _ in range(m)]
            s, t = random.randint(1, n), random.randint(1, n)
            expected = reference_dijkstra(n, s, t, edges)
            if nx is not None:
                G = nx.Graph()
                G.add_nodes_from(range(1, n + 1))
                for u, v, w in edges:
                    if u != v and (not G.has_edge(u, v) or G[u][v]["weight"] > w):
                        G.add_edge(u, v, weight=w)
                try:
                    nx_total = nx.dijkstra_path_length(G, s, t, weight="weight")
                except nx.NetworkXNoPath:
                    nx_total = -1
                self.check(f"fuzz#{i} reference", nx_total == expected,
                           f"heapq={expected} networkx={nx_total}")
            if not self._check_all_algorithms(f"fuzz#{i}", n, s, t, edges, expected):
                print(f"   input: n={n} s={s} t={t} edges={edges}")
                if self.failed - failures_before > 5:
                    print("   (dung fuzzing som vi qua nhieu loi)")
                    return
        if self.failed == failures_before:
            print(f"-> PASS toan bo {num_tests} ca fuzzing")

    # -- Heapsort --------------------------------------------------------------
    def test_heapsort(self):
        print("\n--- HEAPSORT (mode 1) ---")
        arrays = [[], [1], [2, 1], [5, 3, 17, 10, 84, 19, 6, 22, 9],
                  [3, 3, 3, 1, 1], list(range(50, 0, -1)),
                  [random.randint(-10**6, 10**6) for _ in range(500)]]
        for idx, arr in enumerate(arrays):
            inp = f"1\n{len(arr)}\n{' '.join(map(str, arr))}\n"
            code, out = run_exe(self.exe, inp)
            line = [ln for ln in out.splitlines() if ln.startswith("ket_qua=")]
            got = None
            if line:
                body = line[0][len("ket_qua=["):-2]
                got = [int(x) for x in body.split(",")] if body else []
            heap_line = [ln for ln in out.splitlines() if ln.startswith("heap=")]
            heap_ok = bool(heap_line)
            if heap_ok and arr:
                h = [int(x) for x in heap_line[0][len("heap=["):-2].split(",")]
                heap_ok = all(h[(i - 1) // 2] >= h[i] for i in range(1, len(h)))
            self.check(f"heapsort#{idx}", code == 0 and got == sorted(arr) and heap_ok,
                       f"got={got}")
        print("-> xong")

    # -- Lỗi đầu vào ---------------------------------------------------------
    def test_errors(self):
        print("\n--- XU LY LOI DAU VAO ---")
        for cid, inp, needle in ERROR_CASES:
            code, out = run_exe(self.exe, inp)
            ok = code != 0 and out.startswith("LOI:") and needle.lower() in out.lower()
            if self.check(cid, ok, f"output={out.strip()!r} code={code}"):
                print(f"[PASS] {cid}")

    # -- Stress / benchmark tự kiểm tra --------------------------------------
    def test_stress(self):
        print("\n--- STRESS (n=20000, m=100000, mode 3 tu doi chieu moi thuat toan) ---")
        n, m = 20000, 100000
        edges = [(random.randint(1, n), random.randint(1, n), random.randint(0, 1000))
                 for _ in range(m)]
        start = time.perf_counter()
        code, out = run_exe(self.exe, graph_input(3, n, 1, n, edges, extra="1"))
        elapsed = (time.perf_counter() - start) * 1000
        ok = code == 0 and "SAI KET QUA" not in out
        self.check("stress", ok, out)
        print(out.strip())
        print(f"-> tong thoi gian (gom I/O): {elapsed:.1f} ms")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", help="duong dan file thuc thi dijkstra")
    ap.add_argument("--fuzz", type=int, default=500, help="so ca fuzzing")
    ap.add_argument("--seed", type=int, default=None)
    ap.add_argument("--no-stress", action="store_true")
    args = ap.parse_args()

    seed = args.seed if args.seed is not None else random.randrange(10**9)
    random.seed(seed)
    print(f"seed={seed}  (chay lai voi --seed {seed} de tai hien)")

    r = Runner(find_exe(args.exe))
    r.test_static()
    r.test_heapsort()
    r.test_errors()
    r.test_fuzzing(args.fuzz)
    if not args.no_stress:
        r.test_stress()

    print(f"\n=> {r.passed} PASS, {r.failed} FAIL")
    if r.failed:
        print("=> TRANG THAI: CO LOI CAN SUA")
        sys.exit(1)
    print("=> TRANG THAI: DAT TOAN BO KIEM THU")


if __name__ == "__main__":
    main()
