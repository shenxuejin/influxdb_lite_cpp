#ifndef INFLUXDB_LITE_C_H
#define INFLUXDB_LITE_C_H

#include <cstddef>
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

//  opaque 数据库句柄类型（由 Rust FFI 库定义）
typedef struct CDatabaseHandle CDatabaseHandle;

// 声明 Vec 类型（由 Rust 分配）
typedef struct Vec Vec;

// 标签数据（C 字符串版本）
typedef struct {
    const char* key;
    const char* value;
} influxdb_lite_tag_data_t;

// 字段数据（C 字符串版本）
typedef struct {
    const char* key;
    int32_t value_tag;
    int64_t i64_value;
    uint64_t u64_value;
    double f64_value;
    const char* string_value;
    bool bool_value;
} influxdb_lite_field_data_t;

// 点数据（用于查询结果）
typedef struct {
    const char* measurement;
    int64_t timestamp;
    const influxdb_lite_tag_data_t* tags;
    size_t tags_len;
    const influxdb_lite_field_data_t* fields;
    size_t fields_len;
} influxdb_lite_point_data_t;

// C 兼容的 FFI 函数声明 - 使用 CDatabaseHandle* 句柄类型
CDatabaseHandle* influxdb_lite_database_open(const char* path);
int32_t influxdb_lite_database_close(CDatabaseHandle* handle);
int32_t influxdb_lite_database_status(CDatabaseHandle* handle);
void influxdb_lite_database_free(CDatabaseHandle* handle);

// 统计信息结构
typedef struct {
    uint64_t points_count;
    uint64_t storage_bytes;
} influxdb_lite_database_stats_t;

influxdb_lite_database_stats_t influxdb_lite_database_stats(CDatabaseHandle* handle);

// 字段值标签
typedef enum {
    INFLUXDB_LITE_I64 = 0,
    INFLUXDB_LITE_U64 = 1,
    INFLUXDB_LITE_F64 = 2,
    INFLUXDB_LITE_STRING = 3,
    INFLUXDB_LITE_BOOL = 4,
} influxdb_lite_field_value_tag_t;

// 过滤操作符
typedef enum {
    INFLUXDB_LITE_FILTER_EQUAL = 0,
    INFLUXDB_LITE_FILTER_NOT_EQUAL,
    INFLUXDB_LITE_FILTER_GREATER_THAN,
    INFLUXDB_LITE_FILTER_LESS_THAN,
    INFLUXDB_LITE_FILTER_GREATER_EQUAL,
    INFLUXDB_LITE_FILTER_LESS_EQUAL,
    INFLUXDB_LITE_FILTER_REGEX_MATCH,
    INFLUXDB_LITE_FILTER_REGEX_NOT_MATCH,
} influxdb_lite_filter_op_t;

// 聚合操作
typedef enum {
    INFLUXDB_LITE_AGGREGATE_NONE = 0,
    INFLUXDB_LITE_AGGREGATE_COUNT,
    INFLUXDB_LITE_AGGREGATE_MEAN,
    INFLUXDB_LITE_AGGREGATE_SUM,
    INFLUXDB_LITE_AGGREGATE_MIN,
    INFLUXDB_LITE_AGGREGATE_MAX,
} influxdb_lite_aggregate_op_t;

// 标签过滤数据
typedef struct {
    const char* key;
    const char* value;
    int32_t op;
} influxdb_lite_tag_filter_t;

// 写入函数
int32_t influxdb_lite_database_write(
    CDatabaseHandle* handle,
    const char* measurement,
    int64_t timestamp,
    const influxdb_lite_tag_data_t* tags,
    size_t tags_len,
    const influxdb_lite_field_data_t* fields,
    size_t fields_len
);

// 查询函数声明
Vec* influxdb_lite_database_query(
    CDatabaseHandle* handle,
    const char* measurement,
    const influxdb_lite_tag_filter_t* tag_filters,
    size_t tag_filters_len,
    int64_t time_range_start,
    int64_t time_range_end,
    bool has_time_range_start,
    bool has_time_range_end,
    size_t limit,
    size_t offset,
    int32_t aggregate
);

// C 兼容查询结果结构
typedef struct CQueryPointData CQueryPointData;
typedef struct CQueryTagData CQueryTagData;
typedef struct CQueryFieldData CQueryFieldData;
typedef struct CQueryResults CQueryResults;

struct CQueryPointData {
    const char* measurement;
    int64_t timestamp;
    const CQueryTagData* tags;
    size_t tags_count;
    const CQueryFieldData* fields;
    size_t fields_count;
};

struct CQueryTagData {
    const char* key;
    const char* value;
};

struct CQueryFieldData {
    const char* key;
    int32_t value_tag;
    int64_t i64_value;
    uint64_t u64_value;
    double f64_value;
    const char* string_value;
    bool bool_value;
};

struct CQueryResults {
    CQueryPointData* points;
    size_t points_count;
};

// C 兼容查询函数声明
CQueryResults* influxdb_lite_database_query_c(
    CDatabaseHandle* handle,
    const char* measurement,
    const influxdb_lite_tag_filter_t* tag_filters,
    size_t tag_filters_len,
    int64_t time_range_start,
    int64_t time_range_end,
    bool has_time_range_start,
    bool has_time_range_end,
    size_t limit,
    size_t offset,
    int32_t aggregate
);

// C 兼容查询函数声明（支持测量名称前缀过滤）
CQueryResults* influxdb_lite_database_query_with_prefix(
    CDatabaseHandle* handle,
    const char* measurement,
    const char* measurement_prefix,
    const influxdb_lite_tag_filter_t* tag_filters,
    size_t tag_filters_len,
    int64_t time_range_start,
    int64_t time_range_end,
    bool has_time_range_start,
    bool has_time_range_end,
    size_t limit,
    size_t offset,
    int32_t aggregate
);

// 删除操作函数声明
int32_t influxdb_lite_database_delete_before(
    CDatabaseHandle* handle,
    int64_t timestamp
);

// SQL 查询函数声明
CQueryResults* influxdb_lite_database_query_sql(
    CDatabaseHandle* handle,
    const char* sql
);

// 清理操作函数声明
int32_t influxdb_lite_database_purge(CDatabaseHandle* handle);

// C 查询结果辅助函数
size_t influxdb_lite_c_query_result_size(CQueryResults* result);
CQueryPointData* influxdb_lite_c_query_result_get(CQueryResults* result, size_t index);
void influxdb_lite_c_query_result_free(CQueryResults* result);

// 旧版查询结果辅助函数（兼容性）
size_t influxdb_lite_query_result_size(Vec* result);
influxdb_lite_point_data_t* influxdb_lite_query_result_get(Vec* result, size_t index);
void influxdb_lite_query_result_free(Vec* result);

#ifdef __cplusplus
}
#endif

#endif // INFLUXDB_LITE_C_H
