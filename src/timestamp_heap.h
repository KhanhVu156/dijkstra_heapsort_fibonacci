#ifndef TIMESTAMP_HEAP_H
#define TIMESTAMP_HEAP_H

// ===========================================================================
// TIMESTAMP-OPTIMAL HEAP — van der Hoog, Rotenberg, Rutschmann (ESA 2025),
// "Simpler Universally Optimal Dijkstra", mục 3.
//
// Thời gian t tăng sau mỗi push; phần tử x_i có a_i = thời điểm push,
// b_i = thời điểm pop. Heap timestamp-optimal: push và decrease_key O(1)
// amortized, pop trả về x_i trong O(1 + log(b_i - a_i)) amortized.
// b_i - a_i chính là kích thước working-set W(x_i) của Haeupler et al.
//
// Cấu trúc (Invariant 1 của bài báo):
//  - Mảng bucket B[0..]; B[j] chứa 1–2 heap con (tạm thời 3), mỗi heap con F
//    gắn với khoảng nửa mở I_F độ dài 2^j trên trục thời gian.
//  - x thuộc F khi và chỉ khi a_x ∈ I_F; các khoảng phủ kín [0, t), bucket
//    chỉ số nhỏ ứng với khoảng gần hiện tại hơn.
//  - M[j] = khoá nhỏ nhất trong B[j]; bit S[j] = 1 nếu M[j] <= M[k] với mọi
//    k > j (B[j] khác rỗng). Bit 1 thấp nhất của S chỉ bucket chứa min.
//
// Heap con được tham số hoá (Inner):
//  - FibInner     : Fibonacci heap — đúng như bài báo (cận lý thuyết đầy đủ).
//  - PairingInner : pairing heap — biến thể thực dụng (decrease_key không còn
//                   O(1) đảm bảo, nhưng hằng số nhỏ hơn nhiều).
// Mọi node của mọi heap con dùng chung một NodePool, nên meld là O(1) thuần
// tuý thao tác con trỏ.
//
// API giống các heap dạng node khác trong repo:
//   Node* insert(vertex, key); pair<int,int> extract_min();
//   Node* decrease_key(Node*, key); bool empty(); int size();
// ===========================================================================

#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

#include "node_pool.h"

namespace tsheap {

// ---------------------------------------------------------------------------
// Heap con: Pairing (forest theo con trỏ gốc)
// ---------------------------------------------------------------------------
struct PairingInner {
    struct Node {
        int vertex, key;
        int64_t stamp;
        Node *child, *sibling, *prev;
        Node(int v, int k, int64_t s)
            : vertex(v), key(k), stamp(s), child(nullptr), sibling(nullptr), prev(nullptr) {}
    };
    struct Root {
        Node* r = nullptr;
        bool empty() const { return r == nullptr; }
        int min_key() const { return r->key; }
    };
    struct Ctx {
        NodePool<Node> pool;
        std::vector<Node*> scratch;
    };

