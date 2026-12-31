// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file traits.hpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#pragma once

#ifndef MICROHAL_BACKENDS_ZEPHYR_TRAITS_HPP
#define MICROHAL_BACKENDS_ZEPHYR_TRAITS_HPP

#include <algorithm>
#include <array>
#include <atomic>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

// Zephyr RTOS driver includes - conditional compilation when building for Zephyr
#if defined(__ZEPHYR__) || defined(CONFIG_ZEPHYR_KERNEL)
#include <cstring>
#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/clock_control.h>
#include <zephyr/drivers/counter.h>
#include <zephyr/drivers/dac.h>
#include <zephyr/drivers/dma.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/i2s.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/rtc.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/drivers/uart.h>
#if __has_include(<zephyr/usb/usb_device.h>)
#include <zephyr/usb/usb_device.h>
#elif __has_include(<zephyr/drivers/usb/usb_device.h>)
#include <zephyr/drivers/usb/usb_device.h>
#endif
#include <zephyr/drivers/watchdog.h>
#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/sys/crc.h>
#if __has_include(<zephyr/random/random.h>)
#include <zephyr/random/random.h>
#elif __has_include(<zephyr/sys/rand32.h>)
#include <zephyr/sys/rand32.h>
#endif
#include <zephyr/sys/util.h>
#endif

#include "microhal/core/traits.hpp"

namespace microhal::backends::zephyr
{

#if defined(__ZEPHYR__) || defined(CONFIG_ZEPHYR_KERNEL)
/// @brief Maps a Zephyr driver return code to a microHAL operation status.
inline status driver_status(int rc) noexcept
{
    switch (rc)
    {
    case 0:
        return status::ok;
    case -ETIMEDOUT:
    case -EAGAIN:
        return status::timeout;
    case -EBUSY:
        return status::busy;
    case -EINVAL:
        return status::invalid_argument;
    case -ENOTSUP:
    case -ENOSYS:
        return status::unsupported;
    case -EIO:
    case -ENXIO:
        return status::io_error;
    default:
        return status::error;
    }
}

/// @brief Resolves the device from the board binding.
template<typename Binding>
static auto device_from_binding() noexcept -> const struct device*
{
    if constexpr (requires { Binding::device; })
    {
        return Binding::device;
    }
    else
    {
        return nullptr;
    }
}

/// @brief Resolves the device selected by the configuration.
template<typename Config>
static auto device_from_config() noexcept -> const struct device*
{
    if constexpr (requires { typename Config::binding; })
    {
        return device_from_binding<typename Config::binding>();
    }
    else if constexpr (requires { Config::device; })
    {
        return Config::device;
    }
    else
    {
        return nullptr;
    }
}
#endif

#if defined(CONFIG_GPIO)
/// @brief Converts the GPIO configuration to Zephyr flags.
consteval gpio_flags_t zephyr_gpio_flags(const gpio_mode mode, const gpio_pull pull) noexcept
{
    gpio_flags_t flags = 0U;
    switch (mode)
    {
    case gpio_mode::input:
        flags |= GPIO_INPUT;
        break;
    case gpio_mode::output:
        flags |= GPIO_OUTPUT;
        break;
    default:
        flags |= GPIO_INPUT;
        break;
    }

    switch (pull)
    {
    case gpio_pull::up:
        flags |= GPIO_PULL_UP;
        break;
    case gpio_pull::down:
        flags |= GPIO_PULL_DOWN;
        break;
    default:
        break;
    }

    return flags;
}

/// @brief Converts the GPIO interrupt configuration to Zephyr flags.
consteval gpio_flags_t zephyr_gpio_interrupt_flags(const gpio_interrupt_trigger trigger) noexcept
{
    switch (trigger)
    {
    case gpio_interrupt_trigger::rising:
        return GPIO_INT_EDGE_RISING;
    case gpio_interrupt_trigger::falling:
        return GPIO_INT_EDGE_FALLING;
    case gpio_interrupt_trigger::both:
        return GPIO_INT_EDGE_BOTH;
    case gpio_interrupt_trigger::none:
    default:
        return GPIO_INT_DISABLE;
    }
}

/// @brief Resolves the GPIO specification from the configuration.
template<typename PinConfig>
static auto gpio_spec_from_config() noexcept -> const struct gpio_dt_spec*
{
    if constexpr (requires { typename PinConfig::binding; })
    {
        if constexpr (requires { PinConfig::binding::spec; })
        {
            return &PinConfig::binding::spec;
        }
    }
    return nullptr;
}

/// @brief Zephyr callback registration owned by one GPIO pin configuration.
template<typename PinConfig>
struct gpio_interrupt_state final
{
    static inline gpio_callback callback{};
    static inline bool          registered{false};

    /// @brief Retains registration on removal failure so disable_interrupt() can retry.
    static status remove_callback(const struct device* port) noexcept
    {
        if (!registered)
            return status::ok;
        const int rc = gpio_remove_callback(port, &callback);
        if (rc == 0)
            registered = false;
        return driver_status(rc);
    }
};

/// @brief Forwards a Zephyr GPIO callback to a native, status-taking, or nullary microHAL handler.
template<auto Handler>
void gpio_interrupt_trampoline(const struct device* port, struct gpio_callback* callback,
                               const gpio_port_pins_t pins) noexcept
{
    if constexpr (requires { Handler(port, callback, pins); })
    {
        Handler(port, callback, pins);
    }
    else if constexpr (requires { Handler(status::ok); })
    {
        Handler(status::ok);
    }
    else if constexpr (requires { Handler(); })
    {
        Handler();
    }
    else
    {
        static_assert(dependent_false_v<decltype(Handler)>,
                      "microHAL: Zephyr GPIO handlers must accept (), (microhal::status), or "
                      "(const device*, gpio_callback*, gpio_port_pins_t).");
    }
}
#endif

#if defined(CONFIG_SPI)
/// @brief Builds the SPI driver configuration.
template<typename Config>
static auto spi_config_from_config() noexcept -> const struct spi_config*
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::spi_config; })
        {
            return &Config::binding::spi_config;
        }
        else if constexpr (requires { Config::binding::config; })
        {
            return &Config::binding::config;
        }
    }
    else if constexpr (requires { Config::spi_config; })
    {
        return &Config::spi_config;
    }

    return nullptr;
}
#endif

#if defined(CONFIG_COUNTER)
/// @brief Returns the stored epoch value in seconds for the configured RTC.
template<typename Config>
static auto rtc_epoch_seconds() noexcept -> std::uint32_t&
{
    static std::uint32_t seconds = 0U;
    return seconds;
}

/// @brief Returns the stored epoch tick count for the configured RTC.
template<typename Config>
static auto rtc_epoch_ticks() noexcept -> std::uint32_t&
{
    static std::uint32_t ticks = 0U;
    return ticks;
}

/// @brief Capture/compare ownership shared by all descriptions of the same one-based channel on a timer.
template<typename Config, std::uint8_t ChannelIndex>
struct timer_channel_state final
{
    static inline std::atomic<std::uint32_t>            captured_ticks{0U};
    static inline std::atomic<counter_alarm_callback_t> compare_callback{nullptr};
    static inline std::atomic<bool>                     capture_enabled{false};
    static inline atomic_ptr_t                          pending_alarm{nullptr};
    static inline std::uintptr_t                        generation{};

    static bool enabled() noexcept { return capture_enabled.load() || compare_callback.load() != nullptr; }

    // Counter driver calls are not thread-safe. Never spin if an ISR preempts an update.
    struct compare_guard final
    {
        static inline atomic_t active{ATOMIC_INIT(0)};
        const bool             acquired{atomic_cas(&active, 0, 1)};

        ~compare_guard()
        {
            if (acquired)
                atomic_clear(&active);
        }
    };

    /// @brief Cancels only a pending microHAL alarm. The caller holds compare_guard.
    static int cancel_alarm(const struct device* dev) noexcept
    {
        if (atomic_ptr_get(&pending_alarm) == nullptr)
            return 0;
        const int rc = counter_cancel_channel_alarm(dev, static_cast<std::uint8_t>(ChannelIndex - 1U));
        if (rc == 0)
            atomic_ptr_clear(&pending_alarm);
        return rc;
    }
};

/// @brief Forwards a timer capture/compare event to a status-taking or nullary microHAL handler.
template<auto Handler>
void notify_timer_event() noexcept
{
    if constexpr (requires { Handler(status::ok); })
    {
        Handler(status::ok);
    }
    else if constexpr (requires { Handler(); })
    {
        Handler();
    }
    else
    {
        static_assert(dependent_false_v<decltype(Handler)>,
                      "microHAL: Zephyr timer capture/compare handlers must accept () or (microhal::status).");
    }
}

/// @brief Retires only this one-shot before the handler can re-arm the channel.
template<typename Config, std::uint8_t ChannelIndex, auto Handler>
void timer_compare_trampoline(const struct device*, std::uint8_t, std::uint32_t, void* alarm_id) noexcept
{
    using state = timer_channel_state<Config, ChannelIndex>;
    if (alarm_id != nullptr && atomic_ptr_cas(&state::pending_alarm, alarm_id, nullptr))
        notify_timer_event<Handler>();
}

#if defined(CONFIG_COUNTER_CAPTURE)
/// @brief Counter capture callback that latches the captured ticks before notifying the handler.
template<typename Config, std::uint8_t ChannelIndex, auto Handler>
void timer_capture_trampoline(const struct device*, std::uint8_t, counter_capture_flags_t, const std::uint32_t ticks,
                              void*) noexcept
{
    timer_channel_state<Config, ChannelIndex>::captured_ticks.store(ticks, std::memory_order_relaxed);
    notify_timer_event<Handler>();
}
#endif
#endif

#if defined(CONFIG_CAN)
/// @brief Resolves the CAN receive message queue from the configuration.
template<typename Config>
static auto can_rx_msgq_from_config() noexcept -> struct k_msgq*
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::rx_msgq; })
        {
            return &Config::binding::rx_msgq;
        }
    }
    else if constexpr (requires { Config::rx_msgq; })
    {
        return &Config::rx_msgq;
    }

    return nullptr;
}

/// @brief Returns the backend handle for the configured CAN filter.
template<typename Config>
static auto can_filter_handle() noexcept -> int&
{
    static int handle = -1;
    return handle;
}
#endif

#if defined(CONFIG_ADC)
/// @brief Returns the ADC resolution in bits for the selected configuration.
template<typename Config>
consteval std::uint8_t adc_resolution_bits() noexcept
{
    if constexpr (requires { Config::resolution; })
    {
        return static_cast<std::uint8_t>(Config::resolution);
    }
    return 12U;
}

/// @brief Selects the ADC oversampling setting from the configuration.
template<typename Config>
consteval std::uint8_t adc_oversampling() noexcept
{
    if constexpr (requires { Config::oversampling; })
    {
        return static_cast<std::uint8_t>(Config::oversampling);
    }
    return 0U;
}

/// @brief Selects the default ADC channel from the configuration.
template<typename Config>
consteval std::uint8_t adc_default_channel() noexcept
{
    if constexpr (requires { Config::channel; })
    {
        return static_cast<std::uint8_t>(Config::channel);
    }
    return 0U;
}

/// @brief Builds the ADC channel configuration from the selected configuration.
template<typename Config>
static auto adc_channel_config_from_config() noexcept -> const struct adc_channel_cfg*
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::channel_cfg; })
        {
            return &Config::binding::channel_cfg;
        }
    }
    else if constexpr (requires { Config::channel_cfg; })
    {
        return &Config::channel_cfg;
    }

    return nullptr;
}
#endif

#if defined(CONFIG_DAC)
/// @brief Returns the configured DAC channel index.
template<typename Config>
consteval std::uint8_t dac_channel_index() noexcept
{
    if constexpr (requires { Config::channel; })
    {
        return static_cast<std::uint8_t>(Config::channel);
    }
    return 0U;
}
#endif

#if defined(CONFIG_NET_L2_ETHERNET)
/// @brief Resolves the Ethernet interface from the configuration.
template<typename Config>
static auto ethernet_iface_from_config() noexcept -> struct net_if*
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::iface; })
        {
            return Config::binding::iface;
        }
    }
    else if constexpr (requires { Config::iface; })
    {
        return Config::iface;
    }

    return net_if_get_default();
}
#endif

#if defined(CONFIG_SDHC) || defined(CONFIG_DISK_ACCESS)
/// @brief Resolves the SD disk name from the configuration.
template<typename Config>
static auto sd_disk_name_from_config() noexcept -> const char*
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::disk_name; })
        {
            return Config::binding::disk_name;
        }
    }
    else if constexpr (requires { Config::disk_name; })
    {
        return Config::disk_name;
    }

    return "SD";
}

/// @brief Returns the selected SD block size in bytes.
template<typename Config>
consteval std::uint32_t sd_block_size_bytes() noexcept
{
    if constexpr (requires { Config::block_size_bytes; })
    {
        return Config::block_size_bytes;
    }
    else if constexpr (requires { Config::block_size; })
    {
        return Config::block_size;
    }
    return 512U;
}
#endif

