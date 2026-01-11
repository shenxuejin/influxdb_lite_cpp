# Research: C++ Bindings for influxdb-lite

## 研究问题汇总

| 问题 | 决策 | 依据 |
|------|------|------|
| Rust-C++ FFI 方案 | cxx + cxx-async | 类型安全、Future 桥接、FFI 开销 < 10% |
| C++20 概念设计 | 使用 concepts 进行类型约束 | 类型安全、编译期检查 |
| 错误处理 | std::expected（C++23 后向兼容） | C++ 最佳实践、类型安全 |
| 构建系统 | CMake + cxx 集成 | 跨平台、行业标准 |

## 1. Rust-C++ FFI 方案：cxx + cxx-async

### 决策

使用 **cxx** 进行类型安全的 Rust-C++ FFI，配合 **cxx-async** 实现 Rust Future 与 C++20 协程的桥接。

### 架构设计

```text
C++ 用户代码
    ↓
C++ 包装层 (RAII、智能指针、expected)
    ↓
cxx 生成的类型安全桥梁 (SharedPtr, Vec, String)
    ↓
Rust 核心实现 (influxdb-lite)
    ↓
cxx-async: Rust Future ↔ C++20 coroutine 桥接
```

### 核心特性

1. **类型安全**: cxx 自动处理复杂类型（Vec、HashMap、String、SharedPtr）
2. **内存安全**: 共享所有权通过 `SharedPtr` 管理
3. **异步支持**: cxx-async 实现 Rust `Future<T>` 到 C++20 `std::future` 或协程的转换
4. **同步/异步双模式**: API 同时提供阻塞和异步接口

### cxx 共享结构示例

```rust
// Rust 端
#[cxx::bridge]
mod ffi {
    struct PointData {
        measurement: String,
        timestamp: i64,
        tags: Vec<TagData>,
        fields: Vec<FieldData>,
    }

    struct TagData {
        key: String,
        value: String,
    }

    struct FieldData {
        key: String,
        value: FieldValue,
    }

    enum FieldValue {
        F64(f64),
        I64(i64),
        Bool(bool),
        String(String),
    }

    unsafe extern "C++" {
        type Database;
        fn database_open(path: &str, config: &Config) -> Result<Database>;
        fn write_point(db: &mut Database, point: &PointData) -> Result<()>;
        fn query(db: &Database, query: &QueryData) -> Result<Vec<PointData>>;
        fn close(db: &mut Database);
    }
}
```

### cxx-async 异步桥接

```rust
// Rust 端 - 异步函数
#[cxx_async::bridge]
mod async_ffi {
    unsafe extern "C++" {
        type Database;

        async fn database_open(path: &str, config: &Config) -> Result<Database>;
        async fn write_point(db: &mut Database, point: &PointData) -> Result<()>;
        async fn query(db: &Database, query: &QueryData) -> Result<Vec<PointData>>;
        async fn close(db: &mut Database);
    }
}
```

### C++ 端异步 API 设计

```cpp
// 异步 API - 使用 C++20 协程
namespace influxdb::lite::async {

// 异步数据库操作
class AsyncDatabase {
public:
    // 异步打开数据库
    [[nodiscard]]
    auto open(std::filesystem::path path, Config config = {})
        -> future<expected<Database, Error>>;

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
};

}  // namespace influxdb::lite::async
```

### FFI 性能目标

| 指标 | 目标 | 说明 |
|------|------|------|
| 单次调用开销 | < 10μs | 不包括实际数据库操作 |
| 批量调用开销 | 每数据点 < 1μs | 摊销开销 |
| 内存拷贝 | 最少化 | 尽量使用零拷贝策略 |
| 异步调度开销 | < 5μs | 协程切换开销 |

### 备选方案对比

| 方案 | 优点 | 缺点 | FFI 开销估计 |
|------|------|------|--------------|
| cxx + cxx-async | 类型安全、异步支持、自动代码生成 | 需要 Rust nightly（部分功能） | < 10% |
| cbindgen + 手动 | 稳定、无 nightly 依赖 | 手动维护、类型不安全 | ~15-20% |
| autocxx | Google 支持、自动转换 | 复杂依赖、编译慢 | ~12% |
| 手动 FFI | 完全控制 | 维护成本高、易出错 | ~20% |

