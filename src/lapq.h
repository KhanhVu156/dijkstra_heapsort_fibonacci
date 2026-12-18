#ifndef LAPQ_H
#define LAPQ_H

// Learning-augmented priority queue với dự đoán hạng (rank predictions)
// theo Benomar & Coester, "Learning-Augmented Priority Queues", NeurIPS 2024,
// §3.3 (Algorithm 4 + Algorithm 2 ExpSearchInsertion).
//
//   * Q: skip list (p = 1/2), liên kết đôi ở MỌI tầng để tìm kiếm mũ được
//     cả hai chiều và để chèn tại một "ngón tay" mà không cần tìm từ đầu.
//   * T: cấu trúc tiền nhiệm (predecessor) trên miền hạng dự đoán [0, N).
//     Bài báo dùng cây vEB; ở đây dùng cây bitset 64-nhánh (độ sâu
//     ceil(log64 N) ≤ 4 với N ≤ 16M) — cùng vai trò, hằng số nhỏ hơn
//     nhiều trên CPU thực. Mỗi ô hạng giữ danh sách nút có cùng hạng dự đoán.
//
// Insert(u, R̂(u)): ŵ = phần tử có hạng dự đoán lớn nhất ≤ R̂(u) trong T,
// rồi tìm mũ trong Q bắt đầu từ ŵ (sang phải nếu ŵ ≤ u, sang trái nếu ŵ > u).
// ExtractMin: lấy nút đầu tiên của Q, gỡ khỏi T.
//
// Chế độ (Mode) để làm ablation:
//   PREDICT — đúng thuật toán của bài báo (cần R̂ từ Predictor).
//   FRONT   — không dự đoán, tìm mũ từ phần tử nhỏ nhất (finger = min).
//   PLAIN   — skip list thuần, tìm từ đầu ở tầng cao nhất.
//
// Mọi phép so sánh khoá được đếm (cmps) — đúng thước đo của bài báo —
// để đặt cạnh thời gian thực.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace lapq {

// ---------------------------------------------------------------------------
// Cây bitset 64-nhánh: set/reset/pred trong O(log64 N)
// ---------------------------------------------------------------------------
class BitTree {
    std::vector<std::vector<uint64_t>> lv;  // lv[0] = lá

   public:
    void init(size_t n) {
        lv.clear();
        size_t bits = std::max<size_t>(n, 1);
        do {
            size_t words = (bits + 63) / 64;
            lv.emplace_back(words, 0);
            bits = words;
        } while (bits > 1);
    }
    bool test(size_t i) const { return (lv[0][i >> 6] >> (i & 63)) & 1; }
    void set(size_t i) {
        for (auto& L : lv) {
            uint64_t& w = L[i >> 6];
            bool was = w != 0;
            w |= 1ULL << (i & 63);
            if (was) return;
            i >>= 6;
        }
    }
    void reset(size_t i) {
        for (auto& L : lv) {
            uint64_t& w = L[i >> 6];
            w &= ~(1ULL << (i & 63));
            if (w) return;
            i >>= 6;
        }
    }
    // Chỉ số lớn nhất ≤ i đang bật, hoặc -1.
    int64_t pred(int64_t i) const {
        size_t k = 0;
        int64_t idx = i;
        for (;;) {
            if (idx < 0) return -1;
            uint64_t word = lv[k][idx >> 6] & (~0ULL >> (63 - (idx & 63)));
            if (word) {
                idx = (idx & ~63LL) | (63 - __builtin_clzll(word));
                break;
            }
            if (k + 1 == lv.size()) return -1;
            idx = (idx >> 6) - 1;
            ++k;
        }
        while (k > 0) {
            --k;
            idx = idx * 64 + 63 - __builtin_clzll(lv[k][idx]);
        }
        return idx;
    }
};

