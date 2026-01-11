# API 契约：C++ Bindings

## 概览

本契约定义了 influxdb-lite C++ 绑定的公共 API 表面。所有 API 都遵循以下原则：

1. **RAII**: 资源通过构造函数获取，析构函数释放
2. **类型安全**: 使用 C++20 concepts 进行编译期检查
3. **错误处理**: 使用 `expected<T, Error>` 返回类型
4. **线程安全**: 所有公开 API 可在多线程环境安全调用

## 命名空间

```cpp
namespace influxdb::lite {
```

## 主类

### Database

数据库实例类，提供数据库生命周期管理。

```cpp
class Database {
public:
    // 工厂方法：创建或打开数据库
    static expected<Database, Error> open(
        std::filesystem::path path,
        Config config = {}
    );

    // 工厂方法：从连接字符串打开
    static expected<Database, Error> from_uri(std::string_view uri);

    // 析构函数
    ~Database() noexcept;

    // 禁用拷贝
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // 移动语义
    Database(Database&&) noexcept;
    Database& operator=(Database&&) noexcept;

    // 数据库操作
    expected<void, Error> write(Point point) &&;
    expected<void, Error> write_batch(std::vector<Point> points) &&;

    // 查询操作
    Query query() &&;

    // 状态与统计
    DatabaseStatus status() const noexcept;
    Stats stats() const noexcept;

    // 关闭数据库
    expected<void, Error> close() &&;

    // 工具方法
    explicit operator bool() const noexcept;
};
```

### Point

数据点类，表示单个时序测量。

```cpp
class Point {
public:
    // 工厂方法
    static Point measurement(std::string_view name) noexcept;

    // 标签操作
    Point& add_tag(std::string_view key, std::string_view value) &;
    Point&& add_tag(std::string_view key, std::string_view value) &&;

    // 字段操作
    Point& add_field(std::string_view key, FieldValue value) &;
    Point&& add_field(std::string_view key, FieldValue value) &&;

    // 时间戳操作
    Point& set_timestamp(int64_t timestamp_ms) &;
    Point&& set_timestamp(int64_t timestamp_ms) &&;

    // 工厂方法：当前时间戳
    static Point from_fields(std::string_view name, FieldMap fields);

    // 属性访问
    std::string_view measurement() const noexcept;
    std::span<const Tag> tags() const noexcept;
    std::span<const Field> fields() const noexcept;
    int64_t timestamp() const noexcept;
};
```

### Query

查询构建器类，支持链式 API。

```cpp
class Query {
public:
    // 标签过滤
    Query& where(std::string_view key, std::string_view value);
    Query& where_not(std::string_view key, std::string_view value);
    Query& where_regex(std::string_view key, std::string_view pattern);

    // 测量过滤
    Query& on_measurement(std::string_view name);
    Query& measurements_starting_with(std::string_view prefix);

    // 时间范围
    Query& time_range(std::chrono::milliseconds start, std::optional<std::chrono::milliseconds> end = std::nullopt);
    Query& since(std::chrono::milliseconds duration);

    // 分页
    Query& limit(size_t n);
    Query& offset(size_t n);

    // 聚合
    Query& count();
    Query& mean();
    Query& sum();
    Query& min();
    Query& max();

    // 执行查询
    expected<Result, Error> execute() &&;
};
```

### Result

查询结果类，提供只读访问。

```cpp
class Result {
public:
    // 迭代器
    using iterator = ResultIterator;
    using const_iterator = ResultIterator;

    iterator begin() noexcept;
    iterator end() noexcept;

    // 属性
    size_t size() const noexcept;
    bool empty() const noexcept;

    // 元素访问
    const Point& operator[](size_t idx) const;
    const Point& at(size_t idx) const;

    // 状态
    ResultStatus status() const noexcept;
};
```

### Error

错误类型，提供错误信息访问。

```cpp
class Error {
public:
    ErrorCode code() const noexcept;
    std::string_view message() const noexcept;

    // 工具方法
    explicit operator bool() const noexcept;
    static Error from_code(ErrorCode code);
};
```

## 类型别名

```cpp
// 字段映射
using FieldMap = std::initializer_list<std::pair<std::string_view, FieldValue>>;

// 期望类型
template<typename T>
using Result = expected<T, Error>;
```

## 常量

```cpp
// 默认配置
inline constexpr size_t DefaultMaxBufferSize = 10000;
inline constexpr std::chrono::milliseconds DefaultFlushInterval = std::chrono::seconds(1);

// 限制
inline constexpr size_t MaxMeasurementNameLength = 512;
inline constexpr size_t MaxTagKeyLength = 256;
inline constexpr size_t MaxFieldKeyLength = 256;
inline constexpr size_t MaxTagValueLength = 4096;
inline constexpr size_t MaxFieldValueLength = 65536;
```

## 使用示例

### 基本写入