#if defined(CONFIG_CLOCK_CONTROL)
/// @brief Resolves the clock subsystem from the configuration.
template<typename Config>
static auto clock_subsys_from_config() noexcept -> clock_control_subsys_t
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::subsys; })
        {
            return static_cast<clock_control_subsys_t>(Config::binding::subsys);
        }
    }
    else if constexpr (requires { Config::subsys; })
    {
        return static_cast<clock_control_subsys_t>(Config::subsys);
    }
    return nullptr;
}
#endif

#if defined(CONFIG_DMA)
/// @brief Returns the DMA channel index selected by the configuration.
template<typename Config>
consteval std::uint32_t dma_channel_index() noexcept
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::channel; })
        {
            return Config::binding::channel;
        }
    }
    else if constexpr (requires { Config::channel; })
    {
        return Config::channel;
    }

    return 0U;
}
#endif

#if defined(CONFIG_PWM)
/// @brief Resolves the PWM specification from the configuration.
template<typename Config>
static auto pwm_spec_from_config() noexcept -> const struct pwm_dt_spec*
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::spec; })
        {
            return &Config::binding::spec;
        }
    }
    else if constexpr (requires { Config::spec; })
    {
        return &Config::spec;
    }

    return nullptr;
}
#endif

#if defined(CONFIG_WATCHDOG)
/// @brief Zephyr watchdog channel and start state owned by one watchdog configuration.
struct watchdog_state final
{
    int  channel{-1};
    bool started{false};
};

/// @brief Returns the watchdog state associated with the configuration.
template<typename Config>
inline auto watchdog_state_for() noexcept -> watchdog_state&
{
    static watchdog_state state{};
    return state;
}

/// @brief Resolves optional `wdt_setup()` options such as `WDT_OPT_PAUSE_HALTED_BY_DBG`; defaults to none.
template<typename Config>
consteval std::uint8_t watchdog_setup_options() noexcept
{
    if constexpr (requires { Config::binding::setup_options; })
    {
        return static_cast<std::uint8_t>(Config::binding::setup_options);
    }
    else if constexpr (requires { Config::setup_options; })
    {
        return static_cast<std::uint8_t>(Config::setup_options);
    }
    else
    {
        return 0U;
    }
}
#endif

#if defined(CONFIG_I2S)
/// @brief Builds the I2S transmit configuration.
template<typename Config>
static auto i2s_tx_config_from_config() noexcept -> const struct i2s_config*
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::tx_config; })
        {
            return &Config::binding::tx_config;
        }
        else if constexpr (requires { Config::binding::config; })
        {
            return &Config::binding::config;
        }
    }
    else if constexpr (requires { Config::tx_config; })
    {
        return &Config::tx_config;
    }
    else if constexpr (requires { Config::config; })
    {
        return &Config::config;
    }

    return nullptr;
}

/// @brief Builds the I2S receive configuration.
template<typename Config>
static auto i2s_rx_config_from_config() noexcept -> const struct i2s_config*
{
    if constexpr (requires { typename Config::binding; })
    {
        if constexpr (requires { Config::binding::rx_config; })
        {
            return &Config::binding::rx_config;
        }
        else if constexpr (requires { Config::binding::config; })
        {
            return &Config::binding::config;
        }
    }
    else if constexpr (requires { Config::rx_config; })
    {
        return &Config::rx_config;
    }
    else if constexpr (requires { Config::config; })
    {
        return &Config::config;
    }

    return nullptr;
}
#endif

struct gpio_api final
{
    /// @brief Configures the selected backend resource.
    template<typename PinConfig>
    static status configure() noexcept
    {
#if defined(CONFIG_GPIO)
        const auto* spec = gpio_spec_from_config<PinConfig>();
        if ((spec == nullptr) || !device_is_ready(spec->port))
        {
            return status::error;
        }

        return driver_status(gpio_pin_configure(spec->port, spec->pin,
                                                spec->dt_flags | zephyr_gpio_flags(PinConfig::mode, PinConfig::pull)));
#else
        (void)sizeof(PinConfig);
        return status::unsupported;
#endif
    }

    /// @brief Writes data using the configured backend.
    template<typename PinConfig>
    static status write(const bool level) noexcept
    {
#if defined(CONFIG_GPIO)
        const auto* spec = gpio_spec_from_config<PinConfig>();
        if ((spec == nullptr) || !device_is_ready(spec->port))
        {
            return status::error;
        }

        return driver_status(gpio_pin_set(spec->port, spec->pin, level ? 1 : 0));
#else
        (void)level;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::gpio::pin::read
    template<typename PinConfig>
    static bool read() noexcept
    {
#if defined(CONFIG_GPIO)
        const auto* spec = gpio_spec_from_config<PinConfig>();
        if ((spec == nullptr) || !device_is_ready(spec->port))
        {
            return false;
        }

        return gpio_pin_get(spec->port, spec->pin) > 0;
#else
        return false;
#endif
    }

    /// @copybrief microhal::gpio::pin::toggle
    template<typename PinConfig>
    static status toggle() noexcept
    {
#if defined(CONFIG_GPIO)
        const auto* spec = gpio_spec_from_config<PinConfig>();
        if ((spec == nullptr) || !device_is_ready(spec->port))
        {
            return status::error;
        }

        return driver_status(gpio_pin_toggle(spec->port, spec->pin));
#else
        (void)sizeof(PinConfig);
        return status::unsupported;
#endif
    }

    /// @brief Registers @p Handler for the pin and enables the configured trigger, replacing a prior handler.
    template<typename PinConfig, auto Handler>
    static status enable_interrupt() noexcept
    {
#if defined(CONFIG_GPIO)
        if constexpr (PinConfig::interrupt_trigger == gpio_interrupt_trigger::none)
        {
            return status::invalid_argument;
        }
        else
        {
            const auto* spec = gpio_spec_from_config<PinConfig>();
            if ((spec == nullptr) || !device_is_ready(spec->port))
            {
                return status::error;
            }

            using state = gpio_interrupt_state<PinConfig>;
            if (state::registered)
            {
                const status disabled = disable_interrupt<PinConfig>();
                if (disabled != status::ok)
                {
                    return disabled;
                }
            }

            // Register before enabling so the first edge after enabling is delivered.
            gpio_init_callback(&state::callback, gpio_interrupt_trampoline<Handler>,
                               static_cast<gpio_port_pins_t>(BIT(spec->pin)));
            const int added = gpio_add_callback(spec->port, &state::callback);
            if (added != 0)
            {
                return driver_status(added);
            }
            state::registered = true;

            const int enabled = gpio_pin_interrupt_configure(spec->port, spec->pin,
                                                             zephyr_gpio_interrupt_flags(PinConfig::interrupt_trigger));
            if (enabled != 0)
            {
                const status removed = state::remove_callback(spec->port);
                return removed == status::ok ? driver_status(enabled) : removed;
            }
            return status::ok;
        }
#else
        (void)sizeof(PinConfig);
        return status::unsupported;
#endif
    }

    /// @brief Disables the pin interrupt and unregisters the handler installed by @ref enable_interrupt.
    template<typename PinConfig>
    static status disable_interrupt() noexcept
    {
#if defined(CONFIG_GPIO)
        if (!gpio_interrupt_state<PinConfig>::registered)
        {
            return status::ok;
        }
        const auto* spec = gpio_spec_from_config<PinConfig>();
        if ((spec == nullptr) || !device_is_ready(spec->port))
        {
            return status::error;
        }

        const int disabled = gpio_pin_interrupt_configure(spec->port, spec->pin, GPIO_INT_DISABLE);
        if (disabled != 0)
        {
            return driver_status(disabled);
        }

        return gpio_interrupt_state<PinConfig>::remove_callback(spec->port);
#else
        (void)sizeof(PinConfig);
        return status::unsupported;
#endif
    }
};

struct i2c_api final
{
#if defined(__ZEPHYR__) || defined(CONFIG_ZEPHYR_KERNEL)
    /// @brief Converts a driver transfer result to a microHAL status.
    static status transfer_status(const int result) noexcept
    {
        // Preserve the existing I2C mapping (EAGAIN can indicate arbitration loss).
        if (result == -EAGAIN || result == -EINVAL)
            return status::error;
        return driver_status(result);
    }
#endif

    /// @copybrief microhal::i2c::master::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_I2C)
        const struct device* dev = device_from_config<Config>();
        return (dev != nullptr) && device_is_ready(dev);
#else
        return false;
#endif
    }

    /// @copybrief microhal::i2c::master::write_blocking
    template<typename Config>
    static status write_blocking(const std::span<const std::uint8_t> payload, const std::uint16_t address) noexcept
    {
#if defined(CONFIG_I2C)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        return transfer_status(i2c_write(dev, payload.data(), payload.size(), address));
#else
        (void)payload;
        (void)address;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::i2c::master::read_blocking
    template<typename Config>
    static status read_blocking(const std::span<std::uint8_t> payload, const std::uint16_t address) noexcept
    {
#if defined(CONFIG_I2C)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        return transfer_status(i2c_read(dev, payload.data(), payload.size(), address));
#else
        (void)payload;
        (void)address;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::i2c::master::probe
    template<typename Config>
    static status probe(const std::uint16_t address) noexcept
    {
#if defined(CONFIG_I2C)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        return transfer_status(i2c_write(dev, nullptr, 0U, address));
#else
        (void)address;
        return status::unsupported;
#endif
    }

    /// @brief Requests recovery of the configured bus.
    template<typename Config>
    static status recover_bus() noexcept
    {
#if defined(CONFIG_I2C)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        return transfer_status(i2c_recover_bus(dev));
#else
        (void)sizeof(Config);
        return status::unsupported;
#endif
    }

    /// @brief Writes data and then reads data using the blocking transfer path.
    template<typename Config>
    static status write_read_blocking(const std::span<const std::uint8_t> tx_payload,
                                      const std::span<std::uint8_t> rx_payload, const std::uint16_t address) noexcept
    {
#if defined(CONFIG_I2C)
        if constexpr (Config::address_mode != i2c_address_mode::seven_bit)
        {
            return status::unsupported;
        }

        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        return transfer_status(
            i2c_write_read(dev, address, tx_payload.data(), tx_payload.size(), rx_payload.data(), rx_payload.size()));
#else
        (void)tx_payload;
        (void)rx_payload;
        (void)address;
        return status::unsupported;
#endif
    }

    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config, auto Handler>
    static status write_read_async(const std::span<const std::uint8_t> tx_payload,
                                   const std::span<std::uint8_t> rx_payload, const std::uint16_t address) noexcept
    {
        (void)sizeof(Config);
        (void)Handler;
        (void)tx_payload;
        (void)rx_payload;
        (void)address;
        return status::unsupported;
    }

    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config, auto Handler>
    static status start_transfer(const std::span<std::uint8_t> payload, const std::uint16_t address) noexcept
    {
        (void)sizeof(Config);
        (void)payload;
        (void)address;
        (void)Handler;
        return status::unsupported;
    }
};

struct spi_api final
{
    /// @copybrief microhal::spi::master::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_SPI)
        const struct device* dev = device_from_config<Config>();
        return (dev != nullptr) && device_is_ready(dev) && (spi_config_from_config<Config>() != nullptr);
#else
        return false;
#endif
    }

    /// @brief Transfers data using the configured peripheral.
    template<typename Config>
    static bool transfer(const std::span<const std::uint8_t> tx_payload, std::span<std::uint8_t> rx_payload) noexcept
    {
#if defined(CONFIG_SPI)
        const struct device*     dev    = device_from_config<Config>();
        const struct spi_config* config = spi_config_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev) || (config == nullptr) ||
            (tx_payload.size() != rx_payload.size()))
        {
            return false;
        }

        const struct spi_buf tx_buf = {.buf = const_cast<std::uint8_t*>(tx_payload.data()), .len = tx_payload.size()};
        const struct spi_buf_set tx = {.buffers = &tx_buf, .count = 1U};
        struct spi_buf           rx_buf = {.buf = rx_payload.data(), .len = rx_payload.size()};
        const struct spi_buf_set rx     = {.buffers = &rx_buf, .count = 1U};
        return spi_transceive(dev, config, &tx, &rx) == 0;
#else
        (void)tx_payload;
        (void)rx_payload;
        return false;
#endif
    }

    /// @copybrief microhal::spi::master::write_blocking
    template<typename Config>
    static status write_blocking(const std::span<const std::uint8_t> payload) noexcept
    {
#if defined(CONFIG_SPI)
        const struct device*     dev    = device_from_config<Config>();
        const struct spi_config* config = spi_config_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev) || (config == nullptr))
        {
            return status::error;
        }

        const struct spi_buf     buffer  = {.buf = const_cast<std::uint8_t*>(payload.data()), .len = payload.size()};
        const struct spi_buf_set buffers = {.buffers = &buffer, .count = 1U};
        return (spi_write(dev, config, &buffers) == 0) ? status::ok : status::error;
#else
        (void)payload;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::spi::master::read_blocking
    template<typename Config>
    static status read_blocking(const std::span<std::uint8_t> payload) noexcept
    {
#if defined(CONFIG_SPI)
        const struct device*     dev    = device_from_config<Config>();
        const struct spi_config* config = spi_config_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev) || (config == nullptr))
        {
            return status::error;
        }

        struct spi_buf           buffer  = {.buf = payload.data(), .len = payload.size()};
        const struct spi_buf_set buffers = {.buffers = &buffer, .count = 1U};
        return (spi_read(dev, config, &buffers) == 0) ? status::ok : status::error;
