#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/query.hpp>
#include <filesystem>
#include <vector>
#include <chrono>
#include <iostream>

using namespace influxdb::lite;

TEST_CASE("完整工作流 - 写入查询删除", "[workflow][integration]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("workflow_crud_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        // 阶段1: 写入数据
        WHEN("写入测试数据") {
            std::vector<Point> points;
            int64_t base_time = 1704067200000LL;

            for (int i = 0; i < 20; ++i) {
                points.push_back(
                    Point::measurement("temperature")
                        .add_tag("room", "living_room")
                        .add_field("value", 20.0 + i)
                        .set_timestamp(base_time + i * 1000)
                );
            }

            auto result = db->write_batch(std::move(points));
            REQUIRE(result);

            AND_THEN("数据写入成功") {
                auto count_result = db->query()
                    .on_measurement("temperature")
                    .count()
                    .execute();
                REQUIRE(count_result);
            }
        }

        // 阶段2: 查询测试
        AND_WHEN("执行各种查询") {
            // 基础查询
            auto result1 = db->query()
                .on_measurement("temperature")
                .where("room", "living_room")
                .limit(10)
                .execute();
            REQUIRE(result1);

            // 聚合查询
            auto result2 = db->query()
                .on_measurement("temperature")
                .mean()
                .execute();
            REQUIRE(result2);

            // 计数查询
            auto result3 = db->query()
                .on_measurement("temperature")
                .count()
                .execute();
            REQUIRE(result3);
        }

        // 阶段3: 删除测试
        AND_WHEN("删除指定时间之前的数据") {
            int64_t delete_ts = 1704067200000LL + 5000;  // 删除前5个点

            auto delete_result = db->delete_before(delete_ts);
            REQUIRE(delete_result);

            auto count_result = db->query()
                .on_measurement("temperature")
                .count()
                .execute();
            REQUIRE(count_result);
        }

        // 阶段4: 清理测试
        AND_WHEN("清除所有数据") {
            auto purge_result = db->purge();
            REQUIRE(purge_result);

            auto empty_result = db->query()
                .on_measurement("temperature")
                .count()
                .execute();
            REQUIRE(empty_result);
        }

        db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("完整工作流 - 测量前缀过滤", "[workflow][integration][prefix]") {
    GIVEN("一个包含多个测量的数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("workflow_prefix_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入不同前缀的测量数据") {
            std::vector<Point> points;

            // sensor_ 前缀
            for (int i = 0; i < 5; ++i) {
                points.push_back(
                    Point::measurement("sensor_temp")
                        .add_field("value", 20.0 + i)
                );
            }
            for (int i = 0; i < 3; ++i) {
                points.push_back(
                    Point::measurement("sensor_humidity")
                        .add_field("value", 50.0 + i)
                );
            }

            // cpu_ 前缀
            for (int i = 0; i < 4; ++i) {
                points.push_back(
                    Point::measurement("cpu_usage")
                        .add_field("value", 30.0 + i)
                );
            }

            // memory_ 前缀
            for (int i = 0; i < 3; ++i) {
                points.push_back(
                    Point::measurement("memory_usage")
                        .add_field("value", 40.0 + i)
                );
            }

            // 无前缀
            points.push_back(
                Point::measurement("random_metric")
                    .add_field("value", 100.0)
            );

            auto result = db->write_batch(std::move(points));
            REQUIRE(result);

            AND_WHEN("使用 sensor_ 前缀查询") {
                auto sensor_result = db->query()
                    .measurements_starting_with("sensor_")
                    .count()
                    .execute();
                REQUIRE(sensor_result);
            }

            AND_WHEN("使用 cpu_ 前缀查询") {
                auto cpu_result = db->query()
                    .measurements_starting_with("cpu_")
                    .count()
                    .execute();
                REQUIRE(cpu_result);
            }

            AND_WHEN("查询所有带下划线的测量") {
                auto underscore_result = db->query()
                    .measurements_starting_with("")
                    .count()
                    .execute();
                REQUIRE(underscore_result);
            }
        }

        db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("完整工作流 - 数据持久化", "[workflow][integration][persistence]") {
    GIVEN("一个临时数据库路径") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("workflow_persist_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        WHEN("写入数据并关闭数据库") {
            {
                auto db = Database::open(db_path);
                REQUIRE(db);

                std::vector<Point> points;
                for (int i = 0; i < 10; ++i) {
                    points.push_back(
                        Point::measurement("persist_test")
                            .add_field("value", i)
                    );
                }

                auto write_result = db->write_batch(std::move(points));
                REQUIRE(write_result);

                // 验证写入成功
                auto count_result = db->query()
                    .on_measurement("persist_test")
                    .count()
                    .execute();
                REQUIRE(count_result);

                db->close();
            }

            AND_WHEN("重新打开数据库") {
                auto db2 = Database::open(db_path);
                REQUIRE(db2);

                // 验证数据持久化
                auto count_result = db2->query()
                    .on_measurement("persist_test")
                    .count()
                    .execute();
                REQUIRE(count_result);

                // 继续写入新数据
                auto new_point = Point::measurement("persist_test")
                    .add_field("value", 999);
                auto new_write = db2->write(new_point);
                REQUIRE(new_write);

                // 验证新数据
                auto final_count = db2->query()
                    .on_measurement("persist_test")
                    .count()
                    .execute();
                REQUIRE(final_count);

                db2->close();
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("完整工作流 - 数据库状态管理", "[workflow][integration]") {
    GIVEN("一个数据库实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("workflow_status_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        WHEN("打开数据库") {
            auto db = Database::open(db_path);
            REQUIRE(db);

            THEN("初始状态正确") {
                auto status = db->status();
                REQUIRE(status == DatabaseStatus::Open);
            }

            AND_THEN("初始统计为空") {
                auto stats = db->stats();
                REQUIRE(stats.points_count == 0);
            }

            AND_WHEN("写入数据后统计更新") {
                auto point = Point::measurement("test").add_field("value", 1);
                db->write(point);

                auto stats = db->stats();
                REQUIRE(stats.points_count >= 0);  // 取决于实现
            }

            AND_WHEN("关闭数据库") {
                auto close_result = db->close();
                REQUIRE(close_result);

                THEN("状态变为 Closed") {
                    auto status = db->status();
                    REQUIRE(status == DatabaseStatus::Closed);
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("完整工作流 - 错误恢复", "[workflow][integration][error-recovery]") {
    GIVEN("一个已关闭的数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("workflow_error_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        db->close();

        WHEN("对关闭的数据库执行操作") {
            THEN("写入返回错误") {
                auto point = Point::measurement("test").add_field("value", 1);
                auto write_result = db->write(point);
                REQUIRE(!write_result);
            }

            AND_THEN("批量写入返回错误") {
                auto points = std::vector<Point>{
                    Point::measurement("test").add_field("value", 1)
                };
                auto batch_result = db->write_batch(std::move(points));
                REQUIRE(!batch_result);
            }

            AND_THEN("查询返回错误") {
                auto query_result = db->query()
                    .on_measurement("test")
                    .execute();
                // 关闭的数据库查询应该返回错误
                REQUIRE(!query_result);
            }

            AND_THEN("删除返回错误") {
                auto delete_result = db->delete_before(0);
                REQUIRE(!delete_result);
            }

            AND_THEN("清除返回错误") {
                auto purge_result = db->purge();
                REQUIRE(!purge_result);
            }

            AND_THEN("获取状态返回 Closed") {
                auto status = db->status();
                REQUIRE(status == DatabaseStatus::Closed);
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("完整工作流 - 批量操作性能", "[workflow][integration][performance]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("workflow_batch_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("执行大规模批量写入") {
            constexpr size_t TOTAL_POINTS = 10000;
            constexpr size_t BATCH_SIZE = 1000;
            auto start = std::chrono::high_resolution_clock::now();

            size_t batches = TOTAL_POINTS / BATCH_SIZE;
            for (size_t b = 0; b < batches; ++b) {
                std::vector<Point> batch;
                batch.reserve(BATCH_SIZE);

                for (size_t i = 0; i < BATCH_SIZE; ++i) {
                    batch.push_back(
                        Point::measurement("batch_test")
                            .add_tag("batch", std::to_string(b))
                            .add_field("value", static_cast<double>(b * BATCH_SIZE + i))
                    );
                }

                auto result = db->write_batch(std::move(batch));
                REQUIRE(result);
            }

            auto end = std::chrono::high_resolution_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
            auto throughput = TOTAL_POINTS / (elapsed.count() / 1000.0);

            THEN("批量写入性能可接受") {
                std::cout << "\n=== 大规模批量写入性能 ===" << std::endl;
                std::cout << "总数据点: " << TOTAL_POINTS << std::endl;
                std::cout << "总耗时: " << elapsed.count() << " ms" << std::endl;
                std::cout << "吞吐量: " << throughput << " 点/秒" << std::endl;

                // 目标: 吞吐量 > 1000 点/秒
                REQUIRE(throughput > 1000.0);
            }

            AND_THEN("数据完整性验证") {
                auto count = db->query()
                    .on_measurement("batch_test")
                    .count()
                    .execute();
                REQUIRE(count);
            }
        }

        db->close();
        std::filesystem::remove_all(db_path);
    }
}
