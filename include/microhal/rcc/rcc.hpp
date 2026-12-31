// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file rcc.hpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#pragma once

#ifndef MICROHAL_RCC_RCC_HPP
#define MICROHAL_RCC_RCC_HPP

#include "microhal/core/concepts.hpp"

namespace microhal::rcc
{

enum class clock_source : std::uint8_t
{
    hsi,  // High-speed internal
    hse,  // High-speed external
    lsi,  // Low-speed internal
    lse,  // Low-speed external
    pll   // PLL
};

/**
 * @brief Compile-time clock configuration.
 */
template<clock_source Source = clock_source::hsi, std::uint32_t SystemClockHz = 16000000U, bool EnablePll = false,
         std::uint8_t PllM = 8, std::uint16_t PllN = 336, std::uint8_t PllP = 2>
struct clock_config final
{
    static constexpr clock_source  source{Source};
    static constexpr std::uint32_t system_clock_hz{SystemClockHz};
    static constexpr bool          enable_pll{EnablePll};
    static constexpr std::uint8_t  pll_m{PllM};
    static constexpr std::uint16_t pll_n{PllN};
    static constexpr std::uint8_t  pll_p{PllP};
};

/**
 * @brief Zero-overhead RCC (Reset and Clock Control) facade with compile-time validation.
 */
template<typename Backend, typename Config>
    requires RccConcept<Backend, Config>
struct clock_controller final
{
    using backend_tag = Backend;
    using config_type = Config;

    static constexpr peripheral_kind kind{peripheral_kind::rcc};
    static constexpr std::uint32_t   max_system_clock{backend_traits<Backend>::rcc_capability().max_system_clock_hz};

    /**
     * @brief Configures the system clock according to the compile-time clock configuration.
     * @return Backend clock-configuration status.
     */
    [[nodiscard]] static status configure() noexcept
    {
        return detail::as_status([] { return rcc_api_t<Backend>::template configure<Config>(); });
    }

    /**
     * @brief Configures the system clock and verifies the measured frequency.
     * @return Configuration error if configuration fails, @ref microhal::status::ok when the measured frequency
     *         matches @c Config::system_clock_hz, or @ref microhal::status::io_error when it does not.
     */
    [[nodiscard]] static status configure_and_verify() noexcept
    {
        const status configured = configure();
        if (configured != status::ok)
        {
            return configured;
        }
        return (get_system_clock_hz() == Config::system_clock_hz) ? status::ok : status::io_error;
    }

    /**
     * @brief Reads the measured system clock frequency.
     * @return System clock frequency in hertz, not an operation status.
     */
    [[nodiscard]] static std::uint32_t get_system_clock_hz() noexcept
    {
        return rcc_api_t<Backend>::template get_system_clock_hz<Config>();
    }

    /**
     * @brief Enables the clock for a peripheral instance.
     * @param[in] peripheral Peripheral kind to clock.
     * @param[in] instance   Backend-specific peripheral instance index.
     * @return Backend clock-control status.
     */
    [[nodiscard]] static status enable_peripheral_clock(const peripheral_kind peripheral,
                                                        const std::uint8_t    instance) noexcept
    {
        return detail::as_status(
            [peripheral, instance]
            { return rcc_api_t<Backend>::template enable_peripheral_clock<Config>(peripheral, instance); });
    }

    /**
     * @brief Disables the clock for a peripheral instance.
     * @param[in] peripheral Peripheral kind whose clock is disabled.
     * @param[in] instance   Backend-specific peripheral instance index.
     * @return Backend clock-control status.
     */
    [[nodiscard]] static status disable_peripheral_clock(const peripheral_kind peripheral,
                                                         const std::uint8_t    instance) noexcept
    {
        return detail::as_status(
            [peripheral, instance]
            { return rcc_api_t<Backend>::template disable_peripheral_clock<Config>(peripheral, instance); });
    }
};

}  // namespace microhal::rcc

#endif  // MICROHAL_RCC_RCC_HPP
