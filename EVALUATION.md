# Đánh giá tổng quan & phân tích nguyên nhân gốc (Root Cause)

Tài liệu ghi lại các điểm chưa đạt của phiên bản trước (commit `8f7a0e3`),
nguyên nhân gốc, cách sửa và cách kiểm chứng. Mọi lỗi dưới đây đều đã được
**tái hiện thực tế** (bằng AddressSanitizer hoặc test đối chiếu) trước khi sửa.

## 1. Tóm tắt

| Mức độ | Số lượng | Ví dụ |
|---|---|---|
| Nghiêm trọng (crash / kết quả sai) | 6 | Fibonacci Heap và Hollow Heap bị use-after-free, Radix Heap lấy ra sai thứ tự, mảng `d` in sai |
| Cao (build, an toàn đầu vào) | 4 | CMake không cấu hình được nếu thiếu pybind11, chưa kiểm tra đỉnh nằm ngoài khoảng, có thể tràn số |
| Trung bình (kiểm thử, đo đạc) | 5 | 8/9 thuật toán không được test, fuzzing báo lỗi giả, benchmark không kiểm tra kết quả |
| Tài liệu | 6 | README mô tả sai số ca test, giới hạn n=50 không tồn tại, nói "2 luồng" |

**Nguyên nhân gốc chung:** dự án được mở rộng thêm nhiều cấu trúc heap
(Fibonacci, Pairing, Radix, Hollow, Relaxed) nhưng **bộ kiểm thử chỉ gọi mode 2,
tức là chỉ chạy `dijkstra_csr`**. 8 cài đặt còn lại chỉ được chạy trong mode
benchmark, nơi kết quả bị bỏ đi và chỉ in thời gian. Vì vậy các lỗi crash và
lỗi sai kết quả không bao giờ lộ ra. Đây là vấn đề quy trình: không có bước
kiểm chứng tự động cho mã mới, không build với sanitizer và không có CI.

---

## 2. Lỗi nghiêm trọng (crash / kết quả sai)

### 2.1 Fibonacci Heap: `extract_min` làm mất toàn bộ con của node min (use-after-free)
- **Triệu chứng:** ASan báo `heap-use-after-free` tại `fibonacci_heap.cpp:97`; bản build thường bị segfault.
- **Root cause:** khi nối danh sách con vào root list, code gán `child->left = z` **trước** khi đọc `last_child = child->left`, nên `last_child` chính là `z`. Các con không bao giờ vào root list, nhưng vẫn giữ con trỏ tới `z`. Sau khi `z` bị `delete`, mọi thao tác chạm tới chúng đều truy cập vùng nhớ đã giải phóng.
- **Sửa:** đọc `last_child` trước khi ghi đè, đồng thời reset `z->child` và `z->degree`.

### 2.2 Hollow Heap: cài đặt sai thuật toán và wrapper dùng sai handle
- **Triệu chứng:** ASan báo `heap-use-after-free` tại `HollowHeap::decrease_key`.
- **Root cause (3 lớp):**
  1. `dijkstra_hollow` gán `node_ptrs[v] = hh.find_min()` sau `decrease_key`. `find_min()` trả về **gốc của heap**, không phải node mới của `v`, nên các lần `decrease_key` sau sửa nhầm key của một đỉnh khác.
  2. `decrease_key` giữ node rỗng trong cấu trúc nhưng không có extra parent (`ep`), và `extract_min` không xử lý node rỗng có hai cha theo đúng bài báo.
  3. Dijkstra `delete` node vừa lấy ra trong khi node đó vẫn còn được tham chiếu từ một node cha khác trong DAG.
- **Sửa:** cài lại Hollow Heap theo đúng bản "two-parent" của Hansen–Kaplan–Tarjan–Zwick (2015), có ranked/unranked links. `decrease_key` trả về handle mới. Bộ nhớ được quản lý bằng `NodePool` dùng chung (xem mục 9).

