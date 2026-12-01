#include "advanced_heaps.h"

#include <climits>

// ===========================================================================
// TRIỂN KHAI PAIRING HEAP
// ===========================================================================
PairingHeap::PairingHeap() : root(nullptr) {}

PairingHeap::~PairingHeap() {
    if (!root) return;
    std::vector<PairingNode*> stack;
    stack.push_back(root);
    while (!stack.empty()) {
        PairingNode* curr = stack.back();
        stack.pop_back();
        if (curr->child) stack.push_back(curr->child);
        if (curr->sibling) stack.push_back(curr->sibling);
        delete curr;
    }
}

bool PairingHeap::empty() const { return root == nullptr; }

PairingNode* PairingHeap::merge(PairingNode* a, PairingNode* b) {
    if (!a) return b;
    if (!b) return a;
    if (a->key > b->key) std::swap(a, b);
    b->prev = a;
    b->sibling = a->child;
    if (a->child) a->child->prev = b;
    a->child = b;
    return a;
}

PairingNode* PairingHeap::insert(int vertex, int key) {
    PairingNode* node = new PairingNode(vertex, key);
    root = merge(root, node);
    return node;
}

PairingNode* PairingHeap::find_min() const { return root; }

PairingNode* PairingHeap::extract_min() {
    if (!root) return nullptr;
    PairingNode* min_node = root;

    // Two-pass merge
    std::vector<PairingNode*> pairs;
    PairingNode* curr = root->child;
    while (curr) {
        PairingNode* next = curr->sibling;
        curr->sibling = nullptr;
        curr->prev = nullptr;
        pairs.push_back(curr);
        curr = next;
    }

    // First pass: merge pairs
    std::vector<PairingNode*> merged;
    for (size_t i = 0; i < pairs.size(); ++i) {
        if (i + 1 < pairs.size()) {
            merged.push_back(merge(pairs[i], pairs[i + 1]));
            i++;
        } else {
            merged.push_back(pairs[i]);
        }
    }

    // Second pass: merge from right to left
    root = nullptr;
    for (int i = (int)merged.size() - 1; i >= 0; --i) {
        root = merge(root, merged[i]);
    }
    return min_node;
}

void PairingHeap::decrease_key(PairingNode* x, int new_key) {
    if (new_key > x->key) return;
    x->key = new_key;
    if (x == root) return;

    // Cut node x from parent
    if (x->prev) {
        if (x->prev->child == x) {
            x->prev->child = x->sibling;
        } else {
            x->prev->sibling = x->sibling;
        }
    }
    if (x->sibling) {
        x->sibling->prev = x->prev;
    }
    x->prev = nullptr;
    x->sibling = nullptr;

    root = merge(root, x);
}

// ===========================================================================
// TRIỂN KHAI RADIX HEAP
// ===========================================================================
RadixHeap::RadixHeap() : last_extracted(0), buckets(33), size(0) {}

bool RadixHeap::empty() const { return size == 0; }

void RadixHeap::insert(int vertex, int key) {
    int msb = 0;
    if (key != last_extracted) {
        // Tìm bit cao nhất khác biệt giữa key và last_extracted
        msb = 31 - __builtin_clz(key ^ last_extracted);
    }
    buckets[msb].push_back({key, vertex});
    size++;
}

std::pair<int, int> RadixHeap::extract_min() {
    if (buckets[0].empty()) {
        int i = 1;
        while (buckets[i].empty()) i++;

        // Tìm key nhỏ nhất trong bucket i
        int new_last = buckets[i][0].first;
        for (const auto& p : buckets[i]) {
            if (p.first < new_last) new_last = p.first;
        }

        // Phân phối lại các phần tử vào các bucket thấp hơn
        for (const auto& p : buckets[i]) {
            int msb = 0;
            if (p.first != new_last) {
                msb = 31 - __builtin_clz(p.first ^ new_last);
            }
            buckets[msb].push_back(p);
        }
        buckets[i].clear();
        last_extracted = new_last;
    }

    auto res = buckets[0].back();
    buckets[0].pop_back();
    size--;
    return res;
}

// ===========================================================================
// TRIỂN KHAI HOLLOW HEAP
// ===========================================================================
HollowHeap::HollowHeap() : root(nullptr) {}

HollowHeap::~HollowHeap() { destroy(root); }

void HollowHeap::destroy(HollowNode* h) {
    if (!h) return;
    std::vector<HollowNode*> stack;
    stack.push_back(h);
    while (!stack.empty()) {
        HollowNode* curr = stack.back();
        stack.pop_back();
        if (curr->child) stack.push_back(curr->child);
        if (curr->next) stack.push_back(curr->next);
        delete curr;
    }
}

bool HollowHeap::empty() const { return root == nullptr; }

HollowNode* HollowHeap::meld(HollowNode* a, HollowNode* b) {
    if (!a) return b;
    if (!b) return a;
    if (a->key > b->key) std::swap(a, b);
    b->next = a->child;
    a->child = b;
    return a;
}

