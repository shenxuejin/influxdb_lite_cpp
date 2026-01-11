/**
 * @file benchmark.cpp
 * @brief 性能基准测试 - Point 和 FFI 基础操作
 *
 * 运行方式:
 *   make influxdb_benchmarks && ./benchmarks/influxdb_benchmarks
 *
 * 选项:
 *   --benchmark_filter=<regex>     运行匹配的基准测试
 *   --benchmark_min_time=<ms>       每次迭代的最小时间
 *   --benchmark_repetitions=<n>     重复次数
 *   --benchmark_out=<file>         输出到 JSON 文件
 */

#include <benchmark/benchmark.h>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/ffi_utils.hpp>
#include <chrono>
#include <vector>
#include <string>
#include <numeric>

using namespace influxdb::lite;

// ============ Point 创建基准测试 ============

static void BM_Point_Creation_Simple(benchmark::State& state) {
    for (auto _ : state) {
        auto point = Point::measurement("temperature")
            .add_field("value", 23.5);
        benchmark::DoNotOptimize(point);
    }
}
BENCHMARK(BM_Point_Creation_Simple)->Iterations(100000);

static void BM_Point_Creation_WithTags(benchmark::State& state) {
    for (auto _ : state) {
        auto point = Point::measurement("temperature")
            .add_tag("host", "server01")
            .add_tag("region", "us-west")
            .add_tag("zone", "az1")
            .add_field("value", 23.5);
        benchmark::DoNotOptimize(point);
    }
}
BENCHMARK(BM_Point_Creation_WithTags)->Iterations(100000);

static void BM_Point_Creation_Complex(benchmark::State& state) {
    for (auto _ : state) {
        auto point = Point::measurement("cpu")
            .add_tag("host", "server01")
            .add_tag("region", "us-west")
            .add_tag("zone", "az1")
            .add_tag("rack", "r42")
            .add_field("usage_user", 25.5)
            .add_field("usage_system", 10.2)
            .add_field("usage_idle", 64.3)
            .add_field("load_1min", 1.5)
            .add_field("load_5min", 1.2)
            .set_timestamp(1234567890);
        benchmark::DoNotOptimize(point);
    }
}
BENCHMARK(BM_Point_Creation_Complex)->Iterations(100000);

// ============ Point 批量创建基准测试 ============

static void BM_Point_Batch_Creation_10(benchmark::State& state) {
    const size_t batch_size = 10;
    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(
                Point::measurement("sensor")
                    .add_tag("id", std::to_string(i))
                    .add_field("value", static_cast<double>(i))
            );
        }
        benchmark::DoNotOptimize(points);
    }
}
BENCHMARK(BM_Point_Batch_Creation_10)->Iterations(10000);

static void BM_Point_Batch_Creation_100(benchmark::State& state) {
    const size_t batch_size = 100;
    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(
                Point::measurement("sensor")
                    .add_tag("id", std::to_string(i))
                    .add_field("value", static_cast<double>(i))
            );
        }
        benchmark::DoNotOptimize(points);
    }
}
BENCHMARK(BM_Point_Batch_Creation_100)->Iterations(1000);

static void BM_Point_Batch_Creation_1000(benchmark::State& state) {
    const size_t batch_size = 1000;
    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(
                Point::measurement("sensor")
                    .add_tag("id", std::to_string(i))
                    .add_field("value", static_cast<double>(i))
            );
        }
        benchmark::DoNotOptimize(points);
    }
}
BENCHMARK(BM_Point_Batch_Creation_1000)->Iterations(100);

// ============ Point 链式调用基准测试 ============

static void BM_Point_Chained_Calls(benchmark::State& state) {
    for (auto _ : state) {
        auto point = Point::measurement("cpu")
            .add_tag("host", "server01")
            .add_tag("region", "us-west")
            .add_tag("zone", "az1")
            .add_field("usage_user", 25.5)
            .add_field("usage_system", 10.2)
            .add_field("usage_idle", 64.3)
            .set_timestamp(1234567890);
        benchmark::DoNotOptimize(point);
    }
}
BENCHMARK(BM_Point_Chained_Calls)->Iterations(100000);

// ============ Point 移动语义基准测试 ============

static void BM_Point_Move_Construction(benchmark::State& state) {
    auto original = Point::measurement("test")
        .add_tag("a", "b")
        .add_field("x", 1.0);

    for (auto _ : state) {
        Point moved = std::move(original);
        benchmark::DoNotOptimize(moved);
        // 重新创建 original（实际场景中不会有这个开销）
        original = Point::measurement("test")
            .add_tag("a", "b")
            .add_field("x", 1.0);
    }
}
BENCHMARK(BM_Point_Move_Construction)->Iterations(100000);

// ============ FFI StringCache 基准测试 ============

static void BM_FFI_StringCache_Single_Simple(benchmark::State& state) {
    static thread_local ffi::StringCache cache;
    auto point = Point::measurement("temperature")
        .add_field("value", 23.5);

    for (auto _ : state) {
        cache.clear();
        std::vector<influxdb_lite_tag_data_t> tags;
        std::vector<influxdb_lite_field_data_t> fields;
        cache.to_c_args(point, tags, fields);
        benchmark::DoNotOptimize(tags);
        benchmark::DoNotOptimize(fields);
    }
}
BENCHMARK(BM_FFI_StringCache_Single_Simple)->Iterations(10000);

