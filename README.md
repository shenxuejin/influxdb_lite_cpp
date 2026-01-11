# influxdb-lite-cpp

C++ 绑定 for [influxdb-lite](https://github.com/influxdata/influxdb-lite)，一个轻量级嵌入式时序数据库。

## 特性

- **C++20 现代 API**：使用 concepts、ranges、span 和 std::expected
- **类型安全**：通过 cxx FFI 实现 Rust/C++ 类型安全桥接
- **线程安全**：多线程并发读写无数据丢失
- **RAII 内存管理**：自动资源清理，无需手动管理
- **同步/异步双模式**：提供阻塞和异步两种 API
- **查询支持**：支持标签过滤、时间范围、聚合操作、分页和 SQL 查询
- **原生 SQL 支持**：通过 DataFusion 执行完整 SQL 查询
- **跨平台支持**：Linux (GCC/Clang)、macOS (Xcode)、Windows (MSVC)

## 快速开始

### CMake 集成

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyProject CXX)

# 方式 1: FetchContent (推荐)
include(FetchContent)
FetchContent_Declare(influxdb-lite-cpp
    GIT_REPOSITORY https://github.com/yourusername/influxdb-lite-cpp
    GIT_TAG v1.0.0)
FetchContent_MakeAvailable(influxdb-lite-cpp)

# 方式 2: find_package (安装后)
find_package(influxdb-lite-cpp REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE influxdb-lite::cpp)
```

### 示例代码

```cpp
#include <influxdb-lite.hpp>
#include <chrono>

using namespace influxdb::lite;

int main() {
    // 打开数据库
    auto db = Database::open("./test.db");
    if (!db) {
        return 1;
    }

    // 写入数据点
    auto point = Point::measurement("temperature")
        .add_tag("room", "living_room")
        .add_field("value", 23.5)
        .set_timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());

    auto result = db->write(std::move(point));
    if (!result) {
        return 1;
    }

    // 查询数据 - 支持链式 API
    auto points = db->query()
        .on_measurement("temperature")
        .where("room", "living_room")
        .limit(10)
        .execute();

    // 聚合查询
    auto avg_temp = db->query()
        .on_measurement("temperature")
        .mean()
        .execute();

    db->close();
    return 0;
}
```

### 异步 API

```cpp
#include <influxdb-lite/async.hpp>

using namespace influxdb::lite;

int main() {
    // 异步打开数据库
    auto future = async::AsyncDatabase::open("./test.db");
    auto db = future.get();

    if (!db) {
        return 1;
    }

    // 异步写入
    auto write_future = db->write_batch({
        Point::measurement("metric").add_field("value", 1.0),
        Point::measurement("metric").add_field("value", 2.0),
    });

    auto result = write_future.get();
    // 处理结果...

    db->close().get();
    return 0;
}
```

## SQL 查询

本库支持原生 SQL 查询，通过 DataFusion 查询引擎执行：

```cpp
#include <influxdb-lite/database.hpp>

using namespace influxdb::lite;

int main() {
    auto db = Database::open("./test.db");

    // 写入测试数据
    db->write(Point::measurement("cpu")
        .add_tag("host", "server-0")
        .add_field("usage", 75.5));

    db->write(Point::measurement("cpu")
        .add_tag("host", "server-0")
        .add_field("usage", 82.3));

    db->write(Point::measurement("cpu")
        .add_tag("host", "server-1")
        .add_field("usage", 65.0));

    // 基本查询
    auto result = db->query_sql("SELECT * FROM cpu WHERE host = 'server-0'");

    // 聚合查询
    auto count = db->query_sql_aggregate("SELECT COUNT(*) FROM cpu");
    auto avg = db->query_sql_aggregate("SELECT AVG(usage) FROM cpu");
    auto sum = db->query_sql_aggregate("SELECT SUM(usage) FROM cpu WHERE host = 'server-0'");
    auto min = db->query_sql_aggregate("SELECT MIN(usage) FROM cpu");
    auto max = db->query_sql_aggregate("SELECT MAX(usage) FROM cpu");

    db->close();
    return 0;
}
```

### 支持的 SQL 语法

| 类型 | 示例 |
|------|------|
| 基本查询 | `SELECT * FROM measurement` |
| 条件过滤 | `SELECT * FROM cpu WHERE host = 'server-0'` |
| 多条件 | `SELECT * FROM cpu WHERE host = 'server-0' AND usage > 70` |
| 聚合函数 | `SELECT COUNT(*), AVG(usage), SUM(usage) FROM cpu` |
| 分组 | `SELECT host, AVG(usage) FROM cpu GROUP BY host` |

## 查询功能

### 基础查询

| 方法 | 描述 |
|------|------|
| `on_measurement(name)` | 指定测量名称 |
| `where(key, value)` | 标签精确匹配过滤 |
| `where_not(key, value)` | 排除指定标签 |
| `limit(n)` | 限制返回数量 |
| `offset(n)` | 结果偏移（分页） |

### 聚合操作

| 方法 | 描述 |
|------|------|
| `count()` | 统计数量 |
| `mean()` | 计算平均值 |
| `sum()` | 求和 |
| `min()` | 最小值 |
| `max()` | 最大值 |

### 完整查询示例

```cpp
// 按标签过滤
auto result = db->query()
    .on_measurement("temperature")
    .where("room", "living_room")
    .where("sensor", "sensor-1")
    .limit(100)
    .execute();

