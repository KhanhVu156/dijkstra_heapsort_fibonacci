"""RQ1b: trên CÙNG cấu trúc đồ thị, so trọng số thực với các họ trọng số tổng
hợp và đối nghịch. Ghi kết quả vào results/rq1b/.

Chạy:  python scripts/rq1b/run_rq1b.py [--sources 10] [--seed 1] [--quick]
"""
import argparse
import os
import platform
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RAW = os.path.join(ROOT, "data", "raw")
OUT = os.path.join(ROOT, "results", "rq1b")
EXE = os.path.join(ROOT, "build", "ws_profile.exe" if platform.system() == "Windows" else "ws_profile")

# Cấu trúc đồ thị: (nhãn, họ, tham số nạp, [các bộ trọng số thực bổ sung])
TOPOLOGIES = [
    ("NY", "road", ["--dimacs", f"{RAW}/USA-road-d.NY.gr.gz"], [("time", ["--dimacs", f"{RAW}/USA-road-t.NY.gr.gz"])]),
    ("BAY", "road", ["--dimacs", f"{RAW}/USA-road-d.BAY.gr.gz"], [("time", ["--dimacs", f"{RAW}/USA-road-t.BAY.gr.gz"])]),
    ("NW", "road", ["--dimacs", f"{RAW}/USA-road-d.NW.gr.gz"], [("time", ["--dimacs", f"{RAW}/USA-road-t.NW.gr.gz"])]),
    ("NE", "road", ["--dimacs", f"{RAW}/USA-road-d.NE.gr.gz"], [("time", ["--dimacs", f"{RAW}/USA-road-t.NE.gr.gz"])]),
    ("CAL", "road", ["--dimacs", f"{RAW}/USA-road-d.CAL.gr.gz"], [("time", ["--dimacs", f"{RAW}/USA-road-t.CAL.gr.gz"])]),
    ("roadNet-CA", "road", ["--edges", f"{RAW}/roadNet-CA.txt.gz", "--undirected", "--maxw", "1000"], []),
    ("youtube", "social", ["--edges", f"{RAW}/com-youtube.ungraph.txt.gz", "--undirected", "--maxw", "1000"], []),
    ("grid", "synthetic", ["--grid", "1024", "1024", "--maxw", "1000"], []),
]

DECOY_P = [0.0003, 0.001, 0.003, 0.01, 0.03, 0.1, 0.3]
BIMODAL_P = [0.001, 0.01, 0.1]

# (tên mô hình trọng số, tham số reweight)
WEIGHT_MODELS = (
    [("real", ["--reweight", "real", "--weights-label", "real"]),
     ("shuffle", ["--reweight", "shuffle"]),
     ("unit", ["--reweight", "unit"]),
     ("uniform", ["--reweight", "uniform"]),
     ("exp", ["--reweight", "exp"]),
     ("pareto1.5", ["--reweight", "pareto", "--rw-p", "1.5"]),
     ("pareto1.1", ["--reweight", "pareto", "--rw-p", "1.1"])]
    + [(f"decoy{p}", ["--reweight", "decoy", "--rw-p", str(p)]) for p in DECOY_P]
    + [(f"decoy{p}h10", ["--reweight", "decoy", "--rw-p", str(p), "--rw-h", "10"]) for p in DECOY_P]
    + [(f"bimodal{p}", ["--reweight", "bimodal", "--rw-p", str(p)]) for p in BIMODAL_P]
    + [(f"bimodal{p}h10", ["--reweight", "bimodal", "--rw-p", str(p), "--rw-h", "10"]) for p in BIMODAL_P]
)


def run(cmd, label):
    t = time.perf_counter()
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if proc.returncode != 0:
        print(proc.stderr)
        sys.exit(f"LOI khi chay {label}")
    print(f"[ok] {label:32s} {time.perf_counter() - t:6.1f} s", flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sources", type=int, default=10)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--quick", action="store_true")
    # Chạy bù khi một lần chạy bị gián đoạn: chỉ một cấu trúc, từ một mô hình,
    # ghi nối vào CSV hiện có (vd: --only grid --from-model decoy0.003 --append)
    ap.add_argument("--only", help="chi chay cau truc nay")
    ap.add_argument("--from-model", help="bat dau tu mo hinh trong so nay")
    ap.add_argument("--append", action="store_true", help="khong xoa CSV cu")
    args = ap.parse_args()
    if not os.path.isfile(EXE):
        sys.exit(f"Khong thay {EXE}")
    os.makedirs(OUT, exist_ok=True)
    for f in ("ws_summary.csv", "ws_rank.csv", "ws_hist.csv"):
        if not args.append and os.path.exists(os.path.join(OUT, f)):
            os.remove(os.path.join(OUT, f))

    topologies = TOPOLOGIES[:1] if args.quick else TOPOLOGIES
    models = WEIGHT_MODELS[:3] + WEIGHT_MODELS[7:9] if args.quick else WEIGHT_MODELS
    if args.only:
        topologies = [t for t in topologies if t[0] == args.only]
        if not topologies:
            sys.exit(f"Khong co cau truc {args.only}")
    if args.from_model:
        names = [m[0] for m in models]
        if args.from_model not in names:
            sys.exit(f"Khong co mo hinh {args.from_model}")
        models = models[names.index(args.from_model):]
    common = ["--sources", str(args.sources), "--seed", str(args.seed), "--model", "dk", "--outdir", OUT]
    for label, family, load, extra_real in topologies:
        if any(p.startswith(RAW) and not os.path.isfile(p) for p in load):
            print(f"[bo qua] {label}: thieu du lieu")
            continue
        for wname, wargs in models:
            run([EXE, *load, *wargs, "--name", label, "--family", family, *common], f"{label} / {wname}")
        for rname, rload in extra_real:
            if all(os.path.isfile(p) for p in rload if p.startswith(RAW)):
                run([EXE, *rload, "--reweight", "real", "--weights-label", f"real-{rname}",
                     "--name", label, "--family", family,
                     *common], f"{label} / real-{rname}")
    print(f"Ket qua: {OUT}")


if __name__ == "__main__":
    main()
