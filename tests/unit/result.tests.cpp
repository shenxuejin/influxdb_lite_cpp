#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/result.hpp>
#include <influxdb-lite/point.hpp>
#include <vector>
#include <numeric>

using namespace influxdb::lite;

TEST_CASE("Result 创建", "[result]") {
    GIVEN("一个空的结果集") {
        Result result;

        THEN("结果为空") {
            REQUIRE(result.empty());
            REQUIRE(result.size() == 0);
        }

        AND_THEN("状态为 Valid") {
            REQUIRE(result.status() == ResultStatus::Valid);
        }
    }

    GIVEN("带有数据的结果集") {
        std::vector<Point> points;
        points.push_back(Point::measurement("test1"));
        points.push_back(Point::measurement("test2"));
        Result result(std::move(points));

        THEN("结果不为空") {
            REQUIRE(!result.empty());
            REQUIRE(result.size() == 2);
        }
    }
}

TEST_CASE("Result 迭代器", "[result]") {
    GIVEN("一个包含数据的结果集") {
        std::vector<Point> points;
        points.push_back(Point::measurement("point1"));
        points.push_back(Point::measurement("point2"));
        points.push_back(Point::measurement("point3"));
        Result result(std::move(points));

        WHEN("使用 begin/end 迭代") {
            auto it = result.begin();
            auto end = result.end();

            THEN("可以正确遍历") {
                REQUIRE((*it).measurement() == "point1");
                ++it;
                REQUIRE((*it).measurement() == "point2");
                ++it;
                REQUIRE((*it).measurement() == "point3");
            }

            AND_THEN("迭代器比较") {
                REQUIRE(it != end);
                ++it;
                ++it;
                ++it;
                REQUIRE(it == end);
            }
        }
    }
}

TEST_CASE("Result 随机访问", "[result]") {
    GIVEN("一个包含数据的结果集") {
        std::vector<Point> points;
        for (int i = 0; i < 10; ++i) {
            points.push_back(Point::measurement("point" + std::to_string(i)));
        }
        Result result(std::move(points));

        THEN("可以使用 operator[] 访问") {
            REQUIRE(result[0].measurement() == "point0");
            REQUIRE(result[5].measurement() == "point5");
            REQUIRE(result[9].measurement() == "point9");
        }

        AND_THEN("可以使用 at() 访问") {
            REQUIRE(result.at(0).measurement() == "point0");
        }
    }
}

TEST_CASE("ResultIterator 算术运算", "[result]") {
    GIVEN("一个结果集") {
        std::vector<Point> points;
        for (int i = 0; i < 5; ++i) {
            points.push_back(Point::measurement("point" + std::to_string(i)));
        }
        Result result(std::move(points));

        WHEN("使用迭代器算术运算") {
            auto it = result.begin();

            THEN("可以前进和后退") {
                REQUIRE((*it).measurement() == "point0");

                auto it2 = it + 3;
                REQUIRE((*it2).measurement() == "point3");

                auto it3 = it2 - 1;
                REQUIRE((*it3).measurement() == "point2");
            }
        }
    }
}

TEST_CASE("Result 范围 for 循环", "[result]") {
    GIVEN("一个结果集") {
        std::vector<Point> points;
        points.push_back(Point::measurement("a"));
        points.push_back(Point::measurement("b"));
        points.push_back(Point::measurement("c"));
        Result result(std::move(points));

        WHEN("使用范围 for 循环") {
            int count = 0;
            for (const auto& point : result) {
                ++count;
                REQUIRE(!point.measurement().empty());
            }

            THEN("遍历所有元素") {
                REQUIRE(count == 3);
            }
        }
    }
}

TEST_CASE("Result 状态管理", "[result]") {
    GIVEN("一个结果集") {
        Result result;

        THEN("可以修改状态") {
            result.set_status(ResultStatus::Exhausted);
            REQUIRE(result.status() == ResultStatus::Exhausted);

            result.set_status(ResultStatus::Error);
            REQUIRE(result.status() == ResultStatus::Error);
        }
    }
}
