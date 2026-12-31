// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file pwm.hpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#pragma once

#ifndef MICROHAL_PWM_PWM_HPP
#define MICROHAL_PWM_PWM_HPP

#include "microhal/core/concepts.hpp"

namespace microhal::pwm
{

namespace detail
{
struct pwm_timing final
{
    std::uint32_t prescaler{0U};
    std::uint32_t period{0U};
    bool          valid{false};
};

template<typename Binding, std::uint32_t FrequencyHz>
consteval pwm_timing timing_for() noexcept
{
    if constexpr (requires { Binding::timer_clock_hz; })
    {
        if constexpr (FrequencyHz == 0U)
        {
            return {};
        }

        constexpr std::uint64_t clock_hz   = Binding::timer_clock_hz;
        constexpr std::uint64_t period_max = []
        {
            if constexpr (requires { Binding::period_max; })
            {
                return static_cast<std::uint64_t>(Binding::period_max);
            }
            // ARR is 16 bits, but 100% duty needs CCR = period; 65'535 keeps that compare representable.
            return std::uint64_t{65'535U};
        }();
        for (std::uint64_t divider = 1U; divider <= 65'536U; ++divider)
        {
            const std::uint64_t target = static_cast<std::uint64_t>(FrequencyHz) * divider;
            const std::uint64_t period = (clock_hz + target / 2U) / target;
            if ((period < 2U) || (period > period_max))
            {
                continue;
            }
            const std::uint64_t actual_denominator = divider * period;
            const std::uint64_t requested_clock    = static_cast<std::uint64_t>(FrequencyHz) * actual_denominator;
            const std::uint64_t error =
                (clock_hz > requested_clock) ? clock_hz - requested_clock : requested_clock - clock_hz;
            if (error * 1'000U <= requested_clock * 5U)
            {
                return pwm_timing{static_cast<std::uint32_t>(divider - 1U), static_cast<std::uint32_t>(period), true};
            }
        }
    }
    return {};
}
}  // namespace detail

/**
 * @brief Compile-time PWM configuration (typically timer-based).
 * @tparam Binding Optional board binding with `base_address` and `timer_clock_hz`. A `period_max` member may
 *         override the default 16-bit timer period limit of 65'535 ticks, which keeps the full-duty compare value
 *         (equal to the period) representable in a 16-bit capture/compare register.
 */
template<std::uint8_t TimerIndex, std::uint8_t Channel, std::uint32_t FrequencyHz,
         pwm_polarity Polarity = pwm_polarity::active_high, bool EnableDeadTime = false, typename Binding = void>
struct pwm_config final : ::microhal::detail::config_binding_base<Binding>
{
    static constexpr std::uint8_t       timer_index{TimerIndex};
    static constexpr std::uint8_t       channel{Channel};
    static constexpr std::uint32_t      frequency_hz{FrequencyHz};
    static constexpr pwm_polarity       polarity{Polarity};
    static constexpr bool               enable_dead_time{EnableDeadTime};
    static constexpr detail::pwm_timing timing{detail::timing_for<Binding, FrequencyHz>()};
    static constexpr std::uint32_t      prescaler{timing.prescaler};
    /// @brief PWM period in counter ticks; hardware auto-reload is programmed to `period - 1`.
    static constexpr std::uint32_t period{timing.period};
};

/**
 * @brief Zero-overhead PWM output facade with compile-time validation.
 */
template<typename Backend, typename Config>
    requires PwmConcept<Backend, Config>
struct output final
{
    using backend_tag = Backend;
    using config_type = Config;

    static constexpr peripheral_kind kind{peripheral_kind::pwm};

    /**
     * @brief Initializes the PWM output described by @p Config.
     * @note STM32 derives timing from `Config::binding::timer_clock_hz`; the requested frequency is approximated within
     *       0.5%, and `period` denotes counter ticks.
     * @return @ref status::ok on success; otherwise the backend initialization status.
     */
    [[nodiscard]] static status initialize() noexcept
    {
        return ::microhal::detail::as_status([] { return pwm_api_t<Backend>::template initialize<Config>(); });
    }

    /**
     * @brief Sets the output duty cycle in thousandths of the full period.
     * @param[in] duty_permille Duty cycle from 0 through 1000, inclusive.
     * @return @ref status::invalid_argument above 1000; otherwise @ref status::ok or the backend status.
     * @note Runtime update support is backend-dependent.
     */
    [[nodiscard]] static status set_duty_cycle(const std::uint16_t duty_permille) noexcept
    {
        if (duty_permille > 1'000U)
        {
            return status::invalid_argument;
        }
        return ::microhal::detail::as_status(
            [duty_permille] { return pwm_api_t<Backend>::template set_duty_cycle<Config>(duty_permille); });
    }

    /**
     * @brief Sets the output duty cycle as a percentage of the full period.
     * @param[in] duty_percent Percentage from 0 through 100, inclusive.
     * @return @ref status::invalid_argument above 100; otherwise the result of @ref set_duty_cycle.
     */
    [[nodiscard]] static status set_duty_cycle_percent(const std::uint8_t duty_percent) noexcept
    {
        if (duty_percent > 100U)
        {
            return status::invalid_argument;
        }
        return set_duty_cycle(static_cast<std::uint16_t>(duty_percent) * 10U);
    }

    /**
     * @brief Starts the configured PWM output.
     * @return @ref status::ok on success; otherwise the backend status, including unsupported runtime start.
     */
    [[nodiscard]] static status start() noexcept
    {
        return ::microhal::detail::as_status([] { return pwm_api_t<Backend>::template start<Config>(); });
    }

    /**
     * @brief Stops the configured PWM output.
     * @return @ref status::ok on success; otherwise the backend status, including unsupported runtime stop.
     */
    [[nodiscard]] static status stop() noexcept
    {
        return ::microhal::detail::as_status([] { return pwm_api_t<Backend>::template stop<Config>(); });
    }

    /**
     * @brief Enables or disables the configured PWM output.
     * @param[in] enabled True to start the output; false to stop it.
     * @return The result of @ref start when enabled, or @ref stop otherwise.
     */
    [[nodiscard]] static status set_enabled(const bool enabled) noexcept { return enabled ? start() : stop(); }

    /**
     * @brief Changes the PWM frequency at runtime when the backend provides this operation.
     * @param[in] frequency_hz Requested frequency in hertz; must be non-zero.
     * @return @ref status::invalid_argument for zero; @ref status::unsupported if the backend has no runtime
     *         frequency operation; otherwise the backend status.
     * @note Frequency realizability and any requirement to stop related outputs are backend-specific. The output's
     *       compile-time configuration provides its initial frequency.
     */
    [[nodiscard]] static status set_frequency(const std::uint32_t frequency_hz) noexcept
    {
        if (frequency_hz == 0U)
        {
            return status::invalid_argument;
        }
        if constexpr (requires { pwm_api_t<Backend>::template set_frequency<Config>(frequency_hz); })
        {
            return ::microhal::detail::as_status(
                [frequency_hz] { return pwm_api_t<Backend>::template set_frequency<Config>(frequency_hz); });
        }
        else
        {
            return status::unsupported;
        }
    }
};

}  // namespace microhal::pwm

#endif  // MICROHAL_PWM_PWM_HPP
