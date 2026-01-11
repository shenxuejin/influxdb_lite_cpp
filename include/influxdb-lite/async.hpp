#ifndef INFLUXDB_LITE_ASYNC_HPP
#define INFLUXDB_LITE_ASYNC_HPP

#include "influxdb-lite/database.hpp"
#include "influxdb-lite/point.hpp"
#include "influxdb-lite/query.hpp"
#include "influxdb-lite/expected.hpp"
#include "influxdb-lite/error.hpp"
#include "influxdb-lite/ffi.hpp"
#include <future>
#include <memory>
#include <functional>
#include <thread>
#include <atomic>
#include <vector>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <type_traits>
#include <random>
#include <limits>
#include <iostream>
#include <unordered_map>
#include <queue>

namespace influxdb::lite::async {

/// RAII 线程包装器 - 确保线程自动 join
/// @note 提供类似 std::jthread 的自动 join 功能，兼容 C++17+
class ScopedThread {
public:
    explicit ScopedThread(std::thread t) : thread_(std::move(t)) {
        if (!thread_.joinable()) {
            throw std::runtime_error("ScopedThread: thread is not joinable");
        }
    }

    ~ScopedThread() {
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    // 禁用拷贝
    ScopedThread(const ScopedThread&) = delete;
    ScopedThread& operator=(const ScopedThread&) = delete;

    // 允许移动
    ScopedThread(ScopedThread&&) = default;
    ScopedThread& operator=(ScopedThread&&) = default;

    [[nodiscard]] bool joinable() const { return thread_.joinable(); }
    void detach() { thread_.detach(); }

private:
    std::thread thread_;
};

/// 执行器接口 - 用于自定义任务调度
class Executor {
public:
    virtual ~Executor() = default;

    /// 调度任务
    virtual void schedule(std::function<void()> task) = 0;

    /// 获取线程数
    [[nodiscard]] virtual size_t thread_count() const = 0;

    /// 请求所有线程停止
    virtual void request_stop() = 0;
};

/// 默认线程池执行器 - 使用 ScopedThread 确保自动 join
/// @note RAII 模式：线程在析构时自动 join，无需手动管理
class ThreadPoolExecutor : public Executor {
public:
    /// @brief 构造函数
    /// @param threads 线程数，默认使用 hardware_concurrency
    explicit ThreadPoolExecutor(size_t threads = std::thread::hardware_concurrency());
    ~ThreadPoolExecutor();

    void schedule(std::function<void()> task) override;
    [[nodiscard]] size_t thread_count() const override { return workers_.size(); }

    /// @brief 请求所有线程停止
    void request_stop() override;

private:
    /// 工作线程函数
    void worker_loop();

    std::atomic<bool> running_{true};                     ///< 运行标志（最先声明，最先销毁）
    std::vector<ScopedThread> workers_;                   ///< 工作线程池 (RAII 包装)
    std::queue<std::function<void()>> tasks_;             ///< 任务队列
    std::mutex queue_mutex_;                              ///< 队列互斥锁
    std::condition_variable condition_;                   ///< 条件变量
};

/// Work Stealing 执行器 - 支持任务窃取的线程池
/// @note 每个线程有自己的任务 deque，支持从其他线程窃取任务以实现更好的负载均衡
/// @tparam DequeType 双端队列类型，默认使用 std::deque
template<typename DequeType = std::deque<std::function<void()>>>
class WorkStealingExecutor : public Executor {
public:
    /// @brief 构造函数
    /// @param threads 线程数，默认使用 hardware_concurrency
    explicit WorkStealingExecutor(size_t threads = std::thread::hardware_concurrency());
    ~WorkStealingExecutor();

    void schedule(std::function<void()> task) override;
    [[nodiscard]] size_t thread_count() const override { return workers_.size(); }

    /// @brief 请求所有线程停止
    void request_stop() override;

private:
    /// 线程索引映射（使用 thread_id 作为键）
    [[nodiscard]] size_t get_thread_index(std::thread::id id) const;

    /// 设置当前线程的索引
    void set_thread_index(std::thread::id id, size_t index);

    /// 从本地队列获取任务（从头部）
    std::function<void()> pop_local_task(size_t thread_index);

    /// 尝试从其他队列窃取任务（从尾部）- 需要锁保护
    std::function<void()> steal_task(size_t victim_index, std::unique_lock<std::mutex>& lock);

    /// 工作线程函数
    void worker_loop(size_t thread_index);

    std::atomic<bool> running_{true};                         ///< 运行标志
    std::vector<ScopedThread> workers_;                       ///< 工作线程池
    std::vector<DequeType> task_deques_;                      ///< 每个线程的任务队列
    std::mutex queue_mutex_;                                  ///< 队列互斥锁
    std::mutex steal_mutex_;                                  ///< 窃取操作专用锁
    std::condition_variable condition_;                       ///< 条件变量

    // 随机数生成器用于窃取选择
    std::mt19937 rng_{};

