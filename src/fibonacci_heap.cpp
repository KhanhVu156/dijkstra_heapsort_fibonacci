#include "fibonacci_heap.h"

// ===========================================================================
// KHỞI TẠO VÀ HỦY
// ===========================================================================
FibonacciHeap::FibonacciHeap() : min_node(nullptr), num_nodes(0) {}

// Tư duy: Cần giải phóng toàn bộ bộ nhớ để tránh memory leak. Dùng một mảng
// vector làm hàng đợi để duyệt qua toàn bộ các node trong cây và giải phóng.
FibonacciHeap::~FibonacciHeap() {
    if (min_node == nullptr) return;

    std::vector<FibNode*> nodes_to_delete;
    std::vector<FibNode*> current_level;

    // Bắt đầu từ root list
    FibNode* start = min_node;
    FibNode* curr = start;
    do {
        nodes_to_delete.push_back(curr);
        if (curr->child) current_level.push_back(curr->child);
        curr = curr->right;
    } while (curr != start);

    // Duyệt qua các cấp con
    while (!current_level.empty()) {
        FibNode* child_start = current_level.back();
        current_level.pop_back();

        FibNode* c_curr = child_start;
        do {
            nodes_to_delete.push_back(c_curr);
            if (c_curr->child) current_level.push_back(c_curr->child);
            c_curr = c_curr->right;
        } while (c_curr != child_start);
    }

    for (FibNode* node : nodes_to_delete) {
        delete node;
    }
}

bool FibonacciHeap::empty() const { return min_node == nullptr; }

// ===========================================================================
// CÁC THAO TÁC CƠ BẢN (INSERT, FIND_MIN)
// ===========================================================================
FibNode* FibonacciHeap::insert(int vertex, int key) {
    FibNode* node = new FibNode(vertex, key);

    if (min_node == nullptr) {
        min_node = node;
    } else {
        // Chèn node vào root list (ngay bên phải min_node)
        node->left = min_node->left;
        node->right = min_node;
        min_node->left->right = node;
        min_node->left = node;

        if (key < min_node->key) {
            min_node = node;
        }
    }
    num_nodes++;
    return node;
}

FibNode* FibonacciHeap::find_min() const { return min_node; }

// ===========================================================================
// EXTRACT_MIN (LẤY VÀ XÓA NODE NHỎ NHẤT)
// ===========================================================================
FibNode* FibonacciHeap::extract_min() {
    FibNode* z = min_node;
    if (z != nullptr) {
        // Đưa tất cả các con của z vào root list
        if (z->child != nullptr) {
            FibNode* child = z->child;
            FibNode* curr = child;
            do {
                curr->parent = nullptr;
                curr = curr->right;
            } while (curr != child);

            // Nối danh sách con vào root list (ngay sau z).
            // LƯU Ý: phải đọc last_child TRƯỚC khi ghi đè child->left, nếu
            // không last_child sẽ chính là z và toàn bộ danh sách con bị mất
            // khỏi root list (lỗi use-after-free / mất đỉnh ở phiên bản cũ).
            FibNode* z_right = z->right;
            FibNode* last_child = child->left;
            z->right = child;
            child->left = z;
            last_child->right = z_right;
            z_right->left = last_child;
            z->child = nullptr;
            z->degree = 0;
        }

        // Xóa z khỏi root list
        z->left->right = z->right;
        z->right->left = z->left;

        if (z == z->right) {
            min_node = nullptr;
        } else {
            min_node = z->right;
            consolidate();  // Gộp các cây có cùng bậc
        }
        num_nodes--;
    }
    return z;  // Trả về node đã extract để caller xử lý (và delete)
}