### 2.3 Radix Heap: bucket 0 chứa cả key khác `last` → lấy ra sai thứ tự
- **Root cause:** chỉ số bucket được tính bằng `31 - clz(key ^ last)`, cho kết quả 0 cả khi key khác `last` ở bit 0. Bucket 0 phải chỉ chứa key **bằng** `last`. Ví dụ: chèn 0 rồi chèn 1, `extract_min()` trả về 1 trước 0.
- **Vì sao test cũ không bắt được:** Dijkstra dùng lazy deletion có tính tự sửa (label-correcting), nên mảng `dist` cuối cùng vẫn đúng. Nhưng **khi thoát sớm tại `t`**, đỉnh `t` có thể bị lấy ra trước khi khoảng cách của nó đã chốt.
- **Sửa:** dùng `bit_length(key ^ last)` (0..32), kiểm tra tính đơn điệu (ném `logic_error` khi vi phạm), và có ca hồi quy trong unit test.

### 2.4 Mode 2 in mảng khoảng cách `d` sai
- **Root cause:** `main` gọi `dijkstra_csr(n, s, t, ...)` với thoát sớm tại `t`, rồi in `d` của **mọi** đỉnh. Các đỉnh chưa được chốt khi thuật toán dừng bị in ra giá trị cận trên tạm thời.
- **Sửa:** mode 2 chạy với `t = -1` (SSSP đầy đủ).

### 2.5 Không kiểm tra đỉnh nằm ngoài `[1, n]` → ghi ngoài mảng
- **Root cause:** `build_csr` ghi trực tiếp vào `offset[u + 1]` mà không kiểm tra `u`, `s`, `t`. `visualize.py` còn chờ thông báo "Nguồn/đích không hợp lệ", nhưng C++ chưa bao giờ in ra thông báo này.
- **Sửa:** `build_csr` và `run_algorithm` kiểm tra đầu vào và ném `invalid_argument`. CLI in `LOI: ...` với mã thoát 1, Python nhận `ValueError`.

### 2.6 Nguy cơ tràn số `int`
- **Root cause:** `INF = 1e9` và `dist[u] + w` dùng `int`. Trọng số lớn (≈1e9) hoặc đường đi dài có thể tràn thành số âm.
- **Sửa:** từ chối đồ thị có `min(tổng trọng số, (n-1)·max_w) ≥ INF`. Khi đó mọi khoảng cách hữu hạn đều `< INF` và `dist[u] + w < 2·INF < INT_MAX`. Bidirectional cộng hai khoảng cách bằng `long long`.

## 3. Lỗi build & môi trường

| Vấn đề | Root cause | Sửa |
|---|---|---|
| `cmake` thất bại ngay khi máy không có pybind11 | `find_package(pybind11 REQUIRED)` | Module Python là tuỳ chọn, tự bỏ qua kèm thông báo |
| Binary không chạy trên máy khác | `-march=native` bật mặc định | Đưa vào option `ENABLE_NATIVE_OPT` (mặc định OFF) |
| `-static-libgcc` bị áp cho mọi nền tảng | Viết cứng cho MinGW | Chỉ áp khi `MINGW` |
| Hàm `build_csr` bị sao chép ở `main.cpp` và `pybind_wrapper.cpp` | Không có thư viện lõi dùng chung | Thêm target `algo_core` dùng chung cho CLI, test và module |
| `FastScanner` cấp phát buffer 1 MiB trên stack (dễ tràn stack trên Windows) và không được dùng | Thiết kế ban đầu | Chuyển buffer lên heap, CLI dùng `FastScanner`, đầu vào hỏng bị từ chối |
| Script chỉ chạy được khi đứng trong `scripts/` | Đường dẫn cứng `../build/...` | `common.find_exe()` tìm theo vị trí repo, hỗ trợ `--exe` và `DIJKSTRA_EXE` |

## 4. Kiểm thử & đo đạc

| Vấn đề | Root cause | Sửa |
|---|---|---|
| 8/9 thuật toán không được kiểm thử | Test chỉ gọi mode 2 | Mode 5 mới chạy cả 9 thuật toán, test tĩnh và fuzzing kiểm tra từng thuật toán |
| Heapsort không có test nào | Không có | Thêm test cả trong C++ và Python (mảng rỗng, phần tử trùng, đã sắp, sắp ngược, ngẫu nhiên, tính chất max-heap) |
| Fuzzing có thể báo lỗi giả | So sánh **đường đi** với NetworkX, trong khi khi có nhiều đường cùng độ dài thì cả hai đều đúng | So sánh **tổng trọng số** và kiểm tra đường đi hợp lệ (cạnh có thật, tổng đúng) |
| Không có seed → lỗi không tái hiện được | `random` không cố định seed | In seed và hỗ trợ `--seed` |
| Benchmark vô nghĩa | Đồ thị 50 đỉnh (vài µs), chạy 1 lần, không kiểm tra kết quả, dùng chung `Counters` | Đồ thị tới 200k đỉnh / 1M cạnh, lấy min của R lần chạy, tự đối chiếu 9 kết quả, báo "SAI KET QUA" |
| Không có unit test cho cấu trúc dữ liệu | Không có | `tests/unit_tests.cpp`: so mỗi heap với `std::multiset` qua chuỗi insert/decrease_key/extract ngẫu nhiên, so 9 thuật toán với Bellman-Ford trên 1500 đồ thị |

