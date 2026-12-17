#include "dijkstra.h"

#include <algorithm>
#include <queue>
#include <stdexcept>

#include "dary_heap.h"
#include "fibonacci_heap.h"
#include "timestamp_heap.h"

using namespace std;

// ===========================================================================
// XÂY DỰNG CSR (dùng chung cho CLI, bindings và unit test)
// ===========================================================================
CSRGraph build_csr(int n, const vector<tuple<int, int, int>>& edges) {
    if (n < 1) throw invalid_argument("So dinh n phai >= 1");

    long long total = 0, max_w = 0;
    for (const auto& e : edges) {
        int u = get<0>(e), v = get<1>(e), w = get<2>(e);
        if (u < 1 || u > n || v < 1 || v > n)
            throw invalid_argument("Dinh nam ngoai khoang [1, n]");
        if (w < 0) throw invalid_argument("Trong so am");
        if (u != v) total += w, max_w = max(max_w, (long long)w);
    }
    // Đường đi đơn dài nhất <= min(tổng trọng số, (n-1) * max_w). Nếu cận này
    // < INF thì mọi dist hữu hạn < INF và dist[u] + w < 2 * INF < INT_MAX.
    long long longest_simple_path = min(total, (long long)(n - 1) * max_w);
    if (longest_simple_path > MAX_TOTAL_WEIGHT)
        throw invalid_argument("Tong trong so qua lon (co the tran so)");

    CSRGraph g;
    g.offset.assign(n + 2, 0);
    // Bước 1: đếm bậc
    for (const auto& e : edges) {
        int u = get<0>(e), v = get<1>(e);
        if (u == v) continue;  // bỏ khuyên
        g.offset[u + 1]++;
        g.offset[v + 1]++;
    }
    // Bước 2: cộng dồn
    for (int i = 1; i <= n + 1; ++i) g.offset[i] += g.offset[i - 1];
    // Bước 3: điền dữ liệu
    g.to.resize(g.offset[n + 1]);
    g.weight.resize(g.offset[n + 1]);
    vector<int> curr = g.offset;
    for (const auto& e : edges) {
        int u = get<0>(e), v = get<1>(e), w = get<2>(e);
        if (u == v) continue;
        g.to[curr[u]] = v;
        g.weight[curr[u]++] = w;
        g.to[curr[v]] = u;
        g.weight[curr[v]++] = w;
    }
    return g;
}

int max_edge_weight(const CSRGraph& g) {
    int mw = 1;
    for (int w : g.weight) mw = max(mw, w);
    return mw;
}

// ===========================================================================
// PHÉP NỚI LỎNG (RELAXATION)
// ===========================================================================
bool noi_long(int u, int v, int w, vector<int>& dist, vector<int>& parent,
              Counters& ctr) {
    ctr.relaxations++;
    if (dist[u] != INF && dist[u] + w < dist[v]) {
        dist[v] = dist[u] + w;
        parent[v] = u;
        ctr.updates++;
        return true;
    }
    return false;
}

static void init_sssp(int n, int s, vector<int>& dist, vector<int>& parent) {
    dist.assign(n + 1, INF);
    parent.assign(n + 1, -1);
    dist[s] = 0;
}

// ===========================================================================
// DIJKSTRA CSR (SỬ DỤNG CUSTOM MIN-HEAP, LAZY DELETION)
// ===========================================================================
void dijkstra_csr(int n, int s, int t, const CSRGraph& adj, vector<int>& dist,
                  vector<int>& parent, Counters& ctr) {
    init_sssp(n, s, dist, parent);

    MinHeap pq;
    pq.push(0, s);

    while (!pq.empty()) {
        auto top = pq.pop();
        int d = top.first;
        int u = top.second;
        ctr.pops++;

        if (d > dist[u]) continue;  // bản ghi cũ (stale)
        if (u == t) break;          // đích đã chốt -> thoát sớm

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            if (noi_long(u, v, adj.weight[i], dist, parent, ctr))
                pq.push(dist[v], v);
        }
    }
}

