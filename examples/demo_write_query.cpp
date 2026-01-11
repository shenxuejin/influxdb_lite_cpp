/**
 * @file demo_write_query.cpp
 * @brief 数据写入和 SQL 查询演示
 *
 * 演示 influxdb-lite-cpp 的 SQL 查询功能：
 * 1. 数据写入
 * 2. SQL 查询 (SELECT * FROM ...)
 * 3. SQL 聚合查询 (COUNT, SUM, AVG, MIN, MAX)
 */

#include <iostream>
#include <filesystem>
#include <chrono>
#include <thread>
#include <cmath>

#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>

using namespace influxdb::lite;

// 辅助函数：从 Point 获取标签值
std::optional<std::string> get_tag_value(const Point& point, const std::string& key) {
    for (const auto& tag : point.tags()) {
        if (tag.key == key) {
            return tag.value;
        }
    }
    return std::nullopt;
}

// 辅助函数：从 Point 获取字段值
std::optional<FieldValue> get_field_value(const Point& point, const std::string& key) {
    for (const auto& field : point.fields()) {
        if (field.key == key) {
            return field.value;
        }
    }
    return std::nullopt;
}

// 辅助函数：打印字段值
void print_field_value(const std::string& name, const FieldValue& val) {
    std::visit([&](auto&& arg) {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, double>) {
            std::cout << name << ": " << arg;
        } else if constexpr (std::is_same_v<T, int64_t>) {
            std::cout << name << ": " << arg;
        } else if constexpr (std::is_same_v<T, bool>) {
            std::cout << name << ": " << (arg ? "true" : "false");
        } else if constexpr (std::is_same_v<T, std::string>) {
            std::cout << name << ": " << arg;
        }
    }, val);
}

