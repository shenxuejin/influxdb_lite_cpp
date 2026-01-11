# influxdb-lite-cpp API 参考文档

## 概述

`influxdb-lite-cpp` 是一个嵌入式时序数据库的 C++ 绑定库，基于 Rust 实现的 `influxdb-lite` 内核。

## 快速开始

### 依赖要求

- C++20 兼容编译器 (GCC 11+, Clang 14+, MSVC 2022)
- CMake 3.20+
- Rust 1.70+
- Python 3.12 (用于 Core3 查询引擎)

### 构建

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## 核心类

### Point - 数据点

```cpp
#include <influxdb-lite/point.hpp>

using namespace influxdb::lite;

// 创建测量
auto point = Point::measurement("temperature")
    .add_tag("room", "living_room")     // 添加标签
    .add_field("value", 23.5)            // 添加字段
    .add_field("humidity", 65)           // 多字段
    .set_timestamp(1704067200000);       // 设置时间戳（毫秒）

// 字段类型支持
point.add_field("temp", 23.5);           // double
point.add_field("count", 42);            // int64_t
point.add_field("enabled", true);        // bool
point.add_field("name", "sensor1");      // std::string
```

### Database - 数据库操作

```cpp
#include <influxdb-lite/database.hpp>

// 打开数据库
auto db = Database::open("/path/to/database");

// 单点写入
auto point = Point::measurement("temperature")
    .add_field("value", 23.5);
db->write(point);

// 批量写入
std::vector<Point> points;
points.push_back(Point::measurement("sensor1").add_field("value", 1));
points.push_back(Point::measurement("sensor2").add_field("value", 2));
db->write_batch(std::move(points));

// 关闭数据库
db->close();
```

### Query - 查询构建器

```cpp
// 创建查询
auto query = db->query()
    .on_measurement("temperature")           // 测量名称
    .where("room", "living_room")            // 标签过滤
    .where_not("status", "offline")          // 不等于过滤
    .where_regex("host", "server-.*")        // 正则匹配
    .limit(100)                              // 结果限制
    .offset(0)                               // 结果偏移
    .count();                                // 聚合操作

// 执行查询
auto result = query.execute();
if (result) {
    for (const auto& point : *result) {
        // 处理数据点
    }
}

// 时间范围
db->query()
    .on_measurement("temperature")
    .time_range(24h)                         // 最近24小时
    .time_range(7d, 1d)                     // 7天前到1天前
    .since(30min)                           // 最近30分钟
    .execute();
```

### SQL 查询

本库支持原生 SQL 查询，通过 DataFusion 执行：

```cpp
#include <influxdb-lite/database.hpp>

auto db = Database::open("test.db");

// 基本 SQL 查询
auto result = db->query_sql("SELECT * FROM temperature WHERE room = 'living_room'");
if (result) {
    for (const auto& point : *result) {
        // 处理数据点
    }
}

// SQL 聚合查询
auto count_result = db->query_sql_aggregate("SELECT COUNT(*) FROM temperature");
auto avg_result = db->query_sql_aggregate("SELECT AVG(value) FROM temperature WHERE room = 'living_room'");
```

#### 支持的 SQL 语法

| 语法 | 示例 |
|------|------|
| 基本查询 | `SELECT * FROM measurement` |
| 条件过滤 | `SELECT * FROM cpu WHERE host = 'server-0'` |
| 多条件 | `SELECT * FROM cpu WHERE host = 'server-0' AND usage > 70` |
| 聚合 | `SELECT COUNT(*), AVG(usage) FROM cpu` |
| 分组 | `SELECT host, AVG(usage) FROM cpu GROUP BY host` |

## 数据类型

### Point

时序数据的基本单元，包含：
- **measurement**: 测量名称（类似表名）
- **tags**: 标签（索引，用于过滤）
- **fields**: 字段（数据值）
- **timestamp**: 时间戳（毫秒）

### Database

嵌入式数据库实例，提供：
- 数据读写
- 查询操作
- 数据管理（删除/清理）

### Query

查询构建器，支持：
- 标签过滤（等于/不等于/正则）
- 测量名称过滤（前缀匹配）
- 时间范围过滤
- 分页
- 聚合操作

### Result<T>

结果包装类型，支持：
- 隐式转换为 bool（检查成功/失败）
- 访问错误信息
- 获取值

## 完整示例

```cpp
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>
#include <iostream>

using namespace influxdb::lite;

int main() {
    // 打开数据库
    auto db = Database::open("test.db");
    if (!db) {
        std::cerr << "Failed to open database" << std::endl;
        return 1;
    }

    // 写入数据
    auto point = Point::measurement("temperature")
        .add_tag("room", "living_room")
        .add_field("value", 23.5)
        .set_timestamp(1704067200000);
    db->write(point);

    // 查询数据
    auto result = db->query()
        .on_measurement("temperature")
        .where("room", "living_room")
        .limit(10)
        .execute();

    if (result) {
        for (const auto& p : *result) {
            std::cout << "Measurement: " << p.measurement() << std::endl;
        }
    }

    // 清理
    db->close();
    return 0;
}
```

## 编译链接

```cmake
# CMakeLists.txt
find_package(influxdb-lite REQUIRED)
target_link_libraries(your_app PRIVATE influxdb-lite::influxdb-lite)
```

## 性能提示

1. **批量写入**: 使用 `write_batch()` 替代多次 `write()`
2. **缓存查询**: 避免频繁执行相同查询
3. **限制结果**: 使用 `limit()` 避免内存溢出
4. **时间分区**: 按时间范围查询更高效

## 常见问题

### Q: 支持远程 InfluxDB 服务器吗？
A: 不支持。`influxdb-lite-cpp` 是嵌入式数据库，数据存储在本地文件系统。

### Q: 如何处理错误？
A: 使用 `Result<T>` 类型：
```cpp
auto result = db->write(point);
if (!result) {
    std::cerr << "Error: " << result.error().message() << std::endl;
}
```

### Q: 如何优化写入性能？
A: 使用批量写入：
```cpp
std::vector<Point> batch;
// 添加 1000+ 个点
db->write_batch(std::move(batch));
```
