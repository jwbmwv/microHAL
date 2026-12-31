// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief Register-level STM32 timer capture/compare engine shared by the HAL and LL backends.
 * @details Include after the CMSIS device header. The engine programs CCMRx, CCER, DIER, SR and CCRx directly rather
 *          than through `HAL_TIM_IC_Start_IT()`/`HAL_TIM_OC_Start_IT()`, which would also start the counter or drive
 *          an output pin. Compare claims are shared by timer base address. The vector that calls
 *          `handle_interrupt<Config>()` must name the configuration that owns the callbacks.
 */
#pragma once

#ifndef MICROHAL_BACKENDS_STM32_TIMER_CC_ENGINE_HPP
#define MICROHAL_BACKENDS_STM32_TIMER_CC_ENGINE_HPP

#include "microhal/core/status.hpp"
#include "microhal/core/traits.hpp"
#include <array>
#include <atomic>
#include <cstdint>

namespace microhal::backends::stm32::timer_cc
{

/// @brief Masks interrupts so read-modify-write updates of shared timer registers and channel state are atomic.
struct irq_guard
{
#if defined(__arm__) || defined(__thumb__)
    std::uint32_t mask;
    /// @brief Saves PRIMASK and disables interrupts.
    irq_guard() noexcept { asm volatile("mrs %0, primask\ncpsid i" : "=r"(mask)::"memory"); }
    /// @brief Restores the saved PRIMASK.
    ~irq_guard() { asm volatile("msr primask, %0" ::"r"(mask) : "memory"); }
#else
    /// @brief Creates a no-op guard on hosted builds.
    irq_guard() noexcept = default;
#endif
};

using callback_t = void (*)() noexcept;

// Unlike capture, compare leaves CCxE clear. Track those claims across HAL, LL and configuration aliases.
// The SDK callbacks share this peripheral state with
// the foreground driver.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
template<std::uintptr_t Base>
inline std::atomic<std::uint8_t> compare_claims{};

/// @brief Capture/compare ownership, callbacks and latched captures for the four channels of one timer `Config`.
template<typename Config>
struct channel_state
{
    static inline std::array<std::atomic<callback_t>, 4>    callbacks{};
    static inline std::array<std::atomic<std::uint32_t>, 4> captured{};
    /// @brief Bit `n - 1` is set while channel `n` is enabled for input capture.
    static inline std::atomic<std::uint8_t> capture_mask{};
    /// @brief Bit `n - 1` is set while channel `n` is enabled for one-shot compare.
    static inline std::atomic<std::uint8_t> compare_mask{};
};

/// @brief Forwards a capture/compare event to a status-taking or nullary microHAL handler.
template<auto Handler>
void notify() noexcept
{
    if constexpr (requires { Handler(status::ok); })
    {
        Handler(status::ok);
    }
    else if constexpr (requires { Handler(); })
    {
        Handler();
    }
    else
    {
        static_assert(dependent_false_v<decltype(Handler)>,
                      "microHAL: STM32 timer capture/compare handlers must accept () or (microhal::status).");
    }
}

template<std::uint8_t Channel>
inline constexpr std::uint8_t channel_bit = static_cast<std::uint8_t>(1U << (Channel - 1U));

/// @brief Tests the shared claim while the caller holds irq_guard through the PWM register update.
template<std::uintptr_t Base, std::uint8_t Channel>
bool compare_claimed() noexcept
{
    return (compare_claims<Base>.load(std::memory_order_relaxed) & channel_bit<Channel>) != 0U;
}

template<std::uint8_t Channel>
inline constexpr std::uint32_t interrupt_enable = TIM_DIER_CC1IE << (Channel - 1U);
template<std::uint8_t Channel>
inline constexpr std::uint32_t event_flag = TIM_SR_CC1IF << (Channel - 1U);
template<std::uint8_t Channel>
inline constexpr std::uint32_t overcapture_flag = TIM_SR_CC1OF << (Channel - 1U);
template<std::uint8_t Channel>
inline constexpr std::uint32_t ccer_shift = 4U * (Channel - 1U);
template<std::uint8_t Channel>
inline constexpr std::uint32_t ccmr_shift = ((Channel - 1U) % 2U) * 8U;

#if defined(TIM_CCER_CC1NE)
inline constexpr std::uint32_t ccer_complementary_enable = TIM_CCER_CC1NE;
#else
inline constexpr std::uint32_t ccer_complementary_enable = 0U;
#endif

#if defined(TIM_CCER_CC1NP)
inline constexpr std::uint32_t ccer_complementary_polarity = TIM_CCER_CC1NP;
#else
inline constexpr std::uint32_t ccer_complementary_polarity = 0U;
#endif

/// @brief Returns the CCMRx field mask for a channel, including the extended OCxM bit where the family has one.
template<std::uint8_t Channel>
consteval std::uint32_t ccmr_field_mask() noexcept
{
    std::uint32_t mask = 0xFFUL << ccmr_shift<Channel>;
#if defined(TIM_CCMR1_OC1M_3)
    mask |= TIM_CCMR1_OC1M_3 << ccmr_shift<Channel>;
#endif
    return mask;
}

/// @brief Returns the CCER bits that select a channel's capture edge.
template<std::uint8_t Channel>
consteval std::uint32_t ccer_polarity_mask() noexcept
{
    return (TIM_CCER_CC1P | ccer_complementary_polarity) << ccer_shift<Channel>;
}

/// @brief Returns the CCER polarity bits for the channel's optional `capture_edge` member (rising by default).
template<typename ChannelConfig>
consteval std::uint32_t ccer_polarity() noexcept
{
    constexpr std::uint8_t channel = ChannelConfig::channel_index;
    if constexpr (requires { ChannelConfig::capture_edge; })
    {
        if constexpr (ChannelConfig::capture_edge == timer_capture_edge::falling)
        {
            return TIM_CCER_CC1P << ccer_shift<channel>;
        }
        else if constexpr (ChannelConfig::capture_edge == timer_capture_edge::both)
        {
            static_assert(ccer_complementary_polarity != 0U,
                          "microHAL: this STM32 family cannot capture both edges on one timer channel.");
            return (TIM_CCER_CC1P | ccer_complementary_polarity) << ccer_shift<channel>;
        }
        else
        {
            return 0U;
        }
    }
    else
    {
        return 0U;
    }
}

template<std::uint8_t Channel, typename Regs>
auto& ccmr(Regs* tim) noexcept
{
    if constexpr (Channel <= 2U)
    {
        return tim->CCMR1;
    }
    else
    {
        return tim->CCMR2;
    }
}

template<std::uint8_t Channel, typename Regs>
auto& ccr(Regs* tim) noexcept
{
    if constexpr (Channel == 1U)
    {
        return tim->CCR1;
    }
    else if constexpr (Channel == 2U)
    {
        return tim->CCR2;
    }
    else if constexpr (Channel == 3U)
    {
        return tim->CCR3;
    }
    else
    {
        return tim->CCR4;
    }
}

/// @brief Reports whether the timer instance implements the channel, when the device header can tell.
template<std::uint8_t Channel, typename Regs>
bool channel_present(Regs* tim) noexcept
{
#if defined(IS_TIM_CC1_INSTANCE) && defined(IS_TIM_CC2_INSTANCE) && defined(IS_TIM_CC3_INSTANCE) && \
    defined(IS_TIM_CC4_INSTANCE)
    if constexpr (Channel == 1U)
    // NOLINTNEXTLINE(bugprone-branch-clone) SDK feature guards remove the device-specific branch in this build.
    {
        return IS_TIM_CC1_INSTANCE(tim);
    }
    else if constexpr (Channel == 2U)
    {
        return IS_TIM_CC2_INSTANCE(tim);
    }
    else if constexpr (Channel == 3U)
    // NOLINTNEXTLINE(bugprone-branch-clone) SDK feature guards remove the device-specific branch in this build.
    {
        return IS_TIM_CC3_INSTANCE(tim);
    }
    else
    {
        return IS_TIM_CC4_INSTANCE(tim);
    }
#else
    (void)tim;
    return true;
#endif
}

/// @brief Arms, or re-arms, a one-shot compare at absolute counter value @p ticks.
/// @return @ref status::timeout, leaving the channel disarmed, when @p ticks is not strictly ahead of the counter by
///         at most half a counter wrap; @ref status::invalid_argument when compare is not enabled or @p ticks exceeds
///         ARR. A match latched between reading CNT and enabling CCxIE is delivered as soon as CCxIE is set.
template<typename Config, typename ChannelConfig, typename Regs>
status set_compare(Regs* tim, const std::uint32_t ticks) noexcept
{
    constexpr std::uint8_t channel = ChannelConfig::channel_index;
    if constexpr ((channel < 1U) || (channel > 4U))
    {
        (void)tim;
        (void)ticks;
        return status::invalid_argument;
    }
    else
    {
        using state = channel_state<Config>;
        [[maybe_unused]] irq_guard guard{};
        if ((tim == nullptr) || ((state::compare_mask.load(std::memory_order_relaxed) & channel_bit<channel>) == 0U))
        {
            return status::invalid_argument;
        }

        const std::uint32_t top = tim->ARR;
        if (ticks > top)
        {
            return status::invalid_argument;
        }

        tim->DIER                 = tim->DIER & ~interrupt_enable<channel>;
        ccr<channel>(tim)         = ticks;
        tim->SR                   = ~event_flag<channel>;
        const std::uint32_t now   = tim->CNT;
        const std::uint64_t wrap  = static_cast<std::uint64_t>(top) + 1U;
        const std::uint64_t ahead = (static_cast<std::uint64_t>(ticks) + wrap - now) % wrap;
        if ((ahead == 0U) || (ahead > (wrap / 2U)))
        {
            return status::timeout;
        }

        tim->DIER = tim->DIER | interrupt_enable<channel>;
        return status::ok;
    }
}

/// @brief Clears a channel's ownership and callback, masks its interrupt and releases capture input.
template<std::uintptr_t Base, typename Config, std::uint8_t Channel, typename Regs>
void release(Regs* tim) noexcept
{
    using state                      = channel_state<Config>;
    constexpr std::uint8_t bit       = channel_bit<Channel>;
    const bool             capturing = (state::capture_mask.load(std::memory_order_relaxed) & bit) != 0U;
    const bool             comparing = (state::compare_mask.load(std::memory_order_relaxed) & bit) != 0U;
    if ((tim == nullptr) || !(capturing || comparing))
    {
        return;
    }
    if (comparing)
    {
        const auto claims = compare_claims<Base>.load(std::memory_order_relaxed);
        compare_claims<Base>.store(static_cast<std::uint8_t>(claims & ~bit), std::memory_order_relaxed);
    }
    state::callbacks[Channel - 1U].store(nullptr, std::memory_order_relaxed);
    state::capture_mask.store(static_cast<std::uint8_t>(state::capture_mask.load(std::memory_order_relaxed) & ~bit),
                              std::memory_order_relaxed);
    state::compare_mask.store(static_cast<std::uint8_t>(state::compare_mask.load(std::memory_order_relaxed) & ~bit),
                              std::memory_order_relaxed);
    tim->DIER = tim->DIER & ~interrupt_enable<Channel>;
    if (capturing)
    {
        tim->CCER = tim->CCER & ~(TIM_CCER_CC1E << ccer_shift<Channel>);
    }
    tim->SR = ~(event_flag<Channel> | overcapture_flag<Channel>);
}

/// @brief Enables input capture or one-shot compare on channel `ChannelConfig::channel_index`.
/// @param tim Timer registers, or `nullptr` before the backend has bound the instance.
/// @return @ref status::invalid_argument for a channel outside 1..4 or absent on the instance;
///         @ref status::unsupported when the channel selects both or neither function, or compare on a timer that
///         does not count up; @ref status::busy when this timer channel is already claimed or another user such as
///         PWM has set CCxE or CCxNE; @ref status::error before the timer is initialized; otherwise the result of
///         arming an optional `ChannelConfig::compare_ticks`.
template<std::uintptr_t Base, typename Config, typename ChannelConfig, auto Handler, typename Regs>
status enable(Regs* tim) noexcept
{
    constexpr std::uint8_t channel = ChannelConfig::channel_index;
    if constexpr ((channel < 1U) || (channel > 4U))
    {
        (void)tim;
        return status::invalid_argument;
    }
    else if constexpr ((ChannelConfig::enable_capture == ChannelConfig::enable_compare) ||
                       (ChannelConfig::enable_compare && (Config::counter_mode != timer_counter_mode::up)))
    {
        (void)tim;
        return status::unsupported;
    }
    else
    {
        if (tim == nullptr)
        {
            return status::error;
        }
        if (!channel_present<channel>(tim))
        {
            return status::invalid_argument;
        }

        using state                            = channel_state<Config>;
        constexpr std::uint8_t  bit            = channel_bit<channel>;
        constexpr std::uint32_t ccer_enable    = TIM_CCER_CC1E << ccer_shift<channel>;
        constexpr std::uint32_t output_enables = ccer_enable | (ccer_complementary_enable << ccer_shift<channel>);
        {
            [[maybe_unused]] irq_guard guard{};
            const auto                 claims   = compare_claims<Base>.load(std::memory_order_relaxed);
            const auto                 captures = state::capture_mask.load(std::memory_order_relaxed);
            if ((((claims | captures) & bit) != 0U) || ((tim->CCER & output_enables) != 0U))
            {
                return status::busy;
            }

            tim->DIER  = tim->DIER & ~interrupt_enable<channel>;
            auto& mode = ccmr<channel>(tim);
            if constexpr (ChannelConfig::enable_capture)
            {
                // CCxS = 01 maps TIx to ICx with no input filter or prescaler.
                mode = (mode & ~ccmr_field_mask<channel>()) | (1UL << ccmr_shift<channel>);
                state::captured[channel - 1U].store(0U, std::memory_order_relaxed);
                state::callbacks[channel - 1U].store(&notify<Handler>, std::memory_order_relaxed);
                state::capture_mask.store(static_cast<std::uint8_t>(captures | bit), std::memory_order_relaxed);
                tim->SR   = ~(event_flag<channel> | overcapture_flag<channel>);
                tim->CCER = (tim->CCER & ~ccer_polarity_mask<channel>()) | ccer_polarity<ChannelConfig>() | ccer_enable;
                tim->DIER = tim->DIER | interrupt_enable<channel>;
                return status::ok;
            }
            else
            {
                // Frozen output compare without preload: CCRx writes take effect at once and no pin is driven.
                mode    = mode & ~ccmr_field_mask<channel>();
                tim->SR = ~event_flag<channel>;
                state::callbacks[channel - 1U].store(&notify<Handler>, std::memory_order_relaxed);
                state::compare_mask.store(
                    static_cast<std::uint8_t>(state::compare_mask.load(std::memory_order_relaxed) | bit),
                    std::memory_order_relaxed);
                compare_claims<Base>.store(static_cast<std::uint8_t>(claims | bit), std::memory_order_relaxed);
            }
        }

        if constexpr (requires { ChannelConfig::compare_ticks; })
        {
            const status armed = set_compare<Config, ChannelConfig>(tim, ChannelConfig::compare_ticks);
            if (armed != status::ok)
            {
                [[maybe_unused]] irq_guard guard{};
                release<Base, Config, channel>(tim);
            }
            return armed;
        }
        return status::ok;
    }
}

/// @brief Disables capture or compare on a channel; succeeds when nothing is enabled.
template<std::uintptr_t Base, typename Config, typename ChannelConfig, typename Regs>
status disable(Regs* tim) noexcept
{
    constexpr std::uint8_t channel = ChannelConfig::channel_index;
    if constexpr ((channel < 1U) || (channel > 4U))
    {
        (void)tim;
        return status::invalid_argument;
    }
    else
    {
        [[maybe_unused]] irq_guard guard{};
        release<Base, Config, channel>(tim);
        return status::ok;
    }
}

/// @brief Cancels every armed compare without releasing the channels, so set_compare() can re-arm them.
/// @pre The caller holds irq_guard across cancellation and the subsequent reload write.
template<std::uintptr_t Base, typename Regs>
void cancel_compares(Regs* tim) noexcept
{
    const std::uint8_t compares = compare_claims<Base>.load(std::memory_order_relaxed);
    if ((tim == nullptr) || (compares == 0U))
    {
        return;
    }
    std::uint32_t enables = 0U;
    for (std::uint32_t index = 0U; index < 4U; ++index)
    {
        if ((compares & (1U << index)) != 0U)
        {
            enables |= TIM_DIER_CC1IE << index;
        }
    }
    tim->DIER = tim->DIER & ~enables;
}

/// @brief Returns whether channel capture is enabled and, if so, the ticks latched by its most recent event.
template<typename Config, std::uint8_t Channel>
bool latched_capture(std::uint32_t& ticks) noexcept
{
    using state = channel_state<Config>;
    if constexpr ((Channel < 1U) || (Channel > 4U))
    {
        (void)ticks;
        return false;
    }
    else
    {
        if ((state::capture_mask.load(std::memory_order_acquire) & channel_bit<Channel>) == 0U)
        {
            return false;
        }
        ticks = state::captured[Channel - 1U].load(std::memory_order_relaxed);
        return true;
    }
}

template<typename Config, std::uint8_t Channel, typename Regs>
void dispatch(Regs* tim, const std::uint32_t pending) noexcept
{
    using state                = channel_state<Config>;
    constexpr std::uint8_t bit = channel_bit<Channel>;
    if ((pending & event_flag<Channel>) == 0U)
    {
        return;
    }

    callback_t callback{};
    {
        [[maybe_unused]] irq_guard guard{};
        // An earlier channel's callback may have cancelled, re-armed or released this channel.
        if (((tim->SR & event_flag<Channel>) == 0U) || ((tim->DIER & interrupt_enable<Channel>) == 0U))
        {
            return;
        }
        if ((state::capture_mask.load(std::memory_order_relaxed) & bit) != 0U)
        {
            // Reading CCRx clears CCxIF; a capture after this read raises a fresh interrupt.
            state::captured[Channel - 1U].store(ccr<Channel>(tim), std::memory_order_relaxed);
            tim->SR = ~overcapture_flag<Channel>;
        }
        else if ((state::compare_mask.load(std::memory_order_relaxed) & bit) != 0U)
        {
            tim->DIER = tim->DIER & ~interrupt_enable<Channel>;
            tim->SR   = ~event_flag<Channel>;
        }
        else
        {
            return;
        }
        callback = state::callbacks[Channel - 1U].load(std::memory_order_relaxed);
    }
    if (callback != nullptr)
    {
        callback();
    }
}

/// @brief Services the capture/compare events of channels enabled through this engine.
/// @details Flags of channels the engine does not own are left for other handlers. A compare channel is disarmed
///          before its handler runs, so the handler may re-arm it with set_compare().
template<typename Config, typename Regs>
status handle_interrupt(Regs* tim) noexcept
{
    if (tim == nullptr)
    {
        return status::error;
    }
    const std::uint32_t pending = tim->SR & tim->DIER;
    dispatch<Config, 1U>(tim, pending);
    dispatch<Config, 2U>(tim, pending);
    dispatch<Config, 3U>(tim, pending);
    dispatch<Config, 4U>(tim, pending);
    return status::ok;
}

}  // namespace microhal::backends::stm32::timer_cc

#endif  // MICROHAL_BACKENDS_STM32_TIMER_CC_ENGINE_HPP
