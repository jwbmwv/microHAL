# microHAL Zephyr Module

microHAL can be used as a Zephyr module in the same style as micrOSAL.
The module entry points are:

- `zephyr/module.yml`
- `zephyr/Kconfig`
- `zephyr/CMakeLists.txt`
- `zephyr/module_anchor.cpp`

Applications opt in by setting `CONFIG_MICRO_HAL=y` in `prj.conf` and adding
microHAL to `EXTRA_ZEPHYR_MODULES` when building outside a west workspace.
Provide microUtil as a Zephyr module or set `MICROUTIL_INCLUDE_DIR` in CMake
or the environment to the directory containing `microutil/bit_field.hpp`.
For a core-only microUtil module, set `CONFIG_MICROUTIL_ETL=n` and
`CONFIG_MICROUTIL_MDSPAN=n` in `prj.conf`.

The module selects only the Zephyr backend for the application and module sources
so native vendor backends do not accidentally compile against Zephyr's SDK headers.
It exports the public headers to the application. The backend recognizes
`__ZEPHYR__`; applications need neither a manual include path nor a synthetic
`CONFIG_ZEPHYR_KERNEL` definition.

## Contractual Board Binding Example

`examples/zephyr_board_bindings.hpp` is the contractual example header for
board-owned Zephyr bindings. It demonstrates the intended boundary:

- `binding::spec` for GPIO resources resolved from devicetree aliases such as `led0`
- `binding::device` for device-backed peripherals resolved with `DEVICE_DT_GET()` from chosen nodes such as `zephyr_console`

The header is consumed by the Zephyr Twister test application under
`tests/zephyr/` so drift between the example binding pattern and the backend is
caught during Zephyr builds.

## Zephyr operation contracts

- **GPIO:** With `CONFIG_GPIO`, `configure()`, `write()`, `toggle()`,
  `enable_interrupt()` and `disable_interrupt()` (when registered) return `status::error` for a
  null binding or a port that is not ready, and map driver errors (for example
  `-EIO` to `io_error`, `-EBUSY` to `busy`, `-ENOTSUP`/`-ENOSYS` to
  `unsupported`). `set()` and `clear()` discard that result; call `write(level)`
  when the caller must know. `read()` still returns `false` on failure.
- **GPIO interrupts:** `enable_interrupt<Handler>()` registers one
  `gpio_callback` per pin configuration, then enables the trigger. If enabling
  fails, the backend removes the callback. If removal fails, the cleanup
  error is returned and the callback stays registered until removal succeeds.
  Retry `disable_interrupt()` before releasing handler resources. The handler
  may take `()`, `(microhal::status)` (always `ok`) or Zephyr's
  `(const device*, gpio_callback*, gpio_port_pins_t)`, and runs in the
  driver's interrupt context. Enabling again replaces the handler.
  `disable_interrupt()` disables the trigger, then removes the callback; it
  returns `ok` without accessing the device when this configuration has no
  registered callback, even if another configuration uses the pin. A `none` trigger returns
  `invalid_argument`. On STM32 (Zephyr v4.5.0 `gpio_stm32`), a pin number
  already claimed on another port returns `busy` because EXTI lines are shared
  by pin number, and level triggers return `unsupported` except on STM32WB0.
- **Watchdog:** With `CONFIG_WATCHDOG`, `initialize()` installs the timeout
  once and calls `wdt_setup()`, which starts the watchdog. `start()` calls the
  same path and returns `ok` without reinstalling once started, because drivers
  such as STM32 IWDG reject a second install (`-ENOMEM`). Install and setup
  failures return mapped errors and leave the watchdog unstarted; a successful
  install is kept, so a retry only repeats `wdt_setup()`. `refresh()` returns
  `error` until the watchdog has started. Set `binding::setup_options` (or
  `Config::setup_options`) to pass options such as
  `WDT_OPT_PAUSE_HALTED_BY_DBG`; the default is none, because some drivers
  reject unsupported options. Use one configuration per watchdog device; its
  installed channel and started state are shared across translation units. The
  window minimum is `timeout_ms / 2` in window mode; IWDG ignores it.
- **Counter:** With `CONFIG_COUNTER`, `timer::read_counter()` returns ticks
  or an error. The older `counter()` returns zero on failure. A current count
  is not an edge timestamp; use input capture for that.
- **Compare:** `enable_capture_compare<Channel, Handler>()` on a compare
  channel registers `Handler` for the channel's counter alarm (counter channel
  `channel_index - 1`). Registration alone does not claim a driver alarm.
  Only a pending alarm armed by this configuration is cancelled on replacement
  or disable. If another user has an active alarm, arming returns `busy`.
  An optional `Channel::compare_ticks` member arms the first event;
  otherwise `set_compare<Channel>(ticks)` arms each one. Each
  alarm is one-shot at an absolute counter value, so re-arm it from the
  handler for a periodic slot clock. `set_compare` returns `timeout`, with no
  event delivered, when `ticks` is not strictly ahead of the counter by at
  most half a wrap (`(top + 1) / 2` ticks) in the device's counting direction.
  To detect deadlines passed while arming, the backend sets the device's
  guard period to `top / 2` ticks. Without a nonzero guard or driver support
  for late detection, `set_compare` returns `unsupported` without arming.
  A late `compare_ticks` leaves the channel disabled. `Handler` may take
  `status` or nothing and runs in interrupt context.