// ---------------------------------------------------------------------------
// Bộ dự đoán hạng khoá (key-rank predictions, §6.2 của bài báo):
// lấy toàn bộ khoá đã chèn trong một lần chạy Dijkstra "huấn luyện" D̂;
// R̂(d) = r(d, D̂).
//   BSEARCH — đúng như bài báo: lower_bound trên D̂ đã sắp xếp, O(log |D̂|).
//   CDF     — CDF gộp thùng đều theo khoá, O(1); độ phân giải kém hơn.
// Chi phí tính R̂ được tính vào thời gian chạy (bài báo không tính).
// ---------------------------------------------------------------------------
class Predictor {
   public:
    enum Kind { BSEARCH, CDF };

    // full_size > 0 (chỉ BSEARCH): keys là phần đầu đã cắt của một tập D̂ có
    // full_size phần tử — mọi khoá bị bỏ đều lớn hơn mọi khoá sẽ được hỏi, nên
    // R̂(d) và domain() giữ nguyên như khi dùng D̂ đầy đủ (tiết kiệm bộ nhớ).
    Predictor(std::vector<int> keys, Kind kind, size_t full_size = 0) : kind_(kind) {
        if (full_size && kind != BSEARCH) throw std::logic_error("Predictor: cat chi cho BSEARCH");
        if (keys.empty() && !full_size) keys.push_back(0);
        std::sort(keys.begin(), keys.end());
        sorted_ = std::move(keys);
        sorted_.shrink_to_fit();
        domain_ = (full_size ? full_size : sorted_.size()) + 1;
        if (kind_ == CDF) {
            int64_t maxk = std::max(sorted_.back(), 1);
            nb_ = sorted_.size();
            // b(k) = k * nb / (maxk + 1), tính bằng nhân + dịch 32 bit
            mul_ = (uint64_t)((((unsigned __int128)nb_) << 32) / (uint64_t)(maxk + 1));
            cum_.assign(nb_ + 1, 0);
            size_t j = 0;
            for (size_t b = 0; b <= nb_; ++b) {
                // số khoá < điểm bắt đầu thùng b
                while (j < sorted_.size() && bucket(sorted_[j]) < b) ++j;
                cum_[b] = (uint32_t)j;
            }
        }
    }
    size_t domain() const { return domain_; }
    size_t train_size() const { return sorted_.size(); }

    size_t operator()(int key) const {
        if (kind_ == BSEARCH)
            return (size_t)(std::lower_bound(sorted_.begin(), sorted_.end(), key) - sorted_.begin());
        size_t b = bucket(key);
        return b >= nb_ ? sorted_.size() : cum_[b];
    }

   private:
    size_t bucket(int key) const { return (size_t)(((uint64_t)(uint32_t)key * mul_) >> 32); }
    Kind kind_;
    std::vector<int> sorted_;
    std::vector<uint32_t> cum_;
    size_t domain_ = 1, nb_ = 0;
    uint64_t mul_ = 0;
};

// ---------------------------------------------------------------------------
// Skip list + T
// ---------------------------------------------------------------------------
class LearnedPQ {
   public:
    enum Mode { PREDICT, FRONT, PLAIN };
    static constexpr int MAXH = 32;

    explicit LearnedPQ(Mode mode = PLAIN) : mode_(mode) { head_ = make_head(); }
    ~LearnedPQ() {
        for (char* c : chunks_) ::operator delete(c);
        ::operator delete(head_);
    }
    LearnedPQ(const LearnedPQ&) = delete;
    LearnedPQ& operator=(const LearnedPQ&) = delete;

