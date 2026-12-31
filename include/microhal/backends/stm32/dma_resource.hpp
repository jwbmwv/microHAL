// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief STM32 DMA resource binding helpers.
 */
#pragma once

#ifndef MICROHAL_BACKENDS_STM32_DMA_RESOURCE_HPP
#define MICROHAL_BACKENDS_STM32_DMA_RESOURCE_HPP

#include "microhal/core/status.hpp"
#include <cstddef>
#include <cstdint>

namespace microhal::backends::stm32::detail
{
enum class serial_dma_layout : std::uint8_t
{
    channel,
    stream,
    gpdma
};
struct alignas(32) serial_gpdma_node
{
    std::uint32_t transfer1{}, transfer2{}, count{}, source{}, destination{}, link{};
};
struct serial_dma_resource
{
    serial_dma_layout       layout{serial_dma_layout::channel};
    volatile std::uint32_t* control{};
    volatile std::uint32_t* count{};
    volatile std::uint32_t* peripheral{};
    volatile std::uint32_t* memory{};
    volatile std::uint32_t* flags{};
    volatile std::uint32_t* clear{};
    std::uint32_t           complete_mask{}, half_mask{}, error_mask{};
    volatile std::uint32_t* transfer_control{};
    volatile std::uint32_t* request_control{};
    volatile std::uint32_t* link_base{};
    volatile std::uint32_t* link_address{};
    serial_gpdma_node*      circular_node{};
    unsigned                sample_bytes{1U};
    mutable std::uint32_t   stopped_count{};
    mutable bool            stopped_count_valid{};

