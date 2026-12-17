#ifndef FIBONACCI_HEAP_H
#define FIBONACCI_HEAP_H

#include <algorithm>
#include <cmath>
#include <vector>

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

    void consolidate();
    void cut(FibNode* x, FibNode* y);
    void cascading_cut(FibNode* y);
    void link(FibNode* y, FibNode* x);

   public:
    FibonacciHeap();
    ~FibonacciHeap();
    FibonacciHeap(const FibonacciHeap&) = delete;
    FibonacciHeap& operator=(const FibonacciHeap&) = delete;

    bool empty() const;
    FibNode* insert(int vertex, int key);
    FibNode* find_min() const;
    // Trả về node đã tách khỏi heap; người gọi chịu trách nhiệm delete.
    FibNode* extract_min();
    void decrease_key(FibNode* x, int new_key);
};

#endif  // FIBONACCI_HEAP_H