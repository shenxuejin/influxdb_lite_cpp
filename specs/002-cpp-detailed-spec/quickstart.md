# 快速开始：C++ Bindings

本指南帮助您在 10 分钟内开始使用 influxdb-lite C++ 库。

## 前置要求

| 组件 | 版本要求 |
|------|----------|
| C++ 编译器 | GCC 10+ / Clang 13+ / MSVC 2019 16.10+ |
| CMake | 3.20+ |
| influxdb-lite Rust 库 | 0.1.0+ |

## 安装依赖

### Linux (Debian/Ubuntu)

```bash
sudo apt-get install build-essential cmake libinfluxdb-lite-dev
```

### macOS (Homebrew)

```bash
brew install cmake influxdb-lite
```

### 从源码构建 influxdb-lite

```bash
cd ../influxdb_lite
cargo build --release
export INFLUXDB_LITE_LIB_DIR=$(pwd)/target/release
```

## CMake 集成

### 方式一：使用 FetchContent（推荐）

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)

include(FetchContent)
FetchContent_Declare(
    influxdb-lite-cpp
    GIT_REPOSITORY https://github.com/your-org/influxdb-lite-cpp.git
    GIT_TAG v1.0.0
)
FetchContent_MakeAvailable(influxdb-lite-cpp)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE influxdb-lite::influxdb-lite)
```

### 方式二：使用 find_package

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)

find_package(influxdb-lite REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE influxdb-lite::influxdb-lite)
```

## 第一个程序

创建 `main.cpp`：

```cpp
#include <influxdb-lite.hpp>
#include <iostream>

int main() {
    // 1. 创建或打开数据库
    auto db = influxdb::lite::Database::open("./metrics.db");

    if (!db) {
        std::cerr << "无法打开数据库: " << db.error().message() << std::endl;
        return 1;
    }

    // 2. 创建数据点
    auto point = influxdb::lite::Point::measurement("temperature")
        .add_tag("room", "living_room")
        .add_field("value", 23.5)
        .set_timestamp(1704067200000);  // 2024-01-01 00:00:00 UTC

    // 3. 写入数据点
    auto result = std::move(*db).write(std::move(point));
    if (!result) {
        std::cerr << "写入失败: " << result.error().message() << std::endl;
        return 1;
    }

    std::cout << "数据点写入成功!" << std::endl;

    return 0;
}
```

编译并运行：

```bash
mkdir build && cd build
cmake ..
make
./my_app
```

## 批量写入

```cpp
std::vector<influxdb::lite::Point> points;

for (int i = 0; i < 1000; ++i) {
    points.push_back(
        influxdb::lite::Point::measurement("sensor_data")
            .add_tag("sensor_id", "s" + std::to_string(i))
            .add_field("temperature", 20.0 + (i % 10))
            .set_timestamp(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()
                ).count() + i * 1000
            )
    );
}

// 批量写入
auto result = std::move(*db).write_batch(std::move(points));
```

## 查询数据

```cpp
// 查询最近 24 小时的温度数据
auto result = std::move(*db)
    .query()
    .on_measurement("temperature")
    .where("room", "living_room")
    .time_range(std::chrono::hours(-24))
    .limit(100)
    .execute();

if (result) {
    std::cout << "查询到 " << result->size() << " 个数据点" << std::endl;

    for (const auto& point : *result) {
        std::cout << "时间戳: " << point.timestamp() << std::endl;
        // 访问字段值...
    }
} else {
    std::cerr << "查询失败: " << result.error().message() << std::endl;
}
```

## 错误处理

### 方式一：检查返回值

```cpp
auto db = influxdb::lite::Database::open("./test.db");
if (!db) {
    // 处理错误
    return;
}
```

### 方式二：链式处理

```cpp
std::move(*db)
    .query()
    .on_measurement("test")
    .execute()
    .and_then([](auto result) {
        // 处理结果
        return expected<void, Error>(std::in_place);
    });
```

## 配置选项

```cpp
influxdb::lite::Config config;
config.path = "./custom_path.db";
config.synchronous = false;           // 异步写入
config.max_buffer_size = 50000;       // 缓冲区大小
// config.retention = std::chrono::hours(72);  // 72 小时保留策略

auto db = influxdb::lite::Database::open(std::move(config));
```

## 下一步

- 查看 [API 契约](contracts/api-contract.md) 了解更多 API 细节
- 查看 [数据模型](data-model.md) 了解实体设计
- 运行示例代码：`examples/quickstart.cpp`

## 常见问题

### Q: 编译报错 "C++20 required"

确保使用支持 C++20 的编译器：
- GCC 10+
- Clang 13+
- MSVC 2019 16.10+

### Q: 如何确保线程安全？

所有公开 API 都是线程安全的，无需额外同步。但注意：
- 同一个 Database 实例的写操作会自动串行化
- 读取操作可以并发执行

### Q: 如何清理旧数据？

```cpp
// 设置保留策略
influxdb::lite::Config config;
config.retention = std::chrono::hours(24 * 7);  // 7 天

auto db = influxdb::lite::Database::open(config);
```

### Q: 性能优化建议

1. 使用批量写入替代单点写入
2. 启用异步写入模式
3. 根据数据量调整缓冲区大小
4. 使用合适的时间戳精度