    static Node* link(Node* a, Node* b) {
        if (!a) return b;
        if (!b) return a;
        if (b->key < a->key) std::swap(a, b);
        b->prev = a;
        b->sibling = a->child;
        if (a->child) a->child->prev = b;
        a->child = b;
        return a;
    }
    static void meld(Ctx&, Root& dst, Root& src) {
        dst.r = link(dst.r, src.r);
        src.r = nullptr;
    }
    static void insert(Ctx&, Root& h, Node* x) { h.r = link(h.r, x); }
    static Node* pop(Ctx& c, Root& h) {
        Node* m = h.r;
        std::vector<Node*>& v = c.scratch;
        v.clear();
        for (Node* x = m->child; x;) {
            Node* nx = x->sibling;
            x->sibling = x->prev = nullptr;
            v.push_back(x);
            x = nx;
        }
        size_t k = 0;
        for (size_t i = 0; i < v.size(); i += 2)
            v[k++] = (i + 1 < v.size()) ? link(v[i], v[i + 1]) : v[i];
        Node* r = nullptr;
        for (size_t i = k; i-- > 0;) r = link(r, v[i]);
        h.r = r;
        return m;
    }
    static void decrease_key(Ctx&, Root& h, Node* x, int key) {
        x->key = key;
        if (x == h.r) return;
        if (x->prev->child == x)
            x->prev->child = x->sibling;
        else
            x->prev->sibling = x->sibling;
        if (x->sibling) x->sibling->prev = x->prev;
        x->prev = x->sibling = nullptr;
        h.r = link(h.r, x);
    }
};

// ---------------------------------------------------------------------------
// Heap con: Fibonacci (CLRS), root list vòng đôi, meld O(1)
// ---------------------------------------------------------------------------
struct FibInner {
    struct Node {
        int vertex, key;
        int64_t stamp;
        int degree;
        bool mark;
        Node *parent, *child, *left, *right;
        Node(int v, int k, int64_t s)
            : vertex(v), key(k), stamp(s), degree(0), mark(false),
              parent(nullptr), child(nullptr), left(this), right(this) {}
    };
    struct Root {
        Node* min = nullptr;
        bool empty() const { return min == nullptr; }
        int min_key() const { return min->key; }
    };
    struct Ctx {
        NodePool<Node> pool;
        std::vector<Node*> table = std::vector<Node*>(64, nullptr);
        std::vector<Node*> roots;
    };

    // Nối hai danh sách vòng (a và b là phần tử bất kỳ của mỗi danh sách)
    static void splice(Node* a, Node* b) {
        Node* an = a->right;
        Node* bp = b->left;
        a->right = b;
        b->left = a;
        bp->right = an;
        an->left = bp;
    }
    static void meld(Ctx&, Root& dst, Root& src) {
        if (!src.min) return;
        if (!dst.min) {
            dst.min = src.min;
        } else {
            splice(dst.min, src.min);
            if (src.min->key < dst.min->key) dst.min = src.min;
        }
        src.min = nullptr;
    }
    static void insert(Ctx& c, Root& h, Node* x) {
        Root s;
        s.min = x;
        meld(c, h, s);
    }
    static void link(Node* y, Node* x) {  // y làm con của x
        y->left->right = y->right;
        y->right->left = y->left;
        y->parent = x;
        y->left = y->right = y;
        if (!x->child)
            x->child = y;
        else
            splice(x->child, y);
        x->degree++;
        y->mark = false;
    }
    static Node* pop(Ctx& c, Root& h) {
        Node* z = h.min;
        if (z->child) {
            Node* ch = z->child;
            Node* x = ch;
            do {
                x->parent = nullptr;
                x = x->right;
            } while (x != ch);
            splice(z, ch);
            z->child = nullptr;
        }
        if (z->right == z) {
            h.min = nullptr;
            return z;
        }
        z->left->right = z->right;
        z->right->left = z->left;
        Node* start = z->right;
        z->left = z->right = z;

        // consolidate
        std::vector<Node*>& roots = c.roots;
        roots.clear();
        Node* x = start;
        do {
            roots.push_back(x);
            x = x->right;
        } while (x != start);
        std::vector<Node*>& A = c.table;
        for (Node* w : roots) {
            Node* a = w;
            int d = a->degree;
            while (A[d]) {
                Node* b = A[d];
                if (b->key < a->key) std::swap(a, b);
                link(b, a);
                A[d] = nullptr;
                ++d;
            }
            A[d] = a;
        }
        h.min = nullptr;
        for (Node*& a : A) {
            if (!a) continue;
            a->left = a->right = a;
            if (!h.min) {
                h.min = a;
            } else {
                splice(h.min, a);
                if (a->key < h.min->key) h.min = a;
            }
            a = nullptr;
        }
        return z;
    }
    static void cut(Root& h, Node* x, Node* y) {
        if (x->right == x) {
            y->child = nullptr;
        } else {
            x->left->right = x->right;
            x->right->left = x->left;
            if (y->child == x) y->child = x->right;
        }
        y->degree--;
        x->parent = nullptr;
        x->left = x->right = x;
        x->mark = false;
        splice(h.min, x);
    }
    static void decrease_key(Ctx&, Root& h, Node* x, int key) {
        x->key = key;
        Node* y = x->parent;
        if (y && x->key < y->key) {
            cut(h, x, y);
            for (Node* z = y->parent; z; y = z, z = y->parent) {
                if (!y->mark) {
                    y->mark = true;
                    break;
                }
                cut(h, y, z);
            }
        }
        if (x->key < h.min->key) h.min = x;
    }
};

// ---------------------------------------------------------------------------
// Heap timestamp-optimal
// ---------------------------------------------------------------------------
template <typename Inner>
class TimestampHeap {
   public:
    typedef typename Inner::Node Node;

