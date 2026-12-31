// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file main.cpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#include <array>
#include <span>

#include <zephyr/drivers/gpio.h>
#if defined(CONFIG_GPIO_EMUL)
#include <zephyr/drivers/gpio/gpio_emul.h>
#endif
#include <zephyr/ztest.h>
#if DT_NODE_EXISTS(DT_NODELABEL(microhal_uart_emul)) && defined(CONFIG_UART_EMUL)
#include <zephyr/drivers/serial/uart_emul.h>
#define MICROHAL_TEST_UART_EMUL 1
#endif

#include "examples/zephyr_board_bindings.hpp"
#include "microhal/core/backend_selector.hpp"
#include "microhal/crc/crc.hpp"
#include "microhal/dma/dma.hpp"
#include "microhal/flash/flash.hpp"
#include "microhal/gpio/gpio.hpp"
#include "microhal/i2c/i2c.hpp"
#include "microhal/i2s/i2s.hpp"
#include "microhal/spi/spi.hpp"
#include "microhal/timers/timer.hpp"
#include "microhal/uart/uart.hpp"
#include "microhal/watchdog/watchdog.hpp"
#include "watchdog_fixture.hpp"

namespace board = microhal::examples::zephyr_board;

using zephyr_backend = microhal::zephyr_tag;

static_assert(microhal::backend_registry.size() == 1U);

struct timer_compile_config final
{
    static constexpr const struct device* device{nullptr};
};

struct dma_compile_config final
{
    static constexpr const struct device* device{nullptr};
    static constexpr std::uint8_t         channel{0U};
};

struct i2c_compile_config final
{
    static constexpr const struct device*       device{nullptr};
    static constexpr std::uint8_t               instance_index{0U};
    static constexpr std::uint32_t              clock_hz{100'000U};
    static constexpr microhal::i2c_address_mode address_mode{microhal::i2c_address_mode::seven_bit};
    static constexpr bool                       enable_dma{false};
    static constexpr bool                       enable_interrupts{false};
};

using flash_compile_config = microhal::flash::flash_config<4U, 4'096U>;

static_assert(microhal::GpioPinConcept<zephyr_backend, board::status_led_cfg>);
static_assert(microhal::UartConcept<zephyr_backend, board::console_uart_cfg>);
static_assert(microhal::I2cMasterConcept<zephyr_backend, i2c_compile_config>);
static_assert(microhal::FlashConcept<zephyr_backend, flash_compile_config>);

void dma_compile_callback(const struct device*, void*, std::uint32_t, int) noexcept {}

void zephyr_extended_peripheral_compile_smoke() noexcept
{
    using timer_api = microhal::backend_traits<zephyr_backend>::timer_api;
    using dma_api   = microhal::backend_traits<zephyr_backend>::dma_api;
    std::array<std::uint8_t, 1U> tx{};
    std::array<std::uint8_t, 1U> rx{};
    (void)timer_api::start<timer_compile_config>();
    (void)timer_api::stop<timer_compile_config>();
    (void)timer_api::set_period<timer_compile_config>(1000U);
    (void)dma_api::template start_transfer<dma_compile_config, dma_compile_callback>(0U, 0U, 1U);
    (void)dma_api::transfer_status<dma_compile_config>();
    (void)microhal::i2c::master<zephyr_backend, i2c_compile_config>::write_read_blocking(0x48U, tx, rx);
    (void)microhal::flash::controller<zephyr_backend, flash_compile_config>::erase_region(0U);
}

// gpio_emul only reports input-enabled pins through gpio_pin_get, so read the emulated output latch directly.
static int status_led_level() noexcept
{
#if defined(CONFIG_GPIO_EMUL)
    return gpio_emul_output_get(board::status_led_binding::spec.port, board::status_led_binding::spec.pin);
#else
    return gpio_pin_get_dt(&board::status_led_binding::spec);
#endif
}

ZTEST(microhal_zephyr, test_status_led_gpio_binding)
{
    zassert_true(device_is_ready(board::status_led_binding::spec.port), "led0 GPIO device must be ready");

    zassert_equal(board::status_led::configure(), microhal::status::ok, "led0 GPIO configuration must succeed");
    board::status_led::clear();
    zassert_equal(status_led_level(), 0, "led0 should read low after clear");

    board::status_led::set();
    zassert_equal(status_led_level(), 1, "led0 should read high after set");

    board::status_led::clear();
}

#if defined(CONFIG_GPIO_EMUL) && DT_NODE_HAS_COMPAT(DT_NODELABEL(gpio0), zephyr_gpio_emul)
#define MICROHAL_TEST_GPIO_EMUL 1
#endif

#if defined(MICROHAL_TEST_GPIO_EMUL) || defined(DEVICE_API)
template<typename Binding, microhal::gpio_mode Mode,
         microhal::gpio_interrupt_trigger Trigger = microhal::gpio_interrupt_trigger::rising>
struct test_pin_cfg final
{
    using binding = Binding;

