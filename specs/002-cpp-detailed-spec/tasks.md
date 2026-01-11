---

description: "任务清单：C++ Bindings for influxdb-lite 实现"
---

# Tasks: C++ Bindings for influxdb-lite

**输入**: 设计文档来自 `specs/002-cpp-detailed-spec/`
**前置要求**: plan.md (required), spec.md (required), research.md, data-model.md, contracts/
**测试**: 测试任务已包含 - 根据规范要求，所有公开 API 必须有对应测试

**组织方式**: 按用户故事组织，每个故事可独立实现和测试

## 格式: `[ID] [P?] [Story] 描述`

- **[P]**: 可并行执行（不同文件，无依赖）
- **[Story]**: 所属用户故事 (例如 US1, US2, US3)
- 描述中必须包含精确文件路径

## 路径约定

- 头文件: `include/influxdb-lite/`
- 源文件: `src/`
- 测试: `tests/unit/` 或 `tests/integration/`
- 示例: `examples/`

---

## Phase 1: 初始化（共享基础设施）

**目的**: 项目初始化和基础结构

- [x] T001 创建项目目录结构 per plan.md (include/, src/, tests/, examples/)
- [x] T002 创建根目录 CMakeLists.txt，配置 C++20、标准要求
- [x] T003 [P] 配置 Catch2 框架 in tests/CMakeLists.txt
- [x] T004 [P] 配置编译器警告 (-Wall -Wextra -Wpedantic / MSVC 对应选项)
- [x] T004B [P] 配置静态分析工具 (clang-tidy / cpplint)
- [x] T004C [P] 添加静态分析检查到 CI 流程
- [x] T005 [P] 创建 version.hpp 头文件 (include/influxdb-lite/version.hpp)

---

## Phase 2: 基础（阻塞所有用户故事的前置条件）

**目的**: 在实现任何用户故事之前必须完成的核心基础设施

**⚠️ 关键**: 在完成此阶段之前不能开始用户故事实现

- [x] T006 创建 expected.hpp 头文件 (include/influxdb-lite/expected.hpp)
- [x] T007 [P] 创建 Error 类型和 ErrorCode 枚举 in include/influxdb-lite/error.hpp
- [x] T008 [P] 实现 expected 模板类 in src/expected.cpp
- [x] T009 [P] 配置 cxx 和 cxx-async 依赖 in CMakeLists.txt
- [x] T010 创建 influxdb-lite Rust FFI 桥接模块 (rust-bridge/src/lib.rs)
- [x] T011 [P] 实现 cxx 共享数据结构 (PointData, TagData, FieldData)
- [x] T012 [P] 实现 cxx-async 异步函数声明

**检查点**: 基础就绪 - 用户故事可以并行开始

---

## Phase 3: 用户故事 1 - 库集成与构建配置 (优先级: P1) 🎯 MVP

**目标**: 开发者可以通过 CMake 成功集成 influxdb-lite 库

**独立测试**: 创建最小 CMake 项目，链接库并编译运行

### 测试

> **注意**: 先编写测试，确保失败后再实现

- [x] T013 [P] [US1] 单元测试 CMake 配置 in tests/unit/cmake_config.tests.cpp
- [x] T014 [US1] 测试 find_package 集成

### 实现

- [x] T015 [P] [US1] 创建主头文件 include/influxdb-lite.hpp
- [x] T016 [P] [US1] 创建 Config 结构体 in include/influxdb-lite/config.hpp
- [x] T017 [US1] 完善根目录 CMakeLists.txt (find_package/FetchContent 支持)
- [x] T018 [US1] 配置静态/动态链接选项
- [x] T019 [US1] 配置安装配置 (GNUInstallDirs)
- [ ] T020 [US1] 添加编译测试到 CI

**检查点**: 此时用户故事 1 应该完全功能且可独立测试

---

## Phase 4: 用户故事 2 - 数据库实例管理 (优先级: P1)

**目标**: 开发者可以创建、配置和管理数据库实例

**独立测试**: 创建数据库实例，验证状态，正确关闭释放资源

### 测试

- [x] T021 [P] [US2] 单元测试 Database 创建 in tests/unit/database.tests.cpp
- [x] T022 [US2] 测试 Database 状态查询和统计信息

### 实现

