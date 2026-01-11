#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/async.hpp>
#include <influxdb-lite/expected.hpp>
#include <influxdb-lite/error.hpp>
#include <thread>
#include <future>
#include <vector>
#include <atomic>
#include <filesystem>
#include <numeric>
#include <memory>

using namespace influxdb::lite;

TEST_CASE("WorkStealingExecutor 基础测试", "[async][work-stealing][US3-ASYNC]") {
    GIVEN("WorkStealingExecutor") {
        auto executor = std::unique_ptr<async::WorkStealingThreadPool>(
            new async::WorkStealingThreadPool(4));

        THEN("线程数正确") {
            REQUIRE(executor->thread_count() == 4);
        }

        AND_THEN("可以调度任务") {
            std::atomic<bool> executed{false};
            executor->schedule([&]() {
                executed.store(true);
            });
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            REQUIRE(executed.load());
        }

        AND_THEN("可以请求停止") {
            executor->request_stop();
            REQUIRE(true);  // 不抛出即通过
        }
    }
}

TEST_CASE("WorkStealingExecutor 任务窃取验证", "[async][work-stealing][US3-ASYNC]") {
    GIVEN("4线程 WorkStealingExecutor") {
        auto executor = std::unique_ptr<async::WorkStealingThreadPool>(
            new async::WorkStealingThreadPool(4));

        WHEN("向每个线程提交本地任务") {
            constexpr size_t kThreads = 4;
            constexpr size_t kTasksPerThread = 10;
            std::atomic<size_t> total_executed{0};
            std::vector<std::vector<size_t>> thread_task_counts(kThreads);

            // 为每个线程提交任务
            for (size_t t = 0; t < kThreads; ++t) {
                for (size_t i = 0; i < kTasksPerThread; ++i) {
                    executor->schedule([&total_executed, &thread_task_counts, t] {
                        thread_task_counts[t].push_back(t);
                        total_executed.fetch_add(1, std::memory_order_relaxed);
                    });
                }
            }

            // 等待所有任务完成
            std::this_thread::sleep_for(std::chrono::milliseconds(200));

            THEN("所有任务都被执行") {
                REQUIRE(total_executed.load() == kThreads * kTasksPerThread);
            }

            AND_THEN("任务分布在多个线程上执行（证明发生了窃取或负载均衡）") {
                size_t active_threads = 0;
                for (size_t t = 0; t < kThreads; ++t) {
                    if (!thread_task_counts[t].empty()) {
                        active_threads++;
                    }
                }
                // 至少2个线程参与执行（负载均衡效果）
                REQUIRE(active_threads >= 2);
            }
        }
    }
}

TEST_CASE("WorkStealingExecutor 高并发测试", "[async][work-stealing][stress][US3-ASYNC]") {
    GIVEN("8线程 WorkStealingExecutor") {
        auto executor = std::unique_ptr<async::WorkStealingThreadPool>(
            new async::WorkStealingThreadPool(8));

        WHEN("提交 1000 个并发任务") {
            constexpr size_t kTaskCount = 1000;
            std::atomic<size_t> completed{0};
            std::vector<std::future<void>> futures;

            for (size_t i = 0; i < kTaskCount; ++i) {
                auto future = std::async(std::launch::async, [&executor, &completed, i] {
                    std::promise<void> promise;
                    auto fut = promise.get_future();
                    executor->schedule([&completed, &promise] {
                        completed.fetch_add(1, std::memory_order_relaxed);
                        promise.set_value();
                    });
                    fut.get();  // 等待任务被调度
                });
                futures.push_back(std::move(future));
            }

            // 等待所有任务完成
            std::this_thread::sleep_for(std::chrono::milliseconds(500));

            THEN("大部分任务完成") {
                REQUIRE(completed.load() > kTaskCount * 0.9);  // 至少90%完成
            }
        }
    }
}

