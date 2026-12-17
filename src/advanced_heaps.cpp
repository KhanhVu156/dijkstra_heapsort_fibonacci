#include "advanced_heaps.h"

#include <stdexcept>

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

    // Pass 1: ghép từng cặp từ trái sang phải
    std::vector<PairingNode*> merged;
    merged.reserve(pairs.size() / 2 + 1);
    for (size_t i = 0; i < pairs.size(); i += 2) {
        if (i + 1 < pairs.size())
            merged.push_back(merge(pairs[i], pairs[i + 1]));
        else
            merged.push_back(pairs[i]);
    }

    // Pass 2: ghép từ phải sang trái
    root = nullptr;
    for (int i = (int)merged.size() - 1; i >= 0; --i) {
        root = merge(root, merged[i]);
    }

    min_node->child = nullptr;
    min_node->sibling = nullptr;
    min_node->prev = nullptr;
    return min_node;
}

void PairingHeap::decrease_key(PairingNode* x, int new_key) {
    if (new_key > x->key) return;
    x->key = new_key;
    if (x == root) return;

    // Cắt cây con gốc x khỏi cha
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

// bit_length(key ^ last): 0 nếu key == last, ngược lại 1..32.
// Phiên bản cũ dùng (31 - clz) nên key khác last ở bit 0 cũng rơi vào bucket
// 0 -> extract_min có thể trả về phần tử KHÔNG nhỏ nhất.
int RadixHeap::bucket_index(unsigned key, unsigned last) {
    unsigned x = key ^ last;
    int bits = 0;
    while (x) {
        ++bits;
        x >>= 1;
    }
    return bits;
}

void RadixHeap::insert(int vertex, int key) {
    if (key < 0 || (unsigned)key < last_extracted)
        throw std::logic_error(
            "RadixHeap: key nho hon key da lay ra (vi pham tinh don dieu)");
    buckets[bucket_index((unsigned)key, last_extracted)].push_back(
        {key, vertex});
    size++;
}

std::pair<int, int> RadixHeap::extract_min() {
    if (size == 0) throw std::out_of_range("RadixHeap: extract_min tren heap rong");

    if (buckets[0].empty()) {
        int i = 1;
        while (buckets[i].empty()) i++;

        // Key nhỏ nhất trong bucket i trở thành mốc mới
        unsigned new_last = (unsigned)buckets[i][0].first;
        for (const auto& p : buckets[i])
            if ((unsigned)p.first < new_last) new_last = (unsigned)p.first;

        // Phân phối lại xuống các bucket thấp hơn (luôn có ít nhất 1 phần tử
        // rơi vào bucket 0)
        std::vector<std::pair<int, int>> moving;
        moving.swap(buckets[i]);
        last_extracted = new_last;
        for (const auto& p : moving)
            buckets[bucket_index((unsigned)p.first, new_last)].push_back(p);
    }

    auto res = buckets[0].back();
    buckets[0].pop_back();
    size--;
    return res;
}

// ===========================================================================
// TRIỂN KHAI HOLLOW HEAP (two-parent variant, theo bài báo gốc)
// ===========================================================================
HollowHeap::HollowHeap() : root(nullptr), rank_table(64, nullptr), count(0) {}

bool HollowHeap::empty() const { return root == nullptr; }

int HollowHeap::size() const { return count; }

HollowNode* HollowHeap::make_node(int vertex, int key) {
    pool.emplace_back(vertex, key);
    return &pool.back();  // std::deque không làm mất hiệu lực con trỏ khi push
}

void HollowHeap::add_child(HollowNode* parent, HollowNode* c) {
    c->next = parent->child;
    parent->child = c;
}

// Gốc có key lớn hơn trở thành con của gốc còn lại (không đổi rank).
HollowNode* HollowHeap::link(HollowNode* a, HollowNode* b) {
    if (a->key >= b->key) {
        add_child(b, a);
        return b;
    }
    add_child(a, b);
    return a;
}

HollowNode* HollowHeap::insert(int vertex, int key) {
    HollowNode* node = make_node(vertex, key);
    root = root ? link(node, root) : node;
    count++;
    return node;
}

HollowNode* HollowHeap::find_min() const { return root; }

HollowNode* HollowHeap::decrease_key(HollowNode* u, int new_key) {
    if (!u || !u->full || new_key >= u->key) return u;
    if (u == root) {
        u->key = new_key;
        return u;
    }
    // Chuyển item sang node mới v; u trở thành rỗng và có thêm cha thứ hai v.
    HollowNode* v = make_node(u->vertex, new_key);
    u->full = false;
    if (u->rank > 2) v->rank = u->rank - 2;
    v->child = u;
    u->ep = v;
    root = link(v, root);
    return v;
}

void HollowHeap::ranked_links(HollowNode* u, int& max_rank) {
    while (true) {
        if (u->rank >= (int)rank_table.size())
            rank_table.resize(u->rank * 2 + 1, nullptr);
        HollowNode* other = rank_table[u->rank];
        if (!other) break;
        rank_table[u->rank] = nullptr;
        u = link(u, other);
        u->rank++;
    }
    if (u->rank >= (int)rank_table.size())
        rank_table.resize(u->rank * 2 + 1, nullptr);
    rank_table[u->rank] = u;
    if (u->rank > max_rank) max_rank = u->rank;
}

void HollowHeap::unranked_links(int max_rank) {
    for (int i = 0; i <= max_rank; ++i) {
        if (rank_table[i]) {
            root = root ? link(root, rank_table[i]) : rank_table[i];
            rank_table[i] = nullptr;
        }
    }
}

std::pair<int, int> HollowHeap::extract_min() {
    if (!root) throw std::out_of_range("HollowHeap: extract_min tren heap rong");

    std::pair<int, int> result{root->key, root->vertex};
    root->full = false;  // xoá item khỏi gốc -> gốc rỗng
    count--;

    int max_rank = 0;
    HollowNode* h = root;
    h->next = nullptr;
    root = nullptr;

    // Duyệt danh sách các gốc rỗng cần huỷ
    while (h) {
        HollowNode* w = h->child;
        HollowNode* x = h;
        h = h->next;
        while (w) {
            HollowNode* u = w;
            w = w->next;
            if (!u->full) {
                if (!u->ep) {
                    // u mất cha duy nhất -> trở thành gốc rỗng, cần huỷ tiếp
                    u->next = h;
                    h = u;
                } else {
                    // u có 2 cha: chỉ mất 1 cha, vẫn nằm dưới cha còn lại
                    if (u->ep == x)
                        w = nullptr;  // u là con cuối của x (qua ep)
                    else
                        u->next = nullptr;  // u là con cuối của ep
                    u->ep = nullptr;
                }
            } else {
                ranked_links(u, max_rank);
            }
        }
        // x bị "huỷ": bộ nhớ thuộc pool, giải phóng ở destructor
        x->child = nullptr;
        x->next = nullptr;
    }
    unranked_links(max_rank);
    return result;
}

// ===========================================================================
// TRIỂN KHAI RELAXED HEAP (liên kết theo rank, cắt O(1))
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
        for (RelaxedNode* c = curr->left_child; c; c = c->right_sibling)
            stack.push_back(c);
        delete curr;
    }
}

