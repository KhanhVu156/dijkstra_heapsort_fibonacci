// Unit test cho hạ tầng RQ1: bộ đo working-set, đọc/sinh đồ thị có hướng,
// Dijkstra có đo đạc.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "graph_io.h"
#include "ws_dijkstra.h"
#include "ws_metrics.h"

using namespace std;

static int g_failures = 0, g_checks = 0;
#define CHECK(cond)                                                         \
    do {                                                                    \
        ++g_checks;                                                         \
        if (!(cond)) {                                                      \
            ++g_failures;                                                   \
            cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #cond \
                 << "\n";                                                   \
        }                                                                   \
    } while (0)

// Ví dụ tính tay:
//  ins A(c=1) ins B(c=2) ins C(c=3) | pop B | pop A | ins D(c=4), dec C | pop C | pop D
static void test_profiler_hand_example() {
    WorkingSetProfiler p(4, 8);
    const int A = 0, B = 1, C = 2, D = 3;
    p.on_insert(A);
    p.on_insert(B);
    p.on_insert(C);
    PopRecord r = p.on_pop(B);
    CHECK(r.S == 3 && r.TS == 1 && r.TSD == 1 && r.LY == 1);
    r = p.on_pop(A);
    CHECK(r.S == 2 && r.TS == 2 && r.LY == 1);  // B đã ra, chỉ còn C trẻ hơn
    p.on_insert(D);
    p.on_decrease(C);
    r = p.on_pop(C);
    CHECK(r.S == 2 && r.TS == 1 && r.TSD == 0 && r.LY == 1);
    r = p.on_pop(D);
    CHECK(r.S == 1 && r.TS == 0 && r.LY == 0);
    CHECK(p.totals.pops == 4 && p.totals.pushes == 4 && p.totals.decreases == 1);
    CHECK(p.rank_prefix.size() == 3);  // pop thứ 1, 2, 4
    CHECK(p.rank_prefix[2].pops == 4);
    double expect = log2(4.0) + log2(3.0) + log2(3.0) + log2(2.0);
    CHECK(fabs(p.totals.logS - expect) < 1e-9);
    cout << "[rq1] profiler hand example done\n";
}

// So LY với cách tính trực tiếp O(n^2) trên chuỗi ngẫu nhiên
static void test_profiler_random_vs_naive() {
    mt19937 rng(3);
    for (int round = 0; round < 200; ++round) {
        int items = 60;
        WorkingSetProfiler p(items, items);
        vector<long long> stamp(items, -1);
        set<int> alive;
        long long clock = 0;
        int next = 0;
        for (int op = 0; op < 200; ++op) {
            if ((rng() % 2 && next < items) || alive.empty()) {
                if (next >= items) break;
                p.on_insert(next);
                stamp[next] = ++clock;
                alive.insert(next++);
            } else {
                auto it = alive.begin();
                advance(it, rng() % alive.size());
                int x = *it;
                long long ly = 0;
                for (int y : alive) ly += (stamp[y] > stamp[x]);
                PopRecord r = p.on_pop(x);
                CHECK(r.S == (long long)alive.size());
                CHECK(r.TS == clock - stamp[x]);
                CHECK(r.LY == ly);
                CHECK(r.LY <= r.TS && r.LY <= r.S);
                alive.erase(x);
            }
        }
    }
    cout << "[rq1] profiler vs naive done\n";
}

static vector<int64_t> bellman_ford(const DiGraph& g, int32_t s) {
    vector<int64_t> d(g.n, ws::DINF);
    d[s] = 0;
    for (int it = 0; it < g.n; ++it) {
        bool ch = false;
        for (int32_t u = 0; u < g.n; ++u) {
            if (d[u] == ws::DINF) continue;
            for (int64_t i = g.offset[u]; i < g.offset[u + 1]; ++i)
                if (d[u] + g.weight[i] < d[g.head[i]]) d[g.head[i]] = d[u] + g.weight[i], ch = true;
        }
        if (!ch) break;
    }
    return d;
}

