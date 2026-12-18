"""RQ2 (phần B): đo thời gian thật của 12 hàng đợi ưu tiên trong Dijkstra.

Chạy:  python scripts/rq2/run_rq2.py [--quick] [--reps 5] [--no-pin]
Mặc định ghim vào 1 nhân CPU (taskset -c 2) nếu có taskset.
Kết quả: results/rq2/bench.csv (ghi đè).

Thiết kế thực nghiệm:
  - Trọng số thực (khoảng cách + thời gian DIMACS, SNAP) để trả lời câu hỏi
    thực tiễn.
  - Trọng số đối nghịch "decoy" (từ RQ1b) trên cùng cấu trúc: nơi lý thuyết
    dự đoán heap working-set có lợi thế.
  - Đối chứng dương: đồ thị comb của Haeupler et al. — heap timestamp-optimal
    PHẢI thắng ở quy mô đủ lớn nếu cài đặt đúng.
  - Workload: SSSP đầy đủ và truy vấn cục bộ (chốt 64 / 1024 / 16384 đỉnh).
"""
import argparse
import os
import platform
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RAW = os.path.join(ROOT, "data", "raw")
OUT = os.path.join(ROOT, "results", "rq2")
EXE = os.path.join(ROOT, "build", "bench_sssp.exe" if platform.system() == "Windows" else "bench_sssp")

# Tham số mồi nhử mạnh nhất KHÔNG gây tràn int32 (h hữu hạn), chọn từ RQ1b
DECOY = ["--reweight", "decoy", "--rw-p", "0.1", "--rw-h", "1000", "--weights-label", "decoy(p=0.1;h=1000)"]

GRAPHS = [
    # (nhãn, họ, tham số nạp, [(nhãn trọng số, tham số)])
    ("NY", "road", ["--dimacs", f"{RAW}/USA-road-d.NY.gr.gz"],
     [("real", ["--weights-label", "real"]), ("decoy", DECOY)]),
    ("NY-t", "road", ["--dimacs", f"{RAW}/USA-road-t.NY.gr.gz"], [("real", ["--weights-label", "real-time"])]),
    ("CAL", "road", ["--dimacs", f"{RAW}/USA-road-d.CAL.gr.gz"],
     [("real", ["--weights-label", "real"]), ("decoy", DECOY)]),
    ("CAL-t", "road", ["--dimacs", f"{RAW}/USA-road-t.CAL.gr.gz"], [("real", ["--weights-label", "real-time"])]),
    ("youtube", "social", ["--edges", f"{RAW}/com-youtube.ungraph.txt.gz", "--undirected", "--maxw", "1000"],
     [("real", ["--weights-label", "uniform1000"])]),
    ("grid", "synthetic", ["--grid", "1024", "1024", "--maxw", "1000"], [("real", ["--weights-label", "uniform1000"])]),
]

# (workload, settle, số truy vấn cho đồ thị cỡ ~1M đỉnh)
WORKLOADS = [("sssp", 0, 5), ("local", 64, 20000), ("local", 1024, 4000), ("local", 16384, 400)]

COMB = [("comb", "control", ["--comb", "1024", "1048576"]), ("comb", "control", ["--comb", "4096", "16777216"])]


def run(cmd, label, pin):
    if pin:
        cmd = ["taskset", "-c", "2", *cmd]
    t = time.perf_counter()
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        print(p.stderr)
        sys.exit(f"LOI: {label} (ma {p.returncode})")
    print(f"[ok] {label:44s} {time.perf_counter() - t:7.1f} s", flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--reps", type=int, default=5)
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--no-pin", action="store_true")
    ap.add_argument("--resume", action="store_true",
                    help="giu bench.csv cu, bo qua cac lan chay da co ket qua")
    args = ap.parse_args()
    pin = not args.no_pin and shutil.which("taskset") is not None
    if not os.path.isfile(EXE):
        sys.exit(f"Khong thay {EXE}")
    os.makedirs(OUT, exist_ok=True)
    csv_path = os.path.join(OUT, "bench.csv")
    done = set()
    if args.resume and os.path.exists(csv_path):
        import csv
        with open(csv_path, newline="") as f:
            done = {(r["graph"], r["weights"], r["workload"], r["settle"]) for r in csv.DictReader(f)}
        print(f"[resume] da co {len(done)} cau hinh")
    elif os.path.exists(csv_path):
        os.remove(csv_path)

    graphs = GRAPHS[:1] if args.quick else GRAPHS
    scale = 10 if args.quick else 1
    common = ["--reps", str(args.reps), "--seed", "1", "--outdir", OUT]
    for label, family, load, weight_list in graphs:
        if any(p.startswith(RAW) and not os.path.isfile(p) for p in load):
            print(f"[bo qua] {label}: thieu du lieu")
            continue
        for wname, wargs in weight_list:
            for wl, settle, q in WORKLOADS:
                q = max(1, q // scale)
                wlabel = wargs[wargs.index("--weights-label") + 1]
                if (label, wlabel, wl, str(settle)) in done:
                    print(f"[da co] {label}/{wname}/{wl}{settle or ''}")
                    continue
                extra = ["--workload", wl, "--queries", str(q)] + (["--settle", str(settle)] if wl == "local" else [])
                run([EXE, *load, *wargs, "--name", label, "--family", family, *extra, *common],
                    f"{label}/{wname}/{wl}{settle or ''}", pin)
    for label, family, load in (COMB[:1] if args.quick else COMB):
        if any(d[0] == f"{label}{load[1]}" for d in done):
            print(f"[da co] {label} t={load[1]}")
            continue
        run([EXE, *load, "--name", f"{label}{load[1]}", "--family", family, "--workload", "sssp",
             "--queries", "1", *common], f"{label} t={load[1]} r={load[2]}", pin)
    print(f"Ket qua: {OUT}/bench.csv")


if __name__ == "__main__":
    main()
