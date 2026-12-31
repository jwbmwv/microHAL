// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Exercise the real GRTC engine, including a 52-bit SYSCOUNTER wrap.
#include <microutil/timing.hpp>
#include "microhal/backends/nordic/nrfx/calendar.hpp"
#include "microhal/core/rtc_types.hpp"
#include "microhal/core/status.hpp"
#include <array>
#include <cassert>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <iterator>

// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_NORDIC_HAS_RTC 0
#define MICROHAL_NORDIC_HAS_GRTC 1
#define NRFY_GRTC_HAS_EXTENDED 1
// NOLINTEND(cppcoreguidelines-macro-usage)
inline constexpr auto NRF_GRTC_SYSCOUNTER_CCH_MASK = 0xFFFFFU;
struct nrfx_grtc_channel_t
{
    void (*handler)(std::int32_t, std::uint64_t, void*){};
    void*        p_context{};
    std::uint8_t channel{};
};
static constexpr std::uint64_t mask{(1ULL << 52U) - 1U};
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
static std::uint64_t                      counter{mask - 499999U};
static bool                               initialized{}, active{};
static std::uint8_t                       allocated{};
static std::array<std::uint64_t, 2>       compare{};
static std::array<nrfx_grtc_channel_t, 2> callbacks{};
static std::array<bool, 2>                enabled{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
// The fake must provide the CMSIS intrinsic
// name.
// NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)
static std::uint32_t __get_PRIMASK()
{
    return 0U;
}
// NOLINTBEGIN(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) The fake must provide the CMSIS intrinsic name.
static void __disable_irq() {}
static void __set_PRIMASK(std::uint32_t /*unused*/) {}
// NOLINTEND(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)
static bool nrfx_grtc_init_check()
{
    return initialized;
}
static int nrfx_grtc_init(std::uint8_t /*unused*/)
{
    initialized = true;
    return 0;
}
static int nrfx_grtc_syscounter_start(bool /*unused*/, std::uint8_t* /*unused*/)
{
    return -EALREADY;
}
static void nrfx_grtc_active_request_set(bool value)
{
    active = value;
}
static bool nrfx_grtc_ready_check()
{
    return true;
}
static std::uint64_t nrfx_grtc_syscounter_get()
{
    return counter;
}
static int nrfx_grtc_channel_alloc(std::uint8_t* output)
{
    if (allocated == 2U)
    {
        return -ENOMEM;
    }
    *output = allocated++;
    return 0;
}
static int nrfx_grtc_channel_free(std::uint8_t /*unused*/)
{
    return 0;
}
static int nrfx_grtc_syscounter_cc_absolute_set(nrfx_grtc_channel_t* channel, std::uint64_t when, bool irq)
{
    assert(when <= mask);
    compare.at(channel->channel)   = when;
    callbacks.at(channel->channel) = *channel;
    enabled.at(channel->channel)   = irq;
    return 0;
}
static int nrfx_grtc_syscounter_cc_disable(std::uint8_t channel)
{
    enabled.at(channel) = false;
    return 0;
}
static void nrfx_grtc_irq_handler() {}
namespace microhal::backends::nordic::nrfx
{
namespace detail
{
constexpr status driver_result(int value)
{
    return value == 0 ? status::ok : status::error;
}
template<auto Handler>
void notify(status value)
{
    Handler(value);
}
}  // namespace detail
#include "microhal/backends/nordic/nrfx/rtc_engine.inc"
}  // namespace microhal::backends::nordic::nrfx
namespace nordic = microhal::backends::nordic::nrfx;
struct config
{
};
// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
static int  notifications{};
static void handler(microhal::status value) noexcept
{
    assert(value == microhal::status::ok);
    ++notifications;
}
int main()
{
    using microhal::status;
    using api = nordic::rtc_api;
    assert(api::initialize<config>() == status::ok && active && allocated == 2U);
    assert(api::set_time<config>(23U, 59U, 59U) == status::ok);
    counter         = (counter + 1000000U) & mask;
    const auto time = api::get_date_time<config>();
    assert(time && time.value().hour == 0U && time.value().second == 0U);
    assert(api::read_subsecond_us<config>().value() == 0U);
    assert((api::enable_periodic_irq<config, handler>(10U) == status::ok));
    assert(compare[1] == counter + 100000U);
    counter = compare[1];
    callbacks[1].handler(1, counter, callbacks[1].p_context);
    assert(notifications == 1 && compare[1] == counter + 100000U);
    assert(api::disable_periodic_irq<config>() == status::ok && !enabled[1]);
    assert(api::set_date_time<config>({2024U, 2U, 29U, 23U, 59U, 59U}) == status::ok);
    counter += 1000000U;
    const auto tomorrow = api::get_date_time<config>().value();
    assert(tomorrow.year == 2024U && tomorrow.month == 3U && tomorrow.day == 1U);
    assert((api::enable_alarm<config, handler>(microhal::rtc::date_time{.hour = 0U, .minute = 0U, .second = 1U}) ==
            status::ok));
    counter = compare[0];
    callbacks[0].handler(0, counter, callbacks[0].p_context);
    assert(notifications == 2 && !enabled[0]);
}
