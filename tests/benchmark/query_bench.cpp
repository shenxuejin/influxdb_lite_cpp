/**
 * @file query_bench.cpp
 * @brief Query 性能基准测试
 *
 * 测试场景:
 *   - Query 构建性能
 *   - 各种过滤器的性能
 *   - 聚合操作性能
 *   - 大数据集查询性能
 */

#include <benchmark/benchmark.h>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/query.hpp>
#include <vector>
#include <string>

using namespace influxdb::lite;

// 辅助函数：创建测试数据集
static std::vector<Point> create_test_dataset(size_t count, size_t variations = 10) {
    std::vector<Point> points;
    points.reserve(count);

    for (size_t i = 0; i < count; ++i) {
        size_t variation = i % variations;
        points.push_back(
            Point::measurement("sensor")
                .add_tag("sensor_id", std::to_string(i))
                .add_tag("location", "dc_" + std::to_string(variation % 3))
                .add_tag("rack", "rack_" + std::to_string(variation % 5))
                .add_field("temperature", 20.0 + (i % 30))
                .add_field("humidity", 40.0 + (i % 50))
                .add_field("pressure", 1000.0 + (i % 200))
        );
    }

    return points;
}

// 辅助函数：准备带数据的数据库
static std::shared_ptr<Database> prepare_database_with_data(size_t count) {
    auto db = Database::open(std::string_view(":memory:"));
    auto points = create_test_dataset(count);
    db->write_batch(std::move(points));
    return db;
}

// ============ Query 构建基准测试 ============

static void BM_Query_Build_Simple(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto query = db->query()
            .on_measurement("sensor");
        benchmark::DoNotOptimize(query);
    }
}
BENCHMARK(BM_Query_Build_Simple)->Iterations(100000);

static void BM_Query_Build_With_Tags(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto query = db->query()
            .on_measurement("sensor")
            .where("location", "dc_1")
            .where("rack", "rack_2");
        benchmark::DoNotOptimize(query);
    }
}
BENCHMARK(BM_Query_Build_With_Tags)->Iterations(100000);

static void BM_Query_Build_Complex(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto query = db->query()
            .on_measurement("sensor")
            .where("location", "dc_1")
            .time_range(std::chrono::milliseconds(1000), std::chrono::milliseconds(5000))
            .limit(100)
            .offset(10);
        benchmark::DoNotOptimize(query);
    }
}
BENCHMARK(BM_Query_Build_Complex)->Iterations(100000);

static void BM_Query_Build_With_Aggregate(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto query = db->query()
            .on_measurement("sensor")
            .where("location", "dc_1")
            .mean();
        benchmark::DoNotOptimize(query);
    }
}
BENCHMARK(BM_Query_Build_With_Aggregate)->Iterations(100000);

// ============ 查询执行基准测试 ============

static void BM_Query_Execute_Empty_Result(benchmark::State& state) {
    auto db = prepare_database_with_data(1000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("nonexistent")
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Execute_Empty_Result)->Iterations(1000);

static void BM_Query_Execute_All(benchmark::State& state) {
    auto db = prepare_database_with_data(1000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Execute_All)->Iterations(1000);

static void BM_Query_Execute_With_Tag_Filter(benchmark::State& state) {
    auto db = prepare_database_with_data(10000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .where("location", "dc_1")
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Execute_With_Tag_Filter)->Iterations(1000);

static void BM_Query_Execute_With_Multiple_Tags(benchmark::State& state) {
    auto db = prepare_database_with_data(10000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .where("location", "dc_1")
            .where("rack", "rack_2")
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Execute_With_Multiple_Tags)->Iterations(1000);

// ============ 查询限制基准测试 ============

static void BM_Query_Execute_Limit_10(benchmark::State& state) {
    auto db = prepare_database_with_data(10000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .limit(10)
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Execute_Limit_10)->Iterations(1000);

static void BM_Query_Execute_Limit_100(benchmark::State& state) {
    auto db = prepare_database_with_data(10000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .limit(100)
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Execute_Limit_100)->Iterations(1000);

static void BM_Query_Execute_Limit_1000(benchmark::State& state) {
    auto db = prepare_database_with_data(10000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .limit(1000)
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Execute_Limit_1000)->Iterations(100);

// ============ 聚合查询基准测试 ============

static void BM_Query_Aggregate_Count(benchmark::State& state) {
    auto db = prepare_database_with_data(1000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .count()
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Aggregate_Count)->Iterations(1000);

static void BM_Query_Aggregate_Mean(benchmark::State& state) {
    auto db = prepare_database_with_data(1000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .mean()
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Aggregate_Mean)->Iterations(1000);

static void BM_Query_Aggregate_Sum(benchmark::State& state) {
    auto db = prepare_database_with_data(1000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .sum()
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Aggregate_Sum)->Iterations(1000);

static void BM_Query_Aggregate_Min(benchmark::State& state) {
    auto db = prepare_database_with_data(1000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .min()
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Aggregate_Min)->Iterations(1000);

static void BM_Query_Aggregate_Max(benchmark::State& state) {
    auto db = prepare_database_with_data(1000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .max()
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Aggregate_Max)->Iterations(1000);

// ============ 大数据集查询基准测试 ============

static void BM_Query_Large_Dataset_10K(benchmark::State& state) {
    auto db = prepare_database_with_data(10000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Large_Dataset_10K)->Iterations(100);

static void BM_Query_Large_Dataset_100K(benchmark::State& state) {
    auto db = prepare_database_with_data(100000);

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .limit(1000)
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Query_Large_Dataset_100K)->Iterations(10);

// ============ 链式调用 vs 分步构建对比 ============

static void BM_Query_Chained_Build(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto query = db->query()
            .on_measurement("sensor")
            .where("location", "dc_1")
            .where("rack", "rack_2")
            .limit(100);
        benchmark::DoNotOptimize(query);
    }
}
BENCHMARK(BM_Query_Chained_Build)->Iterations(100000);

static void BM_Query_Step_Build(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto query = db->query();
        query.on_measurement("sensor");
        query.where("location", "dc_1");
        query.where("rack", "rack_2");
        query.limit(100);
        benchmark::DoNotOptimize(query);
    }
}
BENCHMARK(BM_Query_Step_Build)->Iterations(100000);

// 注册基准测试