#else
        (void)payload;
        return status::unsupported;
#endif
    }

#if defined(CONFIG_SPI) && defined(CONFIG_SPI_ASYNC)
    // Drivers can retain both descriptor sets until completion. Share the slot across handlers.
    template<typename Config>
    struct async_state final
    {
        static inline atomic_t          active{ATOMIC_INIT(0)};
        static inline spi_buf           tx{};
        static inline spi_buf           rx{};
        static inline const spi_buf_set tx_set{&tx, 1U};
        static inline const spi_buf_set rx_set{&rx, 1U};
    };
#endif

    /// @copybrief microhal::spi::master::transfer_async
    template<typename Config, auto Handler>
    static status transfer_async(const std::span<const std::uint8_t> tx_payload,
                                 std::span<std::uint8_t>             rx_payload) noexcept
    {
#if defined(CONFIG_SPI) && defined(CONFIG_SPI_ASYNC)
        static_assert(valid_serial_completion_handler<Handler>());
        const auto* dev    = device_from_config<Config>();
        const auto* config = spi_config_from_config<Config>();
        if (dev == nullptr || !device_is_ready(dev) || config == nullptr)
            return status::error;
        const auto* api = static_cast<const spi_driver_api*>(dev->api);
        if (api == nullptr || api->transceive_async == nullptr)
            return status::unsupported;
        using state = async_state<Config>;
        if (!atomic_cas(&state::active, 0, 1))
            return status::busy;
        state::tx           = {const_cast<std::uint8_t*>(tx_payload.data()), tx_payload.size()};
        state::rx           = {rx_payload.data(), rx_payload.size()};
        const auto complete = [](const struct device*, int rc, void*) noexcept
        {
            atomic_clear(&state::active);
            if constexpr (requires { Handler(status::ok); })
                Handler(driver_status(rc));
            else
                Handler();
        };
        const int rc = spi_transceive_cb(dev, config, &state::tx_set, &state::rx_set, complete, nullptr);
        if (rc != 0)
            atomic_clear(&state::active);
        return driver_status(rc);
#else
        (void)tx_payload;
        (void)rx_payload;
        (void)Handler;
        return status::unsupported;
#endif
    }
};

struct qspi_api final
{
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static bool initialize() noexcept
    {
        if constexpr (
            requires { typename Config::binding; } && requires { Config::binding::template initialize<Config>(); })
        {
            return microhal::detail::as_status([] { return Config::binding::template initialize<Config>(); }) ==
                   status::ok;
        }
        return false;
    }

    /// @copybrief microhal::qspi::controller::command_write
    template<typename Config>
    static status command_write(const qspi_command& request, const std::span<const std::uint8_t> payload) noexcept
    {
        if constexpr (
            requires { typename Config::binding; } &&
            requires { Config::binding::template command_write<Config>(request, payload); })
        {
            return microhal::detail::as_status(
                [&] { return Config::binding::template command_write<Config>(request, payload); });
        }
        return status::unsupported;
    }

    /// @copybrief microhal::qspi::controller::command_read
    template<typename Config>
    static status command_read(const qspi_command& request, const std::span<std::uint8_t> payload) noexcept
    {
        if constexpr (
            requires { typename Config::binding; } &&
            requires { Config::binding::template command_read<Config>(request, payload); })
        {
            return microhal::detail::as_status(
                [&] { return Config::binding::template command_read<Config>(request, payload); });
        }
        return status::unsupported;
    }

    /// @brief Enters the configured QSPI memory-mapped mode.
    template<typename Config>
    static status enter_memory_mapped(const qspi_command& request) noexcept
    {
        if constexpr (
            requires { typename Config::binding; } &&
            requires { Config::binding::template enter_memory_mapped<Config>(request); })
        {
            return microhal::detail::as_status(
                [&] { return Config::binding::template enter_memory_mapped<Config>(request); });
        }
        return status::unsupported;
    }

    /// @copybrief microhal::qspi::controller::exit_memory_mapped
    template<typename Config>
    static status exit_memory_mapped() noexcept
    {
        if constexpr (
            requires { typename Config::binding; } &&
            requires { Config::binding::template exit_memory_mapped<Config>(); })
        {
            return microhal::detail::as_status([] { return Config::binding::template exit_memory_mapped<Config>(); });
        }
        return status::unsupported;
    }
};

struct uart_api final
{
    /// @copybrief microhal::uart::port::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_SERIAL)
        const struct device* dev = device_from_config<Config>();
        return (dev != nullptr) && device_is_ready(dev);
#else
        return false;
#endif
    }

    /// @copybrief microhal::uart::port::write_blocking
    template<typename Config>
    static bool write_blocking(std::span<const std::uint8_t> payload) noexcept
    {
#if defined(CONFIG_SERIAL)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        for (const std::uint8_t byte : payload)
        {
            uart_poll_out(dev, byte);
        }
        return true;
#else
        (void)payload;
        return false;
#endif
    }

    /// @copybrief microhal::uart::port::read_blocking
    template<typename Config>
    static status read_blocking(std::span<std::uint8_t> payload) noexcept
    {
#if defined(CONFIG_SERIAL)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        constexpr std::int64_t timeout_ms = []
        {
            if constexpr (requires { Config::timeout_ms; })
                return static_cast<std::int64_t>(Config::timeout_ms);
            return std::int64_t{1000};
        }();
        // uart_poll_in() is non-blocking: -1 only means the next byte has not arrived yet. The bound covers the whole
        // call, so a byte taken at or after the deadline also times out. A zero timeout still drains bytes that are
        // already pending and only times out on the first empty poll. k_busy_wait() keeps the FIFO serviced between
        // polls and also advances simulated time on native_sim.
        const std::int64_t start_ms = k_uptime_get();
        for (std::uint8_t& byte : payload)
        {
            for (;;)
            {
                const int result = uart_poll_in(dev, reinterpret_cast<unsigned char*>(&byte));
                if (result == 0)
                {
                    if constexpr (timeout_ms > 0)
                    {
                        if ((k_uptime_get() - start_ms) >= timeout_ms)
                            return status::timeout;
                    }
                    break;
                }
                if (result == -ENOSYS)
                    return status::unsupported;
                if (result != -1)
                    return (result == -EBUSY) ? status::busy : status::io_error;
                if ((k_uptime_get() - start_ms) >= timeout_ms)
                    return status::timeout;
                k_busy_wait(10U);
            }
        }
        return status::ok;
#else
        (void)payload;
        return status::unsupported;
#endif
    }

#if defined(CONFIG_SERIAL) && defined(CONFIG_UART_INTERRUPT_DRIVEN)
    /// @brief Receive progress owned by the backend between start_async_rx() and its completion callback.
    template<typename Config>
    struct async_rx_state final
    {
        static inline std::uint8_t* data{nullptr};
        static inline std::size_t   size{0U};
        static inline std::size_t   received{0U};
        /// 0 idle, 1 being armed by start_async_rx(), 2 receiving.
        static inline atomic_t active{ATOMIC_INIT(0)};
    };

    /// @brief Zephyr UART IRQ callback: drains the RX FIFO into the caller's buffer and completes the request.
    template<typename Config, auto Handler>
    static void async_rx_isr(const struct device* dev, void*) noexcept
    {
        using state = async_rx_state<Config>;
        // Zephyr 4.5 changed uart_irq_update() to return void; older releases return int. An unimplemented API makes
        // uart_irq_rx_ready() report <= 0 as well, so its result is not needed.
        (void)uart_irq_update(dev);
        while (uart_irq_rx_ready(dev) > 0)
        {
            if (atomic_get(&state::active) != 2)
            {
                // No armed request owns the RX interrupt; stop it instead of spinning on unread data.
                // start_async_rx() re-enables it once its request is armed.
                uart_irq_rx_disable(dev);
                return;
            }
            const int count =
                uart_fifo_read(dev, state::data + state::received, static_cast<int>(state::size - state::received));
            if (count <= 0)
                return;
            state::received += static_cast<std::size_t>(count);
            if (state::received == state::size)
            {
                uart_irq_rx_disable(dev);
                atomic_clear(&state::active);
                if constexpr (std::is_null_pointer_v<decltype(Handler)>)
                    return;
                else if constexpr (requires { Handler(status::ok); })
                    Handler(status::ok);
                else
                    Handler();
                return;
            }
        }
    }
#endif

    /**
     * @brief Starts an interrupt-driven receive that completes after `payload.size()` bytes.
     * @details Needs `CONFIG_UART_INTERRUPT_DRIVEN`; otherwise reports @ref status::unsupported. The backend owns the
     *          device's UART IRQ callback while the request is active, fills `payload` from the RX FIFO in interrupt
     *          context, disables the RX interrupt and then invokes `Handler(status::ok)` (or `Handler()`), also in
     *          interrupt context; a `nullptr` handler only fills the buffer. Returns @ref status::busy while a
     *          receive for this configuration is active and @ref status::invalid_argument for an empty payload. There
     *          is no automatic-mode RX abort.
     */
    template<typename Config, auto Handler>
    static status start_async_rx(std::span<std::uint8_t> payload) noexcept
    {
        static_assert(
            std::is_null_pointer_v<decltype(Handler)> || valid_serial_completion_handler<Handler>(),
            "microHAL: Zephyr UART receive completion handler must be nullptr or accept status or no arguments.");
#if defined(CONFIG_SERIAL) && defined(CONFIG_UART_INTERRUPT_DRIVEN)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
            return status::error;
        if (payload.empty() || (payload.size() > static_cast<std::size_t>(INT_MAX)))
            return status::invalid_argument;

        using state = async_rx_state<Config>;
        if (!atomic_cas(&state::active, 0, 1))
            return status::busy;
        // Claimed but not armed: an interrupt arriving now sees no receiver until the fields are published.
        state::data          = payload.data();
        state::size          = payload.size();
        state::received      = 0U;
        const int registered = uart_irq_callback_user_data_set(dev, &async_rx_isr<Config, Handler>, nullptr);
        if (registered != 0)
        {
            atomic_clear(&state::active);
            return (registered == -ENOSYS || registered == -ENOTSUP) ? status::unsupported : status::error;
        }
        atomic_set(&state::active, 2);
        uart_irq_rx_enable(dev);
        return status::ok;
#else
        (void)payload;
        return status::unsupported;
#endif
    }

    /// @brief Reports @ref status::unsupported because this backend does not implement asynchronous transmit.
    template<typename Config, auto Handler>
    static status start_async_tx(std::span<const std::uint8_t> payload) noexcept
    {
        (void)payload;
        (void)Handler;
        return status::unsupported;
    }

    /// @brief Reports @ref status::unsupported because this backend does not implement autobaud.
    template<typename UartConfig, typename AutobaudConfig>
    static status arm_autobaud() noexcept
    {
        (void)sizeof(UartConfig);
        (void)sizeof(AutobaudConfig);
        return status::unsupported;
    }

    /// @brief Reports @ref status::unsupported because this backend does not implement autobaud.
    template<typename UartConfig>
    static status apply_autobaud(const std::uint32_t baud_rate) noexcept
    {
        (void)sizeof(UartConfig);
        (void)baud_rate;
        return status::unsupported;
    }
};

struct rtc_api final
{
    /// @copybrief microhal::rtc::controller::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        std::uint32_t ticks = 0U;
        if (counter_get_value(dev, &ticks) != 0)
        {
            ticks = 0U;
        }
        rtc_epoch_ticks<Config>()   = ticks;
        rtc_epoch_seconds<Config>() = 0U;
        return (counter_start(dev) == 0) || true;
#else
        return false;
#endif
    }

    /// @brief Sets the time for the RTC.
    template<typename Config>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static bool set_time(const std::uint8_t hours, const std::uint8_t minutes, const std::uint8_t seconds) noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        std::uint32_t ticks = 0U;
        if (counter_get_value(dev, &ticks) != 0)
        {
            return false;
        }

        rtc_epoch_ticks<Config>()   = ticks;
        rtc_epoch_seconds<Config>() = (static_cast<std::uint32_t>(hours) * 3600U) +
                                      (static_cast<std::uint32_t>(minutes) * 60U) + static_cast<std::uint32_t>(seconds);
        return true;
#else
        (void)hours;
        (void)minutes;
        (void)seconds;
        return false;
#endif
    }

    /// @brief Returns the time for the RTC.
    template<typename Config>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static bool get_time(std::uint8_t& hours, std::uint8_t& minutes, std::uint8_t& seconds) noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        std::uint32_t ticks = 0U;
        if (counter_get_value(dev, &ticks) != 0)
        {
            return false;
        }

        const std::uint32_t frequency = counter_get_frequency(dev);
        if (frequency == 0U)
        {
            return false;
        }

        const std::uint32_t delta_ticks =
            (ticks >= rtc_epoch_ticks<Config>()) ? (ticks - rtc_epoch_ticks<Config>()) : 0U;
        const std::uint32_t total_seconds = rtc_epoch_seconds<Config>() + (delta_ticks / frequency);
        hours                             = static_cast<std::uint8_t>((total_seconds / 3600U) % 24U);
        minutes                           = static_cast<std::uint8_t>((total_seconds / 60U) % 60U);
        seconds                           = static_cast<std::uint8_t>(total_seconds % 60U);
        return true;
