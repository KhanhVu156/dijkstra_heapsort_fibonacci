#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "dijkstra.h"

namespace py = pybind11;

// Chạy một thuật toán tìm đường. Lỗi đầu vào (đỉnh ngoài [1, n], trọng số âm,
// tên thuật toán sai...) được ném thành ValueError phía Python.
static py::dict run_py(int n, int s, int t,
                       const std::vector<std::tuple<int, int, int>>& edges,
                       const std::string& algorithm) {
    CSRGraph adj = build_csr(n, edges);
    PathResult r = run_algorithm(algorithm, n, s, t, adj);

    py::dict result;
    result["path"] = r.path;
    result["total"] = r.total;
    result["pops"] = r.ctr.pops;
    result["relaxations"] = r.ctr.relaxations;
    result["updates"] = r.ctr.updates;
    return result;
}

// Trả về mảng khoảng cách đầy đủ (chỉ số 1..n, -1 = không tới được).
static std::vector<int> distances_py(
    int n, int s, const std::vector<std::tuple<int, int, int>>& edges) {
    CSRGraph adj = build_csr(n, edges);
    if (s < 1 || s > n) throw std::invalid_argument("Dinh nguon khong hop le");
    std::vector<int> dist, parent;
    Counters ctr;
    dijkstra_csr(n, s, -1, adj, dist, parent, ctr);
    std::vector<int> out(dist.begin() + 1, dist.end());
    for (int& d : out)
        if (d == INF) d = -1;
    return out;
}

static std::vector<int> heapsort_py(std::vector<int> values) {
    std::vector<int> a(values.size() + 1);
    std::copy(values.begin(), values.end(), a.begin() + 1);
    heapsort_no_log(a);
    return std::vector<int>(a.begin() + 1, a.end());
}

PYBIND11_MODULE(dijkstra_cpp, m) {
    m.doc() = "Dijkstra (9 bien the hang doi uu tien) va Heapsort viet bang C++";
    m.def("run", &run_py, "Tim duong ngan nhat tu s den t", py::arg("n"),
          py::arg("s"), py::arg("t"), py::arg("edges"),
          py::arg("algorithm") = "csr");
    m.def("distances", &distances_py, "Khoang cach tu s toi moi dinh",
          py::arg("n"), py::arg("s"), py::arg("edges"));
    m.def("heapsort", &heapsort_py, "Sap xep tang dan bang Heapsort",
          py::arg("values"));
    m.def("algorithms", &algorithm_names, "Danh sach ten thuat toan");
}
