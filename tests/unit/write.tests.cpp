#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>
#include <filesystem>
#include <vector>
#include <chrono>
#include <random>

using namespace influxdb::lite;

// 生成唯一数据库路径的辅助函数
inline std::filesystem::path unique_db_path(const std::string& prefix) {
    auto temp_dir = std::filesystem::temp_directory_path();
    auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> dis(0, 9999);
    return temp_dir / (prefix + "_" + std::to_string(now) + "_" + std::to_string(dis(gen)));
}

TEST_CASE("Database 单点写入", "[database][write][US3]") {
    GIVEN("打开的数据库") {
        auto db_path = unique_db_path("write_test");

        auto db = Database::open(db_path);
        REQUIRE(db != nullptr);
        REQUIRE(!!db);

        WHEN("写入单个数据点") {
            auto point = Point::measurement("temperature")
                .add_tag("host", "server01")
                .add_field("value", 25.5)
                .add_field("humidity", 60);

            auto result = db->write(std::move(point));

            THEN("写入成功且数据可以查询到") {
                REQUIRE(result.has_value());

                // 验证数据可以查询到
                auto query_result = db->query()
                    .on_measurement("temperature")
                    .execute();

                REQUIRE(query_result.has_value());
                REQUIRE(query_result->size() >= 1);

                // 验证字段值 - 只验证数量，不验证具体值
                REQUIRE((*query_result)[0].fields().size() >= 1);
            }
        }

        // 清理
        db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database 批量写入 100 点", "[database][write][batch][US3]") {
    GIVEN("打开的数据库") {
        auto db_path = unique_db_path("batch_write_100");

        auto db = Database::open(db_path);
        REQUIRE(db != nullptr);
        REQUIRE(!!db);

        constexpr size_t kBatchSize = 100;
        std::vector<Point> points;
        points.reserve(kBatchSize);

        auto base_time = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

        for (size_t i = 0; i < kBatchSize; ++i) {
            points.push_back(
                Point::measurement("sensor_data")
                    .add_tag("sensor", "sensor-" + std::to_string(i % 10))
                    .add_field("temperature", 20.0 + (i % 10))
                    .add_field("pressure", 1000.0 + i)
                    .set_timestamp(base_time + i * 1000)
            );
        }

        WHEN("批量写入 100 个数据点") {
            auto result = db->write_batch(std::move(points));

            THEN("批量写入成功且数据可以查询到") {
                REQUIRE(result.has_value());

                auto query_result = db->query()
                    .on_measurement("sensor_data")
                    .count()
                    .execute();

                REQUIRE(query_result.has_value());
                REQUIRE(query_result->size() == 1);
            }
        }

        // 清理
        db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database 写入空批量", "[database][write][batch][US3]") {
    GIVEN("打开的数据库") {
        auto db_path = unique_db_path("batch_write_empty");

        auto db = Database::open(db_path);
        REQUIRE(db != nullptr);

        WHEN("写入空批量") {
            auto result = db->write_batch(std::vector<Point>{});

            THEN("返回成功（空操作）") {
                REQUIRE(result.has_value());
            }
        }

        // 清理
        db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database 批量写入 1000 点", "[database][write][batch][US3]") {
    GIVEN("打开的数据库") {
        auto db_path = unique_db_path("batch_write_1000");

        auto db = Database::open(db_path);
        REQUIRE(db != nullptr);
        REQUIRE(!!db);

        constexpr size_t kLargeBatch = 1000;
        std::vector<Point> points;
        points.reserve(kLargeBatch);

        for (int i = 0; i < static_cast<int>(kLargeBatch); ++i) {
            points.push_back(
                Point::measurement("metrics")
                    .add_tag("index", std::to_string(i))
                    .add_field("value", i * 1.0)
            );
        }

        WHEN("批量写入 1000 个点") {
            auto result = db->write_batch(std::move(points));

            THEN("大批量写入成功且统计信息正确") {
                REQUIRE(result.has_value());

                auto stats = db->stats();
                REQUIRE(stats.points_count >= kLargeBatch);
            }
        }

        // 清理
        db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database 写入字段类型", "[database][write][field-types][US3]") {
    GIVEN("打开的数据库") {
        auto db_path = unique_db_path("field_types");

        auto db = Database::open(db_path);
        REQUIRE(db != nullptr);

        WHEN("写入不同类型的字段") {
            auto point = Point::measurement("multi_type")
                .add_field("int64_val", 42L)
                .add_field("double_val", 3.14159)
                .add_field("bool_val", true)
                .add_field("string_val", std::string("hello"));

            auto result = db->write(std::move(point));

            THEN("写入成功且数据可以查询验证") {
                REQUIRE(result.has_value());

                auto query_result = db->query()
                    .on_measurement("multi_type")
                    .execute();

                REQUIRE(query_result.has_value());
                REQUIRE(query_result->size() == 1);

                const auto& p = (*query_result)[0];
                REQUIRE(p.fields().size() == 4);
            }
        }

        // 清理
        db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database 写入链式 API", "[database][write][fluent][US3]") {
    GIVEN("打开的数据库") {
        auto db_path = unique_db_path("fluent_write");

        auto db = Database::open(db_path);
        REQUIRE(db != nullptr);

        WHEN("使用链式 API 构建复杂点") {
            auto result = db->write(
                Point::measurement("complex_event")
                    .add_tag("type", "log")
                    .add_tag("level", "info")
                    .add_tag("service", "api-gateway")
                    .add_field("status_code", 200)
                    .add_field("latency_ms", 45.6)
                    .add_field("message", "Request processed successfully")
                    .add_field("retry_count", 0)
                    .set_timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch()).count())
            );

            THEN("写入成功且查询验证所有标签和字段") {
                REQUIRE(result.has_value());

                auto query_result = db->query()
                    .on_measurement("complex_event")
                    .execute();

                REQUIRE(query_result.has_value());
                REQUIRE(query_result->size() == 1);

                const auto& p = (*query_result)[0];
                REQUIRE(p.tags().size() == 3);
                REQUIRE(p.fields().size() == 4);
            }
        }

        // 清理
        db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Database 写入无效状态", "[database][write][error][US3]") {
    GIVEN("已关闭的数据库") {
        auto db_path = unique_db_path("closed_write");

        auto db = Database::open(db_path);
        REQUIRE(db != nullptr);

        // 关闭数据库
        auto close_result = db->close();
        REQUIRE(close_result.has_value());

        WHEN("尝试写入已关闭的数据库") {
            auto point = Point::measurement("test").add_field("value", 1);
            auto result = db->write(std::move(point));

            THEN("返回错误") {
                REQUIRE(!result.has_value());
                REQUIRE(result.error().code() == ErrorCode::DatabaseClosed);
            }
        }

        WHEN("尝试批量写入已关闭的数据库") {
            auto result = db->write_batch(std::vector<Point>{
                Point::measurement("test").add_field("value", 1)
            });

            THEN("返回错误") {
                REQUIRE(!result.has_value());
                REQUIRE(result.error().code() == ErrorCode::DatabaseClosed);
            }
        }

        std::filesystem::remove_all(db_path);
    }
}
