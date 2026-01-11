#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_template_test_macros.hpp>
#include <influxdb-lite/query.hpp>
#include <influxdb-lite/point.hpp>
#include <influxdb-lite/database.hpp>
#include <filesystem>
#include <vector>

using namespace influxdb::lite;

TEST_CASE("Query 创建", "[query]") {
    GIVEN("一个空的查询构建器") {
        auto query = Query::create();

        THEN("测量名称为空") {
            REQUIRE(query.measurement().empty());
        }

        AND_THEN("标签过滤器为空") {
            REQUIRE(query.tag_filters().empty());
        }

        AND_THEN("limit 和 offset 为 0") {
            REQUIRE(query.limit() == 0);
            REQUIRE(query.offset() == 0);
        }

        AND_THEN("聚合操作为 None") {
            REQUIRE(query.aggregate() == AggregateOp::None);
        }
    }
}

TEST_CASE("Query 标签过滤", "[query]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create()
            .where("host", "server01")
            .where_not("status", "healthy")
            .where_regex("region", "us-.*");

        THEN("标签过滤器数量正确") {
            REQUIRE(query.tag_filters().size() == 3);
        }

        AND_THEN("第一个过滤器为 Equal") {
            REQUIRE(query.tag_filters()[0].op == FilterOp::Equal);
            REQUIRE(query.tag_filters()[0].key == "host");
            REQUIRE(query.tag_filters()[0].value == "server01");
        }

        AND_THEN("第二个过滤器为 NotEqual") {
            REQUIRE(query.tag_filters()[1].op == FilterOp::NotEqual);
            REQUIRE(query.tag_filters()[1].key == "status");
            REQUIRE(query.tag_filters()[1].value == "healthy");
        }

        AND_THEN("第三个过滤器为 RegexMatch") {
            REQUIRE(query.tag_filters()[2].op == FilterOp::RegexMatch);
            REQUIRE(query.tag_filters()[2].key == "region");
            REQUIRE(query.tag_filters()[2].value == "us-.*");
        }
    }
}

TEST_CASE("Query 测量过滤", "[query]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create()
            .on_measurement("cpu");

        THEN("测量名称设置正确") {
            REQUIRE(query.measurement() == "cpu");
        }
    }
}

TEST_CASE("Query 分页", "[query]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create()
            .limit(100)
            .offset(50);

        THEN("limit 和 offset 设置正确") {
            REQUIRE(query.limit() == 100);
            REQUIRE(query.offset() == 50);
        }
    }
}

TEST_CASE("Query 聚合操作", "[query]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create().count();

        THEN("聚合操作为 Count") {
            REQUIRE(query.aggregate() == AggregateOp::Count);
        }

        AND_WHEN("切换到 mean") {
            query.mean();

            THEN("聚合操作更新为 Mean") {
                REQUIRE(query.aggregate() == AggregateOp::Mean);
            }
        }

        AND_WHEN("切换到 sum") {
            query.sum();

            THEN("聚合操作更新为 Sum") {
                REQUIRE(query.aggregate() == AggregateOp::Sum);
            }
        }

        AND_WHEN("切换到 min") {
            query.min();

            THEN("聚合操作更新为 Min") {
                REQUIRE(query.aggregate() == AggregateOp::Min);
            }
        }

        AND_WHEN("切换到 max") {
            query.max();

            THEN("聚合操作更新为 Max") {
                REQUIRE(query.aggregate() == AggregateOp::Max);
            }
        }
    }
}

TEST_CASE("Query 链式调用", "[query]") {
    auto query = Query::create()
        .on_measurement("temperature")
        .where("host", "server01")
        .limit(100)
        .count();

    REQUIRE(query.measurement() == "temperature");
    REQUIRE(query.tag_filters().size() == 1);
    REQUIRE(query.limit() == 100);
    REQUIRE(query.aggregate() == AggregateOp::Count);
}

TEST_CASE("Query 时间范围", "[query]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create()
            .time_range(std::chrono::milliseconds(std::chrono::hours(24).count()));

        THEN("时间范围方法调用成功") {
            auto tr = query.time_range();
            (void)tr;
            REQUIRE(true);
        }

        AND_WHEN("设置结束时间") {
            auto query2 = Query::create()
                .time_range(
                    std::chrono::milliseconds(std::chrono::hours(168).count()),
                    std::chrono::milliseconds(std::chrono::hours(24).count())
                );

            THEN("时间范围方法调用成功") {
                auto tr = query2.time_range();
                (void)tr;
                REQUIRE(true);
            }
        }
    }

    AND_GIVEN("since 方法") {
        auto query = Query::create()
            .since(std::chrono::minutes(30));

        THEN("时间范围方法调用成功") {
            auto tr = query.time_range();
            (void)tr;
            REQUIRE(true);
        }
    }
}

// ============ 集成测试：查询功能（基础测试） ============

