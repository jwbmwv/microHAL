# microHAL

A header-only, zero-overhead hardware abstraction layer for microcontrollers, requiring C++20 or newer.

microHAL provides typed peripheral facades for STM32Cube HAL, STM32Cube LL, NXP MCUXpresso,
Zephyr, and NuttX — without virtual dispatch, dynamic allocation, exceptions, RTTI, or runtime
backend indirection. Backend selection and capability checking happen in the type system. CI
compares selected facade calls with direct calls. This does not mean every backend or transfer
mode has the same code size, RAM cost, or execution time.

```cpp
#include <array>

#include "microhal/uart/uart.hpp"

using backend = microhal::mock_tag;
using console = microhal::uart::port_config<2U, 115'200U>;

if (microhal::is_ok(microhal::uart::port<backend, console>::initialize()))
{
  const std::array<std::uint8_t, 5U> greeting{'h', 'e', 'l', 'l', 'o'};
  (void)microhal::uart::port<backend, console>::write_blocking(greeting);
}
```

This example uses the host recording backend. A hardware build selects its backend tag and supplies
the board-specific configuration or binding required by that backend; changing the tag alone is not
sufficient for every target (for example, Zephyr requires a device binding).

## Why

Vendor HALs are C, untyped, and mutually incompatible. The usual C++ wrapper introduces virtual
functions and a runtime driver registry, which costs flash, RAM, and determinism on a Cortex-M0+.

microHAL takes the opposite approach: **configuration is a type**, backends are selected by tag, and
every capability check is `consteval`. Asking a backend for a peripheral it does not have is a
compile error with a readable message, not a runtime `nullptr`.

## Design at a glance

| Property | How |
| --- | --- |
| No runtime dispatch | Backend chosen by tag type; `uart_api_t<Backend>` resolves at compile time |
| No allocation | Facades are stateless; backends use `static inline` handle storage |
| No exceptions | Every fallible call returns `microhal::status`; value-returning calls return `microhal::result<T>` |
| Unsupported = build error | `consteval` capability accessors + concepts reject bad combinations during substitution |
| Pay for what you use | Per-peripheral alias templates instantiate lazily; unused peripherals emit no code |

See [docs/architecture.md](docs/architecture.md) for the full model, including diagrams of the
layering, the tag-dispatch path, and status propagation.

## Supported backends

| Tag | Target |
| --- | --- |
| `microhal::stm32_hal_tag` | STM32Cube HAL |
| `microhal::stm32_ll_tag` | STM32Cube LL |
| `microhal::kinetis_espresso_tag` | NXP Kinetis / i.MX RT MCUXpresso |
| `microhal::nordic_nrf_tag` | Nordic bare-metal nrfx |
| `microhal::zephyr_tag` | Zephyr device driver model |
| `microhal::nuttx_tag` | NuttX driver model |
| `microhal::mock_tag` | Host recording backend for unit tests |

Twenty peripherals are modelled: GPIO, I2C, SPI, QSPI, UART, RTC, Flash, Timer, ADC, DAC, CAN, USB,
Ethernet, SD/MMC, DMA, PWM, Watchdog, I2S, RCC, and CRC. Coverage varies by backend — see
[docs/capability_matrix.md](docs/capability_matrix.md).

## Requirements

