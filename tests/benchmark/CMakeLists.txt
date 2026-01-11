# 基准测试 CMakeLists.txt

# 获取项目根目录
get_filename_component(PROJECT_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# 如果启用了 Google Benchmark，创建完整的基准测试可执行文件
if(INFLUXDB_LITE_BUILD_BENCHMARKS)
    # 源文件列表
    set(BENCHMARK_SOURCES
        benchmark.cpp
        database_bench.cpp
        query_bench.cpp
        concurrent_bench.cpp
    )

    # 主要的基准测试可执行文件
    add_executable(influxdb_benchmarks ${BENCHMARK_SOURCES})

    target_link_libraries(influxdb_benchmarks PRIVATE
        benchmark::benchmark
        benchmark::benchmark_main
        influxdb-lite
    )

    target_include_directories(influxdb_benchmarks PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../include
    )

    # 基准测试需要在 Release 模式下运行才能获得准确结果
    set_target_properties(influxdb_benchmarks PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/benchmarks
    )

    # 输出目录
    file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/benchmarks)

    message(STATUS "========================================")
    message(STATUS "Google Benchmark configured")
    message(STATUS "  Executable: ${CMAKE_BINARY_DIR}/benchmarks/influxdb_benchmarks")
    message(STATUS "  Quick run: make influxdb_benchmarks && ./benchmarks/influxdb_benchmarks")
    message(STATUS "  Options:")
    message(STATUS "    --benchmark_filter=<regex>     Run only benchmarks matching regex")
    message(STATUS "    --benchmark_min_time=<ms>       Minimum time per iteration")
    message(STATUS "    --benchmark_repetitions=<n>     Number of repetitions")
    message(STATUS "    --benchmark_out=<file>         Output to JSON file")
    message(STATUS "========================================")
else()
    message(STATUS "Benchmarks: disabled (enable with -DINFLUXDB_LITE_BUILD_BENCHMARKS=ON)")
endif()

# 创建性能报告目标
if(INFLUXDB_LITE_BUILD_BENCHMARKS)
    # 生成 JSON 格式性能报告
    add_custom_target(benchmarks_report
        COMMAND ${CMAKE_BINARY_DIR}/benchmarks/influxdb_benchmarks
            --benchmark_out=${CMAKE_BINARY_DIR}/benchmarks/benchmark_report.json
            --benchmark_out_format=json
            --benchmark_repetitions=5
            --benchmark_report_aggregates=true
        DEPENDS influxdb_benchmarks
        COMMENT "Generating performance benchmark report..."
        VERBATIM
    )

    # 生成控制台和 CSV 格式报告
    add_custom_target(benchmarks_report_csv
        COMMAND ${CMAKE_BINARY_DIR}/benchmarks/influxdb_benchmarks
            --benchmark_out=${CMAKE_BINARY_DIR}/benchmarks/benchmark_report.csv
            --benchmark_out_format=csv
            --benchmark_repetitions=5
        DEPENDS influxdb_benchmarks
        COMMENT "Generating CSV performance report..."
        VERATIM
    )

    # 快速基准测试（单次迭代，用于快速验证）
    add_custom_target(benchmarks_quick
        COMMAND ${CMAKE_BINARY_DIR}/benchmarks/influxdb_benchmarks
            --benchmark_min_time=100ms
            --benchmark_repetitions=1
        DEPENDS influxdb_benchmarks
        COMMENT "Running quick benchmarks..."
        VERATIM
    )

    # 完整基准测试（多次迭代，用于正式报告）
    add_custom_target(benchmarks_full
        COMMAND ${CMAKE_BINARY_DIR}/benchmarks/influxdb_benchmarks
            --benchmark_min_time=1000ms
            --benchmark_repetitions=10
            --benchmark_out=${CMAKE_BINARY_DIR}/benchmarks/benchmark_full.json
            --benchmark_out_format=json
        DEPENDS influxdb_benchmarks
        COMMENT "Running full benchmark suite..."
        VERATIM
    )

    # FFI 专用基准测试
    add_custom_target(benchmarks_ffi
        COMMAND ${CMAKE_BINARY_DIR}/benchmarks/influxdb_benchmarks
            --benchmark_filter=FFI
            --benchmark_min_time=500ms
            --benchmark_repetitions=5
            --benchmark_out=${CMAKE_BINARY_DIR}/benchmarks/benchmark_ffi.json
            --benchmark_out_format=json
        DEPENDS influxdb_benchmarks
        COMMENT "Running FFI overhead benchmarks..."
        VERATIM
    )

    # 添加到 "make benchmarks" 伪目标
    add_custom_target(benchmarks)
    add_dependencies(benchmarks benchmarks_full)
endif()