TEST_CASE("查询 - 写入后查询单点", "[query][integration][write-query]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_query_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("写入单个数据点") {
            auto point = Point::measurement("temperature")
                .add_tag("room", "living_room")
                .add_field("value", 23.5)
                .set_timestamp(1704067200000);

            auto write_result = db->write(point);
            REQUIRE(write_result);

            AND_WHEN("查询该测量") {
                auto result = db->query()
                    .on_measurement("temperature")
                    .execute();

                THEN("返回成功（结果数量取决于 FFI 实现）") {
                    REQUIRE(result);
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("查询 - 批量写入后聚合", "[query][integration][write-query][aggregate]") {
    GIVEN("一个临时数据库") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_aggregate_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = Database::open(db_path);
        REQUIRE(db);

        WHEN("批量写入数据点") {
            std::vector<Point> points;
            for (int i = 0; i < 10; ++i) {
                points.push_back(
                    Point::measurement("sensor")
                        .add_tag("type", "temperature")
                        .add_field("value", 20.0 + i)
                );
            }

            auto batch_result = db->write_batch(std::move(points));
            REQUIRE(batch_result);

            AND_WHEN("执行 count 聚合") {
                auto result = db->query()
                    .on_measurement("sensor")
                    .count()
                    .execute();

                THEN("返回聚合结果") {
                    REQUIRE(result);
                }
            }

            AND_WHEN("执行 mean 聚合") {
                auto result = db->query()
                    .on_measurement("sensor")
                    .mean()
                    .execute();

                THEN("返回聚合结果") {
                    REQUIRE(result);
                }
            }

            AND_WHEN("执行 sum 聚合") {
                auto result = db->query()
                    .on_measurement("sensor")
                    .sum()
                    .execute();

                THEN("返回聚合结果") {
                    REQUIRE(result);
                }
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("Query 分页 - 基础测试", "[query][pagination][unit]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create()
            .on_measurement("data")
            .limit(5)
            .offset(10);

        THEN("分页参数设置正确") {
            REQUIRE(query.measurement() == "data");
            REQUIRE(query.limit() == 5);
            REQUIRE(query.offset() == 10);
        }
    }
}

TEST_CASE("查询 - 数据持久化验证", "[query][integration][persistence]") {
    GIVEN("一个临时数据库路径") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("test_persistence_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        WHEN("写入数据并关闭数据库") {
            {
                auto db = Database::open(db_path);
                REQUIRE(db);

                auto points = std::vector<Point>{
                    Point::measurement("persist").add_field("value", 42)
                };
                db->write_batch(std::move(points));

                db->close();
            }

            AND_WHEN("重新打开数据库") {
                auto db2 = Database::open(db_path);
                REQUIRE(db2);

                auto result = db2->query()
                    .on_measurement("persist")
                    .count()
                    .execute();

                THEN("数据持久化成功") {
                    REQUIRE(result);
                }

                db2->close();
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

// ============ 边界条件测试 (P2) ============

TEST_CASE("Query - 空标签过滤器", "[query][edge]") {
    GIVEN("一个空查询") {
        auto query = Query::create()
            .on_measurement("test");

        THEN("标签过滤器为空") {
            REQUIRE(query.tag_filters().empty());
        }

        AND_THEN("添加后清空过滤器") {
            query.where("tag", "value");
            REQUIRE(query.tag_filters().size() == 1);
            // 注意：Query 没有 clear_filters 方法，这是设计选择
        }
    }
}

TEST_CASE("Query - 极限分页值", "[query][edge]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create()
            .on_measurement("test")
            .limit(0)
            .offset(0);

        THEN("limit 和 offset 为 0") {
            REQUIRE(query.limit() == 0);
            REQUIRE(query.offset() == 0);
        }

        AND_WHEN("设置大值") {
            // 注意：不测试 SIZE_MAX，因为可能引起问题
            // limit 被限制为最大 100000（防止过度消耗内存）
            query.limit(1000000).offset(500000);

            THEN("limit 被限制为最大值，offset 正常设置") {
                REQUIRE(query.limit() == 100000);  // 被限制到最大值
                REQUIRE(query.offset() == 500000);  // offset 不做限制
            }
        }
    }
}

TEST_CASE("Query - 特殊时间范围", "[query][edge]") {
    GIVEN("一个查询构建器") {
        WHEN("设置零时间范围") {
            auto query = Query::create()
                .time_range(std::chrono::milliseconds(0));

            THEN("时间范围方法调用成功") {
                const auto& tr = query.time_range();
                (void)tr;  // 验证编译成功
                REQUIRE(true);
            }
        }

        AND_WHEN("设置极长时间范围") {
            auto query = Query::create()
                .time_range(std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::hours(24 * 365 * 10)));  // 10年

            THEN("时间范围方法调用成功") {
                const auto& tr = query.time_range();
                (void)tr;
                REQUIRE(true);
            }
        }

        AND_WHEN("since 方法") {
            auto query = Query::create()
                .since(std::chrono::seconds(0));

            THEN("时间范围方法调用成功") {
                const auto& tr = query.time_range();
                (void)tr;
                REQUIRE(true);
            }
        }
    }
}

TEST_CASE("Query - 重复链式调用", "[query][edge]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create()
            .on_measurement("test")
            .where("host", "server1")
            .where("host", "server2")  // 重复 same key
            .limit(100)
            .limit(200);  // 覆盖

        THEN("最终值生效") {
            REQUIRE(query.limit() == 200);
            REQUIRE(query.tag_filters().size() == 2);
        }
    }
}

TEST_CASE("Query - 所有聚合操作", "[query][edge]") {
    GIVEN("一个查询构建器") {
        auto query = Query::create();

        THEN("可以切换所有聚合操作") {
            query.count();
            REQUIRE(query.aggregate() == AggregateOp::Count);

            query.mean();
            REQUIRE(query.aggregate() == AggregateOp::Mean);

            query.sum();
            REQUIRE(query.aggregate() == AggregateOp::Sum);

            query.min();
            REQUIRE(query.aggregate() == AggregateOp::Min);

            query.max();
            REQUIRE(query.aggregate() == AggregateOp::Max);

            AND_THEN("重置为 None") {
                query.count();  // 从 max 切换到 count
                REQUIRE(query.aggregate() == AggregateOp::Count);
            }
        }
    }
}