    // Gắn bộ dự đoán (chế độ PREDICT). Có thể đổi giữa các truy vấn.
    void set_predictor(const Predictor* p) {
        if (!empty()) throw std::logic_error("LearnedPQ: doi predictor khi con phan tu");
        pred_ = p;
        if (!p) return;
        domain_ = p->domain();
        // clear() gỡ mọi slot nên tree_/slot_head_ luôn trống giữa các truy vấn:
        // chỉ cấp phát lại khi cần lớn hơn (không trả O(domain) mỗi truy vấn).
        if (domain_ > capacity_) {
            capacity_ = domain_;
            tree_.init(capacity_);
            slot_head_.assign(capacity_, nullptr);
        }
    }

    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }
    uint64_t comparisons() const { return cmps_; }
    void reset_comparisons() { cmps_ = 0; }

    void clear() {
        Node* x = nx(head_, 0);
        while (x) {
            Node* nxt = nx(x, 0);
            if (mode_ == PREDICT) slot_unlink(x);
            free_node(x);
            x = nxt;
        }
        for (int l = 0; l < MAXH; ++l) nx(head_, l) = nullptr;
        maxh_ = 1;
        size_ = 0;
    }

    void push(int key, int v) {
        int h = random_height();
        Node* u = alloc_node(h);
        u->key = key;
        u->v = v;
        Node* upd[MAXH];
        int known;  // upd[0..known-1] đã xác định
        Node* start = nullptr;
        if (mode_ == PREDICT) {
            if (!pred_) throw std::logic_error("LearnedPQ: PREDICT can predictor");
            size_t r = (*pred_)(key);
            if (r >= domain_) r = domain_ - 1;
            u->slot = (uint32_t)r;
            int64_t s = tree_.pred((int64_t)r);
            if (s >= 0) start = slot_head_[s];
            else start = nx(head_, 0);  // không có ai hạng ≤ r: bắt đầu từ min
        } else if (mode_ == FRONT) {
            start = nx(head_, 0);
        }
        known = start ? finger_search(start, key, upd) : head_search(key, upd);
        // Các tầng trên mức đã biết: lùi theo tầng dưới tới nút đủ cao.
        for (int l = known; l < h; ++l) {
            Node* x = upd[l - 1];
            while (x->h <= l) x = pv(x, l - 1);
            upd[l] = x;
        }
        for (int l = 0; l < h; ++l) {
            Node* p = upd[l];
            Node* n = nx(p, l);
            nx(u, l) = n;
            pv(u, l) = p;
            nx(p, l) = u;
            if (n) pv(n, l) = u;
        }
        if (h > maxh_) maxh_ = h;
        if (mode_ == PREDICT) slot_link(u);
        ++size_;
    }

    std::pair<int, int> pop() {
        Node* u = nx(head_, 0);
        if (!u) throw std::out_of_range("LearnedPQ: pop tren hang doi rong");
        for (int l = 0; l < u->h; ++l) {  // u đứng đầu ở mọi tầng của nó
            Node* n = nx(u, l);
            nx(head_, l) = n;
            if (n) pv(n, l) = head_;
        }
        if (mode_ == PREDICT) slot_unlink(u);
        std::pair<int, int> r{u->key, u->v};
        free_node(u);
        --size_;
        return r;
    }

    // Kiểm tra bất biến (dùng trong test).
    bool check() const {
        size_t cnt = 0;
        for (int l = 0; l < MAXH; ++l) {
            const Node* p = head_;
            const Node* x = nx(head_, l);
            while (x) {
                if (x->h <= l || pv(x, l) != p) return false;
                if (p != head_ && p->key > x->key) return false;
                if (l == 0) ++cnt;
                p = x;
                x = nx(x, l);
            }
        }
        if (cnt != size_) return false;
        if (mode_ == PREDICT) {
            for (const Node* x = nx(head_, 0); x; x = nx(x, 0)) {
                if (!tree_.test(x->slot)) return false;
                bool found = false;
                for (const Node* y = slot_head_[x->slot]; y; y = y->snext) found |= (y == x);
                if (!found) return false;
            }
        }
        return true;
    }

   private:
    struct Node {
        int key;
        int v;
        uint32_t slot;
        int h;
        Node* snext;  // danh sách cùng hạng dự đoán
        Node* sprev;
        Node* link[1];  // link[2l] = next tầng l, link[2l+1] = prev tầng l
    };
    static Node*& nx(Node* x, int l) { return x->link[2 * l]; }
    static Node*& pv(Node* x, int l) { return x->link[2 * l + 1]; }
    static Node* nx(const Node* x, int l) { return x->link[2 * l]; }
    static Node* pv(const Node* x, int l) { return x->link[2 * l + 1]; }
    static size_t node_bytes(int h) {
        return offsetof(Node, link) + sizeof(Node*) * 2 * (size_t)h;
    }

    Node* make_head() {
        Node* x = (Node*)::operator new(node_bytes(MAXH));
        std::memset((void*)x, 0, node_bytes(MAXH));
        x->h = MAXH;
        return x;
    }

    int random_height() {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 7;
        rng_ ^= rng_ << 17;
        int h = 1 + __builtin_ctzll(rng_ | (1ULL << (MAXH - 1)));
        return h;
    }

    // Cấp phát theo chiều cao, danh sách rỗi riêng cho mỗi h.
    Node* alloc_node(int h) {
        Node*& fl = free_[h];
        if (fl) {
            Node* x = fl;
            fl = x->snext;
            x->h = h;
            return x;
        }
        size_t need = (node_bytes(h) + 15) & ~size_t(15);
        if (arena_left_ < need) {
            size_t sz = std::max<size_t>(need, size_t(1) << 20);
            char* c = (char*)::operator new(sz);
            chunks_.push_back(c);
            arena_ = c;
            arena_left_ = sz;
        }
        Node* x = (Node*)arena_;
        arena_ += need;
        arena_left_ -= need;
        x->h = h;
        return x;
    }
    void free_node(Node* x) {
        x->snext = free_[x->h];
        free_[x->h] = x;
    }

    void slot_link(Node* u) {
        Node*& hd = slot_head_[u->slot];
        if (!hd) tree_.set(u->slot);
        u->sprev = nullptr;
        u->snext = hd;
        if (hd) hd->sprev = u;
        hd = u;
    }
    void slot_unlink(Node* u) {
        if (u->sprev) u->sprev->snext = u->snext;
        else slot_head_[u->slot] = u->snext;
        if (u->snext) u->snext->sprev = u->sprev;
        if (!slot_head_[u->slot]) tree_.reset(u->slot);
    }

    bool le(const Node* x, int key) {  // x->key ≤ key (x != head)
        ++cmps_;
        return x->key <= key;
    }

    // Tìm từ đầu ở tầng cao nhất đang dùng. Trả về số tầng đã điền upd.
    int head_search(int key, Node** upd) {
        Node* x = head_;
        for (int l = maxh_ - 1; l >= 0; --l) {
            Node* n;
            while ((n = nx(x, l)) && le(n, key)) x = n;
            upd[l] = x;
        }
        return maxh_;
    }

    // Algorithm 2 (ExpSearchInsertion), hai chiều. Trả về số tầng đã điền upd.
    int finger_search(Node* w, int key, Node** upd) {
        Node* x;
        int top;
        if (le(w, key)) {
            // Bottom-up sang phải: nhảy ở tầng cao nhất của nút hiện tại.
            Node* n;
            while ((n = nx(w, w->h - 1)) && le(n, key)) w = n;
            x = w;
            top = w->h - 1;
        } else {
            // Sang trái: w > key; lùi ở tầng cao nhất tới khi gặp nút ≤ key.
            for (;;) {
                Node* p = pv(w, w->h - 1);
                if (p != head_ && !le(p, key)) w = p;
                else break;
            }
            top = w->h - 1;
            x = pv(w, top);  // head hoặc ≤ key; cao ≥ top+1
        }
        for (int l = top; l >= 0; --l) {  // Top-down
            Node* n;
            while ((n = nx(x, l)) && le(n, key)) x = n;
            upd[l] = x;
        }
        return top + 1;
    }

    Mode mode_;
    const Predictor* pred_ = nullptr;
    Node* head_;
    int maxh_ = 1;
    size_t size_ = 0;
    uint64_t rng_ = 0x9E3779B97F4A7C15ULL;
    uint64_t cmps_ = 0;
    // T
    BitTree tree_;
    std::vector<Node*> slot_head_;
    size_t domain_ = 0, capacity_ = 0;
    // bộ nhớ
    Node* free_[MAXH + 1] = {};
    std::vector<char*> chunks_;
    char* arena_ = nullptr;
    size_t arena_left_ = 0;
};

}  // namespace lapq

#endif