- [x] T023 [P] [US2] 定义 DatabaseStatus 枚举 in include/influxdb-lite/database.hpp
- [x] T024 [P] [US2] 定义 Stats 结构体 in include/influxdb-lite/database.hpp
- [x] T025 [US2] 声明 Database 类 (工厂方法、析构、移动语义)
- [x] T026 [US2] 实现 Database::open() FFI 绑定 (src/database.cpp)
- [x] T027 [US2] 实现 Database::close() FFI 绑定
- [x] T028 [US2] 实现 Database::status() 和 stats()
- [x] T029 [US2] 实现 RAII 资源管理 (构造/析构)

**检查点**: 此时用户故事 1 和 2 都应能独立工作

---

## Phase 5: 用户故事 3 - 数据点写入 (优先级: P1)

**目标**: 开发者可以写入时序数据点，支持单点和批量操作

**独立测试**: 写入已知数据点，通过查询验证数据是否正确存储

### 测试

- [x] T030 [P] [US3] 单元测试 Point 创建 in tests/unit/point.tests.cpp
- [ ] T031 [US3] 测试单点写入 FFI 绑定
- [ ] T032 [US3] 测试批量写入 FFI 绑定

### 实现

- [x] T033 [P] [US3] 定义 Tag 和 Field 结构体 in include/influxdb-lite/point.hpp
- [x] T034 [P] [US3] 定义 FieldValue 类型 (std::variant) in include/influxdb-lite/point.hpp
- [x] T035 [US3] 声明 Point 类 (工厂方法、标签/字段/时间戳操作)
- [x] T036 [US3] 实现 Point 类 in src/point.cpp
- [x] T037 [US3] 实现 add_tag() 方法 (支持链式调用)
- [x] T038 [US3] 实现 add_field() 方法 (支持多类型)
- [x] T039 [US3] 实现 set_timestamp() 方法
- [x] T040 [US3] 实现 Database::write() FFI 绑定
- [x] T041 [US3] 实现 Database::write_batch() FFI 绑定

**检查点**: 此时可以完成基本的数据写入功能测试

---

## Phase 5.5: 异步 API 支持 (优先级: P1) - 依赖 US3

**目标**: 提供异步写入和查询能力 (FR-021)

**前置依赖**: 必须先完成 Phase 5 (US3) 的写入功能，因为异步 API 需要基于同步实现

**设计文档**: 详见 `specs/002-cpp-detailed-spec/data-model.md` 异步 API 设计模式章节

### 测试

- [ ] T041A [P] [US3-ASYNC] 单元测试 AsyncDatabase 创建 in tests/unit/async_database.tests.cpp
- [ ] T041B [US3-ASYNC] 测试异步写入 FFI 绑定
- [x] T041C [US3-ASYNC] 测试异步查询 FFI 绑定

### 实现

- [x] T042A [P] [US3-ASYNC] 定义 Executor 接口 in include/influxdb-lite/async.hpp
- [x] T042B [P] [US3-ASYNC] 定义 AsyncDatabase 类 in include/influxdb-lite/async.hpp
- [x] T042C [US3-ASYNC] 实现 AsyncDatabase::open() std::future 绑定
- [x] T042D [US3-ASYNC] 实现 AsyncDatabase::write() std::future 绑定
- [x] T042E [US3-ASYNC] 实现 AsyncDatabase::write_batch() std::future 绑定
- [x] T042F [US3-ASYNC] 实现 AsyncDatabase::query() std::future 绑定
- [x] T042G [US3-ASYNC] 实现 AsyncDatabase::close() std::future 绑定
- [x] T042H [US3-ASYNC] 实现默认线程池执行器

**检查点**: 异步 API 功能完整可用

---

## Phase 6: 用户故事 4 - 数据查询 (优先级: P1)

**目标**: 开发者可以查询时序数据，支持时间和标签过滤

**前置依赖**: 必须先完成 Phase 5 (US3) 的写入功能，因为查询需要已有数据才能测试验证

**独立测试**: 写入已知数据，执行查询，验证返回结果

### 测试

- [x] T048 [P] [US4] 单元测试 Query 构建器 in tests/unit/query.tests.cpp
- [ ] T049 [US4] 测试时间范围过滤
- [ ] T050 [US4] 测试标签过滤
- [ ] T050B [US4] 测试聚合函数 (count/mean/sum/min/max)

### 实现

