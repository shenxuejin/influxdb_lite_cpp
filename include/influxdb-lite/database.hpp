#ifndef INFLUXDB_LITE_DATABASE_HPP
#define INFLUXDB_LITE_DATABASE_HPP

#include "influxdb-lite/expected.hpp"
#include "influxdb-lite/error.hpp"
#include "influxdb-lite/config.hpp"
#include "influxdb-lite/point.hpp"
#include "influxdb-lite/query.hpp"
#include "influxdb-lite/ffi.hpp"
#include <string>
#include <string_view>
#include <filesystem>
#include <memory>

namespace influxdb::lite {

/// 数据库状态
enum class DatabaseStatus : uint32_t {
    Closed = 0,
    Open = 1,
    Error = 2
};

/// 数据库统计信息
struct Stats {
    std::size_t points_count = 0;          // 数据点数量
    std::size_t storage_bytes = 0;         // 存储大小（字节）
    std::chrono::milliseconds uptime{};    // 运行时间
};

/// 数据库类（FFI 绑定）
class Database : public std::enable_shared_from_this<Database> {
public:
    /// 工厂方法 - 打开数据库（返回 shared_ptr）
    static std::shared_ptr<Database> open(std::filesystem::path path, Config config = {});
    static std::shared_ptr<Database> open(std::string_view uri, Config config = {});

    /// 析构函数
    ~Database();

    // 禁用拷贝
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // 移动语义
    Database(Database&&) noexcept;
    Database& operator=(Database&&) noexcept;

    // 写入操作
    Result<void> write(Point point) &;
    Result<void> write_batch(std::vector<Point> points) &;

    // 查询操作
    Query query() &;

    // SQL 查询操作
    /// @brief 执行原始 SQL 查询
    /// @param sql SQL 语句（支持 SELECT * FROM measurement WHERE ... 格式）
    /// @return 查询结果，包含匹配条件的数据点
    /// @par 支持的 SQL 语法
    /// @code
    /// SELECT * FROM measurement                    // 查询所有数据
    /// SELECT * FROM measurement WHERE tag = 'value' // 带标签过滤
    /// SELECT * FROM measurement WHERE tag1 = 'a' AND tag2 = 'b' // 多条件
    /// @endcode
    /// @par 示例
    /// @code
    /// auto result = db->query_sql("SELECT * FROM temperature WHERE room = 'living_room'");
    /// for (const auto& point : *result) {
    ///     // 处理结果
    /// }
    /// @endcode
    Result<std::vector<Point>> query_sql(std::string_view sql) &;

    /// @brief 执行 SQL 聚合查询
    /// @param sql SQL 语句（支持 COUNT, SUM, AVG, MIN, MAX 聚合函数）
    /// @return 聚合结果点，COUNT 返回 "count" 字段，其他聚合返回 "result" 字段
    /// @par 支持的聚合语法
    /// @code
    /// SELECT COUNT(*) FROM measurement              // 统计行数
    /// SELECT AVG(field) FROM measurement             // 计算平均值
    /// SELECT SUM(field) FROM measurement             // 计算总和
    /// SELECT MIN(field) FROM measurement             // 最小值
    /// SELECT MAX(field) FROM measurement             // 最大值
    /// SELECT COUNT(*) FROM measurement WHERE tag = 'x' // 带条件聚合
    /// @endcode
    /// @par 示例
    /// @code
    /// auto result = db->query_sql_aggregate("SELECT COUNT(*) FROM cpu WHERE host = 'server-0'");
    /// if (result.has_value()) {
    ///     auto count_val = get_field_value((*result)[0], "count");
    /// }
    /// @endcode
    Result<std::vector<Point>> query_sql_aggregate(std::string_view sql) &;

    // 状态查询
    [[nodiscard]] DatabaseStatus status() const noexcept;
    [[nodiscard]] Stats stats() const noexcept;

    // 关闭
    Result<void> close() &;

    // 数据管理
    Result<void> delete_before(int64_t timestamp) &;
    Result<void> purge() &;

    // 转换
    explicit operator bool() const noexcept;

    // 句柄访问（FFI 使用）
    [[nodiscard]] ffi::DatabaseHandle handle() const noexcept { return handle_; }

private:
    explicit Database(ffi::DatabaseHandle handle) : handle_(handle) {}

    ffi::DatabaseHandle handle_ = nullptr;  // FFI 句柄（由 Rust 管理）
};

} // namespace influxdb::lite

#endif // INFLUXDB_LITE_DATABASE_HPP