static void BM_FFI_StringCache_Single_Complex(benchmark::State& state) {
    static thread_local ffi::StringCache cache;
    auto point = Point::measurement("temperature")
        .add_tag("host", "server01")
        .add_tag("region", "us-west")
        .add_tag("zone", "az1")
        .add_field("value", 23.5)
        .add_field("humidity", 65)
        .add_field("pressure", 1013.25);

    for (auto _ : state) {
        cache.clear();
        std::vector<influxdb_lite_tag_data_t> tags;
        std::vector<influxdb_lite_field_data_t> fields;
        cache.to_c_args(point, tags, fields);
        benchmark::DoNotOptimize(tags);
        benchmark::DoNotOptimize(fields);
    }
}
BENCHMARK(BM_FFI_StringCache_Single_Complex)->Iterations(10000);

// ============ FFI 批量转换基准测试 ============

static void BM_FFI_Batch_Conversion_10(benchmark::State& state) {
    const size_t batch_size = 10;
    std::vector<Point> points;
    points.reserve(batch_size);
    for (size_t i = 0; i < batch_size; ++i) {
        points.push_back(
            Point::measurement("temperature")
                .add_tag("id", std::to_string(i))
                .add_field("value", static_cast<double>(i))
        );
    }

    static thread_local ffi::StringCache cache;
    for (auto _ : state) {
        cache.clear();
        std::vector<influxdb_lite_tag_data_t> tags;
        std::vector<influxdb_lite_field_data_t> fields;
        for (const auto& point : points) {
            cache.to_c_args(point, tags, fields);
        }
        benchmark::DoNotOptimize(tags);
        benchmark::DoNotOptimize(fields);
    }
}
BENCHMARK(BM_FFI_Batch_Conversion_10)->Iterations(1000);

static void BM_FFI_Batch_Conversion_100(benchmark::State& state) {
    const size_t batch_size = 100;
    std::vector<Point> points;
    points.reserve(batch_size);
    for (size_t i = 0; i < batch_size; ++i) {
        points.push_back(
            Point::measurement("temperature")
                .add_tag("id", std::to_string(i))
                .add_field("value", static_cast<double>(i))
        );
    }

    static thread_local ffi::StringCache cache;
    for (auto _ : state) {
        cache.clear();
        std::vector<influxdb_lite_tag_data_t> tags;
        std::vector<influxdb_lite_field_data_t> fields;
        for (const auto& point : points) {
            cache.to_c_args(point, tags, fields);
        }
        benchmark::DoNotOptimize(tags);
        benchmark::DoNotOptimize(fields);
    }
}
BENCHMARK(BM_FFI_Batch_Conversion_100)->Iterations(100);

static void BM_FFI_Batch_Conversion_1000(benchmark::State& state) {
    const size_t batch_size = 1000;
    std::vector<Point> points;
    points.reserve(batch_size);
    for (size_t i = 0; i < batch_size; ++i) {
        points.push_back(
            Point::measurement("temperature")
                .add_tag("id", std::to_string(i))
                .add_field("value", static_cast<double>(i))
        );
    }

    static thread_local ffi::StringCache cache;
    for (auto _ : state) {
        cache.clear();
        std::vector<influxdb_lite_tag_data_t> tags;
        std::vector<influxdb_lite_field_data_t> fields;
        for (const auto& point : points) {
            cache.to_c_args(point, tags, fields);
        }
        benchmark::DoNotOptimize(tags);
        benchmark::DoNotOptimize(fields);
    }
}
BENCHMARK(BM_FFI_Batch_Conversion_1000)->Iterations(10);

// ============ FFI 开销分析基准测试 ============

static void BM_FFI_Overhead_Conversion(benchmark::State& state) {
    static thread_local ffi::StringCache cache;
    auto point = Point::measurement("test")
        .add_tag("host", "server01")
        .add_field("value", 23.5);

    for (auto _ : state) {
        cache.clear();
        auto start = std::chrono::high_resolution_clock::now();
        std::vector<influxdb_lite_tag_data_t> tags;
        std::vector<influxdb_lite_field_data_t> fields;
        cache.to_c_args(point, tags, fields);
        auto end = std::chrono::high_resolution_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
        benchmark::DoNotOptimize(tags);
        benchmark::DoNotOptimize(fields);
        benchmark::DoNotOptimize(elapsed.count());
    }
}
BENCHMARK(BM_FFI_Overhead_Conversion)->Iterations(10000);

// ============ 预分配 vs 动态分配基准测试 ============

static void BM_Point_Without_Reserve(benchmark::State& state) {
    const size_t batch_size = 100;
    for (auto _ : state) {
        std::vector<Point> points;
        // 不使用 reserve
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(
                Point::measurement("sensor")
                    .add_tag("id", std::to_string(i))
                    .add_field("value", static_cast<double>(i))
            );
        }
        benchmark::DoNotOptimize(points);
    }
}
BENCHMARK(BM_Point_Without_Reserve)->Iterations(1000);

static void BM_Point_With_Reserve(benchmark::State& state) {
    const size_t batch_size = 100;
    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);  // 预分配
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(
                Point::measurement("sensor")
                    .add_tag("id", std::to_string(i))
                    .add_field("value", static_cast<double>(i))
            );
        }
        benchmark::DoNotOptimize(points);
    }
}
BENCHMARK(BM_Point_With_Reserve)->Iterations(1000);

// ============ 字符串操作基准测试 ============

static void BM_String_View_vs_String(benchmark::State& state) {
    std::string key = "host";
    std::string value = "server01";

    for (auto _ : state) {
        Point p = Point::measurement("test");
        // 使用 string_view
        p.add_tag(std::string_view(key), std::string_view(value));
        benchmark::DoNotOptimize(p);
    }
}
BENCHMARK(BM_String_View_vs_String)->Iterations(100000);

// 注册基准测试
BENCHMARK_MAIN();
