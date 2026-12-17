// Unit test không phụ thuộc thư viện ngoài. Chạy: ./unit_tests  (hoặc ctest)
// Nên build thêm một bản với -DENABLE_SANITIZERS=ON để bắt lỗi bộ nhớ.
#include <algorithm>
#include <functional>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "advanced_heaps.h"
#include "dijkstra.h"
#include "fibonacci_heap.h"
#include "node_pool.h"
#include "dary_heap.h"
#include "timestamp_heap.h"
#include "lapq.h"

using namespace std;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        ++g_checks;                                                         \
        if (!(cond)) {                                                      \
            ++g_failures;                                                   \
            cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #cond \
                 << "\n";                                                   \
        }                                                                   \
    } while (0)

typedef vector<tuple<int, int, int>> EdgeList;

// ---------------------------------------------------------------------------
// Tham chiếu: Bellman-Ford O(V*E) trên đồ thị vô hướng — đơn giản, dễ tin.
// ---------------------------------------------------------------------------
static vector<long long> reference_dist(int n, int s, const EdgeList& edges) {
    const long long BIG = (long long)4e18;
    vector<long long> d(n + 1, BIG);
    d[s] = 0;
    for (int it = 0; it < n; ++it) {
        bool changed = false;
        for (auto& e : edges) {
            int u = get<0>(e), v = get<1>(e), w = get<2>(e);
            if (d[u] != BIG && d[u] + w < d[v]) d[v] = d[u] + w, changed = true;
            if (d[v] != BIG && d[v] + w < d[u]) d[u] = d[v] + w, changed = true;
        }
        if (!changed) break;
    }
    for (auto& x : d)
        if (x == BIG) x = -1;
    return d;
}

static EdgeList random_graph(mt19937& rng, int n, int m, int max_w) {
    EdgeList e;
    for (int i = 0; i < m; ++i)
        e.emplace_back((int)(rng() % n) + 1, (int)(rng() % n) + 1,
                       (int)(rng() % (max_w + 1)));
    return e;
}

// Đường đi hợp lệ: bắt đầu s, kết thúc t, mỗi bước là một cạnh có thật và
// tổng trọng số (lấy cạnh nhỏ nhất giữa 2 đỉnh) đúng bằng total.
static bool valid_path(const vector<int>& path, int s, int t, int total,
                       const EdgeList& edges) {
    if (path.empty() || path.front() != s || path.back() != t) return false;
    map<pair<int, int>, int> best;
    for (auto& e : edges) {
        int u = get<0>(e), v = get<1>(e), w = get<2>(e);
        if (u == v) continue;
        auto k = make_pair(min(u, v), max(u, v));
        if (!best.count(k) || w < best[k]) best[k] = w;
    }
    long long sum = 0;
    for (size_t i = 1; i < path.size(); ++i) {
        auto k = make_pair(min(path[i - 1], path[i]), max(path[i - 1], path[i]));
        auto it = best.find(k);
        if (it == best.end()) return false;
        sum += it->second;
    }
    return sum == total;
}

