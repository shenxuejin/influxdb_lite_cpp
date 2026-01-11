/**
 * @file concurrent_bench.cpp
 * @brief 并发性能基准测试
 *
 * 测试场景:
 *   - 多线程并发写入性能
 *   - 并发查询性能
 *   - 线程池执行器性能
 *   - Work-Stealing 执行器性能
 */

#include <benchmark/benchmark.h>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/async.hpp>
#include <influxdb-lite/point.hpp>
#include <thread>
#include <vector>
#include <atomic>
#include <barrier>

using namespace influxdb::lite;
using namespace influxdb::lite::async;

// 辅助函数：创建测试点
static Point create_test_point(size_t id) {
    return Point::measurement("sensor")
        .add_tag("thread_id", std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id())))
        .add_tag("sensor_id", std::to_string(id))
        .add_field("value", static_cast<double>(id));
}

// ============ 多线程并发写入基准测试 ============

static void BM_Concurrent_Write_2_Threads(benchmark::State& state) {
    const size_t num_threads = 2;
    const size_t writes_per_thread = 100;

    for (auto _ : state) {
        auto db = Database::open(std::string_view(":memory:"));
        std::vector<std::thread> threads;
        std::atomic<size_t> total_writes{0};

        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&db, &total_writes, writes_per_thread, t]() {
                for (size_t i = 0; i < writes_per_thread; ++i) {
                    db->write(create_test_point(t * writes_per_thread + i));
                    total_writes.fetch_add(1);
                }
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }

        benchmark::DoNotOptimize(total_writes.load());
    }
}
BENCHMARK(BM_Concurrent_Write_2_Threads)->Iterations(100);

static void BM_Concurrent_Write_4_Threads(benchmark::State& state) {
    const size_t num_threads = 4;
    const size_t writes_per_thread = 100;

    for (auto _ : state) {
        auto db = Database::open(std::string_view(":memory:"));
        std::vector<std::thread> threads;
        std::atomic<size_t> total_writes{0};

        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&db, &total_writes, writes_per_thread, t]() {
                for (size_t i = 0; i < writes_per_thread; ++i) {
                    db->write(create_test_point(t * writes_per_thread + i));
                    total_writes.fetch_add(1);
                }
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }

        benchmark::DoNotOptimize(total_writes.load());
    }
}
BENCHMARK(BM_Concurrent_Write_4_Threads)->Iterations(100);

static void BM_Concurrent_Write_8_Threads(benchmark::State& state) {
    const size_t num_threads = 8;
    const size_t writes_per_thread = 100;

    for (auto _ : state) {
        auto db = Database::open(std::string_view(":memory:"));
        std::vector<std::thread> threads;
        std::atomic<size_t> total_writes{0};

        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&db, &total_writes, writes_per_thread, t]() {
                for (size_t i = 0; i < writes_per_thread; ++i) {
                    db->write(create_test_point(t * writes_per_thread + i));
                    total_writes.fetch_add(1);
                }
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }

        benchmark::DoNotOptimize(total_writes.load());
    }
}
BENCHMARK(BM_Concurrent_Write_8_Threads)->Iterations(50);

// ============ 并发批量写入基准测试 ============

static void BM_Concurrent_Batch_Write_4_Threads(benchmark::State& state) {
    const size_t num_threads = 4;
    const size_t batch_size = 100;

    for (auto _ : state) {
        auto db = Database::open(std::string_view(":memory:"));
        std::vector<std::thread> threads;
        std::atomic<size_t> total_writes{0};

        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&db, &total_writes, batch_size, t]() {
                std::vector<Point> points;
                points.reserve(batch_size);
                for (size_t i = 0; i < batch_size; ++i) {
                    points.push_back(create_test_point(t * batch_size + i));
                }
                db->write_batch(std::move(points));
                total_writes.fetch_add(batch_size);
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }

        benchmark::DoNotOptimize(total_writes.load());
    }
}
BENCHMARK(BM_Concurrent_Batch_Write_4_Threads)->Iterations(100);

static void BM_Concurrent_Batch_Write_8_Threads(benchmark::State& state) {
    const size_t num_threads = 8;
    const size_t batch_size = 100;

    for (auto _ : state) {
        auto db = Database::open(std::string_view(":memory:"));
        std::vector<std::thread> threads;
        std::atomic<size_t> total_writes{0};

        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&db, &total_writes, batch_size, t]() {
                std::vector<Point> points;
                points.reserve(batch_size);
                for (size_t i = 0; i < batch_size; ++i) {
                    points.push_back(create_test_point(t * batch_size + i));
                }
                db->write_batch(std::move(points));
                total_writes.fetch_add(batch_size);
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }

        benchmark::DoNotOptimize(total_writes.load());
    }
}
BENCHMARK(BM_Concurrent_Batch_Write_8_Threads)->Iterations(50);

// ============ 并发查询基准测试 ============

