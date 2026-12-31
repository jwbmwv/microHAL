// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file watchdog.hpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#pragma once

#ifndef MICROHAL_WATCHDOG_WATCHDOG_HPP
#define MICROHAL_WATCHDOG_WATCHDOG_HPP

#include "microhal/core/concepts.hpp"

namespace microhal::watchdog
{

/**
 * @brief Compile-time watchdog configuration.
 * @tparam Binding Optional board binding; STM32 may provide `lsi_hz` for IWDG timeout calculation.
 */
template<std::uint8_t InstanceIndex, std::uint32_t TimeoutMs, bool IndependentMode = true, bool WindowMode = false,
         typename Binding = void>
struct watchdog_config final : ::microhal::detail::config_binding_base<Binding>
{
    static constexpr std::uint8_t  instance_index{InstanceIndex};
    static constexpr std::uint32_t timeout_ms{TimeoutMs};
    static constexpr bool          independent_mode{IndependentMode};
    static constexpr bool          window_mode{WindowMode};
};

/**
 * @brief Zero-overhead watchdog timer facade with compile-time validation.
 */
template<typename Backend, typename Config>
    requires WatchdogConcept<Backend, Config>
struct timer final
{
    using backend_tag = Backend;
    using config_type = Config;

    static constexpr peripheral_kind kind{peripheral_kind::watchdog};
    static constexpr bool            has_window{backend_traits<Backend>::watchdog_capability().window};

    /**
     * @brief Initializes and, on STM32 IWDG and Zephyr, starts the configured watchdog.
     * @return Backend initialization status.
     * @note STM32 timeout accuracy follows the LSI tolerance. Supply `Config::binding::lsi_hz` for a board-specific
     *       nominal clock; otherwise the backend assumes 32 kHz. Zephyr installs the timeout once and passes optional
     *       `Config::binding::setup_options` (for example `WDT_OPT_PAUSE_HALTED_BY_DBG`) to `wdt_setup()`.
     */
    [[nodiscard]] static status initialize() noexcept
    {
        return detail::as_status([] { return watchdog_api_t<Backend>::template initialize<Config>(); });
    }

    /**
     * @brief Starts the configured watchdog with its compile-time timeout.
     * @return Backend start status.
     * @note Expiration and reset behavior follow the selected watchdog hardware and backend capability. On Zephyr,
     *       starting a watchdog that @ref initialize already started returns @ref status::ok without reinstalling it.
     */
    [[nodiscard]] static status start() noexcept
    {
        return detail::as_status([] { return watchdog_api_t<Backend>::template start<Config>(); });
    }

    /**
     * @brief Refreshes the watchdog counter.
     * @return Backend refresh status; runtime refresh support is backend-dependent.
     */
    [[nodiscard]] static status refresh() noexcept
    {
        return detail::as_status([] { return watchdog_api_t<Backend>::template refresh<Config>(); });
    }

    /**
     * @brief Refreshes the watchdog counter; equivalent to refresh().
     * @return Result of refresh().
     */
    [[nodiscard]] static status feed() noexcept { return refresh(); }
};

}  // namespace microhal::watchdog

#endif  // MICROHAL_WATCHDOG_WATCHDOG_HPP