// ---------------------------------------------------------------------------
// Kiểm thử ngẫu nhiên mọi heap dạng node (API thống nhất) so với std::multiset.
// Handle luôn được gán lại từ decrease_key (Hollow Heap đổi handle).
// ---------------------------------------------------------------------------
template <typename Heap, typename Node>
static void test_node_heap(const string& name, unsigned seed) {
    mt19937 rng(seed);
    for (int round = 0; round < 300; ++round) {
        Heap h;
        multiset<pair<int, int>> ref;  // (key, id)
        vector<Node*> handle;
        vector<int> key;
        vector<char> alive;
        int ops = 50 + rng() % 500;
        for (int op = 0; op < ops; ++op) {
            int r = rng() % 10;
            if (r < 4 || ref.empty()) {
                int id = (int)handle.size(), k = rng() % 1000;
                handle.push_back(h.insert(id, k));
                key.push_back(k);
                alive.push_back(1);
                ref.insert({k, id});
            } else if (r < 7) {
                int id = rng() % handle.size();
                if (!alive[id]) continue;
                // Gồm cả trường hợp key không đổi (delta = 0)
                int nk = key[id] - (int)(rng() % 50);
                ref.erase({key[id], id});
                key[id] = nk;
                ref.insert({nk, id});
                handle[id] = h.decrease_key(handle[id], nk);
            } else {
                auto kv = h.extract_min();
                CHECK(kv.first == ref.begin()->first);
                CHECK(key[kv.second] == kv.first);
                CHECK(alive[kv.second]);
                ref.erase({kv.first, kv.second});
                alive[kv.second] = 0;
                handle[kv.second] = nullptr;
            }
            CHECK(h.empty() == ref.empty());
            CHECK(h.size() == (int)ref.size());
        }
        // Rút hết: phải ra đúng thứ tự không giảm
        int last = -1000000000;
        while (!h.empty()) {
            auto kv = h.extract_min();
            CHECK(kv.first >= last);
            CHECK(kv.first == ref.begin()->first);
            last = kv.first;
            ref.erase({kv.first, kv.second});
        }
        CHECK(ref.empty());
    }
    // clear(): heap dùng lại được và không phình bộ nhớ qua nhiều truy vấn
    {
        Heap h;
        size_t cap = 0;
        for (int q = 0; q < 50; ++q) {
            h.clear();
            CHECK(h.empty() && h.size() == 0);
            vector<int> ks;
            for (int i = 0; i < 300; ++i) {
                int k = rng() % 1000;
                h.insert(i, k);
                ks.push_back(k);
            }
            sort(ks.begin(), ks.end());
            for (int k : ks) CHECK(h.extract_min().first == k);
            if (q == 0) cap = h.bytes_reserved();
            CHECK(h.bytes_reserved() == cap);
        }
    }
    bool threw = false;
    try {
        Heap e;
        e.extract_min();
    } catch (const out_of_range&) {
        threw = true;
    }
    CHECK(threw);
    cout << "[heap] " << name << " done\n";
}

// NodePool: tái sử dụng slot đã giải phóng, không xin thêm bộ nhớ.
static void test_node_pool() {
    struct N {
        int a, b;
        N* p;
        N(int x, int y) : a(x), b(y), p(nullptr) {}
    };
    NodePool<N> pool;
    vector<N*> v;
    for (int i = 0; i < 1000; ++i) v.push_back(pool.create(i, -i));
    size_t cap = pool.capacity();
    CHECK(pool.live_nodes() == 1000);
    for (int i = 0; i < 1000; ++i) CHECK(v[i]->a == i && v[i]->b == -i);
    for (N* p : v) pool.destroy(p);
    CHECK(pool.live_nodes() == 0);
    for (int i = 0; i < 1000; ++i) pool.create(i, i);
    CHECK(pool.capacity() == cap);
    CHECK(pool.peak_nodes() == 1000);
    pool.reset();  // giữ bộ nhớ, cấp phát lại từ đầu
    for (int i = 0; i < 1000; ++i) CHECK(pool.create(i, i)->a == i);
    CHECK(pool.capacity() == cap && pool.live_nodes() == 1000);

    // Heap tái sử dụng slot: chuỗi insert/extract xen kẽ với tối đa 10 phần
    // tử sống không được làm pool phình ra.
    PairingHeap h;
    for (int i = 0; i < 100000; ++i) {
        h.insert(i, i);
        if (h.size() > 10) h.extract_min();
    }
    CHECK(h.bytes_reserved() <= 64 * sizeof(PairingNode) * 2);
    cout << "[pool] NodePool done\n";
}

