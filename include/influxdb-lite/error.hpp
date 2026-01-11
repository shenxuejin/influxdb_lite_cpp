#ifndef INFLUXDB_LITE_ERROR_HPP
#define INFLUXDB_LITE_ERROR_HPP

#include "influxdb-lite/expected.hpp"
#include <string_view>
#include <string>
#include <format>  // C++20 std::format

namespace influxdb::lite {

/// 错误码枚举
enum class ErrorCode : uint32_t {
    Ok = 0,
    InvalidArgument,       // 无效参数
    DatabaseClosed,        // 数据库已关闭
    DatabaseNotFound,      // 数据库不存在
    DatabaseAlreadyExists, // 数据库已存在
    IoError,               // IO 错误
    CorruptedData,         // 数据损坏
    Timeout,               // 操作超时
    Cancelled,             // 操作取消
    ResourceExhausted,     // 资源耗尽
    ConcurrentModification,// 并发修改冲突
    SerializationError,    // 序列化错误
    DeserializationError,  // 反序列化错误
    NetworkError,          // 网络错误（不适用嵌入式）
    Unknown = 0xFFFFFFFF   // 未知错误
};

/// 错误类
class Error {
public:
    Error() : code_(ErrorCode::Ok), message_("ok") {}

    Error(ErrorCode code, std::string_view message)
        : code_(code), message_(message) {}

    // 工厂方法
    static Error ok() { return Error(); }
    static Error invalid_argument(std::string_view message) {
        return Error(ErrorCode::InvalidArgument, message);
    }
    static Error database_closed() {
        return Error(ErrorCode::DatabaseClosed, "database is closed");
    }
    static Error database_not_found(std::string_view path) {
        // P1 Fix: 使用 std::format 替代字符串拼接
        return Error(ErrorCode::DatabaseNotFound,
            std::format("database not found: {}", path));
    }
    static Error io_error(std::string_view message) {
        return Error(ErrorCode::IoError, message);
    }
    static Error corrupted_data(std::string_view message) {
        return Error(ErrorCode::CorruptedData, message);
    }
    static Error resource_exhausted(std::string_view message) {
        return Error(ErrorCode::ResourceExhausted, message);
    }
    static Error concurrent_modification(std::string_view message) {
        return Error(ErrorCode::ConcurrentModification, message);
    }
    static Error timeout(std::string_view message) {
        return Error(ErrorCode::Timeout, message);
    }
    static Error cancelled(std::string_view message) {
        return Error(ErrorCode::Cancelled, message);
    }
    static Error serialization_error(std::string_view message) {
        return Error(ErrorCode::SerializationError, message);
    }
    static Error deserialization_error(std::string_view message) {
        return Error(ErrorCode::DeserializationError, message);
    }
    static Error database_already_exists(std::string_view path) {
        // P1 Fix: 使用 std::format 替代字符串拼接
        return Error(ErrorCode::DatabaseAlreadyExists,
            std::format("database already exists: {}", path));
    }

    // 访问器
    [[nodiscard]] ErrorCode code() const noexcept { return code_; }
    [[nodiscard]] std::string_view message() const noexcept { return message_; }

    // 状态
    [[nodiscard]] bool is_ok() const noexcept { return code_ == ErrorCode::Ok; }
    explicit operator bool() const noexcept { return !is_ok(); }

    // 转换
    [[nodiscard]] std::string to_string() const {
        return std::string(message_);
    }

private:
    ErrorCode code_;
    std::string message_;
};

/// 简化的 expected 类型别名
template<typename T>
using Result = expected<T, Error>;

} // namespace influxdb::lite

#endif // INFLUXDB_LITE_ERROR_HPP
