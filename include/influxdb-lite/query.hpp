#ifndef INFLUXDB_LITE_QUERY_HPP
#define INFLUXDB_LITE_QUERY_HPP

#include "influxdb-lite/expected.hpp"
#include "influxdb-lite/error.hpp"
#include "influxdb-lite/point.hpp"
#include <string>
#include <string_view>
#include <chrono>
#include <optional>
#include <vector>
#include <functional>

namespace influxdb::lite {

/// @brief 过滤操作符枚举
/// @details 定义用于标签过滤的比较操作
enum class FilterOp : uint32_t {
    Equal = 0,          ///< 等于
    NotEqual,           ///< 不等于
    GreaterThan,        ///< 大于
    LessThan,           ///< 小于
    GreaterEqual,       ///< 大于等于
    LessEqual,          ///< 小于等于
    RegexMatch,         ///< 正则表达式匹配
    RegexNotMatch       ///< 正则表达式不匹配
};

/// @brief 标签过滤结构
/// @details 用于指定标签的过滤条件和操作符
struct TagFilter {
    std::string key;    ///< 标签键
    std::string value;  ///< 标签值
    FilterOp op = FilterOp::Equal;  ///< 过滤操作符，默认为相等
};

/// @brief 时间范围结构
/// @details 用于指定查询的时间范围
struct TimeRange {
    std::optional<int64_t> start;  ///< 起始时间戳（毫秒）
    std::optional<int64_t> end;    ///< 结束时间戳（毫秒）
    bool inclusive = true;         ///< 是否包含边界值
};

/// @brief 聚合操作枚举
/// @details 定义用于结果聚合的计算操作
enum class AggregateOp : uint32_t {
    None = 0,  ///< 无聚合
    Count,     ///< 计数
    Mean,      ///< 平均值
    Sum,       ///< 求和
    Min,       ///< 最小值
    Max        ///< 最大值
};

/// @brief 前向声明
class Database;

/// @brief 查询构建器类
/// @details 用于构建和执行时序数据查询，支持链式 API
/// @par 示例用法
/// @code
/// auto result = db->query()
///     .on_measurement("temperature")
///     .where("room", "living_room")
///     .limit(10)
///     .execute();
/// @endcode
class Query {
public:
    /// @brief 创建空查询构建器
    /// @return 空 Query 实例
    /// @par 示例
    /// @code
    /// Query query = Query::create();
    /// @endcode
    static Query create() { return Query{}; }

    /// @brief 创建关联数据库的查询构建器
    /// @param db 数据库 shared_ptr
    /// @return 关联数据库的 Query 实例
    /// @par 示例
    /// @code
    /// auto query = Query::create(database);
    /// @endcode
    static Query create(std::shared_ptr<Database> db);

    // ============ 标签过滤方法 ============

    /// @brief 添加标签相等过滤条件
    /// @param key 标签键
    /// @param value 标签值
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().where("host", "server01")...
    /// @endcode
    Query& where(std::string_view key, std::string_view value);

    /// @brief 添加标签不等过滤条件
    /// @param key 标签键
    /// @param value 标签值
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().where_not("status", "offline")...
    /// @endcode
    Query& where_not(std::string_view key, std::string_view value);

    /// @brief 添加正则表达式匹配过滤条件
    /// @param key 标签键
    /// @param pattern 正则表达式模式
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().where_regex("host", "server.*")...
    /// @endcode
    Query& where_regex(std::string_view key, std::string_view pattern);

    // ============ 测量过滤方法 ============

    /// @brief 指定测量名称
    /// @param name 测量名称
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().on_measurement("temperature")...
    /// @endcode
    Query& on_measurement(std::string_view name);

    /// @brief 指定测量名称前缀（暂未实现）
    /// @param prefix 测量名称前缀
    /// @return *this，支持链式调用
    /// @todo 实现正则表达式过滤功能
    Query& measurements_starting_with(std::string_view prefix);

    // ============ 时间范围方法 ============

    /// @brief 设置时间范围
    /// @param start 起始时间偏移（从当前时间向前）
    /// @param end 结束时间偏移（可选，默认为当前时间）
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// // 查询最近 24 小时
    /// db->query().time_range(24h)...
    /// // 查询最近 7 天到最近 1 天
    /// db->query().time_range(7d, 1d)...
    /// @endcode
    Query& time_range(std::chrono::milliseconds start,
                      std::optional<std::chrono::milliseconds> end = std::nullopt);

