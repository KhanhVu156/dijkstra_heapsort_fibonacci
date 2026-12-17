#ifndef WS_DIJKSTRA_H
#define WS_DIJKSTRA_H

// Dijkstra có gắn bộ đo working-set (RQ1), trên DiGraph với dist int64.
// run_dk  : mô hình decrease-key (mỗi đỉnh chèn một lần).
// run_lazy: mô hình lazy deletion (mỗi lần cải thiện là một push).
// Phá hoà theo (dist, vertex) nên chuỗi thao tác là tất định.

#include <cstdint>
#include <functional>
#include <limits>
#include <queue>
#include <tuple>
#include <vector>

#include "graph_io.h"
#include "ws_metrics.h"

namespace ws {
using namespace std;

const int64_t DINF = numeric_limits<int64_t>::max();

// ---------------------------------------------------------------------------
// Binary heap có chỉ mục, khoá (dist, vertex), hỗ trợ decrease_key.
// Chỉ dùng để SINH chuỗi thao tác chuẩn cho mô hình dk.
// ---------------------------------------------------------------------------
class IndexedHeap {
    vector<int32_t> heap;  // đỉnh
    vector<int32_t> pos;   // vị trí trong heap, -1 nếu không có
    const vector<int64_t>& key;

    bool less(int32_t a, int32_t b) const {
        return key[a] < key[b] || (key[a] == key[b] && a < b);
    }
    void up(size_t i) {
        int32_t x = heap[i];
        while (i > 0) {
            size_t p = (i - 1) / 2;
            if (!less(x, heap[p])) break;
            heap[i] = heap[p];
            pos[heap[i]] = (int32_t)i;
            i = p;
        }
        heap[i] = x;
        pos[x] = (int32_t)i;
    }
    void down(size_t i) {
        int32_t x = heap[i];
        size_t n = heap.size();
        while (true) {
            size_t c = 2 * i + 1;
            if (c >= n) break;
            if (c + 1 < n && less(heap[c + 1], heap[c])) ++c;
            if (!less(heap[c], x)) break;
            heap[i] = heap[c];
            pos[heap[i]] = (int32_t)i;
            i = c;
        }
        heap[i] = x;
        pos[x] = (int32_t)i;
    }

   public:
    IndexedHeap(int32_t n, const vector<int64_t>& k) : pos(n, -1), key(k) {}
    bool empty() const { return heap.empty(); }
    bool contains(int32_t v) const { return pos[v] >= 0; }
    void push(int32_t v) {
        heap.push_back(v);
        up(heap.size() - 1);
    }
    void decreased(int32_t v) { up((size_t)pos[v]); }
    int32_t pop() {
        int32_t top = heap[0];
        pos[top] = -1;
        heap[0] = heap.back();
        heap.pop_back();
        if (!heap.empty()) {
            pos[heap[0]] = 0;
            down(0);
        }
        return top;
    }
};

inline std::vector<int64_t> run_dk(const DiGraph& g, int32_t s, WorkingSetProfiler& prof) {
    vector<int64_t> dist(g.n, DINF);
    vector<char> done(g.n, 0);
    IndexedHeap h(g.n, dist);
    dist[s] = 0;
    h.push(s);
    prof.on_insert(s);
    while (!h.empty()) {
        int32_t u = h.pop();
        prof.on_pop(u);
        done[u] = 1;
        for (int64_t i = g.offset[u]; i < g.offset[u + 1]; ++i) {
            int32_t v = g.head[i];
            if (done[v]) continue;
            int64_t nd = dist[u] + g.weight[i];
            if (nd < dist[v]) {
                dist[v] = nd;
                if (h.contains(v)) {
                    h.decreased(v);
                    prof.on_decrease(v);
                } else {
                    h.push(v);
                    prof.on_insert(v);
                }
            }
        }
    }
    return dist;
}

inline std::vector<int64_t> run_lazy(const DiGraph& g, int32_t s, WorkingSetProfiler& prof) {
    typedef tuple<int64_t, int32_t, int64_t> Rec;  // (dist, vertex, id)
    priority_queue<Rec, vector<Rec>, greater<Rec>> pq;
    vector<int64_t> dist(g.n, DINF);
    int64_t next_id = 0;
    dist[s] = 0;
    pq.emplace(0, s, next_id);
    prof.on_insert(next_id++);
    while (!pq.empty()) {
        int64_t d;
        int32_t u;
        int64_t id;
        tie(d, u, id) = pq.top();
        pq.pop();
        prof.on_pop(id);  // bản ghi cũ vẫn là một lần pop thật
        if (d > dist[u]) continue;
        for (int64_t i = g.offset[u]; i < g.offset[u + 1]; ++i) {
            int32_t v = g.head[i];
            int64_t nd = d + g.weight[i];
            if (nd < dist[v]) {
                dist[v] = nd;
                pq.emplace(nd, v, next_id);
                prof.on_insert(next_id++);
            }
        }
    }
    return dist;
}

}  // namespace ws

#endif  // WS_DIJKSTRA_H
