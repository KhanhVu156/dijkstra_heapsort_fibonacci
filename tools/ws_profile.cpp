// ===========================================================================
// ws_profile — RQ1: đo cấu trúc working-set của Dijkstra trên đồ thị thực.
//
// Ví dụ:
//   ws_profile --dimacs data/raw/USA-road-d.NY.gr.gz --family road
//              --sources 20 --seed 1 --outdir results/rq1
//   ws_profile --edges data/raw/com-youtube.ungraph.txt.gz --undirected
//              --maxw 1000 --family social --outdir results/rq1
//   ws_profile --grid 512 512 --maxw 1000 --family synthetic ...
//   ws_profile --gnm 262144 1048576 --maxw 1000 ...
//   ws_profile --rgg 262144 4 ...
//
// Hai mô hình heap:
//   dk   : mỗi đỉnh chèn 1 lần, cải thiện dist -> decrease_key
//          (Fibonacci/Pairing/Hollow/timestamp-optimal heap).
//   lazy : mỗi lần cải thiện dist -> push bản ghi mới, bản ghi cũ bị bỏ qua
//          khi pop (binary heap + lazy deletion, cách làm phổ biến nhất).
// Quy tắc phá hoà (dist, vertex) cố định nên chuỗi thao tác là tất định.
//
// Đầu ra (ghi nối tiếp, tự thêm header nếu file mới) trong --outdir:
//   ws_summary.csv  một dòng / (đồ thị, mô hình, nguồn)
//   ws_rank.csv     tổng tích luỹ tại lần pop thứ 2^r (Dijkstra rank)
//   ws_hist.csv     histogram floor(log2(1+x)) gộp mọi nguồn
// ===========================================================================
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <queue>
#include <random>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <tuple>
#include <vector>

#include "graph_io.h"
#include "ws_dijkstra.h"
#include "ws_metrics.h"

using namespace std;
using namespace ws;

// ---------------------------------------------------------------------------
static bool file_exists(const string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0;
}

static void ensure_dir(const string& dir) {
    // Tạo từng cấp thư mục (giống mkdir -p)
    for (size_t i = 1; i <= dir.size(); ++i) {
        if (i == dir.size() || dir[i] == '/') {
            string part = dir.substr(0, i);
            if (!file_exists(part) && mkdir(part.c_str(), 0755) != 0 && !file_exists(part))
                throw runtime_error("Khong tao duoc thu muc " + part);
        }
    }
}

static ofstream open_csv(const string& path, const char* header) {
    bool fresh = !file_exists(path);
    ofstream f(path, ios::app);
    if (!f) throw runtime_error("Khong mo duoc " + path);
    if (fresh) f << header << "\n";
    return f;
}

static void usage() {
    cerr << "Dung: ws_profile (--dimacs F | --edges F [--undirected] | --grid R C |"
            " --gnm N M | --rgg N K) [--maxw W] [--family NAME] [--sources K]"
            " [--seed S] [--model dk|lazy|both] [--name LABEL] [--outdir DIR]"
            " [--reweight real|shuffle|unit|uniform|exp|pareto|decoy|bimodal]"
            " [--rw-p P] [--rw-h H] [--rw-scale S]\n";
    exit(2);
}

