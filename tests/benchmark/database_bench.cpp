/**
 * @file database_bench.cpp
 * @brief Database 性能基准测试
 *
 * 测试场景:
 *   - 单点写入性能
 *   - 批量写入性能
 *   - 查询性能
 *   - 数据库打开/关闭性能
 */

#include <benchmark/benchmark.h>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/query.hpp>
#include <vector>
#include <string>
#include <fstream>
#include <cstdio>

using namespace influxdb::lite;

// 辅助函数：清理测试数据库
static void cleanup_test_db(const std::string& path) {
    std::remove(path.c_str());
}

// 辅助函数：创建测试点
static Point create_test_point(size_t id, size_t tag_count = 3, size_t field_count = 5) {
    auto point = Point::measurement("sensor")
        .add_tag("sensor_id", std::to_string(id))
        .add_tag("location", "datacenter_1");

    for (size_t i = 2; i < tag_count; ++i) {
        point.add_tag("tag_" + std::to_string(i), "value_" + std::to_string(i));
    }

    for (size_t i = 0; i < field_count; ++i) {
        point.add_field("field_" + std::to_string(i), static_cast<double>(id * 100 + i));
    }

    return point;
}

// ============ 数据库打开/关闭基准测试 ============

static void BM_Database_Open_Close_InMemory(benchmark::State& state) {
    for (auto _ : state) {
        auto db = Database::open(std::string_view(":memory:"));
        benchmark::DoNotOptimize(db);
    }
}
BENCHMARK(BM_Database_Open_Close_InMemory)->Iterations(1000);

static void BM_Database_Open_Close_File(benchmark::State& state) {
    const std::string db_path = ":benchmarks_db_test.db";

    for (auto _ : state) {
        cleanup_test_db(db_path);
        auto db = Database::open(std::filesystem::path(db_path));
        benchmark::DoNotOptimize(db);
    }

    // 清理
    cleanup_test_db(db_path);
}
BENCHMARK(BM_Database_Open_Close_File)->Iterations(100);

// ============ 单点写入基准测试 ============

static void BM_Database_Write_Single(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    auto point = create_test_point(1);

    for (auto _ : state) {
        db->write(Point::measurement("sensor")
            .add_tag("id", "1")
            .add_field("value", 42.0));
    }
}
BENCHMARK(BM_Database_Write_Single)->Iterations(10000);

static void BM_Database_Write_Single_Complex(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    size_t counter = 0;

    for (auto _ : state) {
        db->write(create_test_point(counter++, 5, 10));
    }
}
BENCHMARK(BM_Database_Write_Single_Complex)->Iterations(10000);

// ============ 批量写入基准测试 ============

static void BM_Database_Write_Batch_10(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    const size_t batch_size = 10;

    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(create_test_point(i));
        }
        db->write_batch(std::move(points));
    }
}
BENCHMARK(BM_Database_Write_Batch_10)->Iterations(1000);

static void BM_Database_Write_Batch_100(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    const size_t batch_size = 100;

    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(create_test_point(i));
        }
        db->write_batch(std::move(points));
    }
}
BENCHMARK(BM_Database_Write_Batch_100)->Iterations(100);

static void BM_Database_Write_Batch_1000(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    const size_t batch_size = 1000;

    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(create_test_point(i, 2, 3));
        }
        db->write_batch(std::move(points));
    }
}
BENCHMARK(BM_Database_Write_Batch_1000)->Iterations(10);

static void BM_Database_Write_Batch_10000(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    const size_t batch_size = 10000;

    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(create_test_point(i, 1, 2));
        }
        db->write_batch(std::move(points));
    }
}
BENCHMARK(BM_Database_Write_Batch_10000)->Iterations(1);

// ============ 批量写入 vs 单点写入对比 ============

static void BM_Database_Write_Comparison_Batch(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    const size_t total_points = 1000;

    // 批量写入
    std::vector<Point> points;
    points.reserve(total_points);
    for (size_t i = 0; i < total_points; ++i) {
        points.push_back(create_test_point(i, 2, 3));
    }

    for (auto _ : state) {
        db->write_batch(std::move(points));
        // 重新创建点（实际场景不需要）
        points.clear();
        points.reserve(total_points);
        for (size_t i = 0; i < total_points; ++i) {
            points.push_back(create_test_point(i, 2, 3));
        }
    }
}
BENCHMARK(BM_Database_Write_Comparison_Batch)->Iterations(10);

static void BM_Database_Write_Comparison_Single(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    const size_t total_points = 1000;

    for (auto _ : state) {
        // 单点写入
        for (size_t i = 0; i < total_points; ++i) {
            db->write(create_test_point(i, 2, 3));
        }
    }
}
BENCHMARK(BM_Database_Write_Comparison_Single)->Iterations(10);

// ============ 查询性能基准测试 ============

static void BM_Database_Query_Empty(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Database_Query_Empty)->Iterations(1000);

static void BM_Database_Query_With_100_Points(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    // 预先写入 100 个点
    std::vector<Point> points;
    points.reserve(100);
    for (size_t i = 0; i < 100; ++i) {
        points.push_back(create_test_point(i));
    }
    db->write_batch(std::move(points));

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Database_Query_With_100_Points)->Iterations(1000);

static void BM_Database_Query_With_Filter(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    // 预先写入 1000 个点
    std::vector<Point> points;
    points.reserve(1000);
    for (size_t i = 0; i < 1000; ++i) {
        points.push_back(create_test_point(i));
    }
    db->write_batch(std::move(points));

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .where("sensor_id", "500")
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Database_Query_With_Filter)->Iterations(1000);

static void BM_Database_Query_With_Limit(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    // 预先写入 10000 个点
    std::vector<Point> points;
    points.reserve(10000);
    for (size_t i = 0; i < 10000; ++i) {
        points.push_back(create_test_point(i, 1, 2));
    }
    db->write_batch(std::move(points));

    for (auto _ : state) {
        auto results = db->query()
            .on_measurement("sensor")
            .limit(100)
            .execute();
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_Database_Query_With_Limit)->Iterations(1000);

// ============ 统计信息查询基准测试 ============

static void BM_Database_Stats(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto stats = db->stats();
        benchmark::DoNotOptimize(stats);
    }
}
BENCHMARK(BM_Database_Stats)->Iterations(10000);

static void BM_Database_Status(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));

    for (auto _ : state) {
        auto status = db->status();
        benchmark::DoNotOptimize(status);
    }
}
BENCHMARK(BM_Database_Status)->Iterations(100000);

// ============ 写入吞吐量基准测试 ============

static void BM_Database_Throughput_Writes_Per_Second(benchmark::State& state) {
    auto db = Database::open(std::string_view(":memory:"));
    const size_t batch_size = 100;

    // 计时器
    auto start = std::chrono::high_resolution_clock::now();

    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(create_test_point(i, 1, 2));
        }
        db->write_batch(std::move(points));
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    // 设置吞吐量计数器
    size_t total_writes = state.iterations() * batch_size;
    double writes_per_second = (total_writes * 1000.0) / elapsed.count();

    state.SetLabel(std::to_string(static_cast<int>(writes_per_second)) + " writes/sec");
}
BENCHMARK(BM_Database_Throughput_Writes_Per_Second)->Iterations(100)->Unit(benchmark::kMillisecond);
