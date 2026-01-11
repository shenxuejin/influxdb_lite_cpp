#include <iostream>
#include "influxdb-lite/cffi.h"
#include "influxdb-lite/ffi_utils.hpp"

int main() {
    // 打开数据库
    auto* handle = influxdb_lite_database_open("/tmp/test_query.db");
    if (!handle) {
        std::cout << "Failed to open database" << std::endl;
        return 1;
    }
    std::cout << "Database opened" << std::endl;

    // 写入一个点
    std::string meas = "temperature";
    std::vector<influxdb_lite_tag_data_t> tags = {{"room", "living_room"}};
    std::vector<influxdb_lite_field_data_t> fields = {{"value", 0, 0, 0, 23.5, "", false}};

    int result = influxdb_lite_database_write(handle, meas.c_str(), 1000, tags.data(), tags.size(), fields.data(), fields.size());
    std::cout << "Write result: " << result << std::endl;

    // 查询
    std::cout << "Starting query..." << std::endl;
    auto* c_result = influxdb_lite_database_query_c(
        handle, meas.c_str(), nullptr, 0, 0, 0, false, false, 0, 0, 0);

    std::cout << "Query result pointer: " << (void*)c_result << std::endl;

    if (!c_result) {
        std::cout << "Query returned null" << std::endl;
        influxdb_lite_database_close(handle);
        influxdb_lite_database_free(handle);
        return 1;
    }

    size_t count = influxdb_lite_c_query_result_size(c_result);
    std::cout << "Result count: " << count << std::endl;

    if (count > 0) {
        auto* point = influxdb_lite_c_query_result_get(c_result, 0);
        std::cout << "Point pointer: " << (void*)point << std::endl;
        if (point) {
            std::cout << "=== Raw C data ===" << std::endl;
            std::cout << "measurement ptr: " << (void*)point->measurement << std::endl;
            std::cout << "measurement: " << (point->measurement ? point->measurement : "NULL") << std::endl;
            std::cout << "timestamp: " << point->timestamp << std::endl;
            std::cout << "tags ptr: " << (void*)point->tags << std::endl;
            std::cout << "tags_count: " << point->tags_count << std::endl;
            std::cout << "fields ptr: " << (void*)point->fields << std::endl;
            std::cout << "fields_count: " << point->fields_count << std::endl;

            if (point->tags_count > 0 && point->tags) {
                std::cout << "=== Tags ===" << std::endl;
                for (size_t i = 0; i < point->tags_count; ++i) {
                    auto& tag = point->tags[i];
                    std::cout << "tag[" << i << "] key_ptr: " << (void*)tag.key << std::endl;
                    std::cout << "tag[" << i << "] value_ptr: " << (void*)tag.value << std::endl;
                    std::cout << "tag[" << i << "]: " << (tag.key ? tag.key : "NULL") << "=" << (tag.value ? tag.value : "NULL") << std::endl;
                }
            }

            if (point->fields_count > 0 && point->fields) {
                std::cout << "=== Fields ===" << std::endl;
                for (size_t i = 0; i < point->fields_count; ++i) {
                    auto& field = point->fields[i];
                    std::cout << "field[" << i << "] key_ptr: " << (void*)field.key << std::endl;
                    std::cout << "field[" << i << "]: " << (field.key ? field.key : "NULL") << std::endl;
                }
            }
        }
    }

    influxdb_lite_c_query_result_free(c_result);
    influxdb_lite_database_close(handle);
    influxdb_lite_database_free(handle);

    std::cout << "Test completed" << std::endl;
    return 0;
}