// ===========================================================================
// KHUÔN CHUNG CHO MỌI HEAP DẠNG NODE CÓ DECREASE_KEY
// (Fibonacci, Pairing, Hollow, Relaxed). Các heap có cùng API và cùng bộ cấp
// phát NodePool, nên chênh lệch thời gian chỉ đến từ cấu trúc dữ liệu.
// decrease_key trả về handle — Hollow Heap tạo node mới nên handle thay đổi
// (bản cũ gán handle = find_min(), tức node GỐC -> sửa nhầm key, UAF).
// ===========================================================================
template <typename Heap, typename Node>
static void dijkstra_decrease_key(int n, int s, int t, const CSRGraph& adj,
                                  vector<int>& dist, vector<int>& parent,
                                  Counters& ctr) {
    init_sssp(n, s, dist, parent);

    Heap heap;
    vector<Node*> handle(n + 1, nullptr);
    vector<char> done(n + 1, 0);
    handle[s] = heap.insert(s, 0);

    while (!heap.empty()) {
        int u = heap.extract_min().second;
        handle[u] = nullptr;
        done[u] = 1;
        ctr.pops++;

        if (u == t) break;

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            if (done[v]) continue;
            if (noi_long(u, v, adj.weight[i], dist, parent, ctr)) {
                if (handle[v] == nullptr)
                    handle[v] = heap.insert(v, dist[v]);
                else
                    handle[v] = heap.decrease_key(handle[v], dist[v]);
            }
        }
    }
}

void dijkstra_fib(int n, int s, int t, const CSRGraph& adj, vector<int>& dist,
                  vector<int>& parent, Counters& ctr) {
    dijkstra_decrease_key<FibonacciHeap, FibNode>(n, s, t, adj, dist, parent,
                                                  ctr);
}

void dijkstra_pairing(int n, int s, int t, const CSRGraph& adj,
                      vector<int>& dist, vector<int>& parent, Counters& ctr) {
    dijkstra_decrease_key<PairingHeap, PairingNode>(n, s, t, adj, dist, parent,
                                                    ctr);
}

void dijkstra_hollow(int n, int s, int t, const CSRGraph& adj,
                     vector<int>& dist, vector<int>& parent, Counters& ctr) {
    dijkstra_decrease_key<HollowHeap, HollowNode>(n, s, t, adj, dist, parent,
                                                  ctr);
}

void dijkstra_relaxed(int n, int s, int t, const CSRGraph& adj,
                      vector<int>& dist, vector<int>& parent, Counters& ctr) {
    dijkstra_decrease_key<RelaxedHeap, RelaxedNode>(n, s, t, adj, dist, parent,
                                                    ctr);
}

static void dijkstra_ts_fib(int n, int s, int t, const CSRGraph& adj,
                            vector<int>& dist, vector<int>& parent, Counters& ctr) {
    dijkstra_decrease_key<TimestampFibHeap, TimestampFibHeap::Node>(
        n, s, t, adj, dist, parent, ctr);
}

static void dijkstra_ts_pairing(int n, int s, int t, const CSRGraph& adj,
                                vector<int>& dist, vector<int>& parent,
                                Counters& ctr) {
    dijkstra_decrease_key<TimestampPairingHeap, TimestampPairingHeap::Node>(
        n, s, t, adj, dist, parent, ctr);
}

// ===========================================================================
// KHUÔN CHUNG CHO HEAP MẢNG + LAZY DELETION (4-ary, std::priority_queue)
// ===========================================================================
template <typename PQ>
static void dijkstra_lazy(int n, int s, int t, const CSRGraph& adj,
                          vector<int>& dist, vector<int>& parent, Counters& ctr,
                          PQ& pq) {
    init_sssp(n, s, dist, parent);
    pq.push(0, s);
    while (!pq.empty()) {
        auto top = pq.pop();
        ctr.pops++;
        int d = top.first, u = top.second;
        if (d > dist[u]) continue;
        if (u == t) break;
        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            if (noi_long(u, v, adj.weight[i], dist, parent, ctr)) pq.push(dist[v], v);
        }
    }
}

struct StdPQ {
    priority_queue<pair<int, int>, vector<pair<int, int>>, greater<pair<int, int>>> q;
    bool empty() const { return q.empty(); }
    void push(int k, int v) { q.emplace(k, v); }
    pair<int, int> pop() {
        auto x = q.top();
        q.pop();
        return x;
    }
};

