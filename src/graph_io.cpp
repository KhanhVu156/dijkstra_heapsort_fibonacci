#include "graph_io.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <stdexcept>
#include <unordered_map>

using namespace std;

DiGraph build_digraph(int32_t n, const vector<Arc>& arcs, const string& name) {
    if (n < 1) throw invalid_argument("n phai >= 1");
    DiGraph g;
    g.n = n;
    g.name = name;
    g.offset.assign((size_t)n + 1, 0);
    for (const Arc& a : arcs) {
        if (a.u < 0 || a.u >= n || a.v < 0 || a.v >= n)
            throw invalid_argument("Dinh nam ngoai [0, n)");
        if (a.w < 0) throw invalid_argument("Trong so am");
        if (a.u != a.v) g.offset[(size_t)a.u + 1]++;
    }
    for (size_t i = 1; i <= (size_t)n; ++i) g.offset[i] += g.offset[i - 1];
    g.head.resize((size_t)g.offset[n]);
    g.weight.resize((size_t)g.offset[n]);
    vector<int64_t> pos(g.offset.begin(), g.offset.end() - 1);
    for (const Arc& a : arcs) {
        if (a.u == a.v) continue;
        int64_t p = pos[a.u]++;
        g.head[p] = a.v;
        g.weight[p] = a.w;
    }
    return g;
}

namespace {

struct PipeCloser {
    bool is_pipe;
    void operator()(FILE* f) const {
        if (!f) return;
#ifdef _WIN32
        fclose(f);
#else
        if (is_pipe)
            pclose(f);
        else
            fclose(f);
#endif
    }
};
typedef unique_ptr<FILE, PipeCloser> FilePtr;

bool ends_with(const string& s, const string& suf) {
    return s.size() >= suf.size() &&
           s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

// Mở file thường, hoặc .gz qua "gzip -dc" (đường dẫn được đặt trong nháy
// đơn và từ chối nếu chứa nháy đơn, tránh chèn lệnh shell).
FilePtr open_input(const string& path) {
    if (ends_with(path, ".gz")) {
#ifdef _WIN32
        throw runtime_error("Hay giai nen file .gz truoc: " + path);
#else
        if (path.find('\'') != string::npos)
            throw runtime_error("Duong dan khong hop le: " + path);
        string cmd = "gzip -dc '" + path + "'";
        FILE* f = popen(cmd.c_str(), "r");
        if (!f) throw runtime_error("Khong mo duoc: " + path);
        return FilePtr(f, PipeCloser{true});
#endif
    }
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) throw runtime_error("Khong mo duoc: " + path);
    return FilePtr(f, PipeCloser{false});
}

string base_name(const string& path) {
    size_t p = path.find_last_of("/\\");
    string b = (p == string::npos) ? path : path.substr(p + 1);
    for (const char* ext : {".gz", ".gr", ".txt"})
        if (ends_with(b, ext)) b = b.substr(0, b.size() - strlen(ext));
    return b;
}

}  // namespace

DiGraph read_dimacs(const string& path) {
    FilePtr f = open_input(path);
    char line[512];
    long long n = -1, m = -1, seen = 0;
    vector<Arc> arcs;
    while (fgets(line, sizeof line, f.get())) {
        if (line[0] == 'p') {
            char kind[16];
            if (sscanf(line, "p %15s %lld %lld", kind, &n, &m) != 3 ||
                strcmp(kind, "sp") != 0 || n < 1 || m < 0 || n > INT32_MAX)
                throw runtime_error("Dong 'p' khong hop le trong " + path);
            arcs.reserve((size_t)m);
        } else if (line[0] == 'a') {
            long long u, v, w;
            if (n < 0) throw runtime_error("Cung xuat hien truoc dong 'p'");
            if (sscanf(line, "a %lld %lld %lld", &u, &v, &w) != 3 || u < 1 ||
                u > n || v < 1 || v > n || w < 0 || w > INT32_MAX)
                throw runtime_error("Dong 'a' khong hop le: " + string(line));
            arcs.push_back({(int32_t)(u - 1), (int32_t)(v - 1), (int32_t)w});
            ++seen;
        }
    }
    if (n < 0) throw runtime_error("Thieu dong 'p' trong " + path);
    if (seen != m)
        throw runtime_error("So cung doc duoc khac khai bao trong " + path);
    return build_digraph((int32_t)n, arcs, base_name(path));
}