    // 线程索引映射（线程安全）
    mutable std::mutex thread_index_mutex_;
    std::unordered_map<std::thread::id, size_t> thread_indices_;
};

// 类型别名
using WorkStealingThreadPool = WorkStealingExecutor<>;

// ============ WorkStealingExecutor 实现 ============

template<typename DequeType>
WorkStealingExecutor<DequeType>::WorkStealingExecutor(size_t threads)
    : running_(true)
    , workers_()
    , task_deques_()
    , queue_mutex_()
    , steal_mutex_()
    , condition_()
    , rng_(std::random_device{}() ^ std::hash<std::thread::id>{}(std::this_thread::get_id()))
    , thread_indices_() {

    if (threads == 0) {
        threads = std::thread::hardware_concurrency();
        if (threads == 0) {
            threads = 1;
        }
    }

    // 初始化每个线程的任务队列
    task_deques_.resize(threads);

    // 创建工作线程
    workers_.reserve(threads);
    for (size_t i = 0; i < threads; ++i) {
        try {
            std::thread t([this, i] { worker_loop(i); });
            // 在启动前注册线程索引
            {
                std::lock_guard lock(thread_index_mutex_);
                thread_indices_[t.get_id()] = i;
            }
            workers_.emplace_back(std::move(t));
        } catch (const std::exception& e) {
            std::cerr << "Failed to create worker thread " << i << ": " << e.what() << std::endl;
            workers_.clear();
            throw;
        }
    }
}

template<typename DequeType>
WorkStealingExecutor<DequeType>::~WorkStealingExecutor() {
    request_stop();
    // ScopedThread 析构时会自动 join 所有线程
}

template<typename DequeType>
void WorkStealingExecutor<DequeType>::request_stop() {
    running_.store(false, std::memory_order_relaxed);
    condition_.notify_all();
}

template<typename DequeType>
size_t WorkStealingExecutor<DequeType>::get_thread_index(std::thread::id id) const {
    std::lock_guard lock(thread_index_mutex_);
    auto it = thread_indices_.find(id);
    return it != thread_indices_.end() ? it->second : std::numeric_limits<size_t>::max();
}

template<typename DequeType>
void WorkStealingExecutor<DequeType>::set_thread_index(std::thread::id id, size_t index) {
    std::lock_guard lock(thread_index_mutex_);
    thread_indices_[id] = index;
}

template<typename DequeType>
std::function<void()> WorkStealingExecutor<DequeType>::pop_local_task(size_t thread_index) {
    // 从头部获取任务（LIFO 顺序，利于缓存局部性）
    if (!task_deques_[thread_index].empty()) {
        auto task = std::move(task_deques_[thread_index].front());
        task_deques_[thread_index].pop_front();
        return task;
    }
    return nullptr;
}

template<typename DequeType>
std::function<void()> WorkStealingExecutor<DequeType>::steal_task(size_t victim_index,
    std::unique_lock<std::mutex>& /*lock*/) {
    if (victim_index >= task_deques_.size()) {
        return nullptr;
    }

    // 从尾部窃取任务（FIFO 顺序，利于负载均衡）
    if (!task_deques_[victim_index].empty()) {
        auto task = std::move(task_deques_[victim_index].back());
        task_deques_[victim_index].pop_back();
        return task;
    }

    return nullptr;
}

template<typename DequeType>
void WorkStealingExecutor<DequeType>::schedule(std::function<void()> task) {
    if (!task) {
        return;
    }

    // 随机选择一个线程来提交任务
    std::uniform_int_distribution<size_t> dist(0, workers_.size() - 1);
    const size_t target_thread = dist(rng_);

    // 任务添加到目标线程队列的头部 - 使用锁保护
    {
        std::lock_guard lock(steal_mutex_);
        task_deques_[target_thread].push_front(std::move(task));
    }

    condition_.notify_one();
}

template<typename DequeType>
void WorkStealingExecutor<DequeType>::worker_loop(size_t thread_index) {
    // 获取当前线程的 thread_id
    const std::thread::id this_id = std::this_thread::get_id();
    set_thread_index(this_id, thread_index);

    while (running_.load(std::memory_order_relaxed)) {
        std::function<void()> task;

        // 1. 尝试从本地队列获取任务
        task = pop_local_task(thread_index);

        // 2. 如果本地队列为空，尝试窃取其他线程的任务
        if (!task) {
            // 随机选择要窃取的线程
            std::uniform_int_distribution<size_t> dist(0, workers_.size() - 1);

            // 尝试窃取（最多尝试一圈）
            for (size_t attempt = 0; attempt < workers_.size() && !task; ++attempt) {
                const size_t victim = dist(rng_);
                if (victim != thread_index) {
                    std::unique_lock lock(steal_mutex_);
                    task = steal_task(victim, lock);
                }
            }
        }

        // 3. 如果仍然没有任务，等待
        if (!task) {
            // P2 Fix: 提取超时常量为常量，提高可配置性
            static constexpr auto kIdleTimeout = std::chrono::milliseconds(100);
            std::unique_lock lock(queue_mutex_);
            condition_.wait_for(lock, kIdleTimeout, [&] {
                return !running_.load(std::memory_order_relaxed) ||
                       !task_deques_[thread_index].empty();
            });

            // 醒来后再次尝试获取任务
            if (!running_.load(std::memory_order_relaxed)) {
                return;
            }

            task = pop_local_task(thread_index);
        }

        // 4. 执行任务
        if (task) {
            task();
        }
    }
}

/// 异步数据库类
class AsyncDatabase {
public:
    /// 工厂方法 - 同步打开数据库（简化版本）
    [[nodiscard]]
    static AsyncDatabase open(std::filesystem::path path, Config config = {});

