#ifndef INFLUXDB_LITE_POINT_HPP
#define INFLUXDB_LITE_POINT_HPP

#include "influxdb-lite/expected.hpp"
#include "influxdb-lite/error.hpp"
#include <string>
#include <string_view>
#include <vector>
#include <chrono>
#include <variant>

namespace influxdb::lite {

/// 字段值类型
using FieldValue = std::variant<double, int64_t, bool, std::string>;

/// 标签结构
struct Tag {
    std::string key;
    std::string value;
};

/// 字段结构
struct Field {
    std::string key;
    FieldValue value;
};

/// 数据点类
class Point {
public:
    /// 工厂方法 - 创建测量点
    static Point measurement(std::string_view name) noexcept;

    /// 工厂方法 - 从字段创建
    static Point from_fields(std::string_view name,
                             std::initializer_list<std::pair<std::string_view, FieldValue>> fields);

    // 标签操作（链式调用）
    Point& add_tag(std::string_view key, std::string_view value) &;
    Point&& add_tag(std::string_view key, std::string_view value) &&;

    // 字段操作
    Point& add_field(std::string_view key, FieldValue value) &;
    Point&& add_field(std::string_view key, FieldValue value) &&;

    // 时间戳
    Point& set_timestamp(int64_t timestamp_ms) &;
    Point&& set_timestamp(int64_t timestamp_ms) &&;

    // 访问器
    [[nodiscard]] std::string_view measurement() const noexcept;
    [[nodiscard]] const std::vector<Tag>& tags() const noexcept;
    [[nodiscard]] const std::vector<Field>& fields() const noexcept;
    [[nodiscard]] int64_t timestamp() const noexcept;

private:
    explicit Point(std::string name) : measurement_(std::move(name)) {}

    std::string measurement_;
    std::vector<Tag> tags_;
    std::vector<Field> fields_;
    int64_t timestamp_ = 0;
};

} // namespace influxdb::lite

#endif // INFLUXDB_LITE_POINT_HPP
