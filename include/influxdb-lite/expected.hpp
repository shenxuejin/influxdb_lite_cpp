#ifndef INFLUXDB_LITE_EXPECTED_HPP
#define INFLUXDB_LITE_EXPECTED_HPP

#include <stdexcept>
#include <utility>
#include <type_traits>
#include <variant>
#include <string>

namespace influxdb::lite {

// ============ unexpected 类型 ============

template<typename E>
class unexpected {
public:
    unexpected(const E& err) : error_(err) {}
    unexpected(E&& err) : error_(std::move(err)) {}

    [[nodiscard]] E& value() & noexcept { return error_; }
    [[nodiscard]] const E& value() const & noexcept { return error_; }
    [[nodiscard]] E&& value() && noexcept { return std::move(error_); }
    [[nodiscard]] const E&& value() const && noexcept { return std::move(error_); }

private:
    E error_;
};

template<typename E>
unexpected(const E&) -> unexpected<E>;

// ============ bad_expected_access ============

template<typename E>
class bad_expected_access : public std::runtime_error {
public:
    explicit bad_expected_access(const E& err)
        : std::runtime_error("bad expected access"), error_(err) {}

    explicit bad_expected_access(const char* msg)
        : std::runtime_error(msg), error_() {}

    [[nodiscard]] const E& error() const & noexcept { return error_; }
    [[nodiscard]] E& error() & noexcept { return error_; }

private:
    E error_;
};

// ============ in_place_t 标记 ============

struct in_place_t {
    explicit in_place_t() = default;
};
inline constexpr in_place_t in_place{};

struct unexpect_t {
    explicit unexpect_t() = default;
};
inline constexpr unexpect_t unexpect{};

// ============ expected 主模板 ============

template<typename T, typename E>
class expected {
public:
    using value_type = T;
    using error_type = E;

    // ============ 构造函数 ============

    // 默认构造 (仅当 T 可默认构造)
    expected() requires std::is_default_constructible_v<T>
        : storage_(std::in_place_index<0>, T{}) {}

    expected() requires (!std::is_default_constructible_v<T>) = delete;

    // 值构造
    template<typename U = T>
        requires (!std::is_same_v<std::remove_cvref_t<U>, expected> &&
                  !std::is_same_v<std::remove_cvref_t<U>, unexpected<E>> &&
                  std::convertible_to<U, T>)
    constexpr explicit(!std::is_convertible_v<U, T>) expected(U&& val)
        noexcept(std::is_nothrow_convertible_v<U, T>)
        : storage_(std::in_place_index<0>, std::forward<U>(val)) {}

    // in_place 构造
    template<typename... Args>
        requires std::is_constructible_v<T, Args...>
    constexpr explicit expected(in_place_t, Args&&... args)
        noexcept(std::is_nothrow_constructible_v<T, Args...>)
        : storage_(std::in_place_index<0>, std::forward<Args>(args)...) {}

    // unexpected 构造
    template<typename G = E>
        requires std::is_constructible_v<E, G>
    constexpr explicit(!std::is_convertible_v<G, E>) expected(const unexpected<G>& err)
        noexcept(std::is_nothrow_constructible_v<E, G>)
        : storage_(std::in_place_index<1>, err.value()) {}

    template<typename G = E>
        requires std::is_constructible_v<E, G>
    constexpr explicit(!std::is_convertible_v<G, E>) expected(unexpected<G>&& err)
        noexcept(std::is_nothrow_constructible_v<E, G>)
        : storage_(std::in_place_index<1>, std::move(err).value()) {}

    // unexpect_t 构造
    template<typename... Args>
        requires std::is_constructible_v<E, Args...>
    constexpr explicit expected(unexpect_t, Args&&... args)
        noexcept(std::is_nothrow_constructible_v<E, Args...>)
        : storage_(std::in_place_index<1>, std::forward<Args>(args)...) {}

    // ============ 拷贝/移动构造 ============

    expected(const expected&) = default;
    expected(expected&&) noexcept(
        std::is_nothrow_move_constructible_v<T> &&
        std::is_nothrow_move_constructible_v<E>
    ) = default;

    // ============ 析构函数 ============

    ~expected() = default;

    // ============ 赋值运算符 ============

    expected& operator=(const expected&) = default;
    expected& operator=(expected&&) noexcept(
        std::is_nothrow_move_assignable_v<T> &&
        std::is_nothrow_move_assignable_v<E>
    ) = default;

