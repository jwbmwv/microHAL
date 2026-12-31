// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file watchdog_timing.hpp
 * @brief Compile-time STM32 independent-watchdog timing calculation.
 */

#pragma once

#ifndef MICROHAL_BACKENDS_STM32_WATCHDOG_TIMING_HPP
#define MICROHAL_BACKENDS_STM32_WATCHDOG_TIMING_HPP

#include <array>
#include <cstdint>

namespace microhal::backends::stm32
{

struct iwdg_timing final
{
    std::uint16_t prescaler_divisor{0U};
    std::uint16_t reload{0U};
    bool          valid{false};
};

template<typename Config>
consteval iwdg_timing iwdg_timing_for() noexcept
{
    constexpr std::uint32_t lsi_hz = []
    {
        if constexpr (requires { Config::binding::lsi_hz; })
        {
            return static_cast<std::uint32_t>(Config::binding::lsi_hz);
        }
        return std::uint32_t{32'000U};
    }();
    constexpr std::uint64_t                 requested_ticks = static_cast<std::uint64_t>(Config::timeout_ms) * lsi_hz;
    constexpr std::array<std::uint16_t, 7U> prescalers{4U, 8U, 16U, 32U, 64U, 128U, 256U};
    if constexpr (lsi_hz == 0U || Config::timeout_ms == 0U)
    {
        return {};
    }

    for (const std::uint16_t prescaler : prescalers)
    {
        const std::uint64_t divisor       = static_cast<std::uint64_t>(prescaler) * 1000U;
        const std::uint64_t counter_ticks = requested_ticks / divisor + ((requested_ticks % divisor) != 0U);
        if ((counter_ticks >= 1U) && (counter_ticks <= 4'096U))
        {
            return {prescaler, static_cast<std::uint16_t>(counter_ticks - 1U), true};
        }
    }
    return {};
}

}  // namespace microhal::backends::stm32

#endif  // MICROHAL_BACKENDS_STM32_WATCHDOG_TIMING_HPP
