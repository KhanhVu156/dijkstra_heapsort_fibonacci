// ===========================================================================
// bench_sssp — RQ2: đo THỜI GIAN THẬT của Dijkstra với các hàng đợi ưu tiên
// trên đồ thị có hướng (DIMACS / SNAP / tổng hợp), có thể đổi trọng số.
//
// Workload:
//   sssp   : Dijkstra đầy đủ từ Q nguồn ngẫu nhiên.
//   local  : dừng sau khi chốt L đỉnh (mô phỏng witness search của
//            Contraction Hierarchies / truy vấn cục bộ), Q nguồn.
//
// Phương pháp đo:
//   - Một đối tượng heap được dùng lại cho mọi truy vấn qua clear() (giữ bộ
//     nhớ), mảng dist/handle được reset theo danh sách đỉnh đã chạm.
//   - R lần lặp; mỗi lần lặp đảo ngẫu nhiên thứ tự các heap.
//   - Đối chiếu: tổng khoảng cách các đỉnh đã chốt (không phụ thuộc cách phá
//     hoà) phải giống nhau ở mọi heap; khác -> thoát với mã 3.
//
// Ví dụ:
//   bench_sssp --dimacs data/raw/USA-road-d.NY.gr.gz --name NY
//              --workload local --settle 1024 --queries 2000 --reps 5
//              --outdir results/rq2
// ===========================================================================
#include <sys/stat.h>

#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <type_traits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "advanced_heaps.h"
#include "dary_heap.h"
#include "dijkstra.h"
#include "fibonacci_heap.h"
#include "graph_io.h"
#include "lapq.h"
#include "timestamp_heap.h"

using namespace std;

struct QueryStats {
    int64_t pops = 0, pushes = 0, settled = 0;
    int64_t checksum = 0;  // Σ dist của các đỉnh đã chốt
    int64_t cmps = 0;      // số phép so sánh khoá (chỉ heap có đếm)
};

// Phát hiện hook tùy chọn của PQ (C++17 detection idiom)
template <typename T, typename = void>
struct has_begin_query : false_type {};
template <typename T>
struct has_begin_query<T, void_t<decltype(declval<T&>().begin_query(0))>> : true_type {};
template <typename T, typename = void>
struct has_comparisons : false_type {};
template <typename T>
struct has_comparisons<T, void_t<decltype(declval<T&>().comparisons())>> : true_type {};

struct Workspace {
    vector<int> dist;
    vector<char> done;
    vector<int32_t> touched;
    explicit Workspace(int n) : dist(n, INT_MAX), done(n, 0) { touched.reserve(1024); }
    void reset() {
        for (int32_t v : touched) dist[v] = INT_MAX, done[v] = 0;
        touched.clear();
    }
    void touch(int32_t v) {
        if (dist[v] == INT_MAX) touched.push_back(v);
    }
};

[[noreturn]] static void overflow() {
    cerr << "LOI: khoang cach vuot int32 — giam trong so hoac dung h nho hon\n";
    exit(4);
}

// ---------------------------------------------------------------------------
// Dijkstra với heap có decrease_key (handle được trả về từ insert)
// ---------------------------------------------------------------------------
template <typename H>
struct DkRunner {
    typedef decltype(declval<H&>().insert(0, 0)) Handle;
    H heap;
    vector<Handle> handle;
    explicit DkRunner(int n) : handle(n, nullptr) {}

