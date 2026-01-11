# 示例可执行文件
add_executable(quickstart quickstart.cpp)
target_link_libraries(quickstart PRIVATE influxdb-lite)
target_include_directories(quickstart PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../include)

# SQL 查询演示
add_executable(demo_write_query demo_write_query.cpp)
target_link_libraries(demo_write_query PRIVATE influxdb-lite)
target_include_directories(demo_write_query PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../include)

# 添加到安装
install(TARGETS quickstart demo_write_query
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
