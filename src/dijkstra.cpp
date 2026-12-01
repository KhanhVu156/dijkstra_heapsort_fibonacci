#include "dijkstra.h"

#include <algorithm>
#include <queue>

#include "fibonacci_heap.h"

using namespace std;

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

// ===========================================================================
// DIJKSTRA CSR (SỬ DỤNG CUSTOM MIN-HEAP)
// ===========================================================================
void dijkstra_csr(int n, int s, int t, const CSRGraph& adj, vector<int>& dist,
                  vector<int>& parent, Counters& ctr) {
    dist.assign(n + 1, INF);
    parent.assign(n + 1, -1);
    dist[s] = 0;

    MinHeap pq;
    pq.push(0, s);

    while (!pq.empty()) {
        auto top = pq.pop();
        int d = top.first;
        int u = top.second;

        ctr.pops++;

        if (u == t && t != -1) break;

        if (d > dist[u]) continue;

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            int w = adj.weight[i];
            if (noi_long(u, v, w, dist, parent, ctr)) {
                pq.push(dist[v], v);
            }
        }
    }
}

// ===========================================================================
// DIJKSTRA SỬ DỤNG FIBONACCI HEAP
// ===========================================================================
void dijkstra_fib(int n, int s, int t, const CSRGraph& adj, vector<int>& dist,
                  vector<int>& parent, Counters& ctr) {
    dist.assign(n + 1, INF);
    parent.assign(n + 1, -1);
    dist[s] = 0;

    FibonacciHeap fib_heap;
    vector<FibNode*> node_ptrs(n + 1, nullptr);

    node_ptrs[s] = fib_heap.insert(s, 0);

    while (!fib_heap.empty()) {
        FibNode* min_node = fib_heap.extract_min();
        int u = min_node->vertex;
        ctr.pops++;

        if (u == t && t != -1) {
            delete min_node;
            break;
        }

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            int w = adj.weight[i];
            if (dist[u] != INF && dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                parent[v] = u;
                ctr.updates++;
                ctr.relaxations++;

                if (node_ptrs[v] == nullptr) {
                    node_ptrs[v] = fib_heap.insert(v, dist[v]);
                } else {
                    fib_heap.decrease_key(node_ptrs[v], dist[v]);
                }
            }
        }
        delete min_node;
    }
}

// ===========================================================================
// DIJKSTRA SỬ DỤNG PAIRING HEAP
// ===========================================================================
void dijkstra_pairing(int n, int s, int t, const CSRGraph& adj,
                      vector<int>& dist, vector<int>& parent, Counters& ctr) {
    dist.assign(n + 1, INF);
    parent.assign(n + 1, -1);
    dist[s] = 0;

    PairingHeap ph;
    vector<PairingNode*> node_ptrs(n + 1, nullptr);

    node_ptrs[s] = ph.insert(s, 0);

    while (!ph.empty()) {
        PairingNode* min_node = ph.extract_min();
        int u = min_node->vertex;
        ctr.pops++;

        if (u == t && t != -1) {
            delete min_node;
            break;
        }

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            int w = adj.weight[i];
            if (dist[u] != INF && dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                parent[v] = u;
                ctr.updates++;
                ctr.relaxations++;

                if (node_ptrs[v] == nullptr) {
                    node_ptrs[v] = ph.insert(v, dist[v]);
                } else {
                    ph.decrease_key(node_ptrs[v], dist[v]);
                }
            }
        }
        delete min_node;
    }
}

// ===========================================================================
// DIJKSTRA SỬ DỤNG RADIX HEAP
// ===========================================================================
void dijkstra_radix(int n, int s, int t, const CSRGraph& adj, vector<int>& dist,
                    vector<int>& parent, Counters& ctr) {
    dist.assign(n + 1, INF);
    parent.assign(n + 1, -1);
    dist[s] = 0;

    RadixHeap rh;
    rh.insert(s, 0);

    while (!rh.empty()) {
        auto top = rh.extract_min();
        int d = top.first;
        int u = top.second;
        ctr.pops++;

        if (u == t && t != -1) break;
        if (d > dist[u]) continue;

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            int w = adj.weight[i];
            if (noi_long(u, v, w, dist, parent, ctr)) {
                rh.insert(v, dist[v]);
            }
        }
    }
}

// ===========================================================================
// DIJKSTRA SỬ DỤNG HOLLOW HEAP
// ===========================================================================
void dijkstra_hollow(int n, int s, int t, const CSRGraph& adj,
                     vector<int>& dist, vector<int>& parent, Counters& ctr) {
    dist.assign(n + 1, INF);
    parent.assign(n + 1, -1);
    dist[s] = 0;

    HollowHeap hh;
    vector<HollowNode*> node_ptrs(n + 1, nullptr);

    node_ptrs[s] = hh.insert(s, 0);

    while (!hh.empty()) {
        HollowNode* min_node = hh.extract_min();
        int u = min_node->vertex;
        ctr.pops++;

        if (u == t && t != -1) {
            delete min_node;
            break;
        }

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            int w = adj.weight[i];
            if (dist[u] != INF && dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                parent[v] = u;
                ctr.updates++;
                ctr.relaxations++;

                if (node_ptrs[v] == nullptr) {
                    node_ptrs[v] = hh.insert(v, dist[v]);
                } else {
                    hh.decrease_key(node_ptrs[v], dist[v]);
                    // Hollow Heap tạo node mới, cập nhật lại con trỏ
                    node_ptrs[v] = hh.find_min();
                }
            }
        }
        delete min_node;
    }
}

