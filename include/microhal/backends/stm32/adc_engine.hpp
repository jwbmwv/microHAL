// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief STM32 ADC transfer engine and state.
 */
#pragma once

#ifndef MICROHAL_BACKENDS_STM32_ADC_ENGINE_HPP
#define MICROHAL_BACKENDS_STM32_ADC_ENGINE_HPP

#include "microhal/core/adc_types.hpp"
#include "microhal/core/traits.hpp"
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace microhal::backends::stm32::adc_detail
{
struct irq_guard
{
#if defined(__arm__) || defined(__thumb__)
    std::uint32_t mask;
    /// @brief Creates a guard for the current interrupt state.
    irq_guard() noexcept { asm volatile("mrs %0, primask\ncpsid i" : "=r"(mask)::"memory"); }
    /// @brief Releases resources owned by this guard when it is destroyed.
    ~irq_guard() { asm volatile("msr primask, %0" ::"r"(mask) : "memory"); }
#else
    /// @brief Creates a guard for the current interrupt state.
    irq_guard() noexcept = default;
#endif
};
struct transfer
{
    std::atomic<bool>               owned{false};
    std::atomic<dma_transfer_state> state{dma_transfer_state::idle};
    std::uint32_t                   generation{};
    bool                            dma{}, circular{}, blocks{};
    std::span<std::uint16_t>        buffer;
    void (*notify)(status, std::uint16_t, std::span<std::uint16_t>) noexcept {};
};
// Shared by every Config, callback, and backend that names the same physical ADC.
// The SDK callbacks share this peripheral state with
// the foreground driver.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
inline std::array<transfer, 6> transfers{};

/// @brief Implements the configured peripheral transfer engine.
template<typename Hardware>
struct engine
{
    /// @brief Returns the stored state associated with the configuration.
    template<typename C>
    static transfer& state() noexcept
    {
        static_assert(C::instance_index > 0 && C::instance_index < 6);
        return transfers[C::instance_index];
    }
    /// @brief Handles the backend callback.
    template<auto H, bool Stream = false>
    static void callback(status transfer, std::uint16_t sample, std::span<std::uint16_t> block) noexcept
    {
        if constexpr (Stream)
        {
            H(transfer, block);
        }
        else if constexpr (std::is_invocable_v<decltype(H), status, std::uint16_t>)
        {
            H(transfer, sample);
        }
        else if constexpr (std::is_invocable_v<decltype(H), status>)
        {
            H(transfer);
        }
        else if constexpr (std::is_invocable_v<decltype(H), std::uint16_t>)
        {
            if (transfer == status::ok)
            {
                H(sample);
            }
        }
        else
        {
            H();
        }
    }
    /// @brief Attempts to acquire the associated backend resource.
    template<typename C>
    static bool acquire() noexcept
    {
#if defined(__arm__) || defined(__thumb__)
        irq_guard guard;
        if (state<C>().owned.load(std::memory_order_acquire))
            return false;
        state<C>().owned.store(true, std::memory_order_release);
#else
        bool expected = false;
        if (!state<C>().owned.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
        {
            return false;
        }
#endif
        ++state<C>().generation;
        state<C>().state = dma_transfer_state::active;
        return true;
    }
    /// @brief Releases the associated backend resource.
    template<typename C>
    static status release(status transfer) noexcept
    {
        auto& transmitter  = state<C>();
        transmitter.notify = nullptr;
        transmitter.dma = transmitter.circular = transmitter.blocks = false;
        transmitter.buffer                                          = {};
        transmitter.state = transfer == status::ok ? dma_transfer_state::complete : dma_transfer_state::error;
        transmitter.owned.store(false, std::memory_order_release);
        return transfer;
    }
    /// @brief Initializes the configured backend resource.
    template<typename C>
    static status initialize() noexcept
    {
        [[maybe_unused]] irq_guard guard;
        if (!acquire<C>())
        {
            return status::busy;
        }
        auto transfer = Hardware::template initialize<C>();
        release<C>(transfer);
        if (transfer == status::ok)
        {
            state<C>().state = dma_transfer_state::idle;
        }
        return transfer;
    }
    /// @brief Stops the active peripheral operation.
    template<typename C>
    static status stop() noexcept
    {
        [[maybe_unused]] irq_guard guard;
        auto&                      transmitter = state<C>();
        if (!transmitter.owned.load(std::memory_order_acquire))
        {
            return status::ok;
        }
        const auto transfer = Hardware::template stop<C>(transmitter.dma);
        if (transfer != status::ok)
        {
            transmitter.state = dma_transfer_state::error;
            return transfer;
        }
        return release<C>(transfer);
    }
    /// @brief Attempts to cancel the active peripheral operation.
    template<typename C>
    static status abort() noexcept
    {
        [[maybe_unused]] irq_guard guard;
        auto                       callback = state<C>().notify;
        const bool                 active   = state<C>().owned.load(std::memory_order_acquire);
        auto                       transfer = stop<C>();
        state<C>().notify                   = nullptr;
        if (active)
        {
            state<C>().state = dma_transfer_state::error;
        }
        if (active && callback)
        {
            callback(status::error, 0, {});
        }
        return transfer;
    }
    /// @brief Queries the current or most recently completed transfer status.
    template<typename C>
    static result<dma_transfer_state> transfer_status() noexcept
    {
        return state<C>().state.load(std::memory_order_acquire);
    }
    /// @brief Performs a blocking read using the configured backend.
    template<typename C>
    static result<std::uint16_t> read_blocking(std::uint8_t channel) noexcept
    {
        if (!acquire<C>())
        {
            return status::busy;
        }
        auto transfer = Hardware::template configure<C>({&channel, 1}, false, false, false);
        if (transfer == status::ok)
        {
            transfer = Hardware::template start<C>();
        }
        if (transfer == status::ok)
        {
            transfer = Hardware::template wait<C>();
        }
        const auto sample  = transfer == status::ok ? Hardware::template sample<C>() : std::uint16_t{};
        const auto stopped = Hardware::template stop<C>(false);
        if (transfer == status::ok)
        {
            transfer = stopped;
        }
        if (stopped == status::ok)
        {
            release<C>(transfer);
        }
        else
        {
            state<C>().state = dma_transfer_state::error;
        }
        if (transfer != status::ok)
        {
            return transfer;
        }
        return sample;
    }
    /// @brief Starts continuous ADC conversions.
    template<typename C>
    static status start_continuous(std::span<const std::uint8_t> channels) noexcept
    {
        return begin<C>(channels, {}, true, false, false, nullptr);
    }
    /// @brief Starts one asynchronous ADC conversion.
    template<typename C, auto H>
    static status start_async(std::uint8_t channel) noexcept
    {
        return begin<C>({&channel, 1}, {}, false, false, true, callback<H>);
    }
    /// @brief Starts the DMA scan for the ADC.
    template<typename C, auto H>
    static status start_dma_scan(std::span<const std::uint8_t> channels, std::span<std::uint16_t> buffer) noexcept
    {
        return begin<C>(channels, buffer, false, true, false, callback<H>);
    }
    /// @brief Starts DMA streaming using the configured peripheral.
    template<typename C, auto H>
    static status start_dma_stream(std::span<const std::uint8_t> channels, std::span<std::uint16_t> buffer,
                                   bool circular = true) noexcept
    {
        return begin<C>(channels, buffer, circular, true, false, callback<H, true>, true, circular);
    }
    /// @brief Claims or begins the associated operation.
    template<typename C>
    static status begin(std::span<const std::uint8_t> channels, std::span<std::uint16_t> buffer, bool continuous,
                        bool dma, bool irq, void (*notify)(status, std::uint16_t, std::span<std::uint16_t>) noexcept,
                        bool blocks = false, bool circular = false) noexcept
    {
        [[maybe_unused]] irq_guard guard;
        if (channels.empty() || channels.size() > 32 || !channels.data())
        {
            return status::invalid_argument;
        }
        if (dma && (buffer.empty() || !buffer.data() || buffer.size() > 65535 ||
                    // The register interface encodes pointers
                    // as numeric addresses.
                    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
                    reinterpret_cast<std::uintptr_t>(buffer.data()) % alignof(std::uint16_t) != 0 ||
                    buffer.size() % channels.size() != 0 || (blocks && (buffer.size() % (2 * channels.size()) != 0))))
        {
            return status::invalid_argument;
        }
        if (!acquire<C>())
        {
            return status::busy;
        }
        auto& transmitter               = state<C>();
        transmitter.notify              = notify;
        transmitter.buffer              = buffer;
        transmitter.dma                 = dma;
        transmitter.circular            = circular;
        transmitter.blocks              = blocks;
        constexpr bool software_trigger = []
        {
            if constexpr (requires { C::trigger_edge; })
            {
                return C::trigger_edge == adc_trigger_edge::software;
            }
            else
            {
                return true;
            }
        }();
        const bool repeat            = software_trigger && (continuous || (dma && buffer.size() > channels.size()));
        auto       transfer          = Hardware::template configure<C>(channels, repeat, dma, irq);
        bool       dma_may_be_active = false;
        if (transfer == status::ok && dma)
        {
            transfer          = Hardware::template setup_dma<C>(buffer, circular, blocks);
            dma_may_be_active = transfer != status::unsupported;
        }
        if (transfer == status::ok)
        {
            transfer = Hardware::template start<C>();
        }
        if (transfer != status::ok)
        {
            const auto stopped = Hardware::template stop<C>(dma_may_be_active);
            if (stopped == status::ok)
            {
                release<C>(transfer);
            }
            else
            {
                transmitter.state  = dma_transfer_state::error;
                transmitter.notify = nullptr;
            }
        }
        return transfer;
    }
    /// @brief Attempts to stop the ADC transfer and reports an I/O error to its callback.
    template<typename C>
    static void fail() noexcept
    {
        auto       notify  = state<C>().notify;
        const auto stopped = Hardware::template stop<C>(state<C>().dma);
        if (stopped == status::ok)
        {
            release<C>(status::io_error);
        }
        else
        {
            state<C>().state  = dma_transfer_state::error;
            state<C>().notify = nullptr;
        }
        if (notify)
        {
            notify(status::io_error, 0, {});
        }
    }
    /// @brief Handles the interrupt for the ADC.
    template<typename C>
    static void handle_interrupt() noexcept
    {
        auto& transmitter = state<C>();
        if (!transmitter.owned.load(std::memory_order_acquire))
        {
            return;
        }
        if (transmitter.dma)
        {
            handle_dma_interrupt<C>();
            return;
        }
        if (Hardware::template error<C>())
        {
            fail<C>();
            return;
        }
        if (!transmitter.dma && transmitter.notify && Hardware::template ready<C>())
        {
            auto       notify   = transmitter.notify;
            const auto sample   = Hardware::template sample<C>();
            const auto transfer = Hardware::template stop<C>(false);
            if (transfer == status::ok)
            {
                release<C>(transfer);
            }
            else
            {
                transmitter.state  = dma_transfer_state::error;
                transmitter.notify = nullptr;
            }
            notify(transfer, sample, {});
        }
    }
    template<typename C>
    static void report_dma_blocks(unsigned flags) noexcept
    {
        auto&      transmitter = state<C>();
        const auto notify      = transmitter.notify;
        const auto buffer      = transmitter.buffer;
        const auto generation  = transmitter.generation;
        if (!transmitter.circular && (flags & 2U))
        {
            const auto transfer = Hardware::template stop<C>(true);
            if (transfer != status::ok)
            {
                transmitter.state  = dma_transfer_state::error;
                transmitter.notify = nullptr;
                if (notify)
                {
                    notify(transfer, 0, {});
                }
                return;
            }
            release<C>(transfer);
            if ((flags & 1U) && notify)
            {
                notify(status::ok, 0, buffer.first(buffer.size() / 2));
            }
            if (state<C>().generation == generation && notify)
            {
                notify(status::ok, 0, buffer.subspan(buffer.size() / 2));
            }
            return;
        }
        if ((flags & 1U) && notify)
        {
            notify(status::ok, 0, buffer.first(buffer.size() / 2));
        }
        // A callback is allowed to stop/abort the stream.
        if ((flags & 2U) && state<C>().owned.load(std::memory_order_acquire) && state<C>().generation == generation &&
            notify)
        {
            notify(status::ok, 0, buffer.subspan(buffer.size() / 2));
        }
    }
    /// @brief Handles the DMA interrupt for the ADC.
    template<typename C>
    static void handle_dma_interrupt() noexcept
    {
        auto& transmitter = state<C>();
        if (!transmitter.owned.load(std::memory_order_acquire) || !transmitter.dma)
        {
            return;
        }
        const unsigned flags = Hardware::template dma_flags<C>();
        std::atomic_thread_fence(std::memory_order_acquire);
        // Both circular events mean the producer has lapped the unserviced first half.
        if ((flags & 4U) || (transmitter.circular && (flags & 3U) == 3U) ||
            ((transmitter.circular || !(flags & 2U)) && Hardware::template error<C>()))
        {
            fail<C>();
            return;
        }
        auto       notify = transmitter.notify;
        const auto buffer = transmitter.buffer;
        if (transmitter.blocks)
        {
            report_dma_blocks<C>(flags);
        }
        else if (flags & 2U)
        {
            const auto transfer = Hardware::template stop<C>(true);
            if (transfer == status::ok)
            {
                release<C>(transfer);
            }
            else
            {
                transmitter.state  = dma_transfer_state::error;
                transmitter.notify = nullptr;
            }
            if (notify)
            {
                notify(transfer, 0, buffer);
            }
        }
    }
};
}  // namespace microhal::backends::stm32::adc_detail

#endif  // MICROHAL_BACKENDS_STM32_ADC_ENGINE_HPP