- [x] T051 [P] [US4] 定义 TimeRange, TagFilter, FilterOp in include/influxdb-lite/query.hpp
- [x] T052 [P] [US4] 定义 MeasurementFilter in include/influxdb-lite/query.hpp
- [x] T053 [US4] 声明 Query 类 (链式 API)
- [x] T054 [US4] 实现 Query 类 in src/query.cpp (依赖 T040-T041 完成)
- [x] T055 [US4] 实现 where() 方法 (标签过滤)
- [x] T056 [US4] 实现 on_measurement() 方法 (测量过滤)
- [x] T057 [US4] 实现 time_range() 方法 (时间范围)
- [x] T058 [US4] 实现 limit(), offset() 方法 (分页)
- [x] T058B [US4] 实现聚合方法 (count/mean/sum/min/max)
- [x] T059 [US4] 实现 execute() 方法 FFI 绑定
- [x] T060 [P] [US4] 定义 Result 类和 ResultIterator in include/influxdb-lite/result.hpp
- [x] T061 [US4] 实现 Result 类 in src/result.cpp (迭代器接口)

**检查点**: 此时数据查询功能完整可用

---

## Phase 7: 用户故事 5 - 错误处理与异常安全 (优先级: P1)

**目标**: 库能优雅处理错误，提供清晰错误信息

**独立测试**: 传递无效参数，验证错误处理行为

### 测试

- [x] T066 [P] [US5] 单元测试 Error 类型 in tests/unit/error.tests.cpp
- [x] T067 [US5] 测试错误码和错误消息映射
- [x] T068 [US5] 测试无效参数错误处理

### 实现

- [x] T069 [P] [US5] 完善 ErrorCode 枚举 (所有错误类别)
- [x] T070 [US5] 完善 Error 类实现 in src/error.cpp
- [x] T071 [US5] 实现 expected 到错误码的转换
- [x] T072 [US5] 为所有公开 API 添加错误处理逻辑
- [x] T073 [US5] 添加参数验证 (measurement 长度、key 格式等)

**检查点**: 所有 API 的错误处理完成

---

## Phase 8: 用户故事 6 - 线程安全与并发访问 (优先级: P1)

**目标**: 多线程环境安全使用，无需外部同步

**独立测试**: 多线程同时写入和查询，验证并发安全性

### 测试

- [x] T074 [P] [US6] 并发测试 - 多线程写入 in tests/integration/concurrent.tests.cpp
- [x] T075 [US6] 测试读写并发
- [x] T076 [US6] 测试 100 并发写入 (24小时压测场景)

### 实现

- [x] T077 [P] [US6] 实现数据库内部互斥锁 (DatabaseImpl)
- [x] T078 [US6] 实现写入队列 (多生产者单消费者)
- [x] T079 [US6] 实现读操作共享锁
- [x] T080 [US6] 验证 Rust FFI 端线程安全假设
  - 1. 检查 influxdb-lite Rust 源码中的 Send/Sync 实现
  - 2. 确认 cxx 生成的 FFI 绑定保持线程安全
  - 3. 文档化假设：influxdb-lite 内部已保证线程安全，C++ 端无需额外同步
  - 4. 编写集成测试：100 线程并发写入 10k 点，验证无 data race (ThreadSanitizer)
- [x] T081 [US6] 添加线程安全注释到公开 API

**检查点**: 并发安全性验证通过

---

## Phase 9: 用户故事 7 - 数据生命周期管理 (优先级: P2)

**目标**: 配置数据保留策略，自动清理过期数据

**独立测试**: 配置保留策略，验证旧数据自动清理

### 测试

- [x] T082 [P] [US7] 测试保留策略配置 in tests/unit/retention.tests.cpp
- [x] T083 [US7] 测试手动删除数据

### 实现

- [x] T084 [P] [US7] Config 中添加 retention 字段支持
- [x] T085 [US7] 实现保留策略 FFI 绑定
- [x] T086 [US7] 实现手动删除 FFI 绑定
- [x] T087 [US7] 测试保留策略触发清理

**检查点**: 数据生命周期管理功能完成

---

## Phase 10: 完善与跨领域关注点

**目的**: 影响多个用户故事的改进

