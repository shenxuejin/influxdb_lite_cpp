# 源文件列表
set(SOURCES
    expected.cpp
    error.cpp
    point.cpp
    database.cpp
    query.cpp
    async.cpp
)

# 头文件列表
set(HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/version.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/expected.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/error.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/point.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/database.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/query.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/result.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/config.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/async.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite/ffi.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/influxdb-lite.hpp
)

# 查找 Rust FFI 构建产物
set(RUST_BRIDGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../rust-bridge")
set(RUST_FFI_LIB_DIR "${RUST_BRIDGE_DIR}/target/release")

# 查找库文件
set(RUST_FFI_STATIC_LIB "${RUST_FFI_LIB_DIR}/libinfluxdb_lite_ffi.a")
set(RUST_FFI_SHARED_LIB "${RUST_FFI_LIB_DIR}/libinfluxdb_lite_ffi.dylib")

# 查找 cxx 生成的头文件 (cxxbridge)
file(GLOB RUST_FFI_CXX_HEADERS "${RUST_FFI_LIB_DIR}/build/influxdb-lite-ffi-*/out/cxxbridge/include/*.h")

# 创建库
add_library(influxdb-lite ${SOURCES} ${HEADERS})

# 链接 cxx 库 (cxx target 来自 FetchContent)
if(TARGET cxx)
    target_link_libraries(influxdb-lite PRIVATE cxx)
    # 获取 cxx 头文件路径
    get_target_property(CXX_INCLUDE_DIRS cxx INTERFACE_INCLUDE_DIRECTORIES)
    if(CXX_INCLUDE_DIRS)
        target_include_directories(influxdb-lite PRIVATE ${CXX_INCLUDE_DIRS})
        message(STATUS "cxx include dirs: ${CXX_INCLUDE_DIRS}")
    endif()
else()
    message(WARNING "cxx target not found - FFI functionality may be limited")
endif()

# 链接 Rust FFI 库
if(EXISTS "${RUST_FFI_STATIC_LIB}")
    message(STATUS "Found Rust FFI static library: ${RUST_FFI_STATIC_LIB}")
    target_link_libraries(influxdb-lite PRIVATE "${RUST_FFI_STATIC_LIB}")

    # macOS 系统框架 (Rust 静态库依赖)
    if(APPLE)
        find_library(SECURITY_LIBRARY Security)
        if(SECURITY_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${SECURITY_LIBRARY}")
        endif()
        find_library(CORE_FOUNDATION_LIBRARY CoreFoundation)
        if(CORE_FOUNDATION_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${CORE_FOUNDATION_LIBRARY}")
        endif()
        find_library(SYSTEM_CONFIGURATION_LIBRARY SystemConfiguration)
        if(SYSTEM_CONFIGURATION_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${SYSTEM_CONFIGURATION_LIBRARY}")
        endif()
        find_library(OBJ_C_LIBRARY objc)
        if(OBJ_C_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${OBJ_C_LIBRARY}")
        endif()
        find_library(IOKIT_LIBRARY IOKit)
        if(IOKIT_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${IOKIT_LIBRARY}")
        endif()

        # Python 3.12 库 (Rust pyo3 依赖)
        find_library(PYTHON_LIBRARY NAMES python3.12 PATHS /usr/local/lib /usr/lib)
        if(PYTHON_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${PYTHON_LIBRARY}")
        endif()

        # bz2 库
        find_library(BZ2_LIBRARY bz2)
        if(BZ2_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${BZ2_LIBRARY}")
        endif()
    endif()
elseif(EXISTS "${RUST_FFI_SHARED_LIB}")
    message(STATUS "Found Rust FFI shared library: ${RUST_FFI_SHARED_LIB}")
    target_link_libraries(influxdb-lite PRIVATE "${RUST_FFI_SHARED_LIB}")

    # macOS 系统框架 (Rust 静态库依赖)
    if(APPLE)
        find_library(SECURITY_LIBRARY Security)
        if(SECURITY_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${SECURITY_LIBRARY}")
        endif()
        find_library(CORE_FOUNDATION_LIBRARY CoreFoundation)
        if(CORE_FOUNDATION_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${CORE_FOUNDATION_LIBRARY}")
        endif()
        find_library(SYSTEM_CONFIGURATION_LIBRARY SystemConfiguration)
        if(SYSTEM_CONFIGURATION_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${SYSTEM_CONFIGURATION_LIBRARY}")
        endif()
        find_library(OBJ_C_LIBRARY objc)
        if(OBJ_C_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${OBJ_C_LIBRARY}")
        endif()
        find_library(IOKIT_LIBRARY IOKit)
        if(IOKIT_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${IOKIT_LIBRARY}")
        endif()

        # Python 3.12 库 (Rust pyo3 依赖)
        find_library(PYTHON_LIBRARY NAMES python3.12 PATHS /usr/local/lib /usr/lib)
        if(PYTHON_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${PYTHON_LIBRARY}")
        endif()

        # bz2 库
        find_library(BZ2_LIBRARY bz2)
        if(BZ2_LIBRARY)
            target_link_libraries(influxdb-lite PRIVATE "${BZ2_LIBRARY}")
        endif()
    endif()
else()
    message(WARNING "Rust FFI library not found. Run 'cargo build --release' in rust-bridge/")
endif()

# 添加 cxx 生成的头文件路径 (来自 Rust 构建)
if(RUST_FFI_CXX_HEADERS)
    message(STATUS "Found cxx-generated headers: ${RUST_FFI_CXX_HEADERS}")
    target_include_directories(influxdb-lite PRIVATE ${RUST_FFI_CXX_HEADERS})
endif()

# 包含路径
target_include_directories(influxdb-lite
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# 别名目标（用于 FetchContent）
add_library(influxdb-lite::cpp ALIAS influxdb-lite)

# 导出目标（用于安装）
include(GNUInstallDirs)
install(TARGETS influxdb-lite
    EXPORT influxdb-lite-targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# 导出目标文件
install(EXPORT influxdb-lite-targets
    FILE influxdb-lite-targets.cmake
    NAMESPACE influxdb-lite::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/influxdb-lite
)
