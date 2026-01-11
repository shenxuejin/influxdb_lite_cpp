#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite.hpp>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/config.hpp>

using namespace influxdb::lite;

TEST_CASE("CMake 集成测试", "[cmake]") {
    GIVEN("influxdb-lite 库已链接") {
        THEN("主头文件可包含") {
            // 这个测试确保 CMake 配置正确
            REQUIRE(true);
        }

        AND_THEN("Database 类可用") {
            static_assert(std::is_class_v<Database>,
                          "Database should be a class");
        }

        AND_THEN("Config 结构体可用") {
            static_assert(std::is_class_v<Config>,
                          "Config should be a struct");
        }

        AND_THEN("Result 别名可用") {
            static_assert(std::is_same_v<Result<int>, expected<int, Error>>,
                          "Result should be expected<int, Error>");
        }
    }
}

TEST_CASE("find_package 集成测试", "[cmake]") {
    GIVEN("使用 find_package 找到库") {
        // 如果 CMake 配置正确，这些静态断言应该通过
        THEN("库版本可访问") {
            REQUIRE(Version::MAJOR == 1);
            REQUIRE(Version::MINOR == 0);
            REQUIRE(Version::PATCH == 0);
        }
    }
}