// Heap timestamp-optimal: kiểm tra Invariant 1 + bit S sau MỖI thao tác
template <typename H>
static void test_timestamp_invariants(const string& name) {
    mt19937 rng(77);
    for (int round = 0; round < 100; ++round) {
        H h;
        vector<typename H::Node*> handle;
        vector<int> key;
        vector<char> alive;
        for (int op = 0; op < 400; ++op) {
            int r = rng() % 10;
            if (r < 5 || h.empty()) {
                int k = rng() % 1000;
                handle.push_back(h.insert((int)handle.size(), k));
                key.push_back(k);
                alive.push_back(1);
            } else if (r < 7) {
                int id = rng() % handle.size();
                if (!alive[id]) continue;
                key[id] -= rng() % 100;
                handle[id] = h.decrease_key(handle[id], key[id]);
            } else {
                auto kv = h.extract_min();
                alive[kv.second] = 0;
            }
            CHECK(h.check_invariants());
        }
    }
    cout << "[heap] " << name << " invariants done\n";
}

static void test_dary_heap() {
    mt19937 rng(8);
    DaryHeap<4> h;
    multiset<pair<int, int>> ref;  // heap chỉ so key: kiểm key nhỏ nhất + cặp tồn tại
    auto pop_check = [&]() {
        auto x = h.pop();
        CHECK(x.first == ref.begin()->first);
        auto it = ref.find(x);
        CHECK(it != ref.end());
        if (it != ref.end()) ref.erase(it);
    };
    for (int i = 0; i < 20000; ++i) {
        if (rng() % 3 || ref.empty()) {
            int k = rng() % 5000;
            h.push(k, i);
            ref.insert({k, i});
        } else {
            pop_check();
        }
    }
    while (!ref.empty()) pop_check();
    CHECK(h.empty());
    cout << "[heap] 4-ary heap done\n";
}

// LAPQ: so với multiset ở cả 3 chế độ, với dự đoán tốt / nhiễu / đối nghịch.
static void test_lapq() {
    using namespace lapq;
    {  // BitTree pred so với set
        mt19937 rng(3);
        for (size_t n : {1u, 63u, 64u, 65u, 5000u, 300000u}) {
            BitTree t;
            t.init(n);
            set<int64_t> ref;
            for (int op = 0; op < 4000; ++op) {
                int64_t i = rng() % n;
                if (rng() % 2) t.set(i), ref.insert(i);
                else t.reset(i), ref.erase(i);
                int64_t q = rng() % n;
                auto it = ref.upper_bound(q);
                int64_t want = it == ref.begin() ? -1 : *prev(it);
                CHECK(t.pred(q) == want);
            }
        }
    }
    mt19937 rng(11);
    vector<int> train;
    for (int i = 0; i < 3000; ++i) train.push_back(rng() % 100000);
    Predictor bs(train, Predictor::BSEARCH), cdf(train, Predictor::CDF);
    vector<int> rev = train;  // dự đoán đối nghịch: hạng đảo ngược
    for (int& x : rev) x = 100000 - x;
    Predictor adv(rev, Predictor::BSEARCH);
    CHECK(bs(-5) == 0 && bs(1 << 30) == train.size());
    for (int mode = 0; mode < 5; ++mode) {
        LearnedPQ q(mode <= 2 ? LearnedPQ::PREDICT : mode == 3 ? LearnedPQ::FRONT : LearnedPQ::PLAIN);
        const Predictor* P = mode == 0 ? &bs : mode == 1 ? &cdf : &adv;
        if (mode <= 2) q.set_predictor(P);
        for (int round = 0; round < 3; ++round) {  // clear() rồi dùng lại
            multiset<int> ref;
            for (int op = 0; op < 6000; ++op) {
                if (rng() % 3 || ref.empty()) {
                    int k = rng() % 100000;
                    q.push(k, op);
                    ref.insert(k);
                } else {
                    CHECK(q.pop().first == *ref.begin());
                    ref.erase(ref.begin());
                }
                if (op % 500 == 0) CHECK(q.check());
            }
            CHECK(q.size() == ref.size());
            if (round < 2) {
                q.clear();
                CHECK(q.empty() && q.check());
            } else {
                while (!ref.empty()) {
                    CHECK(q.pop().first == *ref.begin());
                    ref.erase(ref.begin());
                }
                CHECK(q.empty() && q.check());
            }
        }
    }
    // Dự đoán hoàn hảo dùng ít so sánh hơn hẳn skip list thuần
    vector<int> keys(20000);
    for (int& k : keys) k = rng() % 1000000;
    Predictor perfect(keys, Predictor::BSEARCH);
    LearnedPQ a(LearnedPQ::PREDICT), b(LearnedPQ::PLAIN);
    a.set_predictor(&perfect);
    for (int k : keys) a.push(k, 0), b.push(k, 0);
    CHECK(a.comparisons() * 3 < b.comparisons());
    cout << "[heap] LAPQ done (cmps perfect=" << a.comparisons() << " plain=" << b.comparisons() << ")\n";
}

