#ifndef INFLUXDB_LITE_VERSION_HPP
#define INFLUXDB_LITE_VERSION_HPP

#include <cstdint>

namespace influxdb::lite {

/// 项目版本信息
struct Version {
    static constexpr uint32_t MAJOR = 1;
    static constexpr uint32_t MINOR = 0;
    static constexpr uint32_t PATCH = 0;
    static constexpr const char* STRING = "1.0.0";

    /// 获取版本号（格式：MAJOR.MINOR.PATCH）
    [[nodiscard]]
    static constexpr uint32_t number() noexcept {
        return (MAJOR << 16) | (MINOR << 8) | PATCH;
    }

    /// 检查版本兼容性
    [[nodiscard]]
    static constexpr bool compatible(uint32_t major, [[maybe_unused]] uint32_t minor) noexcept {
        return MAJOR == major;
    }
};

} // namespace influxdb::lite

#endif // INFLUXDB_LITE_VERSION_HPP