    QueryStats run(const DiGraph& g, int32_t s, int64_t limit, Workspace& w) {
        QueryStats st;
        heap.clear();
        w.touch(s);
        w.dist[s] = 0;
        handle[s] = heap.insert(s, 0);
        st.pushes++;
        while (!heap.empty()) {
            auto kv = heap.extract_min();
            int32_t u = kv.second;
            st.pops++;
            handle[u] = nullptr;
            w.done[u] = 1;
            st.settled++;
            st.checksum += kv.first;
            if (st.settled >= limit) break;
            int du = kv.first;
            for (int64_t i = g.offset[u]; i < g.offset[u + 1]; ++i) {
                int32_t v = g.head[i];
                if (w.done[v]) continue;
                int64_t nd = (int64_t)du + g.weight[i];
                if (nd >= INT_MAX) overflow();
                if (nd < w.dist[v]) {
                    w.touch(v);
                    w.dist[v] = (int)nd;
                    if (handle[v] == nullptr) {
                        handle[v] = heap.insert(v, (int)nd);
                        st.pushes++;
                    } else {
                        handle[v] = heap.decrease_key(handle[v], (int)nd);
                    }
                }
            }
        }
        // Handle của các phần tử còn trong heap trở nên vô hiệu sau clear()
        for (int32_t v : w.touched) handle[v] = nullptr;
        return st;
    }
};

// ---------------------------------------------------------------------------
// Dijkstra lazy deletion (heap chỉ cần push/pop)
// ---------------------------------------------------------------------------
template <typename PQ>
struct LazyRunner {
    PQ pq;
    explicit LazyRunner(int) {}

    QueryStats run(const DiGraph& g, int32_t s, int64_t limit, Workspace& w) {
        QueryStats st;
        pq.clear();
        if constexpr (has_begin_query<PQ>::value) pq.begin_query(s);
        uint64_t c0 = 0;
        if constexpr (has_comparisons<PQ>::value) c0 = pq.comparisons();
        w.touch(s);
        w.dist[s] = 0;
        pq.push(0, s);
        st.pushes++;
        while (!pq.empty()) {
            auto kv = pq.pop();
            st.pops++;
            int d = kv.first;
            int32_t u = kv.second;
            if (w.done[u] || d > w.dist[u]) continue;
            w.done[u] = 1;
            st.settled++;
            st.checksum += d;
            if (st.settled >= limit) break;
            for (int64_t i = g.offset[u]; i < g.offset[u + 1]; ++i) {
                int32_t v = g.head[i];
                if (w.done[v]) continue;
                int64_t nd = (int64_t)d + g.weight[i];
                if (nd >= INT_MAX) overflow();
                if (nd < w.dist[v]) {
                    w.touch(v);
                    w.dist[v] = (int)nd;
                    pq.push((int)nd, v);
                    st.pushes++;
                }
            }
        }
        if constexpr (has_comparisons<PQ>::value) st.cmps = (int64_t)(pq.comparisons() - c0);
        return st;
    }
};

// Adapter: giao diện push/pop/clear cho các cấu trúc khác
struct BinaryMinHeapPQ {  // MinHeap tự chế của dự án (dùng trong "csr")
    MinHeap h;
    void clear() { h.clear(); }
    bool empty() const { return h.empty(); }
    void push(int k, int v) { h.push(k, v); }
    pair<int, int> pop() { return h.pop(); }
};
struct StdHeapPQ {  // std::push_heap/pop_heap (= std::priority_queue) có clear()
    vector<pair<int, int>> a;
    void clear() { a.clear(); }
    bool empty() const { return a.empty(); }
    void push(int k, int v) {
        a.emplace_back(k, v);
        push_heap(a.begin(), a.end(), greater<pair<int, int>>());
    }
    pair<int, int> pop() {
        pop_heap(a.begin(), a.end(), greater<pair<int, int>>());
        auto x = a.back();
        a.pop_back();
        return x;
    }
};
struct RadixPQ {
    RadixHeap h;
    void clear() { h.clear(); }
    bool empty() const { return h.empty(); }
    void push(int k, int v) { h.insert(v, k); }
    pair<int, int> pop() { return h.extract_min(); }
};
// Pairing heap KHÔNG dùng decrease_key: theo Iacono (2000) có tính chất
// working-set — ứng viên "rẻ" cho beyond-worst-case.
struct PairingLazyPQ {
    PairingHeap h;
    void clear() { h.clear(); }
    bool empty() const { return h.empty(); }
    void push(int k, int v) { h.insert(v, k); }
    pair<int, int> pop() { return h.extract_min(); }
};