- **Capture:** Input capture needs `CONFIG_COUNTER_CAPTURE`, which is
  experimental in Zephyr v4.5, and a driver that implements it (STM32
  counter does). Without it, enabling a capture channel returns
  `unsupported`. The default flags are rising-edge and continuous; set
  `Channel::capture_flags` to override them. `capture_value()` returns the
  last latched ticks, including from a handler invoked before enabling returns.
  If enabling fails after configuration, the backend disables capture and
  reports any cleanup error. On STM32, put the timer channel's `pinctrl-0`
  on the `st,stm32-counter` node.
- **Channels:** Requesting both capture and compare in one configuration
  returns `unsupported`. A second enable on the same timer configuration
  and channel index returns `busy`, even with a different channel type.
  Channels above the device's runtime channel count return `invalid_argument`.
  If `set_compare()` and `disable_capture_compare()` overlap on the same
  channel, the second operation returns `busy` without waiting. This also
  applies to handler re-arming before an earlier driver call returns. Retry
  outside the ISR. If cancellation, capture disable or capture rollback fails,
  the channel stays owned and callbacks may still arrive. Keep the handler
  valid and retry `disable_capture_compare()`.
- **SPI:** Enable `CONFIG_SPI` and `CONFIG_SPI_ASYNC` for automatic-mode
  `transfer_async`. Bind `device` and a persistent `spi_config` (or `config`).
  The driver must support callbacks; otherwise submission returns `unsupported`.
  STM32 also needs `CONFIG_SPI_STM32_INTERRUPT` or usable DMA channels.
  Keep both payloads alive until completion. The backend holds one descriptor
  pair per configuration and rejects overlap with `busy`. A submission failure
  releases the slot immediately. A `noexcept` handler accepting `status` can
  observe completion errors; a no-argument handler cannot. Treat callbacks
  as interrupt-context code. Serialize bus access: submission may wait for a
  busy bus, and there is no automatic-mode abort or hard deadline.
- **I2S:** With `CONFIG_I2S`, supply `tx_config` and/or `rx_config` (or
  `config` for both), plus `device` or separate `tx_device` and `rx_device`.
  Use persistent 16-bit Zephyr configurations and initialized slabs sized
  for the configured blocks and queue depths. Serialize calls and use one
  configuration per stream. Both directions must configure successfully when
  supplied; retry `initialize()` after a configuration failure.
  `transmit_blocking()` copies into the driver's slab before the first START.
  Success means queued, not played. `receive_blocking()` requires a full
  block, releases it even on a size mismatch and never copies a partial block.
  The Zephyr configuration timeout applies to driver waits, not the whole
  duplex call. For a shared device, use compatible TX and RX settings with
  equal block sizes. `transfer_blocking()` queues TX and issues one
  `I2S_DIR_BOTH` START, then reads RX. Subsequent transfers reuse the running
  stream. Stop a single active direction before switching to duplex.
  A failed duplex START or read triggers a joint DROP. If DROP fails, retry
  `stop()` before reusing either direction. Separate devices still start
  independently. RX failure cannot undo samples already transmitted.
  After an xrun use `stop()` (DROP, not drain) and re-prime the stream.
  Retry a failed DROP before reusing that direction. Verify in-flight DMA
  reclamation and clock synchronization with the actual driver and board.
- **Random values:** The CRC facade exposes RNG operations when
  `CONFIG_ENTROPY_HAS_DRIVER` is set. Request `CONFIG_CSPRNG_NEEDED` on
  Zephyr v4.5. `read_random()` uses `sys_csrand_get` and reports errors;
  without `CONFIG_CSPRNG_ENABLED` or with `CONFIG_TEST_CSPRNG_GENERATOR`
  it returns `unsupported`. `get_random()` uses `sys_rand32_get` and is
  not a secure or error-reporting API.

## Twister, native_sim And Boards

The Zephyr test application lives under `tests/zephyr/` and is run through
Twister. The suites are:

- `microhal.ztest.native_sim` — runs on the host (`native_sim/native/64`)
  against Zephyr's GPIO emulator, PTY UART and an emulated UART
  (`zephyr,uart-emul`, added by `tests/zephyr/boards/native_sim_native_64.overlay`)
  used to inject receive data. This is the only suite CI executes.
- `microhal.ztest.nrf52840dk` — builds for the nRF52840 DK; runs on the board
  with `--device-testing`.