### 错误传递机制

```cpp
// cxx 自动将 Rust Result<T, E> 转换为 C++ expected<T, E>

// Rust 端
fn database_open(path: &str) -> Result<Database, DatabaseError> {
    // ...
}

// C++ 端 - 自动生成
class DatabaseError { /* ... */ };

expected<Database, DatabaseError> database_open(std::string_view path);
```

## 2. C++20 Concepts 设计模式

### 决策

为所有模板参数使用 **concepts** 进行约束，提供有意义的错误信息。

### 推荐 Concepts

```cpp
// 标签类型约束
template<typename T>
concept TagValue = std::is_convertible_v<T, std::string_view>;

// 字段类型约束
template<typename T>
concept FieldValue =
    std::same_as<T, double> ||
    std::same_as<T, int64_t> ||
    std::same_as<T, bool> ||
    std::same_as<T, std::string>;

// 可迭代约束
template<typename T>
concept PointIterable = requires(T t) {
    { t.begin() } -> std::input_iterator;
    { t.end() } -> std::input_iterator;
};

// 数据库可关闭约束
template<typename T>
concept CloseableDatabase = requires(T db) {
    { std::move(db).close() } -> expected<void, Error>;
};
```

## 3. 跨平台 CMake 最佳实践

### 决策

使用 **CMake 3.20+** 配合 **cxx** 和 **cxx-async** 的集成配置。

### CMakeLists.txt 结构

```cmake
cmake_minimum_required(VERSION 3.20)
project(influxdb-lite-cpp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 编译器要求
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# cxx 依赖
find_package(cxx REQUIRED)

# 静态/动态链接选项
option(INFLUXDB_LITE_STATIC "Build as static library" OFF)

# 安装配置
include(GNUInstallDirs)
install(TARGETS influxdb-lite
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
```

## 4. C++ 错误处理策略

### 决策

使用 **std::expected**（C++23）作为主要错误处理机制，向后兼容 C++20。

### 设计

```cpp
// 前向声明
template<typename T, typename E>
class expected;

// 错误类型枚举
enum class ErrorCode {
    Ok = 0,
    InvalidArgument,
    DatabaseClosed,
    IoError,
    ResourceExhausted,
    ConcurrentModification,
};

// 错误类
class Error {
public:
    ErrorCode code() const noexcept { return code_; }
    std::string_view message() const noexcept { return message_; }
    // ... 其他方法
private:
    ErrorCode code_;
    const char* message_;
};

// 简化的 expected 实现（C++20 兼容）
template<typename T, typename E = Error>
class expected {
public:
    expected(T&& value) : has_value_(true), value_(std::move(value)) {}
    expected(E&& error) : has_value_(false), error_(std::move(error)) {}

    bool has_value() const noexcept { return has_value_; }
    T& value() { return std::move(value_); }
    E& error() { return std::move(error_); }

private:
    bool has_value_;
    std::variant<T, E> storage_;
};
```

## 5. 线程安全设计

### 决策

使用 **细粒度锁** + **cxx-async 无锁调度** 的混合策略。

### 设计原则

1. **数据库级锁**: 创建/销毁操作使用互斥锁
2. **写入队列**: 使用多生产者单消费者队列
3. **读操作**: 共享锁允许并发读取
4. **异步操作**: cxx-async 处理 Future 调度，无额外锁开销

## 6. 性能优化策略

### 决策

1. **零拷贝查询结果**: 使用 cxx 的 SharedPtr 共享数据
2. **批量写入优化**: 预分配 Vec，减少内存重新分配
3. **异步批处理**: 异步接口支持批量操作聚合

## 参考资料

1. [cxx - Safe FFI between Rust and C++](https://github.com/dtolnay/cxx)
2. [cxx-async - Bridge Rust Future to C++](https://github.com/dtolnay/cxx-async)
3. [C++20 Concepts](https://en.cppreference.com/w/cpp/language/constraints)
4. [std::expected Proposal](https://www.open-std.org/jtc1/sc22/wg21/docs/p0323r10.html)
5. [CMake Best Practices](https://cmake.org/cmake/help/latest/guide/tutorial/)
