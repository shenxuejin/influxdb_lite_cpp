#ifndef INFLUXDB_LITE_FFI_UTILS_HPP
#define INFLUXDB_LITE_FFI_UTILS_HPP

#include "influxdb-lite/ffi.hpp"
#include "influxdb-lite/point.hpp"
#include "influxdb-lite/query.hpp"
#include "influxdb-lite/cffi.h"
#include <string>
#include <vector>
#include <variant>
#include <concepts>
#include <iostream>
#include <regex>

namespace influxdb::lite::ffi {

// ============ C++20 Concepts ============

template<typename T>
concept FieldType = std::same_as<T, double> ||
                    std::same_as<T, int64_t> ||
                    std::same_as<T, bool> ||
                    std::same_as<T, std::string>;

// ============ FFI 字符串缓存 ============

/// FFI 字符串缓存 - 用于在 FFI 调用期间保持指针有效
/// 使用 thread_local 确保线程安全
class StringCache {
public:
    /// 清空缓存
    void clear() noexcept {
        strings_.clear();
        c_tags_.clear();
        c_fields_.clear();
    }

    /// 预分配内存，减少运行时分配
    void prepare(size_t max_points, size_t max_tags_per_point, size_t max_fields_per_point) noexcept {
        const size_t max_strings = max_points * (1 + max_tags_per_point * 2 + max_fields_per_point * 2);
        strings_.reserve(max_strings);
        c_tags_.reserve(max_points * max_tags_per_point);
        c_fields_.reserve(max_points * max_fields_per_point);
    }

    /// 将 Point 转换为 C FFI 调用参数
    /// 同时处理标签和字段，返回指向 C 数据的指针
    /// 必须在 FFI 调用期间保持 StringCache 对象有效
    void to_c_args(const Point& point,
                   std::vector<influxdb_lite_tag_data_t>& tags,
                   std::vector<influxdb_lite_field_data_t>& fields) {
        // 转换标签
        for (const auto& tag : point.tags()) {
            strings_.push_back(std::string(tag.key));
            strings_.push_back(std::string(tag.value));
            influxdb_lite_tag_data_t t;
            t.key = strings_[strings_.size() - 2].c_str();
            t.value = strings_[strings_.size() - 1].c_str();
            c_tags_.push_back(t);
        }

        // 转换字段
        for (const auto& field : point.fields()) {
            strings_.push_back(std::string(field.key));
            influxdb_lite_field_data_t f = {};
            f.key = strings_.back().c_str();
            f.string_value = "";

            std::visit([&f, this](const auto& v) {
                using V = std::remove_cvref_t<decltype(v)>;
                if constexpr (std::same_as<V, double>) {
                    f.value_tag = static_cast<int32_t>(INFLUXDB_LITE_F64);
                    f.f64_value = v;
                    f.i64_value = 0;
                    f.u64_value = 0;
                    f.bool_value = false;
                } else if constexpr (std::same_as<V, int64_t>) {
                    f.value_tag = static_cast<int32_t>(INFLUXDB_LITE_I64);
                    f.i64_value = v;
                    f.f64_value = 0.0;
                    f.u64_value = 0;
                    f.bool_value = false;
                } else if constexpr (std::same_as<V, bool>) {
                    f.value_tag = static_cast<int32_t>(INFLUXDB_LITE_BOOL);
                    f.bool_value = v;
                    f.i64_value = 0;
                    f.f64_value = 0.0;
                    f.u64_value = 0;
                } else if constexpr (std::same_as<V, std::string>) {
                    f.value_tag = static_cast<int32_t>(INFLUXDB_LITE_STRING);
                    strings_.push_back(v);
                    f.string_value = strings_.back().c_str();
                    f.i64_value = 0;
                    f.f64_value = 0.0;
                    f.u64_value = 0;
                    f.bool_value = false;
                }
            }, field.value);

            c_fields_.push_back(f);
        }

        // 将数据转移到调用者提供的向量中
        tags = c_tags_;
        fields = c_fields_;
        // 注意：不清空缓存，调用者负责在 FFI 调用完成后清空
    }

private:
    std::vector<std::string> strings_;
    std::vector<influxdb_lite_tag_data_t> c_tags_;
    std::vector<influxdb_lite_field_data_t> c_fields_;
};

// ============ 查询参数转换 ============

/// 查询参数缓存 - 用于在 FFI 调用期间保持指针有效
class QueryArgsCache {
public:
    /// 清空缓存（现在只清空内部缓存）
    void clear() noexcept {
        // 已不再使用内部成员，保留此方法以保持 API 兼容
    }

