#ifndef WS_METRICS_H
#define WS_METRICS_H

// ===========================================================================
// RQ1: ĐO CẤU TRÚC "WORKING-SET" CỦA CHUỖI THAO TÁC HEAP TRONG DIJKSTRA
//
// Bộ đo không phụ thuộc cài đặt heap: nó chỉ quan sát chuỗi sự kiện
// insert / decrease_key / pop mà Dijkstra sinh ra (chuỗi này được xác định
// hoàn toàn bởi đồ thị, nguồn và quy tắc phá hoà (dist, vertex)).
//
// Với mỗi phần tử x bị pop, ghi nhận:
//   S(x)   số phần tử đang nằm trong heap ngay trước khi pop x.
//          log2 S là chi phí kiểu binary heap (cận worst-case).
//   TS(x)  số lần push xảy ra sau khi x được chèn và trước khi x bị pop
//          (b - a trong định nghĩa "timestamp optimal", van der Hoog et al.
//          ESA 2025). Heap timestamp-optimal pop x trong O(1 + log TS(x)).
//   TSD(x) như TS nhưng tính từ lần decrease_key CUỐI cùng của x (mô phỏng
//          cài đặt coi decrease_key như chèn lại).
//   LY(x)  số phần tử được chèn SAU x và vẫn còn trong heap khi x bị pop.
//          Luôn có LY(x) <= TS(x) và LY(x) <= S(x).
//
// Đại lượng tổng hợp: tổng log2(1 + ·) trên mọi lần pop. Tỷ lệ
//   R_TS = Σ log2(1+TS) / Σ log2(1+S)
// đo "khoảng trống beyond-worst-case": R_TS nhỏ nghĩa là heap
// timestamp-optimal có tiềm năng giảm mạnh chi phí so với binary heap.
//
// LƯU Ý: đây là các đại lượng PROXY (đếm thông tin, bỏ qua hằng số). Quan hệ
// chính xác với định nghĩa working-set của Haeupler et al. (FOCS 2024) cần
// được đối chiếu với bài gốc trước khi viết bài.
// ===========================================================================

#include <cmath>
#include <cstdint>
#include <vector>

class FenwickTree {
    std::vector<int32_t> t;

   public:
    explicit FenwickTree(size_t n = 0) : t(n + 1, 0) {}
    void reset(size_t n) { t.assign(n + 1, 0); }
    size_t size() const { return t.size() - 1; }
    void add(size_t i, int32_t v) {  // i: 1-based
        for (; i < t.size(); i += i & (~i + 1)) t[i] += v;
    }
    int64_t prefix(size_t i) const {  // tổng [1, i]
        int64_t s = 0;
        for (; i > 0; i -= i & (~i + 1)) s += t[i];
        return s;
    }
};

struct PopRecord {
    int64_t S, TS, TSD, LY;
};

struct WsTotals {
    int64_t pops = 0, pushes = 0, decreases = 0;
    double logS = 0, logTS = 0, logTSD = 0, logLY = 0;
    void add(const PopRecord& r) {
        pops++;
        logS += std::log2(1.0 + (double)r.S);
        logTS += std::log2(1.0 + (double)r.TS);
        logTSD += std::log2(1.0 + (double)r.TSD);
        logLY += std::log2(1.0 + (double)r.LY);
    }
};

// Histogram theo bucket floor(log2(1 + value)), 0..63
struct LogHistogram {
    std::vector<int64_t> S, TS, LY;
    LogHistogram() : S(64, 0), TS(64, 0), LY(64, 0) {}
    static int bucket(int64_t v) {
        int b = 0;
        uint64_t x = (uint64_t)v + 1;
        while (x > 1) x >>= 1, ++b;
        return b;
    }
    void add(const PopRecord& r) {
        S[bucket(r.S)]++;
        TS[bucket(r.TS)]++;
        LY[bucket(r.LY)]++;
    }
};

/**
 * Bộ ghi nhận cho MỘT lượt chạy Dijkstra. "item" là chỉ số do người gọi cấp
 * (đỉnh trong mô hình decrease-key; mã bản ghi trong mô hình lazy), nằm
 * trong [0, max_items).
 */
class WorkingSetProfiler {
    int64_t clock = 0;  // số lần push đã xảy ra
    int64_t live = 0;
    std::vector<int64_t> ins_stamp, dec_stamp;
    FenwickTree alive_by_stamp;

   public:
    WsTotals totals;
    LogHistogram hist;
    // Tổng tích luỹ tại các lần pop thứ 2^r (Dijkstra rank r = 0, 1, ...)
    std::vector<WsTotals> rank_prefix;

    WorkingSetProfiler(size_t max_items, size_t max_pushes)
        : ins_stamp(max_items, -1),
          dec_stamp(max_items, -1),
          alive_by_stamp(max_pushes) {}

    void on_insert(int64_t item) {
        ++clock;
        ++live;
        totals.pushes++;
        ins_stamp[item] = clock;
        dec_stamp[item] = clock;
        alive_by_stamp.add((size_t)clock, 1);
    }

    void on_decrease(int64_t item) {
        totals.decreases++;
        dec_stamp[item] = clock;
    }

    PopRecord on_pop(int64_t item) {
        PopRecord r;
        int64_t a = ins_stamp[item];
        r.S = live;
        r.TS = clock - a;
        r.TSD = clock - dec_stamp[item];
        r.LY = alive_by_stamp.prefix((size_t)clock) -
               alive_by_stamp.prefix((size_t)a);
        alive_by_stamp.add((size_t)a, -1);
        --live;
        totals.add(r);
        hist.add(r);
        int64_t p = totals.pops;
        if ((p & (p - 1)) == 0) rank_prefix.push_back(totals);  // p = 2^r
        return r;
    }
};

#endif  // WS_METRICS_H
