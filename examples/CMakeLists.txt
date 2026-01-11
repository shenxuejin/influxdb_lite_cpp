# 示例可执行文件
add_executable(quickstart quickstart.cpp)
target_link_libraries(quickstart PRIVATE influxdb-lite)
target_include_directories(quickstart PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../include)

# 添加到安装
install(TARGETS quickstart
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