int main(int argc, char** argv) {
    string dimacs, edges, name_override, family = "unknown", rw_mode = "real", weights_label, outdir = ".", model = "both";
    bool undirected = false;
    int grid_r = 0, grid_c = 0, rgg_k = 0;
    int64_t gnm_n = 0, gnm_m = 0, rgg_n = 0;
    int32_t maxw = 1000;
    int sources = 20;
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
        else if (a == "--maxw") need(1), maxw = atoi(argv[++i]);
        else if (a == "--family") need(1), family = argv[++i];
        else if (a == "--name") need(1), name_override = argv[++i];
        else if (a == "--reweight") need(1), rw_mode = argv[++i];
        else if (a == "--rw-p") need(1), rw_p = atof(argv[++i]);
        else if (a == "--rw-h") need(1), rw_h = atof(argv[++i]);
        else if (a == "--rw-scale") need(1), rw_scale = atof(argv[++i]);
        else if (a == "--weights-label") need(1), weights_label = argv[++i];
        else if (a == "--sources") need(1), sources = atoi(argv[++i]);
        else if (a == "--seed") need(1), seed = strtoull(argv[++i], nullptr, 10);
        else if (a == "--model") need(1), model = argv[++i];
        else if (a == "--outdir") need(1), outdir = argv[++i];
        else usage();
    }
    if (model != "dk" && model != "lazy" && model != "both") usage();

    DiGraph g;
    auto t0 = chrono::steady_clock::now();
    try {
        if (!dimacs.empty()) g = read_dimacs(dimacs);
        else if (!edges.empty()) g = read_edge_list(edges, undirected, maxw, seed);
        else if (grid_r > 0) g = gen_grid(grid_r, grid_c, maxw, seed);
        else if (gnm_n > 0) g = gen_gnm((int32_t)gnm_n, gnm_m, maxw, seed);
        else if (rgg_n > 0) g = gen_rgg_knn((int32_t)rgg_n, rgg_k, seed);
        else usage();
    } catch (const exception& e) {
        cerr << "LOI: " << e.what() << "\n";
        return 1;
    }
    if (!name_override.empty()) g.name = name_override;
    string weights;
    try {
        weights = reweight(g, rw_mode, rw_p, rw_h, rw_scale, seed + 7777);
        if (!weights_label.empty()) weights = weights_label;
    } catch (const exception& e) {
        cerr << "LOI: " << e.what() << "\n";
        return 1;
    }
    double load_s = chrono::duration<double>(chrono::steady_clock::now() - t0).count();
    cerr << g.name << ": n=" << g.n << " m=" << g.m() << " weights=" << weights
         << " (doc " << load_s << " s)\n";

    ofstream fs, fr, fh;
    try {
    ensure_dir(outdir);
    fs = open_csv(outdir + "/ws_summary.csv",
        "graph,family,weights,n,m,model,source,reached,pops,pushes,decreases,"
        "sum_log_S,sum_log_TS,sum_log_TSD,sum_log_LY");
    fr = open_csv(outdir + "/ws_rank.csv",
        "graph,family,weights,model,source,rank,pops,sum_log_S,sum_log_TS,sum_log_LY");
    fh = open_csv(outdir + "/ws_hist.csv", "graph,family,weights,model,metric,bucket,count");
    } catch (const exception& e) {
        cerr << "LOI: " << e.what() << "\n";
        return 1;
    }

    mt19937_64 rng(seed ^ 0x9E3779B97F4A7C15ULL);
    uniform_int_distribution<int32_t> pick(0, g.n - 1);
    vector<string> models;
    if (model != "lazy") models.push_back("dk");
    if (model != "dk") models.push_back("lazy");

    LogHistogram agg[2];
    for (int k = 0; k < sources; ++k) {
        int32_t s = pick(rng);
        vector<int64_t> ref;
        for (size_t mi = 0; mi < models.size(); ++mi) {
            const string& md = models[mi];
            size_t cap = (md == "dk") ? (size_t)g.n : (size_t)g.m() + 1;
            WorkingSetProfiler prof(cap, cap);
            vector<int64_t> dist = (md == "dk") ? run_dk(g, s, prof) : run_lazy(g, s, prof);
            // Kiểm tra chéo: hai mô hình phải cho cùng khoảng cách
            if (ref.empty()) ref = dist;
            else if (dist != ref) {
                cerr << "LOI: dk va lazy cho khoang cach khac nhau (nguon " << s << ")\n";
                return 3;
            }
            int64_t reached = 0;
            for (int64_t d : dist) reached += (d != DINF);
            const WsTotals& t = prof.totals;
            fs << g.name << ',' << family << ',' << weights << ',' << g.n << ',' << g.m() << ',' << md << ','
               << s << ',' << reached << ',' << t.pops << ',' << t.pushes << ','
               << t.decreases << ',' << t.logS << ',' << t.logTS << ',' << t.logTSD << ','
               << t.logLY << '\n';
            for (size_t r = 0; r < prof.rank_prefix.size(); ++r) {
                const WsTotals& p = prof.rank_prefix[r];
                fr << g.name << ',' << family << ',' << weights << ',' << md << ',' << s << ',' << r << ','
                   << p.pops << ',' << p.logS << ',' << p.logTS << ',' << p.logLY << '\n';
            }
            for (int b = 0; b < 64; ++b) {
                agg[mi].S[b] += prof.hist.S[b];
                agg[mi].TS[b] += prof.hist.TS[b];
                agg[mi].LY[b] += prof.hist.LY[b];
            }
            cerr << "  nguon " << s << " [" << md << "] reached=" << reached
                 << " R_TS=" << (t.logS > 0 ? t.logTS / t.logS : 0)
                 << " R_LY=" << (t.logS > 0 ? t.logLY / t.logS : 0) << "\n";
        }
    }
    for (size_t mi = 0; mi < models.size(); ++mi) {
        const char* names[3] = {"S", "TS", "LY"};
        const vector<int64_t>* hs[3] = {&agg[mi].S, &agg[mi].TS, &agg[mi].LY};
        for (int q = 0; q < 3; ++q)
            for (int b = 0; b < 64; ++b)
                if ((*hs[q])[b])
                    fh << g.name << ',' << family << ',' << weights << ',' << models[mi] << ',' << names[q]
                       << ',' << b << ',' << (*hs[q])[b] << '\n';
    }
    return 0;
}
