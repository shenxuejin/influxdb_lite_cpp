# 数据模型：C++ Bindings

## 实体概述

| 实体 | 描述 | 主要属性 |
|------|------|----------|
| Point | 单个时序数据点 | measurement, tags, fields, timestamp |
| Database | 数据库实例 | path, config, status |
| Query | 查询构建器 | filters, range, aggregation |
| Result | 查询结果 | iterator interface |
| Error | 错误类型 | code, message |

## Point（数据点）

### 属性定义

| 属性 | 类型 | 约束 | 说明 |
|------|------|------|------|
| measurement | `std::string_view` | 非空、UTF-8 | 测量名称 |
| timestamp | `int64_t` | 毫秒精度 | Unix 时间戳 |
| tags | `std::vector<Tag>` | 可选 | 标签集合 |
| fields | `std::vector<Field>` | 至少一个 | 字段集合 |

### Tag 类型

```cpp
struct Tag {
    std::string key;     // 标签键
    std::string value;   // 标签值
};
```

### Field 类型

```cpp
struct Field {
    std::string key;     // 字段键
    FieldValue value;    // 字段值（多态）
};

// 联合类型表示支持的字段值
using FieldValue = std::variant<
    double,
    int64_t,
    bool,
    std::string
>;
```

### 验证规则

1. measurement 长度不超过 512 字符
2. tag/field key 长度不超过 256 字符
3. tag/field key 必须以字母或下划线开头
4. timestamp 必须在有效范围内（1970-01-01 至 2106-12-31）

### 状态转换

```
新建 -> 有效 -> 写入完成
                -> 无效（验证失败）
```

## Database（数据库实例）

### 配置

```cpp
struct Config {
    std::filesystem::path path;           // 存储路径
    std::optional<std::chrono::hours> retention;  // 保留策略
    bool synchronous = true;               // 同步写入
    size_t max_buffer_size = 10000;        // 缓冲区大小
};
```

### 状态枚举

```cpp
enum class DatabaseStatus {
    Closed,        // 未打开
    Opening,       // 正在打开
    Ready,         // 可用
    Closing,       // 正在关闭
    Error,         // 错误状态
};
```

### 统计信息

```cpp
struct Stats {
    size_t point_count;        // 数据点总数
    size_t bytes_used;         // 存储大小
    size_t series_count;       // 时序数量
};
```

## Query（查询构建器）

### 过滤器类型

```cpp
// 时间范围
struct TimeRange {
    std::optional<int64_t> start;  // 起始时间戳（含）
    std::optional<int64_t> end;    // 结束时间戳（含）
    bool inclusive = true;
};

// 标签过滤
struct TagFilter {
    std::string key;
    std::string value;
    FilterOp op = FilterOp::Equal;
};

enum class FilterOp {
    Equal,
    NotEqual,
    RegexMatch,
    RegexNotMatch,
};

// 测量过滤
struct MeasurementFilter {
    std::string name;
    bool use_regex = false;
};
```

### 查询构建器 API

```cpp
class Query {
public:
    Query& where(TagFilter filter);
    Query& where(MeasurementFilter filter);
    Query& time_range(TimeRange range);
    Query& limit(size_t n);
    Query& offset(size_t n);
    Query& order(OrderDir dir);

    expected<Result, Error> execute() &&;
};
```

## Result（查询结果）

### 迭代器接口

```cpp
class Result {
public:
    // 随机访问迭代器
    using iterator = ResultIterator;
    using const_iterator = ResultIterator;

    iterator begin();
    iterator end();
    size_t size() const noexcept;

    // 元素访问
    const Point& operator[](size_t idx) const;
};
```

### 状态

```cpp
enum class ResultStatus {
    Valid,      // 结果有效
    Exhausted,  // 已遍历完成
    Error,      // 查询错误
};
```

## Error（错误类型）

### 错误码

