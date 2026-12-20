// SPDX-License-Identifier: Apache-2.0
/**
 * @file main.cpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 * @copyright Copyright (c) 2026 James Baldwin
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
#include "microhal/dma/dma.hpp"
#include "microhal/flash/flash.hpp"
#include "microhal/i2c/i2c.hpp"
#include "microhal/timers/timer.hpp"
#include "microhal/uart/uart.hpp"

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
  static constexpr std::uint8_t channel{0U};
};

struct i2c_compile_config final
{
  static constexpr const struct device* device{nullptr};
  static constexpr std::uint8_t instance_index{0U};
  static constexpr std::uint32_t clock_hz{100'000U};
  static constexpr microhal::i2c_address_mode address_mode{microhal::i2c_address_mode::seven_bit};
  static constexpr bool enable_dma{false};
  static constexpr bool enable_interrupts{false};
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
  using dma_api = microhal::backend_traits<zephyr_backend>::dma_api;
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

  static constexpr std::uint32_t baud_rate{115200U};
  static constexpr microhal::uart_parity parity{microhal::uart_parity::none};
  static constexpr microhal::uart_stop_bits stop_bits{microhal::uart_stop_bits::one};
  static constexpr bool enable_dma{false};
  static constexpr bool enable_interrupts{true};
  static constexpr bool require_fifo{false};
  static constexpr bool require_lpuart{false};
  static constexpr std::uint32_t timeout_ms{50U};
};

using emul_uart = microhal::uart::port<zephyr_backend, emul_uart_cfg>;

static const struct device* const emul_uart_device = emul_uart_binding::device;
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
  const std::int64_t started = k_uptime_get();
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

  static constexpr std::uint32_t baud_rate{115200U};
  static constexpr microhal::uart_parity parity{microhal::uart_parity::none};
  static constexpr microhal::uart_stop_bits stop_bits{microhal::uart_stop_bits::one};
  static constexpr bool enable_dma{false};
  static constexpr bool enable_interrupts{false};
  static constexpr bool require_fifo{false};
  static constexpr bool require_lpuart{false};
  static constexpr std::uint32_t timeout_ms{0U};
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

static volatile unsigned rx_completions = 0U;
static volatile microhal::status rx_result = microhal::status::error;

static void on_rx_complete(const microhal::status result) noexcept
{
  rx_result = result;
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

ZTEST_SUITE(microhal_zephyr, nullptr, nullptr, nullptr, nullptr, nullptr);
