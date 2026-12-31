// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file timer.hpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#pragma once

#ifndef MICROHAL_TIMERS_TIMER_HPP
#define MICROHAL_TIMERS_TIMER_HPP

#include <cstdint>

#include "microhal/core/concepts.hpp"

namespace microhal::timers
{

/**
 * @brief Compile-time timer configuration shared by general-purpose timer use cases.
 * @tparam Binding Optional board binding. STM32 requires `base_address`.
 */
template<std::uint8_t InstanceIndex, std::uint32_t ClockHz, timer_counter_mode CounterMode = timer_counter_mode::up,
         timer_clock_source ClockSource = timer_clock_source::internal, bool EnableDma = false,
         bool EnableInterrupts = false, std::uint32_t Prescaler = 1U, std::uint32_t Period = 65'536U,
         typename Binding = void>
struct timer_config final : ::microhal::detail::config_binding_base<Binding>
{
    static_assert(Period > 0U, "microHAL: timer period in ticks must be non-zero.");

    static constexpr std::uint8_t       instance_index{InstanceIndex};
    static constexpr std::uint32_t      clock_hz{ClockHz};
    static constexpr timer_counter_mode counter_mode{CounterMode};
    static constexpr timer_clock_source clock_source{ClockSource};
    static constexpr bool               enable_dma{EnableDma};
    static constexpr bool               enable_interrupts{EnableInterrupts};
    static constexpr std::uint32_t      prescaler{Prescaler};
    /// @brief Timer period in counter ticks, including both endpoints of the count range.
    static constexpr std::uint32_t period{Period};
};

/**
 * @brief Compile-time timer channel description for a one-based capture/compare channel.
 */
template<std::uint8_t ChannelIndex, bool EnableCapture = false, bool EnableCompare = false>
struct channel_config final
{
    static constexpr std::uint8_t channel_index{ChannelIndex};
    static constexpr bool         enable_capture{EnableCapture};
    static constexpr bool         enable_compare{EnableCompare};
};

/**
 * @brief Zero-overhead timer facade suitable for periodic, capture, or autobaud timing roles.
 */
template<typename Backend, typename Config>
    requires TimerConcept<Backend, Config>
struct timer final
{
    using backend_tag = Backend;
    using config_type = Config;

    static constexpr peripheral_kind kind{peripheral_kind::timer};

    /**
     * @brief Initializes the timer using the clock, counter mode, prescaler, and period in @p Config.
     * @return @ref status::ok on success; otherwise the backend initialization status.
     */
    [[nodiscard]] static status initialize() noexcept
    {
        return detail::as_status([] { return timer_api_t<Backend>::template initialize<Config>(); });
    }

    /**
     * @brief Starts the configured timer.
     * @return @ref status::ok on success; otherwise the backend status, including unsupported operations.
     */
    [[nodiscard]] static status start() noexcept
    {
        return detail::as_status([] { return timer_api_t<Backend>::template start<Config>(); });
    }

    /**
     * @brief Stops the configured timer.
     * @return @ref status::ok on success; otherwise the backend status, including unsupported operations.
     */
    [[nodiscard]] static status stop() noexcept
    {
        return detail::as_status([] { return timer_api_t<Backend>::template stop<Config>(); });
    }

    /**
     * @brief Resets the timer counter to zero without requesting a start or stop.
     * @return @ref status::ok on success; otherwise the backend status, including unsupported counter reset.
     */
    [[nodiscard]] static status reset_counter() noexcept
    {
        return detail::as_status([] { return timer_api_t<Backend>::template reset_counter<Config>(); });
    }

    /**
     * @brief Sets the timer period in counter ticks.
     * @param[in] period Period in ticks; must be non-zero.
     * @return @ref status::invalid_argument for zero; otherwise @ref status::ok or the backend status.
     * @note Supported ranges and side effects on the running counter are backend-specific. STM32 HAL/LL cancel
     *       armed compares on the physical timer and update the reload in one interrupt-masked operation.
     */
    [[nodiscard]] static status set_period(const std::uint32_t period) noexcept
    {
        if (period == 0U)
        {
            return status::invalid_argument;
        }
        return detail::as_status([period] { return timer_api_t<Backend>::template set_period<Config>(period); });
    }

    /**
     * @brief Reads the current raw counter value.
     * @return Counter value in ticks; this is not an operation status and cannot report a read error.
     */
    [[nodiscard]] static std::uint32_t counter() noexcept { return timer_api_t<Backend>::template counter<Config>(); }

    /**
     * @brief Reads the raw counter without interpreting a failed read as zero.
     * @return Ticks, a driver error, or @ref status::unsupported without a checked read path.
     */
    [[nodiscard]] static result<std::uint32_t> read_counter() noexcept
    {
        return timer_api_t<Backend>::template read_counter<Config>();
    }

    /**
     * @brief Reads the timer period in counter ticks.
     * @return Period on success, or the backend error; backends without period readback may return
     *         @ref status::unsupported.
     */
    [[nodiscard]] static result<std::uint32_t> period() noexcept
    {
        return timer_api_t<Backend>::template period<Config>();
    }

