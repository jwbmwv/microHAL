// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file stm32_pwm_motor_control.cpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

// STM32 PWM Motor Control Example
// Demonstrates: Edge-aligned PWM output, alternate-function pin muxing, soft-start ramp

#include "microhal/gpio/gpio.hpp"
#include "microhal/pwm/pwm.hpp"
#include "microhal/timers/timer.hpp"
#include <cstdint>

namespace
{

using backend = microhal::stm32_hal_tag;

// Board binding: the STM32 backends take the register block from `binding::base_address`.
// This is TIM1 on the STM32F407 (RM0090 memory map, APB2 base 0x40010000).
struct tim1_binding final
{
    [[maybe_unused]] static constexpr std::uintptr_t base_address{0x40010000U};
    [[maybe_unused]] static constexpr std::uint32_t  timer_clock_hz{84'000'000U};
};

constexpr std::uint32_t timer_clock_hz   = 84'000'000U;  // TIM1 input clock, owned by board clock setup
constexpr std::uint32_t pwm_frequency_hz = 20'000U;

// Timer period is expressed in counter ticks; hardware auto-reload is programmed to period - 1.
using timer_cfg = microhal::timers::timer_config<1U, timer_clock_hz, microhal::timer_counter_mode::up,
                                                 microhal::timer_clock_source::internal, false, false, 0U,
                                                 timer_clock_hz / pwm_frequency_hz, tim1_binding>;

using pwm_cfg =
    microhal::pwm::pwm_config<1U, 1U, pwm_frequency_hz, microhal::pwm_polarity::active_high, false, tim1_binding>;

// GPIO: TIM1_CH1 (PA8), TIM1_CH1N (PA7) - alternate-function outputs for the power stage
using pwm_high_side = microhal::gpio::pin_config<0U, 8U, microhal::gpio_mode::alternate, microhal::gpio_pull::none,
                                                 microhal::gpio_speed::very_high, 1U>;  // AF1

using pwm_low_side = microhal::gpio::pin_config<0U, 7U, microhal::gpio_mode::alternate, microhal::gpio_pull::none,
                                                microhal::gpio_speed::very_high, 1U>;  // AF1

// Motor control state
struct motor_controller
{
    std::uint16_t target_duty  = 0U;  // Target duty cycle (0-1000 permille)
    std::uint16_t current_duty = 0U;  // Current duty cycle
    std::uint16_t ramp_rate    = 5U;  // Duty cycle change per update (permille)
    bool          running      = false;

    enum class direction : std::uint8_t
    {
        forward,
        reverse,
        brake
    };

    direction motor_direction = direction::forward;
};

// Soft-start ramp function (call periodically, e.g., from timer ISR)
[[nodiscard]] microhal::status update_motor_pwm(motor_controller& motor) noexcept
{
    if (!motor.running)
    {
        motor.current_duty = 0U;
        return microhal::pwm::output<backend, pwm_cfg>::set_duty_cycle(0U);
    }

    // Ramp current duty toward target
    if (motor.current_duty < motor.target_duty)
    {
        motor.current_duty += motor.ramp_rate;
        if (motor.current_duty > motor.target_duty)
        {
            motor.current_duty = motor.target_duty;
        }
    }
    else if (motor.current_duty > motor.target_duty)
    {
        motor.current_duty -= motor.ramp_rate;
        if (motor.current_duty < motor.target_duty)
        {
            motor.current_duty = motor.target_duty;
        }
    }

    // Update PWM output
    return microhal::pwm::output<backend, pwm_cfg>::set_duty_cycle(motor.current_duty);
}

// Motor control API
void set_motor_speed(motor_controller& motor, const std::uint16_t speed_permille) noexcept
{
    motor.target_duty = (speed_permille > 1000U) ? 1000U : speed_permille;
}

[[nodiscard]] microhal::status start_motor(motor_controller& motor) noexcept
{
    motor.running = true;
    return microhal::pwm::output<backend, pwm_cfg>::start();
}

[[nodiscard]] microhal::status stop_motor(motor_controller& motor) noexcept
{
    motor.running      = false;
    motor.target_duty  = 0U;
    motor.current_duty = 0U;
    return microhal::pwm::output<backend, pwm_cfg>::stop();
}

[[maybe_unused]] [[nodiscard]] microhal::status emergency_brake(motor_controller& motor) noexcept
{
    // Immediate stop without soft-stop ramp. The duty cycle is forced to zero first so the bridge is
    // already idle even if stopping the timer fails.
    motor.running      = false;
    motor.target_duty  = 0U;
    motor.current_duty = 0U;

    const microhal::status duty_status = microhal::pwm::output<backend, pwm_cfg>::set_duty_cycle(0U);
    const microhal::status stop_status = microhal::pwm::output<backend, pwm_cfg>::stop();

    return microhal::is_ok(duty_status) ? stop_status : duty_status;
}

}  // namespace

int main()
{
    motor_controller motor{};
    // Compile-time validation
    static_assert(microhal::PwmConcept<backend, pwm_cfg>);
    static_assert(microhal::TimerConcept<backend, timer_cfg>);

    // Configure GPIO pins for PWM output
    if (!microhal::is_ok(microhal::gpio::pin<backend, pwm_high_side>::configure()) ||
        !microhal::is_ok(microhal::gpio::pin<backend, pwm_low_side>::configure()))
    {
        return 1;
    }

    // Initialize timer and PWM
    if (!microhal::is_ok(microhal::timers::timer<backend, timer_cfg>::initialize()) ||
        !microhal::is_ok(microhal::pwm::output<backend, pwm_cfg>::initialize()))
    {
        return 1;
    }

    // Set initial duty cycle to 0%
    if (!microhal::is_ok(microhal::pwm::output<backend, pwm_cfg>::set_duty_cycle(0U)))
    {
        return 1;
    }

    // Example motor control sequence
    if (!microhal::is_ok(start_motor(motor)))
    {
        return 1;
    }

    // Ramp to 30% speed over time
    set_motor_speed(motor, 300U);  // 30%

    // Simulate periodic update loop (typically called from timer ISR at 1-10 kHz)
    for (std::uint32_t i = 0U; i < 1000U; ++i)
    {
        if (!microhal::is_ok(update_motor_pwm(motor)))
        {
            (void)emergency_brake(motor);
            return 1;
        }

        // Simulate delay (replace with actual timer interrupt)
        for (std::uint32_t delay = 0U; delay < 10000U; ++delay)
        {
        }
    }

    // Ramp to 70% speed
    set_motor_speed(motor, 700U);  // 70%

    for (std::uint32_t i = 0U; i < 1000U; ++i)
    {
        if (!microhal::is_ok(update_motor_pwm(motor)))
        {
            (void)emergency_brake(motor);
            return 1;
        }
        for (std::uint32_t delay = 0U; delay < 10000U; ++delay)
        {
        }
    }

    // Soft stop
    set_motor_speed(motor, 0U);

    for (std::uint32_t i = 0U; i < 1000U; ++i)
    {
        if (!microhal::is_ok(update_motor_pwm(motor)))
        {
            (void)emergency_brake(motor);
            return 1;
        }
        for (std::uint32_t delay = 0U; delay < 10000U; ++delay)
        {
        }
    }

    return microhal::is_ok(stop_motor(motor)) ? 0 : 1;
}