```cpp
auto db = Database::open("./metrics.db");

auto point = Point::measurement("cpu")
    .add_tag("host", "server01")
    .add_field("usage", 75.5)
    .set_timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count());

auto result = std::move(db).write(std::move(point));
if (!result) {
    // 处理错误
    std::cerr << "Write failed: " << result.error().message() << std::endl;
}
```

### 批量写入

```cpp
std::vector<Point> points;
for (int i = 0; i < 1000; ++i) {
    points.push_back(
        Point::measurement("sensor")
            .add_field("value", static_cast<double>(i))
    );
}

auto result = std::move(db).write_batch(std::move(points));
```

### 查询数据

```cpp
auto result = std::move(db)
    .query()
    .on_measurement("cpu")
    .where("host", "server01")
    .time_range(std::chrono::hours(-24))
    .limit(100)
    .execute();

if (result) {
    for (const auto& point : *result) {
        std::cout << point.measurement() << std::endl;
    }
}
```

## 错误处理模式

### 模式 1：早期返回

```cpp
auto db = Database::open("./test.db");
if (!db) {
    return db.error();
}
// 继续处理...
```

### 模式 2：链式错误传播

```cpp
return std::move(db)
    .query()
    .on_measurement("test")
    .execute()
    .and_then([](Result r) {
        return process_results(r);
    });
```

### 模式 3：异常兼容

```cpp
// 转换为异常（可选）
auto db = Database::open("./test.db").value();
```

## 线程安全保证

| 方法 | 线程安全 | 说明 |
|------|----------|------|
| Database::open | 是 | 工厂方法线程安全 |
| write | 是 | 内部使用互斥锁 |
| write_batch | 是 | 批量操作原子性 |
| query | 是 | 读操作使用共享锁 |
| close | 是 | 关闭操作串行化 |

## 内存模型

```
Database (shared_ptr<Impl>)
    ↓
Impl (互斥锁保护)
    ↓
写入队列 / 存储引擎 (Rust FFI)
```

## 版本兼容性

| 库版本 | C++ 标准 | 编译器最低版本 |
|--------|----------|----------------|
| 1.0.x | C++20 | GCC 10, Clang 13, MSVC 2019 16.10 |
| 2.0.x | C++20 | 同上 |

---

## 异步 API（通过 cxx-async）

### AsyncDatabase

异步数据库类，使用 C++20 协程和 cxx-async 实现。

```cpp
namespace influxdb::lite::async {

class AsyncDatabase {
public:
    // 工厂方法：异步打开数据库
    [[nodiscard]]
    static auto open(
        std::filesystem::path path,
        Config config = {}
    ) -> future<expected<Database, Error>>;

    // 异步写入单点
    [[nodiscard]]
    auto write(Point point) -> future<expected<void, Error>>;

    // 异步批量写入
    [[nodiscard]]
    auto write_batch(std::vector<Point> points)
        -> future<expected<void, Error>>;

    // 异步查询
    [[nodiscard]]
    auto query(Query query) -> future<expected<Result, Error>>;

    // 异步关闭
    [[nodiscard]]
    auto close() -> future<expected<void, Error>>;

    // 状态查询（非异步）
    DatabaseStatus status() const noexcept;
    Stats stats() const noexcept;

    // 工具方法
    explicit operator bool() const noexcept;
};

}  // namespace influxdb::lite::async
```

### 异步使用示例

#### 方式 1：C++20 协程

```cpp
// 异步协程函数
auto write_data(AsyncDatabase& db) -> future<void> {
    // 创建数据点
    auto point = Point::measurement("temperature")
        .add_field("value", 23.5);

    // 异步写入
    auto result = co_await db.write(std::move(point));

    if (!result) {
        std::cerr << "写入失败: " << result.error().message() << std::endl;
        co_return;
    }

    std::cout << "写入成功!" << std::endl;
    co_return;
}

// 调用协程
auto future = write_data(db);
future.wait();
```

#### 方式 2：future.then 链式调用

```cpp
db.write(Point::measurement("test").add_field("value", 42.0))
    .then([](auto result) -> future<void> {
        if (!result) {
            std::cerr << "错误: " << result.error().message() << std::endl;
            co_return;
        }
        std::cout << "写入成功" << std::endl;
        co_return;
    })
    .wait();
```

#### 方式 3：同步等待异步操作

```cpp
auto db = AsyncDatabase::open("./test.db").get();
if (!db) {
    std::cerr << "打开失败" << std::endl;
    return;
}

// 同步等待异步写入完成
auto result = db->write(Point::measurement("cpu").add_field("usage", 75.0)).get();
```

### 异步 FFI 开销

| 操作 | 预期开销 | 说明 |
|------|----------|------|
| 单次调用 | < 10μs | 不包括实际数据库操作 |
| 批量调用 | 每数据点 < 1μs | 摊销开销 |
| 协程切换 | < 5μs | cxx-async 调度开销 |

