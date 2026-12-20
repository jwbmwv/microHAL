# Versioning and API stability

microHAL follows [Semantic Versioning 2.0.0](https://semver.org/). This document defines what the
version number promises, which surfaces it covers, and how breaking changes are introduced.

Releases `0.x` carry no compatibility promise. The promise below starts with `1.0.0`.

## Source compatibility, not binary compatibility

microHAL is header-only and every facade is a template. There is no library ABI. A version number
therefore promises **source compatibility** for a consumer that compiles with a supported toolchain
and uses only the stable surface below. It does not promise identical generated code, identical code
size, or identical diagnostic text.

## Surfaces and their tier

### Tier 1 — stable

Breaking one of these requires a new major version.

- **Facade templates and their configuration types** in the `microhal::<peripheral>` namespaces
  (`gpio`, `i2c`, `spi`, `qspi`, `uart`, `rtc`, `flash`, `timers`, `adc`, `dac`, `can`, `usb`,
  `ethernet`, `sd`, `dma`, `pwm`, `watchdog`, `i2s`, `rcc`, `crc`): template parameter lists, member
  function names, signatures, `[[nodiscard]]`, `noexcept`, documented preconditions, and documented
  return values.
- **Error model:** `microhal::status`, `microhal::result<T>`, `microhal::is_ok`, and the documented
  meaning of each status value.
- **Backend selection and capability surface:** the backend tag types (`stm32_hal_tag`,
  `stm32_ll_tag`, `kinetis_espresso_tag`, `zephyr_tag`, `nuttx_tag`, `nordic_nrf_tag`, `mock_tag`),
  `backend_kind`, `vendor_kind`, `peripheral_kind`, `backend_registry`, `select_backend`,
  `validate_backend_selection`, `capability_for`, the `*_capability` types and the public concepts in
  `microhal/core/concepts.hpp`.
- **Binding contract:** the shape of the nested `binding` type each backend documents in
  [backend_sdk_requirements.md](backend_sdk_requirements.md), including the optional I2C
  `recover_i2c_bus<Config>()` hook.
- **Selection macros:** `MICROHAL_BACKENDS_EXPLICIT` and `MICROHAL_ENABLE_<BACKEND>`.
- **Version macros:** the macros in `microhal/version.hpp`.
- **CMake interface:** the `microhal::microhal` target, `find_package(microhal)` and its version
  compatibility (`SameMajorVersion`), and the documented options (`MICROHAL_BACKENDS` and the
  `MICROHAL_ENABLE_*`/`MICROHAL_WERROR` build options).

### Tier 2 — backend interface (may change in a minor release)

- `backend_traits<B>` specialisations and the raw per-peripheral backend API structs reached through
  `*_api_t<B>`. These are the contract between a facade and a backend. In-tree users are the facades;
  out-of-tree backends (`backend_kind::custom`) depend on them directly.
- Changes are listed under **Backend interface** in the [CHANGELOG](../CHANGELOG.md). Out-of-tree
  backends should pin a minor version.

### Tier 3 — not covered

- Anything in a `detail` namespace, in `microhal::backends::*`, or named `*_impl`.
- Header layout below `include/microhal/backends/`; include the facade headers.
- `static_assert` and `#warning` message text, generated code and code size.
- `examples/`, `tests/`, `scripts/`, CI workflows and the repository layout.
- The C shims in `examples/` (they are not an installed C library).

## What each kind of change means

| Change | Version bump |
| --- | --- |
| Bug fix with no change to documented behaviour | PATCH |
| Documentation, tests, CI, examples | PATCH |
| New peripheral operation, new overload, new defaulted trailing template parameter | MINOR |
| New backend or new capability on an existing backend | MINOR |
| New `status` enumerator | MINOR (see below) |
| New `[[deprecated]]` marking | MINOR |
| Correction of a capability claim that was never backed by a working code path | PATCH or MINOR, recorded under **Fixed** |
| Removing or changing a Tier 1 name, signature, default, or documented behaviour | MAJOR |
| Removing a capability a backend implemented and validated | MAJOR |
| Raising the minimum language standard above C++20 or the minimum CMake above 3.24 | MAJOR |
| Changing a Tier 2 interface | MINOR, recorded under **Backend interface** |

`status` may gain enumerators in a minor release. Code that switches over `status` must keep a
default branch. The `microhal_status_t` enum in the C-shim examples is kept in lockstep with
`status`, but it is example code.

The language minimum is C++20. Optional use of newer standard features is allowed only when it does
not change the C++20 API or runtime behaviour.

## Deprecation

1. A feature is deprecated with `[[deprecated("reason and replacement")]]` where the language allows
   it, and always with a `@deprecated` Doxygen tag, in a minor release.
2. The deprecation is listed in the CHANGELOG with the replacement and the planned removal version.
3. A deprecated feature keeps working, with unchanged behaviour, for the rest of the major series
   and is removed no earlier than the next major version.

Current deprecations:

| Feature | Replacement | Removal |
| --- | --- | --- |
| `backend_dispatch_table<B>` | the per-peripheral `*_api_t<B>` aliases | 2.0 |

## Legacy and provisional features

These are part of the stable surface, with the limits stated here.

**Legacy — supported through 1.x, no new capability.**

- Numeric locators in configurations (`instance_index`, `port_index`, `pin_index`, `timer_index`,
  `channel`). New backend features and new boards are reached through a nested `binding`. Numeric
  locators are not removed before 2.0. STM32 CAN, timer and PWM initialization specifically
  requires `binding::base_address`; CAN additionally requires `binding::clock_hz`, and PWM requires
  `binding::timer_clock_hz`.
- `pwm_config`, `can_config`, `timer_config` and `watchdog_config` accept an optional trailing
  binding type. Existing template argument lists remain valid.
- The `automatic` serial transfer mode and the legacy `automatic` I2S adapter. Prefer an explicit
  `polled`, `interrupt` or `dma` mode.
- Bool-returning raw backend entry points. The facades convert them to `status`
  (`false` becomes `status::error`); a backend that returns `status` is passed through unchanged.
  Raw entry points that a backend does not implement return `status::unsupported`.
- `crc::accelerator::get_random()` and `rtc::controller::now()` are value-only conveniences that cannot
  report a backend failure. They keep their behaviour. Prefer `crc::accelerator::read_random()` and
  `rtc::controller::read()`, which return `result<T>`.

**Provisional — excluded from the compatibility promise until a backend implements them.**

- UART autobaud (`autobaud_config`, `autobaud_helper`, `arm_autobaud`, `apply_autobaud`). No backend
  currently advertises it, so `autobaud_helper` cannot be instantiated and the hooks return
  `status::unsupported`.
- The `EnableDma` and `EnableInterrupts` parameters of `flash::flash_config`. Flash operations are
  blocking on every backend, so `EnableDma = true` is rejected at compile time. The parameters are
  reserved.

## Capability claims

`backend_traits<B>::*_capability()` is a contract. A backend sets `supported`, `blocking`,
`non_blocking`, `isr`, `dma` or a peripheral-specific flag only when a working code path exists for
it. An operation that a backend does not implement returns `status::unsupported`, not
`status::error`.

`scripts/check_capability_claim_policy.sh` runs in CTest and enforces part of this. For each
peripheral whose backend capability says `supported = true`, it scans the backend's API struct for
placeholder markers (`return false;` followed by a comment, `TODO`, `placeholder`, and similar). It
is a heuristic: it does not detect a stub that returns `false` without a marker or verify every
capability flag. Targeted `static_assert`s in the test suite pin the known capability contracts;
reviewers must still check new flags and implementations. The script fails when it inspects nothing,
so a header refactor cannot silently turn it into a no-op.

A capability claim describes a compiled code path. It is not evidence that the path was exercised on
hardware. The README states the validation status of each backend.

## Supported toolchains

CI builds and tests the host configuration with GCC 13 and Clang 18 at C++20 and C++23, and Clang 18
at C++26. The freestanding job compiles with `arm-none-eabi-g++ -std=c++20 -ffreestanding
-fno-exceptions -fno-rtti`. GCC 11+ and Clang 14+ are stated as the minimum, but older versions than
those above are not exercised in CI.

## Versioning in the build

- The `VERSION` file is the single source of the version number.
- CMake exposes it as `microhal_VERSION`, and `find_package(microhal 1.0)` accepts any `1.x` that is
  at least `1.0` (`SameMajorVersion`).
- `microhal/version.hpp` exposes `MICROHAL_VERSION_MAJOR`, `MICROHAL_VERSION_MINOR`,
  `MICROHAL_VERSION_PATCH` and `MICROHAL_VERSION_STRING` for code that must branch on the version.
- Releases are tagged `vMAJOR.MINOR.PATCH`. The tag must match `VERSION` and have a matching
  CHANGELOG section; the release workflow enforces both.
