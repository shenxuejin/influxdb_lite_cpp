# CMake 最低版本要求
cmake_minimum_required(VERSION 3.20)

# FetchContent 获取 Catch2
include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.5.0
)
FetchContent_MakeAvailable(Catch2)

# 编译选项
target_compile_options(Catch2WithMain PRIVATE
    $<$<CONFIG:Debug>:-O0>
    $<$<CONFIG:Release>:-O2>
)

# 测试可执行文件宏
function(add_influxdb_lite_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE
        influxdb-lite
        Catch2::Catch2WithMain
    )
    target_include_directories(${name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
    )
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# 获取项目根目录
get_filename_component(PROJECT_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

# 单元测试
add_influxdb_lite_test(tests_unit_point ${PROJECT_ROOT_DIR}/tests/unit/point.tests.cpp)
add_influxdb_lite_test(tests_unit_database ${PROJECT_ROOT_DIR}/tests/unit/database.tests.cpp)
add_influxdb_lite_test(tests_unit_database_ops ${PROJECT_ROOT_DIR}/tests/unit/database_ops.tests.cpp)
add_influxdb_lite_test(tests_unit_query ${PROJECT_ROOT_DIR}/tests/unit/query.tests.cpp)
add_influxdb_lite_test(tests_unit_query_prefix ${PROJECT_ROOT_DIR}/tests/unit/query_prefix.tests.cpp)
add_influxdb_lite_test(tests_unit_error ${PROJECT_ROOT_DIR}/tests/unit/error.tests.cpp)
add_influxdb_lite_test(tests_unit_retention ${PROJECT_ROOT_DIR}/tests/unit/retention.tests.cpp)
add_influxdb_lite_test(tests_unit_cmake_config ${PROJECT_ROOT_DIR}/tests/unit/cmake_config.tests.cpp)
add_influxdb_lite_test(tests_unit_async_database ${PROJECT_ROOT_DIR}/tests/unit/async_database.tests.cpp)
add_influxdb_lite_test(tests_unit_write ${PROJECT_ROOT_DIR}/tests/unit/write.tests.cpp)
add_influxdb_lite_test(tests_unit_query_filter ${PROJECT_ROOT_DIR}/tests/unit/query_filter.tests.cpp)
add_influxdb_lite_test(tests_unit_async_advanced ${PROJECT_ROOT_DIR}/tests/unit/async_advanced.tests.cpp)
add_influxdb_lite_test(tests_unit_write_minimal ${PROJECT_ROOT_DIR}/tests/unit/write_minimal.tests.cpp)

# 集成测试
add_influxdb_lite_test(tests_integration_concurrent ${PROJECT_ROOT_DIR}/tests/integration/concurrent.tests.cpp)
add_influxdb_lite_test(tests_integration_full_workflow ${PROJECT_ROOT_DIR}/tests/integration/full_workflow.tests.cpp)
add_influxdb_lite_test(tests_integration_workflow ${PROJECT_ROOT_DIR}/tests/integration/workflow.tests.cpp)

# 性能基准测试（可选，需要 Google Benchmark）
if(INFLUXDB_LITE_BUILD_BENCHMARKS)
    # FetchContent 获取 Google Benchmark
    FetchContent_Declare(
        benchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG v1.9.0
    )
    FetchContent_MakeAvailable(benchmark)

    add_subdirectory(benchmark)
    message(STATUS "Benchmarks: enabled")
else()
    message(STATUS "Benchmarks: disabled (enable with -DINFLUXDB_LITE_BUILD_BENCHMARKS=ON)")
endif()

# FFI 开销基准测试（使用 Catch2，不需要 Google Benchmark）
add_influxdb_lite_test(tests_benchmark_ffi_overhead
    ${PROJECT_ROOT_DIR}/tests/benchmark/ffi_overhead.tests.cpp
)

# 打印测试配置信息
message(STATUS "Catch2 ${Catch2_VERSION} configured")
message(STATUS "Unit tests: 9")
message(STATUS "Integration tests: 2")
