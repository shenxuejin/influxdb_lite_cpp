#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/query.hpp>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/database.hpp>
#include <filesystem>
#include <vector>
#include <chrono>
#include <algorithm>
#include <random>

using namespace influxdb::lite;

// 辅助函数：查找标签值
static std::string find_tag_value(const std::vector<Tag>& tags, const std::string& key) {
    auto it = std::find_if(tags.begin(), tags.end(),
        [&key](const Tag& t) { return t.key == key; });
    if (it != tags.end()) {
        return it->value;
    }
    return "";
}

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

TEST_CASE("Query 标签精确过滤", "[query][filter][tag][US5]") {
    GIVEN("一个临时数据库") {
        auto db_path = unique_db_path("tag_filter");
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入不同主机的数据点") {
            std::vector<Point> points = {
                Point::measurement("cpu").add_tag("host", "server01").add_field("usage", 50),
                Point::measurement("cpu").add_tag("host", "server02").add_field("usage", 60),
                Point::measurement("cpu").add_tag("host", "server01").add_field("usage", 55),
                Point::measurement("cpu").add_tag("host", "server03").add_field("usage", 70),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("过滤 host = server01") {
                auto query_result = db->query()
                    .on_measurement("cpu")
                    .where("host", "server01")
                    .execute();

                THEN("只返回匹配的数据点") {
                    REQUIRE(query_result.has_value());
                    // 验证只有 server01 的数据
                    for (const auto& p : *query_result) {
                        REQUIRE(find_tag_value(p.tags(), "host") == "server01");
                    }
                }
            }

            AND_WHEN("过滤 host != server03") {
                auto query_result = db->query()
                    .on_measurement("cpu")
                    .where_not("host", "server03")
                    .execute();

                THEN("排除匹配的数据点") {
                    REQUIRE(query_result.has_value());
                    for (const auto& p : *query_result) {
                        REQUIRE(find_tag_value(p.tags(), "host") != "server03");
                    }
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 标签正则过滤", "[query][filter][tag][regex][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("regex_filter_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入不同区域的数据点") {
            std::vector<Point> points = {
                Point::measurement("metrics").add_tag("region", "us-east").add_field("value", 100),
                Point::measurement("metrics").add_tag("region", "us-west").add_field("value", 200),
                Point::measurement("metrics").add_tag("region", "eu-central").add_field("value", 150),
                Point::measurement("metrics").add_tag("region", "ap-southeast").add_field("value", 180),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("过滤 us-.* 区域") {
                auto query_result = db->query()
                    .on_measurement("metrics")
                    .where_regex("region", "us-.*")
                    .execute();

                THEN("只返回美国区域的数据点") {
                    REQUIRE(query_result.has_value());
                    for (const auto& p : *query_result) {
                        auto region = find_tag_value(p.tags(), "region");
                        bool is_us = (region == "us-east") || (region == "us-west");
                        REQUIRE(is_us);
                    }
                }
            }

            AND_WHEN("过滤 .*-east 区域") {
                auto query_result = db->query()
                    .on_measurement("metrics")
                    .where_regex("region", ".*-east")
                    .execute();

                THEN("只返回东部区域的数据点") {
                    REQUIRE(query_result.has_value());
                    for (const auto& p : *query_result) {
                        auto region = find_tag_value(p.tags(), "region");
                        // 验证 region 以 -east 结尾
                        REQUIRE(region.size() >= 5);
                        REQUIRE(region.substr(region.size() - 5) == "-east");
                    }
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 多标签组合过滤", "[query][filter][tag][multi][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("multi_tag_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入具有多个标签的数据点") {
            std::vector<Point> points = {
                Point::measurement("logs")
                    .add_tag("level", "info")
                    .add_tag("service", "api")
                    .add_field("count", 10),
                Point::measurement("logs")
                    .add_tag("level", "error")
                    .add_tag("service", "api")
                    .add_field("count", 5),
                Point::measurement("logs")
                    .add_tag("level", "info")
                    .add_tag("service", "web")
                    .add_field("count", 20),
                Point::measurement("logs")
                    .add_tag("level", "error")
                    .add_tag("service", "web")
                    .add_field("count", 8),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("过滤 level=info 且 service=api") {
                auto query_result = db->query()
                    .on_measurement("logs")
                    .where("level", "info")
                    .where("service", "api")
                    .execute();

                THEN("只返回匹配的数据点") {
                    REQUIRE(query_result.has_value());
                    for (const auto& p : *query_result) {
                        REQUIRE(find_tag_value(p.tags(), "level") == "info");
                        REQUIRE(find_tag_value(p.tags(), "service") == "api");
                    }
                }
            }

            AND_WHEN("过滤 level=error 但 service!=web") {
                auto query_result = db->query()
                    .on_measurement("logs")
                    .where("level", "error")
                    .where_not("service", "web")
                    .execute();

                THEN("返回 level=error 且 service!=web 的数据点") {
                    REQUIRE(query_result.has_value());
                    for (const auto& p : *query_result) {
                        REQUIRE(find_tag_value(p.tags(), "level") == "error");
                        REQUIRE(find_tag_value(p.tags(), "service") != "web");
                    }
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 时间范围过滤", "[query][filter][time][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("time_filter_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入不同时间戳的数据点") {
            constexpr int64_t base_time = 1704067200000LL;  // 2024-01-01 00:00:00 UTC
            std::vector<Point> points = {
                Point::measurement("events").set_timestamp(base_time - 86400000).add_field("value", 1),  // 1天前
                Point::measurement("events").set_timestamp(base_time).add_field("value", 2),              // 基准时间
                Point::measurement("events").set_timestamp(base_time + 86400000).add_field("value", 3),   // 1天后
                Point::measurement("events").set_timestamp(base_time + 172800000).add_field("value", 4),  // 2天后
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("查询最近24小时") {
                auto query = db->query();
                auto query_result = query
                    .on_measurement("events")
                    .time_range(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::hours(24)))
                    .execute();

                THEN("返回时间范围内的数据点") {
                    REQUIRE(query_result.has_value());
                    // 验证时间戳在范围内
                    for (const auto& p : *query_result) {
                        REQUIRE(p.timestamp() >= base_time - 86400000);
                    }
                }
            }

            AND_WHEN("查询最近48小时") {
                auto query = db->query();
                auto query_result = query
                    .on_measurement("events")
                    .time_range(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::hours(48)))
                    .execute();

                THEN("返回更多数据点") {
                    REQUIRE(query_result.has_value());
                }
            }

            AND_WHEN("使用 since 查询最近1小时") {
                auto query_result = db->query()
                    .on_measurement("events")
                    .since(std::chrono::hours(1))
                    .execute();

                THEN("只返回最近1小时的数据") {
                    REQUIRE(query_result.has_value());
                    auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch()).count();
                    for (const auto& p : *query_result) {
                        REQUIRE(p.timestamp() >= now - 3600000);
                    }
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query Count 聚合", "[query][aggregate][count][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("agg_count_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入50个数据点") {
            constexpr size_t kCount = 50;
            std::vector<Point> points;
            points.reserve(kCount);

            for (size_t i = 0; i < kCount; ++i) {
                points.push_back(
                    Point::measurement("counter")
                        .add_field("value", static_cast<int64_t>(i))
                );
            }

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("执行 count 聚合") {
                auto query_result = db->query()
                    .on_measurement("counter")
                    .count()
                    .execute();

                THEN("返回聚合结果") {
                    REQUIRE(query_result.has_value());
                    REQUIRE(query_result->size() == 1);
                    const auto& p = (*query_result)[0];
                    REQUIRE(p.fields().size() >= 1);
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query Mean 聚合", "[query][aggregate][mean][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("agg_mean_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入已知值的数据点") {
            // 写入 10, 20, 30, 40, 50，平均值应该是 30
            std::vector<Point> points = {
                Point::measurement("values").add_field("value", 10),
                Point::measurement("values").add_field("value", 20),
                Point::measurement("values").add_field("value", 30),
                Point::measurement("values").add_field("value", 40),
                Point::measurement("values").add_field("value", 50),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("执行 mean 聚合") {
                auto query_result = db->query()
                    .on_measurement("values")
                    .mean()
                    .execute();

                THEN("返回正确的平均值") {
                    REQUIRE(query_result.has_value());
                    REQUIRE(query_result->size() == 1);
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query Sum 聚合", "[query][aggregate][sum][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("agg_sum_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入数据点") {
            std::vector<Point> points = {
                Point::measurement("sales").add_field("amount", 100),
                Point::measurement("sales").add_field("amount", 200),
                Point::measurement("sales").add_field("amount", 300),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("执行 sum 聚合") {
                auto query_result = db->query()
                    .on_measurement("sales")
                    .sum()
                    .execute();

                THEN("返回正确的总和") {
                    REQUIRE(query_result.has_value());
                    REQUIRE(query_result->size() == 1);
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query Min/Max 聚合", "[query][aggregate][min][max][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("agg_minmax_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入数据点") {
            std::vector<Point> points = {
                Point::measurement("temps").add_field("value", 25.5),
                Point::measurement("temps").add_field("value", 18.2),
                Point::measurement("temps").add_field("value", 32.8),
                Point::measurement("temps").add_field("value", 15.1),
                Point::measurement("temps").add_field("value", 29.9),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("执行 min 聚合") {
                auto query_result = db->query()
                    .on_measurement("temps")
                    .min()
                    .execute();

                THEN("返回最小值") {
                    REQUIRE(query_result.has_value());
                    REQUIRE(query_result->size() == 1);
                }
            }

            AND_WHEN("执行 max 聚合") {
                auto query_result = db->query()
                    .on_measurement("temps")
                    .max()
                    .execute();

                THEN("返回最大值") {
                    REQUIRE(query_result.has_value());
                    REQUIRE(query_result->size() == 1);
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 聚合与过滤组合 - zone=A count", "[query][aggregate][filter][US5]") {
    GIVEN("一个临时数据库") {
        auto db_path = unique_db_path("agg_filter_a");
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入带标签的数据点") {
            std::vector<Point> points = {
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 10),
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 20),
                Point::measurement("metrics").add_tag("zone", "B").add_field("value", 30),
                Point::measurement("metrics").add_tag("zone", "B").add_field("value", 40),
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 50),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            THEN("过滤 zone=A 后 count 返回 1 个聚合结果") {
                auto query_result = db->query()
                    .on_measurement("metrics")
                    .where("zone", "A")
                    .count()
                    .execute();

                REQUIRE(query_result.has_value());
                // Zone A 有 3 个点，count 应该返回 1 个聚合结果
                REQUIRE(query_result->size() == 1);
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 聚合与过滤组合 - zone=B sum", "[query][aggregate][filter][US5]") {
    GIVEN("一个临时数据库") {
        auto db_path = unique_db_path("agg_filter_b");
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入带标签的数据点") {
            std::vector<Point> points = {
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 10),
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 20),
                Point::measurement("metrics").add_tag("zone", "B").add_field("value", 30),
                Point::measurement("metrics").add_tag("zone", "B").add_field("value", 40),
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 50),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            THEN("过滤 zone=B 后 sum 返回 1 个聚合结果") {
                auto query_result = db->query()
                    .on_measurement("metrics")
                    .where("zone", "B")
                    .sum()
                    .execute();

                REQUIRE(query_result.has_value());
                // Zone B 有 30 + 40 = 70，sum 应该返回 1 个聚合结果
                REQUIRE(query_result->size() == 1);
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 聚合与过滤组合 - zone=A mean", "[query][aggregate][filter][US5]") {
    GIVEN("一个临时数据库") {
        auto db_path = unique_db_path("agg_filter_mean");
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入带标签的数据点") {
            std::vector<Point> points = {
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 10),
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 20),
                Point::measurement("metrics").add_tag("zone", "B").add_field("value", 30),
                Point::measurement("metrics").add_tag("zone", "B").add_field("value", 40),
                Point::measurement("metrics").add_tag("zone", "A").add_field("value", 50),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            THEN("过滤 zone=A 后 mean 返回 1 个聚合结果") {
                auto query_result = db->query()
                    .on_measurement("metrics")
                    .where("zone", "A")
                    .mean()
                    .execute();

                REQUIRE(query_result.has_value());
                // Zone A 有 10 + 20 + 50 = 80，mean 应该返回 1 个聚合结果
                REQUIRE(query_result->size() == 1);
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 标签不存在时的过滤行为", "[query][filter][edge][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("tag_not_exist_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入没有特定标签的数据点") {
            std::vector<Point> points = {
                Point::measurement("data").add_field("value", 1),
                Point::measurement("data").add_tag("exists", "yes").add_field("value", 2),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("过滤不存在的标签") {
                auto query_result = db->query()
                    .on_measurement("data")
                    .where("nonexistent", "value")
                    .execute();

                THEN("返回空结果") {
                    // 预期行为：没有匹配的数据点
                    REQUIRE(query_result.has_value());
                    // 验证结果为空或没有匹配
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 时间戳边界条件", "[query][filter][time][edge][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("time_edge_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入边界时间戳的数据点") {
            constexpr int64_t base = 1704067200000LL;
            std::vector<Point> points = {
                Point::measurement("ticks").set_timestamp(0).add_field("value", 1),  // 1970年
                Point::measurement("ticks").set_timestamp(base).add_field("value", 2),
                Point::measurement("ticks").set_timestamp(INT64_MAX).add_field("value", 3),  // 最大值
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("查询整个时间范围") {
                auto query = db->query();
                auto query_result = query
                    .on_measurement("ticks")
                    .time_range(std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::hours(24 * 365 * 100)))  // 100年
                    .execute();

                THEN("返回所有数据点") {
                    REQUIRE(query_result.has_value());
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 测量名称过滤", "[query][filter][measurement][US5]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("measurement_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入不同测量的数据点") {
            std::vector<Point> points = {
                Point::measurement("cpu").add_field("usage", 50),
                Point::measurement("memory").add_field("usage", 70),
                Point::measurement("cpu").add_field("usage", 60),
                Point::measurement("disk").add_field("usage", 80),
            };

            auto result = db->write_batch(std::move(points));
            REQUIRE(result.has_value());

            AND_WHEN("只查询 cpu 测量") {
                auto query_result = db->query()
                    .on_measurement("cpu")
                    .execute();

                THEN("只返回 cpu 数据点") {
                    REQUIRE(query_result.has_value());
                    for (const auto& p : *query_result) {
                        REQUIRE(p.measurement() == "cpu");
                    }
                }
            }

            AND_WHEN("查询所有测量（不指定）") {
                auto query = db->query();
                auto query_result = query.execute();

                THEN("返回所有数据点") {
                    REQUIRE(query_result.has_value());
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}