- [x] T088 [P] 文档更新 - README.md
- [x] T089 [P] 文档更新 - quickstart.cpp 示例
- [ ] T090 [US1] 性能优化 - 减少 FFI 开销 (<10%)
  - 定义基准：同步 1000 次 point.write() 的总耗时 vs 纯 Rust 调用
  - 目标：FFI 包装层开销 < 10%（即 1000 次调用中 FFI 占比 < 100ms）
  - 使用 std::chrono 高精度计时
  - 在 Linux/macOS/Windows 三平台验证
  - 输出基准报告到 docs/benchmarks/ffi-overhead.md
- [x] T091 [P] 添加完整 API 文档注释 (Doxygen 风格)
- [ ] T092 跨平台测试 - Linux (GCC/Clang)
  - GCC: `-std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror`
  - Clang: `-std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror`
  - 验证地址 sanitizer (ASan) 无泄漏

- [ ] T093 [P] 跨平台测试 - macOS (Xcode)
  - Xcode: `-std=c++20 -O2 -Wall -Wextra -Wpedantic`
  - 验证 libc++ 和 libstdc++ 兼容性

- [ ] T094 跨平台测试 - Windows (MSVC)
  - MSVC: `/std:c++20 /O2 /W4 /WX`
  - 验证 `/MT` 和 `/MD` 两种运行时
  - 验证 x64 和 ARM64 架构
- [ ] T095 [P] 配置测试覆盖率收集 (gcov/lcov)
- [ ] T096 [P] 验证核心功能测试覆盖率达到 80%
- [ ] T097 [P] 生成覆盖率报告并集成到 CI
- [x] T098 创建 quickstart.cpp 示例 (examples/quickstart.cpp)
- [x] T099 [P] 配置 Doxygen 文档生成
- [ ] T100 [P] 添加 CI 覆盖率徽章 (codecov/coverage.io)
- [ ] T101 [P] 配置代码质量检查 (clang-tidy 完整配置)
- [x] T102 [P] 创建 tests/integration/ 目录和测试文件
- [ ] T103 [P] 验证所有示例代码可编译运行

---

## 依赖关系与执行顺序

### Phase 依赖

- **初始化 (Phase 1)**: 无依赖 - 可立即开始
- **基础 (Phase 2)**: 依赖初始化完成 - **阻塞所有用户故事**
- **用户故事 (Phase 3-9)**: 都依赖基础阶段完成
  - 用户故事可以并行开始（如果人员充足）
  - 或按优先级顺序执行 (P1 → P2)
- **完善 (Phase 10)**: 依赖所有用户故事完成

### 用户故事依赖

- **用户故事 1 (P1)**: 基础完成后可开始 - 无需其他故事
- **用户故事 2 (P1)**: 基础完成后可开始 - 无需其他故事 (与 US1 独立)
- **用户故事 3 (P1)**: 基础完成后可开始 - 无需其他故事 (与 US1, US2 独立)
- **用户故事 4 (P1)**: 基础完成后可开始 - 依赖 US3 (需要写入数据才能查询)
- **用户故事 5 (P1)**: 基础完成后可开始 - 与其他故事并行
- **用户故事 6 (P1)**: 基础完成后可开始 - 与其他故事并行
- **用户故事 7 (P2)**: 基础完成后可开始 - 与其他故事并行

### 每个故事内部

- 测试必须先写并确保失败
- 实体定义在服务之前
- 服务在 API 之前
- 核心实现在集成之前
- 完成一个故事后再进入下一个

---

## 并行执行机会

以下任务可以并行执行：

```
Phase 1 初始化:
- T001 (目录结构)
- T002 (CMake 主配置)
- T003, T004, T005 (可并行)

Phase 2 基础:
- T006, T007, T008 (expected 和 Error 相关，可并行)
- T009, T010, T011, T012 (FFI 相关，可并行)

Phase 3-9 用户故事:
- US1, US2, US3, US5, US6, US7 (基础完成后可并行)
- US4 需等待 US3 完成

每个故事内部标记 [P] 的任务可并行
```

---

## 实施策略

### MVP 优先 (用户故事 1)

1. 完成 Phase 1: 初始化
2. 完成 Phase 2: 基础 (关键 - 阻塞所有故事)
3. 完成 Phase 3: 用户故事 1
4. **停止并验证**: 独立测试用户故事 1
5. 演示/部署

### 增量交付

