// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Exercises the STM32 LL read_random() TRNG path against a register-level RNG fake: a word after DRDY, clock and seed
// errors that fail closed, a bounded wait when the RNG never becomes ready, and a disabled RNG.
#include <cassert>
#include <cstdint>

struct RNG_TypeDef
{
    volatile std::uint32_t CR, SR, DR;
};
// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
inline RNG_TypeDef rng_registers{};
#define RNG (&rng_registers)
inline constexpr auto RNG_SR_DRDY = (1UL << 0U);
inline constexpr auto RNG_SR_CECS = (1UL << 1U);
inline constexpr auto RNG_SR_SECS = (1UL << 2U);

namespace fake
{
// DRDY polls that report "not ready" before the data register fills; a negative value never fills it.
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
inline int           polls_until_ready{};
inline int           drdy_polls{};
inline std::uint32_t error_on_read{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
}  // namespace fake

inline std::uint32_t LL_RNG_IsActiveFlag_DRDY(const RNG_TypeDef* rng)
{
    ++fake::drdy_polls;
    if (fake::polls_until_ready == 0)
    {
        rng_registers.SR = rng_registers.SR | RNG_SR_DRDY;
    }
    else if (fake::polls_until_ready > 0)
    {
        --fake::polls_until_ready;
    }
    return ((rng->SR & RNG_SR_DRDY) != 0U) ? 1U : 0U;
}
inline std::uint32_t LL_RNG_IsActiveFlag_CECS(const RNG_TypeDef* rng)
{
    return ((rng->SR & RNG_SR_CECS) != 0U) ? 1U : 0U;
}
inline std::uint32_t LL_RNG_IsActiveFlag_SECS(const RNG_TypeDef* rng)
{
    return ((rng->SR & RNG_SR_SECS) != 0U) ? 1U : 0U;
}
inline std::uint32_t LL_RNG_ReadRandData32(RNG_TypeDef* rng)
{
    rng->SR = rng->SR & ~RNG_SR_DRDY;
    rng->SR = rng->SR | fake::error_on_read;
    return rng->DR;
}

#include "microhal/backends/stm32/ll/traits.hpp"

namespace
{
using microhal::status;
using rng = microhal::backends::stm32::ll::crc_api;

struct rng_on final
{
    static constexpr bool enable_rng{true};
};
struct rng_off final
{
    static constexpr bool enable_rng{false};
};

void reset(const int polls_until_ready)
{
    rng_registers           = RNG_TypeDef{};
    rng_registers.DR        = 0xC0FF'EE11U;
    fake::polls_until_ready = polls_until_ready;
    fake::drdy_polls        = 0;
    fake::error_on_read     = 0U;
}
}  // namespace

int main()
{
    reset(3);
    const auto word = rng::read_random<rng_on>();
    assert(word.has_value() && word.value() == 0xC0FF'EE11U);
    assert(fake::drdy_polls == 4);

    reset(0);
    rng_registers.SR = RNG_SR_CECS;
    assert(rng::read_random<rng_on>().error() == status::io_error);
    assert(fake::drdy_polls == 0);

    reset(0);
    rng_registers.SR = RNG_SR_SECS;
    assert(rng::read_random<rng_on>().error() == status::io_error);

    reset(0);
    fake::error_on_read = RNG_SR_SECS;
    assert(rng::read_random<rng_on>().error() == status::io_error);

    reset(0);
    fake::error_on_read = RNG_SR_CECS;
    assert(rng::read_random<rng_on>().error() == status::io_error);

    reset(-1);
    assert(rng::read_random<rng_on>().error() == status::timeout);
    assert(fake::drdy_polls == static_cast<int>(rng::rng_ready_poll_limit));

    reset(0);
    assert(rng::read_random<rng_off>().error() == status::unsupported);
    assert(fake::drdy_polls == 0);
    return 0;
}