- `microhal.ztest.renode_stm32f4_disco` and `microhal.ztest.renode_frdm_k64f` —
  build for the reference boards. The names are historical: nothing in CI or
  release validation runs them under Renode.

The [Zephyr tests workflow](../.github/workflows/zephyr-tests.yml) builds the two
board suites with Twister (`--build-only`) against Zephyr v3.7.0 LTS and v4.5.0,
and additionally runs the `native_sim` suite on v4.5.0. It does not execute any
suite on a board or under Renode.
CI uses Python 3.12 and installs `setuptools<81` for Zephyr v3.7.0's legacy
`pkg_resources` dependency.
Each target uses a separate Twister output directory. CI prints failing build logs
inline and uploads the available logs and reports for each Zephyr version.

Run the host test with:

```bash
source /path/to/zephyr-env.sh

west twister -T tests/zephyr -p native_sim/native/64 --inline-logs
```

Run the same application on a physical board (the smoke test: it toggles `led0`
through the microHAL GPIO facade and transmits on the console UART):

```bash
west twister -T tests/zephyr -p nrf52840dk/nrf52840 --device-testing \
  --device-serial /dev/ttyACM0 --west-flash
```

`stm32f4_disco` and `frdm_k64f` work the same way. The suite passes when the
board boots, the ztest summary is printed on the console UART and all enabled tests pass;
it cannot observe the LED, so a visual or probe check is still needed to
confirm the pin actually toggles.

## Runtime Coverage

The suites intentionally validate the binding seam on peripherals that are
present and dependable on the reference targets without extra external devices.

| Platform | Runner | Peripherals exercised | Status |
| --- | --- | --- | --- |
| `native_sim/native/64` | Host executable | GPIO (including interrupts), UART, counter, SPI and I2S fixtures, RNG provider, watchdog fixture, plus a fake counter for compare and capture | Zephyr v4.5.0: 24/24 passed locally with the native scenario options. |
| `nrf52840dk/nrf52840` | Board via `--device-testing` | GPIO, UART | Builds locally on NCS v3.4.1; not run on hardware. |
| `stm32f4_disco` | Board via `--device-testing` | GPIO, UART | Built on Zephyr v3.7.0 and v4.5.0; not run on hardware. |
| `frdm_k64f` | Board via `--device-testing` | GPIO, UART | Built on Zephyr v3.7.0 and v4.5.0; not run on hardware. |

The smoke tests bind `led0` through `gpio_dt_spec`, toggle it through the microHAL
GPIO facade and check the level, then bind `zephyr_console` and perform a
blocking UART transmit through the Zephyr backend. On `native_sim` the LED level
is read from the GPIO emulator's output latch because `gpio_emul` does not
report output-only pins through `gpio_pin_get`. The `native_sim` suite also
checks that `read_blocking()` waits for bytes that arrive mid-call and returns
`status::timeout` after `Config::timeout_ms`, that a zero timeout drains pending
bytes without waiting, and that `start_async_rx()` fills
the whole buffer before its completion handler runs.

### UART receive semantics

- `read_blocking()` polls with `uart_poll_in()` until every byte has arrived or
  `Config::timeout_ms` (default 1000 ms) has elapsed for the whole call, then
  returns `status::timeout`. A byte read at or after the deadline also returns
  `status::timeout`; the payload then holds the bytes received so far. With
  `timeout_ms = 0` the call drains bytes that are already pending and returns
  `status::timeout` on the first empty poll. Driver errors map to `status::busy`,
  `status::unsupported` or `status::io_error`.
- `start_async_rx()` requires `CONFIG_UART_INTERRUPT_DRIVEN=y`; otherwise it
  returns `status::unsupported`, and the backend's UART capability does not
  advertise `non_blocking` or `isr`, so a configuration with
  `enable_interrupts = true` fails to compile. While a request is active the backend owns the
  device's UART IRQ callback (`uart_irq_callback_user_data_set`), so do not
  install another callback on the same device. The handler runs in interrupt
  context once `payload.size()` bytes have been received. A second request for
  the same configuration returns `status::busy`, and there is no abort in
  automatic mode.

The SPI fixture defers completion to exercise descriptor lifetime and errors.
Two I2S fixtures share a real kernel slab to test ownership and recovery.
GPIO interrupt tests drive edges through `gpio_emul` and check delivery,
replacement and removal; fake GPIO devices check not-ready ports, driver errors
and callback rollback. The fake counter checks alarm ownership, overlapping
re-arm and disable calls, and delayed callbacks. Fake watchdog devices model
IWDG install-once behavior to check `initialize()` then `start()`, `refresh()`
from a second translation unit, failure retries and setup options.
These tests do not measure physical SPI timing, audio synchronization, DMA
behavior, entropy quality, EXTI routing or a real watchdog reset or debug
freeze. I2C, CAN, flash, DMA, PWM and watchdog still need device-specific
runtime validation.
