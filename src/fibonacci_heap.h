#ifndef FIBONACCI_HEAP_H
#define FIBONACCI_HEAP_H

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "node_pool.h"

// ===========================================================================
// CẤU TRÚC NODE CỦA FIBONACCI HEAP
// Tư duy: Sử dụng danh sách liên kết vòng (circular doubly linked list) cho các
// node cùng cấp (root list và child list). Điều này giúp việc cắt (cut) và
// ghép (link) chỉ tốn O(1) phép gán con trỏ.
// ===========================================================================
struct FibNode {
    int vertex;
    int key;
    int degree;
    bool mark;
    FibNode* parent;
    FibNode* child;
    FibNode* left;
    FibNode* right;

    FibNode(int v, int k)
        : vertex(v),
          key(k),
          degree(0),
          mark(false),
          parent(nullptr),
          child(nullptr) {
        left = right = this;  // Tự trỏ vào chính mình
    }
};

// ===========================================================================
// LỚP FIBONACCI HEAP
// Tư duy: Cài đặt theo chuẩn sách giáo khoa (CLRS). Cung cấp các thao tác
// insert, extract_min, và đặc biệt là decrease_key với độ phức tạp O(1)
// amortized (khấu hao), giúp tối ưu hóa thuật toán Dijkstra.
// ===========================================================================
class FibonacciHeap {
   private:
    FibNode* min_node;
    int num_nodes;
    NodePool<FibNode> pool;  // bộ cấp phát dùng chung (xem node_pool.h)
    std::vector<FibNode*> degree_table;  // tái sử dụng giữa các lần consolidate
    std::vector<FibNode*> root_buffer;

    void consolidate();
    void cut(FibNode* x, FibNode* y);
    void cascading_cut(FibNode* y);
    void link(FibNode* y, FibNode* x);

   public:
    FibonacciHeap();
    FibonacciHeap(const FibonacciHeap&) = delete;
    FibonacciHeap& operator=(const FibonacciHeap&) = delete;

    bool empty() const;
    int size() const { return num_nodes; }
    void clear() {
        min_node = nullptr;
        num_nodes = 0;
        pool.reset();
    }
    FibNode* insert(int vertex, int key);
    FibNode* find_min() const;
    // Trả về (key, vertex) và giải phóng node về pool. Heap rỗng: ném
    // std::out_of_range.
    std::pair<int, int> extract_min();
    // Trả về handle của item (với Fibonacci chính là x).
    FibNode* decrease_key(FibNode* x, int new_key);
    std::size_t bytes_reserved() const { return pool.bytes_reserved(); }
};

#endif  // FIBONACCI_HEAP_H