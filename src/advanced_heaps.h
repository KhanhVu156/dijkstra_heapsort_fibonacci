#ifndef ADVANCED_HEAPS_H
#define ADVANCED_HEAPS_H

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "node_pool.h"

// ===========================================================================
// 1. PAIRING HEAP (HEAP ĐÔI)
// ===========================================================================
/*
 * Tư duy: Pairing Heap là một cấu trúc cây đa phân, đơn giản hơn nhiều so với
 * Fibonacci Heap nhưng có hiệu năng thực tế rất tốt. Phép hợp nhất (merge)
 * chỉ tốn O(1). Thao tác extract_min sử dụng kỹ thuật "two-pass merge".
 *
 * API THỐNG NHẤT cho mọi heap dạng node (Fibonacci, Pairing, Hollow,
 * Relaxed) — để Dijkstra và unit test dùng chung một khuôn:
 *   Node* insert(vertex, key)
 *   std::pair<int,int> extract_min()        // (key, vertex), ném nếu rỗng
 *   Node* decrease_key(Node* handle, key)   // trả về handle (có thể mới)
 * Mọi node được cấp phát từ NodePool (node_pool.h) — cùng một chiến lược cấp
 * phát cho mọi heap để phép so sánh hiệu năng công bằng.
 */
struct PairingNode {
    int vertex;
    int key;
    PairingNode* child;
    PairingNode* sibling;
    PairingNode* prev;  // con trái nhất: prev = cha; còn lại: prev = anh trái

    PairingNode(int v, int k)
        : vertex(v), key(k), child(nullptr), sibling(nullptr), prev(nullptr) {}
};

class PairingHeap {
   private:
    PairingNode* root;
    int count;
    NodePool<PairingNode> pool;
    std::vector<PairingNode*> pair_buffer;  // tái sử dụng giữa các lần pop
    PairingNode* merge(PairingNode* a, PairingNode* b);

   public:
    PairingHeap();
    PairingHeap(const PairingHeap&) = delete;
    PairingHeap& operator=(const PairingHeap&) = delete;

    bool empty() const;
    int size() const { return count; }
    void clear() {
        root = nullptr;
        count = 0;
        pool.reset();
    }
    PairingNode* insert(int vertex, int key);
    PairingNode* find_min() const;
    std::pair<int, int> extract_min();
    PairingNode* decrease_key(PairingNode* x, int new_key);
    std::size_t bytes_reserved() const { return pool.bytes_reserved(); }
};

// ===========================================================================
// 2. RADIX HEAP (HEAP CƠ SỐ)
// ===========================================================================
/*
 * Tư duy: Radix Heap không dựa trên so sánh. Phần tử có key được đặt vào
 * bucket số bit_length(key XOR last), trong đó last là key vừa được lấy ra
 * gần nhất. Bucket 0 chỉ chứa các key BẰNG last, nên lấy ra từ bucket 0 luôn
 * đúng thứ tự. Đây là heap "đơn điệu" (monotone): mọi key chèn vào phải
 * >= last — điều kiện luôn đúng với Dijkstra trọng số không âm.
 * Không có decrease_key: Dijkstra dùng Lazy Deletion (chèn bản sao mới).
 */
class RadixHeap {
   private:
    unsigned last_extracted;
    std::vector<std::vector<std::pair<int, int>>> buckets;  // (key, vertex)
    int size;

    static int bucket_index(unsigned key, unsigned last);

   public:
    RadixHeap();
    bool empty() const;
    void clear() {
        for (auto& b : buckets) b.clear();
        last_extracted = 0;
        size = 0;
    }
    // Ném std::logic_error nếu key < key đã lấy ra gần nhất (vi phạm đơn điệu)
    // hoặc key âm.
    void insert(int vertex, int key);
    // Trả về (key, vertex). Gọi trên heap rỗng ném std::out_of_range.
    std::pair<int, int> extract_min();
};

// ===========================================================================
// 3. HOLLOW HEAP (HEAP RỖNG) — Hansen, Kaplan, Tarjan, Zwick (2015/2017)
// ===========================================================================
/*
 * Tư duy: Hollow Heap dùng cấu trúc DAG thay vì cây. decrease_key KHÔNG di
 * chuyển node: nó tạo một node MỚI mang item với key nhỏ hơn, còn node cũ trở
 * thành "rỗng" (hollow) và nhận node mới làm cha thứ hai (ep — extra parent).
 * Các node rỗng chỉ bị dọn khi trở thành gốc trong lúc delete_min.
 *
 * Độ phức tạp (amortized): insert/decrease_key/meld O(1), extract_min
 * O(log n).
 *
 * Quản lý bộ nhớ: node cấp phát từ NodePool (giống các heap khác). Một node
 * chỉ được trả về pool khi nó bị "destroy" trong extract_min — lúc đó không
 * còn cha nào trỏ tới nó.
 *
 * Handle: insert() và decrease_key() trả về con trỏ đến node đang giữ item.
 * Sau decrease_key() handle CŨ không còn hợp lệ, phải dùng handle mới.
 */
