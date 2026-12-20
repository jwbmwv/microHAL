# Changelog

All notable changes to microHAL are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project follows
[Semantic Versioning](https://semver.org/spec/v2.0.0.html); see
[docs/api_stability.md](docs/api_stability.md) for what each version component promises.

## [Unreleased]

## [1.0.0] - 2026-12-19

First stable release. Nothing was released before it; `0.0.x` was development only.

The entries below describe the release relative to the final `0.0.1` development tree, because that
is the tree existing users of the repository are on.

### Added

- Compatibility promise and deprecation policy: [docs/api_stability.md](docs/api_stability.md).
- `microhal/version.hpp` with `MICROHAL_VERSION_MAJOR`, `MICROHAL_VERSION_MINOR`,
  `MICROHAL_VERSION_PATCH`, `MICROHAL_VERSION_STRING` and `MICROHAL_VERSION_NUMBER`. CMake fails the
  configure step when the header and the `VERSION` file disagree.
- Release workflow (`.github/workflows/release.yml`) that validates a `vMAJOR.MINOR.PATCH` tag
  against `VERSION` and this changelog, runs the hosted build and tests, and publishes a GitHub
  release.
- STM32 LL GPIO interrupts and flash erase/program/read now forward to the STM32 HAL implementation
  when `MICROHAL_ENABLE_STM32_HAL` is set, instead of returning a placeholder failure.
- Binding-backed Kinetis QSPI and I2S operations (and the other bindings that previously collapsed to a
  `bool`) now propagate the binding's `status`.
- A hardware-validation status table per backend in the README.
- A Zephyr `native_sim` runtime test (`microhal.ztest.native_sim`) and an `nrf52840dk` board target for
  the Zephyr test application. The application can be run on a board with Twister `--device-testing`.
- **I2C bus recovery** (`i2c::master::recover_bus()`):
  - Nordic nrfx: `nrfx_twim_bus_recover` on the binding's `scl_pin`/`sda_pin`. An initialized TWIM
    instance is uninitialized, recovered and re-initialized; `busy` while a transfer is active, `io_error`
    if SDA stays low. Needs nrfx `nrfx_twi_twim.c` in the application.
  - NuttX: `I2CIOC_RESET`, available with `CONFIG_I2C_RESET`.
  - Mock: recorded as `operation::recover_bus` and returns the scripted `recorder::i2c_result`, so
    application recovery logic can be tested on the host.
  - STM32 and Kinetis: a board binding may supply `static status recover_i2c_bus<Config>() noexcept`.
    The facade also uses it when a backend reports `unsupported` at run time. This hook was previously
    undocumented. See [docs/backend_sdk_requirements.md](docs/backend_sdk_requirements.md#i2c-bus-recovery).

### Changed

- **Capability claims now match the implementation.** A capability flag is set only when a working
  code path exists, and operations that a backend does not implement return `status::unsupported`
  instead of `status::error`. Facades report `unsupported` for the raw-backend fallbacks too.
  Capabilities no longer advertised:
  - UART `autobaud` on every backend (`arm_autobaud` and `apply_autobaud` return `unsupported`,
    `autobaud_helper` cannot be instantiated).
  - RTC `alarm` on STM32 HAL, STM32 LL, Kinetis, Zephyr and NuttX (kept on Nordic and the mock).
  - GPIO `isr` on Kinetis, and on STM32 LL unless `MICROHAL_ENABLE_STM32_HAL` is set.
  - RNG on STM32 HAL and Kinetis (`crc::accelerator::read_random()` returns `unsupported`).
  - ADC and DAC DMA on Kinetis.
  - Flash `non_blocking`, `isr` and `dma` on STM32 and Zephyr. Flash is blocking on every backend, so
    `flash::flash_config<..., EnableDma = true>` is now a compile error.
  - GPIO DMA triggering on STM32 HAL/LL, Kinetis and Zephyr; STM32 timer/PWM DMA; STM32 PWM
    complementary output and dead time; STM32 watchdog window mode; Zephyr UART DMA.
- STM32 PWM now derives its prescaler and period from the binding's timer clock, and applies the
  configured channel and polarity. Timer counter mode is applied; unsupported timer clock sources
  and PWM dead time fail at compile time.
- STM32 IWDG now derives prescaler/reload from `timeout_ms` and optional `binding::lsi_hz` (nominal
  32 kHz otherwise). LL readiness polling is bounded.
- STM32 bxCAN now derives exact baud timing from `binding::clock_hz` and configured `baudrate`, searching
  all timings representable by microHAL and bxCAN (4-25 quanta, prescaler up to 1024) for the sample
  point nearest 87.5%. It applies all four modes, rejects CAN FD and supports runtime reconfiguration.
- STM32 HAL and LL PWM duty updates compute the compare value in 64 bits, so 32-bit timer periods no
  longer overflow.
- `WatchdogConcept` rejects `window_mode` on a backend that does not advertise `window`. When a backend
  reports `independent` or `window`, the mode selected by `independent_mode` must also be advertised; a
  backend that reports neither (NuttX `/dev/watchdog`) leaves the hardware mode to the platform.
- Public CAN, timer, PWM and watchdog config templates accept an optional trailing binding type.
- `scripts/check_capability_claim_policy.sh` now inspects capability blocks. Its extraction pattern
  never matched the headers, so it previously passed without checking anything; it now fails when it
  inspects nothing. Its limits are described in
  [docs/api_stability.md](docs/api_stability.md#capability-claims).
- **The exported `microhal::microhal` target is minimal.** It carries only the include directory, the
  C++20 minimum and any baked-in backend selection. It no longer exports
  `-fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic`, `MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS`,
  `MICROHAL_EXPECTED_BACKEND_COUNT`, or a duplicated include directory. Consumers that relied on those
  must set them on their own targets. Without the suppression define, consumers now see the
  missing-MCU `#warning`s.
- `MICROHAL_ENABLE_TESTS` and `MICROHAL_ENABLE_EXAMPLES` are honoured and default to `ON` only when
  microHAL is the top-level project. `MICROHAL_ENABLE_STRICT` and `MICROHAL_WERROR` apply to
  microHAL's own targets only.
- Tests and examples that need a particular backend are built only when the selected
  `MICROHAL_BACKENDS` include it, so a single-backend build now configures, builds and tests
  completely.
- Backend selection for `find_package` consumers is documented: set `MICROHAL_BACKENDS` when
  installing to bake a selection into the target, or define `MICROHAL_BACKENDS_EXPLICIT` and
  `MICROHAL_ENABLE_<BACKEND>` on the consuming target. See the README.
- `backend_dispatch_table<B>` is now `[[deprecated]]` and is removed in 2.0. Use the per-peripheral
  `*_api_t<B>` aliases.

### Removed

- The unimplemented `backend_kind::renesas_ra_fsp`, `backend_kind::ti_simplelink_driverlib`,
  `vendor_kind::renesas_ra`, `vendor_kind::ti_simplelink`, and the `renesas_ra_tag` and
  `ti_simplelink_tag` structs. They named backends that do not exist. The numeric values of the
  remaining `backend_kind` and `vendor_kind` enumerators changed; do not persist them.
- `examples/stm32_uart_autobaud.cpp`, because no backend implements autobaud.

### Fixed

- **Zephyr UART was dead code.** `uart_api` was guarded by `CONFIG_UART`, which is not a Zephyr Kconfig
  symbol, so `initialize`, `write_blocking`, `read_blocking` and `start_async_rx` always returned
  `false`. The guard is now `CONFIG_SERIAL`, and the default
  `MICROHAL_VENDOR_VALIDATION_ZEPHYR_DEFINITIONS` was corrected to match. Found by running the Zephyr test on
  `native_sim`; the previous test suites were build-only in CI.
- Zephyr flash erase-region lookup no longer narrows `size_t` to `uint32_t` implicitly.
- **`contractual-examples-ci` now builds against real STM32 headers.** In vendor-validation mode the
  examples are compiled as object libraries (nothing to link: vendor validation supplies headers only),
  the preset carries the `arm-none-eabi-g++` toolchain settings, and the STM32F4 row of
  `scripts/validate_stm32_vendor_matrix.sh` builds `microhal_contractual_examples`. The CAN and PWM
  examples were rewritten to use typed `binding::base_address` configurations; the STM32 backends reject
  the legacy numeric-index `can_config`/`timer_config`/`pwm_config` aliases at compile time.
- STM32 PWM now uses `period` consistently as counter ticks, programming ARR as `period - 1`.
- Corrected capability claims that were not backed by a code path (see **Changed**). Code that
  instantiated a facade for a no-longer-claimed capability now fails to compile or receives
  `status::unsupported`, where it previously received `status::error` or a false success.
- **`i2c::master::recover_bus()` never reached a backend.** The facade looked for `recover_bus` on the
  `i2c_api_adapter`, which did not forward it, so the existing Zephyr implementation was unreachable and
  every backend reported `unsupported`. The adapter now forwards it.
- Zephyr UART `read_blocking()` treated the first empty `uart_poll_in()` poll as a failure. It now retries
  until the payload is complete or `Config::timeout_ms` (default 1000 ms) expires, returning
  `status::timeout`. The deadline covers the whole call: a byte read at or after it also returns
  `status::timeout`, while a zero timeout still drains bytes that are already pending.
- Zephyr UART `start_async_rx()` registered the completion handler directly as the Zephyr IRQ callback,
  which has a different signature and never read the RX FIFO. A backend trampoline now fills the buffer
  and invokes the handler once it is full. It requires `CONFIG_UART_INTERRUPT_DRIVEN` and otherwise
  returns `status::unsupported`; without that option a Zephyr build no longer advertises UART
  `non_blocking`/`isr`, so a configuration with `enable_interrupts = true` is rejected at compile time.
  The example `console_uart_cfg` now sets `enable_interrupts = false`, since it only uses polled I/O.
- Nordic TWIM `recover_bus()` holds the TWIM resource claim while recovering an uninitialized instance,
  returns `status::busy` if another personality owns the block, reports a restore failure ahead of a
  stuck bus, and re-masks the IRQ for polled configurations after re-initialization.
- STM32 PWM no longer wraps 100% duty to 0% at the default `period_max`. The default is now 65 535
  ticks, and 16-bit timers saturate the compare value at `UINT16_MAX`.
- STM32 LL PWM `start()` sets `BDTR.MOE` on advanced timers, and `stop()` disables the counter (and MOE)
  only after the last channel is disabled. A host register-fake test (`stm32_pwm_backend`, Linux only)
  covers both the LL and HAL PWM backends: 32-bit compare values, 16-bit full-duty saturation, `MOE`, and
  a shared counter that keeps running while another channel (or a complementary output) is enabled.
- Zephyr UART interrupt-driven RX ignores the result of `uart_irq_update()`, which returns `void` from
  Zephyr 4.5 onward and `int` in earlier releases, so the backend builds against both.
- STM32 LL IWDG starts the watchdog before waiting for the prescaler and reload registers, disables the
  window on window-capable parts, reloads the counter, and returns `status::timeout` if the registers
  never update. STM32 HAL IWDG disables the window instead of leaving it at zero.
- STM32 HAL CAN `configure_timing()` stops only a `LISTENING` controller and returns `status::error`
  for an uninitialized (`RESET`) handle. A host HAL-fake test (`stm32_hal_can_state`) covers the
  `RESET`/`READY`/`LISTENING`/`ERROR` transitions and the Stop/Init/Start failure paths.
- The installed CMake package uses `CMAKE_INSTALL_INCLUDEDIR` for its include path instead of a
  hard-coded `include`.

### Backend interface

- Raw backend entry points for operations a backend does not implement now return
  `status::unsupported`. The `backend_selector.hpp` fallbacks for raw backends follow the same rule.

### Known limitations

- Hardware behaviour is largely unvalidated. See the README's hardware-validation table for what each
  backend has been checked against.
- I2C bus recovery on Nordic and NuttX was validated by host fakes, real-SDK compilation (nrfx) and a
  stubbed-header compile (NuttX) only; it has not run against a stuck bus or against a real NuttX tree.
- The `contractual-examples-ci` preset is compile-only: the examples are not linked or run, and only the
  STM32F4/STM32F407 configuration is validated; see
  [docs/vendor_validation.md](docs/vendor_validation.md).
- The NuttX and Kinetis SDK paths could not be built locally during release preparation, and NuttX is
  built in CI only when `MICROHAL_NUTTX_INCLUDE_DIRS` is set. The Zephyr backend was built and its
  GPIO/UART test run on `native_sim` (Zephyr 4.4.2) locally; the Zephyr board suites in CI are build-only.