// ===========================================================================
// DIJKSTRA SỬ DỤNG RELAXED HEAP
// ===========================================================================
void dijkstra_relaxed(int n, int s, int t, const CSRGraph& adj,
                      vector<int>& dist, vector<int>& parent, Counters& ctr) {
    dist.assign(n + 1, INF);
    parent.assign(n + 1, -1);
    dist[s] = 0;

    RelaxedHeap rh;
    vector<RelaxedNode*> node_ptrs(n + 1, nullptr);

    node_ptrs[s] = rh.insert(s, 0);

    while (!rh.empty()) {
        RelaxedNode* min_node = rh.extract_min();
        int u = min_node->vertex;
        ctr.pops++;

        if (u == t && t != -1) {
            delete min_node;
            break;
        }

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i];
            int w = adj.weight[i];
            if (dist[u] != INF && dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                parent[v] = u;
                ctr.updates++;
                ctr.relaxations++;

                if (node_ptrs[v] == nullptr) {
                    node_ptrs[v] = rh.insert(v, dist[v]);
                } else {
                    rh.decrease_key(node_ptrs[v], dist[v]);
                }
            }
        }
        delete min_node;
    }
}

// ===========================================================================
// DIAL'S ALGORITHM (CIRCULAR BUCKET QUEUE)
// ===========================================================================
void dijkstra_dial(int n, int s, int t, const CSRGraph& adj, int max_weight,
                   vector<int>& dist, vector<int>& parent, Counters& ctr) {
    dist.assign(n + 1, INF);
    parent.assign(n + 1, -1);
    dist[s] = 0;

    int C = max(1, max_weight);
    vector<vector<int>> buckets(C + 1);
    buckets[0].push_back(s);

    int d_min = 0;
    int total_elements = 1;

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

        if (u == t && t != -1) return;

        if (d_min > dist[u]) continue;

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i], w = adj.weight[i];
            if (dist[u] != INF && dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                parent[v] = u;
                ctr.updates++;
                buckets[dist[v] % (C + 1)].push_back(v);
                total_elements++;
            }
        }
    }
}

// ===========================================================================
// BIDIRECTIONAL DIJKSTRA (TÌM KIẾM 2 CHIỀU)
// ===========================================================================
vector<int> bidirectional_dijkstra(int n, int s, int t, const CSRGraph& adj,
                                   int& total_weight) {
    if (s == t) {
        total_weight = 0;
        return {s};
    }
    vector<int> dist_s(n + 1, INF), dist_t(n + 1, INF);
    vector<int> parent_s(n + 1, -1), parent_t(n + 1, -1);

    priority_queue<pair<int, int>, vector<pair<int, int>>,
                   greater<pair<int, int>>>
        pq_s, pq_t;
    dist_s[s] = 0;
    pq_s.push({0, s});
    dist_t[t] = 0;
    pq_t.push({0, t});
    int best_dist = INF, meet_node = -1;

    while (!pq_s.empty() && !pq_t.empty()) {
        if (pq_s.top().first + pq_t.top().first >= best_dist) break;

        if (pq_s.top().first <= pq_t.top().first) {
            int d = pq_s.top().first, u = pq_s.top().second;
            pq_s.pop();
            if (d > dist_s[u]) continue;
            for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
                int v = adj.to[i], w = adj.weight[i];
                if (dist_s[u] != INF && dist_s[u] + w < dist_s[v]) {
                    dist_s[v] = dist_s[u] + w;
                    parent_s[v] = u;
                    pq_s.push({dist_s[v], v});
                    if (dist_s[v] + dist_t[v] < best_dist) {
                        best_dist = dist_s[v] + dist_t[v];
                        meet_node = v;
                    }
                }
            }
        } else {
            int d = pq_t.top().first, u = pq_t.top().second;
            pq_t.pop();
            if (d > dist_t[u]) continue;
            for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
                int v = adj.to[i], w = adj.weight[i];
                if (dist_t[u] != INF && dist_t[u] + w < dist_t[v]) {
                    dist_t[v] = dist_t[u] + w;
                    parent_t[v] = u;
                    pq_t.push({dist_t[v], v});
                    if (dist_s[v] + dist_t[v] < best_dist) {
                        best_dist = dist_s[v] + dist_t[v];
                        meet_node = v;
                    }
                }
            }
        }
    }

    if (meet_node == -1) {
        total_weight = -1;
        return {};
    }
    total_weight = best_dist;

    vector<int> path;
    int curr = meet_node;
    while (curr != -1) {
        path.push_back(curr);
        if (curr == s) break;
        curr = parent_s[curr];
    }
    reverse(path.begin(), path.end());

    curr = parent_t[meet_node];
    while (curr != -1) {
        path.push_back(curr);
        if (curr == t) break;
        curr = parent_t[curr];
    }
    return path;
}

// ===========================================================================
// HÀM HEURISTIC CHO A*
// ===========================================================================
int heuristic(int u, int t) {
    (void)u;
    (void)t;
    return 0;
}

// ===========================================================================
// A* ALGORITHM (TÌM KIẾM CÓ ĐỊNH HƯỚNG)
// ===========================================================================
vector<int> a_star(int n, int s, int t, const CSRGraph& adj,
                   int& total_weight) {
    vector<int> dist(n + 1, INF), parent(n + 1, -1);
    dist[s] = 0;

    priority_queue<pair<int, int>, vector<pair<int, int>>,
                   greater<pair<int, int>>>
        pq;
    pq.push({0, s});

    while (!pq.empty()) {
        int f = pq.top().first;
        int u = pq.top().second;
        pq.pop();

        if (u == t) break;

        if (f > dist[u]) continue;

        for (int i = adj.offset[u]; i < adj.offset[u + 1]; ++i) {
            int v = adj.to[i], w = adj.weight[i];
            if (dist[u] != INF && dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                parent[v] = u;
                int h = heuristic(v, t);
                pq.push({dist[v] + h, v});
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