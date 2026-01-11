#include "influxdb-lite/database.hpp"
#include "influxdb-lite/ffi_utils.hpp"
#include <utility>
#include <numeric>

namespace influxdb::lite {

Database::~Database() {
    if (handle_) {
        // 关闭数据库，处理可能的失败情况
        influxdb_lite_database_close(handle_);
        influxdb_lite_database_free(handle_);
        handle_ = nullptr;
        // 注意：即使 close 失败，我们也释放了资源
        // 这是因为 close 失败通常意味着数据库已经处于不一致状态
    }
}

Database::Database(Database&& other) noexcept
    : handle_(other.handle_) {
    other.handle_ = nullptr;
}

Database& Database::operator=(Database&& other) noexcept {
    if (this != &other) {
        // 清理旧句柄
        if (handle_) {
            influxdb_lite_database_close(handle_);
            influxdb_lite_database_free(handle_);
        }
        handle_ = other.handle_;
        other.handle_ = nullptr;
    }
    return *this;
}

std::shared_ptr<Database> Database::open(std::filesystem::path path, Config config) {
    (void)config;
    auto handle = influxdb_lite_database_open(path.string().c_str());
    if (handle) {
        // 注意：无法使用 make_shared，因为 DatabaseHandle 是 void* 类型
        // 且构造函数是 explicit 的，这在某些 STL 实现中存在兼容性问题
        return std::shared_ptr<Database>(new Database(handle));
    }
    return nullptr;
}

std::shared_ptr<Database> Database::open(std::string_view uri, Config config) {
    // Note: influxdb-lite-cpp 是一个嵌入式时序数据库
    // 当前版本仅支持本地文件路径，不支持远程 InfluxDB 服务器连接
    //
    // 对于远程 InfluxDB 连接，请考虑：
    // 1. 使用官方 InfluxDB C++ SDK
    // 2. 通过 HTTP/REST API 直接调用
    // 3. 使用 influxdb-cxx 等第三方库
    //
    // 未来版本可能添加 HTTP 客户端支持
    (void)uri;
    (void)config;
    return nullptr;
}

Result<void> Database::write(Point point) & {
    if (!handle_) {
        return Result<void>(unexpect, Error::database_closed());
    }

    // 提取需要的数据到局部变量，确保在 FFI 调用期间保持有效
    std::string measurement(point.measurement());
    const auto& tags_ref = point.tags();
    const auto& fields_ref = point.fields();
    int64_t timestamp = point.timestamp();

    // 存储字符串数据的向量，确保在 FFI 调用期间保持有效
    std::vector<std::string> string_cache;
    string_cache.reserve(tags_ref.size() * 2 + fields_ref.size() * 2 + 1);

    std::vector<influxdb_lite_tag_data_t> tags;
    tags.reserve(tags_ref.size());

    // 转换标签
    for (const auto& tag : tags_ref) {
        string_cache.push_back(std::string(tag.key));
        string_cache.push_back(std::string(tag.value));
        influxdb_lite_tag_data_t t;
        t.key = string_cache[string_cache.size() - 2].c_str();
        t.value = string_cache[string_cache.size() - 1].c_str();
        tags.push_back(t);
    }

    std::vector<influxdb_lite_field_data_t> fields;
    fields.reserve(fields_ref.size());

    // 转换字段
    for (const auto& field : fields_ref) {
        string_cache.push_back(std::string(field.key));
        influxdb_lite_field_data_t f = {};
        f.key = string_cache.back().c_str();
        f.string_value = "";

        std::visit([&f, &string_cache](const auto& v) {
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
                string_cache.push_back(v);
                f.string_value = string_cache.back().c_str();
                f.i64_value = 0;
                f.f64_value = 0.0;
                f.u64_value = 0;
                f.bool_value = false;
            }
        }, field.value);

        fields.push_back(f);
    }

    auto result = influxdb_lite_database_write(
        handle_,
        measurement.c_str(),
        timestamp,
        tags.data(),
        tags.size(),
        fields.data(),
        fields.size()
    );

    // Rust 返回: 1 = 成功, -1 或其他 = 失败
    if (result == 1) {
        return Result<void>();
    }
    return Result<void>(unexpect, Error::io_error("Write failed"));
}

