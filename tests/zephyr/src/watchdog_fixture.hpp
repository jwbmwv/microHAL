// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

#pragma once

#ifndef MICROHAL_TESTS_ZEPHYR_SRC_WATCHDOG_FIXTURE_HPP
#define MICROHAL_TESTS_ZEPHYR_SRC_WATCHDOG_FIXTURE_HPP

#include <zephyr/device.h>

#if defined(CONFIG_WATCHDOG) && defined(DEVICE_API)
#include <zephyr/drivers/watchdog.h>

#include "microhal/watchdog/watchdog.hpp"

struct iwdg_like_binding final
{
    static const struct device* const device;
    static constexpr std::uint8_t     setup_options{WDT_OPT_PAUSE_HALTED_BY_DBG};
};

template<typename Binding>
using test_watchdog = microhal::watchdog::timer<microhal::zephyr_tag,
                                                microhal::watchdog::watchdog_config<0U, 1'000U, true, false, Binding>>;

microhal::status refresh_from_peer() noexcept;
#endif

#endif  // MICROHAL_TESTS_ZEPHYR_SRC_WATCHDOG_FIXTURE_HPP
