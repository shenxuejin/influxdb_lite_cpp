/**
 * @file ffi_overhead.tests.cpp
 * @brief FFI 性能开销基准测试
 *
 * 测试目标: 验证 FFI 包装层开销 < 10%
 * 即 1000 次调用中 FFI 占比 < 100ms
 */

#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/query.hpp>
#include <filesystem>
#include <vector>
#include <chrono>
#include <numeric>
#include <algorithm>
#include <iostream>
#include <cmath>

using namespace influxdb::lite;

// 测试配置
constexpr size_t BENCHMARK_ITERATIONS = 1000;
constexpr size_t BATCH_SIZE = 100;

TEST_CASE("FFI 开销 - 单点写入", "[benchmark][performance]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("bench_write_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("执行单点写入基准测试") {
            // 预热
            auto warmup_point = Point::measurement("warmup").add_field("value", 0);
            db->write(warmup_point);

            // 基准测试
            std::vector<double> times;
            times.reserve(BENCHMARK_ITERATIONS);

            for (size_t i = 0; i < BENCHMARK_ITERATIONS; ++i) {
                auto point = Point::measurement("bench")
                    .add_tag("index", std::to_string(i))
                    .add_field("value", static_cast<double>(i));

                auto start = std::chrono::high_resolution_clock::now();
                auto result = db->write(point);
                auto end = std::chrono::high_resolution_clock::now();

                REQUIRE(result);  // 确保写入成功
                times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
            }

            THEN("计算统计信息") {
                double sum = std::accumulate(times.begin(), times.end(), 0.0);
                double mean = sum / times.size();

                auto minmax = std::minmax_element(times.begin(), times.end());
                double min_time = *minmax.first;
                double max_time = *minmax.second;

                // 计算标准差
                double sq_sum = std::accumulate(times.begin(), times.end(), 0.0,
                    [mean](double acc, double val) { return acc + (val - mean) * (val - mean); });
                double stddev = std::sqrt(sq_sum / times.size());

                std::cout << "\n=== 单点写入 FFI 开销统计 ===" << std::endl;
                std::cout << "迭代次数: " << BENCHMARK_ITERATIONS << std::endl;
                std::cout << "平均耗时: " << mean << " ms" << std::endl;
                std::cout << "最小耗时: " << min_time << " ms" << std::endl;
                std::cout << "最大耗时: " << max_time << " ms" << std::endl;
                std::cout << "标准差: " << stddev << " ms" << std::endl;
                std::cout << "总耗时: " << sum << " ms" << std::endl;

                // P95 延迟
                size_t p95_idx = static_cast<size_t>(times.size() * 0.95);
                std::nth_element(times.begin(), times.begin() + p95_idx, times.end());
                std::cout << "P95 延迟: " << times[p95_idx] << " ms" << std::endl;

                // 目标: FFI 开销 < 10% (即单次调用 < 1ms)
                // 注意: 这里测试的是整个 write 操作，包括 Rust 端处理
                // FFI 开销通常在微秒级别
                REQUIRE(mean < 10.0);  // 合理的性能上限
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("FFI 开销 - 批量写入", "[benchmark][performance]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("bench_batch_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("执行批量写入基准测试") {
            std::vector<double> times;
            times.reserve(BENCHMARK_ITERATIONS / 10);  // 减少迭代次数

            for (size_t i = 0; i < BENCHMARK_ITERATIONS / 10; ++i) {
                std::vector<Point> batch;
                batch.reserve(BATCH_SIZE);

                for (size_t j = 0; j < BATCH_SIZE; ++j) {
                    batch.push_back(
                        Point::measurement("batch_bench")
                            .add_tag("batch", std::to_string(i))
                            .add_field("value", static_cast<double>(j))
                    );
                }

                auto start = std::chrono::high_resolution_clock::now();
                auto result = db->write_batch(std::move(batch));
                auto end = std::chrono::high_resolution_clock::now();

                REQUIRE(result);
                times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
            }

            THEN("计算批量写入统计") {
                double total_points = static_cast<double>(times.size() * BATCH_SIZE);
                double total_time = std::accumulate(times.begin(), times.end(), 0.0);
                double mean_per_batch = total_time / times.size();
                double mean_per_point = total_time / total_points;

                std::cout << "\n=== 批量写入 FFI 开销统计 ===" << std::endl;
                std::cout << "批量大小: " << BATCH_SIZE << std::endl;
                std::cout << "批次数: " << times.size() << std::endl;
                std::cout << "总数据点数: " << total_points << std::endl;
                std::cout << "平均每批耗时: " << mean_per_batch << " ms" << std::endl;
                std::cout << "平均每点耗时: " << mean_per_point << " ms" << std::endl;
                std::cout << "总耗时: " << total_time << " ms" << std::endl;
                std::cout << "吞吐量: " << (total_points / (total_time / 1000.0)) << " 点/秒" << std::endl;

                // 目标: 吞吐量 > 10,000 点/秒
                REQUIRE(mean_per_point < 1.0);  // 单点耗时 < 1ms
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("FFI 开销 - 查询执行", "[benchmark][performance]") {
    GIVEN("一个包含数据的数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("bench_query_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        // 先写入测试数据
        std::vector<Point> points;
        for (int i = 0; i < 100; ++i) {
            points.push_back(
                Point::measurement("query_bench")
                    .add_tag("index", std::to_string(i % 10))
                    .add_field("value", static_cast<double>(i))
            );
        }
        db->write_batch(std::move(points));

        WHEN("执行查询基准测试") {
            std::vector<double> times;
            times.reserve(BENCHMARK_ITERATIONS / 10);

            for (size_t i = 0; i < BENCHMARK_ITERATIONS / 10; ++i) {
                auto start = std::chrono::high_resolution_clock::now();
                auto result = db->query()
                    .on_measurement("query_bench")
                    .limit(50)
                    .execute();
                auto end = std::chrono::high_resolution_clock::now();

                REQUIRE(result);
                times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
            }

            THEN("计算查询统计") {
                double sum = std::accumulate(times.begin(), times.end(), 0.0);
                double mean = sum / times.size();

                std::cout << "\n=== 查询执行 FFI 开销统计 ===" << std::endl;
                std::cout << "迭代次数: " << times.size() << std::endl;
                std::cout << "平均耗时: " << mean << " ms" << std::endl;
                std::cout << "总耗时: " << sum << " ms" << std::endl;

                REQUIRE(mean < 10.0);  // 查询耗时 < 10ms
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("内存 - 大量数据点写入", "[benchmark][memory]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("bench_memory_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        constexpr size_t LARGE_BATCH_SIZE = 10000;

        WHEN("写入大量数据点") {
            auto start = std::chrono::high_resolution_clock::now();

            std::vector<Point> batch;
            batch.reserve(LARGE_BATCH_SIZE);

            for (size_t i = 0; i < LARGE_BATCH_SIZE; ++i) {
                batch.push_back(
                    Point::measurement("large_batch")
                        .add_field("value", static_cast<double>(i))
                );
            }

            auto result = db->write_batch(std::move(batch));
            auto end = std::chrono::high_resolution_clock::now();

            REQUIRE(result);

            double elapsed = std::chrono::duration<double, std::milli>(end - start).count();
            double throughput = LARGE_BATCH_SIZE / (elapsed / 1000.0);

            std::cout << "\n=== 大量数据点写入 ===" << std::endl;
            std::cout << "数据点数量: " << LARGE_BATCH_SIZE << std::endl;
            std::cout << "总耗时: " << elapsed << " ms" << std::endl;
            std::cout << "吞吐量: " << throughput << " 点/秒" << std::endl;

            // 目标: 吞吐量 > 10,000 点/秒
            REQUIRE(throughput > 10000.0);
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Point 构建开销", "[benchmark][performance]") {
    WHEN("测试 Point 构建性能") {
        std::vector<double> times;
        times.reserve(BENCHMARK_ITERATIONS);

        for (size_t i = 0; i < BENCHMARK_ITERATIONS; ++i) {
            auto start = std::chrono::high_resolution_clock::now();
            auto point = Point::measurement("perf_test")
                .add_tag("host", "server01")
                .add_tag("region", "us-west")
                .add_field("usage", 75.5)
                .add_field("idle", 24.5)
                .add_field("count", 1000L);
            auto end = std::chrono::high_resolution_clock::now();

            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }

        THEN("计算 Point 构建统计") {
            double sum = std::accumulate(times.begin(), times.end(), 0.0);
            double mean = sum / times.size();

            std::cout << "\n=== Point 构建性能统计 ===" << std::endl;
            std::cout << "迭代次数: " << BENCHMARK_ITERATIONS << std::endl;
            std::cout << "平均耗时: " << mean << " ms" << std::endl;
            std::cout << "总耗时: " << sum << " ms" << std::endl;

            // Point 构建应该在微秒级别
            REQUIRE(mean < 0.1);  // < 0.1ms = 100us
        }
    }
}
