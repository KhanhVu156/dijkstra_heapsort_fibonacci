#ifndef DIJKSTRA_H
#define DIJKSTRA_H

#include <cstdio>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "advanced_heaps.h"  // Tích hợp các Heap mới

const int INF = 1000000000;

// Giới hạn độ dài đường đi đơn dài nhất có thể có (xem build_csr) để
// dist[u] + w không bao giờ tràn int.
const long long MAX_TOTAL_WEIGHT = INF - 1;

/**
 * @brief Một cung trong danh sách kề truyền thống.
 */
struct Edge {
    int to;
    int weight;
};

/**
 * @brief Cấu trúc dữ liệu CSR (Compressed Sparse Row) cho đồ thị.
 * Tư duy: Nén đồ thị vào 3 mảng 1 chiều liên tục. Việc này giúp CPU đọc dữ
 * liệu tuần tự, tối ưu hóa bộ nhớ đệm (Cache-friendly), giảm thiểu Cache Miss.
 */
struct CSRGraph {
    std::vector<int> offset;
    std::vector<int> to;
    std::vector<int> weight;
};

/**
 * @brief Bộ đếm thống kê phục vụ phân tích độ phức tạp thực nghiệm.
 */
struct Counters {
    int pops = 0;
    int relaxations = 0;
    int updates = 0;
};

// ===========================================================================
// CẤU TRÚC MIN-HEAP TỰ CHẾ
// ===========================================================================
class MinHeap {
   private:
    std::vector<std::pair<int, int>> heap;
    int heap_size;

    void sift_down(int i) {
        int cha = i, con_trai = 2 * i, con_phai = 2 * i + 1, nho_nhat = cha;
        if (con_trai <= heap_size &&
            heap[con_trai].first < heap[nho_nhat].first)
            nho_nhat = con_trai;
        if (con_phai <= heap_size &&
            heap[con_phai].first < heap[nho_nhat].first)
            nho_nhat = con_phai;
        if (nho_nhat != cha) {
            std::swap(heap[cha], heap[nho_nhat]);
            sift_down(nho_nhat);
        }
    }

    void sift_up(int i) {
        while (i > 1 && heap[i].first < heap[i / 2].first) {
            std::swap(heap[i], heap[i / 2]);
            i = i / 2;
        }
    }

   public:
    MinHeap() : heap_size(0) { heap.push_back({0, 0}); }

    bool empty() const { return heap_size == 0; }
    void clear() { heap_size = 0; }  // giữ bộ nhớ

    void push(int dist, int node) {
        heap_size++;
        if (heap_size >= (int)heap.size()) {
            heap.push_back({dist, node});
        } else {
            heap[heap_size] = {dist, node};
        }
        sift_up(heap_size);
    }

    std::pair<int, int> pop() {
        if (heap_size == 0) return {INF, -1};

        std::pair<int, int> top = heap[1];
        heap[1] = heap[heap_size];
        heap_size--;
        if (heap_size > 0) sift_down(1);
        return top;
    }
};

// ===========================================================================
// FAST I/O
// ===========================================================================
struct FastScanner {
    static const int BUFSIZE = 1 << 20;
    int idx, size;
    // Bộ đệm cấp phát trên heap: mảng 1 MiB trên stack (bản cũ) dễ gây
    // stack overflow trên Windows (stack mặc định chỉ 1 MiB).
    std::vector<char> buf;
    FILE* in;
    explicit FastScanner(FILE* f = stdin)
        : idx(0), size(0), buf(BUFSIZE), in(f) {}
    inline int read() {
        if (idx >= size) {
            size = (int)fread(buf.data(), 1, BUFSIZE, in);
            idx = 0;
            if (size <= 0) return -1;
        }
        return (unsigned char)buf[idx++];
    }
    // Đọc số nguyên tiếp theo. Trả về false nếu hết dữ liệu hoặc gặp ký tự
    // không hợp lệ (chữ cái, dấu '-' đứng một mình...).
    template <typename T>
    bool nextInt(T& out) {
        int c = read();
        while (c == ' ' || c == '\n' || c == '\r' || c == '\t') c = read();
        if (c == -1) return false;
        bool neg = false;
        if (c == '-') {
            neg = true;
            c = read();
        }
        if (c < '0' || c > '9') return false;
        long long v = 0;
        for (; c >= '0' && c <= '9'; c = read()) {
            v = v * 10 + (c - '0');
            if (v > 4000000000LL) return false;  // chặn tràn số
        }
        if (c != -1 && c != ' ' && c != '\n' && c != '\r' && c != '\t')
            return false;
        out = (T)(neg ? -v : v);
        return true;
    }
};

