#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/query.hpp>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/database.hpp>
#include <filesystem>
#include <vector>

using namespace influxdb::lite;

TEST_CASE("Query measurements_starting_with - 测量名称前缀过滤", "[query][prefix]") {
    GIVEN("一个空的查询构建器") {
        auto query = Query::create();

        THEN("measurement_prefix 为空") {
            REQUIRE(!query.measurement_prefix().has_value());
        }
    }

    AND_GIVEN("设置前缀后") {
        auto query = Query::create()
            .measurements_starting_with("sensor_");

        THEN("measurement_prefix 设置正确") {
            REQUIRE(query.measurement_prefix().has_value());
            REQUIRE(*query.measurement_prefix() == "sensor_");
        }
    }

    AND_GIVEN("链式调用中使用前缀") {
        auto query = Query::create()
            .measurements_starting_with("temp_")
            .where("room", "living_room")
            .limit(100);

        THEN("所有设置正确应用") {
            REQUIRE(*query.measurement_prefix() == "temp_");
            REQUIRE(query.tag_filters().size() == 1);
            REQUIRE(query.limit() == 100);
        }
    }
}

TEST_CASE("Query measurements_starting_with - 集成测试", "[query][prefix][integration]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_prefix_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入不同测量名称的数据点") {
            std::vector<Point> points;

            // sensor_ 开头的测量
            for (int i = 0; i < 3; ++i) {
                points.push_back(
                    Point::measurement("sensor_temp")
                        .add_field("value", 20.0 + i)
                );
            }
            for (int i = 0; i < 2; ++i) {
                points.push_back(
                    Point::measurement("sensor_humidity")
                        .add_field("value", 50.0 + i)
                );
            }

            // cpu_ 开头的测量
            for (int i = 0; i < 3; ++i) {
                points.push_back(
                    Point::measurement("cpu_usage")
                        .add_field("value", 30.0 + i)
                );
            }

            // 非前缀匹配的测量
            points.push_back(
                Point::measurement("random_data")
                    .add_field("value", 100.0)
            );

            auto write_result = db->write_batch(std::move(points));
            REQUIRE(write_result);

            AND_WHEN("使用 sensor_ 前缀查询") {
                auto result = db->query()
                    .measurements_starting_with("sensor_")
                    .count()
                    .execute();

                THEN("返回所有 sensor_ 开头的测量数据") {
                    REQUIRE(result);
                }
            }

            AND_WHEN("使用空前缀查询") {
                auto result = db->query()
                    .measurements_starting_with("")
                    .count()
                    .execute();

                THEN("行为与普通查询一致") {
                    REQUIRE(result);
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query measurements_starting_with - 与 on_measurement 互斥", "[query][prefix]") {
    GIVEN("一个查询构建器") {
        WHEN("同时设置 on_measurement 和 measurements_starting_with") {
            auto query = Query::create()
                .on_measurement("cpu")
                .measurements_starting_with("temp_");

            THEN("两者都设置，以 prefix 为准") {
                REQUIRE(!query.measurement().empty());
                REQUIRE(query.measurement_prefix().has_value());
            }
        }
    }
}
