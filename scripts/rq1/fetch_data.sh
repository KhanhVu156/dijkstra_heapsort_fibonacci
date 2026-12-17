#!/usr/bin/env bash
# Tải bộ dữ liệu cho RQ1 vào data/raw (không commit vào git).
# DIMACS 9th Challenge: trang gốc uniroma1.it đã ngừng (404 từ 2026) -> dùng
# bản lưu Internet Archive. Kiểm tra: gzip hợp lệ + dòng "p sp n m" khớp
# bảng công bố của DIMACS; riêng NY khớp SHA-256 đã công bố.
set -euo pipefail
cd "$(dirname "$0")/../.."
mkdir -p data/raw && cd data/raw

WB="https://web.archive.org/web"
BASE="http://www.diag.uniroma1.it/challenge9/data"
# loại(d=khoảng cách, t=thời gian)  tên  timestamp-wayback  "n m" mong đợi
DATASETS=(
  "d NY  2024 264346 733846"
  "d BAY 2024 321270 800172"
  "d NW  20230413130317 1207945 2840208"
  "d NE  20240123141930 1524453 3897636"
  "d CAL 20240122162928 1890815 4657742"
  "t NY  20240123141344 264346 733846"
  "t BAY 20240122164126 321270 800172"
  "t NW  20240123141251 1207945 2840208"
  "t NE  20240122163738 1524453 3897636"
  "t CAL 20240123141838 1890815 4657742"
)
for row in "${DATASETS[@]}"; do
  read -r kind name ts n m <<<"$row"
  f="USA-road-$kind.$name.gr.gz"
  if [[ ! -s $f ]]; then
    echo "Tai $f ..."
    curl -sSL --retry 3 --max-time 900 -o "$f.part" "$WB/${ts}id_/$BASE/USA-road-$kind/$f"
    mv "$f.part" "$f"
  fi
  got=$( (gzip -dc "$f" 2>/dev/null || true) | grep -m1 '^p sp' | awk '{print $3" "$4}')
  if [[ "$got" != "$n $m" ]]; then echo "LOI: $f co '$got', mong doi '$n $m'"; rm -f "$f"; exit 1; fi
  echo "OK  $f  n=$n m=$m"
done
echo "7b2446c7ffe6179efbc42af6812448e8cb782f12968ca2bb1d50d979343056d4  USA-road-d.NY.gr.gz" | sha256sum -c -

# SNAP (vô hướng, không trọng số -> trọng số ngẫu nhiên khi đọc)
for rel in roadNet-CA.txt.gz bigdata/communities/com-youtube.ungraph.txt.gz web-Google.txt.gz; do
  f=$(basename "$rel")
  if [[ ! -s $f ]]; then
    echo "Tai $f ..."
    curl -sSL --retry 3 --max-time 900 -o "$f.part" "https://snap.stanford.edu/data/$rel"
    mv "$f.part" "$f"
  fi
  if ! gzip -t "$f" 2>/dev/null; then echo "LOI: $f hong, xoa va tai lai"; rm -f "$f"; exit 1; fi
  echo "OK  $f"
done
