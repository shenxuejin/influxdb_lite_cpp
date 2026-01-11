#include "influxdb-lite/query.hpp"
#include "influxdb-lite/database.hpp"
#include "influxdb-lite/ffi.hpp"
#include "influxdb-lite/ffi_utils.hpp"
#include "influxdb-lite/cffi.h"
#include <cassert>
#include <iostream>

namespace influxdb::lite {

Query Query::create(std::shared_ptr<Database> db) {
    Query q;
    q.database_ = std::weak_ptr<Database>(std::move(db));
    return q;
}

Query& Query::where(std::string_view key, std::string_view value) {
    tag_filters_.push_back({std::string(key), std::string(value), FilterOp::Equal});
    return *this;
}

Query& Query::where_not(std::string_view key, std::string_view value) {
    tag_filters_.push_back({std::string(key), std::string(value), FilterOp::NotEqual});
    return *this;
}

Query& Query::where_regex(std::string_view key, std::string_view pattern) {
    tag_filters_.push_back({std::string(key), std::string(pattern), FilterOp::RegexMatch});
    return *this;
}

Query& Query::on_measurement(std::string_view name) {
    measurement_ = std::string(name);
    return *this;
}

Query& Query::measurements_starting_with(std::string_view prefix) {
    measurement_prefix_ = std::string(prefix);
    return *this;
}

Query& Query::time_range(std::chrono::milliseconds start,
                         std::optional<std::chrono::milliseconds> end) {
    auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    auto start_ts = now - start.count();

    if (end.has_value()) {
        auto end_ts = now - end->count();
        if (start_ts <= end_ts) {
            time_range_.start = start_ts;
            time_range_.end = end_ts;
        } else {
            time_range_.start = start_ts;
            time_range_.end = std::nullopt;
        }
    } else {
        time_range_.start = start_ts;
    }
    return *this;
}

Query& Query::time_range(std::optional<std::chrono::milliseconds> duration) {
    if (duration.has_value()) {
        auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        time_range_.start = now - duration->count();
    }
    return *this;
}

Query& Query::since(std::chrono::milliseconds duration) {
    auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    time_range_.start = now - duration.count();
    return *this;
}

Query& Query::limit(size_t n) {
    constexpr size_t kMaxLimit = 100000;
    if (n > kMaxLimit) {
        n = kMaxLimit;
    }
    limit_ = n;
    return *this;
}

Query& Query::offset(size_t n) {
    offset_ = n;
    return *this;
}

Query& Query::count() {
    aggregate_ = AggregateOp::Count;
    return *this;
}

Query& Query::mean() {
    aggregate_ = AggregateOp::Mean;
    return *this;
}

Query& Query::sum() {
    aggregate_ = AggregateOp::Sum;
    return *this;
}

Query& Query::min() {
    aggregate_ = AggregateOp::Min;
    return *this;
}

Query& Query::max() {
    aggregate_ = AggregateOp::Max;
    return *this;
}

Result<std::vector<Point>> Query::execute() & {
    auto db = database_.lock();

    if (!db) {
        return Result<std::vector<Point>>(unexpect, Error::database_closed());
    }

    if (db->handle() == nullptr) {
        return Result<std::vector<Point>>(unexpect, Error::database_closed());
    }

    // 使用 FFI 缓存保持查询参数指针有效
    ffi::QueryArgsCache cache;
    std::string measurement;
    std::string measurement_prefix;
    std::vector<influxdb_lite_tag_filter_t> tag_filters;
    int64_t time_range_start = 0;
    int64_t time_range_end = 0;
    bool has_time_range_start = false;
    bool has_time_range_end = false;
    bool has_measurement_prefix = false;
    size_t limit = 0;
    size_t offset = 0;
    int32_t aggregate = 0;

    // 转换查询参数
    cache.to_c_query_args(*this,
                          measurement,
                          measurement_prefix,
                          has_measurement_prefix,
                          tag_filters,
                          time_range_start,
                          time_range_end,
                          has_time_range_start,
                          has_time_range_end,
                          limit,
                          offset,
                          aggregate);

    std::cerr << "[DEBUG] Calling query with measurement='" << measurement << "'" << std::endl;
    std::cerr << "[DEBUG] measurement_prefix='" << measurement_prefix << "', has_measurement_prefix=" << has_measurement_prefix << std::endl;

    // 如果有 measurement_prefix，使用新函数
    if (has_measurement_prefix) {
        auto* c_result = influxdb_lite_database_query_with_prefix(
            db->handle(),
            measurement.c_str(),
            measurement_prefix.c_str(),
            tag_filters.data(),
            tag_filters.size(),
            time_range_start,
            time_range_end,
            has_time_range_start,
            has_time_range_end,
            limit,
            offset,
            aggregate);

        std::cerr << "[DEBUG] Query with prefix returned: " << (void*)c_result << std::endl;

        // 转换结果
        auto points = ffi::c_query_result_to_points(c_result);
        std::cerr << "[DEBUG] Converted " << points.size() << " points" << std::endl;

        // 释放 Rust 端的结果内存
        if (c_result) {
            influxdb_lite_c_query_result_free(c_result);
        }

        return Result<std::vector<Point>>(std::move(points));
    }

    // 使用原来的查询函数
    auto* c_result = influxdb_lite_database_query_c(
        db->handle(),
        measurement.c_str(),
        tag_filters.data(),
        tag_filters.size(),
        time_range_start,
        time_range_end,
        has_time_range_start,
        has_time_range_end,
        limit,
        offset,
        aggregate);

    std::cerr << "[DEBUG] Query returned: " << (void*)c_result << std::endl;

    // 转换结果
    auto points = ffi::c_query_result_to_points(c_result);

    std::cerr << "[DEBUG] Converted " << points.size() << " points" << std::endl;

    // 释放 Rust 端的结果内存
    if (c_result) {
        influxdb_lite_c_query_result_free(c_result);
    }

    return Result<std::vector<Point>>(std::move(points));
}

} // namespace influxdb::lite
