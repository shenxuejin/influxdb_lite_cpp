#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>
#include <filesystem>
#include <vector>
#include <chrono>
#include <random>
#include <iostream>

using namespace influxdb::lite;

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

// 测试 1：批量写入 100 点
TEST_CASE("Batch write 100 points", "[write][minimal]") {
    auto db_path = unique_db_path("batch_100");

    auto db = Database::open(db_path);
    REQUIRE(db != nullptr);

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

    auto result = db->write_batch(std::move(points));
    REQUIRE(result.has_value());

    // 查询验证
    auto query_result = db->query()
        .on_measurement("sensor_data")
        .count()
        .execute();

    REQUIRE(query_result.has_value());
    REQUIRE(query_result->size() == 1);

    db->close();
    std::filesystem::remove_all(db_path);
}

// 测试 2：写入字段类型
TEST_CASE("Write field types", "[write][minimal]") {
    auto db_path = unique_db_path("field_types");

    auto db = Database::open(db_path);
    REQUIRE(db != nullptr);

    auto point = Point::measurement("multi_type")
        .add_field("int64_val", 42L)
        .add_field("double_val", 3.14159)
        .add_field("bool_val", true)
        .add_field("string_val", std::string("hello"));

    auto result = db->write(std::move(point));
    REQUIRE(result.has_value());

    // 查询验证
    auto query_result = db->query()
        .on_measurement("multi_type")
        .execute();

    REQUIRE(query_result.has_value());
    REQUIRE(query_result->size() == 1);

    const auto& p = (*query_result)[0];
    REQUIRE(p.fields().size() == 4);

    db->close();
    std::filesystem::remove_all(db_path);
}

// 测试 3：链式 API
TEST_CASE("Fluent API write", "[write][minimal]") {
    auto db_path = unique_db_path("fluent");

    auto db = Database::open(db_path);
    REQUIRE(db != nullptr);

    // 写入一个简单点（只用一个字段，不使用链式 API 构建复杂对象）
    auto result = db->write(Point::measurement("test_meas").add_field("value", 42));

    REQUIRE(result.has_value());

    // 调试：打印数据库状态
    auto stats = db->stats();
    std::cout << "DEBUG: Points count after write: " << stats.points_count << std::endl;

    // 查询所有数据
    auto q = db->query();
    auto query_all = q.execute();
    std::cout << "DEBUG: Query all result size: " << query_all->size() << std::endl;

    // 查询指定测量
    auto query = db->query();
    std::cout << "DEBUG: Measurement before filter: '" << (query.measurement().empty() ? "" : std::string(query.measurement())) << "'" << std::endl;
    auto query_result = query
        .on_measurement("test_meas")
        .execute();
    std::cout << "DEBUG: Measurement after filter: '" << (query.measurement().empty() ? "" : std::string(query.measurement())) << "'" << std::endl;

    // 尝试不指定 measurement 查询
    auto query2 = db->query();
    auto query_all2 = query2.execute();
    std::cout << "DEBUG: Query all again result size: " << query_all2->size() << std::endl;

    // 尝试使用不同的 measurement 名称
    auto query3 = db->query();
    query3.on_measurement("test_meas");
    std::cout << "DEBUG: Manual query measurement: '" << (query3.measurement().empty() ? "" : std::string(query3.measurement())) << "'" << std::endl;

    std::cout << "DEBUG: Query test_meas result size: " << query_result->size() << std::endl;

    REQUIRE(query_result.has_value());
    REQUIRE(query_result->size() == 1);

    db->close();
    std::filesystem::remove_all(db_path);
}
