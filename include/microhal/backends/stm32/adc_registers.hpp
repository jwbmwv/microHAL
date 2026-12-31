// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief STM32 ADC register configuration helpers.
 */
#pragma once

#ifndef MICROHAL_BACKENDS_STM32_ADC_REGISTERS_HPP
#define MICROHAL_BACKENDS_STM32_ADC_REGISTERS_HPP

#include "microhal/backends/stm32/adc_dma.hpp"
#include "microhal/backends/stm32/adc_engine.hpp"
#include <algorithm>
#include <array>
#include <span>

namespace microhal::backends::stm32::adc_detail
{
/// @brief Returns the polling limit for the configured operation.
template<typename C>
constexpr unsigned poll_limit() noexcept
{
    if constexpr (requires { C::poll_limit; })
    {
        return C::poll_limit;
    }
    else
    {
        return 1000000U;
    }
}
/// @brief Selects the configured trigger edge.
template<typename C>
constexpr auto edge() noexcept
{
    if constexpr (requires { C::trigger_edge; })
    {
        return C::trigger_edge;
    }
    else
    {
        return adc_trigger_edge::software;
    }
}
/// @brief Selects the ADC trigger configured for the operation.
template<typename C>
constexpr std::uint32_t trigger() noexcept
{
    if constexpr (requires { C::external_trigger; })
    {
        return C::external_trigger;
    }
    else
    {
        return 0;
    }
}
/// @brief Updates the selected register or resource.
template<typename R>
static void modify(R& reg, std::uint32_t mask, std::uint32_t value) noexcept
{
    reg = (reg & ~mask) | value;
}
/// @brief Polls the predicate up to the configured iteration limit, returning timeout if it never succeeds.
template<typename C, typename Predicate>
status until(Predicate predicate) noexcept
{
    for (unsigned i = 0; i < poll_limit<C>(); ++i)
    {
        if (predicate())
        {
            return status::ok;
        }
    }
    return status::timeout;
}

/**
 * @brief Implements STM32 ADC operations for a register layout and instance provider.
 * @tparam Registers ADC register-block type.
 * @tparam Instance Provider that resolves the configured ADC instance.
 */
template<typename Registers, typename Instance>
struct register_hardware
{
    /// @brief Reports whether the ADC uses a fixed channel sequence.
    template<typename C>
    static constexpr bool fixed_sequence() noexcept
    {
#if defined(STM32U5)
        // U5 uses one CMSIS struct for two different ADC IPs; CHSELR is reserved on ADC1/2.
        return C::instance_index == 4;
#else
        return requires(Registers* adc_regs) { adc_regs->CHSELR; };
#endif
    }
    /// @brief Returns the ADC instance selected by the configuration.
    template<typename C>
    static Registers* adc() noexcept
    {
        return Instance::template get<C>();
    }
    /// @brief Initializes the configured backend resource.
    template<typename C>
    static status initialize() noexcept
    {
        using board = binding_t<C>;
        if constexpr (requires { board::enable_clock(); })
        {
            board::enable_clock();
        }
        if constexpr (requires { board::configure_pins(); })
        {
            board::configure_pins();
        }
        auto adc_regs = adc<C>();
        auto transfer = stop_adc<C>(adc_regs);
        if (transfer != status::ok)
        {
            return transfer;
        }
#if defined(ADC_CR_ADEN)
        if constexpr (requires { adc_regs->CR; })
        {
            if (adc_regs->CR & ADC_CR_ADEN)
            {
                adc_regs->CR = adc_regs->CR | ADC_CR_ADDIS;
                transfer     = until<C>([=] { return !(adc_regs->CR & ADC_CR_ADEN); });
                if (transfer != status::ok)
                    return transfer;
            }
#if defined(ADC_CR_DEEPPWD)
            modify(adc_regs->CR, ADC_CR_DEEPPWD, 0);
#endif
#if defined(ADC_CR_ADVREGEN)
            modify(adc_regs->CR, ADC_CR_ADVREGEN, ADC_CR_ADVREGEN & (~ADC_CR_ADVREGEN + 1U));
            // At least the regulator's startup interval, independent of an RTOS tick.
            for (unsigned i = 0; i < 10000U; ++i)
                std::atomic_signal_fence(std::memory_order_seq_cst);
#endif
#if defined(ADC_CR_ADCAL)
#if defined(ADC_CR_ADCALDIF)
            modify(adc_regs->CR, ADC_CR_ADCALDIF, C::differential_mode ? ADC_CR_ADCALDIF : 0U);
#endif
            adc_regs->CR = adc_regs->CR | ADC_CR_ADCAL;
            transfer     = until<C>([=] { return !(adc_regs->CR & ADC_CR_ADCAL); });
            if (transfer != status::ok)
                return transfer;
            for (unsigned i = 0; i < 1000U; ++i)
                std::atomic_signal_fence(std::memory_order_seq_cst);
#endif
        }
#endif
#if defined(ADC_CR2_ADON)
        if constexpr (requires { adc_regs->CR2; })
        {
            adc_regs->CR2 = adc_regs->CR2 | ADC_CR2_ADON;
            for (unsigned i = 0; i < 1000U; ++i)
            {
                std::atomic_signal_fence(std::memory_order_seq_cst);
            }
#if defined(ADC_CR2_RSTCAL)
            adc_regs->CR2 = adc_regs->CR2 | ADC_CR2_RSTCAL;
            transfer      = until<C>([=] { return !(adc_regs->CR2 & ADC_CR2_RSTCAL); });
            if (transfer != status::ok)
                return transfer;
            adc_regs->CR2 = adc_regs->CR2 | ADC_CR2_CAL;
            transfer      = until<C>([=] { return !(adc_regs->CR2 & ADC_CR2_CAL); });
            if (transfer != status::ok)
                return transfer;
#endif
        }
#endif
        return status::ok;
    }
    /// @brief Selects the configured sampling setting.
    template<typename C>
    static constexpr unsigned sampling() noexcept
    {
        static_assert(static_cast<unsigned>(C::sample_time) < 8, "microHAL: invalid ADC sampling time.");
        // Half-cycle units retain the fractional sampling times on modern ADCs.
        constexpr std::array<unsigned, 8> requested{6, 30, 56, 112, 168, 224, 288, 960};
#if defined(STM32F2) || defined(STM32F4) || defined(STM32F7)
        constexpr std::array<unsigned, 8> times{6, 30, 56, 112, 168, 224, 288, 960};
#elif defined(STM32F0) || defined(STM32F1)
        constexpr std::array<unsigned, 8> times{3, 15, 27, 57, 83, 111, 143, 479};
#elif defined(STM32L1)
        constexpr std::array<unsigned, 8> times{8, 18, 32, 48, 96, 192, 384, 768};
#elif defined(STM32C0) || defined(STM32G0) || defined(STM32L0) || defined(STM32U0)
        constexpr std::array<unsigned, 8> times{3, 7, 15, 25, 39, 79, 159, 321};
#elif defined(STM32H7)
#if defined(ADC3_CFGR_RES)
        if constexpr (C::instance_index == 3)
        {
            constexpr std::array<unsigned, 8> times{5, 13, 25, 49, 95, 185, 495, 1281};
            return static_cast<unsigned>(
                std::ranges::lower_bound(times, requested[static_cast<unsigned>(C::sample_time)]) - times.begin());
        }
#endif
        constexpr std::array<unsigned, 8> times{3, 5, 17, 33, 65, 129, 775, 1621};
#elif defined(STM32N6) || defined(STM32U3)
        constexpr std::array<unsigned, 8> times{3, 5, 13, 23, 47, 93, 493, 2999};
#elif defined(STM32U5)
        if constexpr (C::instance_index == 4)
        {
            constexpr std::array<unsigned, 8> times{3, 7, 15, 25, 39, 79, 159, 1629};
            return static_cast<unsigned>(
                std::ranges::lower_bound(times, requested[static_cast<unsigned>(C::sample_time)]) - times.begin());
        }
        constexpr std::array<unsigned, 8> times{10, 12, 24, 40, 72, 136, 782, 1628};
#elif defined(STM32F3)
        constexpr std::array<unsigned, 8> times{3, 5, 9, 15, 39, 123, 363, 1203};
#else
        constexpr std::array<unsigned, 8> times{5, 13, 25, 49, 95, 185, 495, 1281};
#endif
        return static_cast<unsigned>(std::ranges::lower_bound(times, requested[static_cast<unsigned>(C::sample_time)]) -
                                     times.begin());
    }
    template<typename C>
    static status validate_channels([[maybe_unused]] Registers*   adc_regs,
                                    std::span<const std::uint8_t> channels) noexcept
    {
        if constexpr (static_cast<unsigned>(edge<C>()) > 3)
        {
            return status::invalid_argument;
        }
        if (channels.empty())
        {
            return status::invalid_argument;
        }
        if constexpr (fixed_sequence<C>())
        {
            if (channels.size() > 24)
            {
                return status::invalid_argument;
            }
        }
        else if constexpr (requires { adc_regs->SQR5; })
        {
            if (channels.size() > 28)
            {
                return status::invalid_argument;
            }
        }
        else if (channels.size() > 16)
        {
            return status::invalid_argument;
        }
        for (auto channel : channels)
        {
#if defined(STM32F1)
            if (channel > 17)
                return status::invalid_argument;
#elif defined(STM32L1)
            if (channel > 31)
                return status::invalid_argument;
#elif defined(STM32F2) || defined(STM32F4) || defined(STM32F7) || defined(STM32F3)
            if (channel > 18)
            {
                return status::invalid_argument;
            }
#elif defined(STM32U5)
            if (channel > (C::instance_index == 4 ? 23 : 19))
                return status::invalid_argument;
#else
            if (channel > 19)
            {
                return status::invalid_argument;
            }
#endif
        }
        if constexpr (fixed_sequence<C>())
        {
            // Fixed sequencers convert in ascending channel order.
            for (std::size_t i = 1; i < channels.size(); ++i)
            {
                if (channels[i] <= channels[i - 1])
                {
                    return status::unsupported;
                }
            }
        }
        if constexpr (C::differential_mode)
        {
            if constexpr (fixed_sequence<C>() || !requires { adc_regs->DIFSEL; })
            {
                return status::unsupported;
            }
        }
        return status::ok;
    }
    template<typename C>
    static status prepare_resolution([[maybe_unused]] Registers* adc_regs) noexcept
    {
        auto stop_result = stop_adc<C>(adc_regs);
        if (stop_result != status::ok)
        {
            return stop_result;
        }
#if defined(ADC_CR_ADEN)
        if constexpr (requires { adc_regs->CR; })
        {
            if (adc_regs->CR & ADC_CR_ADEN)
            {
                adc_regs->CR = adc_regs->CR | ADC_CR_ADDIS;
                stop_result  = until<C>([=] { return !(adc_regs->CR & ADC_CR_ADEN); });
                if (stop_result != status::ok)
                    return stop_result;
            }
        }
#endif
        constexpr auto bits = static_cast<unsigned>(C::resolution);
#if defined(STM32H7)
#if defined(ADC3_CFGR_RES)
        if constexpr (C::instance_index == 3)
        {
            if constexpr (bits != 12 && bits != 10 && bits != 8 && bits != 6)
                return status::unsupported;
        }
        else
#endif
            if constexpr (bits != 16 && bits != 14 && bits != 12 && bits != 10 && bits != 8)
            return status::unsupported;
        constexpr unsigned resolution = (16 - bits) / 2;
#elif defined(STM32U5)
        if constexpr (C::instance_index == 4)
        {
            if constexpr (bits != 12 && bits != 10 && bits != 8 && bits != 6)
                return status::unsupported;
        }
        else if constexpr (bits != 14 && bits != 12 && bits != 10 && bits != 8)
            return status::unsupported;
        constexpr unsigned resolution = ((C::instance_index == 4 ? 12 : 14) - bits) / 2;
#else
        if constexpr (bits != 12 && bits != 10 && bits != 8 && bits != 6)
        {
            return status::unsupported;
        }
        [[maybe_unused]] constexpr unsigned resolution = (12 - bits) / 2;
#endif
#if defined(ADC_CFGR_RES)
        if constexpr (requires { adc_regs->CFGR; })
        {
#if defined(STM32H7) && defined(ADC3_CFGR_RES)
            if constexpr (C::instance_index == 3)
                modify(adc_regs->CFGR, ADC3_CFGR_RES, ((12 - bits) / 2) << ADC3_CFGR_RES_Pos);
            else
#endif
                modify(adc_regs->CFGR, ADC_CFGR_RES, resolution << ADC_CFGR_RES_Pos);
        }
#elif defined(ADC_CFGR1_RES)
        if constexpr (requires { adc_regs->CFGR1; })
            modify(adc_regs->CFGR1, ADC_CFGR1_RES, resolution << ADC_CFGR1_RES_Pos);
#elif defined(ADC_CR1_RES)
        if constexpr (requires { adc_regs->CR1; })
        {
            modify(adc_regs->CR1, ADC_CR1_RES, resolution << ADC_CR1_RES_Pos);
        }
#else
        if constexpr (bits != 12)
        {
            return status::unsupported;
        }
#endif
        return status::ok;
    }
    template<typename C>
    static status configure_ranks([[maybe_unused]] Registers* adc_regs, std::span<const std::uint8_t> channels) noexcept
    {
        if constexpr (requires { adc_regs->SQR5; })
        {
            adc_regs->SQR1 = static_cast<std::uint32_t>(channels.size() - 1) << 20;
            adc_regs->SQR2 = 0;
            adc_regs->SQR3 = 0;
            adc_regs->SQR4 = 0;
            adc_regs->SQR5 = 0;
            for (unsigned i = 0; i < channels.size(); ++i)
            {
                if (i < 6)
                {
                    adc_regs->SQR5 = adc_regs->SQR5 | (channels[i] << (5U * i));
                }
                else if (i < 12)
                {
                    adc_regs->SQR4 = adc_regs->SQR4 | (channels[i] << (5U * (i - 6)));
                }
                else if (i < 18)
                {
                    adc_regs->SQR3 = adc_regs->SQR3 | (channels[i] << (5U * (i - 12)));
                }
                else if (i < 24)
                {
                    adc_regs->SQR2 = adc_regs->SQR2 | (channels[i] << (5U * (i - 18)));
                }
                else
                {
                    adc_regs->SQR1 = adc_regs->SQR1 | (channels[i] << (5U * (i - 24)));
                }
            }
        }
        else if constexpr (requires {
                               adc_regs->SQR1;
                               adc_regs->SQR2;
                               adc_regs->SQR3;
                           })
        {
#if defined(ADC_SQR1_SQ1_Pos)
            adc_regs->SQR1 = static_cast<std::uint32_t>(channels.size() - 1);
            adc_regs->SQR2 = 0;
            adc_regs->SQR3 = 0;
            if constexpr (requires { adc_regs->SQR4; })
            {
                adc_regs->SQR4 = 0;
            }
            for (unsigned i = 0; i < channels.size(); ++i)
            {
                if (i < 4)
                {
                    adc_regs->SQR1 = adc_regs->SQR1 | (channels[i] << (6U * (i + 1)));
                }
                else if (i < 9)
                {
                    adc_regs->SQR2 = adc_regs->SQR2 | (channels[i] << (6U * (i - 4)));
                }
                else if (i < 14)
                {
                    adc_regs->SQR3 = adc_regs->SQR3 | (channels[i] << (6U * (i - 9)));
                }
                else if constexpr (requires { adc_regs->SQR4; })
                {
                    adc_regs->SQR4 = adc_regs->SQR4 | (channels[i] << (6U * (i - 14)));
                }
            }
#else
            adc_regs->SQR1 = static_cast<std::uint32_t>(channels.size() - 1) << 20;
            adc_regs->SQR2 = 0;
            adc_regs->SQR3 = 0;
            for (unsigned i = 0; i < channels.size(); ++i)
            {
                if (i < 6)
                {
                    adc_regs->SQR3 = adc_regs->SQR3 | (channels[i] << (5U * i));
                }
                else if (i < 12)
                {
                    adc_regs->SQR2 = adc_regs->SQR2 | (channels[i] << (5U * (i - 6)));
                }
                else
                {
                    adc_regs->SQR1 = adc_regs->SQR1 | (channels[i] << (5U * (i - 12)));
                }
            }
#endif
        }
        else
        {
            return status::unsupported;
        }
        return status::ok;
    }