    static constexpr microhal::gpio_mode              mode{Mode};
    static constexpr microhal::gpio_pull              pull{microhal::gpio_pull::none};
    static constexpr microhal::gpio_speed             speed{microhal::gpio_speed::low};
    static constexpr microhal::gpio_interrupt_trigger interrupt_trigger{Trigger};
};

static int rising_edges;

static void on_rising_edge() noexcept
{
    ++rising_edges;
}
#endif

#if defined(MICROHAL_TEST_GPIO_EMUL)
static int status_edges;

static void on_status_edge(const microhal::status result) noexcept
{
    if (result == microhal::status::ok)
        ++status_edges;
}

struct edge_input_binding final
{
    static constexpr gpio_dt_spec spec{.port = DEVICE_DT_GET(DT_NODELABEL(gpio0)), .pin = 5U, .dt_flags = 0U};
};

ZTEST(microhal_zephyr, test_gpio_interrupt_reaches_handler)
{
    using edge_input =
        microhal::gpio::pin<zephyr_backend, test_pin_cfg<edge_input_binding, microhal::gpio_mode::input>>;
    const struct device* port = edge_input_binding::spec.port;
    const gpio_pin_t     pin  = edge_input_binding::spec.pin;

    zassert_equal(edge_input::configure(), microhal::status::ok);
    zassert_ok(gpio_emul_input_set(port, pin, 0));
    zassert_equal(edge_input::enable_interrupt<on_rising_edge>(), microhal::status::ok);
    using other = microhal::gpio::pin<zephyr_backend, test_pin_cfg<edge_input_binding, microhal::gpio_mode::input,
                                                                   microhal::gpio_interrupt_trigger::falling>>;
    zassert_equal(other::disable_interrupt(), microhal::status::ok, "unregistered alias must leave the pin alone");
    zassert_ok(gpio_emul_input_set(port, pin, 1));
    zassert_equal(rising_edges, 1, "a rising edge must reach the microHAL handler");
    zassert_ok(gpio_emul_input_set(port, pin, 0));
    zassert_equal(rising_edges, 1, "a falling edge must not trigger a rising-edge handler");

    zassert_equal(edge_input::enable_interrupt<on_status_edge>(), microhal::status::ok);
    zassert_ok(gpio_emul_input_set(port, pin, 1));
    zassert_equal(rising_edges, 1, "enabling again must replace the previous handler");
    zassert_equal(status_edges, 1, "status-taking handlers receive status::ok");

    zassert_equal(edge_input::disable_interrupt(), microhal::status::ok);
    zassert_ok(gpio_emul_input_set(port, pin, 0));
    zassert_ok(gpio_emul_input_set(port, pin, 1));
    zassert_equal(status_edges, 1, "no edge may be delivered after disable_interrupt");
    zassert_equal(edge_input::disable_interrupt(), microhal::status::ok, "disabling twice is harmless");
    zassert_equal(board::status_led::enable_interrupt<on_rising_edge>(), microhal::status::invalid_argument,
                  "a pin without an interrupt trigger cannot enable an interrupt");
}
#endif

#if defined(DEVICE_API)
static int faulty_gpio_adds;
static int faulty_gpio_removes;
static int faulty_gpio_remove_result;

static int fail_gpio_init(const struct device*)
{
    return -EIO;
}

static int faulty_pin_configure(const struct device*, gpio_pin_t, gpio_flags_t)
{
    return -EIO;
}

static int faulty_port_write(const struct device*, gpio_port_pins_t)
{
    return -EBUSY;
}

// Models an interrupt line already claimed by another port, as on STM32 EXTI.
static int faulty_pin_interrupt_configure(const struct device*, gpio_pin_t, enum gpio_int_mode mode, enum gpio_int_trig)
{
    return (mode == GPIO_INT_MODE_DISABLED) ? 0 : -EBUSY;
}

static int faulty_manage_callback(const struct device*, struct gpio_callback*, bool set)
{
    ++(set ? faulty_gpio_adds : faulty_gpio_removes);
    return set ? 0 : faulty_gpio_remove_result;
}

static DEVICE_API(gpio, faulty_gpio_api) = {.pin_configure           = faulty_pin_configure,
                                            .port_set_bits_raw       = faulty_port_write,
                                            .port_clear_bits_raw     = faulty_port_write,
                                            .pin_interrupt_configure = faulty_pin_interrupt_configure,
                                            .manage_callback         = faulty_manage_callback};
static const gpio_driver_config faulty_gpio_config{.port_pin_mask = 0xFFU};
static gpio_driver_data         faulty_gpio_data{};
static gpio_driver_data         absent_gpio_data{};
DEVICE_DEFINE(faulty_gpio, "faulty_gpio", nullptr, nullptr, &faulty_gpio_data, &faulty_gpio_config, POST_KERNEL, 90,
              &faulty_gpio_api);
DEVICE_DEFINE(absent_gpio, "absent_gpio", fail_gpio_init, nullptr, &absent_gpio_data, &faulty_gpio_config, POST_KERNEL,
              90, &faulty_gpio_api);

struct faulty_gpio_binding final
{
    static constexpr gpio_dt_spec spec{.port = DEVICE_GET(faulty_gpio), .pin = 3U, .dt_flags = 0U};
};

struct absent_gpio_binding final
{
    static constexpr gpio_dt_spec spec{.port = DEVICE_GET(absent_gpio), .pin = 3U, .dt_flags = 0U};
};

ZTEST(microhal_zephyr, test_gpio_reports_device_and_driver_errors)
{
    using absent = microhal::gpio::pin<zephyr_backend, test_pin_cfg<absent_gpio_binding, microhal::gpio_mode::output>>;
    using faulty = microhal::gpio::pin<zephyr_backend, test_pin_cfg<faulty_gpio_binding, microhal::gpio_mode::input>>;

    zassert_false(device_is_ready(absent_gpio_binding::spec.port));
    zassert_equal(absent::configure(), microhal::status::error, "a not-ready GPIO device must not report ok");
    zassert_equal(absent::write(true), microhal::status::error);
    zassert_equal(absent::toggle(), microhal::status::error);
    zassert_equal(absent::enable_interrupt<on_rising_edge>(), microhal::status::error);
    zassert_equal(absent::disable_interrupt(), microhal::status::ok, "no handler means no device access");

    zassert_equal(faulty::configure(), microhal::status::io_error, "driver configuration errors are mapped");
    zassert_equal(faulty::write(true), microhal::status::busy, "driver write errors are mapped");
    zassert_equal(faulty::enable_interrupt<on_rising_edge>(), microhal::status::busy);
    zassert_equal(faulty_gpio_adds, 1);
    zassert_equal(faulty_gpio_removes, 1, "a failed enable must unregister its callback");
    zassert_equal(faulty::disable_interrupt(), microhal::status::ok);
    zassert_equal(faulty_gpio_removes, 1, "rollback must leave no registered callback");

    faulty_gpio_remove_result = -EIO;
    zassert_equal(faulty::enable_interrupt<on_rising_edge>(), microhal::status::io_error, "rollback failed");
    zassert_equal(faulty::enable_interrupt<on_rising_edge>(), microhal::status::io_error);
    zassert_equal(faulty_gpio_adds, 2, "a still-linked callback must not be added twice");
    faulty_gpio_remove_result      = 0;
    const int removes_before_retry = faulty_gpio_removes;
    zassert_equal(faulty::disable_interrupt(), microhal::status::ok);
    zassert_equal(faulty_gpio_removes, removes_before_retry + 1, "disable retries the failed removal");
}
#endif

ZTEST(microhal_zephyr, test_console_uart_binding)
{
    const bool initialized = microhal::uart_api_t<zephyr_backend>::template initialize<board::console_uart_cfg>();
    zassert_true(initialized, "console UART should be ready through the Zephyr binding");

    constexpr std::array<std::uint8_t, 24> payload{{'m', 'i', 'c', 'r', 'o', 'H', 'A', 'L', ' ',  'R',  'e', 'n',
                                                    'o', 'd', 'e', ' ', 't', 'e', 's', 't', '\r', '\n', '>', ' '}};

    const bool transmitted = microhal::uart_api_t<zephyr_backend>::template write_blocking<board::console_uart_cfg>(
        std::span<const std::uint8_t>{payload});
    zassert_true(transmitted, "console UART write should succeed");
}

#if defined(MICROHAL_TEST_UART_EMUL)
struct emul_uart_binding final
{
    static constexpr const struct device* device{DEVICE_DT_GET(DT_NODELABEL(microhal_uart_emul))};
};

struct emul_uart_cfg final
{
    using binding = emul_uart_binding;

    static constexpr std::uint32_t            baud_rate{115200U};
    static constexpr microhal::uart_parity    parity{microhal::uart_parity::none};
    static constexpr microhal::uart_stop_bits stop_bits{microhal::uart_stop_bits::one};
    static constexpr bool                     enable_dma{false};
    static constexpr bool                     enable_interrupts{true};
    static constexpr bool                     require_fifo{false};
    static constexpr bool                     require_lpuart{false};
    static constexpr std::uint32_t            timeout_ms{50U};
};

using emul_uart = microhal::uart::port<zephyr_backend, emul_uart_cfg>;

static const struct device* const             emul_uart_device = emul_uart_binding::device;
static constexpr std::array<std::uint8_t, 2U> late_bytes{{0x5AU, 0xA5U}};

static void put_late_bytes(struct k_timer*) noexcept
{
    (void)uart_emul_put_rx_data(emul_uart_device, late_bytes.data(), late_bytes.size());
}

K_TIMER_DEFINE(late_bytes_timer, put_late_bytes, nullptr);

ZTEST(microhal_zephyr, test_uart_read_blocking_waits_for_bytes_and_times_out)
{
    zassert_true(device_is_ready(emul_uart_device), "emulated UART must be ready");
    (void)uart_emul_flush_rx_data(emul_uart_device);

    std::array<std::uint8_t, 3U> rx{};
    const std::int64_t           started = k_uptime_get();
    zassert_equal(emul_uart::read_blocking(rx), microhal::status::timeout, "an idle line must time out");
    zassert_true((k_uptime_get() - started) >= emul_uart_cfg::timeout_ms, "timeout must honour Config::timeout_ms");

    // Only the first byte is available up front; the rest arrive while read_blocking() is already polling.
    constexpr std::uint8_t first = 0x11U;
    (void)uart_emul_put_rx_data(emul_uart_device, &first, 1U);
    k_timer_start(&late_bytes_timer, K_MSEC(5), K_NO_WAIT);
    rx = {};
    zassert_equal(emul_uart::read_blocking(rx), microhal::status::ok, "read must wait for bytes still in flight");
    zassert_equal(rx[0], first);
    zassert_equal(rx[1], late_bytes[0]);
    zassert_equal(rx[2], late_bytes[1]);
}

struct emul_uart_no_wait_cfg final
{
    using binding = emul_uart_binding;

