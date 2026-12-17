cmake_minimum_required(VERSION 3.14)

project(AlgorithmSuiteProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(BUILD_PYTHON_MODULE "Build module Python dijkstra_cpp (can pybind11)" ON)
option(ENABLE_NATIVE_OPT "Bat -march=native (khong dung khi phat hanh binary)" OFF)
option(ENABLE_LTO "Bat Link Time Optimization" ON)
option(ENABLE_SANITIZERS "Build voi AddressSanitizer + UBSan (debug)" OFF)
option(BUILD_TESTING "Build unit test" ON)

# ---------------------------------------------------------------------------
# Thư viện lõi dùng chung cho CLI, unit test và module Python
# ---------------------------------------------------------------------------
add_library(algo_core STATIC
    src/dijkstra.cpp
    src/heapsort.cpp
    src/fibonacci_heap.cpp
    src/advanced_heaps.cpp)
target_include_directories(algo_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
set_target_properties(algo_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    target_compile_options(algo_core PUBLIC /W4 /utf-8)
else()
    target_compile_options(algo_core PUBLIC -Wall -Wextra)
    if(ENABLE_NATIVE_OPT)
        target_compile_options(algo_core PUBLIC -march=native)
    endif()
    if(ENABLE_SANITIZERS)
        target_compile_options(algo_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        target_link_options(algo_core PUBLIC -fsanitize=address,undefined)
    endif()
endif()

if(ENABLE_LTO AND NOT ENABLE_SANITIZERS)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT ipo_ok OUTPUT ipo_msg LANGUAGES CXX)
    if(ipo_ok)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    endif()
endif()

# ---------------------------------------------------------------------------
# Hạ tầng thực nghiệm RQ1 (working-set của Dijkstra trên đồ thị có hướng)
# ---------------------------------------------------------------------------
add_library(rq1_core STATIC src/graph_io.cpp)
target_include_directories(rq1_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(rq1_core PUBLIC algo_core)
add_executable(ws_profile tools/ws_profile.cpp)
target_link_libraries(ws_profile PRIVATE rq1_core)
add_executable(bench_sssp tools/bench_sssp.cpp)
target_link_libraries(bench_sssp PRIVATE rq1_core)

# ---------------------------------------------------------------------------
# Chương trình console
# ---------------------------------------------------------------------------
add_executable(dijkstra src/main.cpp)
target_link_libraries(dijkstra PRIVATE algo_core)
if(MINGW)
    # Chạy được trên Windows mà không cần copy libstdc++/libgcc DLL
    target_link_options(dijkstra PRIVATE -static-libgcc -static-libstdc++)
endif()

# ---------------------------------------------------------------------------
# Module Python (tuỳ chọn): bỏ qua nếu không có pybind11 thay vì làm hỏng build
# ---------------------------------------------------------------------------
if(BUILD_PYTHON_MODULE)
    find_package(Python COMPONENTS Interpreter Development.Module QUIET)
    find_package(pybind11 CONFIG QUIET)
    if(pybind11_FOUND)
        pybind11_add_module(dijkstra_cpp bindings/pybind_wrapper.cpp)
        target_link_libraries(dijkstra_cpp PRIVATE algo_core)
        if(MINGW)
            target_link_options(dijkstra_cpp PRIVATE -static-libgcc -static-libstdc++)
        endif()
        message(STATUS "pybind11 found: building Python module dijkstra_cpp")
    else()
        message(STATUS "pybind11 not found: skipping Python module (pip install pybind11)")
    endif()
endif()

# ---------------------------------------------------------------------------
# Kiểm thử: ctest
# ---------------------------------------------------------------------------
if(BUILD_TESTING)
    enable_testing()
    add_executable(unit_tests tests/unit_tests.cpp)
    target_link_libraries(unit_tests PRIVATE algo_core)
    add_test(NAME unit_tests COMMAND unit_tests)
    add_executable(rq1_tests tests/rq1_tests.cpp)
    target_link_libraries(rq1_tests PRIVATE rq1_core)
    add_test(NAME rq1_tests COMMAND rq1_tests)

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME cli_test_suite
                 COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_suite.py
                         --exe $<TARGET_FILE:dijkstra> --fuzz 300)
    endif()
endif()