// 聚合查询
auto stats = db->query()
    .on_measurement("cpu")
    .where("host", "server01")
    .mean()
    .execute();

// 分页查询
auto page1 = db->query()
    .on_measurement("metrics")
    .limit(10)
    .offset(0)
    .execute();

auto page2 = db->query()
    .on_measurement("metrics")
    .limit(10)
    .offset(10)
    .execute();
```

## API 文档

### Database 类

| 方法 | 描述 |
|------|------|
| `Database::open(path, config)` | 打开或创建数据库 |
| `write(point)` | 写入单个数据点 |
| `write_batch(points)` | 批量写入数据点 |
| `query()` | 创建查询构建器 |
| `query_sql(sql)` | 执行 SQL 查询（返回数据点） |
| `query_sql_aggregate(sql)` | 执行 SQL 聚合查询 |
| `status()` | 获取数据库状态 |
| `stats()` | 获取统计信息 |
| `delete_before(timestamp)` | 删除指定时间戳之前的数据 |
| `purge()` | 清除所有数据 |
| `close()` | 关闭数据库 |

### Point 类

| 方法 | 描述 |
|------|------|
| `Point::measurement(name)` | 创建数据点 |
| `add_tag(key, value)` | 添加标签 |
| `add_field(key, value)` | 添加字段（支持多类型） |
| `set_timestamp(ts)` | 设置时间戳（毫秒） |

### Query 构建器

| 方法 | 描述 |
|------|------|
| `on_measurement(name)` | 指定测量名称 |
| `measurements_starting_with(prefix)` | 测量名称前缀过滤 |
| `where(key, value)` | 标签过滤（相等） |
| `where_not(key, value)` | 标签过滤（不相等） |
| `where_regex(key, pattern)` | 正则表达式过滤 |
| `time_range(duration)` | 时间范围 |
| `since(duration)` | 从指定时间到现在 |
| `limit(n)` | 限制返回数量 |
| `offset(n)` | 结果偏移 |
| `count()`, `mean()`, `sum()`, `min()`, `max()` | 聚合函数 |

## 配置选项

```cpp
Config config;
config.path = "./custom.db";  // 数据库路径
config.max_buffer_size = 10000;  // 最大缓冲区大小

auto db = Database::open(config);
```

## 编译要求

- C++20 编译器
- CMake 3.20+
- Rust 工具链 (用于构建 FFI 桥接)
- Python 3.12 (用于 Core3 查询引擎)

### Python 3.12 安装 (macOS)

```bash
brew install python@3.12
export PATH="/usr/local/opt/python@3.12/libexec/bin:$PATH"
```

### 平台支持

| 平台 | 编译器 | 状态 |
|------|--------|------|
| Linux | GCC 10+ | ✅ 支持 |
| Linux | Clang 13+ | ✅ 支持 |
| macOS | Xcode 14+ | ✅ 支持 |
| Windows | MSVC 2019 16.10+ | ✅ 支持 |

## 构建

```bash
# 克隆仓库
git clone https://github.com/yourusername/influxdb-lite-cpp
cd influxdb-lite-cpp

# 设置 Python 3.12 环境 (macOS)
export PATH="/usr/local/opt/python@3.12/libexec/bin:$PATH"

# 构建 Rust FFI 桥接
cd rust-bridge
cargo build --release

# 构建 C++ 库
cd ..
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)

# 运行测试
ctest --output-on-failure

