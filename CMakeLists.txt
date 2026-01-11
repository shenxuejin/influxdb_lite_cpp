cmake_minimum_required(VERSION 3.20)
project(influxdb-lite-cpp VERSION 1.0.0 LANGUAGES CXX)

# ===============================================
# C++20 标准要求
# ===============================================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ===============================================
# 编译器要求检查
# ===============================================
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ===============================================
# 构建选项
# ===============================================
option(BUILD_SHARED_LIBS "Build shared libraries" OFF)
option(INFLUXDB_LITE_BUILD_TESTS "Build tests" ON)
option(INFLUXDB_LITE_BUILD_BENCHMARKS "Build benchmark tests" OFF)
option(INFLUXDB_LITE_ENABLE_COVERAGE "Enable code coverage" OFF)

# ===============================================
# 代码覆盖率配置
# ===============================================
if(INFLUXDB_LITE_ENABLE_COVERAGE)
    include(CheckCXXCompilerFlag)

    # GCC/Clang 覆盖率编译选项
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(--coverage -fprofile-arcs -ftest-coverage)
        add_link_options(--coverage -fprofile-arcs -ftest-coverage)

        # 查找 gcov/lcov
        find_program(GCOV_EXECUTABLE gcov REQUIRED)
        find_program(LCOV_EXECUTABLE lcov OPTIONAL)
        find_program(GENHTML_EXECUTABLE genhtml OPTIONAL)

        message(STATUS "Code coverage: enabled")
        message(STATUS "  GCOV: ${GCOV_EXECUTABLE}")
        if(LCOV_EXECUTABLE)
            message(STATUS "  LCOV: ${LCOV_EXECUTABLE}")
        endif()
    else()
        message(WARNING "Code coverage is only supported with GCC or Clang")
    endif()
endif()

# ===============================================
# Rust FFI 库路径配置
# ===============================================
set(RUST_BRIDGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/rust-bridge")
set(RUST_BRIDGE_TARGET_DIR "${RUST_BRIDGE_DIR}/target")

# ===============================================
# cxx FFI 依赖配置
# ===============================================
include(FetchContent)

# 获取 cxx crate（用于 cxx.h 头文件和 FFI 支持）
FetchContent_Declare(cxx
    GIT_REPOSITORY https://github.com/dtolnay/cxx.git
    GIT_TAG 1.0.128
)
FetchContent_MakeAvailable(cxx)

# ===============================================
# 输出配置信息
# ===============================================
message(STATUS "==============================================")
message(STATUS "influxdb-lite-cpp ${PROJECT_VERSION} configured")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Build Tests: ${INFLUXDB_LITE_BUILD_TESTS}")
message(STATUS "  Shared Libraries: ${BUILD_SHARED_LIBS}")
message(STATUS "==============================================")

# ===============================================
# 包含子目录
# ===============================================
add_subdirectory(src)
if(INFLUXDB_LITE_BUILD_TESTS)
    add_subdirectory(tests)
endif()
add_subdirectory(examples)

# ===============================================
# 安装配置
# ===============================================
include(GNUInstallDirs)

# 安装主库
install(TARGETS influxdb-lite
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# 安装 C++ 头文件
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/influxdb-lite
    FILES_MATCHING PATTERN "*.hpp")

# 安装 C FFI 头文件
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/influxdb-lite
    FILES_MATCHING PATTERN "*.h")

# 安装 pkg-config 文件（可选）
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/influxdb-lite.pc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/influxdb-lite.pc"
    @ONLY
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/influxdb-lite.pc"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)

# 安装 CMake 配置文件
include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/influxdb-lite-config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/influxdb-lite-config.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/influxdb-lite
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/influxdb-lite-config-version.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/influxdb-lite-config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/influxdb-lite-config-version.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/influxdb-lite
)

# 打印安装路径信息
message(STATUS "Installation directories:")
message(STATUS "  Library:  ${CMAKE_INSTALL_LIBDIR}")
message(STATUS "  Include:  ${CMAKE_INSTALL_INCLUDEDIR}")
message(STATUS "  Bin:      ${CMAKE_INSTALL_BINDIR}")