    template<typename C>
    static status configure_sequence([[maybe_unused]] Registers*   adc_regs,
                                     std::span<const std::uint8_t> channels) noexcept
    {
        std::uint32_t selected = 0;
        for (auto channel : channels)
        {
            selected |= 1U << channel;
        }
        if constexpr (!fixed_sequence<C>() && requires { adc_regs->DIFSEL; })
        {
            adc_regs->DIFSEL = C::differential_mode ? selected : 0;
        }
        if constexpr (!fixed_sequence<C>() && requires { adc_regs->PCSEL; }
#if defined(STM32H7) && defined(ADC3_CFGR_RES)
                      && C::instance_index != 3
#endif
        )
            adc_regs->PCSEL = selected;
        if constexpr (fixed_sequence<C>())
        {
#if defined(ADC_CFGR1_CHSELRMOD)
            modify(adc_regs->CFGR1, ADC_CFGR1_CHSELRMOD, 0);
#endif
#if defined(ADC_CFGR1_SCANDIR)
            modify(adc_regs->CFGR1, ADC_CFGR1_SCANDIR, 0);
#endif
#if defined(STM32U5)
            modify(adc_regs->CFGR1, ADC4_CFGR1_SCANDIR, 0);
#endif
            adc_regs->CHSELR = selected;
        }
        else
        {
            return configure_ranks<C>(adc_regs, channels);
        }
        return status::ok;
    }
    template<typename C>
    static status configure_sampling([[maybe_unused]] Registers*   adc_regs,
                                     std::span<const std::uint8_t> channels) noexcept
    {
        constexpr auto sample_time = sampling<C>();
        if constexpr (sample_time > 7)
        {
            return status::unsupported;
        }
#if defined(STM32U5)
        constexpr bool use_adc4_sampling = C::instance_index == 4;
#else
        constexpr bool use_adc4_sampling = false;
#endif
        if constexpr (use_adc4_sampling)
        {
            adc_regs->SMPR1 = sample_time;
        }
        else if constexpr (requires { adc_regs->SMPR; })
        {
            modify(adc_regs->SMPR, 7U, sample_time);
#if defined(ADC_SMPR_SMPSEL0)
            // Select common sampling time 1 for every channel.
            modify(adc_regs->SMPR, 0x7FFFFU << 8, 0);
#endif
        }
        else if constexpr (requires { adc_regs->SMPR3; })
        {
            for (auto channel : channels)
            {
                if (channel < 10)
                {
                    modify(adc_regs->SMPR3, 7U << (3 * channel), sample_time << (3 * channel));
                }
                else if (channel < 20)
                {
                    modify(adc_regs->SMPR2, 7U << (3 * (channel - 10)), sample_time << (3 * (channel - 10)));
                }
                else if (channel < 30)
                {
                    modify(adc_regs->SMPR1, 7U << (3 * (channel - 20)), sample_time << (3 * (channel - 20)));
                }
                else if constexpr (requires { adc_regs->SMPR0; })
                {
                    modify(adc_regs->SMPR0, 7U << (3 * (channel - 30)), sample_time << (3 * (channel - 30)));
                }
                else
                {
                    return status::unsupported;
                }
            }
        }
        else if constexpr (requires {
                               adc_regs->SMPR1;
                               adc_regs->SMPR2;
                           })
        {
            for (auto channel : channels)
            {
#if defined(ADC_SMPR1_SMP0)
                if (channel < 10)
                {
                    modify(adc_regs->SMPR1, 7U << (3 * channel), sample_time << (3 * channel));
                }
                else
                {
                    modify(adc_regs->SMPR2, 7U << (3 * (channel - 10)), sample_time << (3 * (channel - 10)));
                }
#else
                if (channel < 10)
                {
                    modify(adc_regs->SMPR2, 7U << (3 * channel), sample_time << (3 * channel));
                }
                else
                {
                    modify(adc_regs->SMPR1, 7U << (3 * (channel - 10)), sample_time << (3 * (channel - 10)));
                }
#endif
            }
        }
        return status::ok;
    }
    /// @brief Configures ADC channels and the requested transfer mode.
    template<typename C>
    static status configure(std::span<const std::uint8_t> channels, [[maybe_unused]] bool continuous,
                            [[maybe_unused]] bool dma, [[maybe_unused]] bool irq) noexcept
    {
        auto adc_regs = adc<C>();
        if (const auto result = validate_channels<C>(adc_regs, channels); result != status::ok)
        {
            return result;
        }
        if (const auto result = prepare_resolution<C>(adc_regs); result != status::ok)
        {
            return result;
        }
        if (const auto result = configure_sequence<C>(adc_regs, channels); result != status::ok)
        {
            return result;
        }
        if (const auto result = configure_sampling<C>(adc_regs, channels); result != status::ok)
        {
            return result;
        }
#if defined(ADC_CFGR_CONT)
        if constexpr (requires { adc_regs->CFGR; })
        {
#if defined(ADC_CFGR_ALIGN)
            modify(adc_regs->CFGR, ADC_CFGR_ALIGN, 0);
#endif
#if defined(ADC_CFGR_DISCEN)
            modify(adc_regs->CFGR, ADC_CFGR_DISCEN, 0);
#endif
            if (trigger<C>() > (ADC_CFGR_EXTSEL >> ADC_CFGR_EXTSEL_Pos))
            {
                return status::invalid_argument;
            }
            modify(adc_regs->CFGR, ADC_CFGR_CONT, continuous ? ADC_CFGR_CONT : 0);
            modify(adc_regs->CFGR, ADC_CFGR_EXTSEL | ADC_CFGR_EXTEN,
                   (trigger<C>() << ADC_CFGR_EXTSEL_Pos) | (static_cast<unsigned>(edge<C>()) << ADC_CFGR_EXTEN_Pos));
#if defined(ADC_CFGR_DMNGT)
            modify(adc_regs->CFGR, ADC_CFGR_DMNGT, dma ? 3U : 0U);
#elif defined(ADC_CFGR_DMAEN)
            modify(adc_regs->CFGR, ADC_CFGR_DMAEN | ADC_CFGR_DMACFG, dma ? (ADC_CFGR_DMAEN | ADC_CFGR_DMACFG) : 0U);
#endif
        }
#elif defined(ADC_CFGR1_CONT)
        if constexpr (requires { adc_regs->CFGR1; })
        {
#if defined(ADC_CFGR1_ALIGN)
            modify(adc_regs->CFGR1, ADC_CFGR1_ALIGN, 0);
#endif
#if defined(ADC_CFGR1_DISCEN)
            modify(adc_regs->CFGR1, ADC_CFGR1_DISCEN, 0);
#endif
            constexpr auto trigger_mask =
#if defined(STM32U5)
                C::instance_index == 4 ? ADC4_CFGR1_EXTSEL :
#endif
                                       ADC_CFGR1_EXTSEL;
            constexpr auto trigger_shift =
#if defined(STM32U5)
                C::instance_index == 4 ? ADC4_CFGR1_EXTSEL_Pos :
#endif
                                       ADC_CFGR1_EXTSEL_Pos;
            if (trigger<C>() > (trigger_mask >> trigger_shift))
                return status::invalid_argument;
            modify(adc_regs->CFGR1, ADC_CFGR1_CONT, continuous ? ADC_CFGR1_CONT : 0);
            modify(adc_regs->CFGR1, trigger_mask | ADC_CFGR1_EXTEN,
                   (trigger<C>() << trigger_shift) | (static_cast<unsigned>(edge<C>()) << ADC_CFGR1_EXTEN_Pos));
#if defined(ADC_CFGR1_DMNGT)
            modify(adc_regs->CFGR1, ADC_CFGR1_DMNGT, dma ? 3U : 0U);
#elif defined(ADC_CFGR1_DMAEN)
            modify(adc_regs->CFGR1, ADC_CFGR1_DMAEN | ADC_CFGR1_DMACFG,
                   dma ? (ADC_CFGR1_DMAEN | ADC_CFGR1_DMACFG) : 0U);
#endif
#if defined(STM32U5)
            if constexpr (C::instance_index == 4)
                modify(adc_regs->CFGR1, ADC4_CFGR1_ALIGN, 0);
#endif
        }
#elif defined(ADC_CR2_CONT)
        if constexpr (requires { adc_regs->CR2; })
        {
#if defined(ADC_CR2_ALIGN)
            modify(adc_regs->CR2, ADC_CR2_ALIGN, 0);
#endif
#if defined(ADC_CR1_DISCEN)
            modify(adc_regs->CR1, ADC_CR1_DISCEN, 0);
#endif
            if (trigger<C>() > (ADC_CR2_EXTSEL >> ADC_CR2_EXTSEL_Pos))
            {
                return status::invalid_argument;
            }
            modify(adc_regs->CR2, ADC_CR2_CONT | ADC_CR2_DMA,
                   (continuous ? ADC_CR2_CONT : 0U) | (dma ? ADC_CR2_DMA : 0U));
#if defined(ADC_CR2_DDS)
            modify(adc_regs->CR2, ADC_CR2_DDS, dma ? ADC_CR2_DDS : 0U);
#endif
#if defined(ADC_CR1_SCAN)
            modify(adc_regs->CR1, ADC_CR1_SCAN, channels.size() > 1 ? ADC_CR1_SCAN : 0U);
#endif
#if defined(ADC_CR2_EXTEN)
            modify(adc_regs->CR2, ADC_CR2_EXTSEL | ADC_CR2_EXTEN,
                   (trigger<C>() << ADC_CR2_EXTSEL_Pos) | (static_cast<unsigned>(edge<C>()) << ADC_CR2_EXTEN_Pos));
#elif defined(ADC_CR2_EXTTRIG)
            if constexpr (edge<C>() == adc_trigger_edge::falling || edge<C>() == adc_trigger_edge::both)
                return status::unsupported;
            modify(adc_regs->CR2, ADC_CR2_EXTSEL | ADC_CR2_EXTTRIG,
                   (edge<C>() == adc_trigger_edge::software ? ADC_CR2_EXTSEL : trigger<C>() << ADC_CR2_EXTSEL_Pos) |
                       ADC_CR2_EXTTRIG);
#endif
        }
#endif
#if defined(ADC_IER_EOCIE)
        if constexpr (requires { adc_regs->IER; })
        {
            adc_regs->IER = (irq ? ADC_IER_EOCIE : 0U) | ((irq || dma) ? ADC_IER_OVRIE : 0U);
            adc_regs->ISR = ADC_ISR_EOC | ADC_ISR_EOS | ADC_ISR_OVR;
        }
#elif defined(ADC_CR1_EOCIE)
        if constexpr (requires { adc_regs->CR1; })
        {
            modify(adc_regs->CR1, ADC_CR1_EOCIE, irq ? ADC_CR1_EOCIE : 0U);
#if defined(ADC_CR1_OVRIE)
            modify(adc_regs->CR1, ADC_CR1_OVRIE, irq || dma ? ADC_CR1_OVRIE : 0U);
#endif
            adc_regs->SR = 0;
        }
#endif
        return status::ok;
    }
    /// @brief Starts the configured peripheral operation.
    template<typename C>
    static status start() noexcept
    {
        [[maybe_unused]] auto adc_regs = adc<C>();
#if defined(ADC_CR_ADEN)
        if constexpr (requires { adc_regs->CR; })
        {
            adc_regs->ISR         = ADC_ISR_ADRDY;
            adc_regs->CR          = adc_regs->CR | ADC_CR_ADEN;
            auto current_transfer = until<C>([=] { return (adc_regs->ISR & ADC_ISR_ADRDY) != 0; });
            if (current_transfer != status::ok)
                return current_transfer;
            adc_regs->CR = adc_regs->CR | ADC_CR_ADSTART;
            return status::ok;
        }
#endif
#if defined(ADC_CR2_ADON)
        if constexpr (requires { adc_regs->CR2; })
        {
            adc_regs->CR2 = adc_regs->CR2 | ADC_CR2_ADON;
            for (unsigned i = 0; i < 1000U; ++i)
            {
                std::atomic_signal_fence(std::memory_order_seq_cst);
            }
#if defined(ADC_CR2_SWSTART)
            if constexpr (edge<C>() == adc_trigger_edge::software)
            {
                adc_regs->CR2 = adc_regs->CR2 | ADC_CR2_SWSTART;
            }
#else
            if constexpr (edge<C>() == adc_trigger_edge::software)
                adc_regs->CR2 = adc_regs->CR2 | ADC_CR2_ADON;
#endif
            return status::ok;
        }
#endif
        return status::unsupported;
    }
    /// @brief Checks whether an ADC conversion sample is ready.
    template<typename C>
    static bool ready() noexcept
    {
        auto adc_regs = adc<C>();
        if constexpr (requires { adc_regs->ISR; })
        {
            return (adc_regs->ISR & (1U << 2)) != 0;
        }
        else
        {
            return (adc_regs->SR & (1U << 1)) != 0;
        }
    }
    /// @brief Checks whether the ADC overrun flag is set.
    template<typename C>
    static bool error() noexcept
    {
        [[maybe_unused]] auto adc_regs = adc<C>();
#if defined(ADC_ISR_OVR)
        if constexpr (requires { adc_regs->ISR; })
        {
            return (adc_regs->ISR & ADC_ISR_OVR) != 0;
        }
#endif
#if defined(ADC_SR_OVR)
        if constexpr (requires { adc_regs->SR; })
        {
            return (adc_regs->SR & ADC_SR_OVR) != 0;
        }
#endif
        return false;
    }
    /// @brief Returns the sample associated with the operation.
    template<typename C>
    static std::uint16_t sample() noexcept
    {
        return static_cast<std::uint16_t>(adc<C>()->DR);
    }
    /// @brief Waits for the active backend operation to complete.
    template<typename C>
    static status wait() noexcept
    {
        const auto transfer = until<C>([] { return ready<C>() || error<C>(); });
        if (transfer != status::ok)
        {
            return transfer;
        }
        return error<C>() ? status::io_error : status::ok;
    }
    /// @brief Stops the ADC conversion.
    template<typename C>
    static status stop_adc([[maybe_unused]] Registers* adc_regs) noexcept
    {
#if defined(ADC_CR_ADSTP)
        if constexpr (requires { adc_regs->CR; })
        {
            if (adc_regs->CR & ADC_CR_ADSTART)
            {
                adc_regs->CR                = adc_regs->CR | ADC_CR_ADSTP;
                const auto current_transfer = until<C>([=] { return !(adc_regs->CR & ADC_CR_ADSTART); });
                if (current_transfer != status::ok)
                    return current_transfer;
            }
        }
#endif
#if defined(ADC_CR2_ADON)
        if constexpr (requires { adc_regs->CR2; })
        {
            modify(adc_regs->CR2, ADC_CR2_ADON, 0);
        }
#endif
        return status::ok;
    }
    /// @brief Stops the active peripheral operation.
    template<typename C>
    static status stop(bool dma) noexcept
    {
        auto adc_regs = adc<C>();
        auto transfer = stop_adc<C>(adc_regs);
        if (dma)
        {
            const auto dma_status = dma_registers<C>::stop();
            if (transfer == status::ok)
            {
                transfer = dma_status;
            }
        }
#if defined(ADC_IER_EOCIE)
        if constexpr (requires { adc_regs->IER; })
        {
            adc_regs->IER = 0;
            adc_regs->ISR = ADC_ISR_EOC | ADC_ISR_EOS | ADC_ISR_OVR;
        }
#elif defined(ADC_CR1_EOCIE)
        if constexpr (requires { adc_regs->CR1; })
        {
            modify(adc_regs->CR1, ADC_CR1_EOCIE, 0);
#if defined(ADC_CR1_OVRIE)
            modify(adc_regs->CR1, ADC_CR1_OVRIE, 0);
#endif
            adc_regs->SR = 0;
        }
#endif
        return transfer;
    }
    /// @brief Configures DMA resources for the transfer.
    template<typename C>
    static status setup_dma(std::span<std::uint16_t> buffer, bool circular, bool halves) noexcept
    {
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return dma_registers<C>::setup(reinterpret_cast<std::uintptr_t>(&adc<C>()->DR), buffer, circular, halves);
    }
    /// @brief Returns the DMA flags associated with the transfer.
    template<typename C>
    static unsigned dma_flags() noexcept
    {
        return dma_registers<C>::flags();
    }
};
}  // namespace microhal::backends::stm32::adc_detail

#endif  // MICROHAL_BACKENDS_STM32_ADC_REGISTERS_HPP
