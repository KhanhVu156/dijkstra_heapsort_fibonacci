cmake_minimum_required(VERSION 3.10)

project(AlgorithmSuiteProject)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Python COMPONENTS Interpreter Development REQUIRED)
find_package(pybind11 CONFIG REQUIRED)

include_directories(src)

# Target 1: module Python "dijkstra_cpp".
# Bổ sung advanced_heaps.cpp để tránh lỗi linker
pybind11_add_module(dijkstra_cpp bindings/pybind_wrapper.cpp src/dijkstra.cpp src/fibonacci_heap.cpp src/advanced_heaps.cpp)

# Target 2: chương trình console "dijkstra".
# Bổ sung advanced_heaps.cpp
add_executable(dijkstra src/main.cpp src/dijkstra.cpp src/heapsort.cpp src/fibonacci_heap.cpp src/advanced_heaps.cpp)

target_link_options(dijkstra_cpp PRIVATE -static-libgcc -static-libstdc++)

# Cờ tối ưu hóa trình biên dịch
target_compile_options(dijkstra_cpp PRIVATE -O3 -flto -march=native)
target_compile_options(dijkstra PRIVATE -O3 -flto -march=native)
target_link_options(dijkstra PRIVATE -flto)