```cpp
enum class ErrorCode : int {
    Ok = 0,

    // 参数错误 (1-10)
    InvalidArgument = 1,
    InvalidMeasurementName,
    InvalidTagKey,
    InvalidFieldKey,
    InvalidTimestamp,

    // 状态错误 (11-20)
    DatabaseClosed = 11,
    DatabaseNotFound,
    DatabaseAlreadyOpen,

    // IO 错误 (21-30)
    IoError = 21,
    FileNotFound,
    PermissionDenied,
    DiskFull,

    // 资源错误 (31-40)
    ResourceExhausted = 31,
    MemoryAllocationFailed,

    // 并发错误 (41-50)
    ConcurrentModification = 41,
    LockAcquisitionFailed,
};
```

## 关系图

```
Database
    ├── 1:N → Point (写入的数据点)
    ├── 1:N → Query (创建的查询)
    └── 1:1 → Config (配置信息)

Point
    ├── 1:N → Tag (标签集合)
    └── 1:N → Field (字段集合)

Query
    └── 1:1 → Result (查询结果)

Result
    └── 1:N → Point (结果数据点)
```

## 内存管理

### 所有权策略

| 类型 | 所有权模型 | 线程安全 |
|------|------------|----------|
| Point | 值语义（栈分配或 unique_ptr） | 是 |
| Database | 单例 + shared_ptr | 是 |
| Query | 值语义 | 是 |
| Result | 共享引用（shared_ptr） | 是 |

### RAII 保证

1. 所有资源通过构造函数获取，析构函数释放
2. 禁用拷贝构造，使用移动语义转移所有权
3. 数据库关闭时自动刷新所有挂起的写入

## 异步 API 设计模式（FR-021）

### 同步/异步分离原则

库提供两套独立 API：
- `Database` 类：同步操作（write, query 等阻塞直至完成）
- `AsyncDatabase` 类：异步操作（write, query 等返回 Future/Task）

### AsyncDatabase 类定义

```cpp
namespace influxdb::lite {

class AsyncDatabase {
public:
    // 静态工厂方法 - 返回 Future<AsyncDatabase>
    static auto open(const std::filesystem::path& path, const Config& config = {})
        -> std::future<std::expected<AsyncDatabase, Error>>;

    // 异步写入 - 返回 Future<bool>
    auto write(const Point& point)
        -> std::future<std::expected<void, Error>>;

    // 异步批量写入 - 返回 Future<size_t>
    auto write_batch(std::span<const Point> points)
        -> std::future<std::expected<size_t, Error>>;

    // 异步查询 - 返回 Future<Result>
    auto query(const Query& query)
        -> std::future<std::expected<Result, Error>>;

    // 异步关闭 - 返回 Future<void>
    auto close() -> std::future<void>;

    // 禁用拷贝
    AsyncDatabase(const AsyncDatabase&) = delete;
    AsyncDatabase& operator=(const AsyncDatabase&) = delete;

    // 允许移动
    AsyncDatabase(AsyncDatabase&&) noexcept;
    AsyncDatabase& operator=(AsyncDatabase&&) noexcept;
};

} // namespace influxdb::lite
```

### 使用模式

```cpp
// 模式 1: 阻塞等待结果
auto future = async_db.write(point);
auto result = future.get();  // 阻塞直至完成

// 模式 2: 链式回调 (使用 then 扩展)
async_db.write_batch(points)
    .then([](auto count) {
        fmt::print("写入 {} 个数据点\n", count);
    })
    .except([](auto err) {
        fmt::print("写入失败: {}\n", err.message());
    });

// 模式 3: C++20 协程 (如果编译器支持)
for co_await (auto& result : async_db.query(query)) {
    // 处理每个结果
}
```

### 线程模型

| 组件 | 线程模型 |
|------|----------|
| AsyncDatabase 内部线程池 | 管理 I/O 线程（可配置，默认 4 线程） |
| 用户代码 | 可在任意线程提交任务 |
| 回调执行 | 在提交任务的执行器线程中触发 |
| Future::get() | 可在任何线程调用，会阻塞当前线程 |

