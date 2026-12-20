# microHAL Zephyr Module

microHAL can now be consumed as a Zephyr module in the same style as micrOSAL.
The module entry points are:

- `zephyr/module.yml`
- `zephyr/Kconfig`
- `zephyr/CMakeLists.txt`
- `zephyr/module_anchor.cpp`

Applications opt in by setting `CONFIG_MICRO_HAL=y` in `prj.conf` and adding
microHAL to `EXTRA_ZEPHYR_MODULES` when building outside a west workspace.
The module selects only the Zephyr backend for the application and module sources
so native vendor backends do not accidentally compile against Zephyr's SDK headers.

## Contractual Board Binding Example

`examples/zephyr_board_bindings.hpp` is the contractual example header for
board-owned Zephyr bindings. It demonstrates the intended boundary:

- `binding::spec` for GPIO resources resolved from devicetree aliases such as `led0`
- `binding::device` for device-backed peripherals resolved with `DEVICE_DT_GET()` from chosen nodes such as `zephyr_console`

The header is consumed by the Zephyr Twister test application under
`tests/zephyr/` so drift between the example binding pattern and the backend is
caught during Zephyr builds.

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
board boots, the ztest summary is printed on the console UART and both tests pass;
it cannot observe the LED, so a visual or probe check is still needed to
confirm the pin actually toggles.

## Runtime Coverage

The suites intentionally validate the binding seam on peripherals that are
present and dependable on the reference targets without extra external devices.

| Platform | Runner | Peripherals exercised | Status |
| --- | --- | --- | --- |
| `native_sim/native/64` | Host executable via Twister | GPIO (emulated), UART (PTY TX; emulated RX) | Executed in CI (Zephyr v4.5.0) and locally on NCS v3.4.1 (Zephyr 4.4.2): 5/5 pass. |
| `nrf52840dk/nrf52840` | Board via `--device-testing` | GPIO, UART | Builds locally on NCS v3.4.1; not run on hardware. |
| `stm32f4_disco` | Board via `--device-testing` | GPIO, UART | Built in CI only; not run. |
| `frdm_k64f` | Board via `--device-testing` | GPIO, UART | Built in CI only; not run. |

Each test binds `led0` through `gpio_dt_spec`, toggles it through the microHAL
GPIO facade and checks the level, then binds `zephyr_console` and performs a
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

Peripherals such as I2C, SPI, CAN, flash, DMA, PWM,
watchdog, and I2S are binding-aware in the Zephyr backend,
but they are not runtime-verified because those flows
need board-specific external-device models or more elaborate fixture setup.
