// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief STM32 ADC DMA binding and register helpers.
 */
#pragma once

#ifndef MICROHAL_BACKENDS_STM32_ADC_DMA_HPP
#define MICROHAL_BACKENDS_STM32_ADC_DMA_HPP

#include "microhal/backends/stm32/adc_engine.hpp"
#include "microhal/backends/stm32/dma_resource.hpp"
#include <array>

namespace microhal::backends::stm32
{
/// Optional board specialization for an unmodified adc_config.
template<std::uint8_t Instance>
struct adc_binding
{
};
namespace adc_detail
{
/// @brief Selects the ADC binding supplied by the configuration.
template<typename C, typename = void>
struct binding_for
{
    using type = adc_binding<C::instance_index>;
};
/// @brief Selects the ADC binding supplied by the configuration.
template<typename C>
struct binding_for<C, std::void_t<typename C::binding>>
{
    using type = typename C::binding;
};
/// @brief Names the ADC binding selected for the configuration.
template<typename C>
using binding_t = typename binding_for<C>::type;

/// Bind typed register resources; the shared native endpoint implements transfers.
template<unsigned Instance>
struct dma_resource_state
{
    inline static detail::serial_gpdma_node   node{};
    inline static detail::serial_dma_resource endpoint{};
};

/// @brief Provides the DMA register operations used by ADC transfers.
template<typename C>
struct dma_registers
{
    using board = binding_t<C>;
    static_assert(C::instance_index > 0 && C::instance_index < 6);
    using state                     = dma_resource_state<C::instance_index>;
    static constexpr bool available = requires {
        board::dma_channel();
        board::dma_controller();
        board::dma_index;
    };

    /// @brief Returns the resource associated with the configuration.
    template<typename D, typename Controller>
    static detail::serial_dma_resource resource(D* dma_channel, Controller* settings) noexcept
    {
        if constexpr (requires {
                          dma_channel->CTR1;
                          dma_channel->CLLR;
                      })
        {
            return detail::gpdma(*dma_channel, &state::node);
        }
        else if constexpr (requires {
                               dma_channel->NDTR;
                               settings->LISR;
                           })
        {
            constexpr unsigned index = board::dma_index;
            static_assert(index < 8);
            constexpr std::array<unsigned, 4> shifts{0, 6, 16, 22};
            if constexpr (index < 4)
            {
                return detail::stream_dma(*dma_channel, settings->LISR, settings->LIFCR, shifts[index % 4]);
            }
            else
            {
                return detail::stream_dma(*dma_channel, settings->HISR, settings->HIFCR, shifts[index % 4]);
            }
        }
        else
        {
            return detail::channel_dma(*dma_channel, *settings, board::dma_index);
        }
    }
    /// @brief Returns the flags associated with the selected transfer.
    static unsigned flags() noexcept
    {
        if (!state::endpoint)
        {
            return 0;
        }
        const auto flags       = *state::endpoint.flags;
        const auto relevant    = state::endpoint.complete_mask | state::endpoint.half_mask | state::endpoint.error_mask;
        *state::endpoint.clear = flags & relevant;
        return ((flags & state::endpoint.half_mask) ? 1U : 0U) | ((flags & state::endpoint.complete_mask) ? 2U : 0U) |
               ((flags & state::endpoint.error_mask) ? 4U : 0U);
    }
    /// @brief Stops the active peripheral operation.
    static status stop() noexcept
    {
        if constexpr (!available)
        {
            return status::unsupported;
        }
        else
        {
            const auto transfer = state::endpoint.stop() ? status::ok : status::timeout;
            (void)flags();
            return transfer;
        }
    }
    static status configure_request(auto* current_dma_channel) noexcept
    {
        if constexpr (requires { current_dma_channel->CTR2; })
        {
            if constexpr (requires { board::dma_request; })
            {
                current_dma_channel->CTR2 = board::dma_request;
            }
            else
            {
                return status::unsupported;
            }
        }
        else if constexpr (requires { current_dma_channel->NDTR; })
        {
            if constexpr (requires { board::dma_request; })
            {
                *state::endpoint.control = (*state::endpoint.control & ~(7U << 25)) | (board::dma_request << 25);
            }
        }
        if constexpr (requires {
                          board::dmamux_channel();
                          board::dma_request;
                      })
        {
            board::dmamux_channel()->CCR = board::dma_request;
        }
#if defined(DMAMUX_CxCR_DMAREQ_ID)
        else if constexpr (!requires { current_dma_channel->CTR2; } && !requires { current_dma_channel->NDTR; })
        {
            return status::unsupported;
        }
#endif
        if constexpr (requires {
                          board::dma_request_register();
                          board::dma_request;
                      })
        {
            constexpr unsigned shift = (board::dma_index - 1) * 4;
            auto               reg   = board::dma_request_register();
            *reg                     = (*reg & ~(15U << shift)) | (board::dma_request << shift);
        }
        return status::ok;
    }
    /// @brief Sets up the selected peripheral or transfer resource.
    static status setup(std::uintptr_t source, std::span<std::uint16_t> buffer, bool circular,
                        bool halves = false) noexcept
    {
        if constexpr (!available)
        {
            return status::unsupported;
        }
        else
        {
            auto current_dma_channel = board::dma_channel();
            state::endpoint          = resource(current_dma_channel, board::dma_controller());
            if (!state::endpoint.stop())
            {
                return status::busy;
            }
            if (const auto result = configure_request(current_dma_channel); result != status::ok)
            {
                return result;
            }
            // The register interface encodes pointers as numeric
            // addresses.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            auto transfer = state::endpoint.start(source, reinterpret_cast<std::uintptr_t>(buffer.data()),
                                                  buffer.size(), false, circular, true, 2);
            if (transfer == status::ok && halves)
            {
                const auto legacy_half_irq =
                    state::endpoint.layout == detail::serial_dma_layout::stream ? 1U << 3 : 1U << 2;
                const auto half_irq =
                    state::endpoint.layout == detail::serial_dma_layout::gpdma ? 1U << 9 : legacy_half_irq;
                *state::endpoint.control = *state::endpoint.control | half_irq;
            }
            return transfer;
        }
    }
};
}  // namespace adc_detail
}  // namespace microhal::backends::stm32

#endif  // MICROHAL_BACKENDS_STM32_ADC_DMA_HPP
