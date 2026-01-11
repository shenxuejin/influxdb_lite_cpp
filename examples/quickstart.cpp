/**
 * @file quickstart.cpp
 * @brief influxdb-lite C++ 快速开始示例
 *
 * 本示例展示如何使用 influxdb-lite 库进行时序数据操作，
 * 包括写入、查询、过滤和聚合等功能。
 */

#include <influxdb-lite.hpp>
#include <influxdb-lite/query.hpp>
#include <influxdb-lite/async.hpp>
#include <iostream>
#include <chrono>
#include <thread>
#include <filesystem>
#include <cassert>
#include <memory>

using namespace influxdb::lite;

// 辅助函数：打印数据点
void print_point(const Point& point) {
    std::cout << "  Point: " << point.measurement();
    std::cout << " tags={";
    bool first = true;
    for (const auto& tag : point.tags()) {
        if (!first) std::cout << ", ";
        first = false;
        std::cout << tag.key << "=" << tag.value;
    }
    std::cout << "} fields={";
    first = true;
    for (const auto& field : point.fields()) {
        if (!first) std::cout << ", ";
        first = false;
        std::cout << field.key << "=";
        if (std::holds_alternative<double>(field.value)) {
            std::cout << std::get<double>(field.value);
        } else if (std::holds_alternative<int64_t>(field.value)) {
            std::cout << std::get<int64_t>(field.value);
        } else if (std::holds_alternative<bool>(field.value)) {
            std::cout << std::boolalpha << std::get<bool>(field.value);
        } else {
            std::cout << "\"" << std::get<std::string>(field.value) << "\"";
        }
    }
    std::cout << "} timestamp=" << point.timestamp() << std::endl;
}

