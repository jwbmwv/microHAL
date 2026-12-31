# microHAL Architecture

## Goals

- C++20 minimum, header-first microHAL for deterministic Cortex-M style targets; newer language modes remain supported.
- No exceptions, RTTI, dynamic allocation, virtual dispatch, or runtime backend selection.
- Compile-time backend capability validation with clear diagnostics.
- Backend-facing APIs structured to map onto STM32Cube HAL/LL, NXP MCUXpresso, Nordic nrfx, Zephyr, NuttX, and the host mock backend.

Optional newer-standard features must provide a material benefit and preserve the C++20 API
and runtime behavior. Feature-test macros, rather than language-version checks alone, gate
these additions. I2C/SPI clock validation uses C++26 generated assertion messages when available
to include the requested frequency and backend maximum, with fixed messages otherwise.

## Diagram Set

PlantUML source files live in [docs/diagrams/README.md](diagrams/README.md).

- [Configuration validation flow](diagrams/generated/config_validation_flow.svg)
- [Binding model comparison](diagrams/generated/binding_model_comparison.svg)
- [Backend selection and preset map](diagrams/generated/backend_selection_preset_map.svg)
- [Test coverage map](diagrams/generated/test_coverage_map.svg)

![Configuration validation flow](diagrams/generated/config_validation_flow.svg)

![Binding model comparison](diagrams/generated/binding_model_comparison.svg)

![Backend selection and preset map](diagrams/generated/backend_selection_preset_map.svg)

![Test coverage map](diagrams/generated/test_coverage_map.svg)

## Layering

```mermaid
flowchart TB
    App["Application / board layer<br/>owns pin maps, clocks, IRQ priorities"]
    Facade["Peripheral facades<br/>microhal::uart::port, microhal::i2c::master, ..."]
    Core["Core<br/>traits · capabilities · concepts · status"]
    Backend["Backend API structs<br/>backends/stm32/hal, .../ll, kinetis, nordic/nrfx, zephyr, nuttx, mock"]
    SDK["Vendor SDK / registers"]

    App --> Facade
    Facade --> Core
    Facade --> Backend
    Backend --> SDK

    classDef novendor fill:#e8f4ff,stroke:#3178c6;
    class App,Facade,Core novendor;
```

Everything above the backend layer is free of vendor types. The backend API structs are the only
place allowed to name an SDK symbol.

## Backend SDK Contract

Backend portability in microHAL is intentionally explicit: each backend compiles only when its
environment contract is present, and each board provides concrete resource bindings.

```mermaid
flowchart LR
  HAL[STM32Cube HAL/LL + CMSIS]
  KIN[MCUXpresso SDK\n+fsl_common.h + optional fsl_* modules]
  NRF[Nordic nrfx SDK\n+nrfx.h + optional nrfx_* drivers]
  ZEP[Zephyr source + generated headers]
  NUT[NuttX headers + CONFIG_*]
  MOCK[Host compiler only]

  HAL --> BT[backend_traits specializations]
  KIN --> BT
  NRF --> BT
  ZEP --> BT
  NUT --> BT
  MOCK --> BT

  BT --> FAC[Facade layer]
  FAC --> APP[Application / board bindings]
```

See [backend SDK requirements](backend_sdk_requirements.md) for the exact per-backend include,
definition, and board-binding requirements.

## Directory Layout

```text
microHAL/
  include/
    microhal/
      core/
        backend_config.hpp   # which backends are compiled in
        backend_selector.hpp # per-peripheral API aliases, kind -> tag mapping
        capabilities.hpp     # backend registry, capability_for<Backend, Peripheral>()
        concepts.hpp         # predicate layer + diagnostic layer
        status.hpp           # status / result<T> error vocabulary
        traits.hpp           # tags, enums, capability structs, backend_traits primary template
      backends/
        stm32/hal/traits.hpp
        stm32/ll/traits.hpp
        kinetis/espresso/traits.hpp
        nordic/nrfx/traits.hpp
        zephyr/traits.hpp
        nuttx/traits.hpp
        mock/traits.hpp      # host recording backend used by the runtime tests
      adc/adc.hpp
      can/can.hpp
      crc/crc.hpp
      dac/dac.hpp
      dma/dma.hpp
      ethernet/ethernet.hpp
      flash/flash.hpp
      gpio/gpio.hpp
      i2c/i2c.hpp
      i2s/i2s.hpp
      pwm/pwm.hpp
      qspi/qspi.hpp
      rcc/rcc.hpp
      rtc/rtc.hpp
      sd/sd.hpp
      spi/spi.hpp
      timers/timer.hpp
      uart/
        uart.hpp
        uart_autobaud.hpp
      usb/usb.hpp
      watchdog/watchdog.hpp
  cmake/
  tests/
  examples/
  docs/
```