HollowNode* HollowHeap::insert(int vertex, int key) {
    HollowNode* node = new HollowNode(vertex, key);
    root = meld(root, node);
    return node;
}

HollowNode* HollowHeap::find_min() const { return root; }

HollowNode* HollowHeap::extract_min() {
    if (!root) return nullptr;
    HollowNode* min_node = root;

    // Thu thập các node con
    HollowNode* y = root->child;
    root = root->next;
    min_node->child = nullptr;
    min_node->ephemeral = true;

    // Hợp nhất các con vào root list
    while (y) {
        HollowNode* next_y = y->next;
        y->next = nullptr;
        if (!y->ephemeral) {
            root = meld(root, y);
        } else {
            // Nếu node con là ephemeral, ta cần xử lý các con của nó
            HollowNode* c = y->child;
            while (c) {
                HollowNode* next_c = c->next;
                c->next = nullptr;
                root = meld(root, c);
                c = next_c;
            }
            delete y;
        }
        y = next_y;
    }
    return min_node;
}

void HollowHeap::decrease_key(HollowNode* x, int new_key) {
    if (new_key > x->key) return;
    x->key = new_key;

    // Tạo một node mới thay thế (ephemeral) để ngắt liên kết cũ
    HollowNode* new_node = new HollowNode(x->vertex, new_key);
    new_node->child = x->child;

    x->child = nullptr;
    x->ephemeral = true;

    root = meld(root, new_node);

    // Lưu ý: Trong Hollow Heap thực thụ, ta phải cập nhật con trỏ trong mảng
    // node_ptrs Tuy nhiên do hàm này trả về void, ta sẽ không dùng nó cho
    // Dijkstra mà sẽ dùng Lazy Deletion hoặc cập nhật trực tiếp trong hàm
    // wrapper.
}

// ===========================================================================
// TRIỂN KHAI RELAXED HEAP (RELAXED BINOMIAL QUEUE)
// ===========================================================================
RelaxedHeap::RelaxedHeap() : min_node(nullptr) {}

RelaxedHeap::~RelaxedHeap() {
    for (auto r : roots) destroy(r);
}

void RelaxedHeap::destroy(RelaxedNode* n) {
    if (!n) return;
    std::vector<RelaxedNode*> stack;
    stack.push_back(n);
    while (!stack.empty()) {
        RelaxedNode* curr = stack.back();
        stack.pop_back();
        if (curr->left_child) stack.push_back(curr->left_child);
        if (curr->right_sibling) stack.push_back(curr->right_sibling);
        delete curr;
    }
}

bool RelaxedHeap::empty() const { return min_node == nullptr; }

RelaxedNode* RelaxedHeap::insert(int vertex, int key) {
    RelaxedNode* node = new RelaxedNode(vertex, key);
    roots.push_back(node);
    if (!min_node || node->key < min_node->key) {
        min_node = node;
    }
    return node;
}

RelaxedNode* RelaxedHeap::find_min() const { return min_node; }

void RelaxedHeap::link(RelaxedNode* y, RelaxedNode* x) {
    y->parent = x;
    y->right_sibling = x->left_child;
    x->left_child = y;
    x->rank++;
}

RelaxedNode* RelaxedHeap::extract_min() {
    if (!min_node) return nullptr;
    RelaxedNode* res = min_node;

    // Loại bỏ min_node khỏi mảng roots
    roots.erase(std::remove(roots.begin(), roots.end(), min_node), roots.end());

    // Thêm các con của min_node vào mảng roots
    RelaxedNode* child = min_node->left_child;
    while (child) {
        RelaxedNode* next = child->right_sibling;
        child->parent = nullptr;
        child->right_sibling = nullptr;
        roots.push_back(child);
        child = next;
    }

    // Tìm min mới
    min_node = nullptr;
    for (auto r : roots) {
        if (!min_node || r->key < min_node->key) {
            min_node = r;
        }
    }

    // (Đơn giản hóa: Không consolidate chặt chẽ như Binomial Heap để giữ tính
    // "Relaxed")
    return res;
}

void RelaxedHeap::decrease_key(RelaxedNode* x, int new_key) {
    if (new_key > x->key) return;
    x->key = new_key;

    // Nếu vi phạm tính chất heap, cắt khỏi cha
    if (x->parent && x->key < x->parent->key) {
        RelaxedNode* p = x->parent;
        // Cắt x khỏi danh sách con của p
        if (p->left_child == x) {
            p->left_child = x->right_sibling;
        } else {
            RelaxedNode* curr = p->left_child;
            while (curr && curr->right_sibling != x) {
                curr = curr->right_sibling;
            }
            if (curr) curr->right_sibling = x->right_sibling;
        }
        x->parent = nullptr;
        x->right_sibling = nullptr;
        roots.push_back(x);
    }

    if (x->key < min_node->key) {
        min_node = x;
    }
}