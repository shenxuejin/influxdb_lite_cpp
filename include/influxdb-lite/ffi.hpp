#ifndef INFLUXDB_LITE_FFI_HPP
#define INFLUXDB_LITE_FFI_HPP

#include "influxdb-lite/cffi.h"
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <optional>

namespace influxdb::lite::ffi {

/// FFI 句柄类型（对应 Rust CDatabaseHandle）
using DatabaseHandle = CDatabaseHandle*;

/// 字段值标签
enum class FieldValueTag : uint32_t {
    I64 = INFLUXDB_LITE_I64,
    U64 = INFLUXDB_LITE_U64,
    F64 = INFLUXDB_LITE_F64,
    String = INFLUXDB_LITE_STRING,
    Bool = INFLUXDB_LITE_BOOL,
};

/// 过滤操作符
enum class FilterOp : uint32_t {
    Equal = 0,
    NotEqual,
    GreaterThan,
    LessThan,
    GreaterEqual,
    LessEqual,
    RegexMatch,
    RegexNotMatch
};

/// 聚合操作
enum class AggregateOp : uint32_t {
    None = 0,
    Count,
    Mean,
    Sum,
    Min,
    Max
};

/// 标签数据
struct TagData {
    std::string key;
    std::string value;
};

/// 字段数据
struct FieldData {
    std::string key;
    FieldValueTag value_tag;
    int64_t i64_value;
    uint64_t u64_value;
    double f64_value;
    std::string string_value;
    bool bool_value;
};

/// 数据点
struct PointData {
    std::string measurement;
    int64_t timestamp;
    std::vector<TagData> tags;
    std::vector<FieldData> fields;
};

/// 数据库统计信息
struct DatabaseStats {
    size_t points_count;
    size_t storage_bytes;
};

/// 标签过滤器
struct TagFilter {
    std::string key;
    std::string value;
    FilterOp op = FilterOp::Equal;
};

/// 时间范围
struct TimeRange {
    int64_t start = 0;
    int64_t end = 0;
    bool inclusive = true;
};

/// 查询过滤器
struct QueryFilter {
    std::string measurement;
    std::vector<TagFilter> tag_filters;
    TimeRange time_range;
    size_t limit = 0;
    size_t offset = 0;
    AggregateOp aggregate = AggregateOp::None;
};

} // namespace influxdb::lite::ffi

#endif // INFLUXDB_LITE_FFI_HPP
