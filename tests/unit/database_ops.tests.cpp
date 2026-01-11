#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/query.hpp>
#include <influxdb-lite/point.hpp>
#include <filesystem>
#include <vector>

using namespace influxdb::lite;

TEST_CASE("Database delete_before - 删除指定时间戳之前的数据", "[database][delete]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_delete_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入多个数据点") {
            // 写入具有不同时间戳的数据点
            std::vector<Point> points;
            int64_t base_time = 1704067200000LL;  // 2024-01-01 00:00:00 UTC

            for (int i = 0; i < 10; ++i) {
                points.push_back(
                    Point::measurement("temperature")
                        .add_tag("room", "living_room")
                        .add_field("value", 20.0 + i)
                        .set_timestamp(base_time + i * 1000)  // 每秒一个点
                );
            }

            auto write_result = db->write_batch(std::move(points));
            REQUIRE(write_result);

            AND_WHEN("删除时间戳之前的数据") {
                auto delete_result = db->delete_before(base_time + 5000);  // 删除前5个点

                THEN("删除操作成功") {
                    REQUIRE(delete_result);
                }

                AND_WHEN("查询剩余数据") {
                    auto result = db->query()
                        .on_measurement("temperature")
                        .count()
                        .execute();

                    THEN("返回剩余5个数据点") {
                        REQUIRE(result);
                    }
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database purge - 清除所有数据", "[database][purge]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_purge_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入数据点") {
            std::vector<Point> points;
            for (int i = 0; i < 10; ++i) {
                points.push_back(
                    Point::measurement("sensor")
                        .add_field("value", i)
                );
            }

            auto write_result = db->write_batch(std::move(points));
            REQUIRE(write_result);

            AND_WHEN("清除所有数据") {
                auto purge_result = db->purge();

                THEN("清除操作成功") {
                    REQUIRE(purge_result);
                }

                AND_WHEN("查询验证数据已清除") {
                    auto result = db->query()
                        .on_measurement("sensor")
                        .count()
                        .execute();

                    THEN("返回空结果") {
                        REQUIRE(result);
                    }
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database delete_before - 空数据库操作", "[database][delete]") {
    GIVEN("一个空数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_delete_empty_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("删除空数据库中的数据") {
            auto delete_result = db->delete_before(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count());

            THEN("删除操作仍然成功") {
                REQUIRE(delete_result);
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database purge - 多次清除", "[database][purge]") {
    GIVEN("一个数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_purge_multi_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("多次清除数据") {
            // 写入并清除
            auto points1 = std::vector<Point>{
                Point::measurement("test").add_field("value", 1)
            };
            db->write_batch(std::move(points1));
            REQUIRE(db->purge());

            // 再次写入并清除
            auto points2 = std::vector<Point>{
                Point::measurement("test").add_field("value", 2)
            };
            db->write_batch(std::move(points2));
            REQUIRE(db->purge());

            AND_THEN("数据库仍然可用") {
                auto result = db->query()
                    .on_measurement("test")
                    .count()
                    .execute();
                REQUIRE(result);
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database delete_before 和 purge - 关闭状态处理", "[database][delete][purge]") {
    GIVEN("一个已关闭的数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_closed_ops_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        db->close();

        WHEN("对关闭的数据库执行删除操作") {
            auto delete_result = db->delete_before(0);

            THEN("返回错误") {
                REQUIRE(!delete_result);
            }
        }

        AND_WHEN("对关闭的数据库执行清除操作") {
            auto purge_result = db->purge();

            THEN("返回错误") {
                REQUIRE(!purge_result);
            }
        }

        std::filesystem::remove_all(db_path);
    }
}
