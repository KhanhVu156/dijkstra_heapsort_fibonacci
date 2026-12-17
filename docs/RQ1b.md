# RQ1b — Trọng số thực "lành tính" đến mức nào?

**Câu hỏi.** Tối ưu toàn cục (universal optimality) là khái niệm *xấu nhất theo
trọng số* trên một cấu trúc đồ thị cố định. RQ1 cho thấy với trọng số thực, khoảng
trống giữa binary heap và heap working-set rất nhỏ (R_TS ≈ 0.90–0.99). RQ1b đặt hai
câu hỏi trên **cùng một cấu trúc**:
1. Lý do khoảng trống nhỏ là do cấu trúc không cho phép khoảng trống lớn, hay do trọng số thực đã xoá nó?
2. Cần loại trọng số nào để làm lộ ra khoảng trống?

## Phương pháp
- **8 cấu trúc:** NY, BAY, NW, NE, CAL (DIMACS), roadNet-CA, com-YouTube, lưới 1024². Mô hình `dk`, 10 nguồn ngẫu nhiên, seed 1. Loại các nguồn tới được dưới 1000 đỉnh.
- **Mô hình trọng số** (`reweight` trong [src/graph_io.cpp](../src/graph_io.cpp)):
  - `real`: khoảng cách thật. `real-time`: thời gian di chuyển (`USA-road-t`).
  - `shuffle`: hoán vị ngẫu nhiên trọng số thật. Giữ phân phối, phá tương quan không gian.
  - `unit`, `uniform`, `exp`, `pareto(α=1.5)` và `pareto(α=1.1)` (đuôi nặng).
  - **`decoy(p, h)`:** mỗi đỉnh là "mồi nhử" với xác suất p, và mọi cung *đi vào* mồi nhử trở nên nặng: w·h, hoặc 10⁹+w khi h = ∞. Ý tưởng: mồi nhử được chèn vào heap sớm nhưng bị lấy ra rất muộn. Trong suốt thời gian đó chúng làm phình kích thước heap S của mọi phần tử khác, còn TS của những phần tử này không đổi.
  - `bimodal(p, h)`: mỗi *cung* nặng với xác suất p.
  - Quét p ∈ {0.0003, …, 0.3}, h ∈ {10, ∞}. Quét bổ sung h ∈ {100, 1000, 10⁴, 10⁵} trên NY và CAL.
- **Đối chứng dương:** đồ thị comb của Haeupler et al. §1.2 cho R_TS = 0.031 (`tests/rq1_tests.cpp`). Như vậy công cụ đo phát hiện được khoảng trống khi nó thật sự tồn tại.
- **Tái lập:**
  ```bash
  python scripts/rq1b/run_rq1b.py
  python scripts/rq1b/analyze_rq1b.py
  ```
  Kết quả: [results/rq1b/rq1b_results.md](../results/rq1b/rq1b_results.md). Quét h: `results/rq1b/h_sweep_summary.csv`.

## Kết quả

R_TS trung bình (khoảng tin cậy 95% ≤ ±0.009). Cột "Chi phí" là Σlog(1+S) / Σlog(1+TS), tức tỷ lệ chi phí pop của binary heap so với heap working-set.

| Cấu trúc | real | shuffle | uniform | pareto1.1 | decoy h=10 tốt nhất | decoy h=∞ tốt nhất | Chi phí (decoy) |
|---|---|---|---|---|---|---|---|
| NY | 0.956 | 0.967 | 0.954 | 0.938 | 0.880 | **0.602** (p=0.3) | 1.66× |
| BAY | 0.926 | 0.948 | 0.954 | 0.924 | 0.842 | **0.528** (p=0.1) | 1.90× |
| NW | 0.901 | 0.915 | 0.956 | 0.914 | 0.824 | **0.476** (p=0.1) | 2.10× |
| NE | 0.940 | 0.954 | 0.957 | 0.930 | 0.866 | **0.542** (p=0.1) | 1.85× |
| CAL | 0.910 | 0.931 | 0.959 | 0.927 | 0.837 | **0.495** (p=0.1) | 2.02× |
| roadNet-CA | 0.954 | 0.954 | 0.955 | 0.989 | 0.897 | **0.634** (p=0.3) | 1.58× |
| youtube | 0.985 | 0.985 | 0.985 | 0.989 | 0.971 | 0.969 (p=0.3) | 1.03× |
| grid | 0.960 | 0.960 | 0.960 | 0.983 | 0.910 | 0.706 (p=0.1) | 1.42× |