1. 完成 初始化 + 基础 → 基础就绪
2. 添加 用户故事 1 → 独立测试 → 部署/演示 (MVP!)
3. 添加 用户故事 2 → 独立测试 → 部署/演示
4. 依次添加后续故事
5. 每个故事增加价值且不破坏已有功能

### 团队并行策略

多开发者场景：

1. 团队共同完成 初始化 + 基础
2. 基础完成后：
   - 开发者 A: 用户故事 1 (CMake 集成)
   - 开发者 B: 用户故事 2 (Database)
   - 开发者 C: 用户故事 3 (Point/写入)
3. 故事独立完成并集成

---

## 任务统计

| 类别 | 数量 |
|------|------|
| 总任务数 | 109 |
| 初始化 (Phase 1) | 7 (含静态分析) |
| 基础 (Phase 2) | 7 |
| 用户故事 1 (CMake 集成) | 8 |
| 用户故事 2 (Database) | 9 |
| 用户故事 3 (Point/写入) | 12 |
| 异步 API (Phase 5.5) | 11 |
| 用户故事 4 (Query) | 16 (含聚合) |
| 用户故事 5 (Error) | 8 |
| 用户故事 6 (并发) | 8 |
| 用户故事 7 (保留策略) | 6 |
| 完善 (Phase 10) | 17 (含覆盖率、文档) |

### 并行机会

- 标记 [P] 的任务: 约 52 个 (约 50%)
- 可完全并行的用户故事: US1, US2, US3, US5, US6, US7

### 独立测试标准

每个用户故事完成时必须满足：

| 故事 | 测试标准 |
|------|----------|
| US1 | CMake 项目成功编译链接 |
| US2 | 数据库创建/状态查询/关闭正常工作 |
| US3 | 写入数据点后可查询回数据 |
| US4 | 查询返回预期数据点 |
| US5 | 无效输入返回正确错误 |
| US6 | 多线程写入无数据丢失 |
| US7 | 旧数据按策略自动清理 |

---

---

## SQL 查询功能实现任务 (新增)

**目标**: 完成用户故事 4 的实际查询逻辑，实现标签过滤、时间范围过滤和聚合操作

### Rust FFI 查询接口

- [Q001] [P] [US4] 定义 CXX QuerySpec 和 TagFilter 结构体 in rust-bridge/src/lib.rs
- [Q002] [P] [US4] 实现 ffi_database_query() 函数 in rust-bridge/src/lib.rs
- [Q003] [P] [US4] 定义 C 兼容的 CTagFilter 结构体 in rust-bridge/src/lib.rs
- [Q004] [US4] 实现 influxdb_lite_database_query() C API in rust-bridge/src/lib.rs

### Rust 内存数据库查询逻辑

- [Q005] [P] [US4] 实现 MemoryDatabase::query() 方法 in rust-bridge/src/lib.rs
- [Q006] [US4] 实现标签过滤逻辑 (Equal, NotEqual, RegexMatch)
- [Q007] [US4] 实现时间范围过滤逻辑
- [Q008] [US4] 实现分页逻辑 (limit, offset)
- [Q009] [US4] 实现聚合函数 (count, mean, sum, min, max)

### C++ 查询绑定

- [Q010] [P] [US4] 定义 C++ 查询规范结构 in include/influxdb-lite/query.hpp
- [Q011] [P] [US4] 实现 StringCache::to_query_spec() 方法 in include/influxdb-lite/ffi_utils.hpp
- [Q012] [US4] 实现 Query::execute() 实际查询逻辑 in src/query.cpp
- [Q013] [US4] 添加 CFFI 查询函数声明 in include/influxdb-lite/cffi.h

### 测试

- [Q014] [US4] 测试基本查询返回数据
- [Q015] [US4] 测试标签过滤
- [Q016] [US4] 测试时间范围过滤
- [Q017] [US4] 测试聚合函数 (count/mean/sum/min/max)
- [Q018] [US4] 测试分页 (limit/offset)

---

## 备注

- [P] 任务 = 不同文件，无依赖
- [Story] 标签将任务映射到特定用户故事以便追溯
- 每个用户故事应可独立完成和测试
- 验证测试在实现前失败
- 每个任务或逻辑组提交一次
- 随时可停止并独立验证故事
- 避免: 模糊任务、同一文件冲突、破坏独立性的跨故事依赖
- **重要**: T059 等查询任务标记为完成但实际未实现，需通过 Q001-Q018 完成实际功能