static void BM_Concurrent_Query_4_Threads(benchmark::State& state) {
    const size_t num_threads = 4;

    // 准备数据库
    auto db = Database::open(std::string_view(":memory:"));
    std::vector<Point> points;
    points.reserve(1000);
    for (size_t i = 0; i < 1000; ++i) {
        points.push_back(create_test_point(i));
    }
    db->write_batch(std::move(points));

    for (auto _ : state) {
        std::vector<std::thread> threads;
        std::atomic<size_t> total_queries{0};

        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&db, &total_queries]() {
                for (size_t i = 0; i < 100; ++i) {
                    auto results = db->query()
                        .on_measurement("sensor")
                        .limit(10)
                        .execute();
                    total_queries.fetch_add(1);
                }
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }

        benchmark::DoNotOptimize(total_queries.load());
    }
}
BENCHMARK(BM_Concurrent_Query_4_Threads)->Iterations(50);

// ============ 异步数据库基准测试 ============

static void BM_Async_Write_Single(benchmark::State& state) {
    auto db = AsyncDatabase::open(std::string_view(":memory:"));
    size_t counter = 0;

    for (auto _ : state) {
        auto future = db.write(create_test_point(counter++));
        future.wait();
    }
}
BENCHMARK(BM_Async_Write_Single)->Iterations(1000);

static void BM_Async_Write_Batch(benchmark::State& state) {
    auto db = AsyncDatabase::open(std::string_view(":memory:"));
    const size_t batch_size = 100;

    for (auto _ : state) {
        std::vector<Point> points;
        points.reserve(batch_size);
        for (size_t i = 0; i < batch_size; ++i) {
            points.push_back(create_test_point(i));
        }

        auto future = db.write_batch(std::move(points));
        future.wait();
    }
}
BENCHMARK(BM_Async_Write_Batch)->Iterations(100);

// ============ 线程池执行器基准测试 ============

static void BM_ThreadPoolExecutor_Schedule_Task(benchmark::State& state) {
    ThreadPoolExecutor executor(4);

    for (auto _ : state) {
        std::atomic<bool> done{false};
        executor.schedule([&done]() {
            done.store(true);
        });

        while (!done.load()) {
            std::this_thread::yield();
        }
    }
}
BENCHMARK(BM_ThreadPoolExecutor_Schedule_Task)->Iterations(1000);

static void BM_ThreadPoolExecutor_Many_Tasks(benchmark::State& state) {
    const size_t num_tasks = state.range(0);
    ThreadPoolExecutor executor(4);

    for (auto _ : state) {
        std::atomic<size_t> completed{0};

        for (size_t i = 0; i < num_tasks; ++i) {
            executor.schedule([&completed]() {
                completed.fetch_add(1);
            });
        }

        while (completed.load() < num_tasks) {
            std::this_thread::yield();
        }
    }
}
BENCHMARK(BM_ThreadPoolExecutor_Many_Tasks)->Range(10, 1000);

// ============ Work-Stealing 执行器基准测试 ============

static void BM_WorkStealingExecutor_Schedule_Task(benchmark::State& state) {
    WorkStealingExecutor<> executor(4);

    for (auto _ : state) {
        std::atomic<bool> done{false};
        executor.schedule([&done]() {
            done.store(true);
        });

        while (!done.load()) {
            std::this_thread::yield();
        }
    }
}
BENCHMARK(BM_WorkStealingExecutor_Schedule_Task)->Iterations(1000);

static void BM_WorkStealingExecutor_Many_Tasks(benchmark::State& state) {
    const size_t num_tasks = state.range(0);
    WorkStealingExecutor<> executor(4);

    for (auto _ : state) {
        std::atomic<size_t> completed{0};

        for (size_t i = 0; i < num_tasks; ++i) {
            executor.schedule([&completed]() {
                completed.fetch_add(1);
            });
        }

        while (completed.load() < num_tasks) {
            std::this_thread::yield();
        }
    }
}
BENCHMARK(BM_WorkStealingExecutor_Many_Tasks)->Range(10, 1000);

// ============ ThreadPool vs WorkStealing 对比 ============

static void BM_Compare_ThreadPool_100_Tasks(benchmark::State& state) {
    const size_t num_tasks = 100;

    for (auto _ : state) {
        ThreadPoolExecutor executor(4);
        std::atomic<size_t> completed{0};

        for (size_t i = 0; i < num_tasks; ++i) {
            executor.schedule([&completed]() {
                completed.fetch_add(1);
                // 模拟一些工作
                std::this_thread::sleep_for(std::chrono::microseconds(10));
            });
        }

        while (completed.load() < num_tasks) {
            std::this_thread::yield();
        }
    }
}
BENCHMARK(BM_Compare_ThreadPool_100_Tasks)->Iterations(100);

static void BM_Compare_WorkStealing_100_Tasks(benchmark::State& state) {
    const size_t num_tasks = 100;

    for (auto _ : state) {
        WorkStealingExecutor<> executor(4);
        std::atomic<size_t> completed{0};

        for (size_t i = 0; i < num_tasks; ++i) {
            executor.schedule([&completed]() {
                completed.fetch_add(1);
                // 模拟一些工作
                std::this_thread::sleep_for(std::chrono::microseconds(10));
            });
        }

        while (completed.load() < num_tasks) {
            std::this_thread::yield();
        }
    }
}
BENCHMARK(BM_Compare_WorkStealing_100_Tasks)->Iterations(100);

// 注册基准测试
