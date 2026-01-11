# Implementation Plan: C++ Bindings for influxdb-lite

**Branch**: `002-cpp-detailed-spec` | **Date**: 2026-01-01 | **Spec**: [链接](spec.md)
**Input**: 功能规范来自 `specs/002-cpp-detailed-spec/spec.md`
**Feature**: SQL 查询功能 | **Date**: 2026-01-07

**说明**: 此模板由 `/speckit.plan` 命令填写。详见 `.specify/templates/commands/plan.md` 工作流程。

## Summary

本实施计划针对 influxdb-lite 的 C++ 绑定开发，目标是创建一个高性能、线程安全的嵌入式时序数据库客户端库。通过 C++20 现代特性（concepts、ranges、span）提供类型安全和易用的 API，同时通过 FFI 与底层 Rust 实现的 influxdb-lite 库进行交互。

**SQL 查询功能扩展**: 本次更新增加 SQL 查询支持，包括标签过滤、时间范围过滤、测量过滤和聚合操作。

## Technical Context

**语言/版本**: C++20（使用 concepts、ranges、span、std::expected）
**主要依赖**: influxdb-lite Rust 库（cxx FFI + cxx-async）、CMake 3.20+、Catch2（测试）
**存储**: 嵌入式文件存储（复用 Rust 实现）
**测试框架**: Catch2
**目标平台**: Linux（GCC 10+、Clang 13+）、macOS（Xcode 14+）、Windows（MSVC 2019 16.10+）
**项目类型**: C++ 库项目（单一项目）
**性能目标**: 单点写入 <1ms P95，批量写入 100k 点/秒，100 并发线程无数据丢失，查询 <100ms P95
**约束条件**: RAII 内存管理、线程安全、静态分析通过、FFI 开销 < 10%
**规模/范围**: 基础功能 + SQL 查询功能

## Constitution Check

*GATE: 必须在 Phase 0 研究之前通过。Phase 1 设计后重新检查。*

| 原则 | 检查项 | 状态 | 说明 |
|------|--------|------|------|
| I. Library-First Design | 库组件自包含、可独立测试 | ✅ 通过 | 所有功能封装在单一库中 |
| II. Modern C++ Standards | C++20 + RAII + 无 raw new/delete | ✅ 通过 | 规范明确要求 |
| III. Test-First Development | 测试先行 + 80% 覆盖率 | ✅ 通过 | 规范要求所有 API 测试覆盖 |
| IV. API Stability Commitment | 语义化版本 + 弃用策略 | ✅ 通过 | 兼容性约束已定义 |
| V. Performance by Default | 性能约束已定义 | ✅ 通过 | 延迟、吞吐量要求明确 |
| VI. Chinese-First Communication | 中文文档和消息 | ✅ 通过 | 用户界面文本使用中文 |
| VII. No Modification of Upstream | 不修改 influxdb-lite 源码 | ✅ 通过 | 仅通过 FFI 引用和编译 |

## Project Structure

### Documentation (this feature)

```text
specs/002-cpp-detailed-spec/
├── plan.md              # 此文件（/speckit.plan 命令输出）
├── research.md          # Phase 0 输出
├── data-model.md        # Phase 1 输出
├── quickstart.md        # Phase 1 输出
├── contracts/           # Phase 1 输出
│   └── api-contract.md
└── tasks.md             # Phase 2 输出（/speckit.tasks 命令 - 非此命令生成）
```

### Source Code (repository root)

```text
include/
├── influxdb-lite/
│   ├── point.hpp        # 数据点类
│   ├── database.hpp     # 数据库实例类
│   ├── query.hpp        # 查询构建器
│   ├── result.hpp       # 查询结果类
│   ├── error.hpp        # 错误类型定义
│   ├── config.hpp       # 配置选项
│   └── async.hpp        # 异步 API（AsyncDatabase）
├── influxdb-lite.hpp    # 主头文件
└── version.hpp          # 版本信息

src/
├── point.cpp            # 数据点实现
├── database.cpp         # 数据库实例实现
├── query.cpp            # 查询构建器实现
├── error.cpp            # 错误处理实现
└── CMakeLists.txt       # 构建配置

tests/
├── unit/
│   ├── point.tests.cpp
│   ├── database.tests.cpp
│   ├── query.tests.cpp
│   ├── error.tests.cpp
│   └── retention.tests.cpp
├── integration/
│   └── full_workflow.tests.cpp
└── CMakeLists.txt

examples/
└── quickstart.cpp       # 快速开始示例

CMakeLists.txt           # 根目录构建配置
```

**结构决策**: 采用单一 C++ 库项目结构，所有公开 API 位于 `include/influxdb-lite/` 目录下，实现位于 `src/` 目录，测试位于 `tests/` 目录。示例代码位于 `examples/` 目录。

## Complexity Tracking

> **仅在 Constitution Check 有违规时填写**

| 违规项 | 为何需要 | 被拒绝的更简单替代方案 |
|--------|----------|------------------------|
| 无 | 无 Constitution 违规 | - |

## Phase 0: Research

### 需要研究的问题

1. **Rust-C++ FFI 最佳实践**: cxx + cxx-async 配置、类型映射、Future 桥接
2. **C++20 concepts 设计模式**: 类型约束、模板元编程、概念特化
3. **跨平台 CMake 最佳实践**: 静态/动态链接、编译器检测、安装配置
4. **C++ 错误处理策略**: std::expected vs异常 vs 错误码对比

