#ifndef ADVANCED_HEAPS_H
#define ADVANCED_HEAPS_H

#include <algorithm>
#include <utility>
#include <vector>

// ===========================================================================
// 1. PAIRING HEAP (HEAP ĐÔI)
// ===========================================================================
/*
 * Tư duy: Pairing Heap là một cấu trúc cây đa phân, đơn giản hơn nhiều so với
 * Fibonacci Heap nhưng có hiệu năng thực tế rất tốt. Phép hợp nhất (merge)
 * chỉ tốn O(1). Thao tác extract_min sử dụng kỹ thuật "two-pass merge".
 */
struct PairingNode {
    int vertex;
    int key;
    PairingNode* child;
    PairingNode* sibling;
    PairingNode* prev;

    PairingNode(int v, int k)
        : vertex(v), key(k), child(nullptr), sibling(nullptr), prev(nullptr) {}
};

class PairingHeap {
   private:
    PairingNode* root;
    PairingNode* merge(PairingNode* a, PairingNode* b);

   public:
    PairingHeap();
    ~PairingHeap();
    bool empty() const;
    PairingNode* insert(int vertex, int key);
    PairingNode* find_min() const;
    PairingNode* extract_min();
    void decrease_key(PairingNode* x, int new_key);
};

// ===========================================================================
// 2. RADIX HEAP (HEAP CƠ SỐ)
// ===========================================================================
/*
 * Tư duy: Radix Heap không dựa trên so sánh. Nó sử dụng các "xô" (buckets)
 * dựa trên bit có ý nghĩa cao nhất (Most Significant Bit) khác nhau giữa key
 * hiện tại và key được trích xuất gần nhất. Cực kỳ hiệu quả cho Dijkstra với
 * trọng số nguyên không âm. Không cần thao tác decrease_key nhờ Lazy Deletion.
 */
class RadixHeap {
   private:
    int last_extracted;
    std::vector<std::vector<std::pair<int, int>>> buckets;
    int size;

   public:
    RadixHeap();
    bool empty() const;
    void insert(int vertex, int key);
    std::pair<int, int> extract_min();
};

// ===========================================================================
// 3. HOLLOW HEAP (HEAP RỖNG)
// ===========================================================================
/*
 * Tư duy: Hollow Heap sử dụng cấu trúc DAG (Đồ thị có hướng không chu trình)
 * thay vì cây truyền thống. Các node có thể trở thành "rỗng" (ephemeral).
 * Thiết kế này giúp thao tác decrease_key và extract_min đạt O(1) amortized
 * mà không cần đến các con trỏ phức tạp như Fibonacci Heap.
 */
struct HollowNode {
    int vertex;
    int key;
    int rank;
    bool ephemeral;
    HollowNode* child;
    HollowNode* next;

    HollowNode(int v, int k)
        : vertex(v),
          key(k),
          rank(0),
          ephemeral(false),
          child(nullptr),
          next(nullptr) {}
};

class HollowHeap {
   private:
    HollowNode* root;
    HollowNode* meld(HollowNode* a, HollowNode* b);
    void destroy(HollowNode* h);

   public:
    HollowHeap();
    ~HollowHeap();
    bool empty() const;
    HollowNode* insert(int vertex, int key);
    HollowNode* find_min() const;
    HollowNode* extract_min();
    void decrease_key(HollowNode* x, int new_key);
};

// ===========================================================================
// 4. RELAXED HEAP (HEAP NỚI LỎNG)
// ===========================================================================
/*
 * Tư duy: Relaxed Heap (cụ thể là Relaxed Binomial Queue) là biến thể của
 * Binomial Queue, cho phép nới lỏng các quy tắc liên kết cây. Cấu trúc "cứng"
 * hơn Fibonacci Heap nhưng linh hoạt hơn Binomial Heap cổ điển, giúp cải
 * thiện hiệu năng thực tế trên đồ thị thưa.
 */
struct RelaxedNode {
    int vertex;
    int key;
    int rank;
    RelaxedNode* parent;
    RelaxedNode* left_child;
    RelaxedNode* right_sibling;

    RelaxedNode(int v, int k)
        : vertex(v),
          key(k),
          rank(0),
          parent(nullptr),
          left_child(nullptr),
          right_sibling(nullptr) {}
};

class RelaxedHeap {
   private:
    std::vector<RelaxedNode*> roots;
    RelaxedNode* min_node;
    void link(RelaxedNode* y, RelaxedNode* x);
    void consolidate();
    void destroy(RelaxedNode* n);

   public:
    RelaxedHeap();
    ~RelaxedHeap();
    bool empty() const;
    RelaxedNode* insert(int vertex, int key);
    RelaxedNode* find_min() const;
    RelaxedNode* extract_min();
    void decrease_key(RelaxedNode* x, int new_key);
};

#endif  // ADVANCED_HEAPS_H