static void test_instrumented_dijkstra() {
    vector<DiGraph> gs = {gen_grid(7, 9, 20, 1), gen_gnm(80, 300, 50, 2),
                          gen_gnm(50, 60, 5, 3), gen_rgg_knn(120, 3, 4)};
    for (const DiGraph& g : gs) {
        for (int32_t s : {0, g.n / 2, g.n - 1}) {
            vector<int64_t> ref = bellman_ford(g, s);
            WorkingSetProfiler p1(g.n, g.n), p2(g.m() + 1, g.m() + 1);
            CHECK(ws::run_dk(g, s, p1) == ref);
            CHECK(ws::run_lazy(g, s, p2) == ref);
            int64_t reached = count_if(ref.begin(), ref.end(),
                                       [](int64_t d) { return d != ws::DINF; });
            CHECK(p1.totals.pops == reached);   // dk: mỗi đỉnh pop đúng 1 lần
            CHECK(p1.totals.pushes == reached);
            CHECK(p2.totals.pops == p2.totals.pushes);  // lazy: rút hết heap
            // TS có thể lớn hơn S; chỉ LY <= S và LY <= TS luôn đúng
            CHECK(p1.totals.logLY <= p1.totals.logS + 1e-9);
            CHECK(p1.totals.logLY <= p1.totals.logTS + 1e-9);
        }
    }
    cout << "[rq1] instrumented dijkstra vs bellman-ford done\n";
}

static void test_graph_io() {
    // build_digraph: hướng được giữ nguyên, khuyên bị bỏ
    DiGraph g = build_digraph(3, {{0, 1, 5}, {1, 2, 7}, {2, 2, 1}}, "t");
    CHECK(g.m() == 2 && g.offset[3] == 2);
    CHECK(g.offset[2] - g.offset[1] == 1 && g.head[g.offset[1]] == 2);
    bool threw = false;
    try { build_digraph(2, {{0, 2, 1}}, "x"); } catch (const invalid_argument&) { threw = true; }
    CHECK(threw);

    // DIMACS
    const char* path = "rq1_test_tmp.gr";
    FILE* f = fopen(path, "w");
    fputs("c test\np sp 3 3\na 1 2 10\na 2 3 20\na 3 1 30\n", f);
    fclose(f);
    DiGraph d = read_dimacs(path);
    CHECK(d.n == 3 && d.m() == 3 && d.name == "rq1_test_tmp");
    WorkingSetProfiler p(3, 3);
    vector<int64_t> dist = ws::run_dk(d, 0, p);
    CHECK(dist[1] == 10 && dist[2] == 30);
    f = fopen(path, "w");
    fputs("p sp 3 2\na 1 2 10\n", f);  // thiếu cung
    fclose(f);
    threw = false;
    try { read_dimacs(path); } catch (const runtime_error&) { threw = true; }
    CHECK(threw);
    f = fopen(path, "w");
    fputs("p sp 3 1\na 1 9 10\n", f);  // đỉnh ngoài khoảng
    fclose(f);
    threw = false;
    try { read_dimacs(path); } catch (const runtime_error&) { threw = true; }
    CHECK(threw);
    remove(path);

    // Edge list SNAP
    path = "rq1_test_tmp.txt";
    f = fopen(path, "w");
    fputs("# comment\n100 200\n200 300\n", f);
    fclose(f);
    DiGraph e = read_edge_list(path, true, 10, 1);
    CHECK(e.n == 3 && e.m() == 4);
    remove(path);

    // Lưới: số cung = 2 * (r*(c-1) + c*(r-1))
    DiGraph gr = gen_grid(4, 5, 9, 1);
    CHECK(gr.n == 20 && gr.m() == 2 * (4 * 4 + 5 * 3));
    cout << "[rq1] graph io done\n";
}

