"""RQ1: chạy ws_profile trên toàn bộ bộ dữ liệu, ghi CSV vào results/rq1/.

Chạy:  python scripts/rq1/run_rq1.py [--sources 20] [--seed 1] [--quick]
Yêu cầu: đã build (cmake --build build) và đã tải dữ liệu
(scripts/rq1/fetch_data.sh). Kết quả cũ trong results/rq1 bị ghi đè.
"""
import argparse
import os
import platform
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RAW = os.path.join(ROOT, "data", "raw")
OUT = os.path.join(ROOT, "results", "rq1")
EXE = os.path.join(ROOT, "build", "ws_profile.exe" if platform.system() == "Windows" else "ws_profile")

# (nhãn, họ đồ thị, tham số)
REAL = [
    ("NY", "road", ["--dimacs", f"{RAW}/USA-road-d.NY.gr.gz"]),
    ("BAY", "road", ["--dimacs", f"{RAW}/USA-road-d.BAY.gr.gz"]),
    ("NW", "road", ["--dimacs", f"{RAW}/USA-road-d.NW.gr.gz"]),
    ("NE", "road", ["--dimacs", f"{RAW}/USA-road-d.NE.gr.gz"]),
    ("CAL", "road", ["--dimacs", f"{RAW}/USA-road-d.CAL.gr.gz"]),
    ("roadNet-CA", "road", ["--edges", f"{RAW}/roadNet-CA.txt.gz", "--undirected", "--maxw", "1000"]),
    ("youtube", "social", ["--edges", f"{RAW}/com-youtube.ungraph.txt.gz", "--undirected", "--maxw", "1000"]),
    ("web-Google", "web", ["--edges", f"{RAW}/web-Google.txt.gz", "--maxw", "1000"]),
]
SYNTH = [
    ("grid", "synthetic", ["--grid", "1024", "1024", "--maxw", "1000"]),
    ("rgg", "synthetic", ["--rgg", "1048576", "4"]),
    ("gnm", "synthetic", ["--gnm", "1048576", "4194304", "--maxw", "1000"]),
    ("gnm-unit", "synthetic", ["--gnm", "1048576", "4194304", "--maxw", "1"]),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sources", type=int, default=20)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--quick", action="store_true", help="chi NY + grid, 3 nguon")
    args = ap.parse_args()

    if not os.path.isfile(EXE):
        sys.exit(f"Khong thay {EXE}. Hay build truoc: cmake --build build")
    os.makedirs(OUT, exist_ok=True)
    for f in ("ws_summary.csv", "ws_rank.csv", "ws_hist.csv"):
        p = os.path.join(OUT, f)
        if os.path.exists(p):
            os.remove(p)

    configs = REAL + SYNTH
    sources = args.sources
    if args.quick:
        configs = [REAL[0], SYNTH[0]]
        sources = 3
    for label, family, params in configs:
        files = [p for p in params if p.startswith(RAW)]
        if any(not os.path.isfile(f) for f in files):
            print(f"[bo qua] {label}: thieu du lieu (chay scripts/rq1/fetch_data.sh)")
            continue
        cmd = [EXE, *params, "--name", label, "--family", family, "--sources", str(sources),
               "--seed", str(args.seed), "--outdir", OUT]
        t = time.perf_counter()
        proc = subprocess.run(cmd, capture_output=True, text=True)
        if proc.returncode != 0:
            print(proc.stderr)
            sys.exit(f"LOI khi chay {label}")
        print(f"[ok] {label:12s} {time.perf_counter() - t:7.1f} s  {proc.stderr.splitlines()[0]}")
    print(f"Ket qua: {OUT}")


if __name__ == "__main__":
    main()
