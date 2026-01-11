# influxdb_lite_cpp Development Guidelines

Auto-generated from all feature plans. Last updated: 2026-01-08

## Active Technologies

- (002-cpp-detailed-spec): C++ InfluxDB 客户端库 + Rust FFI 桥接

## Project Structure

```text
influxdb_lite_cpp/
├── src/              # C++ 源文件
├── include/          # C++ 头文件
├── rust-bridge/      # Rust FFI 桥接层
├── tests/            # 测试文件
├── examples/         # 示例代码
├── specs/            # 功能规格文档
├── docs/             # 文档
├── cmake/            # CMake 配置模板
└── Testing/          # 测试配置
```

## Commands

### 构建
```bash
# 配置 (Debug)
cmake -B build -DCMAKE_BUILD_TYPE=Debug

# 配置 (Release)
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 构建
cmake --build build

# 构建并安装
cmake --install build --prefix /usr/local
```

### 测试
```bash
# 运行所有测试
cmake --build build --target test

# 运行特定测试
ctest --test-dir build -V
```

### 清理
```bash
rm -rf build/
```

### 代码覆盖率
```bash
cmake -B build -DINFLUXDB_LITE_ENABLE_COVERAGE=ON
cmake --build build
cmake --build build --target test
```

### 文档生成
```bash
doxygen Doxyfile
```

## Code Style

### C++ (src/, include/)
- **标准**: C++20
- **风格**: 遵循 Google C++ Style Guide
- **命名**: PascalCase (类/结构体), snake_case (函数/变量)
- **格式化**: 使用 `.clang-format`
- **静态分析**: 使用 `.clang-tidy`

### Rust (rust-bridge/)
- **标准**: Rust 2021 Edition
- **命名**: snake_case (函数/变量), PascalCase (结构体/枚举)
- **FFI**: 使用 `cxx` crate 进行 C++ 互操作

### 提交规范
- feat: 新功能
- fix: Bug 修复
- docs: 文档更新
- refactor: 重构
- test: 测试相关
- chore: 构建/工具

## Development Workflow

1. **规格先行**: 在 `specs/` 下创建功能规格
2. **实现 Rust 桥接**: 在 `rust-bridge/` 实现 FFI 接口
   - 使用上游 `influxdb-lite` crate 的功能
   - 通过 FFI 暴露必要的 C 接口
3. **实现 C++ 封装**: 在 `src/` 实现 C++ API
   - 调用 FFI 函数实现功能
   - 提供面向对象的 C++ 接口
4. **添加测试**: 在 `tests/` 编写单元测试
5. **更新文档**: 更新 `docs/` 和 `README.md`

## FFI 架构说明

本项目采用分层架构：
- **C++ 层** (`src/`, `include/`): 提供面向用户的 C++ API
- **Rust FFI 层** (`rust-bridge/`): 桥接到 Rust 库
- **上游 Rust 库** (`rust-bridge/influxdb-lite/`): 基于 InfluxDB Core3 的嵌入式数据库

核心原则：所有数据库功能由上游 `influxdb-lite` 实现，本项目仅做接口封装。

## Dependencies

- **C++**: CMake 3.20+, C++20 兼容编译器 (GCC 11+/Clang 14+/MSVC 2022)
- **Rust**: Cargo, Rust 1.70+
- **Python**: Python 3.12（用于 Core3 查询引擎）
- **FFI**: cxx crate (通过 CMake FetchContent 自动获取)

### Python 3.12 安装 (macOS)
```bash
brew install python@3.12
export PATH="/usr/local/opt/python@3.12/libexec/bin:$PATH"
```

## Recent Changes

- 2026-01-11: FFI 重构 - 使用真正的 influxdb-lite 上游库
  - Rust FFI 完全重构，使用 `influxdb_lite::Database` 而非内存存储
  - SQL 查询现在通过 Rust DataFusion 执行，支持完整 SQL 语法
  - 移除了 C++ 端的 SQL 解析代码（约 200 行）
  - 添加了 `influxdb_lite_database_query_sql()` FFI 函数
  - 需要 Python 3.12 环境（用于 Core3 查询引擎）
- 2026-01-11: SQL 查询功能实现
  - `query_sql()`: 原始 SQL 查询（SELECT * FROM ... WHERE ...）
  - `query_sql_aggregate()`: SQL 聚合查询（COUNT, SUM, AVG, MIN, MAX）
  - `examples/demo_write_query.cpp`: SQL 查询演示程序

## Feature Status

| 功能 | 状态 | 说明 |
|------|------|------|
| 数据写入 | ✅ 完成 | `write()`, `write_batch()` |
| 数据查询 | ✅ 完成 | `query()` + 前缀过滤 |
| 标签过滤 | ✅ 完成 | `where()`, `where_not()`, `where_regex()` |
| 时间范围 | ✅ 完成 | `time_range()`, `since()` |
| 聚合操作 | ✅ 完成 | `count()`, `mean()`, `sum()`, `min()`, `max()` |
| SQL 查询 | ✅ 完成 | `query_sql()`, `query_sql_aggregate()` |
| 数据删除 | ✅ 完成 | `delete_before()` |
| 数据清理 | ✅ 完成 | `purge()` |
| URI 远程连接 | ⚠️ 不支持 | 嵌入式数据库，仅支持本地路径 |
| 分页 | ✅ 完成 | `limit()`, `offset()` |

## SQL 查询示例

```cpp
#include <influxdb-lite/database.hpp>
#include <influxdb-lite/point.hpp>

using namespace influxdb::lite;

auto db = Database::open("/tmp/mydb");

// 写入数据
db->write(Point::measurement("cpu")
    .add_tag("host", "server-0")
    .add_field("usage", 75.5));

// 基本 SQL 查询
auto result = db->query_sql("SELECT * FROM cpu WHERE host = 'server-0'");

// 聚合查询
auto count_result = db->query_sql_aggregate("SELECT COUNT(*) FROM cpu");
auto avg_result = db->query_sql_aggregate("SELECT AVG(usage) FROM cpu WHERE host = 'server-0'");
auto sum_result = db->query_sql_aggregate("SELECT SUM(usage) FROM cpu");
auto min_result = db->query_sql_aggregate("SELECT MIN(usage) FROM cpu");
auto max_result = db->query_sql_aggregate("SELECT MAX(usage) FROM cpu");
```

<!-- MANUAL ADDITIONS START -->
<!-- MANUAL ADDITIONS END -->
