// SPDX-License-Identifier: Apache-2.0
/**
 * @file pwm_timing.hpp
 * @brief STM32 timer PWM compare-value calculation shared by the HAL and LL backends.
 */

#pragma once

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
  const std::uint64_t ticks = ((static_cast<std::uint64_t>(auto_reload) + 1U) * duty_permille) / 1000U;
  return (ticks > 0xFFFF'FFFFU) ? 0xFFFF'FFFFU : static_cast<std::uint32_t>(ticks);
}

} // namespace microhal::backends::stm32