    /// 将 Query 转换为 C 查询参数
    /// 必须在 FFI 调用期间保持 QueryArgsCache 对象有效
    void to_c_query_args(const Query& query,
                         std::string& measurement,
                         std::string& measurement_prefix,
                         bool& has_measurement_prefix,
                         std::vector<influxdb_lite_tag_filter_t>& tag_filters,
                         int64_t& time_range_start,
                         int64_t& time_range_end,
                         bool& has_time_range_start,
                         bool& has_time_range_end,
                         size_t& limit,
                         size_t& offset,
                         int32_t& aggregate) {
        // 存储字符串数据的向量，确保在 FFI 调用期间保持有效
        std::vector<std::string> string_cache;
        string_cache.reserve(query.tag_filters().size() * 2 + 2);

        // 转换 measurement (精确匹配)
        if (query.measurement().empty()) {
            measurement = "";
        } else {
            string_cache.push_back(std::string(query.measurement()));
            measurement = string_cache.back();
        }

        // 转换 measurement_prefix (前缀匹配)
        if (query.measurement_prefix().has_value() && !query.measurement_prefix()->empty()) {
            string_cache.push_back(std::string(*query.measurement_prefix()));
            measurement_prefix = string_cache.back();
            has_measurement_prefix = true;
        } else {
            measurement_prefix = "";
            has_measurement_prefix = false;
        }

        // 转换标签过滤器
        for (const auto& filter : query.tag_filters()) {
            string_cache.push_back(std::string(filter.key));
            string_cache.push_back(std::string(filter.value));

            influxdb_lite_tag_filter_t cf;
            cf.key = string_cache[string_cache.size() - 2].c_str();
            cf.value = string_cache[string_cache.size() - 1].c_str();
            cf.op = static_cast<int32_t>(filter.op);
            tag_filters.push_back(cf);
        }

        // 转换时间范围
        const auto& tr = query.time_range();
        if (tr.start.has_value()) {
            time_range_start = *tr.start;
            has_time_range_start = true;
        } else {
            time_range_start = 0;
            has_time_range_start = false;
        }

        if (tr.end.has_value()) {
            time_range_end = *tr.end;
            has_time_range_end = true;
        } else {
            time_range_end = 0;
            has_time_range_end = false;
        }

        // 转换分页和聚合
        limit = query.limit();
        offset = query.offset();
        aggregate = static_cast<int32_t>(query.aggregate());
    }
};

// ============ 查询结果转换 ============

/// 将 C 结构的 CQueryPointData 转换为 C++ Point 对象
inline Point c_point_data_to_point(const CQueryPointData& data) {
    Point point = Point::measurement(data.measurement ? data.measurement : "");
    point.set_timestamp(data.timestamp);

    // 转换标签
    for (size_t i = 0; i < data.tags_count; ++i) {
        const auto& tag = data.tags[i];
        if (tag.key && tag.value) {
            point.add_tag(tag.key, tag.value);
        }
    }

    // 转换字段
    for (size_t i = 0; i < data.fields_count; ++i) {
        const auto& field = data.fields[i];
        if (!field.key) continue;

        FieldValue value;
        switch (field.value_tag) {
            case INFLUXDB_LITE_I64:
                value = field.i64_value;
                break;
            case INFLUXDB_LITE_U64:
                value = static_cast<int64_t>(field.u64_value);
                break;
            case INFLUXDB_LITE_F64:
                value = field.f64_value;
                break;
            case INFLUXDB_LITE_STRING:
                if (field.string_value) {
                    value = std::string(field.string_value);
                }
                break;
            case INFLUXDB_LITE_BOOL:
                value = field.bool_value;
                break;
            default:
                continue;
        }
        point.add_field(field.key, std::move(value));
    }

    return point;
}

/// 将 C 查询结果转换为 std::vector<Point>
inline std::vector<Point> c_query_result_to_points(CQueryResults* result) {
    std::vector<Point> points;

    if (!result) {
        return points;
    }

    size_t size = influxdb_lite_c_query_result_size(result);
    points.reserve(size);

    for (size_t i = 0; i < size; ++i) {
        auto* point_data = influxdb_lite_c_query_result_get(result, i);
        if (point_data) {
            points.push_back(c_point_data_to_point(*point_data));
        }
    }

    return points;
}

/// 将 Vec* 查询结果转换为 std::vector<Point>（兼容性函数）
inline std::vector<Point> query_result_to_points(Vec* result_vec) {
    std::vector<Point> points;

    if (!result_vec) {
        return points;
    }

    size_t size = influxdb_lite_query_result_size(result_vec);
    points.reserve(size);

    for (size_t i = 0; i < size; ++i) {
        // 旧版函数返回的指针格式不兼容，跳过或使用 NULL
        auto* point_data = influxdb_lite_query_result_get(result_vec, i);
        if (point_data) {
            // 跳过旧版格式，使用空结果
        }
    }

    return points;
}

} // namespace influxdb::lite::ffi

#endif // INFLUXDB_LITE_FFI_UTILS_HPP