## Core Model

- `backend_traits<BackendTag>` is the only backend registration point. A specialization publishes
  peripheral API type aliases (`uart_api`, `i2c_api`, ...) and one `consteval` capability accessor
  per peripheral (`uart_capability()`, `i2c_capability()`, ...).
- `backend_registry` is a `constexpr` array of `backend_descriptor` values for the backends compiled
  into the current translation unit. Its size therefore depends on `MICROHAL_BACKENDS`.
- `capability_for<Backend, Peripheral>()` is the single enum-to-accessor mapping. It returns the
  `base_capability` subset shared by every peripheral; peripheral-specific fields stay reachable via
  the typed `backend_traits<B>::x_capability()` accessors.
- Per-peripheral aliases `uart_api_t<B>`, `i2c_api_t<B>`, ... resolve a backend's API struct. Because
  an alias template is only instantiated on use, a backend may implement a subset of the twenty
  peripherals. `backend_dispatch_table<B>` is marked `[[deprecated]]` and is removed in 2.0: naming
  it forces the backend to define all twenty.
- Public peripheral facades are constrained by concepts and contain only `static inline` entry
  points. They hold no state.
- Capability failures terminate during template substitution through `consteval` validators.

### Tag dispatch, end to end

```mermaid
sequenceDiagram
    participant App as Application
    participant Facade as uart::port<Backend, Config>
    participant Alias as uart_api_t<Backend>
    participant Impl as backends::stm32::hal::uart_api
    participant SDK as HAL_UART_Transmit

    App->>Facade: write_blocking(payload)
    Note over Facade: concepts already checked<br/>at instantiation time
    Facade->>Alias: backend_traits<Backend>::uart_api
    Alias->>Impl: write_blocking<Config>(payload)
    Impl->>SDK: (&handle_storage, ..., timeout_for<Config>())
    SDK-->>Impl: HAL_StatusTypeDef
    Impl-->>Facade: bool
    Note over Facade: detail::as_status normalises<br/>void / bool / status
    Facade-->>App: microhal::status
```

All of the indirection above is resolved at compile time; the generated code is a direct call.

## Error Reporting

microHAL is compiled with `-fno-exceptions`, so every fallible operation reports through
`microhal::status`, and value-returning operations through `microhal::result<T>`.

```mermaid
flowchart LR
    subgraph Backends
      A["void"]
      B["bool"]
      C["status"]
    end
    N["detail::as_status"]
    S["microhal::status"]
    R["microhal::result&lt;T&gt;"]

    A --> N
    B --> N
    C --> N
    N --> S
    N --> R
```

Backends were deliberately left free to return `void`, `bool`, or `status`: normalising at the
facade avoids rewriting five backends times twenty peripherals, and the adapter compiles away.

Facade entry points are `[[nodiscard]]`, so ignoring a failure is a warning (an error under the
vendor-validation build, which uses `-Werror`). `gpio::pin::set()` and `gpio::pin::clear()` still
return `void` for fast output paths and discard backend errors; use `gpio::pin::write(level)` when a
caller must observe a not-ready device or driver error. Pure queries such as `timer::counter()`
return their value directly rather than a `status`.

## Concepts: predicate layer versus diagnostic layer

Two distinct jobs are kept separate, because a concept that hard-errors cannot be used to make a
decision:

- **Predicate layer** — `peripheral_available<B, P>()`, `peripheral_isr_available<B, P>()`,
  `peripheral_dma_available<B, P>()`, and the concepts `SupportedPeripheralConcept`,
  `IsrCapableConcept`, `DmaCapableConcept`. These evaluate to `false` for an unsupported
  combination and are safe inside `if constexpr` and `requires` clauses.
- **Diagnostic layer** — `validate_capability<B, P>()` and the `validate_*_config<B, C>()` family.
  These `static_assert` with a readable message and are meant to be called where a failure should
  stop the build.