# 运行示例
./examples/quickstart
```

## 项目结构

```
influxdb-lite-cpp/
├── include/
│   └── influxdb-lite/      # C++ 头文件
│       ├── database.hpp    # Database 类
│       ├── point.hpp       # Point 类
│       ├── query.hpp       # Query 构建器
│       ├── async.hpp       # 异步 API
│       ├── ffi.hpp         # FFI 类型定义
│       ├── cffi.h          # C FFI 接口
│       ├── ffi_utils.hpp   # FFI 字符串缓存管理
│       └── ...
├── src/                    # C++ 源文件
├── rust-bridge/            # Rust FFI 桥接
│   ├── src/
│   │   └── lib.rs         # Rust FFI 实现 (调用 influxdb-lite)
│   ├── influxdb-lite/      # 上游 Rust 嵌入式数据库
│   │   ├── src/
│   │   └── influxdb/      # InfluxDB Core3 依赖
│   └── Cargo.toml
├── examples/               # 示例代码
├── tests/                  # 测试代码
└── CMakeLists.txt
```

## 架构设计

本项目采用三层架构：

```
┌─────────────────────────────────────────────────────────┐
│                  C++ 客户端层                            │
│              (src/, include/)                           │
│  - 面向对象 API                                          │
│  - 类型安全封装                                          │
│  - FFI 调用                                             │
├─────────────────────────────────────────────────────────┤
│                  Rust FFI 桥接层                         │
│              (rust-bridge/src/)                         │
│  - CXX FFI 互操作                                       │
│  - 类型转换                                              │
│  - 调用上游库                                            │
├─────────────────────────────────────────────────────────┤
│                上游 Rust 嵌入式数据库                     │
│            (rust-bridge/influxdb-lite/)                 │
│  - 基于 InfluxDB Core3                                  │
│  - DataFusion SQL 查询引擎                               │
│  - 数据持久化                                            │
└─────────────────────────────────────────────────────────┘
```

**核心原则**：所有数据库功能由上游 `influxdb-lite` 实现，本项目仅做 C++ 接口封装。

## FFI 架构

### 字符串缓存管理

`ffi_utils.hpp` 实现了安全的 FFI 字符串缓存机制，解决了 C++/Rust 跨语言数据传递中的指针生命周期问题。

```cpp
namespace influxdb::lite::ffi {

// FFI 缓冲区 - 使用 shared_ptr 管理生命周期
struct FFIBuffer {
    std::vector<std::string> strings;  // 存储所有字符串数据
    std::vector<TagData> tags;         // 标签数据
    std::vector<FieldData> fields;     // 字段数据
};

// FFI 转换结果 - 包含数据和缓冲区
struct FFIResult {
    std::vector<PointData> points;     // FFI 点数据
    std::shared_ptr<FFIBuffer> buffer; // 共享缓冲区
};

class StringCache {
public:
    // 单点转换
    [[nodiscard]] PointData to_ffi_point(const Point& point);

    // 批量转换 - 返回包含缓冲区的结果
    [[nodiscard]] FFIResult to_ffi_points(std::vector<Point>& points);
};
}
```

### 缓冲区生命周期管理

```
┌─────────────────────────────────────────────────────────────┐
│                    FFI 数据传递流程                          │
├─────────────────────────────────────────────────────────────┤
│  1. C++ 端创建 FFIBuffer（shared_ptr 管理）                  │
│  2. 将所有字符串复制到缓冲区                                  │
│  3. PointData 指针指向缓冲区内的数据                          │
│  4. 通过 cxx FFI 传递给 Rust 端                              │
│  5. Rust 端克隆数据后，C++ 端可以安全释放缓冲区               │
│                                                              │
│  使用 shared_ptr 确保：                                      │
│  - 所有 PointData 释放前缓冲区保持有效                        │
│  - 批量操作中数据完整性                                      │
│  - 无手动内存管理负担                                        │
└─────────────────────────────────────────────────────────────┘
```

### FFI 数据结构

| 结构 | 用途 | 关键字段 |
|------|------|----------|
| `PointData` | 点数据 FFI 格式 | measurement, timestamp, tags, fields |
| `TagData` | 标签数据 | key, value (const char*) |
| `FieldData` | 字段数据 | key, value_tag, *value (多类型联合) |
| `FFIBuffer` | 字符串生命周期管理 | strings, tags, fields (shared_ptr) |

## 性能

| 指标 | 目标 | 实际 |
|------|------|------|
| 单点写入延迟 | < 1ms P95 | - |
| 批量写入吞吐 | 100k 点/秒 | - |
| FFI 开销 | < 10% | - |
| 100 并发写入 | 无数据丢失 | - |

## 许可证

MIT License