// ===========================================================================
// CONSOLIDATE (GỘP CÁC CÂY CÙNG BẬC)
// Tư duy: Đảm bảo tính chất của Fibonacci Heap là không có 2 cây nào trong
// root list có cùng bậc (degree). Sử dụng mảng A để đánh dấu bậc.
// ===========================================================================
void FibonacciHeap::consolidate() {
    // Kích thước tối đa của mảng A là log_phi(n). Với n là số nguyên 64-bit,
    // bậc tối đa không vượt quá 64.
    int max_degree = 64;
    std::vector<FibNode*> A(max_degree, nullptr);

    // Thu thập tất cả các node trong root list vào một vector tạm
    std::vector<FibNode*> root_nodes;
    FibNode* start = min_node;
    FibNode* curr = start;
    do {
        root_nodes.push_back(curr);
        curr = curr->right;
    } while (curr != start);

    for (FibNode* w : root_nodes) {
        FibNode* x = w;
        int d = x->degree;
        while (d < max_degree && A[d] != nullptr) {
            FibNode* y = A[d];
            if (x->key > y->key) {
                std::swap(x, y);
            }
            link(y, x);  // Gắn y làm con của x
            A[d] = nullptr;
            d++;
        }
        if (d < max_degree) {
            A[d] = x;
        }
    }

    // Xây dựng lại root list từ mảng A
    min_node = nullptr;
    for (int i = 0; i < max_degree; ++i) {
        if (A[i] != nullptr) {
            if (min_node == nullptr) {
                min_node = A[i];
                min_node->left = min_node;
                min_node->right = min_node;
            } else {
                // Chèn vào root list
                A[i]->left = min_node->left;
                A[i]->right = min_node;
                min_node->left->right = A[i];
                min_node->left = A[i];

                if (A[i]->key < min_node->key) {
                    min_node = A[i];
                }
            }
        }
    }
}

// ===========================================================================
// LINK (GẮN CÂY Y VÀO LÀM CON CỦA CÂY X)
// ===========================================================================
void FibonacciHeap::link(FibNode* y, FibNode* x) {
    // Xóa y khỏi root list
    y->left->right = y->right;
    y->right->left = y->left;

    // Thêm y vào child list của x
    y->parent = x;
    if (x->child == nullptr) {
        x->child = y;
        y->left = y;
        y->right = y;
    } else {
        y->left = x->child->left;
        y->right = x->child;
        x->child->left->right = y;
        x->child->left = y;
    }
    x->degree++;
    y->mark = false;
}

// ===========================================================================
// DECREASE_KEY (GIẢM KHÓA - THAO TÁC CHỐT CỦA FIBONACCI HEAP)
// Tư duy: Cập nhật key mới, nếu vi phạm tính chất Min-Heap (lớn hơn cha) thì
// cắt (cut) khỏi cha và đưa về root list. Độ phức tạp O(1) amortized.
// ===========================================================================
void FibonacciHeap::decrease_key(FibNode* x, int new_key) {
    if (new_key > x->key) {
        // Không hợp lệ trong decrease_key
        return;
    }
    x->key = new_key;
    FibNode* y = x->parent;
    if (y != nullptr && x->key < y->key) {
        cut(x, y);
        cascading_cut(y);
    }
    if (x->key < min_node->key) {
        min_node = x;
    }
}

// ===========================================================================
// CUT VÀ CASCADING_CUT
// ===========================================================================
void FibonacciHeap::cut(FibNode* x, FibNode* y) {
    // Xóa x khỏi child list của y
    if (x->right == x) {
        y->child = nullptr;
    } else {
        x->left->right = x->right;
        x->right->left = x->left;
        if (y->child == x) {
            y->child = x->right;
        }
    }
    y->degree--;

    // Thêm x vào root list
    x->parent = nullptr;
    x->left = min_node->left;
    x->right = min_node;
    min_node->left->right = x;
    min_node->left = x;

    x->mark = false;
}

void FibonacciHeap::cascading_cut(FibNode* y) {
    FibNode* z = y->parent;
    if (z != nullptr) {
        if (y->mark == false) {
            y->mark = true;
        } else {
            cut(y, z);
            cascading_cut(z);
        }
    }
}