// kNN qua lưới ô phải trùng với tìm vét cạn
static void test_rgg_knn_exact() {
    int n = 400, k = 4;
    DiGraph g = gen_rgg_knn(n, k, 11);
    // Tái tạo toạ độ bằng cùng seed/thuật toán sinh
    mt19937_64 rng(11);
    uniform_real_distribution<double> U(0.0, 1.0);
    vector<double> x(n), y(n);
    for (int i = 0; i < n; ++i) x[i] = U(rng), y[i] = U(rng);
    set<pair<int, int>> arcs;
    for (int u = 0; u < n; ++u)
        for (int64_t i = g.offset[u]; i < g.offset[u + 1]; ++i) arcs.insert({u, g.head[i]});
    for (int i = 0; i < n; ++i) {
        vector<pair<double, int>> c;
        for (int j = 0; j < n; ++j)
            if (j != i) c.push_back({hypot(x[i] - x[j], y[i] - y[j]), j});
        sort(c.begin(), c.end());
        for (int t = 0; t < k; ++t) {
            CHECK(arcs.count({i, c[t].second}));
            CHECK(arcs.count({c[t].second, i}));  // hai chiều
        }
    }
    cout << "[rq1] rgg knn exactness done\n";
}

static void test_reweight() {
    DiGraph g = gen_grid(30, 30, 100, 5);
    vector<int32_t> orig = g.weight;
    DiGraph a = g;
    reweight(a, "shuffle", 0, 0, 0, 1);
    vector<int32_t> s1 = orig, s2 = a.weight;
    sort(s1.begin(), s1.end());
    sort(s2.begin(), s2.end());
    CHECK(s1 == s2 && a.weight != orig);  // cùng phân phối, khác vị trí

    DiGraph b = g, c = g;
    reweight(b, "decoy", 0.1, 0, 0, 9);
    reweight(c, "decoy", 0.1, 0, 0, 9);
    CHECK(b.weight == c.weight);  // tất định theo seed
    // Mọi cung đi vào cùng một đỉnh: hoặc đều nặng, hoặc đều giữ nguyên
    vector<int> heavy_in(g.n, 0), total_in(g.n, 0);
    for (size_t i = 0; i < b.head.size(); ++i) {
        total_in[b.head[i]]++;
        if (b.weight[i] >= 1000000000) heavy_in[b.head[i]]++;
        else CHECK(b.weight[i] == orig[i]);
    }
    int decoys = 0;
    for (int v = 0; v < g.n; ++v) {
        CHECK(heavy_in[v] == 0 || heavy_in[v] == total_in[v]);
        decoys += heavy_in[v] > 0;
    }
    CHECK(decoys > 40 && decoys < 150);  // ~ 10% của 900

    DiGraph u = g;
    reweight(u, "unit", 0, 0, 0, 1);
    CHECK(*max_element(u.weight.begin(), u.weight.end()) == 1);
    bool threw = false;
    try { reweight(u, "khong_co", 0, 0, 0, 1); } catch (const invalid_argument&) { threw = true; }
    CHECK(threw);
    cout << "[rq1] reweight done\n";
}

// ĐỐI CHỨNG DƯƠNG: đồ thị comb của Haeupler et al. (mục 1.2). Nguồn s có t
// cung dài tới u_i và một đường r = t^2 đỉnh với cạnh ngắn. Binary heap trả
// ~ r log t, heap working-set ~ r + t log t => R_TS phải rất nhỏ.
static void test_comb_positive_control() {
    int t = 64, r = t * t;
    int n = 1 + t + r;
    DiGraph g = gen_comb(t, r);
    CHECK(g.n == n && g.m() == t + r);
    WorkingSetProfiler p(n, n);
    ws::run_dk(g, 0, p);
    double R = p.totals.logTS / p.totals.logS;
    CHECK(R < 0.25);
    cout << "[rq1] comb positive control: R_TS=" << R << "\n";
}

int main() {
    test_reweight();
    test_comb_positive_control();
    test_profiler_hand_example();
    test_profiler_random_vs_naive();
    test_graph_io();
    test_rgg_knn_exact();
    test_instrumented_dijkstra();
    cout << "\n" << g_checks << " checks, " << g_failures << " failures\n";
    return g_failures == 0 ? 0 : 1;
}