#else
        (void)hours;
        (void)minutes;
        (void)seconds;
        return false;
#endif
    }

    /// @brief Reports @ref status::unsupported because this backend does not implement RTC alarms.
    template<typename Config, auto Handler, typename AlarmType>
    static status enable_alarm(const AlarmType& alarm_time) noexcept
    {
        (void)sizeof(Config);
        (void)Handler;
        (void)alarm_time;
        return status::unsupported;
    }
};

struct flash_api final
{
    /// @brief Erases the requested storage range.
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    template<typename Config>
    static bool erase(const std::uint32_t address, const std::uint32_t bytes) noexcept
    {
#if defined(CONFIG_FLASH)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        return flash_erase(dev, address, bytes) == 0;
#else
        (void)address;
        (void)bytes;
        return false;
#endif
    }

    /// @brief Programs the supplied data into storage.
    template<typename Config>
    static bool program(const std::uint32_t address, const std::span<const std::uint8_t> data) noexcept
    {
#if defined(CONFIG_FLASH)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        return flash_write(dev, address, data.data(), data.size()) == 0;
#else
        (void)address;
        (void)data;
        return false;
#endif
    }

    /// @copybrief microhal::flash::controller::read
    template<typename Config>
    static bool read(const std::uint32_t address, const std::span<std::uint8_t> data) noexcept
    {
#if defined(CONFIG_FLASH)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        return flash_read(dev, address, data.data(), data.size()) == 0;
#else
        (void)address;
        (void)data;
        return false;
#endif
    }

    /// @copybrief microhal::flash::controller::erase_region
    template<typename Config>
    static result<flash_erase_region> erase_region(const std::uint32_t address) noexcept
    {
#if defined(CONFIG_FLASH)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        struct flash_pages_info info
        {
        };
        const int rc = flash_get_page_info_by_offs(dev, static_cast<off_t>(address), &info);
        if (rc == 0)
        {
            return flash_erase_region{.start_address = static_cast<std::uint32_t>(info.start_offset),
                                      .size_bytes    = static_cast<std::uint32_t>(info.size)};
        }
        if ((rc == -ENOTSUP) || (rc == -ENOSYS))
        {
            return status::unsupported;
        }
        if (rc == -EINVAL)
        {
            return status::invalid_argument;
        }
        return status::error;
#else
        (void)address;
        return status::unsupported;
#endif
    }
};

struct timer_api final
{
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        if constexpr (requires { Config::period; })
        {
            if (Config::period == 0U)
            {
                return false;
            }

            struct counter_top_cfg top_cfg
            {
            };
            top_cfg.ticks = Config::period - 1U;
            if (counter_set_top_value(dev, &top_cfg) != 0)
            {
                return false;
            }
        }

        const int start_result = counter_start(dev);
        return (start_result == 0) || (start_result == -EALREADY);
#else
        return false;
#endif
    }

    /// @copybrief microhal::timers::timer::start
    template<typename Config>
    static status start() noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        const int start_result = counter_start(dev);
        return ((start_result == 0) || (start_result == -EALREADY)) ? status::ok : status::error;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::stop
    template<typename Config>
    static status stop() noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        const int stop_result = counter_stop(dev);
        return ((stop_result == 0) || (stop_result == -EALREADY)) ? status::ok : status::error;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::set_period
    template<typename Config>
    static status set_period(const std::uint32_t period) noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }
        if ((period == 0U) || ((period - 1U) > counter_get_max_top_value(dev)))
        {
            return status::invalid_argument;
        }

        struct counter_top_cfg top_cfg
        {
        };
        top_cfg.ticks = period - 1U;
        return (counter_set_top_value(dev, &top_cfg) == 0) ? status::ok : status::error;
#else
        (void)period;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::counter
    template<typename Config>
    static std::uint32_t counter() noexcept
    {
        return read_counter<Config>().value_or(0U);
    }

    /// @copybrief microhal::timers::timer::read_counter
    template<typename Config>
    static result<std::uint32_t> read_counter() noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        std::uint32_t ticks = 0U;
        const int     rc    = counter_get_value(dev, &ticks);
        if (rc != 0)
        {
            return driver_status(rc);
        }

        return ticks;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::period
    template<typename Config>
    static result<std::uint32_t> period() noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        const std::uint32_t top_value = counter_get_top_value(dev);
        if (top_value == 0xFFFF'FFFFU)
        {
            return status::error;
        }
        return top_value + 1U;
#else
        return status::unsupported;
#endif
    }

    /// @brief Enables input capture or one-shot compare on a counter channel (Zephyr channel = index - 1).
    template<typename Config, typename ChannelConfig, auto Handler>
    static status enable_capture_compare() noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }
        if ((ChannelConfig::channel_index < 1U) || (ChannelConfig::channel_index > counter_get_num_of_channels(dev)))
        {
            return status::invalid_argument;
        }
        if constexpr (ChannelConfig::enable_capture == ChannelConfig::enable_compare)
        {
            return status::unsupported;
        }
        else
        {
            using state = timer_channel_state<Config, ChannelConfig::channel_index>;
            if constexpr (ChannelConfig::enable_capture)
            {
                if (state::enabled())
                {
                    return status::busy;
                }
#if defined(CONFIG_COUNTER_CAPTURE)
                constexpr auto          channel = static_cast<std::uint8_t>(ChannelConfig::channel_index - 1U);
                counter_capture_flags_t flags   = COUNTER_CAPTURE_RISING_EDGE | COUNTER_CAPTURE_CONTINUOUS;
                if constexpr (requires { ChannelConfig::capture_flags; })
                {
                    flags = ChannelConfig::capture_flags;
                }
                state::captured_ticks.store(0U, std::memory_order_relaxed);
                const int configured = counter_capture_configure(
                    dev, channel, flags, &timer_capture_trampoline<Config, ChannelConfig::channel_index, Handler>,
                    nullptr);
                if (configured != 0)
                {
                    return driver_status(configured);
                }

                // The first edge can call capture_value() before counter_enable_capture() returns.
                state::capture_enabled.store(true);
                const int enabled = counter_enable_capture(dev, channel);
                if (enabled != 0)
                {
                    const status disabled = disable_capture_compare<Config, ChannelConfig>();
                    return disabled == status::ok ? driver_status(enabled) : disabled;
                }
                return status::ok;
#else
                return status::unsupported;
#endif
            }
            else
            {
                const typename state::compare_guard guard{};
                if (!guard.acquired || state::enabled())
                {
                    return status::busy;
                }
                state::compare_callback.store(&timer_compare_trampoline<Config, ChannelConfig::channel_index, Handler>);
                if constexpr (requires { ChannelConfig::compare_ticks; })
                {
                    const status armed =
                        arm_compare<Config, ChannelConfig::channel_index>(dev, ChannelConfig::compare_ticks);
                    if (armed != status::ok)
                    {
                        state::compare_callback.store(nullptr);
                    }
                    return armed;
                }
                return status::ok;
            }
        }
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::set_compare
    template<typename Config, typename ChannelConfig>
    static status set_compare(const std::uint32_t ticks) noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }
        using state = timer_channel_state<Config, ChannelConfig::channel_index>;
        const typename state::compare_guard guard{};
        if (!guard.acquired)
        {
            return status::busy;
        }
        return arm_compare<Config, ChannelConfig::channel_index>(dev, ticks);
#else
        (void)ticks;
        return status::unsupported;
#endif
    }

#if defined(CONFIG_COUNTER)
private:
    /// @brief Replaces this channel's pending alarm under compare_guard, including the initial arm on enable.
    template<typename Config, std::uint8_t ChannelIndex>
    static status arm_compare(const struct device* dev, const std::uint32_t ticks) noexcept
    {
        using state                             = timer_channel_state<Config, ChannelIndex>;
        const counter_alarm_callback_t callback = state::compare_callback.load();
        const std::uint32_t            top      = counter_get_top_value(dev);
        if ((callback == nullptr) || (ticks > top))
        {
            return status::invalid_argument;
        }

        constexpr auto channel = static_cast<std::uint8_t>(ChannelIndex - 1U);
        int            rc      = state::cancel_alarm(dev);
        if (rc != 0)
        {
            return driver_status(rc);
        }

        std::uint32_t now = 0U;
        rc                = counter_get_value(dev, &now);
        if (rc != 0)
        {
            return driver_status(rc);
        }
        const std::uint64_t wrap  = static_cast<std::uint64_t>(top) + 1U;
        const std::uint64_t ahead = (counter_is_counting_up(dev) ? wrap + ticks - now : wrap + now - ticks) % wrap;
        if ((ahead == 0U) || (ahead > (wrap / 2U)))
        {
            return status::timeout;
        }

        // Drivers can limit the accepted distance to top - guard; leave room for exactly half a wrap.
        const std::uint32_t guard_ticks = top / 2U;
        if (guard_ticks == 0U)
        {
            return status::unsupported;
        }
        rc = counter_set_guard_period(dev, guard_ticks, COUNTER_GUARD_PERIOD_LATE_TO_SET);
        if (rc != 0)
        {
            return driver_status(rc);
        }

        struct counter_alarm_cfg alarm
        {
        };
        alarm.callback = callback;
        alarm.ticks    = ticks;
        // Publish before submission: a fast alarm may fire before the driver returns. Zero means unarmed.
        if (++state::generation == 0U)
            ++state::generation;
        alarm.user_data = UINT_TO_POINTER(state::generation);
        alarm.flags     = COUNTER_ALARM_CFG_ABSOLUTE;
        atomic_ptr_set(&state::pending_alarm, alarm.user_data);
        rc = counter_set_channel_alarm(dev, channel, &alarm);
        if (rc != 0)
            atomic_ptr_clear(&state::pending_alarm);
        return (rc == -ETIME) ? status::timeout : driver_status(rc);
    }

public:
#endif

    /// @brief Returns the ticks latched by the most recent capture event, or zero before the first event.
    template<typename Config, typename ChannelConfig>
    static result<std::uint32_t> capture_value() noexcept
    {
#if defined(CONFIG_COUNTER_CAPTURE)
        using state = timer_channel_state<Config, ChannelConfig::channel_index>;
        if (!state::capture_enabled.load())
        {
            return status::unsupported;
        }
        return state::captured_ticks.load(std::memory_order_relaxed);
#else
        return status::unsupported;
#endif
    }

    /// @brief Cancels a pending compare or stops capture on the channel; succeeds when nothing is enabled.
    template<typename Config, typename ChannelConfig>
    static status disable_capture_compare() noexcept
    {
#if defined(CONFIG_COUNTER)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }
        if ((ChannelConfig::channel_index < 1U) || (ChannelConfig::channel_index > counter_get_num_of_channels(dev)))
        {
            return status::invalid_argument;
        }

        using state = timer_channel_state<Config, ChannelConfig::channel_index>;
        const typename state::compare_guard guard{};
        if (!guard.acquired)
        {
            return status::busy;
        }
        if (state::compare_callback.load() != nullptr)
        {
            const int rc = state::cancel_alarm(dev);
            if (rc == 0)
            {
                state::compare_callback.store(nullptr);
            }
            return driver_status(rc);
        }
#if defined(CONFIG_COUNTER_CAPTURE)
        if (state::capture_enabled.load())
        {
            constexpr auto channel = static_cast<std::uint8_t>(ChannelConfig::channel_index - 1U);
            const int      rc      = counter_disable_capture(dev, channel);
            if (rc == 0)
            {
                state::capture_enabled.store(false);
            }
            return driver_status(rc);
        }
#endif
        return status::ok;
#else
        return status::unsupported;
#endif
    }
};

struct adc_api final
{
    /// @copybrief microhal::adc::converter::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_ADC)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        if (const struct adc_channel_cfg* channel_cfg = adc_channel_config_from_config<Config>();
            channel_cfg != nullptr)
        {
            return adc_channel_setup(dev, channel_cfg) == 0;
        }

        return true;
#else
        return false;
