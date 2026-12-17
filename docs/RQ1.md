# RQ1 — Dữ liệu thực có để lại "khoảng trống beyond-worst-case" cho heap tối ưu toàn cục không?

**Bối cảnh.** Haeupler et al. (FOCS 2024) và van der Hoog et al. (ESA 2025)
chứng minh Dijkstra đạt tối ưu toàn cục khi dùng heap working-set /
timestamp-optimal: pop phần tử x tốn O(1 + log TS(x)) thay vì O(log n). Cho
tới nay chưa có nghiên cứu thực nghiệm nào. RQ1 hỏi: trên đồ thị thực, TS(x)
nhỏ hơn kích thước heap S(x) bao nhiêu, tức là heap mới có thể giảm chi phí tối
đa bao nhiêu?

## Phương pháp
- **Đại lượng** (định nghĩa chi tiết trong [src/ws_metrics.h](../src/ws_metrics.h)), tính cho mỗi lần pop phần tử x:
  - S = kích thước heap, tức chi phí kiểu binary heap.
  - TS = số lần push từ lúc chèn x đến lúc pop x, tức chi phí của heap timestamp-optimal.
  - LY = số phần tử chèn sau x và còn trong heap lúc pop x, một cận lạc quan.
  - Chỉ số tổng hợp: R_TS = Σlog₂(1+TS) / Σlog₂(1+S). R = 1 nghĩa là không có lợi ích.
- **Hai mô hình heap:** decrease-key (`dk`) và lazy deletion (`lazy`). Phá hoà theo (dist, vertex), nên chuỗi thao tác là tất định và không phụ thuộc cài đặt heap.
- **Dữ liệu:**
  - 5 đồ thị đường bộ DIMACS: NY, BAY, NW, NE, CAL (264k–1.9M đỉnh, trọng số là khoảng cách thật).
  - SNAP roadNet-CA, com-YouTube (mạng xã hội) và web-Google (đồ thị web có hướng). Ba đồ thị này không có trọng số nên được gán trọng số ngẫu nhiên đều trong [1, 1000].
  - 4 đồ thị tổng hợp cỡ khoảng 1M đỉnh: lưới, đồ thị hình học kNN, G(n,m) trọng số ngẫu nhiên và G(n,m) trọng số đơn vị.
- **Lấy mẫu:** 20 nguồn ngẫu nhiên mỗi đồ thị (seed 1). Loại các nguồn tới được dưới 1000 đỉnh: 7/20 nguồn của web-Google bị loại. Khoảng tin cậy 95% theo phân phối t. Xét truy vấn cục bộ qua *Dijkstra rank*: dừng ở lần pop thứ 2^r.
- **Kiểm chứng:** hai mô hình phải cho cùng khoảng cách (công cụ tự kiểm tra). Dijkstra có đo đạc được so với Bellman-Ford. LY được so với cách tính vét cạn (`tests/rq1_tests.cpp`).
- **Tái lập:**
  ```bash
  scripts/rq1/fetch_data.sh
  cmake --build build
  python scripts/rq1/run_rq1.py
  python scripts/rq1/analyze_rq1.py
  ```

Kết quả đầy đủ: [results/rq1/rq1_results.md](../results/rq1/rq1_results.md).

## Kết quả chính (sơ bộ)

| Loại đồ thị | R_TS, SSSP đầy đủ | R_TS ở rank 2^10 | R_TS ở rank 2^6 |
|---|---|---|---|
| Đường bộ DIMACS (5 đồ thị) | 0.90 – 0.96 | 0.87 – 0.93 | 0.78 – 0.86 |
| roadNet-CA (trọng số ngẫu nhiên) | 0.95 | 0.90 | 0.81 |
| Mạng xã hội / web | 0.97 – 0.99 | 0.92 – 0.94 | 0.86 – 0.90 |
| Tổng hợp | 0.96 – 0.99 | 0.90 – 0.98 | 0.83 – 0.95 |

Khoảng tin cậy 95% trên toàn SSSP đều nhỏ hơn ±0.002. R_LY (cận lạc quan) thấp
hơn R_TS khoảng 0.03–0.07.

## Diễn giải
1. **Trên SSSP đầy đủ, khoảng trống rất nhỏ.** Phần tử log trong chi phí pop chỉ giảm được tối đa 1–10%. Nguyên nhân: một phần tử nằm trong heap suốt thời gian biên tìm kiếm (frontier) quét qua nó, và trong thời gian đó số lần push xấp xỉ kích thước heap, nên TS ≈ S. Histogram cho thấy phân phối của TS và S gần như trùng nhau.
2. **Truy vấn càng cục bộ, khoảng trống càng lớn** (R_TS ≈ 0.78–0.86 ở 64 lần pop trên đồ thị đường bộ). Tuy nhiên lúc đó heap rất nhỏ (log S ≈ 5–6), nên chi phí tuyệt đối tiết kiệm được không đáng kể.
3. **Đồ thị đường bộ có khoảng trống lớn nhất**, đồ thị ngẫu nhiên, xã hội và web nhỏ nhất. Ngược lại, trọng số đơn vị (nhiều hoà) gần như không để lại khoảng trống nào (0.99).
4. **Hệ quả:** heap tối ưu toàn cục có hằng số lớn. Các heap dạng node đo trong repo chậm hơn binary heap 2–3.5 lần. Vì vậy khả năng chúng nhanh hơn trong thực tế cho SSSP trên dữ liệu thực là rất thấp. Giả thuyết ban đầu "đồ thị đường bộ có lợi ích lớn" **không được ủng hộ**.

## Hạn chế
- Đây là đại lượng proxy (tổng log), chưa phải số phép so sánh hay thời gian thật. Hằng số của từng heap chưa được tính.
- Định nghĩa working-set của Haeupler et al. cần được đối chiếu chính xác với TS/LY trước khi viết bài.
- Đồ thị SNAP dùng trọng số ngẫu nhiên. Chưa có bộ trọng số thời gian di chuyển (DIMACS `USA-road-t`).
- Tối ưu toàn cục là khái niệm *worst-case theo trọng số* trên một cấu trúc đồ thị cố định. RQ1 chỉ đo trọng số *thực*, chưa đo trọng số xấu nhất.

## Hướng tiếp theo đề xuất
- **RQ1b — Trọng số thực "lành tính" đến mức nào?** Trên cùng cấu trúc đồ thị, xây dựng trọng số đối nghịch (adversarial) để làm khoảng trống lớn nhất, rồi so với trọng số thực. Nếu khoảng trống tiềm năng lớn mà trọng số thực xoá mất nó, đó là một phát hiện có giá trị cho cả cộng đồng lý thuyết lẫn thực hành.
- **RQ2 (thu hẹp):** cài heap timestamp-optimal và đo thời gian thật cho các workload cục bộ (witness search của Contraction Hierarchies), nơi R_TS thấp nhất.
