#ifndef DARY_HEAP_H
#define DARY_HEAP_H

// d-ary min-heap mảng phẳng (lazy deletion), phần tử (key, vertex).
// Chỉ so sánh key (không tie-break theo vertex): so cặp làm chậm ~30%
// trên NY và không cần cho tính đúng của Dijkstra.
// d = 4 thường nhanh nhất trên CPU hiện đại: cây nông hơn binary heap,
// 4 con của một node nằm gọn trong 1 cache line (4 * 8 byte).

#include <stdexcept>
#include <utility>
#include <vector>

template <int D>
class DaryHeap {
    static_assert(D >= 2, "D >= 2");
    std::vector<std::pair<int, int>> a;  // (key, vertex)

   public:
    bool empty() const { return a.empty(); }
    int size() const { return (int)a.size(); }
    void clear() { a.clear(); }  // giữ capacity

    void push(int key, int vertex) {
        std::pair<int, int> x{key, vertex};
        size_t i = a.size();
        a.push_back(x);
        while (i > 0) {
            size_t p = (i - 1) / D;
            if (!(x.first < a[p].first)) break;
            a[i] = a[p];
            i = p;
        }
        a[i] = x;
    }

    std::pair<int, int> pop() {
        if (a.empty()) throw std::out_of_range("DaryHeap: pop tren heap rong");
        std::pair<int, int> top = a[0];
        std::pair<int, int> x = a.back();
        a.pop_back();
        size_t n = a.size();
        if (n == 0) return top;
        size_t i = 0;
        while (true) {
            size_t c = D * i + 1;
            if (c >= n) break;
            size_t best = c, end = c + D < n ? c + D : n;
            for (size_t k = c + 1; k < end; ++k)
                if (a[k].first < a[best].first) best = k;
            if (!(a[best].first < x.first)) break;
            a[i] = a[best];
            i = best;
        }
        a[i] = x;
        return top;
    }
};

#endif  // DARY_HEAP_H