#endif
    }

    /// @copybrief microhal::adc::converter::read_blocking
    template<typename Config>
    static result<std::uint16_t> read_blocking(const std::uint8_t channel) noexcept
    {
#if defined(CONFIG_ADC)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        std::uint16_t sample = 0U;
        struct adc_sequence sequence
        {
        };
        sequence.channels     = BIT(channel);
        sequence.buffer       = &sample;
        sequence.buffer_size  = sizeof(sample);
        sequence.resolution   = adc_resolution_bits<Config>();
        sequence.oversampling = adc_oversampling<Config>();

        if (adc_read(dev, &sequence) != 0)
        {
            return status::error;
        }

        return sample;
#else
        (void)channel;
        return status::unsupported;
#endif
    }

    /// @brief Starts the configured interrupt-driven transfer.
    template<typename Config, auto Handler>
    static bool start_interrupt(const std::uint8_t channel) noexcept
    {
#if defined(CONFIG_ADC)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        static std::uint16_t        sample = 0U;
        static struct k_poll_signal signal;
        k_poll_signal_init(&signal);

        struct adc_sequence sequence
        {
        };
        sequence.channels     = BIT(channel);
        sequence.buffer       = &sample;
        sequence.buffer_size  = sizeof(sample);
        sequence.resolution   = adc_resolution_bits<Config>();
        sequence.oversampling = adc_oversampling<Config>();

        if constexpr (requires { adc_read_async(dev, &sequence, &signal); })
        {
            return adc_read_async(dev, &sequence, &signal) == 0;
        }

        (void)Handler;
        return false;
#else
        (void)channel;
        (void)Handler;
        return false;
#endif
    }

    /// @brief Reports @ref status::unsupported because ADC DMA is not implemented.
    template<typename Config, auto Handler>
    static status start_dma(const std::uint8_t channel, std::span<std::uint16_t> buffer) noexcept
    {
        (void)channel;
        (void)buffer;
        (void)Handler;
        return status::unsupported;
    }

    /// @copybrief microhal::adc::converter::start_continuous
    template<typename Config>
    static status start_continuous(const std::span<const std::uint8_t> channels) noexcept
    {
        (void)sizeof(Config);
        (void)channels;
        return status::unsupported;
    }

    /// @copybrief microhal::adc::converter::start_async
    template<typename Config, auto Handler>
    static bool start_async(const std::uint8_t channel) noexcept
    {
        return start_interrupt<Config, Handler>(channel);
    }

    /// @copybrief microhal::adc::converter::start_dma_scan
    template<typename Config, auto Handler>
    static status start_dma_scan(const std::span<const std::uint8_t> channels,
                                 std::span<std::uint16_t>            results) noexcept
    {
        if (channels.empty())
        {
            return status::invalid_argument;
        }
        return start_dma<Config, Handler>(channels.front(), results);
    }
};

struct dac_api final
{
    /// @copybrief microhal::dac::converter::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_DAC)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        struct dac_channel_cfg channel_cfg
        {
        };
        channel_cfg.channel_id = dac_channel_index<Config>();
#if defined(CONFIG_DAC_INIT_PRIORITY)
        channel_cfg.resolution = 12U;
#endif
        return dac_channel_setup(dev, &channel_cfg) == 0;
#else
        return false;
#endif
    }

    /// @brief Writes data using the configured backend.
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    template<typename Config>
    static status write(const std::uint16_t value, const std::uint8_t channel) noexcept
    {
#if defined(CONFIG_DAC)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        return (dac_write_value(dev, channel, value) == 0) ? status::ok : status::error;
#else
        (void)value;
        (void)channel;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::dac::converter::write_dual
    template<typename Config>
    static status write_dual(const std::uint16_t value1, const std::uint16_t value2) noexcept
    {
#if defined(CONFIG_DAC)
        const status first = write<Config>(value1, 0U);
        return (first == status::ok) ? write<Config>(value2, 1U) : first;
#else
        (void)value1;
        (void)value2;
        return status::unsupported;
#endif
    }

    /// @brief Reports @ref status::unsupported because DAC DMA is not implemented.
    template<typename Config, auto Handler>
    static status start_dma(const std::span<const std::uint16_t> data, const std::uint8_t channel) noexcept
    {
        (void)data;
        (void)channel;
        (void)Handler;
        return status::unsupported;
    }

    /// @copybrief microhal::dac::converter::write_blocking
    template<typename Config>
    static status write_blocking(const std::uint16_t value) noexcept
    {
        return write<Config>(value, Config::channel);
    }

    /// @copybrief microhal::dac::converter::start_dma_waveform
    template<typename Config, auto Handler>
    static status start_dma_waveform(const std::span<const std::uint16_t> samples) noexcept
    {
        return start_dma<Config, Handler>(samples, Config::channel);
    }
};

struct can_api final
{
    /// @copybrief microhal::can::bus::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_CAN)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev) || (can_set_bitrate(dev, Config::baudrate) != 0))
        {
            return false;
        }

        can_mode_t mode = CAN_MODE_NORMAL;
        if constexpr (Config::mode == can_mode::loopback)
        {
            mode = CAN_MODE_LOOPBACK;
        }
        else if constexpr (Config::mode == can_mode::silent)
        {
            mode = CAN_MODE_LISTENONLY;
        }
        else if constexpr (Config::mode == can_mode::silent_loopback)
        {
            mode = static_cast<can_mode_t>(CAN_MODE_LOOPBACK | CAN_MODE_LISTENONLY);
        }
        return (can_set_mode(dev, mode) == 0) && (can_start(dev) == 0);
#else
        return false;
#endif
    }

    /// @copybrief microhal::can::bus::configure_timing
    template<typename Config>
    static status configure_timing(const can_bit_timing& timing) noexcept
    {
#if defined(CONFIG_CAN)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        struct can_timing zephyr_timing
        {
        };
        zephyr_timing.prescaler  = timing.prescaler;
        zephyr_timing.sjw        = timing.synchronization_jump_width;
        zephyr_timing.prop_seg   = timing.propagation_segment;
        zephyr_timing.phase_seg1 = timing.phase_segment1;
        zephyr_timing.phase_seg2 = timing.phase_segment2;
        const int result         = can_set_timing(dev, &zephyr_timing, nullptr);
        if (result == 0)
        {
            return status::ok;
        }
        return ((result == -ENOTSUP) || (result == -ENOSYS)) ? status::unsupported : status::error;
#else
        (void)sizeof(Config);
        (void)timing;
        return status::unsupported;
#endif
    }

    /// @brief Queries the backend's current error state.
    template<typename Config>
    static status query_error_state(can_error_state& result) noexcept
    {
#if defined(CONFIG_CAN)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        enum can_state state        = CAN_STATE_ERROR_ACTIVE;
        std::uint16_t  tx_errors    = 0U;
        std::uint16_t  rx_errors    = 0U;
        const int      query_result = can_get_state(dev, &state, &tx_errors, &rx_errors);
        if ((query_result == -ENOTSUP) || (query_result == -ENOSYS))
        {
            return status::unsupported;
        }
        if (query_result != 0)
        {
            return status::error;
        }
        switch (state)
        {
        case CAN_STATE_ERROR_ACTIVE:
            result.state = can_bus_state::active;
            break;
        case CAN_STATE_ERROR_WARNING:
            result.state = can_bus_state::warning;
            break;
        case CAN_STATE_ERROR_PASSIVE:
            result.state = can_bus_state::error_passive;
            break;
        case CAN_STATE_BUS_OFF:
            result.state = can_bus_state::bus_off;
            break;
        default:
            result.state = can_bus_state::unknown;
            break;
        }
        result.transmit_error_count = tx_errors;
        result.receive_error_count  = rx_errors;
        return status::ok;
#else
        (void)sizeof(Config);
        (void)result;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::can::bus::recover_bus
    template<typename Config>
    static status recover_bus(const std::uint32_t timeout_ms) noexcept
    {
#if defined(CONFIG_CAN)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }
        const int result = can_recover(dev, K_MSEC(timeout_ms));
        if (result == 0)
        {
            return status::ok;
        }
        if (result == -ETIMEDOUT)
        {
            return status::timeout;
        }
        if ((result == -ENOTSUP) || (result == -ENOSYS))
        {
            return status::unsupported;
        }
        return status::error;
#else
        (void)sizeof(Config);
        (void)timeout_ms;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::can::bus::transmit
    template<typename Config>
    static bool transmit(const microhal::can::message& msg) noexcept
    {
#if defined(CONFIG_CAN)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        struct can_frame frame
        {
        };
        frame.id  = msg.id;
        frame.dlc = static_cast<std::uint8_t>((msg.dlc > 8U) ? 8U : msg.dlc);
#if defined(CAN_FRAME_IDE)
        if constexpr (requires { frame.flags; })
        {
            if (msg.extended_id)
            {
                frame.flags |= CAN_FRAME_IDE;
            }
            if (msg.remote_frame)
            {
                frame.flags |= CAN_FRAME_RTR;
            }
        }
#endif
        for (std::uint8_t index = 0U; index < frame.dlc; ++index)
        {
            frame.data[index] = msg.data[index];
        }

        return can_send(dev, &frame, K_MSEC(100), nullptr, nullptr) == 0;
#else
        (void)msg;
        return false;
#endif
    }

    /// @copybrief microhal::can::bus::receive
    template<typename Config>
    static bool receive(microhal::can::message& msg) noexcept
    {
#if defined(CONFIG_CAN)
        struct k_msgq* rx_msgq = can_rx_msgq_from_config<Config>();
        if (rx_msgq == nullptr)
        {
            return false;
        }

        struct can_frame frame
        {
        };
        if (k_msgq_get(rx_msgq, &frame, K_NO_WAIT) != 0)
        {
            return false;
        }

        msg.id           = frame.id;
        msg.dlc          = static_cast<std::uint8_t>((frame.dlc > 8U) ? 8U : frame.dlc);
        msg.extended_id  = false;
        msg.remote_frame = false;
#if defined(CAN_FRAME_IDE)
        if constexpr (requires { frame.flags; })
        {
            msg.extended_id  = (frame.flags & CAN_FRAME_IDE) != 0U;
            msg.remote_frame = (frame.flags & CAN_FRAME_RTR) != 0U;
        }
#endif
        for (std::uint8_t index = 0U; index < msg.dlc; ++index)
        {
            msg.data[index] = frame.data[index];
        }

        return true;
#else
        (void)msg;
        return false;
#endif
    }

    /// @copybrief microhal::can::bus::transmit
    template<typename Config>
    static bool transmit(const std::uint8_t* data, std::size_t length) noexcept
    {
        microhal::can::message msg{};
        msg.dlc = static_cast<std::uint8_t>((length > 8U) ? 8U : length);
        std::ranges::copy(std::span{data, msg.dlc}, std::begin(msg.data));
        return transmit<Config>(msg);
    }

    /// @copybrief microhal::can::bus::receive
    template<typename Config>
    static bool receive(std::uint8_t* data, std::size_t& length) noexcept
    {
        microhal::can::message msg{};
        if (!receive<Config>(msg))
        {
            return false;
        }

        length = msg.dlc;
        std::ranges::copy(std::span{msg.data}.first(length), data);
        return true;
    }

    /// @copybrief microhal::can::bus::configure_filter
    template<typename Config>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static bool configure_filter(const std::uint32_t identifier, const std::uint32_t mask,
                                 const std::uint8_t fifo) noexcept
    {
#if defined(CONFIG_CAN)
        const struct device* dev     = device_from_config<Config>();
        struct k_msgq*       rx_msgq = can_rx_msgq_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev) || (rx_msgq == nullptr))
        {
            return false;
        }

        struct can_filter filter
        {
        };
        filter.id   = identifier;
        filter.mask = mask;
        (void)fifo;

        if constexpr (requires { can_add_rx_filter_msgq(dev, rx_msgq, &filter); })
        {
            if (can_filter_handle<Config>() >= 0)
            {
                can_remove_rx_filter(dev, can_filter_handle<Config>());
            }
            can_filter_handle<Config>() = can_add_rx_filter_msgq(dev, rx_msgq, &filter);
            return can_filter_handle<Config>() >= 0;
        }

        return false;
#else
        (void)identifier;
        (void)mask;
        (void)fifo;
        return false;
#endif
    }

    /// @brief Reports @ref status::unsupported because CAN receive interrupts are not implemented.
    template<typename Config, auto Handler>
    static status enable_rx_interrupt() noexcept
    {
        (void)Handler;
        return status::unsupported;
    }
};

struct usb_api final
{
    /// @copybrief microhal::usb::device::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_USB_DEVICE_STACK)
        (void)sizeof(Config);
        return usb_enable(nullptr) == 0;
#else
        return false;
#endif
    }

    /// @brief Reports whether the Zephyr USB stack is configured; initialization connects it.
    template<typename Config>
    static bool connect() noexcept
    {
#if defined(CONFIG_USB_DEVICE_STACK)
        // Already connected via usb_enable()
        return true;
#else
        return false;
#endif
    }

    /// @copybrief microhal::usb::device::disconnect
    template<typename Config>
    static bool disconnect() noexcept
    {
#if defined(CONFIG_USB_DEVICE_STACK)
        if constexpr (requires { usb_disable(); })
        {
            return usb_disable() == 0;
        }
        return false;
#else
        return false;
#endif
    }

    /// @copybrief microhal::usb::device::endpoint_transmit
    template<typename Config>
    static bool endpoint_transmit(const std::uint8_t endpoint, const std::span<const std::uint8_t> data) noexcept
    {
#if defined(CONFIG_USB_DEVICE_STACK)
        std::uint32_t written = 0U;
        return (usb_write(endpoint, data.data(), static_cast<std::uint32_t>(data.size()), &written) == 0) &&
               (written == static_cast<std::uint32_t>(data.size()));
#else
        (void)endpoint;
        (void)data;
        return false;
#endif
    }

    /// @copybrief microhal::usb::device::endpoint_receive
    template<typename Config>
    static std::uint32_t endpoint_receive(const std::uint8_t endpoint, const std::span<std::uint8_t> buffer) noexcept
    {
#if defined(CONFIG_USB_DEVICE_STACK)
        std::uint32_t bytes_read = 0U;
        if (usb_read(endpoint, buffer.data(), static_cast<std::uint32_t>(buffer.size()), &bytes_read) != 0)
        {
            return 0U;
        }
        return bytes_read;
#else
        (void)endpoint;
        (void)buffer;
        return 0U;
#endif
    }
};