    // 值赋值
    template<typename U = T>
        requires (!std::is_same_v<std::remove_cvref_t<U>, expected> &&
                  !std::is_same_v<std::remove_cvref_t<U>, unexpected<E>> &&
                  std::is_assignable_v<T&, U> &&
                  std::constructible_from<T, U>)
    expected& operator=(U&& val) {
        storage_.template emplace<0>(std::forward<U>(val));
        return *this;
    }

    // unexpected 赋值
    template<typename G = E>
        requires std::is_assignable_v<E&, G> && std::constructible_from<E, G>
    expected& operator=(const unexpected<G>& err) {
        storage_.template emplace<1>(err.value());
        return *this;
    }

    template<typename G = E>
        requires std::is_assignable_v<E&, G> && std::constructible_from<E, G>
    expected& operator=(unexpected<G>&& err) {
        storage_.template emplace<1>(std::move(err).value());
        return *this;
    }

    // ============ 值访问 ============

    [[nodiscard]] T& value() & {
        if (!has_value()) {
            throw bad_expected_access<E>(error());
        }
        return std::get<0>(storage_);
    }

    [[nodiscard]] const T& value() const & {
        if (!has_value()) {
            throw bad_expected_access<E>(error());
        }
        return std::get<0>(storage_);
    }

    [[nodiscard]] T&& value() && {
        if (!has_value()) {
            throw bad_expected_access<E>(error());
        }
        return std::move(std::get<0>(storage_));
    }

    [[nodiscard]] const T&& value() const && {
        if (!has_value()) {
            throw bad_expected_access<E>(error());
        }
        return std::move(std::get<0>(storage_));
    }

    // ============ 指针式访问 ============

    [[nodiscard]] T* operator->() noexcept { return &std::get<0>(storage_); }
    [[nodiscard]] const T* operator->() const noexcept { return &std::get<0>(storage_); }

    [[nodiscard]] T& operator*() & noexcept { return std::get<0>(storage_); }
    [[nodiscard]] const T& operator*() const & noexcept { return std::get<0>(storage_); }
    [[nodiscard]] T&& operator*() && noexcept { return std::move(std::get<0>(storage_)); }
    [[nodiscard]] const T&& operator*() const && noexcept { return std::move(std::get<0>(storage_)); }

    // ============ 错误访问 ============

    [[nodiscard]] E& error() & noexcept {
        return std::get<1>(storage_);
    }

    [[nodiscard]] const E& error() const & noexcept {
        return std::get<1>(storage_);
    }

    [[nodiscard]] E&& error() && noexcept {
        return std::move(std::get<1>(storage_));
    }

    [[nodiscard]] const E&& error() const && noexcept {
        return std::move(std::get<1>(storage_));
    }

    // ============ 状态查询 ============

    [[nodiscard]] bool has_value() const noexcept {
        return storage_.index() == 0;
    }

    constexpr explicit operator bool() const noexcept {
        return has_value();
    }

    // ============ 函数式操作 ============

    template<typename F>
    constexpr auto and_then(F&& f) & {
        using U = std::invoke_result_t<F, T&>;
        if (has_value()) {
            return f(std::get<0>(storage_));
        }
        if constexpr (std::is_constructible_v<U, const unexpected<E>&>) {
            return U(unexpected<E>(error()));
        } else {
            return U();
        }
    }

    template<typename F>
    constexpr auto and_then(F&& f) const & {
        using U = std::invoke_result_t<F, const T&>;
        if (has_value()) {
            return f(std::get<0>(storage_));
        }
        if constexpr (std::is_constructible_v<U, const unexpected<E>&>) {
            return U(unexpected<E>(error()));
        } else {
            return U();
        }
    }

    template<typename F>
    constexpr auto or_else(F&& f) & {
        using G = std::invoke_result_t<F, E&>;
        if (has_value()) {
            if constexpr (std::is_constructible_v<expected, T>) {
                return expected(std::get<0>(storage_));
            } else {
                return expected();
            }
        }
        return f(error());
    }

    template<typename F>
    constexpr auto or_else(F&& f) const & {
        using G = std::invoke_result_t<F, const E&>;
        if (has_value()) {
            if constexpr (std::is_constructible_v<expected, T>) {
                return expected(std::get<0>(storage_));
            } else {
                return expected();
            }
        }
        return f(error());
    }

