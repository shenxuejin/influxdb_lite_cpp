#ifndef INFLUXDB_LITE_RESULT_HPP
#define INFLUXDB_LITE_RESULT_HPP

#include "influxdb-lite/point.hpp"
#include <vector>
#include <cstddef>
#include <iterator>

namespace influxdb::lite {

/// 结果状态
enum class ResultStatus : uint32_t {
    Valid = 0,
    Exhausted,
    Error
};

/// 查询结果迭代器
class ResultIterator {
public:
    using iterator_category = std::random_access_iterator_tag;
    using value_type = const Point;
    using difference_type = std::ptrdiff_t;
    using pointer = const Point*;
    using reference = const Point&;

    ResultIterator() = default;
    ResultIterator(const std::vector<Point>* data, size_t index)
        : data_(data), index_(index) {}

    reference operator*() const { return (*data_)[index_]; }
    pointer operator->() const { return &(*data_)[index_]; }

    ResultIterator& operator++() { ++index_; return *this; }
    ResultIterator operator++(int) { auto tmp = *this; ++index_; return tmp; }
    ResultIterator& operator--() { --index_; return *this; }
    ResultIterator operator--(int) { auto tmp = *this; --index_; return tmp; }

    ResultIterator& operator+=(difference_type n) { index_ += n; return *this; }
    ResultIterator& operator-=(difference_type n) { index_ -= n; return *this; }

    [[nodiscard]] reference operator[](difference_type n) const { return (*data_)[index_ + n]; }

    [[nodiscard]] difference_type operator-(const ResultIterator& other) const {
        return static_cast<difference_type>(index_) - static_cast<difference_type>(other.index_);
    }

    [[nodiscard]] ResultIterator operator+(difference_type n) const { return {data_, index_ + n}; }
    [[nodiscard]] ResultIterator operator-(difference_type n) const { return {data_, index_ - n}; }

    [[nodiscard]] bool operator==(const ResultIterator& other) const { return index_ == other.index_; }
    [[nodiscard]] bool operator!=(const ResultIterator& other) const { return index_ != other.index_; }
    [[nodiscard]] bool operator<(const ResultIterator& other) const { return index_ < other.index_; }
    [[nodiscard]] bool operator>(const ResultIterator& other) const { return index_ > other.index_; }
    [[nodiscard]] bool operator<=(const ResultIterator& other) const { return index_ <= other.index_; }
    [[nodiscard]] bool operator>=(const ResultIterator& other) const { return index_ >= other.index_; }

private:
    const std::vector<Point>* data_ = nullptr;
    size_t index_ = 0;
};

/// 查询结果类
class QueryResult {
public:
    using iterator = ResultIterator;
    using const_iterator = ResultIterator;

    QueryResult() : status_(ResultStatus::Valid) {}
    explicit QueryResult(std::vector<Point> data) : data_(std::move(data)), status_(ResultStatus::Valid) {}

    // 迭代器
    [[nodiscard]] iterator begin() noexcept { return iterator(&data_, 0); }
    [[nodiscard]] iterator end() noexcept { return iterator(&data_, data_.size()); }
    [[nodiscard]] const_iterator begin() const noexcept { return const_iterator(&data_, 0); }
    [[nodiscard]] const_iterator end() const noexcept { return const_iterator(&data_, data_.size()); }

    // 属性
    [[nodiscard]] bool empty() const noexcept { return data_.empty(); }
    [[nodiscard]] size_t size() const noexcept { return data_.size(); }

    // 元素访问
    [[nodiscard]] const Point& operator[](size_t idx) const { return data_[idx]; }
    [[nodiscard]] const Point& at(size_t idx) const { return data_.at(idx); }

    // 范围访问
    [[nodiscard]] std::vector<Point>::const_iterator cbegin() const noexcept { return data_.cbegin(); }
    [[nodiscard]] std::vector<Point>::const_iterator cend() const noexcept { return data_.cend(); }

    // 状态
    [[nodiscard]] ResultStatus status() const noexcept { return status_; }

    void set_status(ResultStatus status) noexcept { status_ = status; }

private:
    std::vector<Point> data_;
    ResultStatus status_ = ResultStatus::Valid;
};

} // namespace influxdb::lite

#endif // INFLUXDB_LITE_RESULT_HPP