struct ethernet_api final
{
    /// @copybrief microhal::ethernet::mac::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_NET_L2_ETHERNET)
        struct net_if* iface = ethernet_iface_from_config<Config>();
        return iface != nullptr;
#else
        return false;
#endif
    }

    /// @copybrief microhal::ethernet::mac::start
    template<typename Config>
    static bool start() noexcept
    {
#if defined(CONFIG_NET_L2_ETHERNET)
        return initialize<Config>();
#else
        return false;
#endif
    }

    /// @copybrief microhal::ethernet::mac::stop
    template<typename Config>
    static bool stop() noexcept
    {
#if defined(CONFIG_NET_L2_ETHERNET)
        struct net_if* iface = ethernet_iface_from_config<Config>();
        if (iface == nullptr)
        {
            return false;
        }
        return net_if_down(iface) == 0;
#else
        return false;
#endif
    }

    /// @copybrief microhal::ethernet::mac::transmit_frame
    template<typename Config>
    static bool transmit_frame(const std::span<const std::uint8_t> frame) noexcept
    {
#if defined(CONFIG_NET_L2_ETHERNET)
        struct net_if* iface = ethernet_iface_from_config<Config>();
        if ((iface == nullptr) || frame.empty())
        {
            return false;
        }

        struct net_pkt* pkt = net_pkt_alloc_with_buffer(iface, frame.size(), AF_UNSPEC, 0, K_NO_WAIT);
        if (pkt == nullptr)
        {
            return false;
        }

        if (net_pkt_write(pkt, frame.data(), frame.size()) != 0)
        {
            net_pkt_unref(pkt);
            return false;
        }

        return net_if_queue_tx(iface, pkt) == 0;
#else
        (void)frame;
        return false;
#endif
    }

    /// @brief Returns zero because Ethernet frame reception is not implemented.
    template<typename Config>
    static std::uint32_t receive_frame(const std::span<std::uint8_t> buffer) noexcept
    {
        (void)buffer;
        return 0U;
    }

    /// @copybrief microhal::ethernet::mac::set_mac_address
    template<typename Config>
    static bool set_mac_address(const std::array<std::uint8_t, 6>& address) noexcept
    {
#if defined(CONFIG_NET_L2_ETHERNET)
        struct net_if* iface = ethernet_iface_from_config<Config>();
        if (iface == nullptr)
        {
            return false;
        }

        return net_if_set_link_addr(iface, const_cast<std::uint8_t*>(address.data()), address.size(),
                                    NET_LINK_ETHERNET) == 0;
#else
        (void)address;
        return false;
#endif
    }
};

struct sd_api final
{
    /// @copybrief microhal::sd::card::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_SDHC) || defined(CONFIG_DISK_ACCESS)
        return disk_access_init(sd_disk_name_from_config<Config>()) == 0;
#else
        return false;
#endif
    }

    /// @copybrief microhal::sd::card::read_blocks
    template<typename Config>
    static bool read_blocks(const std::uint32_t start_block, const std::span<std::uint8_t> buffer) noexcept
    {
#if defined(CONFIG_SDHC) || defined(CONFIG_DISK_ACCESS)
        constexpr std::uint32_t block_size = sd_block_size_bytes<Config>();
        if ((buffer.size() == 0U) || ((buffer.size() % block_size) != 0U))
        {
            return false;
        }

        const std::uint32_t sector_count = static_cast<std::uint32_t>(buffer.size() / block_size);
        return disk_access_read(sd_disk_name_from_config<Config>(), buffer.data(), start_block, sector_count) == 0;
#else
        (void)start_block;
        (void)buffer;
        return false;
#endif
    }

    /// @copybrief microhal::sd::card::write_blocks
    template<typename Config>
    static bool write_blocks(const std::uint32_t start_block, const std::span<const std::uint8_t> buffer) noexcept
    {
#if defined(CONFIG_SDHC) || defined(CONFIG_DISK_ACCESS)
        constexpr std::uint32_t block_size = sd_block_size_bytes<Config>();
        if ((buffer.size() == 0U) || ((buffer.size() % block_size) != 0U))
        {
            return false;
        }

        const std::uint32_t sector_count = static_cast<std::uint32_t>(buffer.size() / block_size);
        return disk_access_write(sd_disk_name_from_config<Config>(), buffer.data(), start_block, sector_count) == 0;
#else
        (void)start_block;
        (void)buffer;
        return false;
#endif
    }

    /// @brief Reports @ref status::unsupported because generic SD block erase is not implemented.
    /// @note The Zephyr disk access API has no block erase call that works across all media.
    template<typename Config>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static status erase_blocks(const std::uint32_t start_block, const std::uint32_t block_count) noexcept
    {
        (void)start_block;
        (void)block_count;
        return status::unsupported;
    }

    /// @copybrief microhal::sd::card::capacity_blocks
    template<typename Config>
    static std::uint32_t capacity_blocks() noexcept
    {
#if defined(CONFIG_SDHC) || defined(CONFIG_DISK_ACCESS)
        std::uint32_t capacity = 0U;
        if (disk_access_ioctl(sd_disk_name_from_config<Config>(), DISK_IOCTL_GET_SECTOR_COUNT, &capacity) != 0)
        {
            return 0U;
        }
        return capacity;
#else
        return 0U;
#endif
    }
};

struct dma_api final
{
#if defined(CONFIG_DMA)
    /// @brief Returns the storage used for transfer state.
    template<typename Config>
    static atomic_t& transfer_state_storage() noexcept
    {
        static atomic_t state = static_cast<atomic_t>(dma_transfer_state::idle);
        return state;
    }

    /// @brief Updates the stored state of the transfer.
    template<typename Config>
    static void set_transfer_state(const dma_transfer_state state) noexcept
    {
        atomic_set(&transfer_state_storage<Config>(), static_cast<atomic_val_t>(state));
    }

    /// @brief Returns the stored state of the transfer.
    template<typename Config>
    static auto transfer_state() noexcept -> dma_transfer_state
    {
        return static_cast<dma_transfer_state>(atomic_get(&transfer_state_storage<Config>()));
    }

    /// @brief Handles completion of the configured DMA transfer.
    template<typename Config, auto Handler>
    static void completion_callback(const struct device* dev, void* user_data, const std::uint32_t channel,
                                    const int callback_status) noexcept
    {
        set_transfer_state<Config>((callback_status == DMA_STATUS_COMPLETE) || (callback_status == DMA_STATUS_BLOCK)
                                       ? dma_transfer_state::complete
                                       : dma_transfer_state::error);
        if constexpr (Handler != nullptr)
        {
            Handler(dev, user_data, channel, callback_status);
        }
    }
#endif

    /// @copybrief microhal::dma::controller::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_DMA)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }
        set_transfer_state<Config>(dma_transfer_state::idle);
        return true;
#else
        return false;
#endif
    }

    /// @copybrief microhal::dma::controller::start_transfer
    template<typename Config, auto Handler>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static bool start_transfer(const std::uint32_t src_addr, const std::uint32_t dst_addr,
                               const std::uint32_t length) noexcept
    {
#if defined(CONFIG_DMA)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        struct dma_block_config block_cfg
        {
        };
        block_cfg.source_address = src_addr;
        block_cfg.dest_address   = dst_addr;
        block_cfg.block_size     = length;

        struct dma_config dma_cfg
        {
        };
        dma_cfg.channel_direction    = MEMORY_TO_MEMORY;
        dma_cfg.source_data_size     = 1U;
        dma_cfg.dest_data_size       = 1U;
        dma_cfg.source_burst_length  = 1U;
        dma_cfg.dest_burst_length    = 1U;
        dma_cfg.block_count          = 1U;
        dma_cfg.complete_callback_en = 1U;
        dma_cfg.dma_callback         = completion_callback<Config, Handler>;
        dma_cfg.head_block           = &block_cfg;

        set_transfer_state<Config>(dma_transfer_state::active);
        if ((dma_config(dev, dma_channel_index<Config>(), &dma_cfg) == 0) &&
            (dma_start(dev, dma_channel_index<Config>()) == 0))
        {
            return true;
        }
        set_transfer_state<Config>(dma_transfer_state::error);
        return false;
#else
        (void)src_addr;
        (void)dst_addr;
        (void)length;
        (void)Handler;
        return false;
#endif
    }

    /// @copybrief microhal::dma::controller::abort
    template<typename Config>
    static bool abort() noexcept
    {
#if defined(CONFIG_DMA)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev) || (dma_stop(dev, dma_channel_index<Config>()) != 0))
        {
            return false;
        }
        set_transfer_state<Config>(dma_transfer_state::idle);
        return true;
#else
        return false;
#endif
    }

    /// @copybrief microhal::dma::controller::transfer_status
    template<typename Config>
    static result<dma_transfer_state> transfer_status() noexcept
    {
#if defined(CONFIG_DMA)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        struct dma_status dma_status
        {
        };
        const int status_result = dma_get_status(dev, dma_channel_index<Config>(), &dma_status);
        if (status_result == -ENOSYS)
        {
            return status::unsupported;
        }
        if (status_result != 0)
        {
            return status::error;
        }
        if (dma_status.busy)
        {
            return dma_transfer_state::active;
        }

        const dma_transfer_state current_state = transfer_state<Config>();
        return (current_state == dma_transfer_state::active) ? dma_transfer_state::complete : current_state;
#else
        return status::unsupported;
#endif
    }
};

struct pwm_api final
{
    /// @copybrief microhal::pwm::output::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_PWM)
        const struct pwm_dt_spec* spec = pwm_spec_from_config<Config>();
        return (spec != nullptr) && device_is_ready(spec->dev);
#else
        return false;
#endif
    }

    /// @copybrief microhal::pwm::output::set_duty_cycle
    template<typename Config>
    static void set_duty_cycle(const std::uint16_t duty_permille) noexcept
    {
#if defined(CONFIG_PWM)
        const struct pwm_dt_spec* spec = pwm_spec_from_config<Config>();
        if ((spec == nullptr) || !device_is_ready(spec->dev) || (Config::frequency_hz == 0U))
        {
            return;
        }

        const std::uint32_t period_ns = static_cast<std::uint32_t>(1000000000ULL / Config::frequency_hz);
        const std::uint32_t pulse_ns =
            static_cast<std::uint32_t>((static_cast<std::uint64_t>(period_ns) * duty_permille) / 1000U);
        (void)pwm_set(spec->dev, spec->channel, period_ns, pulse_ns, spec->flags);
        (void)duty_permille;
#else
        (void)duty_permille;
#endif
    }

    /// @copybrief microhal::pwm::output::start
    template<typename Config>
    static bool start() noexcept
    {
#if defined(CONFIG_PWM)
        return initialize<Config>();
#else
        return false;
#endif
    }

    /// @copybrief microhal::pwm::output::stop
    template<typename Config>
    static bool stop() noexcept
    {
#if defined(CONFIG_PWM)
        const struct pwm_dt_spec* spec = pwm_spec_from_config<Config>();
        if ((spec == nullptr) || !device_is_ready(spec->dev) || (Config::frequency_hz == 0U))
        {
            return false;
        }

        const std::uint32_t period_ns = static_cast<std::uint32_t>(1000000000ULL / Config::frequency_hz);
        return pwm_set(spec->dev, spec->channel, period_ns, 0U, spec->flags) == 0;
#else
        return false;
#endif
    }
};

struct watchdog_api final
{
    /// @brief Installs the timeout once and starts the watchdog once; repeated calls after a start return ok.
    template<typename Config>
    static status initialize() noexcept
    {
#if defined(CONFIG_WATCHDOG)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        auto& state = watchdog_state_for<Config>();
        if (state.started)
        {
            return status::ok;
        }

        // Many Zephyr drivers reject a second install (STM32 IWDG returns -ENOMEM), so keep a valid channel across a
        // failed setup and never store a negative error code as the channel.
        if (state.channel < 0)
        {
            struct wdt_timeout_cfg timeout_cfg
            {
            };
            timeout_cfg.window.min = Config::window_mode ? (Config::timeout_ms / 2U) : 0U;
            timeout_cfg.window.max = Config::timeout_ms;
            timeout_cfg.callback   = nullptr;
            timeout_cfg.flags      = WDT_FLAG_RESET_SOC;

            const int channel = wdt_install_timeout(dev, &timeout_cfg);
            if (channel < 0)
            {
                return driver_status(channel);
            }
            state.channel = channel;
        }

        const int setup = wdt_setup(dev, watchdog_setup_options<Config>());
        if (setup != 0)
        {
            return driver_status(setup);
        }
        state.started = true;
        return status::ok;
#else
        (void)sizeof(Config);
        return status::unsupported;
#endif
    }

    /// @brief Starts the watchdog if @ref initialize has not already started it.
    template<typename Config>
    static status start() noexcept
    {
        return initialize<Config>();
    }

    /// @copybrief microhal::watchdog::timer::refresh
    template<typename Config>
    static status refresh() noexcept
    {
#if defined(CONFIG_WATCHDOG)
        const struct device* dev   = device_from_config<Config>();
        const auto&          state = watchdog_state_for<Config>();
        if ((dev == nullptr) || !device_is_ready(dev) || !state.started)
        {
            return status::error;
        }

        return driver_status(wdt_feed(dev, state.channel));
#else
        (void)sizeof(Config);
        return status::unsupported;
#endif
    }
};

