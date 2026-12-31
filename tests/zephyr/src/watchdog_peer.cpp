// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

#include "watchdog_fixture.hpp"

#if defined(CONFIG_WATCHDOG) && defined(DEVICE_API)
microhal::status refresh_from_peer() noexcept
{
    return test_watchdog<iwdg_like_binding>::refresh();
}
#endif