   private:
    struct Sub {
        int64_t lo, hi;  // khoảng [lo, hi) của các a_i
        typename Inner::Root root;
    };
    struct Bucket {
        Sub sub[3];
        int count = 0;  // sub[0] là CŨ nhất (khoảng nhỏ nhất)
    };

    typename Inner::Ctx ctx;
    std::vector<Bucket> B;
    std::vector<int> M;  // khoá min của mỗi bucket (INT_MAX nếu rỗng)
    uint64_t S = 0;      // bit S[j]
    int64_t t = 0;
    int live = 0;

    static constexpr int kInf = 0x7fffffff;

    int bucket_min(int j) const {
        int m = kInf;
        const Bucket& b = B[j];
        for (int i = 0; i < b.count; ++i)
            if (!b.sub[i].root.empty() && b.sub[i].root.min_key() < m) m = b.sub[i].root.min_key();
        return m;
    }
    int next_set_above(int j) const {  // chỉ số bit 1 thấp nhất > j, -1 nếu không có
        if (j + 1 >= 64) return -1;
        uint64_t rest = S >> (j + 1);
        return rest ? j + 1 + __builtin_ctzll(rest) : -1;
    }
    void recompute_bit(int j) {
        uint64_t bit = 1ULL << j;
        if (M[j] == kInf) {
            S &= ~bit;
            return;
        }
        int k = next_set_above(j);
        if (k < 0 || M[j] <= M[k])
            S |= bit;
        else
            S &= ~bit;
    }
    // Tính lại S[hi..0] theo thứ tự từ cao xuống thấp
    void recompute_bits_down_from(int hi) {
        for (int j = hi; j >= 0; --j) recompute_bit(j);
    }

    // Lemma 4: tìm heap con chứa phần tử có timestamp a
    Sub& locate(int64_t a, int& bucket_out) {
        int64_t d = t - a;  // >= 1
        int l = 63 - __builtin_clzll((uint64_t)d);
        for (int j = l - 1; j <= l + 1; ++j) {
            if (j < 0 || j >= (int)B.size()) continue;
            Bucket& b = B[j];
            for (int i = 0; i < b.count; ++i)
                if (b.sub[i].lo <= a && a < b.sub[i].hi) {
                    bucket_out = j;
                    return b.sub[i];
                }
        }
        throw std::logic_error("TimestampHeap: vi pham Invariant 1 (khong tim thay heap con)");
    }

   public:
    TimestampHeap() { B.reserve(64); }
    TimestampHeap(const TimestampHeap&) = delete;
    TimestampHeap& operator=(const TimestampHeap&) = delete;

    bool empty() const { return live == 0; }
    int size() const { return live; }
    std::size_t bytes_reserved() const { return ctx.pool.bytes_reserved(); }
    void clear() {
        B.clear();
        M.clear();
        S = 0;
        t = 0;
        live = 0;
        ctx.pool.reset();
    }