Note that the per-peripheral configuration concepts (`UartConcept`, `I2cMasterConcept`, and so on)
are still built on the diagnostic `validate_*_config` functions. They report a precise message on
misconfiguration, but they hard-error rather than evaluating to `false`, so they must not be used
to branch on.

## Board Binding Layer

- Resource binding is a first-class integration concern across all backends, not just Zephyr.
- Applications are expected to own a board directory outside the microHAL library tree that names concrete resources such as `status_led`, `console_uart`, `sensor_i2c`, `motor_pwm`, and `log_flash`.
- Public configs may use numeric locators such as `instance_index`, `port_index`, `pin_index`, `timer_index`, and `channel`, but board integrations should prefer a nested `binding` type.
- The `binding` type carries backend-specific resource identity while the config keeps transport and policy choices such as baud rate, transfer mode, polarity, IRQ use, DMA intent, or sample rate.
- The currently implemented Zephyr convention is: GPIO bindings expose `binding::spec` as a `gpio_dt_spec`, device-backed peripherals expose `binding::device` (resolved with `DEVICE_DT_GET()` in board code), and SPI bindings additionally expose `binding::spi_config`.
- The currently implemented STM32 and Kinetis convention is: register-backed peripherals expose `binding::base_address`, while GPIO bindings expose `binding::port_index`, `binding::pin_index`, and backend-specific routing data such as `binding::alternate_function` or `binding::mux`.
- For Ethernet and SD on STM32 HAL, prefer `microhal::ethernet::bound_mac_config<Binding, ...>` and `microhal::sd::bound_host_config<Binding, ...>` so board code can supply the extra hardware identity those peripherals need.
- STM32 Ethernet bindings may expose `binding::base_address`, `binding::media_interface`, optional `binding::mac_address`, and optional RX pool sizing via `binding::rx_buffer_size` and `binding::rx_buffer_count`.
- STM32 SD bindings may expose `binding::base_address` plus optional startup tuning such as `binding::clock_divider` and `binding::hardware_flow_control` when the vendor HAL needs board-specific values.
- Traditional vendor HAL bindings can also carry clock gates, DMA mux selections, timer channels, and static flash layout alongside those identity fields.
- STM32 GPIO interrupt bindings must provide `binding::enable_interrupt<Handler>()`. microHAL configures the EXTI edge from `PinConfig::interrupt_trigger`; the board hook owns NVIC setup and the interrupt-vector dispatch to `Handler`.
- Zephyr GPIO interrupts need no board hook: the backend registers a `gpio_callback` for `binding::spec`, and `gpio::pin::disable_interrupt()` removes it. Nordic nrfx and STM32 HAL/LL also implement `disable_interrupt()`; Kinetis returns `unsupported`.
- STM32 DAC configs resolve a nested binding's `base_address` first, then a legacy `instance_index` (`1` maps to `DAC1`, and so on). HAL state is isolated per configuration so two board DAC bindings cannot alias a shared handle.
- Peripheral clocks, pin muxing, DMA/DMAMUX routing, cache policy, and IRQ priorities remain explicit board work. The generic facade does not infer those routes from an instance number because the mapping is MCU-, package-, and board-specific.
- Backends should prefer `Config::binding` when present and treat raw numeric locators as a compatibility path for generic examples and simple bring-up.

```cpp
namespace app::board
{

struct console_uart_binding final
{
  static constexpr const struct device* device{DEVICE_DT_GET(DT_CHOSEN(zephyr_console))};
};

struct console_uart_cfg final
{
  using binding = console_uart_binding;

  static constexpr std::uint32_t baud_rate{115200U};
  static constexpr microhal::uart_parity parity{microhal::uart_parity::none};
  static constexpr microhal::uart_stop_bits stop_bits{microhal::uart_stop_bits::one};
  static constexpr bool enable_dma{false};
  static constexpr bool enable_interrupts{true};
  static constexpr bool require_fifo{false};
  static constexpr bool require_lpuart{false};
};

} // namespace app::board
```

## Capability Matrix Representation