// ===========================================================================
// DIJKSTRA SỬ DỤNG RADIX HEAP (LAZY DELETION)
// ===========================================================================
void dijkstra_radix(int n, int s, int t, const CSRGraph& adj, vector<int>& dist,
                    vector<int>& parent, Counters& ctr) {
    init_sssp(n, s, dist, parent);

    RadixHeap rh;
    rh.insert(s, 0);

    while (!rh.empty()) {
        auto top = rh.extract_min();
        int d = top.first;
        int u = top.second;
        ctr.pops++;

        if (d > dist[u]) continue;
        if (u == t) break;

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            if (noi_long(u, v, adj.weight[i], dist, parent, ctr))
                rh.insert(v, dist[v]);
        }
    }
}

// ===========================================================================
// DIAL'S ALGORITHM (CIRCULAR BUCKET QUEUE, C + 1 bucket)
// ===========================================================================
void dijkstra_dial(int n, int s, int t, const CSRGraph& adj, int max_weight,
                   vector<int>& dist, vector<int>& parent, Counters& ctr) {
    init_sssp(n, s, dist, parent);

    int C = max(1, max_weight);
    vector<vector<int>> buckets(C + 1);
    buckets[0].push_back(s);

    int d_min = 0;
    long long total_elements = 1;

    while (total_elements > 0) {
        int bucket_idx = d_min % (C + 1);
        if (buckets[bucket_idx].empty()) {
            d_min++;
            continue;
        }

        int u = buckets[bucket_idx].back();
        buckets[bucket_idx].pop_back();
        total_elements--;
        ctr.pops++;

        if (d_min > dist[u]) continue;  // bản ghi cũ
        if (u == t) return;

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            if (noi_long(u, v, adj.weight[i], dist, parent, ctr)) {
                buckets[dist[v] % (C + 1)].push_back(v);
                total_elements++;
            }
        }
    }
}

// ===========================================================================
// BIDIRECTIONAL DIJKSTRA (TÌM KIẾM 2 PHÍA, chạy xen kẽ trên 1 luồng)
// Điều kiện dừng: top_s + top_t >= best (đúng cho trọng số không âm).
// ===========================================================================
vector<int> bidirectional_dijkstra(int n, int s, int t, const CSRGraph& adj,
                                   int& total_weight) {
    if (s == t) {
        total_weight = 0;
        return {s};
    }
    vector<int> dist_s(n + 1, INF), dist_t(n + 1, INF);
    vector<int> parent_s(n + 1, -1), parent_t(n + 1, -1);

    typedef priority_queue<pair<int, int>, vector<pair<int, int>>,
                           greater<pair<int, int>>>
        PQ;
    PQ pq_s, pq_t;
    dist_s[s] = 0;
    pq_s.push({0, s});
    dist_t[t] = 0;
    pq_t.push({0, t});
    long long best_dist = INF;
    int meet_node = -1;

    auto expand = [&](PQ& pq, vector<int>& dist_me, vector<int>& parent_me,
                      const vector<int>& dist_other) {
        int d = pq.top().first, u = pq.top().second;
        pq.pop();
        if (d > dist_me[u]) return;
        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i], w = adj.weight[i];
            if (dist_me[u] + w < dist_me[v]) {
                dist_me[v] = dist_me[u] + w;
                parent_me[v] = u;
                pq.push({dist_me[v], v});
            }
            if (dist_other[v] != INF &&
                (long long)dist_me[v] + dist_other[v] < best_dist) {
                best_dist = (long long)dist_me[v] + dist_other[v];
                meet_node = v;
            }
        }
    };

    while (!pq_s.empty() && !pq_t.empty()) {
        if ((long long)pq_s.top().first + pq_t.top().first >= best_dist) break;
        if (pq_s.top().first <= pq_t.top().first)
            expand(pq_s, dist_s, parent_s, dist_t);
        else
            expand(pq_t, dist_t, parent_t, dist_s);
    }

    if (meet_node == -1) {
        total_weight = -1;
        return {};
    }
    total_weight = (int)best_dist;

    vector<int> path;
    for (int curr = meet_node; curr != -1; curr = parent_s[curr])
        path.push_back(curr);
    reverse(path.begin(), path.end());
    for (int curr = parent_t[meet_node]; curr != -1; curr = parent_t[curr])
        path.push_back(curr);
    return path;
}