int main() {
    std::cout << "=== InfluxDB-Lite C++ SQL 查询演示 ===\n\n";

    // 创建临时数据库路径
    auto db_path = std::filesystem::temp_directory_path() / "influxdb_lite_sql_demo";

    // 清理已存在的数据库
    if (std::filesystem::exists(db_path)) {
        std::filesystem::remove_all(db_path);
    }

    std::cout << "1. 打开数据库: " << db_path << "\n";
    auto db = Database::open(db_path);
    if (!db) {
        std::cerr << "错误: 无法打开数据库\n";
        return 1;
    }
    std::cout << "   [OK] 数据库打开成功\n\n";

    // ============ 写入测试数据 ============
    std::cout << "2. 写入测试数据\n";
    constexpr size_t kBatchSize = 50;
    std::vector<Point> points;
    points.reserve(kBatchSize);

    auto base_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    for (size_t i = 0; i < kBatchSize; ++i) {
        std::string host = "server-" + std::to_string(i % 3);  // server-0, server-1, server-2
        double usage = 50.0 + (i % 30);  // 50-79
        points.push_back(
            Point::measurement("cpu")
                .add_tag("host", host)
                .add_tag("region", i % 2 == 0 ? "us-east" : "us-west")
                .add_field("usage", usage)
                .add_field("temperature", 60.0 + (i % 10))
                .set_timestamp(base_time + i * 1000)
        );
    }

    if (auto result = db->write_batch(std::move(points)); result.has_value()) {
        std::cout << "   [OK] 批量写入 " << kBatchSize << " 个数据点成功\n\n";
    } else {
        std::cerr << "   [ERROR] 批量写入失败\n";
        return 1;
    }

    // ============ SQL 查询演示 ============
    std::cout << "3. SQL 查询演示\n\n";

    // 3.1 基本 SQL 查询
    std::cout << "   3.1 SELECT * FROM cpu\n";
    auto result1 = db->query_sql("SELECT * FROM cpu");
    if (result1.has_value()) {
        std::cout << "       [OK] 查询到 " << result1->size() << " 条记录\n";
    } else {
        std::cerr << "       [ERROR] " << result1.error().message() << "\n";
    }

    // 3.2 带 WHERE 条件的 SQL 查询
    std::cout << "\n   3.2 SELECT * FROM cpu WHERE host = 'server-0'\n";
    auto result2 = db->query_sql("SELECT * FROM cpu WHERE host = 'server-0'");
    if (result2.has_value()) {
        std::cout << "       [OK] 查询到 " << result2->size() << " 条记录\n";
        if (!result2->empty()) {
            auto host = get_tag_value((*result2)[0], "host");
            std::cout << "       示例: host=" << host.value_or("N/A") << "\n";
        }
    } else {
        std::cerr << "       [ERROR] " << result2.error().message() << "\n";
    }

    // 3.3 多条件 SQL 查询
    std::cout << "\n   3.3 SELECT * FROM cpu WHERE host = 'server-1' AND region = 'us-east'\n";
    auto result3 = db->query_sql("SELECT * FROM cpu WHERE host = 'server-1' AND region = 'us-east'");
    if (result3.has_value()) {
        std::cout << "       [OK] 查询到 " << result3->size() << " 条记录\n";
    } else {
        std::cerr << "       [ERROR] " << result3.error().message() << "\n";
    }

    // 3.4 SQL 聚合查询 - COUNT
    std::cout << "\n   3.4 SQL 聚合查询 - COUNT\n";
    std::cout << "       SELECT COUNT(*) FROM cpu\n";
    auto result4 = db->query_sql_aggregate("SELECT COUNT(*) FROM cpu");
    if (result4.has_value() && !result4->empty()) {
        auto count_val = get_field_value((*result4)[0], "count");
        if (count_val.has_value()) {
            std::cout << "       [OK] COUNT = ";
            std::visit([](auto&& arg) {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, double>) {
                    std::cout << arg;
                } else if constexpr (std::is_same_v<T, int64_t>) {
                    std::cout << arg;
                } else if constexpr (std::is_same_v<T, bool>) {
                    std::cout << (arg ? "true" : "false");
                } else if constexpr (std::is_same_v<T, std::string>) {
                    std::cout << arg;
                }
            }, *count_val);
            std::cout << "\n";
        }
    } else {
        std::cerr << "       [ERROR] 聚合查询失败";
        if (!result4.has_value()) {
            std::cerr << ": " << result4.error().message();
        }
        std::cerr << "\n";
    }

    // 3.5 SQL 聚合查询 - COUNT 带 WHERE
    std::cout << "\n   3.5 SELECT COUNT(*) FROM cpu WHERE host = 'server-0'\n";
    auto result5 = db->query_sql_aggregate("SELECT COUNT(*) FROM cpu WHERE host = 'server-0'");
    if (result5.has_value() && !result5->empty()) {
        auto count_val = get_field_value((*result5)[0], "count");
        if (count_val.has_value()) {
            std::cout << "       [OK] COUNT = ";
            std::visit([](auto&& arg) {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, double>) {
                    std::cout << arg;
                } else if constexpr (std::is_same_v<T, int64_t>) {
                    std::cout << arg;
                } else if constexpr (std::is_same_v<T, bool>) {
                    std::cout << (arg ? "true" : "false");
                } else if constexpr (std::is_same_v<T, std::string>) {
                    std::cout << arg;
                }
            }, *count_val);
            std::cout << "\n";
        }
    } else {
        std::cerr << "       [ERROR] 聚合查询失败\n";
    }

    // 3.6 SQL 聚合查询 - AVG
    std::cout << "\n   3.6 SELECT AVG(usage) FROM cpu WHERE host = 'server-0'\n";
    auto result6 = db->query_sql_aggregate("SELECT AVG(usage) FROM cpu WHERE host = 'server-0'");
    if (result6.has_value() && !result6->empty()) {
        // 非 COUNT 聚合使用 "result" 字段名
        auto avg_val = get_field_value((*result6)[0], "result");
        if (avg_val.has_value()) {
            std::cout << "       [OK] AVG(usage) = ";
            print_field_value("result", *avg_val);
            std::cout << "\n";
        }
    } else {
        std::cerr << "       [ERROR] 聚合查询失败\n";
    }

    // 3.7 SQL 聚合查询 - SUM
    std::cout << "\n   3.7 SELECT SUM(usage) FROM cpu\n";
    auto result7 = db->query_sql_aggregate("SELECT SUM(usage) FROM cpu");
    if (result7.has_value() && !result7->empty()) {
        auto sum_val = get_field_value((*result7)[0], "result");
        if (sum_val.has_value()) {
            std::cout << "       [OK] SUM(usage) = ";
            print_field_value("result", *sum_val);
            std::cout << "\n";
        }
    }

    // 3.8 SQL 聚合查询 - MIN/MAX
    std::cout << "\n   3.8 SELECT MIN(usage), MAX(usage) FROM cpu\n";
    auto result8_min = db->query_sql_aggregate("SELECT MIN(usage) FROM cpu");
    auto result8_max = db->query_sql_aggregate("SELECT MAX(usage) FROM cpu");
    if (result8_min.has_value() && !result8_min->empty()) {
        auto min_val = get_field_value((*result8_min)[0], "result");
        if (min_val.has_value()) {
            std::cout << "       [OK] MIN(usage) = ";
            print_field_value("result", *min_val);
            std::cout << "\n";
        }
    }
    if (result8_max.has_value() && !result8_max->empty()) {
        auto max_val = get_field_value((*result8_max)[0], "result");
        if (max_val.has_value()) {
            std::cout << "       [OK] MAX(usage) = ";
            print_field_value("result", *max_val);
            std::cout << "\n";
        }
    }

    // ============ 关闭数据库 ============
    std::cout << "\n4. 关闭数据库\n";
    if (auto result = db->close(); result.has_value()) {
        std::cout << "   [OK] 数据库已关闭\n";
    }

    // 清理临时文件
    std::filesystem::remove_all(db_path);

    std::cout << "\n=== SQL 查询演示完成 ===\n";
    return 0;
}