- Each peripheral has its own capability struct (`gpio_capability`, `uart_capability`,
  `adc_capability`, ...). All of them begin with the same seven fields as `base_capability`
  (`supported`, `blocking`, `non_blocking`, `isr`, `dma`, `instance_count`, `max_frequency_hz`) and
  then add peripheral-specific fields such as `fifo_depth`, `resolution_bits`, or `erase_bytes`.
- A backend specialization publishes one `static consteval x_capability()` accessor per peripheral.
  There is no `capability_table` member and no per-backend `capability_for` member.
- Generic code reaches capabilities through the free functions in `core/capabilities.hpp`:
  `capability_for<Backend, Peripheral>()`, `peripheral_supported<Backend, Peripheral>()`,
  `peripheral_supports_isr<...>()`, and `peripheral_supports_dma<...>()`.
- `to_base_capability()` projects any typed capability struct onto the shared subset, which is what
  lets the enum-to-accessor mapping live in exactly one place.

## Generic Autobaud

- The autobaud layer is fully optional and selected at compile time.
- `autobaud_config` names the GPIO sense pin, timer resource, supported baud range, and whether the UART RX pin is temporarily reconfigured as GPIO.
- `autobaud_helper` is ISR-oriented: capture deltas arrive from a timer capture interrupt, are converted to a `baud_rate`, and are applied through the backend-specific UART hook.
- When unused, no autobaud code is referenced or instantiated.
- No backend currently advertises `uart_capability().autobaud`, so `autobaud_helper` cannot be instantiated
  yet; every backend's `arm_autobaud`/`apply_autobaud` entry point returns `status::unsupported`. A backend
  that implements both hooks must set the capability flag in the same change.

## Implementation Patterns

### Static Handle Storage
To avoid passing handles through function parameters (which would expose vendor types in API signatures), backends use static inline storage:

```cpp
struct i2c_api final {
  static inline I2C_HandleTypeDef handle_storage{};
  
  template <typename Config>
  static inline bool write_blocking(...) noexcept {
    HAL_I2C_Master_Transmit(&handle_storage, ...);
  }
};
```

This pattern:
- Eliminates handle passing overhead (zero-cost abstraction)
- Keeps vendor types internal to backend implementation
- Allows each peripheral instance to maintain state without dynamic allocation
- Enables compile-time handle initialization

The cost of this pattern is that handle storage is keyed by `Config`, not by instance number, and it
is not synchronised. Two threads or an ISR and a thread driving the same configuration concurrently
is undefined; see the concurrency contract below.

### Vendor const-correctness shim

ST's HAL takes non-`const` pointers for transmit buffers even though it only reads them. Rather than
scattering `const_cast` through the backend, every such call goes through named helpers:

```cpp
HAL_UART_Transmit(&handle_storage, hal_tx_buffer(payload.data()), size, timeout_for<Config>());
```

`hal_tx_buffer` and `hal_tx_buffer_as_words` are the only places in the STM32 HAL backend that cast
away `const`, which keeps the unsafe operation reviewable.

### Timeouts are configuration, not policy baked into the backend

For blocking transfers, `timeout_for<Config>()` reads `Config::timeout_ms` when provided and
otherwise uses `default_timeout_ms` (1000 ms). `uart::port_config`, `i2c::master_config`, and
`spi::master_config` can each set their own deadline.

### Branch Prediction Hints
Some backend paths use `[[likely]]` and `[[unlikely]]` to provide compiler branch-probability hints:

```cpp
if (HAL_I2C_Master_Transmit(...) == HAL_OK) [[likely]] {
  return true;
}
return false;
```

These hints do not change behavior, and no performance improvement is assumed without measurements for a
specific compiler, target, and workload.

### Typed Capability Structs
Instead of a monolithic capability struct, each peripheral has its own typed capability structure:

```cpp
struct gpio_capability { ... };
struct uart_capability { ... };
struct adc_capability { ... };
```

Benefits:
- Eliminates cross-peripheral field bloat
- Preserves designated initializer support (C++20 aggregate initialization)
- Provides type-safe capability queries
- Enables peripheral-specific constraint encoding

### Consteval Validation
All capability queries and constraint checks use `consteval` functions:

```cpp
static consteval gpio_capability gpio_capability() noexcept {
  return {.supported = true, .alternate_function = true, ...};
}
```

This guarantees:
- Zero runtime overhead (all checks eliminated at compile time)
- Immediate compile-time diagnostics for unsupported configurations
- No code generation for unused peripherals