### 异步与同步 API 对比

| 特性 | 同步 API | 异步 API |
|------|----------|----------|
| 调用方式 | 阻塞 | 非阻塞 |
| 线程模型 | 每请求一线程 | 事件驱动 |
| 内存开销 | 较高 | 较低 |
| 适用场景 | 简单应用、高吞吐量 | 高并发、低延迟 |
| FFI 开销 | ~5% | ~8% |

## FFI 字符串缓存管理

### StringCache 类

`StringCache` 负责管理 FFI 数据转换过程中的字符串生命周期，解决跨语言数据传递的指针有效性 问题。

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
    /// 清空缓存
    void clear() noexcept;

    /// 预分配内存
    void prepare(size_t max_points, size_t max_tags_per_point, size_t max_fields_per_point) noexcept;

    /// 将 Point 转换为 C 兼容的 FFI 格式
    /// @note 返回的 PointData 引用在 clear() 调用前有效
    [[nodiscard]] PointData to_ffi_point(const Point& point);

    /// 将多个 Point 转换为 FFI 格式
    /// @return FFIResult 包含 PointData 向量和缓冲区
    [[nodiscard]] FFIResult to_ffi_points(std::vector<Point>& points);
};
}
```

### 设计原则

1. **缓冲区共享**: `FFIResult` 使用 `shared_ptr<FFIBuffer>` 确保缓冲区在所有 `PointData` 释放前保持有效

2. **数据复制**: 批量操作时将所有字符串复制到独立缓冲区，避免向量重分配导致的指针失效

3. **预分配策略**: 使用 `reserve()` 预分配内存，减少运行时分配开销

### 使用示例

```cpp
// 单点写入（使用 thread_local 缓存）
static thread_local ffi::StringCache cache;
auto ffi_point = cache.to_ffi_point(point);
influxdb_lite_database_write(handle_, &ffi_point);
// cache 在函数返回后自动清理

// 批量写入（使用 shared_ptr 缓冲区）
auto ffi_result = cache.to_ffi_points(points);
influxdb_lite_database_write_batch(
    handle_,
    ffi_result.points.data(),
    ffi_result.points.size()
);
// ffi_result 超出作用域时自动释放缓冲区
```

### 缓冲区生命周期图

```
┌─────────────────────────────────────────────────────────────────┐
│                    FFI 数据传递时序图                             │
├─────────────────────────────────────────────────────────────────┤
│                                                                  │
│  C++ 端                          Rust 端                         │
│    │                                │                            │
│    │ 1. 创建 FFIBuffer              │                            │
│    │ 2. 复制字符串到缓冲区           │                            │
│    │ 3. 构建 PointData（含指针）     │                            │
│    │ ──────────────────────────────>│ 4. cxx FFI 传递            │
│    │                                │                            │
│    │                                │ 5. Rust 克隆数据            │
│    │                                │                            │
│    │ 6. FFIResult 析构              │                            │
│    │    └─> shared_ptr 引用计数归零  │                            │
│    │    └─> FFIBuffer 释放          │                            │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
```

### 线程安全

| 方法 | 线程安全 | 说明 |
|------|----------|------|
| `StringCache::to_ffi_point` | 是 (thread_local) | 每个线程独立缓存 |
| `StringCache::to_ffi_points` | 是 | 返回 shared_ptr，可安全跨线程传递 |
| `FFIBuffer` | 是 | shared_ptr 线程安全引用计数 |

### 内存模型

```
┌─────────────────────────────────────────────────────────────┐
│                    FFI 数据内存布局                          │
├─────────────────────────────────────────────────────────────┤
│                                                              │
│  FFIBuffer (shared_ptr)                                      │
│  ┌─────────────────────────────────────────────────────────┐│
│  │ strings: std::vector<std::string>                       ││
│  │   [0] = measurement                                     ││
│  │   [1] = tag1_key   [2] = tag1_value                     ││
│  │   [3] = tag2_key   [4] = tag2_value                     ││
│  │   ...                                                   ││
│  │                                                         ││
│  │ tags: std::vector<TagData>                             ││
│  │   [{.key="...", .value="..."}, ...]                    ││
│  │                                                         ││
│  │ fields: std::vector<FieldData>                         ││
│  │   [{.key="...", .value_tag=X, .i64_value=...}, ...]    ││
│  └─────────────────────────────────────────────────────────┘│
│                                                              │
│  PointData                                                   │
│  ┌─────────────────────────────────────────────────────────┐│
│  │ .measurement = strings[0].c_str()                       ││
│  │ .tags = buffer->tags.data() + offset                    ││
│  │ .tags_len = tag_count                                   ││
│  │ .fields = buffer->fields.data() + offset                ││
│  │ .fields_len = field_count                               ││
│  └─────────────────────────────────────────────────────────┘│
│                                                              │
└─────────────────────────────────────────────────────────────┘
```