struct i2s_api final
{
#if defined(CONFIG_I2S)
    enum class phase : std::uint8_t
    {
        idle,
        running,
        drop_pending
    };

    template<typename Config>
    static inline bool initialized{false};

    template<typename Config, i2s_dir Direction>
    struct stream final
    {
        static inline phase state{phase::idle};

        static const struct device* port() noexcept
        {
            if constexpr (Direction == I2S_DIR_TX && requires { Config::binding::tx_device; })
            {
                return Config::binding::tx_device;
            }
            else if constexpr (Direction == I2S_DIR_RX && requires { Config::binding::rx_device; })
            {
                return Config::binding::rx_device;
            }
            else
            {
                return device_from_config<Config>();
            }
        }

        static status configure(const struct i2s_config* cfg) noexcept
        {
            if (cfg == nullptr || cfg->mem_slab == nullptr || cfg->block_size == 0U ||
                cfg->block_size > cfg->mem_slab->info.block_size || cfg->word_size != 16U || cfg->frame_clk_freq == 0U)
            {
                return status::invalid_argument;
            }
            if (port() == nullptr || !device_is_ready(port()))
            {
                return status::error;
            }
            return driver_status(i2s_configure(port(), Direction, cfg));
        }

        static status queue(std::span<const std::uint16_t> samples) noexcept
        {
            // Zephyr copies into the TX slab and releases the block if queueing fails.
            // Its API accepts a mutable pointer even though it copies from the source.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
            return driver_status(
                i2s_buf_write(port(), const_cast<std::uint16_t*>(samples.data()), samples.size_bytes()));
        }

        static status start(i2s_dir direction = Direction) noexcept
        {
            if (state == phase::running)
            {
                return status::ok;
            }
            if (state == phase::drop_pending)
            {
                return status::busy;
            }
            const int result_code = i2s_trigger(port(), direction, I2S_TRIGGER_START);
            if (result_code != 0)
            {
                // A queued TX block belongs to the driver even when START fails.
                state              = phase::drop_pending;
                const auto dropped = drop(direction);
                return dropped != status::ok ? dropped : driver_status(result_code);
            }
            state = phase::running;
            return status::ok;
        }

        static status drop(i2s_dir direction = Direction) noexcept
        {
            if (state == phase::idle)
            {
                return status::ok;
            }
            const int result_code = i2s_trigger(port(), direction, I2S_TRIGGER_DROP);
            state                 = result_code == 0 ? phase::idle : phase::drop_pending;
            return driver_status(result_code);
        }
    };
#endif

    /// @copybrief microhal::i2s::interface::initialize
    template<typename Config>
    static status initialize() noexcept
    {
#if defined(CONFIG_I2S)
        using tx = stream<Config, I2S_DIR_TX>;
        using rx = stream<Config, I2S_DIR_RX>;
        if (tx::state != phase::idle || rx::state != phase::idle)
        {
            return status::busy;
        }
        initialized<Config> = false;
        const auto* tx_cfg  = i2s_tx_config_from_config<Config>();
        const auto* rx_cfg  = i2s_rx_config_from_config<Config>();
        if (!tx_cfg && !rx_cfg)
        {
            return status::invalid_argument;
        }
        auto result_code = tx_cfg ? tx::configure(tx_cfg) : status::ok;
        if (result_code == status::ok && rx_cfg)
        {
            result_code = rx::configure(rx_cfg);
        }
        initialized<Config> = result_code == status::ok;
        return result_code;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::i2s::interface::transmit_blocking
    template<typename Config>
    static status transmit_blocking(const std::span<const std::uint16_t> samples) noexcept
    {
#if defined(CONFIG_I2S)
        using tx = stream<Config, I2S_DIR_TX>;
        if (!i2s_tx_config_from_config<Config>())
        {
            return status::unsupported;
        }
        if (!initialized<Config>)
        {
            return status::error;
        }
        if (tx::state == phase::drop_pending)
        {
            return status::busy;
        }
        using rx = stream<Config, I2S_DIR_RX>;
        if (tx::state == phase::idle && rx::state != phase::idle && tx::port() == rx::port())
        {
            return status::busy;
        }
        const auto queued = tx::queue(samples);
        return queued == status::ok ? tx::start() : queued;
#else
        (void)samples;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::i2s::interface::receive_blocking
    template<typename Config>
    static status receive_blocking(const std::span<std::uint16_t> samples) noexcept
    {
#if defined(CONFIG_I2S)
        using rx        = stream<Config, I2S_DIR_RX>;
        const auto* cfg = i2s_rx_config_from_config<Config>();
        if (!cfg)
        {
            return status::unsupported;
        }
        if (!initialized<Config>)
        {
            return status::error;
        }
        if (!cfg->mem_slab || samples.size_bytes() != cfg->block_size)
        {
            return status::invalid_argument;
        }
        using tx = stream<Config, I2S_DIR_TX>;
        if (rx::state == phase::idle && tx::state != phase::idle && rx::port() == tx::port())
        {
            return status::busy;
        }
        const auto started = rx::start();
        if (started != status::ok)
        {
            return started;
        }

        void*       block       = nullptr;
        std::size_t bytes_read  = 0U;
        const int   result_code = i2s_read(rx::port(), &block, &bytes_read);
        if (result_code != 0)
        {
            return driver_status(result_code);
        }
        if (bytes_read == samples.size_bytes())
        {
            std::memcpy(samples.data(), block, bytes_read);
        }
        k_mem_slab_free(cfg->mem_slab, block);
        return bytes_read == samples.size_bytes() ? status::ok : status::io_error;
#else
        (void)samples;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::i2s::interface::transfer_blocking
    template<typename Config>
    static status transfer_blocking(std::span<const std::uint16_t> transmit_buffer,
                                    std::span<std::uint16_t>       receive_buffer) noexcept
    {
#if defined(CONFIG_I2S)
        const auto* cfg = i2s_rx_config_from_config<Config>();
        if (!cfg)
        {
            return status::unsupported;
        }
        if (receive_buffer.size_bytes() != cfg->block_size)
        {
            return status::invalid_argument;
        }
        using tx = stream<Config, I2S_DIR_TX>;
        using rx = stream<Config, I2S_DIR_RX>;
        if (rx::state == phase::drop_pending)
        {
            return status::busy;
        }
        if (tx::port() == rx::port())
        {
            // A shared controller has one READY state. Queue before the single duplex START.
            const auto* tx_cfg = i2s_tx_config_from_config<Config>();
            if (!tx_cfg)
            {
                return status::unsupported;
            }
            if (tx_cfg->block_size != cfg->block_size || transmit_buffer.size_bytes() != tx_cfg->block_size)
            {
                return status::invalid_argument;
            }
            if (!initialized<Config>)
            {
                return status::error;
            }
            if (tx::state != rx::state)
            {
                return status::busy;
            }
            const auto queued = tx::queue(transmit_buffer);
            if (queued != status::ok)
            {
                return queued;
            }
            const auto started = tx::start(I2S_DIR_BOTH);
            rx::state          = tx::state;
            if (started != status::ok)
            {
                return started;
            }
            const auto received = receive_blocking<Config>(receive_buffer);
            if (received == status::ok)
            {
                return received;
            }
            const auto dropped = stop<Config>();
            return dropped == status::ok ? received : dropped;
        }
        const auto sent = transmit_blocking<Config>(transmit_buffer);
        return sent == status::ok ? receive_blocking<Config>(receive_buffer) : sent;
#else
        (void)transmit_buffer;
        (void)receive_buffer;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::i2s::interface::stop
    template<typename Config>
    static status stop() noexcept
    {
#if defined(CONFIG_I2S)
        using tx = stream<Config, I2S_DIR_TX>;
        using rx = stream<Config, I2S_DIR_RX>;
        if (tx::state != phase::idle && rx::state != phase::idle && tx::port() == rx::port())
        {
            const auto dropped = tx::drop(I2S_DIR_BOTH);
            rx::state          = tx::state;
            {
                return dropped;
            }
        }
        const auto received = rx::drop();
        const auto sent     = tx::drop();
        return received != status::ok ? received : sent;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::i2s::interface::start_dma_tx
    template<typename Config, auto Handler>
    static status start_dma_tx(std::span<const std::uint16_t> /*unused*/) noexcept
    {
        return status::unsupported;
    }
};

struct rcc_api final
{
    /// @copybrief microhal::rcc::clock_controller::configure
    template<typename Config>
    static bool configure() noexcept
    {
#if defined(CONFIG_CLOCK_CONTROL)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return false;
        }

        clock_control_subsys_t subsys = clock_subsys_from_config<Config>();
        if (subsys == nullptr)
        {
            return true;
        }

        return clock_control_on(dev, subsys) == 0;
#else
        return false;
#endif
    }

    /// @brief Returns the system-clock frequency in hertz.
    template<typename Config>
    static std::uint32_t get_system_clock_hz() noexcept
    {
#if defined(CONFIG_CLOCK_CONTROL)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return 0U;
        }

        clock_control_subsys_t subsys = clock_subsys_from_config<Config>();
        if (subsys == nullptr)
        {
            return 0U;
        }

        std::uint32_t rate = 0U;
        if (clock_control_get_rate(dev, subsys, &rate) != 0)
        {
            return 0U;
        }

        return rate;
#else
        return 0U;
#endif
    }

    /// @copybrief microhal::rcc::clock_controller::enable_peripheral_clock
    template<typename Config>
    static status enable_peripheral_clock(const peripheral_kind peripheral, const std::uint8_t instance) noexcept
    {
#if defined(CONFIG_CLOCK_CONTROL)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        clock_control_subsys_t subsys = clock_subsys_from_config<Config>();
        if (subsys != nullptr)
        {
            return (clock_control_on(dev, subsys) == 0) ? status::ok : status::error;
        }

        (void)peripheral;
        (void)instance;
        return status::unsupported;
#else
        (void)peripheral;
        (void)instance;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::rcc::clock_controller::disable_peripheral_clock
    template<typename Config>
    static status disable_peripheral_clock(const peripheral_kind peripheral, const std::uint8_t instance) noexcept
    {
#if defined(CONFIG_CLOCK_CONTROL)
        const struct device* dev = device_from_config<Config>();
        if ((dev == nullptr) || !device_is_ready(dev))
        {
            return status::error;
        }

        clock_control_subsys_t subsys = clock_subsys_from_config<Config>();
        if (subsys != nullptr)
        {
            return (clock_control_off(dev, subsys) == 0) ? status::ok : status::error;
        }

        (void)peripheral;
        (void)instance;
        return status::unsupported;
#else
        (void)peripheral;
        (void)instance;
        return status::unsupported;
#endif
    }
};

struct crc_api final
{
    /// @brief Reports whether Zephyr software CRC support is enabled.
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CONFIG_CRC)
        return true;
#else
        return false;
#endif
    }

    /// @brief Calculates the configured checksum.
    template<typename Config>
    static std::uint32_t calculate(const std::span<const std::uint8_t> data) noexcept
    {
#if defined(CONFIG_CRC)
        return crc32_ieee(data.data(), data.size());
#else
        (void)data;
        return 0U;
#endif
    }

    /// @brief Performs no operation; the software CRC has no persistent state.
    template<typename Config>
    static void reset() noexcept
    {
#if defined(CONFIG_CRC)
        // Software CRC doesn't need reset
#endif
    }

    /// @copybrief microhal::crc::accelerator::get_random
    template<typename Config>
    static std::uint32_t get_random() noexcept
    {
#if defined(CONFIG_ENTROPY_HAS_DRIVER)
        (void)sizeof(Config);
        return sys_rand32_get();
#else
        return 0U;
#endif
    }

    /// @copybrief microhal::crc::accelerator::read_random
    template<typename Config>
    static result<std::uint32_t> read_random() noexcept
    {
#if defined(CONFIG_CSPRNG_ENABLED) && !defined(CONFIG_TEST_CSPRNG_GENERATOR)
        std::uint32_t value{};
        const int     rc = sys_csrand_get(&value, sizeof(value));
        if (rc != 0)
            return driver_status(rc);
        return value;
#else
        return status::unsupported;
#endif
    }
};

}  // namespace microhal::backends::zephyr

namespace microhal
{

/// @brief Describes the backend's peripheral APIs and compile-time capabilities.
template<>
struct backend_traits<zephyr_tag> final
{
    using backend_tag  = zephyr_tag;
    using gpio_api     = backends::zephyr::gpio_api;
    using i2c_api      = backends::zephyr::i2c_api;
    using spi_api      = backends::zephyr::spi_api;
    using qspi_api     = backends::zephyr::qspi_api;
    using uart_api     = backends::zephyr::uart_api;
    using rtc_api      = backends::zephyr::rtc_api;
    using flash_api    = backends::zephyr::flash_api;
    using timer_api    = backends::zephyr::timer_api;
    using adc_api      = backends::zephyr::adc_api;
    using dac_api      = backends::zephyr::dac_api;
    using can_api      = backends::zephyr::can_api;
    using usb_api      = backends::zephyr::usb_api;
    using ethernet_api = backends::zephyr::ethernet_api;
    using sd_api       = backends::zephyr::sd_api;
    using dma_api      = backends::zephyr::dma_api;
    using pwm_api      = backends::zephyr::pwm_api;
    using watchdog_api = backends::zephyr::watchdog_api;
    using i2s_api      = backends::zephyr::i2s_api;
    using rcc_api      = backends::zephyr::rcc_api;
    using crc_api      = backends::zephyr::crc_api;