## Concurrency and ISR Contract

microHAL provides no application locks or RTOS synchronization. Some backends use atomic state
and short interrupt-masked sections to coordinate ownership and completion with an ISR. The contract is:

- **Facades are stateless.** The operation's context restrictions still apply.
- **Backend storage is not.** Handles and transfer state can be keyed by configuration or by
  peripheral identity. A busy check is not a substitute for application serialization.
- **One owner per configuration.** A given peripheral configuration should be driven by exactly one
  thread, or by one thread plus its own completion ISR, never by two threads.
- **Blocking calls are blocking.** `*_blocking` entry points spin inside the vendor SDK for up to
  `Config::timeout_ms`. Do not call them from an ISR.
- **Handlers run in interrupt context.** The `Handler` / `CompletionHandler` non-type template
  parameters are invoked directly from the vendor ISR. They must be `noexcept`, must not block, and
  must not call back into a blocking facade entry point.
- **Serialisation is the application's job.** If two threads must share a peripheral, wrap the
  facade in an application-owned mutex; microHAL deliberately does not pull in an RTOS dependency
  to do it.

## Backend Integration Strategy

- The public headers model zero-overhead call sites.
- Backend API structs under `backends/` are the only layer expected to touch vendor SDK symbols.
- Backend additions should implement the documented contract with direct vendor API or register access calls, and advertise only verified capabilities.
- If RTOS cooperation is needed, keep it in backend or application integration code; do not introduce runtime-owned services into the public HAL layer.

## Contractual Examples

- Files under `examples/` are contractual usage examples for the public microHAL API.
- They are compiled as part of the default build to catch wrapper, config, and naming drift early.
- The C++ examples are not executed under `ctest`; their role is compile coverage for supported
  usage patterns. The two C-API examples (`example_stm32_uart_c_api`,
  `example_stm32_i2c_spi_c_api`) *are* registered as tests, because linking and running them is what
  proves the C shim is callable from C.
- Any change to the public wrapper surface must either keep these examples building or update them
  in the same change.

## Testing Strategy

| Target | Kind | What it proves |
| --- | --- | --- |
| `microhal_compile_time_smoke` | compile + link | The public API instantiates against the STM32 HAL and LL backends, including under real vendor headers on ARM. |
| `microhal_extended_peripherals` | `static_assert` | Capability and concept wiring for the less common peripherals. |
| `microhal_edge_cases` | `static_assert` | Boundary values in configuration validation. |
| `microhal_multi_backend` | `static_assert` | The same application types resolve across every compiled backend. |
| `microhal_backend_selection` | `static_assert` | The whole header surface builds with any single backend enabled, and the registry matches the CMake selection. |
| `microhal_mock_runtime` | **runtime** | Actual call sequences, forwarded arguments, and `status` propagation, using the host recording backend. |
| `example_stm32_*_c_api` | runtime | The C shim links and runs from a C translation unit, and rejects bad arguments. |
| `scripts/check_zero_overhead.sh` | disassembly diff | Normalized disassembly matches for a synthetic UART write through the facade and directly. |
| `microhal_stm32_zero_overhead` | object-code comparison | Selected STM32F407 facade entry points are no larger than equivalent direct calls and have matching relocation kinds and targets. |
| `scripts/validate_stm32_vendor_matrix.sh` | cross-compile | STM32 HAL/LL compile against real ST headers (C0/F4/G4 by default, all families with `full`). The F4 row also runs the code-generation checks. |

The `static_assert` targets are compile-time only: they have a no-op `main()` and cannot observe
behaviour. The mock backend exists to close that gap — see
`include/microhal/backends/mock/traits.hpp`.

Tests and examples are built with `-Werror` (`MICROHAL_WERROR`) and the strict profile
(`MICROHAL_ENABLE_STRICT`: `-fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic`), which is what stops
discarded `[[nodiscard]]` statuses from reappearing in code that is meant to demonstrate correct error
handling. These settings, the missing-MCU warning suppression and the expected backend count used by the
tests are applied to microHAL's own targets only, never to the `INTERFACE` target that downstream projects
consume. Tests that name a backend are defined only when `MICROHAL_BACKENDS` covers it, and both tests and
examples are off by default when microHAL is not the top-level project.
