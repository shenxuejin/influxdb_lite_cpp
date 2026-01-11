#include "influxdb-lite/point.hpp"
#include <chrono>

namespace influxdb::lite {

Point Point::measurement(std::string_view name) noexcept {
    return Point(std::string(name));
}

Point Point::from_fields(std::string_view name,
                         std::initializer_list<std::pair<std::string_view, FieldValue>> fields) {
    Point point((std::string(name)));  // Extra parentheses to avoid vexing parse
    for (const auto& [key, value] : fields) {
        point.add_field(key, value);
    }
    return point;
}

Point& Point::add_tag(std::string_view key, std::string_view value) & {
    tags_.push_back({std::string(key), std::string(value)});
    return *this;
}

Point&& Point::add_tag(std::string_view key, std::string_view value) && {
    tags_.push_back({std::string(key), std::string(value)});
    return std::move(*this);
}

Point& Point::add_field(std::string_view key, FieldValue value) & {
    fields_.push_back({std::string(key), std::move(value)});
    return *this;
}

Point&& Point::add_field(std::string_view key, FieldValue value) && {
    fields_.push_back({std::string(key), std::move(value)});
    return std::move(*this);
}

Point& Point::set_timestamp(int64_t timestamp_ms) & {
    timestamp_ = timestamp_ms;
    return *this;
}

Point&& Point::set_timestamp(int64_t timestamp_ms) && {
    timestamp_ = timestamp_ms;
    return std::move(*this);
}

std::string_view Point::measurement() const noexcept {
    return measurement_;
}

const std::vector<Tag>& Point::tags() const noexcept {
    return tags_;
}

const std::vector<Field>& Point::fields() const noexcept {
    return fields_;
}

int64_t Point::timestamp() const noexcept {
    return timestamp_;
}

} // namespace influxdb::lite