    Node* insert(int vertex, int key) {
        Node* x = ctx.pool.create(vertex, key, t);
        if (B.empty()) {
            B.emplace_back();
            M.push_back(kInf);
        }
        // Heap con mới (khoảng [t, t+1)) là heap MỚI nhất của B[0]
        Bucket& b0 = B[0];
        Sub& s = b0.sub[b0.count++];
        s.lo = t;
        s.hi = t + 1;
        s.root = typename Inner::Root();
        Inner::insert(ctx, s.root, x);
        ++t;
        ++live;
        if (key < M[0]) M[0] = key;

        // Gộp: khi B[j] có 3 heap con, meld 2 heap cũ nhất và đưa lên B[j+1]
        int j = 0;
        while (B[j].count == 3) {
            if (j + 1 == (int)B.size()) {
                B.emplace_back();
                M.push_back(kInf);
                if (B.size() > 63) throw std::length_error("TimestampHeap qua lon");
            }
            Bucket& b = B[j];
            Bucket& up = B[j + 1];
            Sub merged;
            merged.lo = b.sub[0].lo;
            merged.hi = b.sub[1].hi;
            merged.root = b.sub[0].root;
            Inner::meld(ctx, merged.root, b.sub[1].root);
            // up nhận heap con MỚI nhất của nó -> đặt ở cuối
            up.sub[up.count++] = merged;
            b.sub[0] = b.sub[2];
            b.count = 1;
            M[j] = bucket_min(j);
            M[j + 1] = bucket_min(j + 1);
            ++j;
        }
        recompute_bits_down_from(j);
        return x;
    }

    Node* decrease_key(Node* x, int key) {
        if (key >= x->key) return x;
        int j;
        Sub& s = locate(x->stamp, j);
        Inner::decrease_key(ctx, s.root, x, key);
        if (key < M[j]) {
            M[j] = key;
            // S[j] có thể bật lên; các bit thấp hơn chỉ có thể tắt
            recompute_bit(j);
            if (S >> j & 1) {
                for (int k = j - 1; k >= 0; --k) {
                    if (!(S >> k & 1)) continue;
                    if (M[j] < M[k])
                        S &= ~(1ULL << k);
                    else
                        break;
                }
            }
        }
        return x;
    }

    std::pair<int, int> extract_min() {
        if (live == 0) throw std::out_of_range("TimestampHeap: extract_min tren heap rong");
        int j = __builtin_ctzll(S);
        Bucket& b = B[j];
        int best = -1;
        for (int i = 0; i < b.count; ++i)
            if (!b.sub[i].root.empty() &&
                (best < 0 || b.sub[i].root.min_key() < b.sub[best].root.min_key()))
                best = i;
        Node* x = Inner::pop(ctx, b.sub[best].root);
        std::pair<int, int> res{x->key, x->vertex};
        ctx.pool.destroy(x);
        --live;
        M[j] = bucket_min(j);
        recompute_bits_down_from(j);
        return res;
    }

    // Kiểm tra bất biến (chỉ dùng trong test)
    bool check_invariants() const {
        int64_t expect_hi = t;
        for (int j = 0; j < (int)B.size(); ++j) {
            const Bucket& b = B[j];
            if (b.count < 0 || b.count > 2) return false;
            for (int i = b.count - 1; i >= 0; --i) {  // từ mới tới cũ
                const Sub& s = b.sub[i];
                if (s.hi != expect_hi || s.hi - s.lo != (int64_t)1 << j) return false;
                expect_hi = s.lo;
            }
            if (M[j] != bucket_min(j)) return false;
        }
        if (expect_hi != 0) return false;
        for (int j = 0; j < (int)B.size(); ++j) {
            bool want = M[j] != kInf;
            for (int k = j + 1; k < (int)B.size() && want; ++k)
                if (M[k] < M[j]) want = false;
            if (((S >> j) & 1) != (uint64_t)want) return false;
        }
        return true;
    }
};

}  // namespace tsheap

typedef tsheap::TimestampHeap<tsheap::FibInner> TimestampFibHeap;
typedef tsheap::TimestampHeap<tsheap::PairingInner> TimestampPairingHeap;

#endif  // TIMESTAMP_HEAP_H