// Binary heap đếm số phép so sánh (để so với LAPQ theo thước đo của bài báo).
// Thời gian của heap này KHÔNG dùng để so sánh (có chi phí đếm).
struct CountingBinaryPQ {
    vector<pair<int, int>> a;
    uint64_t c = 0;
    struct Cmp {
        uint64_t* c;
        bool operator()(const pair<int, int>& x, const pair<int, int>& y) const {
            ++*c;
            return x.first > y.first;
        }
    };
    void clear() { a.clear(); }
    bool empty() const { return a.empty(); }
    uint64_t comparisons() const { return c; }
    void push(int k, int v) {
        a.emplace_back(k, v);
        push_heap(a.begin(), a.end(), Cmp{&c});
    }
    pair<int, int> pop() {
        pop_heap(a.begin(), a.end(), Cmp{&c});
        auto x = a.back();
        a.pop_back();
        return x;
    }
};

// Dial (bucket queue vòng, C+1 thùng) — chỉ khi trọng số tối đa C nhỏ.
struct DialPQ {
    static int32_t C;  // đặt trong main trước khi tạo
    vector<vector<pair<int, int>>> b;
    vector<uint32_t> used;  // thùng đã nhận phần tử từ lần clear() trước
    size_t cur = 0, cnt = 0;
    bool fresh = true;  // chỉ đặt cur theo khoá đầu tiên ngay sau clear();
                        // khi rỗng giữa truy vấn, cur vẫn là thùng của khoá vừa pop
    DialPQ() : b((size_t)C + 1) {}
    // Chỉ dọn các thùng đã dùng: O(số lần push) thay vì O(C) mỗi truy vấn.
    void clear() {
        for (uint32_t i : used) b[i].clear();
        used.clear();
        cnt = 0, fresh = true;
    }
    bool empty() const { return cnt == 0; }
    void push(int k, int v) {
        if (fresh) cur = (size_t)k % b.size(), fresh = false;
        auto& bk = b[(size_t)k % b.size()];
        if (bk.empty()) used.push_back((uint32_t)((size_t)k % b.size()));
        bk.emplace_back(k, v);
        ++cnt;
    }
    pair<int, int> pop() {
        while (b[cur].empty()) cur = cur + 1 == b.size() ? 0 : cur + 1;
        auto x = b[cur].back();
        b[cur].pop_back();
        --cnt;
        return x;
    }
};
int32_t DialPQ::C = 1;

// LAPQ (Benomar & Coester 2024). Bộ dự đoán dùng chung, đặt trong main.
struct LapqShared {
    unique_ptr<lapq::Predictor> bsearch, cdf;
    map<int32_t, unique_ptr<lapq::Predictor>> oracle;  // theo nguồn truy vấn
};
static LapqShared g_lapq;

template <int KIND>  // 0 = bsearch, 1 = cdf, 2 = oracle, 3 = front, 4 = plain
struct LapqPQ {
    lapq::LearnedPQ q;
    LapqPQ()
        : q(KIND == 3 ? lapq::LearnedPQ::FRONT
                      : KIND == 4 ? lapq::LearnedPQ::PLAIN : lapq::LearnedPQ::PREDICT) {}
    void begin_query(int32_t s) {
        if constexpr (KIND == 0) q.set_predictor(g_lapq.bsearch.get());
        if constexpr (KIND == 1) q.set_predictor(g_lapq.cdf.get());
        if constexpr (KIND == 2) {
            auto it = g_lapq.oracle.find(s);
            if (it == g_lapq.oracle.end()) throw logic_error("lapq_oracle: thieu du doan cho nguon");
            q.set_predictor(it->second.get());
        }
    }
    void clear() { q.clear(); }
    bool empty() const { return q.empty(); }
    uint64_t comparisons() const { return q.comparisons(); }
    void push(int k, int v) { q.push(k, v); }
    pair<int, int> pop() { return q.pop(); }
};