- A compiler supporting at least C++20, including concepts and `consteval` (GCC 11+, Clang 14+, `arm-none-eabi-g++` 11+)
- CMake 3.24+
- [microUtil](https://github.com/jwbmwv/microUtil) core with the `include/microutil/` header layout
- The vendor SDK for whichever backend you target (not vendored here)

Backend-specific SDK/environment requirements are documented in
[docs/backend_sdk_requirements.md](docs/backend_sdk_requirements.md).

## Using it

microHAL is header-only and exports an INTERFACE target. It requires
`micro::core` from microUtil. For an installed microUtil package, add its
installation prefix to `CMAKE_PREFIX_PATH`. Both microHAL and its installed
package look for microUtil 1.0.0 or a compatible version when the parent
project has not already defined `micro::core`. ETL and mdspan are optional.

For a source checkout of microUtil next to microHAL, install just the core
headers and CMake package with these commands from the microHAL root.

```sh
cmake -S ../microUtil -B build/microutil -DMICROUTIL_BUILD_TESTS=OFF \
  -DMICROUTIL_WITH_ETL=OFF -DMICROUTIL_WITH_MDSPAN=OFF
cmake --install build/microutil --prefix "$PWD/build/deps"
export CMAKE_PREFIX_PATH="$PWD/build/deps${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
export MICROUTIL_INCLUDE_DIR="$PWD/build/deps/include"
```

For direct compiler invocations, add both libraries' `include/` directories
to the search path. The zero-overhead script reads `MICROUTIL_INCLUDE_DIR`.

C++20 is the minimum, not a fixed language mode. The exported target requests `cxx_std_20`;
both `find_package` and `add_subdirectory` preserve a consuming target's newer standard.
For microHAL's own builds, CMake defaults to C++20 unless `CMAKE_CXX_STANDARD` is already set:

```sh
cmake -S . -B build/cxx23 -DCMAKE_CXX_STANDARD=23
```

Host CI tests C++20 and C++23 with GCC and Clang, plus Clang's experimental C++26 mode.
Newer modes still depend on the selected compiler, standard library, and vendor SDK.
Newer features are used only when they materially improve microHAL without changing the
public API or runtime behavior. When `__cpp_static_assert >= 202306L`, I2C/SPI clock validation
reports the requested frequency and backend limit; older compilers retain fixed-string diagnostics.

```cmake
find_package(microhal REQUIRED)
target_link_libraries(my_firmware PRIVATE microhal::microhal)
```

Or vendor it directly:

```cmake
set(MICROUTIL_WITH_ETL OFF CACHE BOOL "")
set(MICROUTIL_WITH_MDSPAN OFF CACHE BOOL "")
add_subdirectory(third_party/microUtil)
add_subdirectory(third_party/microHAL)
target_link_libraries(my_firmware PRIVATE microhal::microhal)
```

The exported target propagates the include path, `micro::core`, the C++20 minimum and any backend selection.
It never injects warning flags, `-fno-exceptions`/`-fno-rtti`, or test-only definitions into your
build. When microHAL is not the top-level project (`add_subdirectory`, `FetchContent`), its tests
and examples are skipped by default; opt in with `-DMICROHAL_BUILD_TESTS=ON` and
`-DMICROHAL_BUILD_EXAMPLES=ON`.

### Selecting backends

By default every backend is compiled in, which is convenient for host builds and capability queries
across backends. Production firmware normally wants exactly one. This shortens compile times and,
more importantly, keeps a foreign vendor SDK out of your translation unit. How you select depends on
how you consume microHAL:

| Consumption | How to select |
| --- | --- |
| `add_subdirectory` / `FetchContent` | `set(MICROHAL_BACKENDS "STM32_HAL" CACHE STRING "" FORCE)` before adding microHAL |
| `find_package` | Either install microHAL with the selection baked into the exported target, or select per target (below) |

`MICROHAL_BACKENDS` is a configure-time option of the microHAL build itself, so setting it in a
`find_package` consumer has no effect. For a `find_package` consumer, pick one of:

```sh
# Bake the selection into the installed target (every consumer of this install sees it).
cmake -S microHAL -B build -DMICROHAL_BACKENDS=STM32_HAL
cmake --install build --prefix /opt/microhal
```

```cmake
# Or select per target; this works with any install, including the default all-backends one.
target_compile_definitions(my_firmware PRIVATE
  MICROHAL_BACKENDS_EXPLICIT=1
  MICROHAL_ENABLE_STM32_HAL=1)
```

Several backends can be listed (`-DMICROHAL_BACKENDS="STM32_HAL;MOCK"`, or one
`MICROHAL_ENABLE_<BACKEND>=1` per backend). Once `MICROHAL_BACKENDS_EXPLICIT` is set, any backend you do
not enable is off. Vendor-validation builds scope the selection automatically.

The equivalent preprocessor form:

```cpp
#define MICROHAL_BACKENDS_EXPLICIT 1
#define MICROHAL_ENABLE_STM32_HAL 1
```

With a partial selection, microHAL's own tests and examples that name a backend you did not select are
not defined, so `cmake --build build && ctest --test-dir build` works for any selection.

### STM32 interrupts and DMA

STM32 UART supports independent TX/RX, receive-to-IDLE, and circular DMA reception.
SPI and I2C provide master and fixed-length slave transfers. ADC supports one-shot
IRQ acquisition, finite and circular DMA scans, external triggers, and stop/status
operations. Explicit LL UART/SPI/I2C engines and the shared STM32 ADC engine use
native registers rather than HAL transfer callbacks.

These features require board-owned clocks, pinmux, IRQ routing, DMA resources,
and appropriate buffer/cache management. See the
[STM32 integration contract](docs/backend_sdk_requirements.md#stm32-integration)
for APIs, bindings, callback lifetimes, and validation limits.

## Error handling

There are no exceptions, so results are values:

```cpp
using adc = microhal::adc::converter<backend, sensor_cfg>;

const microhal::result<std::uint16_t> reading = adc::read_blocking(3U);
if (!reading)
{
  log(microhal::to_string(reading.error())); // "timeout", "io_error", ...
  return;
}
use(reading.value());
```

Facade entry points are `[[nodiscard]]`, so a discarded failure is a warning during normal builds
and an error under the vendor-validation build, which compiles with `-Werror`.

## Testing your own drivers

The `mock_tag` backend records every call and can inject failures, so driver logic is testable on a
build machine with no hardware and no emulator:

```cpp
using backend = microhal::mock_tag;
using recorder = microhal::backends::mock::recorder;

recorder::reset();
recorder::fail_after_calls(1U); // first call succeeds, the rest fail

assert(microhal::uart::port<backend, console>::initialize() == microhal::status::ok);
assert(microhal::uart::port<backend, console>::write_blocking(tx) == microhal::status::error);
assert(recorder::log()[1].length == tx.size());
```

`tests/mock_runtime_test.cpp` uses this to verify call sequencing, forwarded arguments, and error
propagation across the facades.

## Building and testing

With CMake 3.25+ and Ninja, use the same contributor commands as micrOSAL and
microLA:

```bash
cmake --preset host-debug
cmake --build --preset host-debug --parallel 2
ctest --preset host-debug
```

Use `host-release` for an optimized build. These presets enable hosted tests
and examples in `build/<preset>`. Existing vendor-specific presets and the
manual `cmake -S . -B build` flow remain available. See
[CONTRIBUTING.md](CONTRIBUTING.md) for formatting, static analysis, and the
[documentation index](docs/README.md) for all guides.

To cross-compile against real ST headers for STM32C0, STM32F4, and STM32G4:

```bash
./scripts/clone_vendor_support.sh          # fetches ST HAL/CMSIS mirrors into vendor-support/
./scripts/validate_stm32_vendor_matrix.sh  # builds each family with arm-none-eabi-g++
```

microHAL's own tests and examples build with `-fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic`
(`MICROHAL_ENABLE_STRICT`) and `-Werror` (`MICROHAL_WERROR`), both on by default. These apply only to
microHAL's own targets; the `INTERFACE` target you link against never forces them on your project.

The clock diagnostic fixture builds as `microhal_clock_i2c` and `microhal_clock_spi`, giving
clang-tidy valid compilation-database entries for both configurations. The
`microhal_clock_diagnostics` test separately checks invalid clocks and their compiler messages.

### Checking facade overhead

`scripts/check_zero_overhead.sh` compares normalized disassembly for a synthetic UART write
through the facade and directly through the backend on the host and three Cortex-M targets.

```bash
./scripts/check_zero_overhead.sh
./scripts/check_zero_overhead.sh arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -Os
./scripts/check_zero_overhead.sh arm-none-eabi-g++ -mcpu=cortex-m4 -mthumb
./scripts/check_zero_overhead.sh arm-none-eabi-g++ -mcpu=cortex-m7 -mthumb -O3
```

The STM32F4 vendor job also checks nine pairs of calls against real STM32F407 headers at `-O2`.
After fetching the vendor headers, run `bash scripts/validate_stm32_vendor_matrix.sh STM32F4`.
The probes cover GPIO, automatic and polled UART, SPI, I2C, 16- and 32-bit PWM, ADC, and timer
counter reads. Each facade entry point must be no larger than its direct counterpart and reference
the same operations. Polled UART and ADC use their backend engines as the baseline, so ownership,
timeouts and error handling are not counted as facade overhead. These are unlinked code-size
checks, not cycle measurements or hardware tests.

### What CI checks

| Job | What it proves |
| --- | --- |
| Host build and test | GCC and Clang build cleanly and all `ctest` targets pass |
| Single-backend build | Each backend compiles on its own, with nothing else included first |
| Freestanding compile | The header surface needs no hosted C++ runtime |
| Zero-overhead | Matching normalized UART disassembly on four target configurations |
| clang-format / clang-tidy | Style and static analysis |
| STM32 vendor validation | HAL/LL compilation against real ST headers across 21 families and F407 code-generation checks |
| Zephyr tests | The Zephyr backend's GPIO and UART paths run on `native_sim`; the board variants only build |

## Repository layout

| Path | Contents |
| --- | --- |
| `include/microhal/core/` | Tags, enums, capability structs, concepts, `status`/`result`, backend selection |
| `include/microhal/backends/` | One header per backend; the only code that names vendor symbols |
| `include/microhal/<peripheral>/` | Public facades and configuration types |
| `examples/` | Contractual usage examples, compiled by the default build |
| `tests/` | Compile-time and runtime test suites |
| `docs/` | Architecture, capability matrix, backend integration and validation, Zephyr module |
| `scripts/` | Vendor mirror fetch, cross-compile validation, zero-overhead check |
| `.github/workflows/` | CI: host build, single-backend matrix, freestanding, overhead, lint |

## Documentation

Start at the [documentation index](docs/README.md). To generate the API reference
with Doxygen and Graphviz, run `bash scripts/generate_docs.sh` and open
`docs/doxygen/html/index.html`. Generated output is local-only and not committed.

- [Architecture](docs/architecture.md) — layering, tag dispatch, error model, concurrency contract
- [API stability and versioning](docs/api_stability.md) — SemVer policy, stable surface, deprecation rules
- [Capability matrix](docs/capability_matrix.md) — what each backend actually implements
- [Adding a vendor backend](docs/vendor_backend.md) — backend tags, traits and capability requirements
- [Vendor validation](docs/vendor_validation.md) — building against real SDK headers
- [Backend SDK requirements](docs/backend_sdk_requirements.md) — per-backend SDK, include, and binding contract
- [Zephyr module](docs/zephyr_module.md) — using microHAL inside a Zephyr workspace
- [Small app guide](docs/small_app_guide.md) — practical step-by-step API usage to build a tiny app
- [Diagrams](docs/diagrams/README.md) — PlantUML sources and generated architecture/integration visuals
- [API coverage scorecard](docs/api_coverage_scorecard.md) — per-peripheral facade richness, capability depth, and backend breadth snapshot

## Hardware validation status

**No backend has been validated on physical hardware by this repository's CI or release process.** The
table states what each backend has actually been checked against. "Compiled" means the code builds against
real vendor headers; it does not mean it was linked, flashed or run.

| Backend | Strongest evidence today | Not covered |
| --- | --- | --- |
| Mock | Host runtime tests (`ctest`) that check call forwarding and error propagation | Not a hardware backend |
| Zephyr | Runtime test on Zephyr `native_sim` (GPIO emulator, PTY UART), run by the [Zephyr tests workflow](.github/workflows/zephyr-tests.yml) and locally on NCS v3.4.1 (Zephyr 4.4.2). Board builds of the same test for `stm32f4_disco`, `frdm_k64f` and `nrf52840dk` | Not run on any board; I2C, SPI, CAN, flash, DMA, PWM, watchdog and I2S are not runtime-verified |
| STM32 HAL / LL | Compile-time smoke and instantiation against real ST HAL/CMSIS headers for STM32C0, F4 and G4; the STM32F4 row also compiles the contractual examples (`contractual-examples-ci`) | Nothing is linked or run. The examples are compiled as object libraries, so they are not proven to link or run on a board |
| Kinetis / i.MX RT | Host fixtures against fake MCUXpresso SDK headers (`tests/kinetis`) | Never compiled against a real MCUXpresso SDK in CI; not run |
| Nordic nrfx | Compiled against the nrf-bm nrfx headers for nRF52840 | Not linked or run; other SoC families are SDK-gated and unvalidated |
| NuttX | Compiled against NuttX headers, only when the `MICROHAL_NUTTX_INCLUDE_DIRS` repository variable is set | Not run; skipped by default |

The Zephyr test is written to run unchanged on a board
(`west twister -T tests/zephyr -p <board> --device-testing`; see [Zephyr module](docs/zephyr_module.md)).
There is no bare-metal board smoke test for the STM32, Kinetis or nrfx backends yet. Treat peripheral
behaviour — timing, DMA, interrupts, low-power states — as unverified until you have exercised it on your
own part, and report results so this table can be updated.

## Status and limitations

Worth knowing before you adopt it:

- **Backend coverage is uneven.** STM32Cube HAL is the most complete backend. Kinetis uses
  SDK-discovery-based compilation across Kinetis/i.MX RT families, but runtime coverage
  depends on which MCUXpresso peripheral modules are available for your selected part. Nordic nrfx
  coverage is also hardware/SDK-gated across nRF52840, nRF5340-app, nRF54L15-app and
  nRF54H20-app. See the [Nordic integration contract](docs/backend_sdk_requirements.md#nordic-board-integration)
  for serial/slave, streaming, storage, clock and security-domain resources.
- **Backend API signatures are not yet uniform.** Because facades instantiate lazily, a signature
  mismatch in a backend only surfaces when that specific peripheral is instantiated for that
  backend. The multi-backend test does not cover every peripheral on every backend.
- **No concurrency support.** Backend handle storage is `static inline` and unsynchronised; see the
  concurrency contract in the architecture document.
- **The C API is example-level.** `examples/*_c_shim.*` show the pattern — including a
  `microhal_status_t` enum kept in lockstep with `microhal::status` by `static_assert` — but they
  are not an installed, supported C library.

## License

First-party code is licensed exclusively under the [Apache License 2.0](LICENSE).
See [NOTICE](NOTICE) for attribution and [AI_DISCLOSURE.md](AI_DISCLOSURE.md)
for information about AI-assisted development.
