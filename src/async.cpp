#include "influxdb-lite/async.hpp"
#include "influxdb-lite/ffi_utils.hpp"
#include "influxdb-lite/ffi.hpp"
#include "influxdb-lite/cffi.h"
#include <iostream>
#include <string>
#include <vector>

namespace influxdb::lite::async {

// ============ 线程池执行器 ============

ThreadPoolExecutor::~ThreadPoolExecutor() {
    request_stop();
}

ThreadPoolExecutor::ThreadPoolExecutor(size_t threads) {
    if (threads == 0) {
        threads = std::thread::hardware_concurrency();
        if (threads == 0) {
            threads = 1;
        }
    }

    workers_.reserve(threads);
    for (size_t i = 0; i < threads; ++i) {
        try {
            workers_.emplace_back(std::thread([this] { worker_loop(); }));
        } catch (const std::exception& e) {
            std::cerr << "Failed to create worker thread " << i << ": " << e.what() << std::endl;
            workers_.clear();
            throw;
        }
    }
}

void ThreadPoolExecutor::request_stop() {
    running_.store(false, std::memory_order_relaxed);
    condition_.notify_all();
}

void ThreadPoolExecutor::worker_loop() {
    while (running_.load(std::memory_order_relaxed)) {
        std::function<void()> task;
        {
            std::unique_lock lock(queue_mutex_);
            condition_.wait(lock, [&] {
                return !running_.load(std::memory_order_relaxed) || !tasks_.empty();
            });

            if (!running_.load(std::memory_order_relaxed) && tasks_.empty()) {
                return;
            }

            if (tasks_.empty()) {
                continue;
            }

            task = std::move(tasks_.front());
            tasks_.pop();
        }

        if (task) {
            task();
        }
    }
}

void ThreadPoolExecutor::schedule(std::function<void()> task) {
    if (!task) {
        return;
    }

    {
        std::unique_lock lock(queue_mutex_);
        tasks_.push(std::move(task));
    }
    condition_.notify_one();
}

// ============ 默认执行器 ============

[[nodiscard]] std::unique_ptr<Executor> default_executor() {
    return std::make_unique<ThreadPoolExecutor>();
}

// ============ AsyncDatabase 实现 ============

AsyncDatabase::AsyncDatabase(AsyncDatabase&&) noexcept = default;
AsyncDatabase& AsyncDatabase::operator=(AsyncDatabase&&) noexcept = default;

AsyncDatabase::~AsyncDatabase() {
    if (handle_ != nullptr) {
        influxdb_lite_database_close(handle_);
        influxdb_lite_database_free(handle_);
        handle_ = nullptr;
    }
}

AsyncDatabase AsyncDatabase::make_from_handle(ffi::DatabaseHandle handle) {
    AsyncDatabase db;
    db.handle_ = handle;
    db.status_ = DatabaseStatus::Open;
    return db;
}

AsyncDatabase AsyncDatabase::open(std::filesystem::path path, Config config) {
    auto handle = influxdb_lite_database_open(path.c_str());
    return make_from_handle(handle);
}

AsyncDatabase AsyncDatabase::open(std::string_view uri, Config config) {
    return open(std::filesystem::path(std::string(uri)), config);
}

bool AsyncDatabase::is_valid() const noexcept {
    return handle_ != nullptr && status_ == DatabaseStatus::Open;
}

std::future<bool> AsyncDatabase::write(Point point) {
    return schedule_async([this, point = std::move(point)]() mutable -> bool {
        if (!is_valid()) {
            return false;
        }

        static thread_local ffi::StringCache cache;
        std::string measurement(point.measurement());
        std::vector<influxdb_lite_tag_data_t> tags;
        std::vector<influxdb_lite_field_data_t> fields;

        cache.to_c_args(point, tags, fields);

        auto result = influxdb_lite_database_write(
            handle_,
            measurement.c_str(),
            point.timestamp(),
            tags.data(),
            tags.size(),
            fields.data(),
            fields.size()
        );
        return result == 0;
    });
}

std::future<bool> AsyncDatabase::write_batch(std::vector<Point> points) {
    return schedule_async([this, points = std::move(points)]() mutable -> bool {
        if (!is_valid()) {
            return false;
        }

        if (points.empty()) {
            return true;
        }

        static thread_local ffi::StringCache cache;
        cache.prepare(points.size(), 8, 16);

        for (const auto& point : points) {
            std::string measurement(point.measurement());
            std::vector<influxdb_lite_tag_data_t> tags;
            std::vector<influxdb_lite_field_data_t> fields;

            cache.to_c_args(point, tags, fields);

            auto result = influxdb_lite_database_write(
                handle_,
                measurement.c_str(),
                point.timestamp(),
                tags.data(),
                tags.size(),
                fields.data(),
                fields.size()
            );

            if (result != 0) {
                return false;
            }
        }

        return true;
    });
}

std::future<bool> AsyncDatabase::close() {
    return schedule_async([this]() -> bool {
        if (!is_valid()) {
            return true;
        }

        auto result = influxdb_lite_database_close(handle_);
        if (result == 0) {
            influxdb_lite_database_free(handle_);
            handle_ = nullptr;
            status_ = DatabaseStatus::Closed;
            return true;
        }
        return false;
    });
}

std::future<Result<std::vector<Point>>> AsyncDatabase::query() {
    return schedule_async_result<std::vector<Point>>([this]() -> Result<std::vector<Point>> {
        if (!is_valid()) {
            return make_unexpected<std::vector<Point>, Error>(Error{ErrorCode::DatabaseClosed, "Database is not valid"});
        }

        // 查询功能暂未实现
        return make_expected<std::vector<Point>, Error>(std::vector<Point>{});
    });
}

DatabaseStatus AsyncDatabase::status() const noexcept {
    return status_;
}

Stats AsyncDatabase::stats() const noexcept {
    if (!is_valid()) {
        return Stats{};
    }
    auto ffi_stats = influxdb_lite_database_stats(handle_);
    return Stats{
        .points_count = ffi_stats.points_count,
        .storage_bytes = ffi_stats.storage_bytes
    };
}

} // namespace influxdb::lite::async