### 执行器接口

```cpp
struct Executor {
    virtual ~Executor() = default;
    virtual void schedule(std::function<void()> task) = 0;
    virtual size_t thread_count() const = 0;
};

// 默认使用 std::async 底层线程池
// 可注入自定义执行器（用于集成到应用现有线程模型）
auto set_executor(std::unique_ptr<Executor> exec) -> void;
```

### 与 Database 的关系

```
Database (同步)
    └── 内部使用 FFI 调用 Rust 同步 API

AsyncDatabase (异步)
    └── 内部使用 cxx-async 桥接 Rust Future
    └── 管理线程池执行异步任务
```

**注意**: AsyncDatabase 不继承自 Database，而是作为独立实现。这确保了职责分离和实现简洁性。

## FFI 数据类型

### C FFI 结构体（cffi.h）

C 兼容的 FFI 数据结构，用于跨语言边界传递数据。

```c
// 标签数据
typedef struct {
    const char* key;
    const char* value;
} influxdb_lite_tag_data_t;

// 字段数据
typedef struct {
    const char* key;
    influxdb_lite_field_value_tag_t value_tag;
    int64_t i64_value;
    uint64_t u64_value;
    double f64_value;
    const char* string_value;
    bool bool_value;
} influxdb_lite_field_data_t;

// 点数据
typedef struct {
    const char* measurement;
    int64_t timestamp;
    const influxdb_lite_tag_data_t* tags;
    size_t tags_len;
    const influxdb_lite_field_data_t* fields;
    size_t fields_len;
} influxdb_lite_point_data_t;

// 字段值标签
typedef enum {
    INFLUXDB_LITE_I64 = 0,
    INFLUXDB_LITE_U64 = 1,
    INFLUXDB_LITE_F64 = 2,
    INFLUXDB_LITE_STRING = 3,
    INFLUXDB_LITE_BOOL = 4,
} influxdb_lite_field_value_tag_t;
```

### C++ FFI 包装类型（ffi.hpp）

C++ 封装类型，提供更友好的 API。

```cpp
namespace influxdb::lite::ffi {

using DatabaseHandle = void*;
using QueryHandle = void*;

using TagData = influxdb_lite_tag_data_t;
using FieldData = influxdb_lite_field_data_t;
using PointData = influxdb_lite_point_data_t;

enum class FieldValueTag : uint32_t {
    I64 = INFLUXDB_LITE_I64,
    U64 = INFLUXDB_LITE_U64,
    F64 = INFLUXDB_LITE_F64,
    String = INFLUXDB_LITE_STRING,
    Bool = INFLUXDB_LITE_BOOL,
};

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

enum class AggregateOp : uint32_t {
    None = 0,
    Count,
    Mean,
    Sum,
    Min,
    Max
};
}
```

### FFI 缓冲区管理（ffi_utils.hpp）

解决跨语言数据传递中的指针生命周期问题。

```cpp
namespace influxdb::lite::ffi {

/// @brief FFI 数据缓冲区 - 使用 shared_ptr 管理生命周期
/// @details 确保所有字符串数据在 PointData 使用期间保持有效
struct FFIBuffer {
    std::vector<std::string> strings;  // 存储所有字符串数据
    std::vector<TagData> tags;         // 标签数据
    std::vector<FieldData> fields;     // 字段数据
};

/// @brief FFI 转换结果 - 包含数据和缓冲区
struct FFIResult {
    std::vector<PointData> points;     // FFI 点数据
    std::shared_ptr<FFIBuffer> buffer; // 共享缓冲区
};

class StringCache {
public:
    void clear() noexcept;
    void prepare(size_t max_points, size_t max_tags_per_point, size_t max_fields_per_point) noexcept;
    [[nodiscard]] PointData to_ffi_point(const Point& point);
    [[nodiscard]] FFIResult to_ffi_points(std::vector<Point>& points);
};
}
```

### FFI 数据转换流程

