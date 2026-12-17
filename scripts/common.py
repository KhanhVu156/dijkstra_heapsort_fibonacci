"""Tiện ích dùng chung cho các script: tìm file thực thi, gọi CLI, parse kết quả."""
import heapq
import os
import platform
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE_NAME = "dijkstra.exe" if platform.system() == "Windows" else "dijkstra"


def find_exe(explicit=None):
    """Tìm file thực thi: tham số --exe > biến môi trường DIJKSTRA_EXE > build/."""
    candidates = []
    if explicit:
        candidates.append(explicit)
    if os.environ.get("DIJKSTRA_EXE"):
        candidates.append(os.environ["DIJKSTRA_EXE"])
    for sub in ("build", os.path.join("build", "Release"), os.path.join("build", "Debug")):
        candidates.append(os.path.join(ROOT, sub, EXE_NAME))
    for c in candidates:
        if os.path.isfile(c):
            return c
    sys.exit(
        "FATAL: Khong tim thay file thuc thi. Hay build truoc:\n"
        "  cmake -S . -B build && cmake --build build\n"
        "hoac chi dinh --exe / bien moi truong DIJKSTRA_EXE."
    )


def run_exe(exe, input_str, timeout=120):
    proc = subprocess.run(
        [exe], input=input_str, text=True, capture_output=True,
        encoding="utf-8", timeout=timeout,
    )
    return proc.returncode, proc.stdout


def graph_input(mode, n, s, t, edges, extra=""):
    lines = [str(mode), f"{n} {len(edges)}"]
    lines += [f"{u} {v} {w}" for u, v, w in edges]
    lines.append(f"{s} {t}")
    if extra:
        lines.append(extra)
    return "\n".join(lines) + "\n"


_PATH_RE = re.compile(r"duong=\[([^\]]*)\]")
_TOTAL_RE = re.compile(r"tong=(-?\d+)")


def parse_path(text):
    m = _PATH_RE.search(text)
    if not m or not m.group(1).strip():
        return []
    return [int(x) for x in m.group(1).split(",")]


def parse_total(text):
    m = _TOTAL_RE.search(text)
    return int(m.group(1)) if m else None


def reference_dijkstra(n, s, t, edges):
    """Dijkstra thuần Python (heapq) làm chuẩn đối chiếu. Trả về tổng hoặc -1."""
    adj = [[] for _ in range(n + 1)]
    for u, v, w in edges:
        if u != v:
            adj[u].append((v, w))
            adj[v].append((u, w))
    dist = [None] * (n + 1)
    dist[s] = 0
    pq = [(0, s)]
    while pq:
        d, u = heapq.heappop(pq)
        if d > dist[u]:
            continue
        if u == t:
            return d
        for v, w in adj[u]:
            nd = d + w
            if dist[v] is None or nd < dist[v]:
                dist[v] = nd
                heapq.heappush(pq, (nd, v))
    return -1 if dist[t] is None else dist[t]


def path_cost(path, edges):
    """Tổng trọng số của path (dùng cạnh nhỏ nhất nếu có cạnh song song).
    Trả về None nếu path đi qua cạnh không tồn tại."""
    best = {}
    for u, v, w in edges:
        if u == v:
            continue
        k = (min(u, v), max(u, v))
        best[k] = min(w, best.get(k, w))
    total = 0
    for a, b in zip(path, path[1:]):
        k = (min(a, b), max(a, b))
        if k not in best:
            return None
        total += best[k]
    return total