    [[nodiscard]]
    static AsyncDatabase open(std::string_view uri, Config config = {});

    // 禁用拷贝
    AsyncDatabase(const AsyncDatabase&) = delete;
    AsyncDatabase& operator=(const AsyncDatabase&) = delete;

    // 移动语义
    AsyncDatabase(AsyncDatabase&&) noexcept;
    AsyncDatabase& operator=(AsyncDatabase&&) noexcept;

    ~AsyncDatabase();

    /// 异步写入单点 - 使用内部线程池
    /// @return std::future<bool> 写入结果
    [[nodiscard]]
    std::future<bool> write(Point point);

    /// 异步批量写入 - 使用内部线程池
    /// @return std::future<bool> 写入结果
    [[nodiscard]]
    std::future<bool> write_batch(std::vector<Point> points);

    /// 异步关闭 - 使用内部线程池
    /// @return std::future<bool> 关闭结果
    [[nodiscard]]
    std::future<bool> close();

    /// 异步查询 - 使用内部线程池
    /// @return std::future<Result<std::vector<Point>>> 查询结果
    [[nodiscard]]
    std::future<Result<std::vector<Point>>> query();

    // 状态查询（非异步）
    [[nodiscard]] DatabaseStatus status() const noexcept;
    [[nodiscard]] Stats stats() const noexcept;

    /// 转换
    [[nodiscard]] explicit operator bool() const noexcept { return is_valid(); }

    /// 检查数据库是否有效
    [[nodiscard]] bool is_valid() const noexcept;

private:
    static AsyncDatabase make_from_handle(ffi::DatabaseHandle handle);

    // 使用 packaged_task 实现线程安全的 future 返回，支持异常传播
    // @tparam Func 可调用对象类型
    // @param func 要异步执行的可调用对象
    // @return std::future<bool> 包含执行结果或捕获的异常
    template<typename Func>
    std::future<bool> schedule_async(Func&& func) {
        // 使用 promise 允许显式设置异常
        auto promise = std::make_shared<std::promise<bool>>();

        // 获取 future（必须在捕获前获取，因为 get_future 只能调用一次）
        auto future = promise->get_future();

        // 捕获函数和 promise，通过 promise 传播异常
        executor_->schedule([
            func = std::forward<Func>(func),
            promise = std::move(promise)
        ]() mutable {
            try {
                // 执行用户函数并设置结果
                promise->set_value(func());
            } catch (const std::exception& e) {
                // 捕获标准异常并通过 promise 传播
                promise->set_exception(std::current_exception());
            } catch (...) {
                // 捕获未知异常类型
                promise->set_exception(std::current_exception());
            }
        });

        return future;
    }

    // schedule_async 的 Result 变体 - 支持 Expected/Result 类型
    // @tparam T 结果类型
    // @tparam Func 可调用对象类型
    // @param func 要异步执行的可调用对象
    // @return std::future<Result<T>> 包含执行结果或捕获的异常
    template<typename T, typename Func>
    std::future<Result<T>> schedule_async_result(Func&& func) {
        using ResultType = Result<T>;
        auto promise = std::make_shared<std::promise<ResultType>>();
        auto future = promise->get_future();

        executor_->schedule([
            func = std::forward<Func>(func),
            promise = std::move(promise)
        ]() mutable {
            try {
                promise->set_value(func());
            } catch (const std::exception& e) {
                promise->set_value(make_unexpected<T, Error>(Error{ErrorCode::Unknown, e.what()}));
            } catch (...) {
                promise->set_value(make_unexpected<T, Error>(Error{ErrorCode::Unknown, "Unknown exception in async operation"}));
            }
        });

        return future;
    }

    AsyncDatabase() : handle_(nullptr), status_(DatabaseStatus::Closed) {}

    ffi::DatabaseHandle handle_ = nullptr;
    DatabaseStatus status_ = DatabaseStatus::Closed;
    std::unique_ptr<Executor> executor_ = std::make_unique<ThreadPoolExecutor>();
};

/// 便捷函数：获取默认执行器
[[nodiscard]] std::unique_ptr<Executor> default_executor();

} // namespace influxdb::lite::async

#endif // INFLUXDB_LITE_ASYNC_HPP
