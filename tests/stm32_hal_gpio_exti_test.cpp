// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Exercises the STM32 HAL GPIO disable_interrupt() path against a HAL GPIO/EXTI fake. The fake HAL_GPIO_DeInit()
// releases an EXTI line only while the de-initialised port still owns it, as the vendor driver does. The backend must
// then restore the configured input, discard a pending flag only once the line is masked, and report the binding's
// disable status.
#include <array>
#include <cstdint>
#include <iostream>

enum GPIO_PinState : std::uint8_t
{
    GPIO_PIN_RESET = 0,
    GPIO_PIN_SET
};

struct GPIO_TypeDef
{
    std::uint8_t                  index;
    std::array<std::uint32_t, 16> mode;
    std::array<std::uint32_t, 16> pull;
    std::uint32_t                 odr;
};
struct GPIO_InitTypeDef
{
    std::uint32_t Pin, Mode, Pull, Speed, Alternate;
};
struct EXTI_TypeDef
{
    std::uint32_t                IMR1, RTSR1, FTSR1, RPR1, FPR1;
    std::array<std::uint8_t, 16> owner;
};

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
inline GPIO_TypeDef gpioa_registers{0U, {}, {}, 0U};
inline GPIO_TypeDef gpiob_registers{1U, {}, {}, 0U};
inline EXTI_TypeDef exti_registers{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
#define GPIOA (&gpioa_registers)
#define GPIOB (&gpiob_registers)
#define EXTI (&exti_registers)
#define EXTI_IMR1_IM0 (1UL << 0U)

inline constexpr auto GPIO_MODE_INPUT     = 0x0U;
inline constexpr auto GPIO_MODE_OUTPUT_PP = 0x1U;
inline constexpr auto GPIO_MODE_AF_PP     = 0x2U;
inline constexpr auto GPIO_MODE_ANALOG    = 0x3U;
// NOLINTBEGIN(cppcoreguidelines-macro-to-enum,cppcoreguidelines-macro-usage,modernize-macro-to-enum) Feature selection
// is evaluated by the preprocessor.
#define GPIO_MODE_IT_RISING 0x10110000U
#define GPIO_MODE_IT_FALLING 0x10210000U
#define GPIO_MODE_IT_RISING_FALLING 0x10310000U
// NOLINTEND(cppcoreguidelines-macro-to-enum,cppcoreguidelines-macro-usage,modernize-macro-to-enum)
inline constexpr auto GPIO_EXTI_MODE_BIT     = 0x10000000U;
inline constexpr auto GPIO_NOPULL            = 0x0U;
inline constexpr auto GPIO_PULLUP            = 0x1U;
inline constexpr auto GPIO_PULLDOWN          = 0x2U;
inline constexpr auto GPIO_SPEED_FREQ_LOW    = 0x0U;
inline constexpr auto GPIO_SPEED_FREQ_MEDIUM = 0x1U;
inline constexpr auto GPIO_SPEED_FREQ_HIGH   = 0x2U;
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define GPIO_SPEED_FREQ_VERY_HIGH 0x3U

// Like the U5 macro: clears both edge-pending flags of the line.
// Match the SDK
// macro interface used by the driver.
// NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,cppcoreguidelines-macro-usage)
#define __HAL_GPIO_EXTI_CLEAR_IT(line) (EXTI->RPR1 &= ~(line), EXTI->FPR1 &= ~(line))

namespace fake
{
// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
inline int deinit_calls{};
}  // namespace fake

inline void HAL_GPIO_Init(GPIO_TypeDef* port, const GPIO_InitTypeDef* init)
{
    for (std::uint32_t pin = 0U; pin < 16U; ++pin)
    {
        const std::uint32_t line = 1UL << pin;
        if ((init->Pin & line) == 0U)
        {
            continue;
        }
        port->mode.at(pin) = init->Mode;
        port->pull.at(pin) = init->Pull;
        if ((init->Mode & GPIO_EXTI_MODE_BIT) != 0U)
        {
            EXTI->owner.at(pin) = port->index;
            EXTI->IMR1          = EXTI->IMR1 | line;
            EXTI->RTSR1         = (init->Mode != GPIO_MODE_IT_FALLING) ? (EXTI->RTSR1 | line) : (EXTI->RTSR1 & ~line);
            EXTI->FTSR1         = (init->Mode != GPIO_MODE_IT_RISING) ? (EXTI->FTSR1 | line) : (EXTI->FTSR1 & ~line);
        }
    }
}

inline void HAL_GPIO_DeInit(GPIO_TypeDef* port, const std::uint32_t pins)
{
    ++fake::deinit_calls;
    for (std::uint32_t pin = 0U; pin < 16U; ++pin)
    {
        const std::uint32_t line = 1UL << pin;
        if ((pins & line) == 0U)
        {
            continue;
        }
        if (EXTI->owner.at(pin) == port->index)
        {
            EXTI->IMR1          = EXTI->IMR1 & ~line;
            EXTI->RTSR1         = EXTI->RTSR1 & ~line;
            EXTI->FTSR1         = EXTI->FTSR1 & ~line;
            EXTI->owner.at(pin) = 0U;
        }
        port->mode.at(pin) = GPIO_MODE_ANALOG;
        port->pull.at(pin) = GPIO_NOPULL;
    }
}

inline void HAL_GPIO_WritePin(GPIO_TypeDef* port, const std::uint16_t pin, const GPIO_PinState state)
{
    port->odr = (state == GPIO_PIN_SET) ? (port->odr | pin) : (port->odr & ~static_cast<std::uint32_t>(pin));
}
inline GPIO_PinState HAL_GPIO_ReadPin(const GPIO_TypeDef* port, const std::uint16_t pin)
{
    return ((port->odr & pin) != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;
}
inline void HAL_GPIO_TogglePin(GPIO_TypeDef* port, const std::uint16_t pin)
{
    port->odr = port->odr ^ pin;
}

#include "microhal/backends/stm32/hal/traits.hpp"

namespace
{
using microhal::status;
using gpio = microhal::backends::stm32::hal::gpio_api;

// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
int failures = 0;

void check(const bool condition, const char* message)
{
    if (!condition)
    {
        std::cout << "FAIL: " << message << '\n';
        ++failures;
    }
}

void on_edge() noexcept {}

template<std::uint8_t Port, status DisableResult>
struct hooked_binding final
{
    static constexpr std::uint8_t port_index{Port};
    static constexpr std::uint8_t pin_index{1U};
    static inline int             disable_calls{};
    template<auto Handler>
    static void enable_interrupt() noexcept
    {
        (void)Handler;
    }
    static status disable_interrupt() noexcept
    {
        ++disable_calls;
        return DisableResult;
    }
};

struct hookless_binding final
{
    static constexpr std::uint8_t port_index{0U};
    static constexpr std::uint8_t pin_index{1U};
    template<auto Handler>
    static void enable_interrupt() noexcept
    {
        (void)Handler;
    }
};

template<typename Binding>
struct edge_pin final
{
    using binding = Binding;
    static constexpr microhal::gpio_mode              mode{microhal::gpio_mode::input};
    static constexpr microhal::gpio_pull              pull{microhal::gpio_pull::up};
    static constexpr microhal::gpio_speed             speed{microhal::gpio_speed::low};
    static constexpr microhal::gpio_interrupt_trigger interrupt_trigger{microhal::gpio_interrupt_trigger::both};
};

using pa1              = edge_pin<hooked_binding<0U, status::ok>>;
using pb1              = edge_pin<hooked_binding<1U, status::ok>>;
using pa1_failing_hook = edge_pin<hooked_binding<0U, status::error>>;
using pa1_hookless     = edge_pin<hookless_binding>;

constexpr std::uint32_t line1 = 1UL << 1U;

void reset()
{
    gpioa_registers    = GPIO_TypeDef{0U, {}, {}, 0U};
    gpiob_registers    = GPIO_TypeDef{1U, {}, {}, 0U};
    exti_registers     = EXTI_TypeDef{};
    fake::deinit_calls = 0;
}

void owned_line_is_released()
{
    reset();
    gpio::enable_interrupt<pa1, &on_edge>();
    check((EXTI->IMR1 & line1) != 0U, "enable_interrupt unmasks the line");
    EXTI->RPR1 = line1;
    EXTI->FPR1 = line1;

    check(gpio::disable_interrupt<pa1>() == status::ok, "disable reports ok");
    check(fake::deinit_calls == 1, "disable de-initialises the pin once");
    check((EXTI->IMR1 & line1) == 0U, "owned line is masked");
    check(((EXTI->RTSR1 | EXTI->FTSR1) & line1) == 0U, "owned line triggers are cleared");
    check(((EXTI->RPR1 | EXTI->FPR1) & line1) == 0U, "latched pending flags are discarded once masked");
    check(GPIOA->mode[1] == GPIO_MODE_INPUT && GPIOA->pull[1] == GPIO_PULLUP,
          "pin is restored to its configured input");
    check(hooked_binding<0U, status::ok>::disable_calls == 1, "binding disable hook runs");

    check(gpio::disable_interrupt<pa1>() == status::ok, "disabling twice is harmless");
    check(GPIOA->mode[1] == GPIO_MODE_INPUT, "second disable keeps the configured input");
}

void line_claimed_by_another_port_keeps_working()
{
    reset();
    gpio::enable_interrupt<pa1, &on_edge>();
    gpio::enable_interrupt<pb1, &on_edge>();
    check(EXTI->owner[1] == 1U, "port B now owns EXTI line 1");
    EXTI->RPR1 = line1;

    check(gpio::disable_interrupt<pa1>() == status::ok, "disabling the displaced pin reports ok");
    check((EXTI->IMR1 & line1) != 0U, "line owned by port B stays unmasked");
    check(((EXTI->RTSR1 & EXTI->FTSR1) & line1) != 0U, "port B triggers are preserved");
    check((EXTI->RPR1 & line1) != 0U, "port B's pending edge is not discarded");
    check(GPIOA->mode[1] == GPIO_MODE_INPUT, "displaced pin is still restored to its configured input");
    check(GPIOB->mode[1] == GPIO_MODE_IT_RISING_FALLING, "port B pin keeps its interrupt mode");
}

void binding_status_is_reported()
{
    reset();
    gpio::enable_interrupt<pa1_failing_hook, &on_edge>();
    check(gpio::disable_interrupt<pa1_failing_hook>() == status::error, "binding disable failure is propagated");
    check((EXTI->IMR1 & line1) == 0U, "line is released before the binding hook reports failure");

    reset();
    gpio::enable_interrupt<pa1_hookless, &on_edge>();
    check(gpio::disable_interrupt<pa1_hookless>() == status::ok, "binding without a disable hook reports ok");
    check((EXTI->IMR1 & line1) == 0U, "hookless binding still releases the line");
}
}  // namespace

int main()
{
    owned_line_is_released();
    line_claimed_by_another_port_keeps_working();
    binding_status_is_reported();
    if (failures != 0)
    {
        std::cout << "" << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "stm32 HAL GPIO EXTI disable: all checks passed\n";
    return 0;
}
