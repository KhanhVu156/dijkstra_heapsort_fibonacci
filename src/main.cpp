#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "dijkstra.h"

using namespace std;
using namespace std::chrono;

/*
 * ĐỊNH DẠNG ĐẦU VÀO (stdin), dòng đầu là mode:
 *   1  Heapsort có log        : n, rồi n số nguyên
 *   2  Dijkstra (CSR) có log  : n m, m dòng "u v w", rồi "s t"
 *   3  Benchmark đồ thị       : như mode 2 (tuỳ chọn thêm số lần lặp R)
 *   4  Benchmark heapsort     : như mode 1
 *   5  Chạy & in kết quả của TẤT CẢ thuật toán đồ thị (dùng cho kiểm thử)
 * Mọi lỗi đầu vào in ra dòng bắt đầu bằng "LOI:" và trả mã thoát 1.
 */

static int fail(const string& msg) {
    cout << "LOI: " << msg << "\n";
    return 1;
}

struct GraphInput {
    int n = 0, s = 0, t = 0;
    vector<tuple<int, int, int>> edges;
};

// Đọc đồ thị; trả về chuỗi lỗi (rỗng nếu thành công).
static string read_graph(FastScanner& in, GraphInput& g) {
    int m;
    if (!in.nextInt(g.n) || !in.nextInt(m))
        return "Du lieu dau vao khong hop le (thieu n, m)";
    if (g.n < 1) return "So dinh n phai >= 1";
    if (m < 0) return "So canh m phai >= 0";
    g.edges.reserve(m);
    bool negative = false;
    for (int i = 0; i < m; ++i) {
        int u, v, w;
        if (!in.nextInt(u) || !in.nextInt(v) || !in.nextInt(w))
            return "Du lieu dau vao khong hop le (thieu canh)";
        if (w < 0) negative = true;
        g.edges.emplace_back(u, v, w);
    }
    if (!in.nextInt(g.s) || !in.nextInt(g.t))
        return "Du lieu dau vao khong hop le (thieu s, t)";
    if (negative)
        return "Do thi chua canh co trong so am. Dijkstra khong the chay.";
    if (g.s < 1 || g.s > g.n || g.t < 1 || g.t > g.n)
        return "Dinh nguon/dich khong hop le (phai nam trong [1, n])";
    return "";
}

static bool read_array(FastScanner& in, vector<int>& a) {
    int n;
    if (!in.nextInt(n) || n < 0) return false;
    a.assign(n + 1, 0);  // 1-based
    for (int i = 1; i <= n; ++i)
        if (!in.nextInt(a[i])) return false;
    return true;
}

static void print_path(const vector<int>& path) {
    cout << "duong=[";
    for (size_t i = 0; i < path.size(); ++i)
        cout << path[i] << (i + 1 == path.size() ? "" : ", ");
    cout << "]";
}

int main() {
    ios_base::sync_with_stdio(false);
    cin.tie(nullptr);

    FastScanner in;
    int mode;
    if (!in.nextInt(mode)) return fail("Thieu mode");

    if (mode == 1 || mode == 4) {
        vector<int> a;
        if (!read_array(in, a)) return fail("Du lieu mang khong hop le");
        int n = (int)a.size() - 1;
        if (mode == 1) {
            heapsort(a);
            cout << "ket_qua=[";
            for (int i = 1; i <= n; ++i) cout << a[i] << (i == n ? "" : ",");
            cout << "];\n";
        } else {
            auto st = steady_clock::now();
            heapsort_no_log(a);
            auto en = steady_clock::now();
            for (int i = 2; i <= n; ++i)
                if (a[i - 1] > a[i]) return fail("Heapsort sai thu tu");
            cout << "Heapsort             : "
                 << duration_cast<microseconds>(en - st).count() << " us (n="
                 << n << ")\n";
        }
        return 0;
    }

    if (mode != 2 && mode != 3 && mode != 5)
        return fail("Mode khong hop le (chi ho tro 1-5)");

    GraphInput g;
    string err = read_graph(in, g);
    if (!err.empty()) return fail(err);

    CSRGraph adj;
    try {
        adj = build_csr(g.n, g.edges);
    } catch (const invalid_argument& e) {
        return fail(e.what());
    }

    if (mode == 2) {
        Counters ctr;
        vector<int> dist, parent;
        // t = -1: chạy hết để in đầy đủ mảng d cho mọi đỉnh
        dijkstra_csr(g.n, g.s, -1, adj, dist, parent, ctr);

        cout << "d=[";
        for (int i = 1; i <= g.n; ++i) {
            if (dist[i] == INF)
                cout << "INF";
            else
                cout << dist[i];
            cout << (i == g.n ? "" : ", ");
        }
        cout << "];\n";

        vector<int> path = truy_vet(g.s, g.t, dist, parent);
        if (path.empty()) {
            cout << "KHONG CO DUONG\n";
        } else {
            print_path(path);
            cout << "; tong=" << dist[g.t] << "\n";
        }
        return 0;
    }

    if (mode == 5) {
        for (const string& name : algorithm_names()) {
            PathResult r = run_algorithm(name, g.n, g.s, g.t, adj);
            cout << "algo=" << name << " tong=" << r.total << " ";
            print_path(r.path);
            cout << "\n";
        }
        return 0;
    }

    // mode == 3: benchmark. Số lần lặp tuỳ chọn ở cuối input.
    int reps = 0;
    if (!in.nextInt(reps) || reps < 1) reps = 5;

    int reference = run_algorithm("csr", g.n, g.s, g.t, adj).total;
    bool all_ok = true;
    cout << "n=" << g.n << " m=" << g.edges.size() << " s=" << g.s
         << " t=" << g.t << " reps=" << reps << " tong=" << reference << "\n";
    for (const string& name : algorithm_names()) {
        PathResult r;
        long long best = -1;
        for (int k = 0; k < reps; ++k) {
            auto st = steady_clock::now();
            r = run_algorithm(name, g.n, g.s, g.t, adj);
            auto en = steady_clock::now();
            long long us = duration_cast<microseconds>(en - st).count();
            if (best < 0 || us < best) best = us;
        }
        bool ok = (r.total == reference);
        all_ok = all_ok && ok;
        string label = name;
        label.resize(14, ' ');
        cout << label << ": " << best << " us (min of " << reps << ")  "
             << (ok ? "OK" : "SAI KET QUA") << "\n";
    }
    return all_ok ? 0 : 2;
}