```
┌─────────────────────────────────────────────────────────────────┐
│                    FFI 数据转换流程                              │
├─────────────────────────────────────────────────────────────────┤
│                                                                  │
│  C++ 类型                    FFI 类型              Rust 类型     │
│     │                           │                   │            │
│  Point ─────────────────────> PointData ─────────> PointData   │
│     │                           │                   │            │
│  Tag ───────────────────────> TagData ──────────> TagData     │
│     │                           │                   │            │
│  Field ─────────────────────> FieldData ────────> FieldData   │
│     │                           │                   │            │
│  FieldValue (variant) ───────> Union ───────────> Enum+Union  │
│                                                                  │
│  ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━  │
│                                                                  │
│  字符串生命周期管理:                                              │
│                                                                  │
│  1. StringCache::to_ffi_points() 创建 FFIBuffer                 │
│  2. 将所有 std::string 复制到 FFIBuffer.strings                 │
│  3. PointData 指针指向 FFIBuffer 内的数据                        │
│  4. 返回 FFIResult (包含 shared_ptr<FFIBuffer>)                 │
│  5. cxx FFI 传递 PointData 到 Rust                              │
│  6. Rust 端克隆数据后，shared_ptr 引用计数归零                   │
│  7. FFIBuffer 自动释放                                          │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
```

### 类型映射表

| C++ 类型 | C FFI 类型 | Rust 类型 | 说明 |
|----------|------------|-----------|------|
| `std::string_view` | `const char*` | `&CStr` | 字符串引用 |
| `int64_t` | `int64_t` | `i64` | 整数 |
| `double` | `double` | `f64` | 浮点数 |
| `bool` | `bool` | `bool` | 布尔值 |
| `FieldValue` | union | enum+union | 多类型字段 |
| `std::vector<T>` | `T* + len` | `&[T]` | 数组 |

### 批量操作内存布局

```
FFIBuffer 内存布局（批量写入 5 个点，每个 1 标签 1 字段）:

┌─────────────────────────────────────────────────────────────────┐
│ FFIBuffer                                                        │
├─────────────────────────────────────────────────────────────────┤
│                                                                  │
│ strings vector: [capacity=25]                                    │
│ ┌──────────────────────────────────────────────────────────────┐│
│ │ [0] "cpu"           - measurement (5 points × 5 strings)    ││
│ │ [1] "zone" [2] "A"  - tag key/value (point 0)               ││
│ │ [3] "value" [4] "10" - field key/value (point 0)            ││
│ │ [5] "zone" [6] "A"  - tag key/value (point 1)               ││
│ │ [7] "value" [8] "20" - field key/value (point 1)            ││
│ │ ...                                                           ││
│ │ [20] "zone" [21] "A" - tag key/value (point 4)              ││
│ │ [22] "value" [23] "50" - field key/value (point 4)          ││
│ └──────────────────────────────────────────────────────────────┘│
│                                                                  │
│ tags vector: [capacity=5]                                        │
│ ┌──────────────────────────────────────────────────────────────┐│
│ │ [{.key=&strings[1], .value=&strings[2]},  // point 0       ││
│ │  {.key=&strings[5], .value=&strings[6]},  // point 1       ││
│ │  ...                                   ]                     ││
│ └──────────────────────────────────────────────────────────────┘│
│                                                                  │
│ fields vector: [capacity=5]                                      │
│ ┌──────────────────────────────────────────────────────────────┐│
│ │ [{.key=&strings[3], .value_tag=F64, .f64_value=10.0}, ...] ││
│ └──────────────────────────────────────────────────────────────┘│
│                                                                  │
│ PointData 数组:                                                  │
│ ┌──────────────────────────────────────────────────────────────┐│
│ │ [0] {.measurement=&strings[0], .tags=&tags[0], .tags_len=1}││
│ │ [1] {.measurement=&strings[0], .tags=&tags[1], .tags_len=1}││
│ │ ...                                                           ││
│ └──────────────────────────────────────────────────────────────┘│
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
```
