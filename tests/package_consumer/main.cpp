// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file main.cpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#include "microhal/core/backend_selector.hpp"
#include "microhal/dma/dma.hpp"
#include "microhal/sd/sd.hpp"
#include "microhal/version.hpp"

#include <cstddef>

// The installed or sourced header must describe the same release as the VERSION file the build was configured from.
#if defined(MICROHAL_TEST_EXPECTED_VERSION_NUMBER)
static_assert(MICROHAL_VERSION_NUMBER == MICROHAL_TEST_EXPECTED_VERSION_NUMBER,
              "microhal/version.hpp does not match the VERSION file");
#endif

static_assert(__cplusplus >= 202002L, "microHAL must propagate a C++20 minimum to consumers");
#if defined(MICROHAL_TEST_CXX_STANDARD) && MICROHAL_TEST_CXX_STANDARD == 23
static_assert(__cplusplus > 202002L, "microHAL must preserve the consumer's C++23 selection");
#elif defined(MICROHAL_TEST_CXX_STANDARD) && MICROHAL_TEST_CXX_STANDARD == 26
static_assert(__cplusplus > 202302L, "microHAL must preserve the consumer's C++26 selection");
#endif

namespace
{
// Derive the backend count from the selection the consumer actually sees.
constexpr std::size_t enabled_backend_count =
    static_cast<std::size_t>(MICROHAL_ENABLE_STM32_HAL) + static_cast<std::size_t>(MICROHAL_ENABLE_STM32_LL) +
    static_cast<std::size_t>(MICROHAL_ENABLE_KINETIS_ESPRESSO) + static_cast<std::size_t>(MICROHAL_ENABLE_ZEPHYR) +
    static_cast<std::size_t>(MICROHAL_ENABLE_NUTTX) + static_cast<std::size_t>(MICROHAL_ENABLE_NORDIC_NRFX) +
    static_cast<std::size_t>(MICROHAL_ENABLE_MOCK);
}  // namespace

// The selection can additionally be pinned from the build system to catch a selection that was silently ignored.
#if defined(MICROHAL_TEST_EXPECTED_BACKEND_COUNT)
static_assert(enabled_backend_count == MICROHAL_TEST_EXPECTED_BACKEND_COUNT,
              "the consumer sees a different backend selection than the one that was requested");
#endif

int main()
{
    return (microhal::backend_registry.size() == enabled_backend_count) ? 0 : 1;
}