## 5. Thiết kế / chất lượng mã
- **Relaxed Heap không consolidate:** `extract_min` duyệt toàn bộ gốc (O(n)), cắt node bằng duyệt tuyến tính. Đã thêm gộp cây theo rank và danh sách anh em liên kết đôi để cắt O(1). Tài liệu nay ghi rõ đây là **biến thể đơn giản hoá**, không phải Run-Relaxed Heap đầy đủ của Driscoll.
- **A\***: điều kiện bỏ qua bản ghi cũ so `f` với `dist[u]`, chỉ đúng khi `h = 0`. Đã sửa thành so `f − h(u)`. Đồ thị không có toạ độ nên `h = 0`, tài liệu nêu rõ A\* lúc này tương đương Dijkstra có thoát sớm.
- **Bộ đếm không nhất quán:** các phiên bản Fibonacci, Pairing, Hollow, Relaxed chỉ tăng `relaxations` khi nới lỏng thành công. Nay mọi thuật toán đều dùng chung `noi_long()`.
- **Code lặp:** ba hàm Dijkstra cho Fibonacci, Pairing và Relaxed được gộp vào một template `dijkstra_decrease_key<Heap, Node>`.
- **Registry** `run_algorithm(name, ...)` dùng chung cho CLI, Python và test.

## 6. Tài liệu (README) sai so với code
- README ghi "12 ca test, fuzzing 100 ca", trong khi code có 15 ca test và 500 ca fuzzing. Mode benchmark có 9 thuật toán chứ không phải 5.
- README ghi "Giới hạn n ≤ 50 ở `main.cpp`", nhưng code không có giới hạn này.
- README ghi Bidirectional "chạy 2 luồng". Thực tế thuật toán chạy xen kẽ hai phía trên **một** luồng.
- Cấu trúc thư mục trong README thiếu `fibonacci_heap.*`, `advanced_heaps.*` và `bindings/`. Module pybind11 không được nhắc tới.
- README khẳng định A\* "tối ưu" dù heuristic luôn bằng 0.

## 7. Kiểm chứng sau khi sửa

```
cmake -S . -B build-asan -DENABLE_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-asan && ./build-asan/unit_tests
  -> 652483 checks, 0 failures (ASan + UBSan + LeakSanitizer sạch)

ctest --test-dir build   (Release, kèm NetworkX)
  -> unit_tests: Passed, cli_test_suite: Passed (17 ca tĩnh × 9 thuật toán,
     9 ca lỗi đầu vào, heapsort, 300 ca fuzzing, stress 20k đỉnh/100k cạnh)
```

Benchmark (Release, Linux x86-64, đồ thị 200 000 đỉnh / 1 000 000 cạnh, `max_w = 1000`):

| Thuật toán | Thời gian |
|---|---|
| Bidirectional | ~0.7 ms (thoát sớm từ hai phía) |
| Dial | ~18 ms |
| Radix | ~19 ms |
| CSR + MinHeap | ~34 ms |
| A\* (h=0) | ~34 ms |
| Pairing | ~86 ms |
| Relaxed | ~102 ms |
| Fibonacci | ~105 ms |
| Hollow | ~124 ms |

Nhận xét: các heap dùng con trỏ có hằng số lớn và nhiều cache miss, nên chậm
hơn binary heap mảng + lazy deletion dù có cận lý thuyết tốt hơn. Kết quả này
khớp với nghiên cứu thực nghiệm của Larkin, Sen & Tarjan (2014), "A Back-to-Basics Empirical Study of Priority Queues".

## 8. Hạn chế còn lại / hướng phát triển
- Workflow CI (`.github/workflows/ci.yml`) build trên Linux, Windows và macOS, nhưng mới chỉ được kiểm tra thực tế trên Linux.
- A\* cần dữ liệu toạ độ để có heuristic thực sự hữu ích.
- Trọng số kiểu `int` với `INF = 1e9`. Muốn hỗ trợ trọng số lớn hơn thì cần chuyển sang `int64_t`.

