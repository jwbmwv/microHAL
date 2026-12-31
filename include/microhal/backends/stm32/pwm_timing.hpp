// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file pwm_timing.hpp
 * @brief STM32 timer PWM compare-value calculation shared by the HAL and LL backends.
 */

#pragma once

#ifndef MICROHAL_BACKENDS_STM32_PWM_TIMING_HPP
#define MICROHAL_BACKENDS_STM32_PWM_TIMING_HPP

#include <cstdint>

namespace microhal::backends::stm32
{

/**
 * @brief Converts a duty cycle to a capture/compare value for a timer with the given auto-reload value.
 * @param[in] auto_reload Timer auto-reload register value (period - 1); may span the full 32-bit range.
 * @param[in] duty_permille Duty cycle in permille; callers validate the 0-1000 range.
 * @return `(auto_reload + 1) * duty_permille / 1000`, computed without overflow and saturated to 32 bits.
 */
[[nodiscard]] constexpr std::uint32_t pwm_compare_value(const std::uint32_t auto_reload,
                                                        const std::uint16_t duty_permille) noexcept
{
    std::uint32_t whole_ticks = 0U;
    std::uint32_t remainder   = auto_reload;
    // Use the live reload, not the initial period: only split the product if it might overflow.
    if (auto_reload >= UINT32_MAX / 1'000U) [[unlikely]]
    {
        if (auto_reload == UINT32_MAX && duty_permille == 1'000U)
        {
            return UINT32_MAX;
        }
        whole_ticks = (auto_reload / 1'000U) * duty_permille;
        remainder   = auto_reload % 1'000U;
    }
    return whole_ticks + ((remainder + 1U) * duty_permille) / 1'000U;
}

}  // namespace microhal::backends::stm32

#endif  // MICROHAL_BACKENDS_STM32_PWM_TIMING_HPP
