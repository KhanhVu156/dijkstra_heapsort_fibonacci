"""RQ3 (phần C): hàng đợi ưu tiên tăng cường học (LAPQ, Benomar & Coester,
NeurIPS 2024) đo bằng THỜI GIAN THẬT, so với baseline mạnh.

Bài báo gốc chỉ báo cáo số phép so sánh và chỉ so với binary/Fibonacci heap.
Câu hỏi ở đây: lợi thế về số so sánh có chuyển thành lợi thế thời gian không,
khi (i) tính cả chi phí tạo dự đoán, (ii) so với 4-ary heap, radix heap, Dial?

Chạy:  python scripts/rq3/run_rq3.py [--quick] [--reps 5] [--no-pin]
Kết quả: results/rq3/bench.csv (ghi đè). Ghim 1 nhân (taskset -c 2).

Heap:
  binary, dary4, radix, dial      — baseline (lazy deletion)
  binary_cnt                      — binary heap đếm so sánh (chỉ lấy cmps)
  lapq_bsearch                    — đúng thiết lập §6.2: R̂(d) = r(d, D̂),
                                    D̂ = khoá của 1 lần Dijkstra từ nguồn ngẫu nhiên
  lapq_cdf                        — cùng D̂, dự đoán O(1) bằng CDF gộp thùng
  lapq_oracle                     — D̂ lấy từ CHÍNH nguồn truy vấn (≈ dự đoán hoàn hảo)
  lapq_front / lapq_plain         — ablation: bỏ dự đoán (finger = min / skip list thuần)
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
OUT = os.path.join(ROOT, "results", "rq3")
EXE = os.path.join(ROOT, "build", "bench_sssp.exe" if platform.system() == "Windows" else "bench_sssp")

HEAPS = "binary,dary4,radix,dial,binary_cnt,lapq_bsearch,lapq_cdf,lapq_oracle,lapq_front,lapq_plain"
DECOY = ["--reweight", "decoy", "--rw-p", "0.1", "--rw-h", "1000", "--weights-label", "decoy(p=0.1;h=1000)"]

GRAPHS = [
    ("NY", "road", ["--dimacs", f"{RAW}/USA-road-d.NY.gr.gz"],
     [("real", ["--weights-label", "real"]), ("decoy", DECOY)]),
    ("NY-t", "road", ["--dimacs", f"{RAW}/USA-road-t.NY.gr.gz"], [("real", ["--weights-label", "real-time"])]),
    ("BAY", "road", ["--dimacs", f"{RAW}/USA-road-d.BAY.gr.gz"], [("real", ["--weights-label", "real"])]),
    ("CAL", "road", ["--dimacs", f"{RAW}/USA-road-d.CAL.gr.gz"], [("real", ["--weights-label", "real"])]),
    ("CAL-t", "road", ["--dimacs", f"{RAW}/USA-road-t.CAL.gr.gz"], [("real", ["--weights-label", "real-time"])]),
    ("roadNet-CA", "road", ["--edges", f"{RAW}/roadNet-CA.txt.gz", "--undirected", "--maxw", "1000"],
     [("real", ["--weights-label", "uniform1000"])]),
    ("youtube", "social", ["--edges", f"{RAW}/com-youtube.ungraph.txt.gz", "--undirected", "--maxw", "1000"],
     [("real", ["--weights-label", "uniform1000"])]),
    ("grid", "synthetic", ["--grid", "1024", "1024", "--maxw", "1000"], [("real", ["--weights-label", "uniform1000"])]),
]

WORKLOADS = [("sssp", 0, 5), ("local", 1024, 2000)]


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
                heaps = HEAPS if wname == "real" else HEAPS.replace("dial,", "")  # Dial: C quá lớn
                run([EXE, *load, *wargs, "--name", label, "--family", family, *extra, *common,
                     "--heaps", heaps],
                    f"{label}/{wname}/{wl}{settle or ''}", pin)
    print(f"Ket qua: {OUT}/bench.csv")


if __name__ == "__main__":
    main()