int main() {
    std::cout << "=== influxdb-lite C++ 快速开始 ===" << std::endl;

    // 清理旧数据库
    std::filesystem::remove("./metrics.db");

    // 1. 创建数据库
    std::cout << "\n1. 创建数据库..." << std::endl;
    auto db = Database::open(std::filesystem::path("./metrics.db"));
    if (!db) {
        std::cerr << "错误: 无法创建数据库" << std::endl;
        return 1;
    }
    std::cout << "   数据库创建成功！" << std::endl;

    // 2. 写入 CPU 指标数据点
    std::cout << "\n2. 写入 CPU 指标..." << std::endl;
    auto cpu_point = Point::measurement("cpu")
        .add_tag("host", "server01")
        .add_tag("region", "us-west")
        .add_field("usage_percent", 75.5)
        .add_field("idle_percent", 24.5)
        .add_field("context_switches", 1000L)
        .set_timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());

    auto write_result = db->write(cpu_point);
    if (!write_result) {
        std::cerr << "写入失败: " << write_result.error().message() << std::endl;
    } else {
        std::cout << "   CPU 指标写入成功！" << std::endl;
    }

    // 3. 批量写入温度传感器数据
    std::cout << "\n3. 批量写入温度传感器数据..." << std::endl;
    std::vector<Point> batch;
    auto base_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    for (int i = 0; i < 50; ++i) {
        auto point = Point::measurement("temperature")
            .add_tag("sensor", "sensor-" + std::to_string(i % 5))
            .add_tag("room", i % 2 == 0 ? "living_room" : "bedroom")
            .add_field("value", 20.0 + (i % 10) * 0.5)
            .add_field("humidity", 40.0 + (i % 20))
            .set_timestamp(base_time + i * 60000);  // 每分钟一个点

        batch.push_back(std::move(point));
    }

    auto batch_result = db->write_batch(std::move(batch));
    if (!batch_result) {
        std::cerr << "批量写入失败: " << batch_result.error().message() << std::endl;
    } else {
        std::cout << "   批量写入 50 个温度数据点成功！" << std::endl;
    }

    // 4. 基本查询 - 按测量名称
    std::cout << "\n4. 基本查询 - 按测量名称..." << std::endl;
    auto query1_result = db->query()
        .on_measurement("temperature")
        .limit(5)
        .execute();

    if (!query1_result) {
        std::cerr << "查询失败: " << query1_result.error().message() << std::endl;
    } else {
        std::cout << "   查询到 " << query1_result->size() << " 个温度数据点" << std::endl;
        for (const auto& p : *query1_result) {
            print_point(p);
        }
    }

    // 5. 带标签过滤的查询
    std::cout << "\n5. 带标签过滤的查询..." << std::endl;
    auto query2_result = db->query()
        .on_measurement("temperature")
        .where("room", "living_room")
        .limit(10)
        .execute();

    if (!query2_result) {
        std::cerr << "查询失败: " << query2_result.error().message() << std::endl;
    } else {
        std::cout << "   查询到 " << query2_result->size()
                  << " 个 living_room 温度数据点" << std::endl;
        for (const auto& p : *query2_result) {
            print_point(p);
        }
    }

    // 6. 排除标签的查询
    std::cout << "\n6. 排除标签的查询..." << std::endl;
    auto query3_result = db->query()
        .on_measurement("temperature")
        .where_not("room", "bedroom")
        .limit(10)
        .execute();

    if (!query3_result) {
        std::cerr << "查询失败: " << query3_result.error().message() << std::endl;
    } else {
        std::cout << "   查询到 " << query3_result->size()
                  << " 个非 bedroom 温度数据点" << std::endl;
    }

    // 7. 多标签过滤查询
    std::cout << "\n7. 多标签过滤查询..." << std::endl;
    auto query4_result = db->query()
        .on_measurement("temperature")
        .where("room", "living_room")
        .where("sensor", "sensor-0")
        .limit(10)
        .execute();

    if (!query4_result) {
        std::cerr << "查询失败: " << query4_result.error().message() << std::endl;
    } else {
        std::cout << "   查询到 " << query4_result->size()
                  << " 个 living_room/sensor-0 温度数据点" << std::endl;
    }

    // 8. 聚合查询 - Count
    std::cout << "\n8. 聚合查询 - Count..." << std::endl;
    auto count_result = db->query()
        .on_measurement("temperature")
        .count()
        .execute();

    if (!count_result) {
        std::cerr << "聚合查询失败: " << count_result.error().message() << std::endl;
    } else {
        std::cout << "   温度数据点总数: " << count_result->size() << std::endl;
        for (const auto& p : *count_result) {
            print_point(p);
        }
    }

    // 9. 聚合查询 - Mean
    std::cout << "\n9. 聚合查询 - Mean..." << std::endl;
    auto mean_result = db->query()
        .on_measurement("temperature")
        .mean()
        .execute();

    if (!mean_result) {
        std::cerr << "聚合查询失败: " << mean_result.error().message() << std::endl;
    } else {
        std::cout << "   温度平均值结果: " << mean_result->size() << " 个聚合点" << std::endl;
        for (const auto& p : *mean_result) {
            print_point(p);
        }
    }

    // 10. 聚合查询 - Sum
    std::cout << "\n10. 聚合查询 - Sum..." << std::endl;
    auto sum_result = db->query()
        .on_measurement("temperature")
        .sum()
        .execute();

    if (!sum_result) {
        std::cerr << "聚合查询失败: " << sum_result.error().message() << std::endl;
    } else {
        std::cout << "   温度求和结果: " << sum_result->size() << " 个聚合点" << std::endl;
        for (const auto& p : *sum_result) {
            print_point(p);
        }
    }

    // 11. 聚合查询 - Min/Max
    std::cout << "\n11. 聚合查询 - Min/Max..." << std::endl;
    auto min_result = db->query()
        .on_measurement("temperature")
        .min()
        .execute();

    auto max_result = db->query()
        .on_measurement("temperature")
        .max()
        .execute();

    if (min_result && max_result) {
        std::cout << "   温度最小值: ";
        for (const auto& p : *min_result) {
            print_point(p);
        }
        std::cout << "   温度最大值: ";
        for (const auto& p : *max_result) {
            print_point(p);
        }
    }

    // 12. 分页查询 - limit 和 offset
    std::cout << "\n12. 分页查询 - limit 和 offset..." << std::endl;
    std::cout << "   前 5 个温度点:" << std::endl;
    auto page1_result = db->query()
        .on_measurement("temperature")
        .limit(5)
        .offset(0)
        .execute();

    if (page1_result) {
        for (const auto& p : *page1_result) {
            print_point(p);
        }
    }

    std::cout << "   下一个 5 个温度点 (offset=5):" << std::endl;
    auto page2_result = db->query()
        .on_measurement("temperature")
        .limit(5)
        .offset(5)
        .execute();

    if (page2_result) {
        for (const auto& p : *page2_result) {
            print_point(p);
        }
    }

    // 13. 查询 CPU 数据
    std::cout << "\n13. 查询 CPU 数据..." << std::endl;
    auto cpu_result = db->query()
        .on_measurement("cpu")
        .execute();

    if (cpu_result) {
        std::cout << "   查询到 " << cpu_result->size() << " 个 CPU 数据点" << std::endl;
        for (const auto& p : *cpu_result) {
            print_point(p);
        }
    }

    // 14. 查看数据库统计信息
    std::cout << "\n14. 数据库统计信息..." << std::endl;
    auto stats = db->stats();
    std::cout << "   数据点总数: " << stats.points_count << std::endl;
    std::cout << "   存储大小: " << stats.storage_bytes << " bytes" << std::endl;

    // 15. 错误处理示例
    std::cout << "\n15. 错误处理示例..." << std::endl;

    // 查询不存在的测量
    auto empty_result = db->query()
        .on_measurement("nonexistent_measurement")
        .execute();

    if (!empty_result) {
        std::cerr << "   预期行为: 查询返回空结果 (无错误)" << std::endl;
    } else if (empty_result->empty()) {
        std::cout << "   预期行为: 查询返回空 vector" << std::endl;
    }

    // 16. 关闭数据库
    std::cout << "\n16. 关闭数据库..." << std::endl;
    auto close_result = db->close();
    if (!close_result) {
        std::cerr << "关闭失败: " << close_result.error().message() << std::endl;
    } else {
        std::cout << "   数据库已关闭！" << std::endl;
    }

    std::cout << "\n=== 所有示例完成 ===" << std::endl;

    // 验证数据持久化
    std::cout << "\n=== 验证数据持久化 ===" << std::endl;
    auto db2 = Database::open(std::filesystem::path("./metrics.db"));
    if (db2) {
        auto verify_result = db2->query()
            .on_measurement("temperature")
            .count()
            .execute();

        if (verify_result && !verify_result->empty()) {
            std::cout << "   数据持久化验证成功！温度数据点数量: "
                      << verify_result->size() << std::endl;
        }
        db2->close();
    }

    // 17. 异步数据库操作示例
    std::cout << "\n=== 异步数据库操作示例 ===" << std::endl;
    std::filesystem::remove("./async_metrics.db");

    auto async_db = async::AsyncDatabase::open(std::filesystem::path("./async_metrics.db"));
    if (!async_db) {
        std::cerr << "错误: 无法创建异步数据库" << std::endl;
        return 1;
    }

    // 17.1 异步写入
    std::cout << "\n17.1 异步写入数据点..." << std::endl;
    auto future1 = async_db.write(Point::measurement("async_metric")
        .add_tag("host", "async-server")
        .add_field("value", 42.0));
    bool result1 = future1.get();  // 等待写入完成
    std::cout << "   异步写入结果: " << (result1 ? "成功" : "失败") << std::endl;

    // 17.2 批量异步写入
    std::cout << "\n17.2 批量异步写入..." << std::endl;
    std::vector<Point> async_points;
    for (int i = 0; i < 100; ++i) {
        async_points.push_back(
            Point::measurement("async_batch")
                .add_tag("index", std::to_string(i))
                .add_field("value", static_cast<double>(i))
        );
    }
    auto async_batch_future = async_db.write_batch(std::move(async_points));
    auto async_batch_result = async_batch_future.get();
    std::cout << "   批量异步写入结果: " << (async_batch_result ? "成功" : "失败") << std::endl;

    // 17.3 并发异步写入
    std::cout << "\n17.3 并发异步写入 (10 个任务)..." << std::endl;
    std::vector<std::future<bool>> concurrent_futures;
    for (int i = 0; i < 10; ++i) {
        concurrent_futures.push_back(
            async_db.write(
                Point::measurement("concurrent")
                    .add_tag("task", std::to_string(i))
                    .add_field("data", i * 100)
            )
        );
    }
    size_t success_count = 0;
    for (auto& f : concurrent_futures) {
        if (f.get()) success_count++;
    }
    std::cout << "   并发写入成功: " << success_count << "/10" << std::endl;

    // 17.4 异步关闭
    std::cout << "\n17.4 异步关闭数据库..." << std::endl;
    auto async_close_future = async_db.close();
    auto async_close_result = async_close_future.get();
    std::cout << "   异步关闭结果: " << (async_close_result ? "成功" : "失败") << std::endl;

    // 18. Work Stealing 执行器示例
    std::cout << "\n=== Work Stealing 执行器示例 ===" << std::endl;
    auto executor = std::unique_ptr<async::WorkStealingThreadPool>(
        new async::WorkStealingThreadPool(4));
    std::cout << "   执行器线程数: " << executor->thread_count() << std::endl;

    std::atomic<int> task_counter{0};
    std::vector<std::future<void>> task_futures;

    // 提交多个任务
    for (int i = 0; i < 20; ++i) {
        auto future = std::async(std::launch::async, [&executor, &task_counter] {
            executor->schedule([&task_counter] {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                task_counter.fetch_add(1, std::memory_order_relaxed);
            });
        });
        task_futures.push_back(std::move(future));
    }

    // 等待所有任务提交
    for (auto& f : task_futures) {
        f.get();
    }

    // 等待任务完成
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    std::cout << "   执行的任务数: " << task_counter.load() << "/20" << std::endl;

    std::cout << "\n=== 所有示例完成 ===" << std::endl;

    return 0;
}
