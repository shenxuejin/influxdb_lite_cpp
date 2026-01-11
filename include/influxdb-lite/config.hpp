#ifndef INFLUXDB_LITE_CONFIG_HPP
#define INFLUXDB_LITE_CONFIG_HPP

#include <chrono>
#include <optional>
#include <cstddef>

namespace influxdb::lite {

/// 数据保留策略配置
struct RetentionPolicy {
    std::chrono::milliseconds duration{};  // 数据保留时长
    bool enabled = false;
};

/// 数据库配置
struct Config {
    /// 数据保留策略
    std::optional<RetentionPolicy> retention;

    /// 最大缓冲区大小（用于批量写入）
    std::size_t max_buffer_size = 10000;

    /// 刷新间隔
    std::chrono::milliseconds flush_interval = std::chrono::seconds(1);

    /// 压缩启用
    bool enable_compression = true;

    /// 静态工厂方法
    static Config default_config() { return Config{}; }
};

} // namespace influxdb::lite

#endif // INFLUXDB_LITE_CONFIG_HPP
