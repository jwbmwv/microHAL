// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Paired entry points for the STM32F407 vendor-validation build. Keep inputs and error handling equivalent.
#if defined(STM32F407xx)
#include "microhal/adc/adc.hpp"
#include "microhal/gpio/gpio.hpp"
#include "microhal/i2c/i2c.hpp"
#include "microhal/pwm/pwm.hpp"
#include "microhal/spi/spi.hpp"
#include "microhal/timers/timer.hpp"
#include "microhal/uart/uart.hpp"

using namespace microhal;
namespace hal = backends::stm32::hal;
namespace ll  = backends::stm32::ll;

using led     = gpio::pin_config<0, 5, gpio_mode::output>;
using console = uart::port_config<1, 115'200>;
using polled  = uart::port_config<1, 115'200, uart_parity::none, uart_stop_bits::one, false, false, false, false, 1'000,
                                  transfer_mode::polled>;
using spi_bus = spi::master_config<1, 1'000'000>;
using i2c_bus = i2c::master_config<1, 100'000>;
using adc1    = adc::adc_config<1>;
struct tim2
{
    static constexpr std::uintptr_t base_address   = TIM2_BASE;
    static constexpr std::uint32_t  timer_clock_hz = 84'000'000U;
};
struct tim3
{
    static constexpr std::uintptr_t base_address   = TIM3_BASE;
    static constexpr std::uint32_t  timer_clock_hz = 84'000'000U;
};
using waveform        = pwm::pwm_config<2, 1, 20'000, pwm_polarity::active_high, false, tim2>;
using narrow_waveform = pwm::pwm_config<3, 1, 20'000, pwm_polarity::active_high, false, tim3>;
using counter = timers::timer_config<2, tim2::timer_clock_hz, timer_counter_mode::up, timer_clock_source::internal,
                                     false, false, 1, 65'536, tim2>;

extern "C"
{
    void gpio_facade()
    {
        gpio::pin<stm32_ll_tag, led>::set();
    }
    void gpio_direct()
    {
        LL_GPIO_SetOutputPin(GPIOA, LL_GPIO_PIN_5);
    }

    status uart_facade(const std::uint8_t* data, std::uint16_t count)
    {
        return uart::port<stm32_hal_tag, console>::write_blocking({data, count});
    }
    status uart_direct(const std::uint8_t* data, std::uint16_t count)
    {
        return HAL_UART_Transmit(&hal::uart_api::handle<console>(), data, count, console::timeout_ms) == HAL_OK
                   ? status::ok
                   : status::error;
    }

    status polled_uart_facade(const std::uint8_t* data, std::uint16_t count)
    {
        return uart::port<stm32_hal_tag, polled>::write_blocking({data, count});
    }
    status polled_uart_direct(const std::uint8_t* data, std::uint16_t count)
    {
        return serial_mode_api<stm32_hal_tag, peripheral_kind::uart>::write<polled, nullptr>({data, count});
    }

    status spi_facade(const std::uint8_t* data, std::uint16_t count)
    {
        return spi::master<stm32_hal_tag, spi_bus>::write_blocking({data, count});
    }
    status spi_direct(const std::uint8_t* data, std::uint16_t count)
    {
        if (count == 0U)
            return status::ok;
        return hal::spi_api::transfer_status(
            HAL_SPI_Transmit(&hal::spi_api::handle<spi_bus>(), data, count, spi_bus::timeout_ms));
    }

    status i2c_facade(std::uint16_t address, const std::uint8_t* data, std::uint16_t count)
    {
        return i2c::master<stm32_hal_tag, i2c_bus>::write_blocking(address, {data, count});
    }
    status i2c_direct(std::uint16_t address, const std::uint8_t* data, std::uint16_t count)
    {
        if (address > 0x7FU)
            return status::invalid_argument;
        auto& handle = hal::i2c_api::handle<i2c_bus>();
        return hal::i2c_api::transfer_status(
            HAL_I2C_Master_Transmit(&handle, address << 1U, hal::hal_tx_buffer(data), count, i2c_bus::timeout_ms),
            handle);
    }

    status pwm_facade(std::uint16_t duty)
    {
        return pwm::output<stm32_ll_tag, waveform>::set_duty_cycle(duty);
    }
    status pwm_direct(std::uint16_t duty)
    {
        if (duty > 1'000U)
            return status::invalid_argument;
        // A direct CCR1 update must also exclude a concurrent compare claim.
        backends::stm32::timer_cc::irq_guard guard{};
        if ((backends::stm32::timer_cc::compare_claims<TIM2_BASE>.load(std::memory_order_relaxed) & 1U) != 0U)
            return status::error;
        LL_TIM_OC_SetCompareCH1(TIM2, backends::stm32::pwm_compare_value(LL_TIM_GetAutoReload(TIM2), duty));
        return status::ok;
    }

    status pwm16_facade(std::uint16_t duty)
    {
        return pwm::output<stm32_ll_tag, narrow_waveform>::set_duty_cycle(duty);
    }
    status pwm16_direct(std::uint16_t duty)
    {
        if (duty > 1'000U)
            return status::invalid_argument;
        // A direct CCR1 update must also exclude a concurrent compare claim.
        backends::stm32::timer_cc::irq_guard guard{};
        if ((backends::stm32::timer_cc::compare_claims<TIM3_BASE>.load(std::memory_order_relaxed) & 1U) != 0U)
            return status::error;
        const auto          reload  = static_cast<std::uint16_t>(LL_TIM_GetAutoReload(TIM3));
        const std::uint32_t compare = ((reload + 1U) * duty) / 1'000U;
        // TIM3 has a 16-bit CCR: full duty at ARR = 0xFFFF must saturate rather than wrap to 0.
        LL_TIM_OC_SetCompareCH1(TIM3, (compare > 0xFFFFU) ? 0xFFFFU : compare);
        return status::ok;
    }

    result<std::uint16_t> adc_facade(std::uint8_t channel)
    {
        return adc::converter<stm32_ll_tag, adc1>::read_blocking(channel);
    }
    result<std::uint16_t> adc_direct(std::uint8_t channel)
    {
        return ll::adc_api::read_blocking<adc1>(channel);
    }

    std::uint32_t timer_facade()
    {
        return timers::timer<stm32_ll_tag, counter>::counter();
    }
    std::uint32_t timer_direct()
    {
        return LL_TIM_GetCounter(TIM2);
    }
}
#endif