bool RelaxedHeap::empty() const { return min_node == nullptr; }

RelaxedNode* RelaxedHeap::insert(int vertex, int key) {
    RelaxedNode* node = new RelaxedNode(vertex, key);
    roots.push_back(node);
    if (!min_node || node->key < min_node->key) min_node = node;
    return node;
}

RelaxedNode* RelaxedHeap::find_min() const { return min_node; }

void RelaxedHeap::link(RelaxedNode* y, RelaxedNode* x) {
    y->parent = x;
    y->left_sibling = nullptr;
    y->right_sibling = x->left_child;
    if (x->left_child) x->left_child->left_sibling = y;
    x->left_child = y;
    x->rank++;
}

void RelaxedHeap::consolidate() {
    std::vector<RelaxedNode*> table;
    for (RelaxedNode* x : roots) {
        while (true) {
            if (x->rank >= (int)table.size()) table.resize(x->rank + 1, nullptr);
            RelaxedNode* y = table[x->rank];
            if (!y) break;
            table[x->rank] = nullptr;
            if (y->key < x->key) std::swap(x, y);
            link(y, x);
        }
        if (x->rank >= (int)table.size()) table.resize(x->rank + 1, nullptr);
        table[x->rank] = x;
    }
    roots.clear();
    min_node = nullptr;
    for (RelaxedNode* r : table) {
        if (!r) continue;
        roots.push_back(r);
        if (!min_node || r->key < min_node->key) min_node = r;
    }
}

RelaxedNode* RelaxedHeap::extract_min() {
    if (!min_node) return nullptr;
    RelaxedNode* res = min_node;

    // Loại min_node khỏi danh sách gốc (swap-pop, O(số gốc))
    for (size_t i = 0; i < roots.size(); ++i) {
        if (roots[i] == res) {
            roots[i] = roots.back();
            roots.pop_back();
            break;
        }
    }

    // Đưa các con lên làm gốc
    RelaxedNode* child = res->left_child;
    while (child) {
        RelaxedNode* next = child->right_sibling;
        child->parent = nullptr;
        child->left_sibling = nullptr;
        child->right_sibling = nullptr;
        roots.push_back(child);
        child = next;
    }
    res->left_child = nullptr;
    res->rank = 0;

    if (roots.empty())
        min_node = nullptr;
    else
        consolidate();
    return res;
}

void RelaxedHeap::decrease_key(RelaxedNode* x, int new_key) {
    if (new_key > x->key) return;
    x->key = new_key;

    RelaxedNode* p = x->parent;
    if (p && x->key < p->key) {
        // Cắt x khỏi danh sách con của p — O(1) nhờ liên kết đôi
        if (x->left_sibling)
            x->left_sibling->right_sibling = x->right_sibling;
        else
            p->left_child = x->right_sibling;
        if (x->right_sibling) x->right_sibling->left_sibling = x->left_sibling;
        p->rank--;
        x->parent = nullptr;
        x->left_sibling = nullptr;
        x->right_sibling = nullptr;
        roots.push_back(x);
    }

    if (x->key < min_node->key) min_node = x;
}
