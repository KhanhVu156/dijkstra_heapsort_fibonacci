# RQ3 — LAPQ đo bằng thời gian thật (tự sinh)

## Bảng 1 — Số phép so sánh (thước đo của bài báo), chuẩn hoá theo binary heap

| Đồ thị | Trọng số | Workload | binary (cmps/push) | lapq_bsearch | lapq_cdf | lapq_oracle | lapq_front | lapq_plain |
|---|---|---|---|---|---|---|---|---|
| NY | real | SSSP | 10.5 | 0.52 | 0.53 | 0.38 | 2.22 | 1.60 |
| NY | real | local 1024 | 7.0 | 0.59 | 0.59 | 0.53 | 1.97 | 1.48 |
| NY | decoy(p=0.1;h=1000) | SSSP | 17.7 | 0.44 | 0.57 | 0.23 | 1.44 | 1.29 |
| NY | decoy(p=0.1;h=1000) | local 1024 | 8.1 | 0.53 | 0.59 | 0.48 | 1.77 | 1.51 |
| NY-t | real-time | SSSP | 11.5 | 0.48 | 0.49 | 0.35 | 2.28 | 1.63 |
| NY-t | real-time | local 1024 | 7.1 | 0.57 | 0.57 | 0.52 | 2.02 | 1.52 |
| BAY | real | SSSP | 10.2 | 0.48 | 0.48 | 0.39 | 2.11 | 1.56 |
| BAY | real | local 1024 | 6.8 | 0.76 | 0.76 | 0.54 | 1.88 | 1.44 |
| CAL | real | SSSP | 11.3 | 0.47 | 0.48 | 0.35 | 2.08 | 1.55 |
| CAL | real | local 1024 | 6.8 | 0.67 | 0.67 | 0.54 | 1.77 | 1.40 |
| CAL-t | real-time | SSSP | 12.3 | 0.44 | 0.45 | 0.33 | 2.15 | 1.59 |
| CAL-t | real-time | local 1024 | 7.0 | 0.65 | 0.65 | 0.53 | 1.82 | 1.43 |
| roadNet-CA | uniform1000 | SSSP | 15.0 | 0.32 | 0.32 | 0.26 | 2.33 | 1.64 |
| roadNet-CA | uniform1000 | local 1024 | 8.1 | 0.53 | 0.53 | 0.46 | 2.27 | 1.68 |
| youtube | uniform1000 | SSSP | 20.9 | 0.71 | 0.71 | 0.19 | 2.44 | 1.68 |
| youtube | uniform1000 | local 1024 | 2.5 | 6.49 | 6.49 | 1.62 | 16.66 | 11.87 |
| grid | uniform1000 | SSSP | 12.8 | 0.36 | 0.36 | 0.31 | 2.21 | 1.57 |
| grid | uniform1000 | local 1024 | 7.8 | 0.53 | 0.53 | 0.46 | 2.01 | 1.50 |

## Bảng 2 — Thời gian trung vị / nhanh nhất (1.00 = nhanh nhất)

| Đồ thị | Trọng số | Workload | ns/pop tốt nhất | binary | dary4 | radix | dial | lapq_bsearch | lapq_cdf | lapq_oracle | lapq_front | lapq_plain |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| NY | real | SSSP | 45 (binary) | **1.00** | 1.53 | 1.90 | 1.04 | 3.14 | 2.15 | 2.92 | 3.14 | 2.71 |
| NY | real | local 1024 | 40 (binary) | **1.00** | 1.24 | 2.05 | 1.31 | 3.15 | 2.08 | 2.85 | 2.75 | 2.46 |
| NY | decoy(p=0.1;h=1000) | SSSP | 73 (binary) | **1.00** | 1.21 | 1.26 | – | 2.43 | 2.03 | 2.17 | 2.48 | 2.14 |
| NY | decoy(p=0.1;h=1000) | local 1024 | 49 (binary) | **1.00** | 1.18 | 1.67 | – | 3.16 | 2.09 | 3.51 | 2.39 | 2.16 |
| NY-t | real-time | SSSP | 48 (binary) | **1.00** | 1.56 | 1.85 | 1.05 | 3.14 | 2.16 | 2.92 | 3.26 | 2.77 |
| NY-t | real-time | local 1024 | 40 (binary) | **1.00** | 1.29 | 2.06 | 1.94 | 3.24 | 2.12 | 2.93 | 2.85 | 2.52 |
| BAY | real | SSSP | 43 (binary) | **1.00** | 1.47 | 1.93 | 1.07 | 3.17 | 2.13 | 2.95 | 3.04 | 2.65 |
| BAY | real | local 1024 | 38 (binary) | **1.00** | 1.24 | 2.09 | 1.66 | 3.24 | 2.37 | 2.94 | 2.75 | 2.49 |
| CAL | real | SSSP | 57 (binary) | **1.00** | 1.40 | 1.63 | 1.12 | 2.78 | 1.90 | 2.59 | 2.66 | 2.35 |
| CAL | real | local 1024 | 52 (binary) | **1.00** | 1.17 | 1.86 | 2.31 | 2.73 | 1.98 | 2.54 | 2.24 | 2.09 |
| CAL-t | real-time | SSSP | 62 (binary) | **1.00** | 1.37 | 1.58 | 1.39 | 2.77 | 1.95 | 2.54 | 2.76 | 2.44 |
| CAL-t | real-time | local 1024 | 52 (binary) | **1.00** | 1.22 | 1.87 | 4.67 | 2.79 | 1.97 | 2.55 | 2.29 | 2.12 |
| roadNet-CA | uniform1000 | SSSP | 51 (dial) | 1.71 | 2.34 | 1.47 | **1.00** | 4.16 | 2.80 | 4.05 | 5.36 | 4.66 |
| roadNet-CA | uniform1000 | local 1024 | 61 (dial) | 1.09 | 1.33 | 1.67 | **1.00** | 2.86 | 2.00 | 2.65 | 2.67 | 2.34 |
| youtube | uniform1000 | SSSP | 81 (dial) | 2.97 | 2.76 | 1.25 | **1.00** | 7.92 | 5.93 | 6.10 | 9.97 | 8.85 |
| youtube | uniform1000 | local 1024 | 1291 (dial) | 1.69 | 1.33 | 1.09 | **1.00** | 27.73 | 19.30 | 47.90 | 28.01 | 23.35 |
| grid | uniform1000 | SSSP | 55 (dial) | 1.43 | 1.90 | 1.56 | **1.00** | 3.41 | 2.31 | 3.36 | 3.77 | 3.39 |
| grid | uniform1000 | local 1024 | 59 (dial) | 1.05 | 1.29 | 1.72 | **1.00** | 2.69 | 1.92 | 2.51 | 2.46 | 2.21 |

Số lần nhanh nhất: binary 12, dial 6