Result<void> Database::write_batch(std::vector<Point> points) & {
    if (!handle_) {
        return Result<void>(unexpect, Error::database_closed());
    }

    if (points.empty()) {
        return Result<void>();
    }

    for (const auto& point : points) {
        // 提取需要的数据到局部变量，确保在 FFI 调用期间保持有效
        std::string measurement(point.measurement());
        const auto& tags_ref = point.tags();
        const auto& fields_ref = point.fields();
        int64_t timestamp = point.timestamp();

        // 存储字符串数据的向量，确保在 FFI 调用期间保持有效
        std::vector<std::string> string_cache;
        string_cache.reserve(tags_ref.size() * 2 + fields_ref.size() * 2 + 1);

        std::vector<influxdb_lite_tag_data_t> tags;
        tags.reserve(tags_ref.size());

        // 转换标签
        for (const auto& tag : tags_ref) {
            string_cache.push_back(std::string(tag.key));
            string_cache.push_back(std::string(tag.value));
            influxdb_lite_tag_data_t t;
            t.key = string_cache[string_cache.size() - 2].c_str();
            t.value = string_cache[string_cache.size() - 1].c_str();
            tags.push_back(t);
        }

        std::vector<influxdb_lite_field_data_t> fields;
        fields.reserve(fields_ref.size());

        // 转换字段
        for (const auto& field : fields_ref) {
            string_cache.push_back(std::string(field.key));
            influxdb_lite_field_data_t f = {};
            f.key = string_cache.back().c_str();
            f.string_value = "";

            std::visit([&f, &string_cache](const auto& v) {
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
                    string_cache.push_back(v);
                    f.string_value = string_cache.back().c_str();
                    f.i64_value = 0;
                    f.f64_value = 0.0;
                    f.u64_value = 0;
                    f.bool_value = false;
                }
            }, field.value);

            fields.push_back(f);
        }

        auto result = influxdb_lite_database_write(
            handle_,
            measurement.c_str(),
            timestamp,
            tags.data(),
            tags.size(),
            fields.data(),
            fields.size()
        );

        // Rust 返回: 1 = 成功, -1 或其他 = 失败
        if (result != 1) {
            return Result<void>(unexpect, Error::io_error("Batch write failed"));
        }
    }

    return Result<void>();
}

Query Database::query() & {
    return Query::create(shared_from_this());
}

DatabaseStatus Database::status() const noexcept {
    if (!handle_) {
        return DatabaseStatus::Closed;
    }
    auto status = influxdb_lite_database_status(handle_);
    return static_cast<DatabaseStatus>(status);
}

Stats Database::stats() const noexcept {
    if (!handle_) {
        return Stats{};
    }
    auto ffi_stats = influxdb_lite_database_stats(handle_);
    return Stats{
        .points_count = ffi_stats.points_count,
        .storage_bytes = ffi_stats.storage_bytes
    };
}

Result<void> Database::close() & {
    if (!handle_) {
        return Result<void>();
    }

    auto result = influxdb_lite_database_close(handle_);
    if (result == 0) {
        influxdb_lite_database_free(handle_);
        handle_ = nullptr;
        return Result<void>();
    }
    return Result<void>(unexpect, Error::io_error("Close failed"));
}

Database::operator bool() const noexcept {
    return handle_ != nullptr;
}

Result<void> Database::delete_before(int64_t timestamp) & {
    if (!handle_) {
        return Result<void>(unexpect, Error::database_closed());
    }

    auto result = influxdb_lite_database_delete_before(handle_, timestamp);
    if (result == 0) {
        return Result<void>();
    }
    return Result<void>(unexpect, Error::io_error("Delete before failed"));
}

Result<void> Database::purge() & {
    if (!handle_) {
        return Result<void>(unexpect, Error::database_closed());
    }

    auto result = influxdb_lite_database_purge(handle_);
    if (result == 0) {
        return Result<void>();
    }
    return Result<void>(unexpect, Error::io_error("Purge failed"));
}

Result<std::vector<Point>> Database::query_sql(std::string_view sql_view) & {
    if (!handle_) {
        return Result<std::vector<Point>>(unexpect, Error::database_closed());
    }

    std::string sql(sql_view);

    // 使用 Rust FFI 执行 SQL 查询
    auto* result = influxdb_lite_database_query_sql(handle_, sql.c_str());

    if (!result) {
        return Result<std::vector<Point>>(unexpect, Error::io_error("SQL query failed or returned no results"));
    }

    // 转换查询结果
    auto points = ffi::c_query_result_to_points(result);
    influxdb_lite_c_query_result_free(result);

    return Result<std::vector<Point>>(std::move(points));
}

Result<std::vector<Point>> Database::query_sql_aggregate(std::string_view sql_view) & {
    // 聚合查询直接委托给 query_sql，因为 Rust FFI 已经通过 DataFusion 支持 SQL 聚合函数
    return query_sql(sql_view);
}

} // namespace influxdb::lite
