#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/expected.hpp>
#include <string>
#include <chrono>

using namespace influxdb::lite;

TEST_CASE("Point 创建测试", "[point]") {
    GIVEN("一个测量名称") {
        auto point = Point::measurement("temperature");

        THEN("测量名称正确") {
            REQUIRE(point.measurement() == "temperature");
        }

        AND_THEN("标签为空") {
            REQUIRE(point.tags().empty());
        }

        AND_THEN("字段为空") {
            REQUIRE(point.fields().empty());
        }

        AND_THEN("时间戳为0") {
            REQUIRE(point.timestamp() == 0);
        }
    }
}

TEST_CASE("Point 标签操作", "[point]") {
    GIVEN("一个数据点") {
        auto point = Point::measurement("cpu")
            .add_tag("host", "server01")
            .add_tag("region", "us-west");

        THEN("标签数量正确") {
            REQUIRE(point.tags().size() == 2);
        }

        AND_THEN("第一个标签正确") {
            REQUIRE(point.tags()[0].key == "host");
            REQUIRE(point.tags()[0].value == "server01");
        }

        AND_THEN("第二个标签正确") {
            REQUIRE(point.tags()[1].key == "region");
            REQUIRE(point.tags()[1].value == "us-west");
        }
    }
}

TEST_CASE("Point 字段操作", "[point]") {
    GIVEN("一个数据点") {
        auto point = Point::measurement("sensor")
            .add_field("temperature", 23.5)
            .add_field("humidity", 65)
            .add_field("active", true);

        THEN("字段数量正确") {
            REQUIRE(point.fields().size() == 3);
        }

        AND_THEN("浮点字段正确") {
            auto& field = point.fields()[0];
            REQUIRE(field.key == "temperature");
            REQUIRE(std::get<double>(field.value) == 23.5);
        }

        AND_THEN("整数字段正确") {
            auto& field = point.fields()[1];
            REQUIRE(field.key == "humidity");
            REQUIRE(std::get<int64_t>(field.value) == 65);
        }

        AND_THEN("布尔字段正确") {
            auto& field = point.fields()[2];
            REQUIRE(field.key == "active");
            REQUIRE(std::get<bool>(field.value) == true);
        }
    }
}

TEST_CASE("Point 时间戳操作", "[point]") {
    GIVEN("一个数据点") {
        auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

        auto point = Point::measurement("test")
            .set_timestamp(now);

        THEN("时间戳设置正确") {
            REQUIRE(point.timestamp() == now);
        }
    }
}

TEST_CASE("Point 链式调用", "[point]") {
    auto point = Point::measurement("metrics")
        .add_tag("host", "localhost")
        .add_field("value", 42)
        .set_timestamp(1234567890);

    REQUIRE(point.measurement() == "metrics");
    REQUIRE(point.tags().size() == 1);
    REQUIRE(point.fields().size() == 1);
    REQUIRE(point.timestamp() == 1234567890);
}

TEST_CASE("Point from_fields 工厂方法", "[point]") {
    auto point = Point::from_fields("measurement", {
        {"field1", 1.0},
        {"field2", 42},
        {"field3", std::string("hello")}
    });

    REQUIRE(point.measurement() == "measurement");
    REQUIRE(point.fields().size() == 3);
}

TEST_CASE("Point 移动语义", "[point]") {
    auto point1 = Point::measurement("test");
    point1.add_field("value", 100);

    auto point2 = std::move(point1);

    REQUIRE(point2.measurement() == "test");
    REQUIRE(point2.fields().size() == 1);
}