    /// @brief Checks whether the DMA resource has the required registers.
    explicit operator bool() const noexcept
    {
        return (control != nullptr) && (count != nullptr) && (peripheral != nullptr) && (memory != nullptr) &&
               (flags != nullptr) && (clear != nullptr);
    }
    /// @brief Stops the DMA channel or stream and waits for it to be disabled.
    bool stop() const noexcept
    {
        if (!*this)
        {
            return true;
        }
        if (layout == serial_dma_layout::gpdma && ((*control & 1U) != 0U))
        {
            *control        = *control | 4U;
            unsigned budget = 1024U;
            while (((*flags & (1U << 13U)) == 0U) && (--budget != 0U))
            {
            }
            if (budget == 0U)
            {
                return false;
            }
            stopped_count       = *count & 0xFFFFU;
            stopped_count_valid = true;
            *control            = *control | 2U;
        }
        else if (layout != serial_dma_layout::gpdma)
        {
            *control = *control & ~1U;
        }
        unsigned budget = 1024U;
        while (((*control & 1U) != 0U) && (--budget != 0U))
        {
        }
        if ((*control & 1U) == 0U && !stopped_count_valid)
        {
            stopped_count       = *count & 0xFFFFU;
            stopped_count_valid = true;
        }
        return (*control & 1U) == 0U;
    }
    struct transfer_config
    {
        std::uintptr_t peripheral_address, memory_address;
        unsigned       size_bits;
        bool           transmit, circular, increment;
    };
    struct gpdma_registers
    {
        volatile std::uint32_t *transfer, *request, *base, *link_register;
        serial_gpdma_node*      node;
    };
    void start_gpdma(const transfer_config& config, const gpdma_registers& registers) const noexcept
    {
        const auto& [peripheral_address, memory_address, size_bits, transmit, circular, increment] = config;
        const auto& [transfer, request, base, link_register, node]                                 = registers;
        *peripheral                  = static_cast<std::uint32_t>(transmit ? memory_address : peripheral_address);
        *memory                      = static_cast<std::uint32_t>(transmit ? peripheral_address : memory_address);
        const unsigned increment_bit = transmit ? 3U : 19U;
        *transfer =
            (*transfer & ~0x03FF03FFU) | size_bits | (size_bits << 16U) | (increment ? (1U << increment_bit) : 0U);
        if (request != nullptr)
        {
            *request = (*request & ~((3U << 30U) | (1U << 9U) | (1U << 10U))) | (transmit ? 1U << 10U : 0U);
        }
        if (circular)
        {
            // The register interface encodes pointers as
            // numeric addresses.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            const auto address = reinterpret_cast<std::uintptr_t>(node);
            const auto link    = 0xF8010000U | (static_cast<std::uint32_t>(address) & 0xFFFCU);
            *node              = {*transfer, *request, *count, *peripheral, *memory, link};
            *base              = static_cast<std::uint32_t>(address) & 0xFFFF0000U;
            *link_register     = link;
        }
        else if (link_register != nullptr)
        {
            *link_register = 0U;
        }
#if defined(__arm__) || defined(__thumb__)
        __asm volatile("dmb" ::: "memory");
#endif
        *control = (*control & ~0xFF00U) | (1U << 8U) | (1U << 10U) | (1U << 11U) | (1U << 12U) | (1U << 14U) |
                   (circular ? 1U << 9U : 0U) | 1U;
    }
    void start_legacy(const transfer_config& config, serial_dma_layout dma_layout) const noexcept
    {
        const auto& [peripheral_address, memory_address, size_bits, transmit, circular, increment] = config;
        *peripheral = static_cast<std::uint32_t>(peripheral_address);
        *memory     = static_cast<std::uint32_t>(memory_address);
        if (dma_layout == serial_dma_layout::channel)
        {
            *control = (*control & ~0x4FFFU) | 0xAU | (size_bits << 8U) | (size_bits << 10U) | (transmit ? 0x10U : 0U) |
                       (increment ? 0x80U : 0U) | (circular ? 0x24U : 0U) | 1U;
        }
        else
        {
            *control = (*control & ~0x01FCFFFFU) | 0x16U | (size_bits << 11U) | (size_bits << 13U) |
                       (transmit ? 0x40U : 0U) | (increment ? 0x400U : 0U) | (circular ? 0x108U : 0U) | 1U;
        }
    }
    /// @brief Configures and starts a DMA transfer.
    status start(std::uintptr_t peripheral_address, std::uintptr_t memory_address, std::size_t length, bool transmit,
                 bool circular = false, bool increment = true, unsigned width = 1U) noexcept
    {
        if (!*this)
        {
            return status::unsupported;
        }
        // Keep validation and programming on the same binding across stop/MMIO writes.
        const auto  dma_layout    = layout;
        auto* const transfer      = transfer_control;
        auto* const request       = request_control;
        auto* const node          = circular_node;
        auto* const base          = link_base;
        auto* const link_register = link_address;
        if ((width != 1U && width != 2U && width != 4U) || (length == 0U) || length > 65535U ||
            ((peripheral_address % width) != 0U) || ((memory_address % width) != 0U) ||
            (dma_layout == serial_dma_layout::gpdma && length * width > 65535U))
        {
            return status::invalid_argument;
        }
        if (dma_layout == serial_dma_layout::gpdma &&
            ((transfer == nullptr) || (circular && ((node == nullptr) || (base == nullptr) ||
                                                    (link_register == nullptr) || (request == nullptr)))))
        {
            return status::unsupported;
        }
        if (!stop())
        {
            return status::busy;
        }
        stopped_count_valid = false;
        sample_bytes        = width;
        // Valid byte widths 1, 2 and 4 encode as 0, 1 and 2.
        const unsigned size_bits = width >> 1U;
        *clear                   = complete_mask | half_mask | error_mask;
        *count = static_cast<std::uint32_t>(dma_layout == serial_dma_layout::gpdma ? length * width : length);
        const transfer_config config{peripheral_address, memory_address, size_bits, transmit, circular, increment};
        if (dma_layout == serial_dma_layout::gpdma)
        {
            start_gpdma(config, {transfer, request, base, link_register, node});
        }
        else
        {
            start_legacy(config, dma_layout);
        }
        return status::ok;
    }
    /// @brief Returns the number of DMA items remaining in the current transfer.
    std::size_t remaining() const noexcept
    {
        return *this ? (stopped_count_valid ? stopped_count : (*count & 0xFFFFU)) /
                           (layout == serial_dma_layout::gpdma ? sample_bytes : 1U)
                     : 0U;
    }
};

/// @brief Builds a DMA resource description for a channel.
template<typename Channel, typename Controller>
serial_dma_resource channel_dma(Channel& channel, Controller& controller, unsigned index) noexcept
{
    if (!index || index > 8U)
    {
        return {};
    }
    const auto shift  = (index - 1U) * 4U;
    auto*      memory = [&]()
    {
        if constexpr (requires { channel.CMAR; })
        {
            return &channel.CMAR;
        }
        else
        {
            return &channel.CM0AR;
        }
    }();
    return {serial_dma_layout::channel, &channel.CCR, &channel.CNDTR, &channel.CPAR, memory, &controller.ISR,
            &controller.IFCR,           2U << shift,  4U << shift,    8U << shift};
}
/// @brief Returns the DMA resource associated with the stream.
template<typename Stream>
serial_dma_resource stream_dma(Stream& stream, volatile std::uint32_t& flags, volatile std::uint32_t& clear,
                               unsigned shift) noexcept
{
    if (shift != 0U && shift != 6U && shift != 16U && shift != 22U)
    {
        return {};
    }
    return {serial_dma_layout::stream,
            &stream.CR,
            &stream.NDTR,
            &stream.PAR,
            &stream.M0AR,
            &flags,
            &clear,
            0x20U << shift,
            0x10U << shift,
            0xDU << shift};
}
/// @brief Builds a DMA resource description for a GPDMA channel.
template<typename Channel>
serial_dma_resource gpdma(Channel& channel, serial_gpdma_node* node = nullptr) noexcept
{
    return {serial_dma_layout::gpdma,
            &channel.CCR,
            &channel.CBR1,
            &channel.CSAR,
            &channel.CDAR,
            &channel.CSR,
            &channel.CFCR,
            1U << 8U,
            1U << 9U,
            (1U << 10U) | (1U << 11U) | (1U << 12U) | (1U << 14U),
            &channel.CTR1,
            &channel.CTR2,
            &channel.CLBAR,
            &channel.CLLR,
            node};
}
}  // namespace microhal::backends::stm32::detail

#endif  // MICROHAL_BACKENDS_STM32_DMA_RESOURCE_HPP
