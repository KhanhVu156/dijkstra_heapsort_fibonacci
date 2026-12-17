# Dijkstra & Heapsort Benchmark Suite

Tìm đường đi ngắn nhất trên đồ thị vô hướng có trọng số không âm bằng **9 biến
thể hàng đợi ưu tiên** tự cài đặt, kèm thuật toán sắp xếp vun đống tại chỗ.
Lõi viết bằng C++17. Có CLI, module Python (pybind11), unit test, kiểm thử hộp
đen và benchmark.

[![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://isocpp.org/)
[![Python](https://img.shields.io/badge/Python-3.8%2B-yellow.svg)](https://www.python.org/)
[![CMake](https://img.shields.io/badge/CMake-3.14%2B-brightgreen.svg)](https://cmake.org/)

> Báo cáo đánh giá các điểm chưa đạt của phiên bản trước, nguyên nhân gốc và
> cách sửa: xem [EVALUATION.md](EVALUATION.md).

---

## Tổng quan

Dự án kết hợp **Đồ án 1 (Tìm đường đi ngắn nhất)** và **Đồ án 2 (Sắp xếp vun
đống)**. Mọi cấu trúc dữ liệu được tự cài đặt, không dùng `std::priority_queue`
cho các biến thể chính.

### Thuật toán đường đi ngắn nhất

| Tên (`algorithm`) | Hàng đợi | Độ phức tạp | Ghi chú |
|---|---|---|---|
| `csr` | Binary min-heap tự chế, lazy deletion | O((V+E) log V) | Mặc định |
| `fib` | Fibonacci Heap (CLRS) | O(E + V log V) amortized | decrease_key O(1) amortized |
| `pairing` | Pairing Heap (two-pass) | O(E log V) (thực tế rất nhanh) | |
| `hollow` | Hollow Heap (Hansen et al. 2015) | O(E + V log V) amortized | DAG, node rỗng |
| `relaxed` | Heap liên kết theo rank, cắt O(1) | | Biến thể **đơn giản hoá** của Relaxed Heap |
| `radix` | Radix Heap (monotone) | O(E + V log C) | Trọng số nguyên không âm |
| `dial` | Bucket queue vòng (C+1 bucket) | O(E + V·C) | Tốt khi trọng số nhỏ |
| `bidirectional` | 2 binary heap | | Tìm kiếm 2 phía xen kẽ (1 luồng) |
| `astar` | binary heap | | h = 0 (không có toạ độ), tương đương Dijkstra có thoát sớm |

### Heapsort
Max-heap 1-based, xây heap O(n), sắp xếp tại chỗ O(n log n) và bộ nhớ phụ O(1).
`day_xuong` dùng kỹ thuật "tạo hố" (hole technique): thay ba phép gán của một
lần swap bằng một phép gán ở mỗi tầng.

### So sánh công bằng giữa các heap
Bốn heap dạng node (`fib`, `pairing`, `hollow`, `relaxed`) có **cùng API**
(`insert`, `extract_min() -> (key, vertex)`, `decrease_key() -> handle`), chạy
qua **cùng một hàm Dijkstra** (template) và cấp phát node từ **cùng một
`NodePool`** ([src/node_pool.h](src/node_pool.h)). Không heap nào cấp phát động
trong `extract_min`. Nhờ vậy chênh lệch thời gian phản ánh cấu trúc dữ liệu, không
phản ánh bộ cấp phát. Khi build với ASan, pool đánh dấu (poison) các slot đã
giải phóng nên lỗi use-after-free vẫn bị phát hiện.

### Kỹ thuật hiệu năng
- **CSR (Compressed Sparse Row):** đồ thị lưu trong 3 mảng liên tục, duyệt kề tuần tự nên thân thiện với cache.
- **FastScanner:** đọc stdin bằng `fread` theo khối 1 MiB.
- **LTO** bật mặc định nếu trình biên dịch hỗ trợ. `-march=native` là tuỳ chọn (`-DENABLE_NATIVE_OPT=ON`).

---

## Cấu trúc thư mục

```text
├── src/
│   ├── dijkstra.h / .cpp       # CSR, MinHeap, FastScanner, 9 thuật toán, registry run_algorithm()
│   ├── fibonacci_heap.h / .cpp # Fibonacci Heap
│   ├── advanced_heaps.h / .cpp # Pairing, Radix, Hollow, Relaxed Heap
│   ├── node_pool.h             # Bộ cấp phát node dùng chung cho mọi heap dạng node
│   ├── heapsort.cpp            # Heapsort (hole technique)
│   └── main.cpp                # CLI (mode 1-5)
├── bindings/pybind_wrapper.cpp # Module Python dijkstra_cpp
├── tests/unit_tests.cpp        # Unit test C++ (heap vs std::multiset, thuật toán vs Bellman-Ford)
├── scripts/
│   ├── common.py               # Tìm exe, gọi CLI, Dijkstra tham chiếu
│   ├── test_suite.py           # Kiểm thử hộp đen: tĩnh, lỗi đầu vào, heapsort, fuzzing, stress
│   ├── benchmark.py            # Benchmark 9 thuật toán + heapsort
│   └── visualize.py            # Vẽ đồ thị & đường đi (NetworkX/Matplotlib)
├── .github/workflows/ci.yml    # CI: Linux/Windows/macOS + sanitizer
├── CMakeLists.txt
└── EVALUATION.md               # Đánh giá & root cause
```

---

## Build

Cần CMake ≥ 3.14 và một trình biên dịch C++17 (GCC, Clang, MSVC hoặc MinGW).

```bash
cmake -S . -B build
cmake --build build -j          # Windows/MSVC: thêm --config Release
```

Các tuỳ chọn:

| Option | Mặc định | Ý nghĩa |
|---|---|---|
| `BUILD_PYTHON_MODULE` | ON | Build `dijkstra_cpp` nếu tìm thấy pybind11, không có thì tự bỏ qua |
| `ENABLE_NATIVE_OPT` | OFF | `-march=native` (binary chỉ chạy trên CPU cùng loại) |
| `ENABLE_LTO` | ON | Link Time Optimization |
| `ENABLE_SANITIZERS` | OFF | AddressSanitizer + UBSan (GCC/Clang) |
| `BUILD_TESTING` | ON | Build `unit_tests` và đăng ký với `ctest` |

Module Python cần pybind11:
```bash
pip install pybind11
cmake -S . -B build -Dpybind11_DIR="$(python -c 'import pybind11;print(pybind11.get_cmake_dir())')"
```

**Windows (MSYS2 UCRT64):**
```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-python
cmake -S . -B build -G "MinGW Makefiles" && cmake --build build -j
```

---

## Sử dụng

### CLI

Dòng đầu tiên của stdin là mode:

| Mode | Đầu vào | Đầu ra |
|---|---|---|
| 1 | `n` rồi n số | `heap=[...]` (sau khi xây heap), `ket_qua=[...]` |
| 2 | `n m`, m dòng `u v w`, rồi `s t` | `d=[...]` (khoảng cách mọi đỉnh), `duong=[...]; tong=X` hoặc `KHONG CO DUONG` |
| 3 | như mode 2, tuỳ chọn thêm số lần lặp `R` | Thời gian (min của R lần) của 9 thuật toán, tự đối chiếu kết quả (`OK` / `SAI KET QUA`) |
| 4 | như mode 1 | Thời gian Heapsort |
| 5 | như mode 2 | `algo=<tên> tong=X duong=[...]` cho cả 9 thuật toán |

```bash
printf "2\n3 3\n1 2 4\n1 3 1\n3 2 2\n1 2\n" | ./build/dijkstra
# d=[0, 3, 1];
# duong=[1, 3, 2]; tong=3
```

Đầu vào lỗi (đỉnh ngoài `[1, n]`, trọng số âm, thiếu dữ liệu, ký tự lạ, nguy cơ
tràn số) in ra dòng bắt đầu bằng `LOI:` và trả mã thoát 1.

### Python

```python
import dijkstra_cpp as d                       # PYTHONPATH=build
edges = [(1, 2, 4), (1, 3, 1), (3, 2, 2)]
d.run(3, 1, 2, edges)                          # {'path': [1, 3, 2], 'total': 3, 'pops':..., ...}
d.run(3, 1, 2, edges, algorithm="hollow")
d.distances(3, 1, edges)                       # [0, 3, 1]  (-1 = không tới được)
d.heapsort([5, 1, 4])                          # [1, 4, 5]
d.algorithms()                                 # 9 tên thuật toán
```
Đầu vào không hợp lệ ném ra `ValueError`.

---

## Kiểm thử

```bash
ctest --test-dir build --output-on-failure     # unit test C++ + test_suite.py
```

- **`unit_tests`** (C++): mỗi heap chạy hàng trăm chuỗi insert/decrease_key/extract_min ngẫu nhiên, so với `std::multiset`. Có ca hồi quy cho Radix Heap. Heapsort được kiểm trên nhiều kích thước và phân bố dữ liệu. 9 thuật toán được so với Bellman-Ford trên 1500 đồ thị ngẫu nhiên (kiểm tra cả độ dài và tính hợp lệ của đường đi), kèm các test kiểm tra đầu vào.
- **`scripts/test_suite.py`**: 17 ca tĩnh (mỗi ca kiểm tra cả 9 thuật toán), 9 ca lỗi đầu vào, heapsort, fuzzing đối chiếu với Dijkstra thuần Python (và NetworkX nếu có cài), stress test 20k đỉnh / 100k cạnh. Hỗ trợ `--seed` để tái hiện lỗi.
- **Sanitizer:**
  ```bash
  cmake -S . -B build-asan -DENABLE_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug
  cmake --build build-asan && ctest --test-dir build-asan
  ```

## Benchmark & trực quan hoá

```bash
python scripts/benchmark.py --reps 5
pip install networkx matplotlib
python scripts/visualize.py              # mở cửa sổ
python scripts/visualize.py --out figs   # lưu PNG
```

Kết quả tham khảo (Release, Linux x86-64, V = 200 000, E = 1 000 000, max_w = 1000):
Bidirectional ~0.7 ms, Dial ~18 ms, Radix ~19 ms, CSR ~34 ms, Pairing ~86 ms,
Fibonacci ~105 ms, Hollow ~124 ms. Các heap dùng con trỏ có cận lý thuyết tốt
hơn, nhưng thực tế chậm hơn binary heap mảng vì hằng số lớn và nhiều cache miss.

---

## Giới hạn
- Chỉ hỗ trợ đồ thị **vô hướng** với trọng số **nguyên không âm**. Khuyên (u = u) bị bỏ qua, cạnh song song được giữ lại.
- Khoảng cách dùng `int` với `INF = 10^9`. Đồ thị có `min(tổng trọng số, (n−1)·max_w) ≥ 10^9` bị từ chối để tránh tràn số.
- Dial cấp phát `max_w + 1` bucket, nên chậm khi trọng số lớn.
- A\* dùng h = 0 vì đầu vào không có toạ độ.