// Các khoá được chèn trong một lần Dijkstra lazy đầy đủ từ s (dữ liệu huấn luyện).
// Nếu cutoff_limit > 0: *d_limit = khoảng cách của đỉnh được chốt thứ cutoff_limit
// (INT_MAX nếu không đủ đỉnh).
static vector<int> collect_keys(const DiGraph& g, int32_t s, int64_t cutoff_limit = 0,
                                int* d_limit = nullptr) {
    vector<int> dist(g.n, INT_MAX), keys;
    int64_t nsettled = 0;
    if (d_limit) *d_limit = INT_MAX;
    DaryHeap<4> pq;
    dist[s] = 0;
    pq.push(0, s);
    keys.push_back(0);
    while (!pq.empty()) {
        auto kv = pq.pop();
        int d = kv.first, u = kv.second;
        if (d > dist[u]) continue;
        if (d_limit && ++nsettled == cutoff_limit) *d_limit = d;
        for (int64_t i = g.offset[u]; i < g.offset[u + 1]; ++i) {
            int32_t v = g.head[i];
            int64_t nd = (int64_t)d + g.weight[i];
            if (nd >= INT_MAX) overflow();
            if (nd < dist[v]) {
                dist[v] = (int)nd;
                pq.push((int)nd, v);
                keys.push_back((int)nd);
            }
        }
    }
    return keys;
}

// ---------------------------------------------------------------------------
struct HeapEntry {
    string name, model;
    function<QueryStats(const DiGraph&, int32_t, int64_t, Workspace&)> run;
};

template <typename R>
static HeapEntry make_entry(const string& name, const string& model, int n) {
    // Khởi tạo trễ: chỉ heap được chọn mới cấp phát (Dial có thể rất lớn).
    auto holder = make_shared<shared_ptr<R>>();
    return {name, model, [holder, n](const DiGraph& g, int32_t s, int64_t lim, Workspace& w) {
                if (!*holder) *holder = make_shared<R>(n);
                return (*holder)->run(g, s, lim, w);
            }};
}

static vector<HeapEntry> all_heaps(int n) {
    return {
        make_entry<LazyRunner<BinaryMinHeapPQ>>("binary_csr", "lazy", n),
        make_entry<LazyRunner<DaryHeap<2>>>("binary", "lazy", n),
        make_entry<LazyRunner<DaryHeap<4>>>("dary4", "lazy", n),
        make_entry<LazyRunner<StdHeapPQ>>("stdpq", "lazy", n),
        make_entry<LazyRunner<RadixPQ>>("radix", "lazy", n),
        make_entry<LazyRunner<PairingLazyPQ>>("pairing_lazy", "lazy", n),
        make_entry<DkRunner<PairingHeap>>("pairing", "dk", n),
        make_entry<DkRunner<FibonacciHeap>>("fib", "dk", n),
        make_entry<DkRunner<HollowHeap>>("hollow", "dk", n),
        make_entry<DkRunner<RelaxedHeap>>("relaxed", "dk", n),
        make_entry<DkRunner<TimestampFibHeap>>("ts_fib", "dk", n),
        make_entry<DkRunner<TimestampPairingHeap>>("ts_pairing", "dk", n),
        make_entry<LazyRunner<DialPQ>>("dial", "lazy", n),
        make_entry<LazyRunner<CountingBinaryPQ>>("binary_cnt", "lazy", n),
        make_entry<LazyRunner<LapqPQ<0>>>("lapq_bsearch", "lazy", n),
        make_entry<LazyRunner<LapqPQ<1>>>("lapq_cdf", "lazy", n),
        make_entry<LazyRunner<LapqPQ<2>>>("lapq_oracle", "lazy", n),
        make_entry<LazyRunner<LapqPQ<3>>>("lapq_front", "lazy", n),
        make_entry<LazyRunner<LapqPQ<4>>>("lapq_plain", "lazy", n),
    };
}