---

## 9. Bổ sung: loại bỏ yếu tố gây nhiễu do bộ cấp phát bộ nhớ

**Vấn đề:** ở bản sửa trước, Hollow Heap dùng memory pool, còn Fibonacci,
Pairing và Relaxed gọi `new`/`delete` cho từng node và cấp phát `std::vector`
tạm trong mỗi lần `extract_min`/`consolidate`. Khi so sánh thời gian, chênh
lệch giữa các heap vì thế lẫn cả chi phí của `malloc`, nên kết luận "heap A nhanh
hơn heap B" không đáng tin.

**Thay đổi:**
- `src/node_pool.h`: bộ cấp phát dùng chung, gồm chunk tăng dần (64 → 64K slot), free-list tái sử dụng slot và trả toàn bộ bộ nhớ một lần khi huỷ. Khi build với ASan, slot đã giải phóng bị poison (đã kiểm tra: truy cập sau `destroy` bị ASan báo `use-after-poison`).
- Cả 4 heap dạng node cấp phát từ `NodePool`. Các buffer tạm (bảng degree/rank, danh sách cặp của Pairing) là thành viên của heap và được tái sử dụng, nên không còn cấp phát động trong `extract_min`.
- API thống nhất: `extract_min() -> (key, vertex)`, `decrease_key() -> handle`. Bốn hàm Dijkstra dùng chung một template, và unit test dùng chung một khuôn cho cả 4 heap.

**Đo trước/sau** (Release, i5-12500H, ghim CPU bằng `taskset -c 2`, mỗi ô là
median của 7 lần chạy tiến trình, mỗi lần lấy min của 5 lần lặp; dữ liệu cố
định với seed 7):

| Đồ thị | fib | pairing | hollow | relaxed | csr (đối chứng) |
|---|---|---|---|---|---|
| Thưa, w ≤ 10 (10k/40k) | 2739 → 2147 µs (1.28×) | 1889 → 1384 (1.36×) | 2804 → 2732 (1.03×) | 2559 → 1781 (1.44×) | 927 → 917 (1.01×) |
| Thưa, w ≤ 1e5 (10k/40k) | 1965 → 1582 (1.24×) | 1439 → 1020 (1.41×) | 1795 → 1707 (1.05×) | 2116 → 1352 (1.57×) | 698 → 698 (1.00×) |
| Dày (2k/400k) | 3037 → 2945 (1.03×) | 2858 → 2818 (1.01×) | 3109 → 3123 (1.00×) | 2985 → 2820 (1.06×) | 1214 → 1222 (0.99×) |
| Lớn (200k/1M) | 128.3 → 107.6 ms (1.19×) | 114.4 → 86.2 (1.33×) | 170.1 → 158.2 (1.07×) | 132.2 → 100.4 (1.32×) | 45.2 → 45.3 (1.00×) |

**Nhận xét:**
- `csr` không bị thay đổi và giữ nguyên ở 0.99–1.01×. Đây là nhóm đối chứng, cho thấy phép đo ổn định và chênh lệch ở các heap khác là thật.
- Thời gian của Fibonacci, Pairing và Relaxed giảm 19–57% trên đồ thị thưa. Như vậy ở bản trước, **một phần đáng kể "độ chậm" của chúng đến từ bộ cấp phát**, không đến từ cấu trúc dữ liệu.
- **Thứ hạng thay đổi** trên đồ thị lớn: trước là pairing < fib < relaxed < hollow, sau là pairing < relaxed < fib < hollow. Đây đúng là loại kết luận sai mà yếu tố gây nhiễu có thể tạo ra.
- Đồ thị dày gần như không đổi, vì thời gian chủ yếu nằm ở bước duyệt cạnh (400k cạnh) chứ không ở thao tác heap (2k đỉnh).
- Hai thay đổi (pool và tái sử dụng buffer tạm) cùng nhằm loại bỏ cấp phát động trong thao tác heap. Số liệu trên **không tách riêng** đóng góp của từng thay đổi.
- Kể cả sau khi đã cân bằng bộ cấp phát, mọi heap dạng node vẫn chậm hơn binary heap mảng (`csr`) khoảng 2–3.5 lần.