### 研究输出

详见 `research.md`

**FFI 方案已确定**: 使用 cxx + cxx-async
- 类型安全 FFI，自动代码生成
- 支持 Rust Future ↔ C++20 协程桥接
- 预期 FFI 开销 < 10%

## Phase 1: Design & Contracts

### 生成的文档

| 文档 | 路径 | 描述 |
|------|------|------|
| research.md | `specs/002-cpp-detailed-spec/research.md` | 技术调研结果 |
| data-model.md | `specs/002-cpp-detailed-spec/data-model.md` | 数据模型设计 |
| api-contract.md | `specs/002-cpp-detailed-spec/contracts/api-contract.md` | API 契约 |
| quickstart.md | `specs/002-cpp-detailed-spec/quickstart.md` | 快速开始指南 |
| CLAUDE.md | `CLAUDE.md` | Agent 上下文更新 |

### Constitution Check（设计后复检）

| 原则 | 检查项 | 状态 | 说明 |
|------|--------|------|------|
| I. Library-First Design | 库组件自包含、可独立测试 | ✅ 通过 | 结构符合库设计 |
| II. Modern C++ Standards | C++20 + RAII + 无 raw new/delete | ✅ 通过 | 设计使用 smart_ptr, expected |
| III. Test-First Development | 测试先行 + 80% 覆盖率 | ✅ 通过 | 测试框架已确定（Catch2） |
| IV. API Stability Commitment | 语义化版本 + 弃用策略 | ✅ 通过 | API 契约已定义 |
| V. Performance by Default | 性能约束已定义 | ✅ 通过 | 性能目标明确 |
| VI. Chinese-First Communication | 中文文档和消息 | ✅ 通过 | quickstart.md 使用中文 |
| VII. No Modification of Upstream | 不修改 influxdb-lite 源码 | ✅ 通过 | 仅通过 FFI 引用和编译 |

## SQL 查询功能设计

### 查询规范结构

```cpp
// 查询规范 (C++ -> Rust)
struct QuerySpec {
    std::optional<std::string> measurement;      // 测量名称过滤
    std::vector<TagFilter> tag_filters;          // 标签过滤条件
    std::optional<TimeRange> time_range;         // 时间范围过滤
    size_t limit;                                 // 结果数量限制
    size_t offset;                                // 结果偏移量
    AggregateOp aggregate;                        // 聚合操作
};

// 标签过滤条件
struct TagFilter {
    std::string key;
    std::string value;
    FilterOp op;  // Equal, NotEqual, RegexMatch, etc.
};

// 时间范围
struct TimeRange {
    std::optional<int64_t> start;  // 起始时间戳（毫秒）
    std::optional<int64_t> end;    // 结束时间戳（毫秒）
};
```

### Rust 端查询接口

```rust
// CXX FFI 查询接口
#[cxx::bridge]
mod ffi {
    struct QuerySpec {
        measurement: Option<String>,
        tag_filters: Vec<TagFilter>,
        time_range_start: Option<i64>,
        time_range_end: Option<i64>,
        limit: usize,
        offset: usize,
        aggregate: u32,  // AggregateOp as u32
    }

    struct TagFilter {
        key: String,
        value: String,
        op: u32,  // FilterOp as u32
    }

    extern "Rust" {
        type DatabaseBridge;
        unsafe fn ffi_database_query(handle: *mut DatabaseBridge, spec: &QuerySpec) -> Vec<PointData>;
    }
}

// C 兼容查询 API
#[no_mangle]
pub extern "C" fn influxdb_lite_database_query(
    handle: *mut DatabaseBridge,
    measurement: *const c_char,
    tag_filters: *const CTagFilter,
    tag_filters_len: usize,
    time_range_start: i64,
    time_range_end: i64,
    limit: usize,
    offset: usize,
    aggregate: u32,
) -> *mut QueryResult {
    // 返回查询结果指针
}
```

### 查询执行流程

```
C++ Query::execute()
    ↓
    构建 QuerySpec
    ↓
    调用 Rust FFI (ffi_database_query)
    ↓
    Rust: MemoryDatabase::query(spec)
        ↓
        1. 过滤测量名称
        ↓
        2. 过滤标签 (支持 =, !=, regex)
        ↓
        3. 过滤时间范围
        ↓
        4. 应用聚合 (count/mean/sum/min/max)
        ↓
        5. 分页 (limit/offset)
    ↓
    返回 Vec<PointData>
    ↓
    C++: 转换为 std::vector<Point>
```

### 聚合操作实现

| 聚合函数 | 输出字段 | 说明 |
|---------|---------|------|
| count | count | 返回匹配点的数量 |
| mean | mean_<field> | 计算数值字段平均值 |
| sum | sum_<field> | 计算数值字段总和 |
| min | min_<field> | 找到数值字段最小值 |
| max | max_<field> | 找到数值字段最大值 |

### 性能考虑

- 标签过滤使用 HashMap 索引加速
- 时间范围查询支持二分查找
- 聚合操作在内存中顺序遍历计算
- 大结果集使用流式返回（未来优化）

## Phase 2: 下一步

使用 `/speckit.tasks` 命令生成任务清单，开始实现。

```
/speckit.tasks
```