    template<typename F>
    constexpr auto transform(F&& f) & {
        using U = std::remove_cvref_t<std::invoke_result_t<F, T&>>;
        if (has_value()) {
            if constexpr (std::is_void_v<U>) {
                f(std::get<0>(storage_));
                return expected<void, E>();
            } else {
                return expected<U, E>(std::in_place, f(std::get<0>(storage_)));
            }
        }
        return expected<U, E>(unexpect, error());
    }

    template<typename F>
    constexpr auto transform(F&& f) const & {
        using U = std::remove_cvref_t<std::invoke_result_t<F, const T&>>;
        if (has_value()) {
            if constexpr (std::is_void_v<U>) {
                f(std::get<0>(storage_));
                return expected<void, E>();
            } else {
                return expected<U, E>(std::in_place, f(std::get<0>(storage_)));
            }
        }
        return expected<U, E>(unexpect, error());
    }

    template<typename F>
    constexpr auto transform_error(F&& f) & {
        using G = std::remove_cvref_t<std::invoke_result_t<F, E&>>;
        if (has_value()) {
            return expected<T, G>(std::in_place, std::get<0>(storage_));
        }
        return expected<T, G>(unexpect, f(error()));
    }

    template<typename F>
    constexpr auto transform_error(F&& f) const & {
        using G = std::remove_cvref_t<std::invoke_result_t<F, const E&>>;
        if (has_value()) {
            return expected<T, G>(std::in_place, std::get<0>(storage_));
        }
        return expected<T, G>(unexpect, f(error()));
    }

    // ============ 比较运算符 ============

    template<typename U>
    [[nodiscard]] friend constexpr bool operator==(const expected& lhs, const expected<U, E>& rhs) {
        if (lhs.has_value() != rhs.has_value()) {
            return false;
        }
        if (lhs.has_value()) {
            return std::get<0>(lhs.storage_) == std::get<0>(rhs.storage_);
        }
        return std::get<1>(lhs.storage_) == std::get<1>(rhs.storage_);
    }

    template<typename U>
    [[nodiscard]] friend constexpr bool operator!=(const expected& lhs, const expected<U, E>& rhs) {
        return !(lhs == rhs);
    }

    template<typename U>
        requires std::equality_comparable_with<T, U>
    [[nodiscard]] friend constexpr bool operator==(const expected& lhs, const U& rhs) {
        return lhs.has_value() && std::get<0>(lhs.storage_) == rhs;
    }

    template<typename U>
        requires std::equality_comparable_with<E, U>
    [[nodiscard]] friend constexpr bool operator==(const expected& lhs, const unexpected<U>& rhs) {
        return !lhs.has_value() && std::get<1>(lhs.storage_) == rhs.value();
    }

private:
    // 使用 variant 替代 union，确保类型安全和正确的构造/析构
    std::variant<T, E> storage_;
};

// ============ void 特化 ============

template<typename E>
class expected<void, E> {
public:
    using value_type = void;
    using error_type = E;

    // ============ 构造函数 ============

    expected() noexcept : storage_(std::in_place_index<0>) {}

    expected(const expected&) = default;
    expected(expected&&) noexcept(std::is_nothrow_move_constructible_v<E>) = default;

    // unexpected 构造
    template<typename G = E>
        requires std::is_constructible_v<E, G>
    constexpr explicit(!std::is_convertible_v<G, E>) expected(const unexpected<G>& err)
        noexcept(std::is_nothrow_constructible_v<E, G>)
        : storage_(std::in_place_index<1>, err.value()) {}

    template<typename G = E>
        requires std::is_constructible_v<E, G>
    constexpr explicit(!std::is_convertible_v<G, E>) expected(unexpected<G>&& err)
        noexcept(std::is_nothrow_constructible_v<E, G>)
        : storage_(std::in_place_index<1>, std::move(err).value()) {}

    // unexpect_t 构造
    template<typename... Args>
        requires std::is_constructible_v<E, Args...>
    constexpr explicit expected(unexpect_t, Args&&... args)
        noexcept(std::is_nothrow_constructible_v<E, Args...>)
        : storage_(std::in_place_index<1>, std::forward<Args>(args)...) {}

    // ============ 析构函数 ============

    ~expected() = default;

    // ============ 赋值运算符 ============

