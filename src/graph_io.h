#ifndef GRAPH_IO_H
#define GRAPH_IO_H

// ===========================================================================
// ĐỒ THỊ CÓ HƯỚNG CHO THỰC NGHIỆM (RQ1)
// Khác với CSRGraph vô hướng dùng trong CLI: đồ thị ở đây có hướng, đỉnh
// đánh số 0..n-1, và khoảng cách dùng int64 nên đọc được đồ thị lớn (DIMACS
// USA) mà không lo tràn số.
// ===========================================================================

#include <cstdint>
#include <string>
#include <vector>

struct Arc {
    int32_t u, v;
    int32_t w;
};

struct DiGraph {
    int32_t n = 0;
    std::vector<int64_t> offset;  // kích thước n + 1
    std::vector<int32_t> head;
    std::vector<int32_t> weight;
    std::string name;

    int64_t m() const { return (int64_t)head.size(); }
};

/** Dựng CSR từ danh sách cung (giữ nguyên cung song song, bỏ khuyên). Ném
 *  std::invalid_argument nếu đỉnh ngoài [0, n) hoặc trọng số âm. */
DiGraph build_digraph(int32_t n, const std::vector<Arc>& arcs,
                      const std::string& name);

/** Đọc định dạng DIMACS 9th Challenge (.gr, có thể .gr.gz nếu có zcat):
 *  "p sp n m", "a u v w" (1-based). Ném std::runtime_error nếu lỗi. */
DiGraph read_dimacs(const std::string& path);

/** Đọc edge list kiểu SNAP: mỗi dòng "u v", dòng bắt đầu '#' là chú thích.
 *  Id tuỳ ý được ánh xạ lại về 0..n-1. Trọng số ngẫu nhiên đều trong
 *  [1, max_w] (seed cố định). undirected = true thêm cả hai chiều. */
DiGraph read_edge_list(const std::string& path, bool undirected, int32_t max_w,
                       uint64_t seed);

// --- Đồ thị tổng hợp -------------------------------------------------------
/** Lưới rows x cols, 4 láng giềng, cung hai chiều, trọng số đều [1, max_w]. */
DiGraph gen_grid(int32_t rows, int32_t cols, int32_t max_w, uint64_t seed);
/** G(n, m) có hướng, trọng số đều [1, max_w]. */
DiGraph gen_gnm(int32_t n, int64_t m, int32_t max_w, uint64_t seed);
/** Đồ thị hình học ngẫu nhiên: n điểm trong hình vuông đơn vị, nối mỗi điểm
 *  với k láng giềng gần nhất (hai chiều), trọng số = khoảng cách Euclid * 1e6
 *  (làm tròn, tối thiểu 1). Mô phỏng mạng đường bộ phẳng. */
DiGraph gen_rgg_knn(int32_t n, int32_t k, uint64_t seed);
/** Đồ thị "comb" (Haeupler et al. mục 1.2): đỉnh 0 có t cung dài tới u_i
 *  (trọng số phân biệt, lớn hơn độ dài đường) và một đường r đỉnh cạnh 1.
 *  Binary heap: ~ r log t; heap working-set: ~ r + t log t. */
DiGraph gen_comb(int32_t t, int32_t r);

// --- Đổi trọng số trên CÙNG cấu trúc đồ thị (RQ1b) --------------------------
/**
 * Thay trọng số của g (giữ nguyên cấu trúc). mode:
 *   real     giữ nguyên
 *   shuffle  hoán vị ngẫu nhiên các trọng số hiện có (giữ phân phối, phá
 *            tương quan không gian)
 *   unit     mọi cung = 1
 *   uniform  đều trong [1, 2*scale]
 *   exp      phân phối mũ, trung bình scale
 *   pareto   Pareto đuôi nặng, alpha = p (mặc định 1.5), trung bình scale
 *   decoy    "mồi nhử" (tổng quát hoá ví dụ comb của Haeupler et al.): mỗi
 *            đỉnh là mồi với xác suất p; mọi cung ĐI VÀO mồi trở nên nặng.
 *            Mồi được phát hiện sớm nhưng nằm lì trong heap tới cuối.
 *   bimodal  mỗi cung nặng với xác suất p
 * "Nặng": h <= 0 -> 1e9 + w (mồi bị pop sau mọi đỉnh khác); h > 0 -> w*h.
 * scale <= 0: dùng trung vị trọng số hiện có. Trả về mô tả ngắn.
 */
std::string reweight(DiGraph& g, const std::string& mode, double p, double h,
                     double scale, uint64_t seed);

#endif  // GRAPH_IO_H