static void test_radix_heap() {
    mt19937 rng(99);
    for (int round = 0; round < 300; ++round) {
        RadixHeap h;
        multiset<int> ref;
        int last = 0;
        for (int op = 0; op < 400; ++op) {
            if (rng() % 2 || ref.empty()) {
                int k = last + (int)(rng() % 20);  // đơn điệu
                h.insert(op, k);
                ref.insert(k);
            } else {
                auto kv = h.extract_min();
                CHECK(kv.first == *ref.begin());
                ref.erase(ref.begin());
                last = kv.first;
            }
        }
    }
    // Ca hồi quy: key khác last ở bit 0 không được lẫn vào bucket 0
    {
        RadixHeap h;
        h.insert(0, 0);
        h.insert(1, 1);
        CHECK(h.extract_min().first == 0);
        CHECK(h.extract_min().first == 1);
    }
    bool threw = false;
    try {
        RadixHeap h;
        h.insert(0, 5);
        h.extract_min();
        h.insert(1, 3);  // vi phạm đơn điệu
    } catch (const logic_error&) {
        threw = true;
    }
    CHECK(threw);
    cout << "[heap] radix done\n";
}

static void test_min_heap() {
    mt19937 rng(5);
    MinHeap h;
    multiset<int> ref;
    for (int i = 0; i < 5000; ++i) {
        if (rng() % 3 || ref.empty()) {
            int k = rng() % 100000;
            h.push(k, i);
            ref.insert(k);
        } else {
            CHECK(h.pop().first == *ref.begin());
            ref.erase(ref.begin());
        }
    }
    while (!ref.empty()) {
        CHECK(h.pop().first == *ref.begin());
        ref.erase(ref.begin());
    }
    CHECK(h.empty());
    cout << "[heap] custom MinHeap done\n";
}

// ---------------------------------------------------------------------------
// Heapsort
// ---------------------------------------------------------------------------
static void test_heapsort() {
    mt19937 rng(42);
    vector<int> sizes = {0, 1, 2, 3, 7, 8, 100, 1000, 12345};
    for (int n : sizes) {
        for (int kind = 0; kind < 4; ++kind) {
            vector<int> v(n);
            for (int i = 0; i < n; ++i) {
                if (kind == 0) v[i] = (int)(rng() % 2000001) - 1000000;
                if (kind == 1) v[i] = i;            // đã sắp
                if (kind == 2) v[i] = n - i;        // ngược
                if (kind == 3) v[i] = rng() % 3;    // nhiều phần tử trùng
            }
            vector<int> a(n + 1);
            copy(v.begin(), v.end(), a.begin() + 1);
            heapsort_no_log(a);
            sort(v.begin(), v.end());
            CHECK(equal(v.begin(), v.end(), a.begin() + 1));
        }
    }
    // tao_heap phải tạo max-heap hợp lệ
    vector<int> a = {0, 5, 3, 17, 10, 84, 19, 6, 22, 9};
    tao_heap(a);
    for (size_t i = 2; i < a.size(); ++i) CHECK(a[i / 2] >= a[i]);
    cout << "[sort] heapsort done\n";
}