    expected& operator=(const expected&) = default;
    expected& operator=(expected&&) noexcept(std::is_nothrow_move_assignable_v<E>) = default;

    // unexpected 赋值
    template<typename G = E>
        requires std::is_assignable_v<E&, G> && std::constructible_from<E, G>
    expected& operator=(const unexpected<G>& err) {
        storage_.template emplace<1>(err.value());
        return *this;
    }

    template<typename G = E>
        requires std::is_assignable_v<E&, G> && std::constructible_from<E, G>
    expected& operator=(unexpected<G>&& err) {
        storage_.template emplace<1>(std::move(err).value());
        return *this;
    }

    // ============ 值访问 ============

    void value() const {
        if (!has_value()) {
            throw bad_expected_access<E>(error());
        }
    }

    // ============ 错误访问 ============

    [[nodiscard]] E& error() & noexcept {
        return std::get<1>(storage_);
    }

    [[nodiscard]] const E& error() const & noexcept {
        return std::get<1>(storage_);
    }

    [[nodiscard]] E&& error() && noexcept {
        return std::move(std::get<1>(storage_));
    }

    [[nodiscard]] const E&& error() const && noexcept {
        return std::move(std::get<1>(storage_));
    }

    // ============ 状态查询 ============

    [[nodiscard]] bool has_value() const noexcept {
        return storage_.index() == 0;
    }

    constexpr explicit operator bool() const noexcept {
        return has_value();
    }

    // ============ 函数式操作 ============

    template<typename F>
    constexpr auto and_then(F&& f) const {
        using U = std::invoke_result_t<F>;
        if (has_value()) {
            return f();
        }
        if constexpr (std::is_constructible_v<U, const unexpected<E>&>) {
            return U(unexpected<E>(error()));
        } else {
            return U();
        }
    }

    template<typename F>
    constexpr auto or_else(F&& f) const {
        using G = std::invoke_result_t<F, const E&>;
        if (has_value()) {
            return expected<void, typename G::error_type>();
        }
        return f(error());
    }

    template<typename F>
    constexpr auto transform_error(F&& f) const {
        using G = std::remove_cvref_t<std::invoke_result_t<F, const E&>>;
        if (has_value()) {
            return expected<void, G>();
        }
        return expected<void, G>(unexpect, f(error()));
    }

    // ============ 比较运算符 ============

    [[nodiscard]] friend constexpr bool operator==(const expected& lhs, const expected& rhs) {
        return lhs.has_value() == rhs.has_value();
    }

    [[nodiscard]] friend constexpr bool operator!=(const expected& lhs, const expected& rhs) {
        return !(lhs == rhs);
    }

    template<typename G>
        requires std::equality_comparable_with<E, G>
    [[nodiscard]] friend constexpr bool operator==(const expected& lhs, const unexpected<G>& rhs) {
        return !lhs.has_value() && std::get<1>(lhs.storage_) == rhs.value();
    }

private:
    // 使用 monostate 表示 void 成功状态
    std::variant<std::monostate, E> storage_;
};

// ============ 工厂函数 ============

template<typename T, typename E, typename... Args>
constexpr expected<T, E> make_expected(Args&&... args) {
    return expected<T, E>(in_place, std::forward<Args>(args)...);
}

// 支持 std::vector<T> 等移动构造
template<typename T, typename E>
constexpr expected<T, E> make_expected(T&& value) {
    return expected<T, E>(in_place, std::move(value));
}

template<typename T, typename E>
constexpr expected<T, E> make_expected(const T& value) {
    return expected<T, E>(in_place, value);
}

template<typename E>
constexpr expected<void, E> make_expected() {
    return expected<void, E>();
}

// make_unexpected for all expected types
template<typename T, typename E = std::string>
constexpr expected<T, E> make_unexpected(const E& error) {
    return expected<T, E>(unexpect, error);
}

template<typename T, typename E = std::string>
constexpr expected<T, E> make_unexpected(E&& error) {
    return expected<T, E>(unexpect, std::move(error));
}

// 重载: 允许只传入错误值
template<typename E>
constexpr expected<void, E> make_unexpected(const E& error) {
    return expected<void, E>(unexpect, error);
}

template<typename E>
constexpr expected<void, E> make_unexpected(E&& error) {
    return expected<void, E>(unexpect, std::move(error));
}

} // namespace influxdb::lite

#endif // INFLUXDB_LITE_EXPECTED_HPP