    static constexpr std::uint32_t            baud_rate{115200U};
    static constexpr microhal::uart_parity    parity{microhal::uart_parity::none};
    static constexpr microhal::uart_stop_bits stop_bits{microhal::uart_stop_bits::one};
    static constexpr bool                     enable_dma{false};
    static constexpr bool                     enable_interrupts{false};
    static constexpr bool                     require_fifo{false};
    static constexpr bool                     require_lpuart{false};
    static constexpr std::uint32_t            timeout_ms{0U};
};

using emul_uart_no_wait = microhal::uart::port<zephyr_backend, emul_uart_no_wait_cfg>;

ZTEST(microhal_zephyr, test_uart_read_blocking_zero_timeout_drains_pending_bytes)
{
    zassert_true(device_is_ready(emul_uart_device), "emulated UART must be ready");
    (void)uart_emul_flush_rx_data(emul_uart_device);

    constexpr std::array<std::uint8_t, 2U> pending{{0x3CU, 0xC3U}};
    (void)uart_emul_put_rx_data(emul_uart_device, pending.data(), pending.size());
    std::array<std::uint8_t, 2U> rx{};
    zassert_equal(emul_uart_no_wait::read_blocking(rx), microhal::status::ok,
                  "a zero timeout must still return bytes that are already pending");
    zassert_mem_equal(rx.data(), pending.data(), pending.size());

    std::array<std::uint8_t, 1U> empty{};
    zassert_equal(emul_uart_no_wait::read_blocking(empty), microhal::status::timeout,
                  "a zero timeout must not wait on an empty receiver");
}

static volatile unsigned         rx_completions = 0U;
static volatile microhal::status rx_result      = microhal::status::error;

static void on_rx_complete(const microhal::status result) noexcept
{
    rx_result      = result;
    rx_completions = rx_completions + 1U;
}

ZTEST(microhal_zephyr, test_uart_async_rx_fills_buffer_before_completion)
{
    zassert_true(device_is_ready(emul_uart_device), "emulated UART must be ready");
    (void)uart_emul_flush_rx_data(emul_uart_device);
    rx_completions = 0U;

    std::array<std::uint8_t, 4U> rx{};
    zassert_equal(emul_uart::start_async_rx<on_rx_complete>(rx), microhal::status::ok);
    zassert_equal(emul_uart::start_async_rx<on_rx_complete>(rx), microhal::status::busy,
                  "a second receive must not take over an armed one");

    constexpr std::array<std::uint8_t, 4U> payload{{1U, 2U, 3U, 4U}};
    (void)uart_emul_put_rx_data(emul_uart_device, payload.data(), 2U);
    k_msleep(10);
    zassert_equal(rx_completions, 0U, "completion must wait for the whole buffer");

    (void)uart_emul_put_rx_data(emul_uart_device, payload.data() + 2U, 2U);
    k_msleep(10);
    zassert_equal(rx_completions, 1U, "completion must run once the buffer is full");
    zassert_equal(rx_result, microhal::status::ok);
    zassert_mem_equal(rx.data(), payload.data(), payload.size());

    // The completed request released the receiver, so a new one can be armed.
    std::array<std::uint8_t, 1U> next{};
    zassert_equal(emul_uart::start_async_rx<on_rx_complete>(next), microhal::status::ok);
    (void)uart_emul_put_rx_data(emul_uart_device, payload.data(), 1U);
    k_msleep(10);
    zassert_equal(rx_completions, 2U);
    zassert_equal(next[0], payload[0]);
}
#endif

template<typename Binding>
using test_timer =
    microhal::timers::timer<zephyr_backend, microhal::timers::timer_config<
                                                0, 1'000'000, microhal::timer_counter_mode::up,
                                                microhal::timer_clock_source::internal, false, false, 1, 100, Binding>>;

#if DT_NODE_HAS_STATUS(DT_NODELABEL(counter0), okay) && defined(CONFIG_BOARD_NATIVE_SIM)
struct counter_binding
{
    static constexpr const struct device* device{DEVICE_DT_GET(DT_NODELABEL(counter0))};
};
#endif

ZTEST(microhal_zephyr, test_checked_counter_read)
{
    zassert_equal(test_timer<timer_compile_config>::read_counter().error(), microhal::status::error);
#if DT_NODE_HAS_STATUS(DT_NODELABEL(counter0), okay) && defined(CONFIG_BOARD_NATIVE_SIM)
    const auto ticks = test_timer<counter_binding>::read_counter();
    zassert_true(ticks.has_value());
    zassert_equal(ticks.value(), 0U, "a stopped counter at zero is a successful read");
#endif
}

#if defined(CONFIG_COUNTER) && defined(DEVICE_API)
// Follows counter_stm32_timer.c: an absolute alarm more than (top - guard) ticks ahead is late (-ETIME), a channel
// holds either one alarm or one capture (-EBUSY), and the interrupt clears the alarm before calling back.
constexpr std::size_t fake_counter_slots{4U};

struct fake_counter final
{
    std::uint32_t now{0U};
    std::uint32_t top{0xFFFFU};
    std::uint32_t guard{0U};
    std::uint32_t advance_per_read{0U};
    int           guard_result{0};
    int           cancel_result{0};
    int           cancels{0};
    void (*during_arm)(){};
    void (*during_cancel)(){};
    std::array<bool, fake_counter_slots>              alarm_armed{};
    std::array<counter_alarm_cfg, fake_counter_slots> alarm{};
#if defined(CONFIG_COUNTER_CAPTURE)
    int                                                     enable_capture_result{0};
    int                                                     disable_capture_result{0};
    bool                                                    capture_on_enable{false};
    std::array<counter_capture_cb_t, fake_counter_slots>    capture_cb{};
    std::array<counter_capture_flags_t, fake_counter_slots> capture_flags{};
    std::array<bool, fake_counter_slots>                    capture_running{};
#endif
};

static fake_counter fake_counter_state{};

static bool fake_counter_channel_busy(const fake_counter& counter, const std::uint8_t channel)
{
#if defined(CONFIG_COUNTER_CAPTURE)
    return counter.alarm_armed[channel] || (counter.capture_cb[channel] != nullptr);
#else
    return counter.alarm_armed[channel];
#endif
}

static int fake_counter_start(const struct device*)
{
    return 0;
}

static int fake_counter_get_value(const struct device* dev, std::uint32_t* ticks)
{
    auto* counter            = static_cast<fake_counter*>(dev->data);
    *ticks                   = counter->now;
    const std::uint64_t wrap = std::uint64_t{counter->top} + 1U;
    const auto step = counter_is_counting_up(dev) ? counter->advance_per_read : wrap - counter->advance_per_read;
    counter->now    = static_cast<std::uint32_t>((counter->now + step) % wrap);
    return 0;
}

static int fake_counter_set_alarm(const struct device* dev, std::uint8_t channel, const struct counter_alarm_cfg* cfg)
{
    auto* counter = static_cast<fake_counter*>(dev->data);
    if ((cfg->flags & COUNTER_ALARM_CFG_ABSOLUTE) == 0U)
        return -ENOTSUP;
    if (cfg->ticks > counter->top)
        return -EINVAL;
    if (fake_counter_channel_busy(*counter, channel))
        return -EBUSY;
    const std::uint64_t wrap = std::uint64_t{counter->top} + 1U;
    const auto          diff = counter_is_counting_up(dev) ? (cfg->ticks + wrap - 1U - counter->now) % wrap
                                                           : (counter->now + wrap - 1U - cfg->ticks) % wrap;
    if (diff > (counter->top - counter->guard))
        return -ETIME;
    counter->alarm[channel]       = *cfg;
    counter->alarm_armed[channel] = true;
    if (counter->during_arm != nullptr)
        counter->during_arm();
    return 0;
}

static int fake_counter_cancel_alarm(const struct device* dev, std::uint8_t channel)
{
    auto* counter = static_cast<fake_counter*>(dev->data);
    if (counter->cancel_result != 0)
        return counter->cancel_result;
    if (counter->during_cancel != nullptr)
        counter->during_cancel();
    counter->alarm_armed[channel] = false;
    ++counter->cancels;
    return 0;
}

static int fake_counter_set_top_value(const struct device*, const struct counter_top_cfg*)
{
    return -ENOTSUP;
}

static std::uint32_t fake_counter_get_pending_int(const struct device*)
{
    return 0U;
}

static std::uint32_t fake_counter_get_top_value(const struct device* dev)
{
    return static_cast<fake_counter*>(dev->data)->top;
}

static std::uint32_t fake_counter_get_guard_period(const struct device* dev, std::uint32_t)
{
    return static_cast<fake_counter*>(dev->data)->guard;
}

static int fake_counter_set_guard_period(const struct device* dev, std::uint32_t ticks, std::uint32_t)
{
    auto* counter = static_cast<fake_counter*>(dev->data);
    if (counter->guard_result != 0)
        return counter->guard_result;
    if (ticks >= counter->top)
        return -EINVAL;
    counter->guard = ticks;
    return 0;
}

static std::uint32_t fake_counter_get_freq(const struct device*)
{
    return 1'000'000U;
}

#if defined(CONFIG_COUNTER_CAPTURE)
static int fake_counter_capture_configure(const struct device* dev, std::uint8_t channel, counter_capture_flags_t flags,
                                          counter_capture_cb_t cb, void*)
{
    auto* counter = static_cast<fake_counter*>(dev->data);
    if ((flags & COUNTER_CAPTURE_BOTH_EDGES) == 0U)
        return -EINVAL;
    if (fake_counter_channel_busy(*counter, channel))
        return -EBUSY;
    counter->capture_cb[channel]    = cb;
    counter->capture_flags[channel] = flags;
    return 0;
}

static int fake_counter_enable_capture(const struct device* dev, std::uint8_t channel)
{
    auto* counter = static_cast<fake_counter*>(dev->data);
    if (counter->capture_cb[channel] == nullptr)
        return -EINVAL;
    if (counter->enable_capture_result != 0)
        return counter->enable_capture_result;
    counter->capture_running[channel] = true;
    if (counter->capture_on_enable)
        counter->capture_cb[channel](dev, channel, COUNTER_CAPTURE_RISING_EDGE, counter->now, nullptr);
    return 0;
}

static int fake_counter_disable_capture(const struct device* dev, std::uint8_t channel)
{
    auto* counter = static_cast<fake_counter*>(dev->data);
    if (counter->disable_capture_result != 0)
        return counter->disable_capture_result;
    counter->capture_running[channel] = false;
    counter->capture_cb[channel]      = nullptr;
    return 0;
}
#endif

static DEVICE_API(counter, fake_counter_api) = {.start            = fake_counter_start,
                                                .stop             = fake_counter_start,
                                                .get_value        = fake_counter_get_value,
                                                .set_alarm        = fake_counter_set_alarm,
                                                .cancel_alarm     = fake_counter_cancel_alarm,
                                                .set_top_value    = fake_counter_set_top_value,
                                                .get_pending_int  = fake_counter_get_pending_int,
                                                .get_top_value    = fake_counter_get_top_value,
                                                .get_guard_period = fake_counter_get_guard_period,
                                                .set_guard_period = fake_counter_set_guard_period,
                                                .get_freq         = fake_counter_get_freq,
#if defined(CONFIG_COUNTER_CAPTURE)
                                                .capture_configure = fake_counter_capture_configure,
                                                .enable_capture    = fake_counter_enable_capture,
                                                .disable_capture   = fake_counter_disable_capture
#endif
};

// Three hardware channels, so channel 4 passes the facade's compile-time ceiling but fails the runtime check.
static struct counter_config_info fake_counter_config = {
    .freq = 1'000'000U, .max_top_value = 0xFFFFU, .flags = COUNTER_CONFIG_INFO_COUNT_UP, .channels = 3U};
DEVICE_DEFINE(fake_counter_dev, "fake_counter", nullptr, nullptr, &fake_counter_state, &fake_counter_config,
              POST_KERNEL, 90, &fake_counter_api);

struct fake_counter_binding final
{
    static constexpr const struct device* device{DEVICE_GET(fake_counter_dev)};
};

using slot_timer      = test_timer<fake_counter_binding>;
using compare_channel = microhal::timers::channel_config<2U, false, true>;

struct preset_compare_channel final
{
    static constexpr std::uint8_t  channel_index{3U};
    static constexpr bool          enable_capture{false};
    static constexpr bool          enable_compare{true};
    static constexpr std::uint32_t compare_ticks{0x0100U};
};

static int              compare_events{0};
static std::uint32_t    compare_rearm_ticks{0U};
static microhal::status compare_rearm_result{microhal::status::error};

static void on_compare(const microhal::status event) noexcept
{
    zassert_equal(event, microhal::status::ok);
    ++compare_events;
    if (compare_rearm_ticks != 0U)
    {
        compare_rearm_result = slot_timer::set_compare<compare_channel>(compare_rearm_ticks);
        compare_rearm_ticks  = 0U;
    }
}

static void on_preset_compare() noexcept
{
    ++compare_events;
}

// Plays the role of the counter ISR for a pending alarm.
static void fire_fake_alarm(const std::uint8_t channel)
{
    zassert_true(fake_counter_state.alarm_armed[channel], "an alarm must be pending on the channel");
    const counter_alarm_cfg cfg             = fake_counter_state.alarm[channel];
    fake_counter_state.now                  = cfg.ticks;
    fake_counter_state.alarm_armed[channel] = false;
    cfg.callback(DEVICE_GET(fake_counter_dev), channel, cfg.ticks, cfg.user_data);
}

static void reset_fake_counter(void*)
{
    fake_counter_state        = fake_counter{};
    fake_counter_config.flags = COUNTER_CONFIG_INFO_COUNT_UP;
    compare_events            = 0;
    compare_rearm_ticks       = 0U;
    compare_rearm_result      = microhal::status::error;
}

ZTEST(microhal_zephyr_timer, test_compare_arms_rearms_from_handler_and_disables)
{
    using microhal::status;
    static_assert(microhal::backend_traits<zephyr_backend>::timer_capability().capture_compare &&
                  microhal::backend_traits<zephyr_backend>::timer_capability().isr);
    constexpr std::uint8_t channel{compare_channel::channel_index - 1U};
    fake_counter_state.now = 1'000U;

    zassert_equal(slot_timer::set_compare<compare_channel>(1'500U), status::invalid_argument,
                  "set_compare before enable has no handler to call");
    zassert_equal((slot_timer::enable_capture_compare<compare_channel, on_compare>()), status::ok);
    zassert_false(fake_counter_state.alarm_armed[channel], "without compare_ticks, enable only registers the handler");
    zassert_equal((slot_timer::enable_capture_compare<compare_channel, on_compare>()), status::busy);

    zassert_equal(slot_timer::set_compare<compare_channel>(1'500U), status::ok);
    zassert_true(fake_counter_state.alarm_armed[channel]);
    zassert_equal(fake_counter_state.alarm[channel].ticks, 1'500U);
    zassert_equal(fake_counter_state.alarm[channel].flags, COUNTER_ALARM_CFG_ABSOLUTE);
    zassert_equal(fake_counter_state.guard, 0x7FFFU, "the guard period is half the top value");

    const int cancels_before = fake_counter_state.cancels;
    zassert_equal(slot_timer::set_compare<compare_channel>(1'600U), status::ok, "a new compare replaces a pending one");
    zassert_equal(fake_counter_state.cancels, cancels_before + 1);
    zassert_equal(fake_counter_state.alarm[channel].ticks, 1'600U);

    compare_rearm_ticks = 1'700U;
    fire_fake_alarm(channel);
    zassert_equal(compare_events, 1);
    zassert_equal(compare_rearm_result, status::ok, "the handler can arm the next slot boundary");
    zassert_true(fake_counter_state.alarm_armed[channel]);
    zassert_equal(fake_counter_state.alarm[channel].ticks, 1'700U);
    fire_fake_alarm(channel);
    zassert_equal(compare_events, 2);
    zassert_false(fake_counter_state.alarm_armed[channel], "compare is one-shot");

    fake_counter_state.now = 0xFFF0U;
    zassert_equal(slot_timer::set_compare<compare_channel>(0x0010U), status::ok, "a deadline after the wrap is ahead");
    zassert_equal(slot_timer::set_compare<compare_channel>(0x1'0000U), status::invalid_argument, "ticks above top");

    zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::ok);
    zassert_false(fake_counter_state.alarm_armed[channel], "disable cancels the pending compare");
    zassert_equal(slot_timer::set_compare<compare_channel>(0x0020U), status::invalid_argument);
    zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::ok, "disable is idempotent");
    zassert_equal(compare_events, 2);
}

ZTEST(microhal_zephyr_timer, test_compare_reports_late_deadlines_without_firing)
{
    using microhal::status;
    constexpr std::uint8_t channel{compare_channel::channel_index - 1U};
    fake_counter_state.now = 1'000U;
    zassert_equal((slot_timer::enable_capture_compare<compare_channel, on_compare>()), status::ok);

    zassert_equal(slot_timer::set_compare<compare_channel>(1'000U), status::timeout, "a deadline equal to now is late");
    zassert_equal(slot_timer::set_compare<compare_channel>(900U), status::timeout, "a passed deadline is late");
    zassert_equal(slot_timer::set_compare<compare_channel>(1'000U + 0x8001U), status::timeout,
                  "more than half a wrap ahead is treated as passed");
    zassert_equal(slot_timer::set_compare<compare_channel>(1'000U + 0x8000U), status::ok, "half a wrap ahead is armed");

    // The counter moves past the deadline between microHAL's check and the driver's own read.
    fake_counter_state.advance_per_read = 5U;
    zassert_equal(slot_timer::set_compare<compare_channel>(1'002U), status::timeout,
                  "the guard period makes the driver report a deadline that passed while arming");
    zassert_false(fake_counter_state.alarm_armed[channel], "a late compare leaves nothing armed");
    fake_counter_state.advance_per_read = 0U;

    for (const int rc : {-ENOSYS, -ENOTSUP})
    {
        fake_counter_state.guard_result = rc;
        zassert_equal(slot_timer::set_compare<compare_channel>(fake_counter_state.now + 10U), status::unsupported);
        zassert_false(fake_counter_state.alarm_armed[channel], "never arm without late detection");
    }
    fake_counter_state.guard_result = 0;
    fake_counter_state.top          = 1U;
    fake_counter_state.now          = 0U;
    zassert_equal(slot_timer::set_compare<compare_channel>(1U), status::unsupported,
                  "a zero guard cannot detect late alarms");
    zassert_false(fake_counter_state.alarm_armed[channel]);
    zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::ok);
    zassert_equal(compare_events, 0, "late or cancelled compares never call the handler");
}

ZTEST(microhal_zephyr_timer, test_compare_follows_down_counter)
{
    using microhal::status;
    fake_counter_config.flags = 0U;
    fake_counter_state.top    = 99U;
    fake_counter_state.now    = 50U;
    zassert_equal((slot_timer::enable_capture_compare<compare_channel, on_compare>()), status::ok);
    zassert_equal(slot_timer::set_compare<compare_channel>(40U), status::ok);
    zassert_equal(slot_timer::set_compare<compare_channel>(60U), status::timeout);
    fake_counter_state.now = 5U;
    zassert_equal(slot_timer::set_compare<compare_channel>(55U), status::ok, "half a wrap through zero");
    zassert_equal(slot_timer::set_compare<compare_channel>(54U), status::timeout);
    zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::ok);
}

ZTEST(microhal_zephyr_timer, test_compare_cancel_failure_retains_channel)
{
    using microhal::status;
    using same_channel = microhal::timers::channel_config<3U, false, true>;
    zassert_equal((slot_timer::enable_capture_compare<preset_compare_channel, on_preset_compare>()), status::ok);
    zassert_equal((slot_timer::enable_capture_compare<same_channel, on_compare>()), status::busy);
    fake_counter_state.cancel_result = -EIO;
    zassert_equal(slot_timer::disable_capture_compare<preset_compare_channel>(), status::io_error);
    zassert_equal((slot_timer::enable_capture_compare<same_channel, on_compare>()), status::busy);
    fake_counter_state.cancel_result = 0;
    zassert_equal(slot_timer::disable_capture_compare<preset_compare_channel>(), status::ok);
    zassert_false(fake_counter_state.alarm_armed[2], "retry must reach the driver");
}

ZTEST(microhal_zephyr_timer, test_compare_never_cancels_an_external_alarm)
{
    using microhal::status;
    constexpr std::uint8_t channel{compare_channel::channel_index - 1U};
    fake_counter_state.alarm_armed[channel] = true;
    zassert_equal((slot_timer::enable_capture_compare<compare_channel, on_compare>()), status::ok);
    zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::ok);
    zassert_true(fake_counter_state.alarm_armed[channel], "registration alone does not own the alarm");

    zassert_equal((slot_timer::enable_capture_compare<compare_channel, on_compare>()), status::ok);
    zassert_equal(slot_timer::set_compare<compare_channel>(100U), status::busy, "another user already has an alarm");
    zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::ok);
    zassert_true(fake_counter_state.alarm_armed[channel], "a failed arm does not confer ownership");

    fake_counter_state.alarm_armed[channel] = false;
    zassert_equal((slot_timer::enable_capture_compare<compare_channel, on_compare>()), status::ok);
    fake_counter_state.during_arm = [] { fire_fake_alarm(channel); };
    zassert_equal(slot_timer::set_compare<compare_channel>(100U), status::ok);
    zassert_equal(compare_events, 1, "the one-shot can complete before the driver returns");
    fake_counter_state.alarm_armed[channel] = true;
    zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::ok);
    zassert_true(fake_counter_state.alarm_armed[channel], "a completed one-shot no longer owns an alarm");
    zassert_equal(fake_counter_state.cancels, 0);
}

ZTEST(microhal_zephyr_timer, test_compare_rearm_and_disable_do_not_overlap)
{
    using microhal::status;
    constexpr std::uint8_t channel{compare_channel::channel_index - 1U};
    zassert_equal((slot_timer::enable_capture_compare<compare_channel, on_compare>()), status::ok);
    zassert_equal(slot_timer::set_compare<compare_channel>(100U), status::ok);
    const auto replaced = fake_counter_state.alarm[channel];
    zassert_equal(slot_timer::set_compare<compare_channel>(150U), status::ok);
    replaced.callback(DEVICE_GET(fake_counter_dev), channel, replaced.ticks, replaced.user_data);
    zassert_equal(compare_events, 0, "a stale callback cannot consume the new alarm");
    compare_rearm_ticks           = 200U;
    fake_counter_state.during_arm = []
    {
        zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::busy,
                      "disable cannot report success in the middle of rearming");
    };
    fire_fake_alarm(channel);
    zassert_equal(compare_rearm_result, status::ok);
    fake_counter_state.during_arm    = nullptr;
    const auto rearmed               = fake_counter_state.alarm[channel];
    fake_counter_state.during_cancel = []
    {
        fake_counter_state.during_cancel = nullptr;
        zassert_equal(slot_timer::set_compare<compare_channel>(250U), status::busy,
                      "a handler cannot re-arm while disable is cancelling");
    };
    zassert_equal(slot_timer::disable_capture_compare<compare_channel>(), status::ok);
    zassert_false(fake_counter_state.alarm_armed[channel], "retry cancels the replacement alarm");
    rearmed.callback(DEVICE_GET(fake_counter_dev), channel, rearmed.ticks, rearmed.user_data);
    zassert_equal(compare_events, 1, "a cancelled alarm cannot notify the handler");
}

ZTEST(microhal_zephyr_timer, test_compare_ticks_member_and_channel_validation)
{
    using microhal::status;
    constexpr std::uint8_t channel{preset_compare_channel::channel_index - 1U};
    fake_counter_state.now = 0x0200U;
    zassert_equal((slot_timer::enable_capture_compare<preset_compare_channel, on_preset_compare>()), status::timeout,
                  "a compare_ticks value already passed is reported");
    fake_counter_state.now = 0U;
    zassert_equal((slot_timer::enable_capture_compare<preset_compare_channel, on_preset_compare>()), status::ok,
                  "a failed enable leaves the channel free");
    zassert_true(fake_counter_state.alarm_armed[channel]);
    zassert_equal(fake_counter_state.alarm[channel].ticks, preset_compare_channel::compare_ticks);
    fire_fake_alarm(channel);
    zassert_equal(compare_events, 1, "nullary handlers are supported");
    zassert_equal(slot_timer::disable_capture_compare<preset_compare_channel>(), status::ok);

    using fourth_channel = microhal::timers::channel_config<4U, false, true>;
    zassert_equal((slot_timer::enable_capture_compare<fourth_channel, on_compare>()), status::invalid_argument,
                  "the device reports three channels");
    zassert_equal(slot_timer::disable_capture_compare<fourth_channel>(), status::invalid_argument);
    using fifth_channel = microhal::timers::channel_config<5U, false, true>;
    zassert_equal(slot_timer::set_compare<fifth_channel>(10U), status::invalid_argument);
    using dual_channel = microhal::timers::channel_config<1U, true, true>;
    zassert_equal((slot_timer::enable_capture_compare<dual_channel, on_compare>()), status::unsupported);
}

#if defined(CONFIG_COUNTER_CAPTURE)
using capture_channel = microhal::timers::channel_config<1U, true, false>;
static int           capture_events{0};
static std::uint32_t ticks_in_handler{0U};

static void on_capture() noexcept
{
    ++capture_events;
}

static void read_early_capture() noexcept
{
    ticks_in_handler = slot_timer::capture_value<capture_channel>().value_or(0U);
}

struct falling_capture_channel final
{
    static constexpr std::uint8_t            channel_index{3U};
    static constexpr bool                    enable_capture{true};
    static constexpr bool                    enable_compare{false};
    static constexpr counter_capture_flags_t capture_flags{COUNTER_CAPTURE_FALLING_EDGE | COUNTER_CAPTURE_SINGLE_SHOT};
};

ZTEST(microhal_zephyr_timer, test_capture_latches_ticks_and_notifies)
{
    using microhal::status;
    capture_events = 0;
    zassert_equal(slot_timer::capture_value<capture_channel>().error(), status::unsupported, "capture not enabled yet");
    zassert_equal((slot_timer::enable_capture_compare<capture_channel, on_capture>()), status::ok);
    zassert_true(fake_counter_state.capture_running[0]);
    zassert_equal(fake_counter_state.capture_flags[0], COUNTER_CAPTURE_RISING_EDGE | COUNTER_CAPTURE_CONTINUOUS);
    zassert_equal((slot_timer::enable_capture_compare<capture_channel, on_capture>()), status::busy);
    zassert_equal(slot_timer::capture_value<capture_channel>().value(), 0U);

    fake_counter_state.capture_cb[0](DEVICE_GET(fake_counter_dev), 0U, COUNTER_CAPTURE_RISING_EDGE, 0x1234U, nullptr);
    zassert_equal(capture_events, 1);
    zassert_equal(slot_timer::capture_value<capture_channel>().value(), 0x1234U);

    zassert_equal(slot_timer::disable_capture_compare<capture_channel>(), status::ok);
    zassert_false(fake_counter_state.capture_running[0]);
    zassert_is_null(fake_counter_state.capture_cb[0]);
    zassert_equal(slot_timer::capture_value<capture_channel>().error(), status::unsupported);

    zassert_equal((slot_timer::enable_capture_compare<falling_capture_channel, on_capture>()), status::ok);
    zassert_equal(fake_counter_state.capture_flags[2], COUNTER_CAPTURE_FALLING_EDGE | COUNTER_CAPTURE_SINGLE_SHOT,
                  "a channel can override the capture edge flags");
    zassert_equal(slot_timer::disable_capture_compare<falling_capture_channel>(), status::ok);
}

ZTEST(microhal_zephyr_timer, test_capture_early_edge_and_cleanup_retries)
{
    using microhal::status;
    fake_counter_state.enable_capture_result = -EBUSY;
    zassert_equal((slot_timer::enable_capture_compare<capture_channel, on_capture>()), status::busy);
    zassert_is_null(fake_counter_state.capture_cb[0], "failed enable must undo capture configuration");

    fake_counter_state.disable_capture_result = -EIO;
    zassert_equal((slot_timer::enable_capture_compare<capture_channel, on_capture>()), status::io_error);
    fake_counter_state.enable_capture_result  = 0;
    fake_counter_state.disable_capture_result = 0;
    zassert_equal(slot_timer::disable_capture_compare<capture_channel>(), status::ok);
    zassert_is_null(fake_counter_state.capture_cb[0], "failed rollback must be retryable");

    fake_counter_state.now               = 42U;
    fake_counter_state.capture_on_enable = true;
    zassert_equal((slot_timer::enable_capture_compare<capture_channel, read_early_capture>()), status::ok);
    zassert_equal(ticks_in_handler, 42U, "capture_value must work before enable returns");
    fake_counter_state.disable_capture_result = -EIO;
    zassert_equal(slot_timer::disable_capture_compare<capture_channel>(), status::io_error);
    zassert_equal(slot_timer::capture_value<capture_channel>().value_or(0U), 42U);
    fake_counter_state.disable_capture_result = 0;
    zassert_equal(slot_timer::disable_capture_compare<capture_channel>(), status::ok);
    zassert_false(fake_counter_state.capture_running[0], "retry must stop capture");
}

ZTEST(microhal_zephyr_timer, test_capture_driver_rejection_leaves_channel_disabled)
{
    using microhal::status;
    using capture_on_compare_slot     = microhal::timers::channel_config<2U, true, false>;
    fake_counter_state.alarm_armed[1] = true;
    zassert_equal((slot_timer::enable_capture_compare<capture_on_compare_slot, on_capture>()), status::busy,
                  "the driver refuses capture on a channel with an external alarm");
    zassert_equal(slot_timer::capture_value<capture_on_compare_slot>().error(), status::unsupported);
    zassert_equal(slot_timer::disable_capture_compare<capture_on_compare_slot>(), status::ok);
    zassert_true(fake_counter_state.alarm_armed[1], "the external alarm must not be cancelled");
}
#else
ZTEST(microhal_zephyr_timer, test_capture_requires_counter_capture)
{
    using capture_channel = microhal::timers::channel_config<1U, true, false>;
    zassert_equal((slot_timer::enable_capture_compare<capture_channel, on_preset_compare>()),
                  microhal::status::unsupported);
    zassert_equal(slot_timer::capture_value<capture_channel>().error(), microhal::status::unsupported);
}
#endif

ZTEST_SUITE(microhal_zephyr_timer, nullptr, nullptr, reset_fake_counter, nullptr, nullptr);
#endif

#if defined(CONFIG_SPI_ASYNC) && defined(DEVICE_API)
static spi_callback_t     spi_complete;
static const spi_buf_set* submitted_tx;
static microhal::status   spi_result;
static int                spi_submit_error;

static int submit_spi(const struct device*, const spi_config*, const spi_buf_set* tx, const spi_buf_set*,
                      spi_callback_t complete, void*)
{
    if (spi_submit_error)
        return spi_submit_error;
    submitted_tx = tx;
    spi_complete = complete;
    return 0;
}

static DEVICE_API(spi, test_spi_api) = {.transceive_async = submit_spi};
DEVICE_DEFINE(test_spi, "test_spi", nullptr, nullptr, nullptr, nullptr, POST_KERNEL, 90, &test_spi_api);
static DEVICE_API(spi, sync_only_api) = {};
DEVICE_DEFINE(sync_only_spi, "sync_only_spi", nullptr, nullptr, nullptr, nullptr, POST_KERNEL, 90, &sync_only_api);

struct spi_test_config
{
    static constexpr const struct device* device{DEVICE_GET(test_spi)};
    static constexpr struct spi_config spi_config
    {
    };
    static constexpr std::uint8_t  instance_index{0U};
    static constexpr std::uint32_t clock_hz{1'000'000U};
    static constexpr auto          duplex_mode{microhal::spi_duplex_mode::full};
    static constexpr auto          clock_polarity{microhal::spi_clock_polarity::idle_low};
    static constexpr auto          clock_phase{microhal::spi_clock_phase::first_edge};
    static constexpr auto          bit_order{microhal::spi_bit_order::msb_first};
    static constexpr bool          enable_interrupts{true};
    static constexpr bool          enable_dma{false};
};

static void on_spi_complete(microhal::status rc) noexcept
{
    spi_result = rc;
}

struct sync_only_config : spi_test_config
{
    static constexpr const struct device* device{DEVICE_GET(sync_only_spi)};
};

ZTEST(microhal_zephyr, test_spi_descriptors_live_until_callback)
{
    using port      = microhal::spi::master<zephyr_backend, spi_test_config>;
    using sync_port = microhal::spi::master<zephyr_backend, sync_only_config>;
    std::array<std::uint8_t, 2> tx{1, 2}, rx{};
    zassert_equal(sync_port::transfer_async<on_spi_complete>(tx, rx), microhal::status::unsupported);
    spi_submit_error = -ENOTSUP;
    zassert_equal(port::transfer_async<on_spi_complete>(tx, rx), microhal::status::unsupported);
    spi_submit_error = 0;
    zassert_equal(port::transfer_async<on_spi_complete>(tx, rx), microhal::status::ok);
    zassert_equal(port::transfer_async<on_spi_complete>(rx, tx), microhal::status::busy);
    zassert_equal(submitted_tx->buffers->buf, tx.data());
    spi_complete(spi_test_config::device, -EIO, nullptr);
    zassert_equal(spi_result, microhal::status::io_error);
    zassert_equal(port::transfer_async<on_spi_complete>(rx, tx), microhal::status::ok);
    spi_complete(spi_test_config::device, 0, nullptr);
    zassert_equal(spi_result, microhal::status::ok);
}
#endif

#if defined(CONFIG_I2S) && defined(DEVICE_API)
K_MEM_SLAB_DEFINE(audio_slab, 8, 4, 4);
static const i2s_config* audio_config[2];
static bool              audio_running[2];
static void*             queued_tx;
static bool              short_read;
static bool              fail_start;
static bool              fail_drop;
static bool              fail_rx_config;

static int configure_audio(const struct device* dev, i2s_dir dir, const i2s_config* cfg)
{
    const auto supported = *static_cast<const i2s_dir*>(dev->config);
    if (dir == I2S_DIR_BOTH || (supported != I2S_DIR_BOTH && dir != supported))
        return -EINVAL;
    if (dir == I2S_DIR_RX && fail_rx_config)
        return -EIO;
    audio_config[dir] = cfg;
    return 0;
}

static const i2s_config* get_audio_config(const struct device*, i2s_dir dir)
{
    return audio_config[dir];
}

static unsigned duplex_starts;
static unsigned duplex_drops;
static int      trigger_audio(const struct device* dev, i2s_dir dir, i2s_trigger_cmd cmd)
{
    const bool shared = *static_cast<const i2s_dir*>(dev->config) == I2S_DIR_BOTH;
    if (dir == I2S_DIR_BOTH && !shared)
        return -EINVAL;
    const bool tx = dir != I2S_DIR_RX;
    const bool rx = dir != I2S_DIR_TX;
    if (cmd == I2S_TRIGGER_START)
    {
        if (dir == I2S_DIR_BOTH)
            ++duplex_starts;
        if (fail_start || ((shared || tx) && audio_running[I2S_DIR_TX]) ||
            ((shared || rx) && audio_running[I2S_DIR_RX]) || (tx && !queued_tx))
            return -EIO;
        if (tx)
            audio_running[I2S_DIR_TX] = true;
        if (rx)
            audio_running[I2S_DIR_RX] = true;
        return 0;
    }
    if (cmd != I2S_TRIGGER_DROP)
        return -ENOTSUP;
    if (fail_drop)
        return -EBUSY;
    if (dir == I2S_DIR_BOTH)
        ++duplex_drops;
    if (rx)
        audio_running[I2S_DIR_RX] = false;
    if (tx)
        audio_running[I2S_DIR_TX] = false;
    if (tx && queued_tx)
    {
        k_mem_slab_free(&audio_slab, queued_tx);
        queued_tx = nullptr;
    }
    return 0;
}

static int write_audio(const struct device*, void* block, size_t size)
{
    if (queued_tx || size != 8)
        return -EBUSY;
    queued_tx = block;
    return 0;
}

static int read_audio(const struct device*, void** block, size_t* size)
{
    if (!audio_running[I2S_DIR_RX] || !queued_tx)
        return -EIO;
    *block    = queued_tx;
    *size     = short_read ? 4 : 8;
    queued_tx = nullptr;
    return 0;
}

static DEVICE_API(i2s, test_audio_api) = {.configure  = configure_audio,
                                          .config_get = get_audio_config,
                                          .read       = read_audio,
                                          .write      = write_audio,
                                          .trigger    = trigger_audio};
static constexpr i2s_dir tx_dir        = I2S_DIR_TX;
static constexpr i2s_dir rx_dir        = I2S_DIR_RX;
DEVICE_DEFINE(test_tx, "test_tx", nullptr, nullptr, nullptr, &tx_dir, POST_KERNEL, 90, &test_audio_api);
DEVICE_DEFINE(test_rx, "test_rx", nullptr, nullptr, nullptr, &rx_dir, POST_KERNEL, 90, &test_audio_api);

static constexpr i2s_dir both_dir = I2S_DIR_BOTH;
DEVICE_DEFINE(test_both, "test_both", nullptr, nullptr, nullptr, &both_dir, POST_KERNEL, 90, &test_audio_api);

struct audio_binding
{
    static constexpr const struct device* tx_device{DEVICE_GET(test_tx)};
    static constexpr const struct device* rx_device{DEVICE_GET(test_rx)};
    static constexpr i2s_config           config{.word_size      = 16,
                                                 .channels       = 2,
                                                 .frame_clk_freq = 16000,
                                                 .mem_slab       = &audio_slab,
                                                 .block_size     = 8,
                                                 .timeout        = 0};
};

using audio =
    microhal::i2s::interface<zephyr_backend,
                             microhal::i2s::bound_i2s_config<audio_binding, microhal::i2s_mode::master_tx,
                                                             microhal::i2s_standard::philips, 16000, false, false>>;

struct duplex_binding : audio_binding
{
    static constexpr const struct device* tx_device{DEVICE_GET(test_both)};
    static constexpr const struct device* rx_device{DEVICE_GET(test_both)};
};
using duplex_audio =
    microhal::i2s::interface<zephyr_backend,
                             microhal::i2s::bound_i2s_config<duplex_binding, microhal::i2s_mode::master_tx,
                                                             microhal::i2s_standard::philips, 16000, false, false>>;

ZTEST(microhal_zephyr, test_shared_i2s_start_and_cleanup)
{
    std::array<std::uint16_t, 4> tx{1, 2, 3, 4}, rx{};
    duplex_starts = duplex_drops = 0;
    zassert_equal(duplex_audio::initialize(), microhal::status::ok);
    for (int i = 0; i < 3; ++i)
    {
        ++tx[0];
        zassert_equal(duplex_audio::transfer_blocking(tx, rx), microhal::status::ok);
        zassert_mem_equal(rx.data(), tx.data(), sizeof(tx));
    }
    zassert_equal(duplex_starts, 1U);
    zassert_equal(duplex_audio::stop(), microhal::status::ok);
    zassert_equal(duplex_drops, 1U);
    zassert_equal(duplex_audio::transmit_blocking(tx), microhal::status::ok);
    zassert_equal(duplex_audio::transfer_blocking(tx, rx), microhal::status::busy);
    zassert_equal(duplex_audio::stop(), microhal::status::ok);
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 0U);
    fail_start = fail_drop = true;
    zassert_equal(duplex_audio::transfer_blocking(tx, rx), microhal::status::busy);
    fail_start = fail_drop = false;
    zassert_equal(duplex_audio::transfer_blocking(tx, rx), microhal::status::busy);
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 1U);
    zassert_equal(duplex_audio::stop(), microhal::status::ok);
    zassert_equal(duplex_drops, 2U);
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 0U);
    short_read = true;
    zassert_equal(duplex_audio::transfer_blocking(tx, rx), microhal::status::io_error);
    short_read = false;
    zassert_equal(duplex_drops, 3U);
    zassert_equal(duplex_audio::transfer_blocking(tx, rx), microhal::status::ok);
    zassert_equal(duplex_audio::stop(), microhal::status::ok);
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 0U);
}

ZTEST(microhal_zephyr, test_i2s_retry_failed_cleanup)
{
    std::array<std::uint16_t, 4> tx{};
    fail_rx_config = true;
    zassert_equal(audio::initialize(), microhal::status::io_error);
    zassert_equal(audio::transmit_blocking(tx), microhal::status::error);
    fail_rx_config = false;
    zassert_equal(audio::initialize(), microhal::status::ok);
    fail_start = fail_drop = true;
    zassert_equal(audio::transmit_blocking(tx), microhal::status::busy);
    fail_start = fail_drop = false;
    zassert_equal(audio::initialize(), microhal::status::busy);
    zassert_equal(audio::transmit_blocking(tx), microhal::status::busy);
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 1U);
    zassert_equal(audio::stop(), microhal::status::ok);
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 0U);
    zassert_equal(audio::transmit_blocking(tx), microhal::status::ok);
    zassert_equal(audio::stop(), microhal::status::ok);
}

ZTEST(microhal_zephyr, test_i2s_dual_device_slab_ownership)
{
    std::array<std::uint16_t, 4> tx{1, 2, 3, 4}, rx{};
    zassert_equal(audio::initialize(), microhal::status::ok);
    fail_start = true;
    zassert_equal(audio::transmit_blocking(tx), microhal::status::io_error);
    fail_start = false;
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 0U);
    zassert_equal(audio::transmit_blocking(tx), microhal::status::ok);
    zassert_not_equal(queued_tx, tx.data());
    zassert_equal(audio::transmit_blocking(tx), microhal::status::busy);
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 1U);
    zassert_equal(audio::receive_blocking(rx), microhal::status::ok);
    for (int i = 0; i < 10; ++i)
    {
        ++tx[0];
        zassert_equal(audio::transfer_blocking(tx, rx), microhal::status::ok);
        zassert_mem_equal(rx.data(), tx.data(), sizeof(tx));
    }
    short_read = true;
    zassert_equal(audio::transfer_blocking(tx, rx), microhal::status::io_error);
    short_read = false;
    zassert_equal(k_mem_slab_num_used_get(&audio_slab), 0U);
    zassert_equal(audio::stop(), microhal::status::ok);
    zassert_equal(audio::transfer_blocking(tx, rx), microhal::status::ok);
    zassert_equal(audio::stop(), microhal::status::ok);
}
#endif

#if defined(CONFIG_ENTROPY_HAS_DRIVER)
ZTEST(microhal_zephyr, test_checked_random_provider)
{
    using rng         = microhal::crc::accelerator<zephyr_backend, microhal::crc::crc_config<0, true>>;
    const auto sample = rng::read_random();
#if defined(CONFIG_CSPRNG_ENABLED) && !defined(CONFIG_TEST_CSPRNG_GENERATOR)
    zassert_true(sample.has_value());
#else
    zassert_equal(sample.error(), microhal::status::unsupported);
#endif
}
#endif

#if defined(CONFIG_WATCHDOG) && defined(DEVICE_API)
struct fake_watchdog final
{
    int          install_result{0};
    int          setup_result{0};
    int          installs{0};
    int          setups{0};
    int          feeds{0};
    bool         installed{false};
    bool         running{false};
    std::uint8_t options{0xFFU};
};

static int fake_wdt_setup(const struct device* dev, std::uint8_t options)
{
    auto* wdt = static_cast<fake_watchdog*>(dev->data);
    ++wdt->setups;
    wdt->options = options;
    if (wdt->setup_result != 0)
        return wdt->setup_result;
    if (!wdt->installed || wdt->running)
        return -EBUSY;
    wdt->running = true;
    return 0;
}

static int fake_wdt_disable(const struct device*)
{
    return -EPERM;
}

// Mirrors STM32 IWDG: one timeout, and a second install returns -ENOMEM.
static int fake_wdt_install(const struct device* dev, const struct wdt_timeout_cfg* cfg)
{
    auto* wdt = static_cast<fake_watchdog*>(dev->data);
    ++wdt->installs;
    if (wdt->install_result != 0)
        return wdt->install_result;
    if (wdt->installed)
        return -ENOMEM;
    if (cfg->window.max == 0U)
        return -EINVAL;
    wdt->installed = true;
    return 0;
}

static int fake_wdt_feed(const struct device* dev, int channel)
{
    auto* wdt = static_cast<fake_watchdog*>(dev->data);
    if (!wdt->running || channel != 0)
        return -EINVAL;
    ++wdt->feeds;
    return 0;
}

static DEVICE_API(wdt, fake_wdt_api) = {
    .setup = fake_wdt_setup, .disable = fake_wdt_disable, .install_timeout = fake_wdt_install, .feed = fake_wdt_feed};
static fake_watchdog iwdg_like_state{};
static fake_watchdog flaky_wdt_state{};
DEVICE_DEFINE(iwdg_like, "iwdg_like", nullptr, nullptr, &iwdg_like_state, nullptr, POST_KERNEL, 90, &fake_wdt_api);
DEVICE_DEFINE(flaky_wdt, "flaky_wdt", nullptr, nullptr, &flaky_wdt_state, nullptr, POST_KERNEL, 90, &fake_wdt_api);

const struct device* const iwdg_like_binding::device = DEVICE_GET(iwdg_like);

struct flaky_wdt_binding final
{
    static constexpr const struct device* device{DEVICE_GET(flaky_wdt)};
};

ZTEST(microhal_zephyr, test_watchdog_initialize_then_start_keeps_channel)
{
    using watchdog = test_watchdog<iwdg_like_binding>;
    zassert_equal(watchdog::initialize(), microhal::status::ok);
    zassert_equal(watchdog::start(), microhal::status::ok, "start after initialize must not reinstall the timeout");
    zassert_equal(refresh_from_peer(), microhal::status::ok,
                  "the installed watchdog is shared across translation units");
    zassert_equal(watchdog::feed(), microhal::status::ok);
    zassert_equal(iwdg_like_state.installs, 1);
    zassert_equal(iwdg_like_state.setups, 1);
    zassert_equal(iwdg_like_state.feeds, 2);
    zassert_equal(iwdg_like_state.options, WDT_OPT_PAUSE_HALTED_BY_DBG, "binding setup options reach wdt_setup");
}

ZTEST(microhal_zephyr, test_watchdog_failures_do_not_corrupt_channel)
{
    using watchdog = test_watchdog<flaky_wdt_binding>;
    zassert_equal(watchdog::refresh(), microhal::status::error, "refresh before start must fail");

    flaky_wdt_state.install_result = -EBUSY;
    zassert_equal(watchdog::initialize(), microhal::status::busy);
    zassert_equal(watchdog::refresh(), microhal::status::error, "a failed install must not leave a usable channel");

    flaky_wdt_state.install_result = 0;
    flaky_wdt_state.setup_result   = -ENOTSUP;
    zassert_equal(watchdog::initialize(), microhal::status::unsupported);
    zassert_equal(watchdog::refresh(), microhal::status::error);

    flaky_wdt_state.setup_result = 0;
    zassert_equal(watchdog::start(), microhal::status::ok, "retrying setup reuses the installed channel");
    zassert_equal(flaky_wdt_state.installs, 2);
    zassert_equal(flaky_wdt_state.setups, 2);
    zassert_equal(flaky_wdt_state.options, 0U, "setup options default to none");
    zassert_equal(watchdog::refresh(), microhal::status::ok);
    zassert_equal(flaky_wdt_state.feeds, 1);
}
#endif

ZTEST_SUITE(microhal_zephyr, nullptr, nullptr, nullptr, nullptr, nullptr);