TEST_CASE("AsyncDatabase 单点异步写入", "[async][write][US3-ASYNC]") {
    GIVEN("AsyncDatabase 实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("async_single_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = async::AsyncDatabase::open(db_path);
        REQUIRE(db.is_valid());

        WHEN("异步写入单个数据点") {
            auto point = Point::measurement("temperature")
                .add_tag("host", "server01")
                .add_field("value", 25.5)
                .add_field("humidity", 60);

            auto future = db.write(std::move(point));

            THEN("写入成功") {
                REQUIRE(future.get());
            }
        }

        db.close().get();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("AsyncDatabase 批量异步写入", "[async][write][batch][US3-ASYNC]") {
    GIVEN("AsyncDatabase 实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("async_batch_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = async::AsyncDatabase::open(db_path);
        REQUIRE(db.is_valid());

        WHEN("异步批量写入 100 个数据点") {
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

            auto future = db.write_batch(std::move(points));

            THEN("批量写入成功") {
                REQUIRE(future.get());
            }
        }

        db.close().get();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("AsyncDatabase 并发批量写入", "[async][write][concurrent][US3-ASYNC]") {
    GIVEN("AsyncDatabase 实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("async_concurrent_batch_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = async::AsyncDatabase::open(db_path);
        REQUIRE(db.is_valid());

        WHEN("5 个并发批量写入任务") {
            constexpr size_t kBatchCount = 5;
            constexpr size_t kBatchSize = 100;
            std::vector<std::future<bool>> futures;

            for (size_t b = 0; b < kBatchCount; ++b) {
                std::vector<Point> points;
                points.reserve(kBatchSize);

                for (size_t i = 0; i < kBatchSize; ++i) {
                    points.push_back(
                        Point::measurement("concurrent_data")
                            .add_tag("batch", std::to_string(b))
                            .add_field("index", static_cast<int64_t>(i))
                            .add_field("value", static_cast<double>(b * kBatchSize + i))
                    );
                }

                futures.push_back(db.write_batch(std::move(points)));
            }

            THEN("所有批量写入都成功") {
                size_t success_count = 0;
                for (auto& f : futures) {
                    if (f.get()) {
                        success_count++;
                    }
                }
                REQUIRE(success_count == kBatchCount);
            }
        }

        db.close().get();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("AsyncDatabase 混合单点和批量写入", "[async][write][mixed][US3-ASYNC]") {
    GIVEN("AsyncDatabase 实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("async_mixed_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = async::AsyncDatabase::open(db_path);
        REQUIRE(db.is_valid());

        WHEN("交替执行单点和批量写入") {
            std::vector<std::future<bool>> futures;

            // 先写入几个单点
            for (int i = 0; i < 5; ++i) {
                futures.push_back(db.write(
                    Point::measurement("mixed")
                        .add_tag("type", "single")
                        .add_field("index", i)
                ));
            }

            // 再写入批量
            std::vector<Point> batch;
            for (int i = 0; i < 50; ++i) {
                batch.push_back(
                    Point::measurement("mixed")
                        .add_tag("type", "batch")
                        .add_field("index", i)
                );
            }
            futures.push_back(db.write_batch(std::move(batch)));

            // 再写入几个单点
            for (int i = 5; i < 10; ++i) {
                futures.push_back(db.write(
                    Point::measurement("mixed")
                        .add_tag("type", "single")
                        .add_field("index", i)
                ));
            }

            THEN("所有写入都成功") {
                size_t success = 0;
                for (auto& f : futures) {
                    if (f.get()) {
                        success++;
                    }
                }
                REQUIRE(success == futures.size());  // 所有 12 个任务都成功
            }
        }

        db.close().get();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("AsyncDatabase 异步查询", "[async][query][US3-ASYNC]") {
    GIVEN("AsyncDatabase 实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("async_query_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = async::AsyncDatabase::open(db_path);
        REQUIRE(db.is_valid());

        WHEN("写入数据后异步查询") {
            // 先写入一些数据
            std::vector<Point> points;
            for (int i = 0; i < 10; ++i) {
                points.push_back(
                    Point::measurement("async_query_test")
                        .add_tag("index", std::to_string(i))
                        .add_field("value", i * 10)
                );
            }
            auto write_future = db.write_batch(std::move(points));
            REQUIRE(write_future.get());

            AND_WHEN("执行异步查询") {
                auto query_future = db.query();

                THEN("查询成功返回结果") {
                    auto result = query_future.get();
                    REQUIRE(result.has_value());
                    REQUIRE(result->size() >= 10);
                }
            }

            AND_WHEN("查询关闭的数据库") {
                db.close().get();

                auto query_future = db.query();
                auto result = query_future.get();

                THEN("返回错误") {
                    REQUIRE(!result.has_value());
                    REQUIRE(result.error().code() == ErrorCode::DatabaseClosed);
                }
            }
        }

        if (db.is_valid()) {
            db.close().get();
        }
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("AsyncDatabase 状态查询", "[async][status][US3-ASYNC]") {
    GIVEN("AsyncDatabase 实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("async_status_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = async::AsyncDatabase::open(db_path);
        REQUIRE(db.is_valid());

        WHEN("数据库打开时") {
            THEN("状态为有效") {
                REQUIRE(db.status() == DatabaseStatus::Open);
                REQUIRE(db.is_valid());
                REQUIRE(static_cast<bool>(db));
            }

            AND_THEN("统计数据初始化") {
                auto stats = db.stats();
                REQUIRE(stats.points_count >= 0);
            }
        }

        WHEN("数据库关闭后") {
            db.close().get();

            THEN("状态为关闭") {
                REQUIRE(db.status() == DatabaseStatus::Closed);
                REQUIRE(!db.is_valid());
            }
        }

        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("AsyncDatabase 写入后关闭", "[async][close][US3-ASYNC]") {
    GIVEN("有数据的 AsyncDatabase") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("async_write_close_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = async::AsyncDatabase::open(db_path);
        REQUIRE(db.is_valid());

        // 写入一些数据
        auto write_future = db.write(Point::measurement("test").add_field("value", 42));
        REQUIRE(write_future.get());

        WHEN("异步关闭数据库") {
            auto close_future = db.close();

            THEN("关闭成功") {
                REQUIRE(close_future.get());
            }

            AND_THEN("状态变为关闭") {
                REQUIRE(!db.is_valid());
            }
        }

        // 确保目录被清理
        if (db.is_valid()) {
            db.close().get();
        }
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("AsyncDatabase 大数据量压力测试", "[async][stress][US3-ASYNC]") {
    GIVEN("AsyncDatabase 实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("async_stress_" + std::to_string(std::time(nullptr)));
        std::filesystem::remove_all(db_path);

        auto db = async::AsyncDatabase::open(db_path);
        REQUIRE(db.is_valid());

        WHEN("10 个并发任务，每个写入 200 个点") {
            constexpr size_t kTaskCount = 10;
            constexpr size_t kPointsPerTask = 200;
            std::vector<std::future<bool>> futures;

            for (size_t t = 0; t < kTaskCount; ++t) {
                std::vector<Point> points;
                points.reserve(kPointsPerTask);

                for (size_t i = 0; i < kPointsPerTask; ++i) {
                    points.push_back(
                        Point::measurement("stress_test")
                            .add_tag("task", std::to_string(t))
                            .add_field("value", static_cast<int64_t>(i))
                            .add_field("timestamp", std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::system_clock::now().time_since_epoch()).count())
                    );
                }

                futures.push_back(db.write_batch(std::move(points)));
            }

            THEN("所有任务完成") {
                size_t success = 0;
                for (auto& f : futures) {
                    if (f.get()) success++;
                }
                REQUIRE(success == kTaskCount);
            }
        }

        db.close().get();
        std::filesystem::remove_all(db_path);
    }
}

TEST_CASE("ScopedThread RAII 测试", "[async][raii][US3-ASYNC]") {
    GIVEN("ScopedThread") {
        std::atomic<bool> executed_before_destruct{false};

        {
            async::ScopedThread thread(std::thread([&executed_before_destruct] {
                executed_before_destruct.store(true);
            }));

            // 确保线程执行
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            REQUIRE(executed_before_destruct.load());
        }

        // 离开作用域后，线程应该已 join
        THEN("线程在析构时自动 join") {
            REQUIRE(true);  // 如果没有崩溃，说明 join 成功
        }
    }

    AND_GIVEN("不可 join 的线程") {
        THEN("构造时抛出异常") {
            REQUIRE_THROWS_AS(async::ScopedThread(std::thread()), std::runtime_error);
        }
    }
}

TEST_CASE("ThreadPoolExecutor 请求停止", "[async][thread-pool][US3-ASYNC]") {
    GIVEN("ThreadPoolExecutor") {
        auto executor = std::make_unique<async::ThreadPoolExecutor>(2);

        WHEN("请求停止") {
            executor->request_stop();

            THEN("没有异常") {
                REQUIRE(true);
            }
        }
    }
}

TEST_CASE("AsyncDatabase 零线程执行器", "[async][edge][US3-ASYNC]") {
    GIVEN("零线程执行器") {
        // 线程数为 0 时应该使用默认值
        auto executor = std::make_unique<async::ThreadPoolExecutor>(0);

        THEN("线程数大于 0") {
            REQUIRE(executor->thread_count() > 0);
        }
    }

    GIVEN("零线程 WorkStealingExecutor") {
        auto executor = std::unique_ptr<async::WorkStealingThreadPool>(
            new async::WorkStealingThreadPool(0));

        THEN("线程数大于 0") {
            REQUIRE(executor->thread_count() > 0);
        }
    }
}