// ---------------------------------------------------------------------------
static bool file_exists(const string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0;
}
static void ensure_dir(const string& dir) {
    for (size_t i = 1; i <= dir.size(); ++i)
        if (i == dir.size() || dir[i] == '/') {
            string part = dir.substr(0, i);
            if (!file_exists(part) && mkdir(part.c_str(), 0755) != 0 && !file_exists(part))
                throw runtime_error("Khong tao duoc thu muc " + part);
        }
}

static void usage() {
    cerr << "Dung: bench_sssp (--dimacs F | --edges F [--undirected] | --grid R C | --gnm N M |"
            " --rgg N K | --comb T R) [--maxw W] [--name L] [--family F]\n"
            "  [--reweight MODE --rw-p P --rw-h H --rw-scale S --weights-label L]\n"
            "  [--workload sssp|local] [--settle L] [--queries Q] [--reps R] [--seed S]\n"
            "  [--heaps a,b,c] [--outdir DIR]\n";
    exit(2);
}

int main(int argc, char** argv) {
    string dimacs, edges, name, family = "unknown", rw_mode = "real", weights_label;
    string workload = "sssp", heaps_arg, outdir = ".";
    bool undirected = false;
    int grid_r = 0, grid_c = 0, rgg_k = 0, reps = 5, comb_t = 0, comb_r = 0;
    int64_t gnm_n = 0, gnm_m = 0, rgg_n = 0, settle = 0, queries = 10;
    int32_t maxw = 1000;
    uint64_t seed = 1;
    double rw_p = 0.01, rw_h = 0, rw_scale = 0;
    for (int i = 1; i < argc; ++i) {
        string a = argv[i];
        auto need = [&](int k) {
            if (i + k >= argc) usage();
        };
        if (a == "--dimacs") need(1), dimacs = argv[++i];
        else if (a == "--edges") need(1), edges = argv[++i];
        else if (a == "--undirected") undirected = true;
        else if (a == "--grid") need(2), grid_r = atoi(argv[++i]), grid_c = atoi(argv[++i]);
        else if (a == "--gnm") need(2), gnm_n = atoll(argv[++i]), gnm_m = atoll(argv[++i]);
        else if (a == "--rgg") need(2), rgg_n = atoll(argv[++i]), rgg_k = atoi(argv[++i]);
        else if (a == "--comb") need(2), comb_t = atoi(argv[++i]), comb_r = atoi(argv[++i]);
        else if (a == "--maxw") need(1), maxw = atoi(argv[++i]);
        else if (a == "--name") need(1), name = argv[++i];
        else if (a == "--family") need(1), family = argv[++i];
        else if (a == "--reweight") need(1), rw_mode = argv[++i];
        else if (a == "--rw-p") need(1), rw_p = atof(argv[++i]);
        else if (a == "--rw-h") need(1), rw_h = atof(argv[++i]);
        else if (a == "--rw-scale") need(1), rw_scale = atof(argv[++i]);
        else if (a == "--weights-label") need(1), weights_label = argv[++i];
        else if (a == "--workload") need(1), workload = argv[++i];
        else if (a == "--settle") need(1), settle = atoll(argv[++i]);
        else if (a == "--queries") need(1), queries = atoll(argv[++i]);
        else if (a == "--reps") need(1), reps = atoi(argv[++i]);
        else if (a == "--seed") need(1), seed = strtoull(argv[++i], nullptr, 10);
        else if (a == "--heaps") need(1), heaps_arg = argv[++i];
        else if (a == "--outdir") need(1), outdir = argv[++i];
        else usage();
    }
    if (workload != "sssp" && workload != "local") usage();
    if (workload == "local" && settle < 1) usage();
    if (queries < 1 || reps < 1) usage();

    DiGraph g;
    string weights;
    try {
        if (!dimacs.empty()) g = read_dimacs(dimacs);
        else if (!edges.empty()) g = read_edge_list(edges, undirected, maxw, seed);
        else if (grid_r > 0) g = gen_grid(grid_r, grid_c, maxw, seed);
        else if (gnm_n > 0) g = gen_gnm((int32_t)gnm_n, gnm_m, maxw, seed);
        else if (rgg_n > 0) g = gen_rgg_knn((int32_t)rgg_n, rgg_k, seed);
        else if (comb_t > 0) g = gen_comb(comb_t, comb_r);
        else usage();
        if (!name.empty()) g.name = name;
        weights = reweight(g, rw_mode, rw_p, rw_h, rw_scale, seed + 7777);
        if (!weights_label.empty()) weights = weights_label;
        ensure_dir(outdir);
    } catch (const exception& e) {
        cerr << "LOI: " << e.what() << "\n";
        return 1;
    }
    int64_t limit = workload == "sssp" ? INT64_MAX : settle;

    vector<HeapEntry> heaps = all_heaps(g.n);
    // Mặc định: 12 heap của RQ2 (không gồm dial/binary_cnt/lapq_*).
    if (heaps_arg.empty()) heaps.resize(12);
    else {
        vector<HeapEntry> sel;
        size_t pos = 0;
        while (pos <= heaps_arg.size()) {
            size_t e = heaps_arg.find(',', pos);
            string h = heaps_arg.substr(pos, e == string::npos ? string::npos : e - pos);
            auto it = find_if(heaps.begin(), heaps.end(), [&](const HeapEntry& x) { return x.name == h; });
            if (it == heaps.end()) {
                cerr << "LOI: heap khong ton tai: " << h << "\n";
                return 2;
            }
            sel.push_back(*it);
            if (e == string::npos) break;
            pos = e + 1;
        }
        heaps = sel;
    }

    mt19937_64 rng(seed ^ 0xABCDEF);
    uniform_int_distribution<int32_t> pick(0, g.n - 1);
    vector<int32_t> sources(queries);
    for (auto& s : sources) s = pick(rng);
    if (comb_t > 0) fill(sources.begin(), sources.end(), 0);  // comb: luôn từ gốc

    cerr << g.name << " n=" << g.n << " m=" << g.m() << " weights=" << weights
         << " workload=" << workload << (workload == "local" ? " settle=" + to_string(settle) : "")
         << " queries=" << queries << " reps=" << reps << "\n";

    // Chuẩn bị cho dial / lapq_* nếu được chọn
    auto selected = [&](const string& pre) {
        for (auto& h : heaps)
            if (h.name.compare(0, pre.size(), pre) == 0) return true;
        return false;
    };
    if (selected("dial")) {
        int32_t C = 1;
        for (int32_t x : g.weight) C = max(C, x);
        if (C > 10000000) {
            cerr << "LOI: dial can C+1 thung, C=" << C << " qua lon\n";
            return 2;
        }
        DialPQ::C = C;
    }
    if (selected("lapq_")) {
        // Nguồn huấn luyện ŝ: ngẫu nhiên, độc lập với nguồn truy vấn (§6.2).
        mt19937_64 trng(seed ^ 0x5151);
        int32_t shat = uniform_int_distribution<int32_t>(0, g.n - 1)(trng);
        if (comb_t > 0) shat = 0;
        vector<int> keys = collect_keys(g, shat);
        cerr << "lapq: huan luyen tu nguon " << shat << ", |D^|=" << keys.size() << "\n";
        g_lapq.bsearch = make_unique<lapq::Predictor>(keys, lapq::Predictor::BSEARCH);
        g_lapq.cdf = make_unique<lapq::Predictor>(move(keys), lapq::Predictor::CDF);
        if (selected("lapq_oracle")) {
            // Workload local: truy vấn dừng sau khi chốt `limit` đỉnh, nên mọi khoá
            // được chèn đều <= d_L + maxw (d_L = khoảng cách đỉnh chốt thứ limit).
            // Chỉ giữ các khoá huấn luyện <= ngưỡng đó; R̂ của mọi khoá được hỏi
            // và domain không đổi (tránh OOM khi n lớn và nhiều truy vấn).
            int32_t maxw = 0;
            for (int32_t x : g.weight) maxw = max(maxw, x);
            for (int32_t s : sources) {
                if (g_lapq.oracle.count(s)) continue;
                int dl = INT_MAX;
                bool cut = limit != INT64_MAX;
                vector<int> keys = collect_keys(g, s, cut ? limit : 0, cut ? &dl : nullptr);
                size_t full = keys.size();
                if (cut && dl != INT_MAX) {
                    int64_t K = (int64_t)dl + maxw;
                    if (K < INT_MAX)
                        keys.erase(remove_if(keys.begin(), keys.end(),
                                             [K](int k) { return (int64_t)k > K; }),
                                   keys.end());
                    g_lapq.oracle[s] = make_unique<lapq::Predictor>(move(keys),
                                                                    lapq::Predictor::BSEARCH, full);
                } else {
                    g_lapq.oracle[s] = make_unique<lapq::Predictor>(move(keys),
                                                                    lapq::Predictor::BSEARCH);
                }
            }
        }
    }

    Workspace w(g.n);
    vector<vector<double>> times(heaps.size());
    vector<QueryStats> totals(heaps.size());
    vector<int64_t> ref_checksum(queries, -1);
    vector<size_t> order(heaps.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;

    for (int r = 0; r < reps; ++r) {
        shuffle(order.begin(), order.end(), rng);
        for (size_t hi : order) {
            QueryStats tot;
            vector<int64_t> sums(queries);
            auto t0 = chrono::steady_clock::now();
            for (int64_t q = 0; q < queries; ++q) {
                QueryStats st = heaps[hi].run(g, sources[q], limit, w);
                w.reset();
                tot.pops += st.pops;
                tot.pushes += st.pushes;
                tot.settled += st.settled;
                tot.cmps += st.cmps;
                sums[q] = st.checksum;
            }
            double ms = chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count();
            times[hi].push_back(ms);
            totals[hi] = tot;
            for (int64_t q = 0; q < queries; ++q) {
                if (ref_checksum[q] < 0) ref_checksum[q] = sums[q];
                else if (ref_checksum[q] != sums[q]) {
                    cerr << "LOI: checksum khac nhau o heap " << heaps[hi].name << " truy van " << q << "\n";
                    return 3;
                }
            }
        }
    }

    string path = outdir + "/bench.csv";
    bool fresh = !file_exists(path);
    ofstream f(path, ios::app);
    if (fresh)
        f << "graph,family,weights,n,m,workload,settle,queries,heap,model,reps,"
             "t_min_ms,t_med_ms,t_max_ms,pops,pushes,settled,cmps\n";
    for (size_t i = 0; i < heaps.size(); ++i) {
        vector<double> v = times[i];
        sort(v.begin(), v.end());
        double med = v.size() % 2 ? v[v.size() / 2] : (v[v.size() / 2 - 1] + v[v.size() / 2]) / 2;
        f << g.name << ',' << family << ',' << weights << ',' << g.n << ',' << g.m() << ','
          << workload << ',' << (workload == "local" ? settle : 0) << ',' << queries << ','
          << heaps[i].name << ',' << heaps[i].model << ',' << reps << ',' << v.front() << ','
          << med << ',' << v.back() << ',' << totals[i].pops << ',' << totals[i].pushes << ','
          << totals[i].settled << ',' << totals[i].cmps << '\n';
        char line[160];
        snprintf(line, sizeof line, "  %-13s %-4s median %10.2f ms  (min %.2f)  pops=%lld cmps=%lld",
                 heaps[i].name.c_str(), heaps[i].model.c_str(), med, v.front(),
                 (long long)totals[i].pops, (long long)totals[i].cmps);
        cerr << line << "\n";
    }
    return 0;
}