// ===========================================================================
// A* ALGORITHM
// Đồ thị đầu vào không có toạ độ nên không có heuristic chấp nhận được nào
// tốt hơn h = 0; khi đó A* tương đương Dijkstra có thoát sớm. Hàm heuristic
// được tách riêng để dễ thay thế khi có dữ liệu toạ độ.
// ===========================================================================
static int heuristic(int u, int t) {
    (void)u;
    (void)t;
    return 0;
}

vector<int> a_star(int n, int s, int t, const CSRGraph& adj,
                   int& total_weight) {
    vector<int> dist(n + 1, INF), parent(n + 1, -1);
    dist[s] = 0;

    priority_queue<pair<int, int>, vector<pair<int, int>>,
                   greater<pair<int, int>>>
        pq;
    pq.push({heuristic(s, t), s});

    while (!pq.empty()) {
        int f = pq.top().first;
        int u = pq.top().second;
        pq.pop();

        // So sánh g = f - h với dist[u] (bản cũ so f với dist[u], chỉ đúng
        // khi h = 0).
        if (f - heuristic(u, t) > dist[u]) continue;
        if (u == t) break;

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i], w = adj.weight[i];
            if (dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                parent[v] = u;
                pq.push({dist[v] + heuristic(v, t), v});
            }
        }
    }
    total_weight = (dist[t] == INF) ? -1 : dist[t];
    return truy_vet(s, t, dist, parent);
}

// ===========================================================================
// TRUY VẾT ĐƯỜNG ĐI
// ===========================================================================
vector<int> truy_vet(int s, int t, const vector<int>& dist,
                     const vector<int>& parent) {
    if (dist[t] == INF) return {};
    vector<int> path;
    int curr = t;
    while (curr != -1) {
        path.push_back(curr);
        if (curr == s) break;
        curr = parent[curr];
    }
    if (curr != s) return {};
    reverse(path.begin(), path.end());
    return path;
}

// ===========================================================================
// REGISTRY
// ===========================================================================
const vector<string>& algorithm_names() {
    static const vector<string> names = {
        "csr",    "fib",     "dial",   "bidirectional", "astar",   "pairing",
        "radix",  "hollow",  "relaxed", "dary4",        "stdpq",   "ts_fib",
        "ts_pairing"};
    return names;
}

PathResult run_algorithm(const string& name, int n, int s, int t,
                         const CSRGraph& adj) {
    if (s < 1 || s > n || t < 1 || t > n)
        throw invalid_argument("Dinh nguon/dich nam ngoai khoang [1, n]");
    if ((int)adj.offset.size() != n + 2)
        throw invalid_argument("CSRGraph khong khop voi n");

    PathResult r;
    if (name == "bidirectional") {
        r.path = bidirectional_dijkstra(n, s, t, adj, r.total);
        return r;
    }
    if (name == "astar") {
        r.path = a_star(n, s, t, adj, r.total);
        return r;
    }

    vector<int> dist, parent;
    if (name == "csr")
        dijkstra_csr(n, s, t, adj, dist, parent, r.ctr);
    else if (name == "fib")
        dijkstra_fib(n, s, t, adj, dist, parent, r.ctr);
    else if (name == "dial")
        dijkstra_dial(n, s, t, adj, max_edge_weight(adj), dist, parent, r.ctr);
    else if (name == "pairing")
        dijkstra_pairing(n, s, t, adj, dist, parent, r.ctr);
    else if (name == "radix")
        dijkstra_radix(n, s, t, adj, dist, parent, r.ctr);
    else if (name == "hollow")
        dijkstra_hollow(n, s, t, adj, dist, parent, r.ctr);
    else if (name == "relaxed")
        dijkstra_relaxed(n, s, t, adj, dist, parent, r.ctr);
    else if (name == "ts_fib")
        dijkstra_ts_fib(n, s, t, adj, dist, parent, r.ctr);
    else if (name == "ts_pairing")
        dijkstra_ts_pairing(n, s, t, adj, dist, parent, r.ctr);
    else if (name == "dary4") {
        DaryHeap<4> pq;
        dijkstra_lazy(n, s, t, adj, dist, parent, r.ctr, pq);
    } else if (name == "stdpq") {
        StdPQ pq;
        dijkstra_lazy(n, s, t, adj, dist, parent, r.ctr, pq);
    }
    else
        throw invalid_argument("Thuat toan khong ton tai: " + name);

    r.total = (dist[t] == INF) ? -1 : dist[t];
    r.path = truy_vet(s, t, dist, parent);
    return r;
}