Độ nặng của mồi nhử (decoy, R_TS). Hàng h = 10 và h = ∞ lấy từ sweep chính (10 nguồn); các hàng còn lại lấy từ quét bổ sung (5 nguồn):

| h | NY p=0.01 | NY p=0.1 | CAL p=0.01 | CAL p=0.1 |
|---|---|---|---|---|
| 10 | 0.949 | 0.911 | 0.904 | 0.866 |
| 100 | 0.892 | 0.763 | 0.850 | 0.722 |
| 1000 | 0.790 | 0.643 | 0.726 | 0.570 |
| 10⁴ | 0.780 | 0.613 | 0.655 | 0.452 |
| ∞ | 0.787 | 0.636 | 0.646 | 0.495 |

## Diễn giải
1. **Cấu trúc đường bộ có khoảng trống tiềm năng lớn, nhưng trọng số thực xoá gần hết.** Trên cùng mạng đường bộ, trọng số mồi nhử đẩy R_TS xuống 0.48–0.63, tức binary heap tốn gấp 1.6–2.1 lần chi phí working-set. Với trọng số thực, R_TS là 0.90–0.96, chỉ tương ứng 1.05–1.11×. Tức là trọng số thực nằm sát đầu "lành tính" của phổ. Đây là lời giải thích định lượng cho câu hỏi vì sao tối ưu toàn cục khó mang lại lợi ích trong thực tế.
2. **Khoảng trống này đến từ phân phối trọng số, không đến từ tương quan không gian.** Các mô hình `real`, `shuffle` và `uniform` cho R_TS lệch nhau không quá 0.055. Xáo trộn trọng số thậm chí còn làm R_TS *tăng* nhẹ (0.01–0.02). Vậy tương quan không gian của trọng số thật giúp heap working-set một chút, nhưng không đáng kể.
3. **Đuôi nặng không đủ, cần các phần tử "đỗ" rất lâu trong heap.** Pareto với α = 1.1 chỉ hạ R_TS 0.01–0.02. Mồi nhử chỉ có tác dụng khi cạnh nặng gấp ít nhất 100–1000 lần cạnh thường: với h = 10, mồi nhử bị lấy ra ngay khi biên tìm kiếm đi qua, nên không làm phình S. Lợi ích bão hoà quanh h ≈ 10³–10⁴.
4. **Cấu trúc quyết định giới hạn trên.** Đồ thị xã hội (YouTube, đường kính nhỏ) gần như không có khoảng trống, kể cả với trọng số đối nghịch (0.969). Lưới có khoảng trống vừa phải (0.71). Đồ thị đường bộ có khoảng trống lớn nhất. Điều này khớp với trực giác: phải có biên tìm kiếm dài và hẹp thì mới có chỗ cho các phần tử bị "bỏ quên".
5. **Hệ quả cho RQ2.** Kịch bản đối nghịch dùng trong đo thời gian là `decoy(p=0.1; h=1000)`: mạnh gần như h = ∞ (0.643 trên NY, 0.570 trên CAL), nhưng khoảng cách vẫn nằm trong int32. Với h = 10⁵, CAL đã tràn int32.

## Hạn chế
- Họ mồi nhử chỉ là *một* họ trọng số đối nghịch, nên kết quả là **cận dưới** của khoảng trống xấu nhất trên mỗi cấu trúc. Tìm trọng số xấu nhất thực sự là một bài toán tối ưu mở; đồ thị comb cho thấy với cấu trúc đặc biệt, R_TS có thể xuống tới 0.03.
- R_TS vẫn là đại lượng proxy (tổng log), chưa phải thời gian thật. Phần RQ2 sẽ đo thời gian thật.