    static constexpr vendor_kind      vendor = vendor_kind::zephyr;
    static constexpr backend_kind     kind   = backend_kind::zephyr_driver_model;
    static constexpr std::string_view name{"zephyr-driver-model"};
    static constexpr std::uint32_t    gpio_port_count{32U};
    static constexpr std::uint32_t    gpio_pins_per_port{32U};
    static constexpr std::uint32_t    gpio_alternate_function_count{32U};

    /// @brief Reports the backend's GPIO capabilities.
    static consteval struct gpio_capability gpio_capability() noexcept
    {
        return {.supported          = true,
                .blocking           = true,
                .non_blocking       = true,
                .isr                = true,
                .dma                = false,
                .instance_count     = gpio_port_count,
                .max_frequency_hz   = 0U,
                .alternate_function = true,
                .output_toggle      = true};
    }

    /// @brief Reports the backend's I2C capabilities.
    static consteval struct i2c_capability i2c_capability() noexcept
    {
        return {.supported          = true,
                .blocking           = true,
                .non_blocking       = false,
                .isr                = false,
                .dma                = false,
                .instance_count     = 8U,
                .max_frequency_hz   = 1'000'000U,
                .ten_bit_addressing = false,
                .repeated_start     = true,
                .address_probe      = true,
                .bus_recovery       = true,
                .clock_stretching   = true,
                .smbus_pec          = true};
    }

    /// @brief Reports the backend's SPI capabilities.
    static consteval struct spi_capability spi_capability() noexcept
    {
#if defined(__ZEPHYR__) && !defined(CONFIG_SPI)
        return {};
#endif
#if defined(CONFIG_SPI) && defined(CONFIG_SPI_ASYNC)
        constexpr bool async_available = true;
#else
        constexpr bool async_available = false;
#endif
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = async_available,
                .isr              = async_available,
                .dma              = false,
                .instance_count   = 8U,
                .max_frequency_hz = 80'000'000U,
                .transmit_only    = true,
                .receive_only     = true,
                .async_transfer   = async_available};
    }

    /// @brief Reports the backend's QSPI capabilities.
    static consteval struct qspi_capability qspi_capability() noexcept
    {
#if defined(CONFIG_FLASH)
        return {.supported         = true,
                .blocking          = true,
                .non_blocking      = false,
                .isr               = false,
                .dma               = false,
                .instance_count    = 1U,
                .max_frequency_hz  = 96'000'000U,
                .quad_mode         = true,
                .dual_mode         = true,
                .octo_mode         = false,
                .ddr_mode          = false,
                .command_transfer  = true,
                .memory_mapped     = false,
                .max_address_bytes = 4U};
#else
        return {};
#endif
    }

    /// @brief Reports the backend's UART capabilities.
    /// @details In a Zephyr build, interrupt-driven receive (and therefore the non-blocking and ISR capabilities) is
    /// only available with @c CONFIG_SERIAL and @c CONFIG_UART_INTERRUPT_DRIVEN. Hosted builds keep the full model.
    static consteval struct uart_capability uart_capability() noexcept
    {
#if (!defined(__ZEPHYR__) && !defined(CONFIG_ZEPHYR_KERNEL)) || \
    (defined(CONFIG_SERIAL) && defined(CONFIG_UART_INTERRUPT_DRIVEN))
        constexpr bool interrupt_driven = true;
#else
        constexpr bool interrupt_driven = false;
#endif
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = interrupt_driven,
                .isr              = interrupt_driven,
                .dma              = false,
                .instance_count   = 12U,
                .max_frequency_hz = 12'500'000U,
                .fifo             = true,
                .lpuart           = true,
                .autobaud         = false,
                .fifo_depth       = 64U,
                .data_bits_mask   = uart_data_bits_mask(uart_data_bits::eight)};
    }

    /// @brief Reports the backend's RTC capabilities.
    static consteval struct rtc_capability rtc_capability() noexcept
    {
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = true,
                .isr              = true,
                .dma              = false,
                .instance_count   = 2U,
                .max_frequency_hz = 0U,
                .periodic         = true,
                .alarm            = false,
                .calendar         = false,
                .subsecond        = false};
    }

    /// @brief Reports the backend's flash capabilities.
    static consteval struct flash_capability flash_capability() noexcept
    {
        return {.supported          = true,
                .blocking           = true,
                .non_blocking       = false,
                .isr                = false,
                .dma                = false,
                .instance_count     = 2U,
                .max_frequency_hz   = 0U,
                .alignment_bytes    = 4U,
                .erase_bytes        = 4'096U,
                .erase_region_query = true,
                .program_readback   = true};
    }

    /// @brief Reports the backend's timer capabilities.
    /// @details Compare needs counter alarms with guard-period support; input capture needs CONFIG_COUNTER_CAPTURE and
    ///          driver support. The device's runtime channel count may be lower than channel_count.
    static consteval struct timer_capability timer_capability() noexcept
    {
#if defined(__ZEPHYR__) && !defined(CONFIG_COUNTER)
        return {};
#endif
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = false,
                .isr              = true,
                .dma              = false,
                .instance_count   = 16U,
                .max_frequency_hz = 200'000'000U,
                .capture_compare  = true,
                .periodic         = true,
                .channel_count    = 4U,
                .period_readback  = true};
    }

    /// @brief Reports the backend's ADC capabilities.
    static consteval struct adc_capability adc_capability() noexcept
    {
        return {.supported          = true,
                .blocking           = true,
                .non_blocking       = true,
                .isr                = true,
                .dma                = false,
                .instance_count     = 3U,
                .max_frequency_hz   = 36'000'000U,
                .resolution_bits    = 12U,
                .channel_count      = 16U,
                .differential       = true,
                .oversampling       = true,
                .sequential_scan    = true,
                .voltage_conversion = true};
    }

    /// @brief Reports the backend's DAC capabilities.
    static consteval struct dac_capability dac_capability() noexcept
    {
        return {.supported           = true,
                .blocking            = true,
                .non_blocking        = false,
                .isr                 = false,
                .dma                 = false,
                .instance_count      = 2U,
                .max_frequency_hz    = 0U,
                .resolution_bits     = 12U,
                .dual_mode           = true,
                .waveform_generation = false,
                .voltage_conversion  = true,
                .sequence_write      = true};
    }

    /// @brief Reports the backend's CAN capabilities.
    static consteval struct can_capability can_capability() noexcept
    {
        return {.supported            = true,
                .blocking             = true,
                .non_blocking         = false,
                .isr                  = false,
                .dma                  = false,
                .instance_count       = 2U,
                .max_frequency_hz     = 1'000'000U,
                .can_fd               = false,
                .time_triggered       = false,
                .mailbox_count        = 3U,
                .filter_banks         = 14U,
                .extended_ids         = true,
                .remote_frames        = true,
                .rx_interrupt         = false,
                .timing_configuration = true,
                .state_query          = true,
                .bus_recovery         = true,
                .max_bitrate          = 1'000'000U};
    }

    /// @brief Reports the backend's USB capabilities.
    static consteval struct usb_capability usb_capability() noexcept
    {
#if defined(CONFIG_USB_DEVICE_STACK)
        return {.supported             = true,
                .blocking              = true,
                .non_blocking          = false,
                .isr                   = false,
                .dma                   = false,
                .instance_count        = 1U,
                .max_frequency_hz      = 0U,
                .device                = true,
                .host                  = false,
                .otg                   = false,
                .high_speed            = false,
                .endpoint_count        = 6U,
                .endpoint_transfer     = true,
                .endpoint_stall        = true,
                .max_packet_size_bytes = 64U};
#else
        return {};
#endif
    }

    /// @brief Reports the backend's Ethernet capabilities.
    static consteval struct ethernet_capability ethernet_capability() noexcept
    {
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = false,
                .isr              = false,
                .dma              = false,
                .instance_count   = 1U,
                .max_frequency_hz = 100'000'000U,
                .checksum_offload = false,
                .ptp_timestamp    = false,
                .vlan_filter      = false,
                .gigabit          = false,
                .mtu_bytes        = 1518U};
    }

    /// @brief Reports the backend's SD capabilities.
    static consteval struct sd_capability sd_capability() noexcept
    {
#if defined(CONFIG_SDHC) || defined(CONFIG_DISK_ACCESS)
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = false,
                .isr              = false,
                .dma              = false,
                .instance_count   = 1U,
                .max_frequency_hz = 50'000'000U,
                .high_speed       = false,
                .uhs              = false,
                .bus_width_4      = true,
                .bus_width_8      = false,
                .block_size_bytes = 512U,
                .block_io         = true,
                .erase            = false,
                .capacity_query   = true,
                .bus_width_1      = true};
#else
        return {};
#endif
    }

    /// @brief Reports the backend's DMA capabilities.
    static consteval struct dma_capability dma_capability() noexcept
    {
        return {.supported           = true,
                .blocking            = false,
                .non_blocking        = true,
                .isr                 = true,
                .dma                 = true,
                .instance_count      = 2U,
                .max_frequency_hz    = 0U,
                .stream_count        = 8U,
                .channel_count       = 8U,
                .mem_to_mem          = true,
                .fifo                = false,
                .double_buffer       = false,
                .transfer_status     = true,
                .abort               = true,
                .completion_callback = true,
                .address_width_bits  = 32U};
    }

    /// @brief Reports the backend's PWM capabilities.
    static consteval struct pwm_capability pwm_capability() noexcept
    {
        return {.supported            = true,
                .blocking             = true,
                .non_blocking         = true,
                .isr                  = true,
                .dma                  = true,
                .instance_count       = 16U,
                .max_frequency_hz     = 200'000'000U,
                .channel_count        = 4U,
                .complementary_output = true,
                .dead_time            = true,
                .runtime_duty_update  = true,
                .runtime_start_stop   = true};
    }

    /// @brief Reports the backend's watchdog capabilities.
    static consteval struct watchdog_capability watchdog_capability() noexcept
    {
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = false,
                .isr              = true,
                .dma              = false,
                .instance_count   = 2U,
                .max_frequency_hz = 0U,
                .independent      = true,
                .window           = true,
                .min_timeout_ms   = 0U,
                .max_timeout_ms   = 32'000U,
                .runtime_refresh  = true,
                .reset_on_timeout = true};
    }

    /// @brief Reports the backend's I2S capabilities.
    static consteval struct i2s_capability i2s_capability() noexcept
    {
#if defined(CONFIG_I2S)
        return {.supported           = true,
                .blocking            = true,
                .non_blocking        = false,
                .isr                 = false,
                .dma                 = false,
                .instance_count      = 3U,
                .max_frequency_hz    = 42'000'000U,
                .full_duplex         = true,
                .master_mode         = true,
                .slave_mode          = true,
                .master_clock_output = true,
                .max_sample_rate     = 192'000U,
                .transmit_dma        = false,
                .receive_dma         = false,
                .sample_bits         = 16U};
#else
        return {};
#endif
    }

    /// @brief Reports the backend's RCC capabilities.
    static consteval struct rcc_capability rcc_capability() noexcept
    {
        return {.supported               = true,
                .blocking                = true,
                .non_blocking            = false,
                .isr                     = false,
                .dma                     = false,
                .instance_count          = 1U,
                .max_frequency_hz        = 0U,
                .pll_config              = false,
                .hse                     = false,
                .lse                     = false,
                .max_system_clock_hz     = 200'000'000U,
                .clock_configuration     = true,
                .peripheral_clock_gating = true,
                .system_clock_readback   = true};
    }

    /// @brief Reports the backend's CRC capabilities.
    static consteval struct crc_capability crc_capability() noexcept
    {
#if defined(CONFIG_ENTROPY_HAS_DRIVER)
        constexpr bool rng_available = true;
#else
        constexpr bool rng_available = false;
#endif
        return {.supported               = true,
                .blocking                = true,
                .non_blocking            = false,
                .isr                     = false,
                .dma                     = false,
                .instance_count          = 1U,
                .max_frequency_hz        = 0U,
                .hardware_crc32          = false,
                .programmable_polynomial = false,
                .random_number_generator = rng_available,
                .seed_configurable       = false,
                .output_xor_configurable = false,
                .checksum_width_bits     = 32U};
    }

    /// @brief Checks whether the GPIO pin is valid for the backend.
    template<typename PinConfig>
    static consteval bool is_valid_gpio_pin() noexcept
    {
        return (PinConfig::port_index < gpio_port_count) && (PinConfig::pin_index < gpio_pins_per_port);
    }

    /// @brief Checks whether the alternate function is valid for the backend.
    template<typename PinConfig>
    static consteval bool is_valid_alternate_function() noexcept
    {
        return (PinConfig::alternate_function == gpio_no_alternate) ||
               (PinConfig::alternate_function < gpio_alternate_function_count);
    }
};

}  // namespace microhal

#endif  // MICROHAL_BACKENDS_ZEPHYR_TRAITS_HPP
