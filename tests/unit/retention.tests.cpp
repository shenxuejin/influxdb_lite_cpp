#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/config.hpp>
#include <influxdb-lite/database.hpp>

using namespace influxdb::lite;

TEST_CASE("RetentionPolicy 默认值", "[retention]") {
    GIVEN("一个默认的保留策略") {
        RetentionPolicy policy;

        THEN("enabled 为 false") {
            REQUIRE(policy.enabled == false);
        }

        AND_THEN("duration 为 0") {
            REQUIRE(policy.duration.count() == 0);
        }
    }
}

TEST_CASE("RetentionPolicy 创建", "[retention]") {
    GIVEN("一个保留策略") {
        auto policy = RetentionPolicy{std::chrono::hours(24), true};

        THEN("enabled 为 true") {
            REQUIRE(policy.enabled == true);
        }

        AND_THEN("duration 为 24 小时") {
            REQUIRE(policy.duration == std::chrono::hours(24));
        }
    }
}

TEST_CASE("Config 默认值", "[retention]") {
    GIVEN("一个默认配置") {
        Config config;

        THEN("retention 为空") {
            REQUIRE(!config.retention.has_value());
        }

        AND_THEN("max_buffer_size 为 10000") {
            REQUIRE(config.max_buffer_size == 10000);
        }

        AND_THEN("flush_interval 为 1 秒") {
            REQUIRE(config.flush_interval == std::chrono::seconds(1));
        }

        AND_THEN("enable_compression 为 true") {
            REQUIRE(config.enable_compression == true);
        }
    }

    GIVEN("一个配置") {
        Config config;
        config.retention = RetentionPolicy{std::chrono::hours(24), true};
        config.max_buffer_size = 5000;

        THEN("值设置正确") {
            REQUIRE(config.retention->enabled == true);
            REQUIRE(config.retention->duration == std::chrono::hours(24));
            REQUIRE(config.max_buffer_size == 5000);
        }
    }
}

TEST_CASE("Config::default_config", "[retention]") {
    GIVEN("默认配置工厂方法") {
        auto config = Config::default_config();

        THEN("返回默认配置") {
            REQUIRE(config.max_buffer_size == 10000);
        }
    }
}

TEST_CASE("Database 删除方法", "[retention][database]") {
    GIVEN("一个打开的数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("retention_test_" + std::to_string(std::time(nullptr)));

        auto db = Database::open(db_path);
        if (!db) {
            SKIP("无法打开数据库");
        }

        WHEN("调用 delete_before") {
            auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            auto result = db->delete_before(now);

            THEN("操作成功") {
                REQUIRE(result.has_value());
            }
        }

        AND_WHEN("调用 purge") {
            auto result = db->purge();

            THEN("操作成功") {
                REQUIRE(result.has_value());
            }
        }

        AND_WHEN("在关闭的数据库上调用删除方法") {
            db->close();

            auto delete_result = db->delete_before(0);
            THEN("返回错误") {
                REQUIRE(!delete_result.has_value());
            }
        }

        auto close_result = db->close();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Config 常用配置工厂", "[retention]") {
    GIVEN("各种常用配置") {
        // 高性能配置
        Config high_perf;
        high_perf.max_buffer_size = 50000;
        high_perf.flush_interval = std::chrono::milliseconds(100);
        high_perf.enable_compression = true;

        THEN("高性能配置正确") {
            REQUIRE(high_perf.max_buffer_size == 50000);
            REQUIRE(high_perf.flush_interval == std::chrono::milliseconds(100));
        }

        // 低延迟配置
        Config low_latency;
        low_latency.max_buffer_size = 1000;
        low_latency.flush_interval = std::chrono::milliseconds(10);
        low_latency.enable_compression = false;

        THEN("低延迟配置正确") {
            REQUIRE(low_latency.max_buffer_size == 1000);
            REQUIRE(low_latency.flush_interval == std::chrono::milliseconds(10));
        }

        // 保留策略配置
        Config with_retention;
        with_retention.retention = RetentionPolicy{std::chrono::hours(72), true};

        THEN("保留策略配置正确") {
            REQUIRE(with_retention.retention->enabled == true);
            REQUIRE(with_retention.retention->duration == std::chrono::hours(72));
        }
    }
}