    /// @brief 设置从指定时间到当前的时间范围
    /// @param duration 时间跨度（从当前时间向前）
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().time_range(1h)...
    /// @endcode
    Query& time_range(std::optional<std::chrono::milliseconds> duration = std::nullopt);

    /// @brief 设置从指定时间到当前的时间范围（别名方法）
    /// @param duration 时间跨度
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().since(30min)...
    /// @endcode
    Query& since(std::chrono::milliseconds duration);

    // ============ 分页方法 ============

    /// @brief 设置返回结果数量限制
    /// @param n 最大返回数量（范围：1 ~ 100000）
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().limit(100)...
    /// @endcode
    /// @note 如果 n = 0，将被视为无限制
    Query& limit(size_t n);

    /// @brief 设置结果偏移量（用于分页）
    /// @param n 跳过的结果数量
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// // 获取第 2 页（每页 10 条）
    /// db->query().limit(10).offset(10)...
    /// @endcode
    /// @note 过大的偏移量可能导致性能问题
    Query& offset(size_t n);

    // ============ 聚合方法 ============

    /// @brief 设置聚合操作：计数
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().on_measurement("temperature").count()...
    /// @endcode
    Query& count();

    /// @brief 设置聚合操作：平均值
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().on_measurement("cpu").mean()...
    /// @endcode
    Query& mean();

    /// @brief 设置聚合操作：求和
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().on_measurement("bytes").sum()...
    /// @endcode
    Query& sum();

    /// @brief 设置聚合操作：最小值
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().on_measurement("temperature").min()...
    /// @endcode
    Query& min();

    /// @brief 设置聚合操作：最大值
    /// @return *this，支持链式调用
    /// @par 示例
    /// @code
    /// db->query().on_measurement("temperature").max()...
    /// @endcode
    Query& max();

    // ============ 执行方法 ============

    /// @brief 执行查询
    /// @return 查询结果，包含 Point 向量或错误信息
    /// @par 示例
    /// @code
    /// auto result = db->query()
    ///     .on_measurement("temperature")
    ///     .where("room", "living_room")
    ///     .limit(10)
    ///     .execute();
    ///
    /// if (result) {
    ///     for (const auto& point : *result) {
    ///         // 处理数据点
    ///     }
    /// }
    /// @endcode
    Result<std::vector<Point>> execute() &;

    // ============ 访问器方法 ============

    /// @brief 获取当前测量的名称
    /// @return 测量名称字符串视图
    [[nodiscard]] std::string_view measurement() const noexcept {
        return measurement_ ? std::string_view(*measurement_) : std::string_view();
    }

    /// @brief 获取测量名称前缀过滤
    /// @return 前缀字符串指针，若未设置则返回 nullptr
    [[nodiscard]] const std::optional<std::string>& measurement_prefix() const noexcept {
        return measurement_prefix_;
    }

    /// @brief 获取标签过滤器列表
    /// @return TagFilter 向量的常量引用
    [[nodiscard]] const std::vector<TagFilter>& tag_filters() const noexcept { return tag_filters_; }

    /// @brief 获取时间范围
    /// @return TimeRange 结构的常量引用
    [[nodiscard]] const TimeRange& time_range() const noexcept { return time_range_; }

    /// @brief 获取限制数量
    /// @return 限制数量
    [[nodiscard]] size_t limit() const noexcept { return limit_; }

    /// @brief 获取偏移量
    /// @return 偏移量
    [[nodiscard]] size_t offset() const noexcept { return offset_; }

    /// @brief 获取聚合操作类型
    /// @return AggregateOp 枚举值
    [[nodiscard]] AggregateOp aggregate() const noexcept { return aggregate_; }

private:
    /// 使用 weak_ptr 避免 Query 延长 Database 的生命周期
    /// @note 如果数据库已销毁，execute() 将返回空结果
    std::weak_ptr<Database> database_;
    std::optional<std::string> measurement_;
    std::optional<std::string> measurement_prefix_;  ///< 测量名称前缀过滤
    std::vector<TagFilter> tag_filters_;
    TimeRange time_range_;
    size_t limit_ = 0;
    size_t offset_ = 0;
    AggregateOp aggregate_ = AggregateOp::None;
};

} // namespace influxdb::lite

#endif // INFLUXDB_LITE_QUERY_HPP