// ---------------------------------------------------------------------------
// Toàn bộ thuật toán đồ thị so với tham chiếu
// ---------------------------------------------------------------------------
static void test_all_algorithms() {
    mt19937 rng(2024);
    int cases = 0;
    for (int it = 0; it < 1500; ++it) {
        int n = 1 + rng() % 40;
        int m = rng() % (3 * n + 1);
        int max_w = (it % 3 == 0) ? 3 : (it % 3 == 1 ? 50 : 10000);
        EdgeList e = random_graph(rng, n, m, max_w);
        int s = 1 + rng() % n, t = 1 + rng() % n;
        CSRGraph g = build_csr(n, e);
        vector<long long> ref = reference_dist(n, s, e);

        // SSSP đầy đủ (t = -1) phải khớp mọi đỉnh
        {
            vector<int> dist, parent;
            Counters c;
            dijkstra_csr(n, s, -1, g, dist, parent, c);
            for (int v = 1; v <= n; ++v)
                CHECK((dist[v] == INF ? -1 : dist[v]) == ref[v]);
        }
        for (const string& name : algorithm_names()) {
            PathResult r = run_algorithm(name, n, s, t, g);
            if (r.total != ref[t]) {
                cerr << "  " << name << " n=" << n << " s=" << s << " t=" << t
                     << " got=" << r.total << " want=" << ref[t] << "\n";
            }
            CHECK(r.total == ref[t]);
            if (ref[t] < 0)
                CHECK(r.path.empty());
            else
                CHECK(valid_path(r.path, s, t, r.total, e));
        }
        ++cases;
    }
    cout << "[graph] " << algorithm_names().size() << " algorithms x " << cases
         << " random graphs done\n";
}

static void test_input_validation() {
    auto throws = [](function<void()> f) {
        try {
            f();
        } catch (const invalid_argument&) {
            return true;
        }
        return false;
    };
    CHECK(throws([] { build_csr(0, {}); }));
    CHECK(throws([] { build_csr(3, {make_tuple(1, 4, 1)}); }));
    CHECK(throws([] { build_csr(3, {make_tuple(0, 2, 1)}); }));
    CHECK(throws([] { build_csr(3, {make_tuple(1, 2, -1)}); }));
    CHECK(throws([] {
        build_csr(3, {make_tuple(1, 2, 600000000), make_tuple(2, 3, 600000000)});
    }));
    CSRGraph g = build_csr(3, {make_tuple(1, 2, 1)});
    CHECK(throws([&] { run_algorithm("csr", 3, 0, 1, g); }));
    CHECK(throws([&] { run_algorithm("csr", 3, 1, 4, g); }));
    CHECK(throws([&] { run_algorithm("khong_co", 3, 1, 2, g); }));
    // Khuyên bị bỏ qua
    CSRGraph loop = build_csr(2, {make_tuple(1, 1, 5), make_tuple(1, 2, 2)});
    CHECK(loop.to.size() == 2);
    cout << "[input] validation done\n";
}

int main() {
    test_min_heap();
    test_node_pool();
    test_node_heap<FibonacciHeap, FibNode>("fibonacci", 12345);
    test_node_heap<PairingHeap, PairingNode>("pairing", 23456);
    test_node_heap<HollowHeap, HollowNode>("hollow", 34567);
    test_node_heap<RelaxedHeap, RelaxedNode>("relaxed", 45678);
    test_node_heap<TimestampFibHeap, TimestampFibHeap::Node>("timestamp-fib", 56789);
    test_node_heap<TimestampPairingHeap, TimestampPairingHeap::Node>("timestamp-pairing", 67890);
    test_timestamp_invariants<TimestampFibHeap>("timestamp-fib");
    test_timestamp_invariants<TimestampPairingHeap>("timestamp-pairing");
    test_dary_heap();
    test_lapq();
    test_radix_heap();
    test_heapsort();
    test_input_validation();
    test_all_algorithms();

    cout << "\n" << g_checks << " checks, " << g_failures << " failures\n";
    return g_failures == 0 ? 0 : 1;
}