// ===========================================================================
// XÂY DỰNG ĐỒ THỊ
// ===========================================================================
/**
 * @brief Chuyển danh sách cạnh (u, v, w) của đồ thị VÔ HƯỚNG sang CSR.
 * Khuyên (u == v) bị bỏ qua. Ném std::invalid_argument nếu n < 1, đỉnh nằm
 * ngoài [1, n], trọng số âm, hoặc tổng trọng số có thể gây tràn số.
 */
CSRGraph build_csr(int n, const std::vector<std::tuple<int, int, int>>& edges);

/** Trả về trọng số lớn nhất (tối thiểu 1) — dùng cho Dial. */
int max_edge_weight(const CSRGraph& g);

bool noi_long(int u, int v, int w, std::vector<int>& dist,
              std::vector<int>& parent, Counters& ctr);

void dijkstra_csr(int n, int s, int t, const CSRGraph& adj,
                  std::vector<int>& dist, std::vector<int>& parent,
                  Counters& ctr);

void dijkstra_fib(int n, int s, int t, const CSRGraph& adj,
                  std::vector<int>& dist, std::vector<int>& parent,
                  Counters& ctr);

void dijkstra_dial(int n, int s, int t, const CSRGraph& adj, int max_weight,
                   std::vector<int>& dist, std::vector<int>& parent,
                   Counters& ctr);

// --- KHAI BÁO CÁC THUẬT TOÁN MỚI ---
void dijkstra_pairing(int n, int s, int t, const CSRGraph& adj,
                      std::vector<int>& dist, std::vector<int>& parent,
                      Counters& ctr);

void dijkstra_radix(int n, int s, int t, const CSRGraph& adj,
                    std::vector<int>& dist, std::vector<int>& parent,
                    Counters& ctr);

void dijkstra_hollow(int n, int s, int t, const CSRGraph& adj,
                     std::vector<int>& dist, std::vector<int>& parent,
                     Counters& ctr);

void dijkstra_relaxed(int n, int s, int t, const CSRGraph& adj,
                      std::vector<int>& dist, std::vector<int>& parent,
                      Counters& ctr);

std::vector<int> bidirectional_dijkstra(int n, int s, int t,
                                        const CSRGraph& adj, int& total_weight);

std::vector<int> a_star(int n, int s, int t, const CSRGraph& adj,
                        int& total_weight);

std::vector<int> truy_vet(int s, int t, const std::vector<int>& dist,
                          const std::vector<int>& parent);

// ===========================================================================
// REGISTRY: chạy thuật toán theo tên (dùng chung cho CLI, Python, unit test)
// ===========================================================================
struct PathResult {
    int total = -1;         // -1 nếu không có đường
    std::vector<int> path;  // rỗng nếu không có đường
    Counters ctr;
};

/** Tên các thuật toán: csr, fib, dial, bidirectional, astar, pairing, radix,
 *  hollow, relaxed, dary4, stdpq, ts_fib, ts_pairing. */
const std::vector<std::string>& algorithm_names();

/** Chạy thuật toán `name` từ s đến t. Ném std::invalid_argument nếu tên
 *  không tồn tại hoặc s/t nằm ngoài [1, n]. */
PathResult run_algorithm(const std::string& name, int n, int s, int t,
                         const CSRGraph& adj);

void day_xuong(std::vector<int>& a, int i, int heap_size);
void tao_heap(std::vector<int>& a);
void heapsort(std::vector<int>& a);
void heapsort_no_log(std::vector<int>& a);

#endif  // DIJKSTRA_H