DiGraph read_edge_list(const string& path, bool undirected, int32_t max_w,
                       uint64_t seed) {
    FilePtr f = open_input(path);
    mt19937_64 rng(seed);
    uniform_int_distribution<int32_t> W(1, max(1, max_w));
    unordered_map<long long, int32_t> id;
    auto get = [&](long long x) {
        auto it = id.find(x);
        if (it != id.end()) return it->second;
        int32_t k = (int32_t)id.size();
        id.emplace(x, k);
        return k;
    };
    vector<Arc> arcs;
    char line[512];
    while (fgets(line, sizeof line, f.get())) {
        if (line[0] == '#' || line[0] == '%' || line[0] == '\n') continue;
        long long a, b;
        if (sscanf(line, "%lld %lld", &a, &b) != 2)
            throw runtime_error("Dong khong hop le: " + string(line));
        int32_t u = get(a), v = get(b), w = W(rng);
        arcs.push_back({u, v, w});
        if (undirected) arcs.push_back({v, u, w});
    }
    if (id.empty()) throw runtime_error("Do thi rong: " + path);
    return build_digraph((int32_t)id.size(), arcs, base_name(path));
}

DiGraph gen_grid(int32_t rows, int32_t cols, int32_t max_w, uint64_t seed) {
    mt19937_64 rng(seed);
    uniform_int_distribution<int32_t> W(1, max(1, max_w));
    vector<Arc> arcs;
    auto idx = [&](int r, int c) { return r * cols + c; };
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            if (c + 1 < cols) {
                int32_t w = W(rng);
                arcs.push_back({idx(r, c), idx(r, c + 1), w});
                arcs.push_back({idx(r, c + 1), idx(r, c), w});
            }
            if (r + 1 < rows) {
                int32_t w = W(rng);
                arcs.push_back({idx(r, c), idx(r + 1, c), w});
                arcs.push_back({idx(r + 1, c), idx(r, c), w});
            }
        }
    return build_digraph(rows * cols, arcs,
                         "grid" + to_string(rows) + "x" + to_string(cols));
}

DiGraph gen_gnm(int32_t n, int64_t m, int32_t max_w, uint64_t seed) {
    mt19937_64 rng(seed);
    uniform_int_distribution<int32_t> V(0, n - 1), W(1, max(1, max_w));
    vector<Arc> arcs;
    arcs.reserve((size_t)m);
    while ((int64_t)arcs.size() < m) {
        int32_t u = V(rng), v = V(rng);
        if (u != v) arcs.push_back({u, v, W(rng)});
    }
    return build_digraph(n, arcs, "gnm_n" + to_string(n) + "_m" + to_string(m));
}

DiGraph gen_rgg_knn(int32_t n, int32_t k, uint64_t seed) {
    mt19937_64 rng(seed);
    uniform_real_distribution<double> U(0.0, 1.0);
    vector<double> x(n), y(n);
    for (int i = 0; i < n; ++i) x[i] = U(rng), y[i] = U(rng);

    // Lưới ô để tìm k láng giềng gần nhất nhanh (trung bình ~2 điểm/ô)
    int g = max(1, (int)sqrt(n / 2.0));
    vector<vector<int32_t>> cell((size_t)g * g);
    auto cid = [&](double v) { return min(g - 1, (int)(v * g)); };
    for (int i = 0; i < n; ++i) cell[(size_t)cid(y[i]) * g + cid(x[i])].push_back(i);

    vector<Arc> arcs;
    vector<pair<double, int32_t>> cand;
    for (int i = 0; i < n; ++i) {
        int cx = cid(x[i]), cy = cid(y[i]);
        for (int rad = 1;; ++rad) {
            cand.clear();
            for (int yy = max(0, cy - rad); yy <= min(g - 1, cy + rad); ++yy)
                for (int xx = max(0, cx - rad); xx <= min(g - 1, cx + rad); ++xx)
                    for (int32_t j : cell[(size_t)yy * g + xx])
                        if (j != i)
                            cand.push_back({hypot(x[i] - x[j], y[i] - y[j]), j});
            // Đủ k ứng viên trong bán kính chắc chắn (rad-1)/g thì dừng
            if ((int)cand.size() >= k || rad > g) {
                size_t kk = min(cand.size(), (size_t)k);
                partial_sort(cand.begin(), cand.begin() + kk, cand.end());
                double safe = (rad - 1) / (double)g;
                if (kk == (size_t)k && cand[kk - 1].first > safe && rad <= g)
                    continue;  // có thể còn điểm gần hơn ngoài vùng đã xét
                for (size_t t = 0; t < kk; ++t) {
                    int32_t w = max(1, (int32_t)llround(cand[t].first * 1e6));
                    arcs.push_back({i, cand[t].second, w});
                    arcs.push_back({cand[t].second, i, w});
                }
                break;
            }
        }
    }
    return build_digraph(n, arcs, "rgg_n" + to_string(n) + "_k" + to_string(k));
}

