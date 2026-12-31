// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file status.hpp
 * @brief Error-reporting vocabulary types for the microHAL public API.
 * @details microHAL is compiled with `-fno-exceptions`, so every fallible operation reports
 *          outcomes through @ref microhal::status or @ref microhal::result. Backends may report
 *          success as `void`, `bool`, or @ref microhal::status; the adapters in this header
 *          normalise all three so facades can propagate a single vocabulary type.
 * @ingroup cpp_api
 */
#pragma once

#ifndef MICROHAL_CORE_STATUS_HPP
#define MICROHAL_CORE_STATUS_HPP

#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

namespace microhal
{

/**
 * @brief Outcome of a fallible peripheral operation.
 */
enum class status : std::uint8_t
{
    ok = 0,            ///< Operation completed successfully.
    error,             ///< Unspecified backend failure.
    timeout,           ///< Operation exceeded its configured timeout.
    busy,              ///< Peripheral is currently occupied by another transfer.
    unsupported,       ///< Backend does not implement the requested operation.
    invalid_argument,  ///< Caller supplied an out-of-range or malformed argument.
    io_error           ///< Bus-level failure such as an I2C NAK or CRC mismatch.
};

/**
 * @brief Tests whether a status represents success.
 * @param[in] value  Status value to inspect.
 * @return `true` only when @p value is @ref status::ok.
 */
[[nodiscard]] constexpr bool is_ok(const status value) noexcept
{
    return value == status::ok;
}

/**
 * @brief Returns the textual name of a status value.
 * @param[in] value  Status value to convert.
 * @return The matching enumerator name, or `"unknown"` if @p value is not a named value.
 */
[[nodiscard]] constexpr std::string_view to_string(const status value) noexcept
{
    switch (value)
    {
    case status::ok:
        return "ok";
    case status::error:
        return "error";
    case status::timeout:
        return "timeout";
    case status::busy:
        return "busy";
    case status::unsupported:
        return "unsupported";
    case status::invalid_argument:
        return "invalid_argument";
    case status::io_error:
        return "io_error";
    }
    return "unknown";
}

/**
 * @brief A value paired with a @ref status, used by operations that return data.
 * @tparam T Trivially copyable payload type.
 */
template<typename T>
class result final
{
public:
    using value_type = T;

    /**
     * @brief Constructs a successful result containing @p value.
     * @param[in] value  Payload to store.
     * @details The stored status is set to @ref status::ok.
     */
    constexpr result(const T value) noexcept : value_{value}, status_{status::ok} {}

    /**
     * @brief Constructs a result with @p error_status and a value-initialized payload.
     * @param[in] error_status  Status to store; it is retained as supplied.
     * @details The payload is value-initialized and the supplied status is preserved.
     */
    constexpr result(const status error_status) noexcept : status_{error_status} {}

    /**
     * @brief Tests whether this result has a successful value.
     * @return `true` exactly when the stored status is @ref status::ok.
     */
    [[nodiscard]] constexpr bool has_value() const noexcept { return status_ == status::ok; }

    /**
     * @brief Converts this result to its success state.
     * @return The same value as @ref has_value.
     */
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return has_value(); }

    /**
     * @brief Returns the status stored in this result.
     * @return The status supplied at construction.
     */
    [[nodiscard]] constexpr status error() const noexcept { return status_; }

    /**
     * @brief Returns the stored payload without checking the status.
     * @return The stored payload; it is meaningful as an operation result only when @ref has_value is true.
     */
    [[nodiscard]] constexpr T value() const noexcept { return value_; }

    /**
     * @brief Returns the stored payload on success, or @p fallback otherwise.
     * @param[in] fallback  Value to return when this result has no value.
     * @return The stored payload when @ref has_value is true; otherwise @p fallback.
     */
    [[nodiscard]] constexpr T value_or(const T fallback) const noexcept { return has_value() ? value_ : fallback; }

private:
    T      value_{};
    status status_{status::error};
};

namespace detail
{

/**
 * @brief Normalises a backend call into a @ref status.
 * @details Backends return `void` (operation cannot fail), `bool` (success flag), or @ref status.
 *          Centralising the conversion here keeps the facades uniform.
 */
template<typename Fn>
[[nodiscard]] constexpr status as_status(Fn&& function) noexcept
{
    using return_type = std::invoke_result_t<Fn>;
    if constexpr (std::is_void_v<return_type>)
    {
        std::forward<Fn>(function)();
        return status::ok;
    }
    else if constexpr (std::is_same_v<std::remove_cv_t<return_type>, status>)
    {
        return std::forward<Fn>(function)();
    }
    else if constexpr (std::is_same_v<std::remove_cv_t<return_type>, bool>)
    {
        return std::forward<Fn>(function)() ? status::ok : status::error;
    }
    else
    {
        // Backend reported a payload rather than a success flag; the value is retrieved separately.
        static_cast<void>(std::forward<Fn>(function)());
        return status::ok;
    }
}

/**
 * @brief Normalises a value-returning backend call into a @ref result.
 */
template<typename T, typename Fn>
[[nodiscard]] constexpr result<T> as_result(Fn&& function) noexcept
{
    using return_type = std::invoke_result_t<Fn>;
    if constexpr (std::is_same_v<std::remove_cv_t<return_type>, result<T>>)
    {
        return std::forward<Fn>(function)();
    }
    else
    {
        return result<T>{static_cast<T>(std::forward<Fn>(function)())};
    }
}

}  // namespace detail

}  // namespace microhal

#endif  // MICROHAL_CORE_STATUS_HPP