struct HollowNode {
    int vertex;
    int key;
    int rank;
    bool full;  // false = node rỗng (item đã chuyển đi hoặc đã bị xoá)
    HollowNode* child;
    HollowNode* next;
    HollowNode* ep;  // extra parent (chỉ node rỗng sau decrease_key mới có)

    HollowNode(int v, int k)
        : vertex(v),
          key(k),
          rank(0),
          full(true),
          child(nullptr),
          next(nullptr),
          ep(nullptr) {}
};

class HollowHeap {
   private:
    HollowNode* root;
    NodePool<HollowNode> pool;
    std::vector<HollowNode*> rank_table;
    int count;

    HollowNode* make_node(int vertex, int key);
    static void add_child(HollowNode* parent, HollowNode* c);
    static HollowNode* link(HollowNode* a, HollowNode* b);
    void ranked_links(HollowNode* u, int& max_rank);
    void unranked_links(int max_rank);

   public:
    HollowHeap();
    HollowHeap(const HollowHeap&) = delete;
    HollowHeap& operator=(const HollowHeap&) = delete;

    bool empty() const;
    int size() const;
    void clear() {
        root = nullptr;
        count = 0;
        pool.reset();
    }
    HollowNode* insert(int vertex, int key);
    HollowNode* find_min() const;
    // Trả về (key, vertex). Gọi trên heap rỗng ném std::out_of_range.
    std::pair<int, int> extract_min();
    // Trả về handle MỚI của item. Nếu new_key >= key hiện tại thì không đổi
    // gì và trả lại chính x.
    HollowNode* decrease_key(HollowNode* x, int new_key);
    std::size_t bytes_reserved() const { return pool.bytes_reserved(); }
};

// ===========================================================================
// 4. RELAXED HEAP (biến thể đơn giản hoá, liên kết theo rank)
// ===========================================================================
/*
 * Tư duy: Lấy cảm hứng từ Relaxed Binomial Queue (Driscoll et al. 1988):
 * decrease_key cắt node vi phạm ra thành gốc mới (không cascading cut như
 * Fibonacci), extract_min gộp các cây cùng rank giống Binomial Heap để giữ số
 * gốc nhỏ. Danh sách anh em là liên kết đôi nên cắt node tốn O(1).
 *
 * LƯU Ý HỌC THUẬT: đây KHÔNG phải cài đặt đầy đủ Run-Relaxed Heap của
 * Driscoll (không duy trì tập node "active"), nên không đảm bảo cận
 * O(log n) worst-case. Kết quả luôn đúng; hiệu năng thực tế tốt.
 */
struct RelaxedNode {
    int vertex;
    int key;
    int rank;  // số con trực tiếp
    RelaxedNode* parent;
    RelaxedNode* left_child;
    RelaxedNode* right_sibling;
    RelaxedNode* left_sibling;

    RelaxedNode(int v, int k)
        : vertex(v),
          key(k),
          rank(0),
          parent(nullptr),
          left_child(nullptr),
          right_sibling(nullptr),
          left_sibling(nullptr) {}
};

class RelaxedHeap {
   private:
    std::vector<RelaxedNode*> roots;
    std::vector<RelaxedNode*> rank_table;  // tái sử dụng giữa các lần pop
    RelaxedNode* min_node;
    int count;
    NodePool<RelaxedNode> pool;
    void link(RelaxedNode* y, RelaxedNode* x);  // y làm con của x
    void consolidate();

   public:
    RelaxedHeap();
    RelaxedHeap(const RelaxedHeap&) = delete;
    RelaxedHeap& operator=(const RelaxedHeap&) = delete;

    bool empty() const;
    int size() const { return count; }
    void clear() {
        roots.clear();
        min_node = nullptr;
        count = 0;
        pool.reset();
    }
    RelaxedNode* insert(int vertex, int key);
    RelaxedNode* find_min() const;
    std::pair<int, int> extract_min();
    RelaxedNode* decrease_key(RelaxedNode* x, int new_key);
    std::size_t bytes_reserved() const { return pool.bytes_reserved(); }
};

#endif  // ADVANCED_HEAPS_H