DiGraph gen_comb(int32_t t, int32_t r) {
    if (t < 1 || r < 1) throw invalid_argument("comb: t, r phai >= 1");
    vector<Arc> arcs;
    arcs.reserve((size_t)t + r);
    // Cung tới u_i dài hơn cả đường (r cạnh trọng số 1) và đôi một phân biệt
    for (int32_t i = 0; i < t; ++i) arcs.push_back({0, 1 + i, r + 1 + i});
    int32_t prev = 0;
    for (int32_t j = 0; j < r; ++j) {
        arcs.push_back({prev, 1 + t + j, 1});
        prev = 1 + t + j;
    }
    return build_digraph(1 + t + r, arcs, "comb_t" + to_string(t) + "_r" + to_string(r));
}

// ===========================================================================
// ĐỔI TRỌNG SỐ (RQ1b)
// ===========================================================================
static int32_t clamp_w(double x) {
    if (x < 1) return 1;
    if (x > 2.0e9) return 2000000000;
    return (int32_t)llround(x);
}

string reweight(DiGraph& g, const string& mode, double p, double h,
                double scale, uint64_t seed) {
    mt19937_64 rng(seed);
    vector<int32_t>& w = g.weight;
    if (mode == "real") return "real";
    if (w.empty()) return mode;
    if (scale <= 0) {
        vector<int32_t> c(w);
        nth_element(c.begin(), c.begin() + c.size() / 2, c.end());
        scale = max(1, c[c.size() / 2]);
    }
    char buf[96];
    auto heavy = [&](int32_t x) {
        return h <= 0 ? clamp_w(1e9 + x) : clamp_w((double)x * h);
    };
    if (mode == "shuffle") {
        shuffle(w.begin(), w.end(), rng);
        return "shuffle";
    }
    if (mode == "unit") {
        fill(w.begin(), w.end(), 1);
        return "unit";
    }
    if (mode == "uniform") {
        uniform_real_distribution<double> U(1.0, 2.0 * scale);
        for (auto& x : w) x = clamp_w(U(rng));
        snprintf(buf, sizeof buf, "uniform(mean=%.0f)", scale);
        return buf;
    }
    if (mode == "exp") {
        exponential_distribution<double> E(1.0 / scale);
        for (auto& x : w) x = clamp_w(E(rng));
        snprintf(buf, sizeof buf, "exp(mean=%.0f)", scale);
        return buf;
    }
    if (mode == "pareto") {
        double alpha = p > 1.0 ? p : 1.5;
        double xm = scale * (alpha - 1.0) / alpha;
        uniform_real_distribution<double> U(0.0, 1.0);
        for (auto& x : w) x = clamp_w(xm / pow(1.0 - U(rng), 1.0 / alpha));
        snprintf(buf, sizeof buf, "pareto(a=%.2f;mean=%.0f)", alpha, scale);
        return buf;
    }
    if (mode == "decoy") {
        if (p < 0 || p > 1) throw invalid_argument("decoy: p phai trong [0,1]");
        bernoulli_distribution B(p);
        vector<char> is_decoy(g.n);
        for (auto& d : is_decoy) d = B(rng);
        for (size_t i = 0; i < g.head.size(); ++i)
            if (is_decoy[g.head[i]]) w[i] = heavy(w[i]);
        snprintf(buf, sizeof buf, "decoy(p=%g;h=%g)", p, h);
        return buf;
    }
    if (mode == "bimodal") {
        if (p < 0 || p > 1) throw invalid_argument("bimodal: p phai trong [0,1]");
        bernoulli_distribution B(p);
        for (auto& x : w)
            if (B(rng)) x = heavy(x);
        snprintf(buf, sizeof buf, "bimodal(p=%g;h=%g)", p, h);
        return buf;
    }
    throw invalid_argument("reweight: mode khong ton tai: " + mode);
}