    /**
     * @brief Enables capture and/or compare notification for a configured timer channel.
     * @tparam ChannelConfig One-based channel configuration; its enable_capture/enable_compare options select the
     *                       requested functions, and a backend may use an optional compare_ticks member.
     * @tparam Handler       Backend-compatible callback for capture/compare events.
     * @return @ref status::ok on success; otherwise the backend status, including invalid channel or unsupported
     *         operation.
     * @note Requires an ISR-capable timer backend. Callbacks run in interrupt context and must be noexcept, bounded,
     *       and non-blocking. Input capture may require board-provided hardware event routing. Enabling both capture
     *       and compare on one channel is rejected with @ref status::unsupported by backends that implement this call.
     *       Compare timing is backend-specific: Nordic fires once per counter period, at an optional compare_ticks
     *       member or at the period boundary, while Zephyr and STM32 HAL/LL arm a one-shot event at compare_ticks when
     *       present and otherwise wait for set_compare(). Zephyr returns @ref status::busy for a second enable of
     *       the same channel index. If capture rollback fails, the cleanup error is returned and the channel stays
     *       owned until disable_capture_compare() succeeds. STM32 HAL/LL support channels 1-4 of an up-counting timer,
     *       select the capture edge with an optional `timer_capture_edge capture_edge` member (rising by default),
     * return
     *       @ref status::busy when another configuration or active PWM output owns the channel, and need the board's
     *       TIMx vector to call handle_interrupt() with the owning configuration. While a channel is enabled, the HAL
     *       backend's stop() cannot halt the counter because HAL_TIM_Base_Stop leaves it running whenever a CCxE bit
     *       is set; the LL backend's stop() clears CEN unconditionally.
     */
    template<typename ChannelConfig, auto Handler>
    [[nodiscard]] static status enable_capture_compare() noexcept
        requires IsrCapableConcept<Backend, peripheral_kind::timer>
    {
        return detail::as_status(
            [] { return timer_api_t<Backend>::template enable_capture_compare<Config, ChannelConfig, Handler>(); });
    }

    /**
     * @brief Reads the raw captured tick count from a configured one-based input channel.
     * @tparam ChannelConfig Channel configuration with capture enabled and an index supported by the backend.
     * @return Captured ticks on success; @ref status::invalid_argument when capture is disabled or the channel index
     *         is out of range; otherwise the backend error, including unsupported readback.
     * @note Board or backend setup must provide any required input-capture signal routing.
     */
    template<typename ChannelConfig>
    [[nodiscard]] static result<std::uint32_t> capture_value() noexcept
    {
        if constexpr (!ChannelConfig::enable_capture || (ChannelConfig::channel_index < 1U) ||
                      (ChannelConfig::channel_index > backend_traits<Backend>::timer_capability().channel_count))
        {
            return status::invalid_argument;
        }
        return timer_api_t<Backend>::template capture_value<Config, ChannelConfig>();
    }

    /**
     * @brief Arms, or re-arms, a one-shot compare event at an absolute counter value.
     * @tparam ChannelConfig Compare-enabled channel previously passed to enable_capture_compare().
     * @param[in] ticks Absolute counter value, at most the counter top value.
     * @return @ref status::ok when armed; @ref status::invalid_argument when compare is disabled or not yet enabled for
     *         the channel, the channel index is out of range, or @p ticks exceeds the counter top value;
     *         @ref status::timeout when @p ticks is not strictly ahead of the counter by at most half a counter wrap,
     * in which case no event is delivered; @ref status::unsupported when the backend has no runtime compare programming
     * or a Zephyr counter cannot provide late-alarm detection; @ref status::busy on Zephyr if another alarm occupies
     * the channel or arming and cancellation overlap; otherwise the backend error.
     * @note Replaces this configuration's pending compare. The Handler registered by enable_capture_compare() runs
     * once, in interrupt context, when the counter reaches @p ticks.
     */
    template<typename ChannelConfig>
    [[nodiscard]] static status set_compare(const std::uint32_t ticks) noexcept
    {
        if constexpr (!ChannelConfig::enable_compare || (ChannelConfig::channel_index < 1U) ||
                      (ChannelConfig::channel_index > backend_traits<Backend>::timer_capability().channel_count))
        {
            (void)ticks;
            return status::invalid_argument;
        }
        else
        {
            return timer_api_t<Backend>::template set_compare<Config, ChannelConfig>(ticks);
        }
    }

    /**
     * @brief Disables capture/compare handling for a channel and releases backend-owned channel resources.
     * @tparam ChannelConfig Channel configuration previously used to enable capture/compare.
     * @return @ref status::ok on success; @ref status::busy on Zephyr if an arm or cancellation is in progress;
     *         otherwise the backend status.
     * @note Zephyr cancels only this configuration's pending alarm. On failure, keep the handler valid and retry.
     */
    template<typename ChannelConfig>
    [[nodiscard]] static status disable_capture_compare() noexcept
    {
        return timer_api_t<Backend>::template disable_capture_compare<Config, ChannelConfig>();
    }

    /**
     * @brief Dispatches this timer's peripheral interrupt to the backend.
     * @return @ref status::ok when handled; otherwise the backend status, including unsupported dispatch.
     * @note Call from the configured timer interrupt vector. Any event callback executes under interrupt-context
     *       restrictions.
     */
    [[nodiscard]] static status handle_interrupt() noexcept
    {
        return timer_api_t<Backend>::template handle_interrupt<Config>();
    }
};

}  // namespace microhal::timers

#endif  // MICROHAL_TIMERS_TIMER_HPP
