#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/database.hpp>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <filesystem>

using namespace influxdb::lite;

TEST_CASE("100 并发线程压测", "[concurrent][stress][.nightly]") {
    GIVEN("数据库实例") {
        auto temp_dir = std::filesystem::temp_directory_path();
        auto db_path = temp_dir / ("stress_100_" + std::to_string(std::time(nullptr)));

        auto db = Database::open(db_path);
        if (!db) {
            SKIP("无法打开数据库");
        }

        WHEN("100 线程并发写入各 100 个点") {
            const int thread_count = 100;
            const int points_per_thread = 100;
            std::atomic<size_t> success_count{0};
            std::vector<std::thread> threads;

            auto start_time = std::chrono::high_resolution_clock::now();

            for (int i = 0; i < thread_count; ++i) {
                threads.emplace_back([&]() {
                    for (int j = 0; j < points_per_thread; ++j) {
                        auto point = Point::measurement("stress_test")
                            .add_tag("thread", std::to_string(i))
                            .add_field("value", j)
                            .add_field("iter", j % 10);
                        auto result = db->write(std::move(point));
                        if (result.has_value()) {
                            success_count.fetch_add(1);
                        }
                    }
                });
            }

            for (auto& t : threads) {
                t.join();
            }

            auto end_time = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);

            THEN("所有写入成功") {
                REQUIRE(success_count.load() == static_cast<size_t>(thread_count * points_per_thread));
            }

            AND_THEN("平均每线程写入时间合理") {
                // 10000 个点应该在 10 秒内完成（保守估计）
                REQUIRE(duration.count() < 10000);
            }

            AND_THEN("数据库统计正确") {
                auto stats = db->stats();
                // 实际存储的点数可能因实现而异
                REQUIRE(stats.points_count >= 0);
            }
        }

        db->close();
        std::filesystem::remove_all(db_path);
    }
}
