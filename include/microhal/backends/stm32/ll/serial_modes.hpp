// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief STM32 low-level serial transfer-mode implementations.
 */
#pragma once

#ifndef MICROHAL_BACKENDS_STM32_LL_SERIAL_MODES_HPP
#define MICROHAL_BACKENDS_STM32_LL_SERIAL_MODES_HPP

#include "microhal/backends/stm32/dma_resource.hpp"
#include "microhal/core/traits.hpp"
#include <atomic>
#include <type_traits>

namespace microhal::backends::stm32::ll
{
// Board code supplies clocks, pins, IRQ routing and DMA request selection, not transfer callbacks.
/// @brief Selects the low-level serial binding for the configuration.
template<peripheral_kind Kind, std::uint32_t Instance>
struct serial_binding
{
};

using detail::channel_dma;
using detail::gpdma;
using detail::serial_dma_layout;
using detail::serial_dma_resource;
using detail::serial_gpdma_node;
using detail::stream_dma;

struct serial_guard
{
    serial_guard(const serial_guard&)            = delete;
    serial_guard& operator=(const serial_guard&) = delete;
    serial_guard(serial_guard&&)                 = delete;
    serial_guard& operator=(serial_guard&&)      = delete;

#if defined(__arm__) || defined(__thumb__)
    std::uint32_t mask{};
    /// @brief Creates a guard for the current interrupt state.
    serial_guard() noexcept { __asm volatile("mrs %0, primask\ncpsid i" : "=r"(mask)::"memory"); }
    /// @brief Releases resources owned by this guard when it is destroyed.
    ~serial_guard() { __asm volatile("msr primask, %0" ::"r"(mask) : "memory"); }
#else
    /// @brief Creates a guard for the current interrupt state.
    serial_guard() noexcept = default;
    /// @brief Performs no operation in this backend configuration.
    ~serial_guard() {}
#endif
};

/// @brief Returns the identity of the selected serial resource.
template<typename Config>
consteval std::uint32_t serial_identity() noexcept
{
    if constexpr (requires { Config::instance_index; })
    {
        return Config::instance_index;
    }
    else if constexpr (requires { Config::base_address; })
    {
        return static_cast<std::uint32_t>(Config::base_address);
    }
    else if constexpr (requires { Config::binding::base_address; })
    {
        return static_cast<std::uint32_t>(Config::binding::base_address);
    }
    else
    {
        static_assert(dependent_false_v<Config>, "STM32 LL serial requires an instance index or register binding");
    }
}
/// @brief Names the board binding used by the serial backend.
template<peripheral_kind Kind, typename Config>
using serial_board = serial_binding<Kind, serial_identity<Config>()>;
/// @brief Selects the DMA resource for the serial transfer.
template<peripheral_kind Kind, typename Config>
serial_dma_resource serial_dma(const bool is_transmit) noexcept
{
    using board = serial_board<Kind, Config>;
    if (is_transmit)
    {
        if constexpr (requires { board::tx_dma(); })
        {
            return board::tx_dma();
        }
        else if constexpr (requires { Config::binding::tx_dma(); })
        {
            return Config::binding::tx_dma();
        }
    }
    else
    {
        if constexpr (requires { board::rx_dma(); })
        {
            return board::rx_dma();
        }
        else if constexpr (requires { Config::binding::rx_dma(); })
        {
            return Config::binding::rx_dma();
        }
    }
    return {};
}
/// @brief Returns the serial clock selected by the configuration.
template<peripheral_kind Kind, typename Config>
std::uint32_t serial_clock() noexcept
{
    if constexpr (requires { serial_board<Kind, Config>::source_clock_hz(); })
    {
        return serial_board<Kind, Config>::source_clock_hz();
    }
    else if constexpr (requires { Config::source_clock_hz; })
    {
        return Config::source_clock_hz;
    }
    else if constexpr (requires { Config::binding::source_clock_hz(); })
    {
        return Config::binding::source_clock_hz();
    }
    else
    {
        return 0U;
    }
}
/// @brief Reports whether the serial binding provides a time source.
template<peripheral_kind Kind, typename Config>
constexpr bool serial_has_time =
    requires { serial_board<Kind, Config>::now_ms(); } || requires { Config::binding::now_ms(); };
/// @brief Returns the current time used by the serial backend.
template<peripheral_kind Kind, typename Config>
std::uint32_t serial_now() noexcept
{
    if constexpr (requires { serial_board<Kind, Config>::now_ms(); })
    {
        return serial_board<Kind, Config>::now_ms();
    }
    else if constexpr (requires { Config::binding::now_ms(); })
    {
        return Config::binding::now_ms();
    }
    else
    {
        return 0U;
    }
}
/// @brief Reports whether the serial configuration selects slave mode.
template<typename Config>
constexpr bool serial_slave()
{
    if constexpr (requires { Config::is_slave; })
    {
        return Config::is_slave;
    }
    else
    {
        return false;
    }
}
/// @brief Returns the serial timeout selected by the configuration.
template<typename Config>
constexpr std::uint32_t serial_timeout()
{
    if constexpr (requires { Config::timeout_ms; })
    {
        return Config::timeout_ms;
    }
    else
    {
        return 1000U;
    }
}
/// @brief Returns the serial instance selected by the configuration.
template<peripheral_kind Kind, typename Peripheral, typename Config>
Peripheral* serial_instance() noexcept
{
    if constexpr (requires { Config::instance(); })
    {
        return Config::instance();
    }
    else if constexpr (requires { Config::base_address; })
    {
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<Peripheral*>(Config::base_address);
    }
    else if constexpr (requires { Config::binding::base_address; })
    {
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<Peripheral*>(Config::binding::base_address);
    }
    else if constexpr (requires { serial_board<Kind, Config>::instance(); })
    {
        return serial_board<Kind, Config>::instance();
    }
    else if constexpr (requires { serial_board<Kind, Config>::base_address; })
    {
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<Peripheral*>(serial_board<Kind, Config>::base_address);
    }
    else
    {
        static_assert(dependent_false_v<Config>, "STM32 LL serial requires a board peripheral register binding");
    }
}
/// @brief Completes the active serial operation.
template<auto Handler>
void serial_complete(const status value) noexcept
{
    if constexpr (requires { Handler(value); })
    {
        Handler(value);
    }
    else if constexpr (requires { Handler(); })
    {
        Handler();
    }
}

struct bus_dma_resources
{
    serial_dma_resource tx{}, rx{};
};

template<peripheral_kind Kind>
struct serial_operation
{
    std::atomic<bool>             active{false};
    std::atomic<status>           result{status::ok};
    std::span<const std::uint8_t> tx;
    std::span<std::uint8_t>       rx;
    std::size_t                   written{}, received{}, reported{};
    std::uint32_t                 started{}, generation{};
    std::uint16_t                 address{};
    std::uint8_t                  address_stage{};
    std::uint8_t                  dummy{Kind == peripheral_kind::spi ? 0xFFU : 0U};
    bool                          idle{}, circular{}, addressed{}, reading{}, repeated{}, tx_done{}, rx_done{};
    void (*completion)(status) noexcept {};
    void (*data_completion)(status, std::span<std::uint8_t>) noexcept {};
    using dma_type = std::conditional_t<Kind == peripheral_kind::uart, serial_dma_resource, bus_dma_resources>;
    dma_type* dma{};

    /// @brief Attempts to claim the associated backend resource.
    bool claim(const serial_guard& /*unused*/) noexcept
    {
#if defined(__arm__) || defined(__thumb__)
        if (active.load(std::memory_order_relaxed))
            return false;
        active.store(true, std::memory_order_relaxed);
        return true;
#else
        return !active.exchange(true, std::memory_order_acquire);
#endif
    }
    /// @brief Resets the associated backend state.
    void reset() noexcept
    {
        ++generation;
        tx      = {};
        rx      = {};
        written = received = reported = 0U;
        idle = circular = addressed = reading = repeated = tx_done = rx_done = false;
        address_stage                                                        = 0U;
        completion                                                           = nullptr;
        data_completion                                                      = nullptr;
        dma                                                                  = nullptr;
        result.store(status::busy, std::memory_order_relaxed);
    }
    /// @brief Stops the DMA for the serial transfer.
    [[nodiscard]] bool stop_dma() const noexcept
    {
        if (!dma)
        {
            return true;
        }
        if constexpr (Kind == peripheral_kind::uart)
        {
            return dma->stop();
        }
        else
        {
            const bool tx_stopped = dma->tx.stop();
            const bool rx_stopped = dma->rx.stop();
            return tx_stopped && rx_stopped;
        }
    }
    /// @brief Completes the current operation and updates its state.
    void finish(const status value, const std::size_t count = 0U) noexcept
    {
        const auto callback      = completion;
        const auto data_callback = data_completion;
        const auto data = value == status::ok ? rx.subspan(reported, count - reported) : std::span<std::uint8_t>{};
        result.store(value, std::memory_order_release);
        tx              = {};
        rx              = {};
        completion      = nullptr;
        data_completion = nullptr;
        active.store(false, std::memory_order_release);
        if (callback != nullptr)
        {
            callback(value);
        }
        if (data_callback != nullptr)
        {
            data_callback(value, data);
        }
    }
};
/// @brief Stores the state of a configured serial transfer.
template<peripheral_kind Kind, std::uint32_t Instance>
struct serial_storage
{
    static inline serial_operation<Kind> bus{}, transmit{}, receive{};
    // Ownership is shared across modes. Only DMA submissions instantiate the register descriptors.
    static inline bus_dma_resources   bus_dma{};
    static inline serial_dma_resource tx_dma{}, rx_dma{};
};

/// @brief Implements native serial transfers for a peripheral kind.
template<peripheral_kind Kind>
struct native_serial_engine;

#if defined(USART_CR1_UE)
/// @brief Implements native serial transfers for a peripheral kind.
template<>
struct native_serial_engine<peripheral_kind::uart>
{
    /// @brief Returns the transmit state for the selected transfer.
    template<typename C>
    static auto& tx()
    {
        return serial_storage<peripheral_kind::uart, serial_identity<C>()>::transmit;
    }
    /// @brief Returns the receive state for the selected transfer.
    template<typename C>
    static auto& rx()
    {
        return serial_storage<peripheral_kind::uart, serial_identity<C>()>::receive;
    }
    /// @brief Returns the device selected by the configuration.
    template<typename C>
    static auto* device()
    {
        return serial_instance<peripheral_kind::uart, USART_TypeDef, C>();
    }
    /// @brief Initializes the configured backend resource.
    template<typename C>
    static status initialize() noexcept
    {
        serial_guard guard;
        if (tx<C>().active || rx<C>().active)
        {
            return status::busy;
        }
        auto*      peripheral = device<C>();
        const auto clock      = serial_clock<peripheral_kind::uart, C>();
        if (!clock)
        {
            return status::unsupported;
        }
        if (C::stop_bits != uart_stop_bits::one && C::stop_bits != uart_stop_bits::two)
        {
            return status::unsupported;
        }
        bool low_power = false;
#if defined(LPUART1_BASE)
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        low_power = reinterpret_cast<std::uintptr_t>(peripheral) == LPUART1_BASE;
#endif
#if defined(LPUART2_BASE)
        low_power = low_power || reinterpret_cast<std::uintptr_t>(peripheral) == LPUART2_BASE;
#endif
        if constexpr (requires { C::require_lpuart; })
        {
            if (C::require_lpuart && !low_power)
            {
                return status::unsupported;
            }
        }
#if !defined(USART_CR1_FIFOEN)
        if constexpr (requires { C::require_fifo; })
        {
            if (C::require_fifo)
            {
                return status::unsupported;
            }
        }
#endif
        if (C::baud_rate == 0U)
        {
            return status::invalid_argument;
        }
        const auto divider = low_power ? (static_cast<std::uint64_t>(clock) * 256U + C::baud_rate / 2U) / C::baud_rate
                                       : (clock + C::baud_rate / 2U) / C::baud_rate;
        if (low_power ? divider < 0x300U || divider > 0xFFFFFU : divider < 16U || divider > 65535U)
        {
            return status::invalid_argument;
        }
        peripheral->CR1 = 0U;
        peripheral->CR2 = (C::stop_bits == uart_stop_bits::two ? USART_CR2_STOP_1 : 0U);
        peripheral->CR3 = 0U;
        peripheral->BRR = static_cast<std::uint32_t>(divider);
#if defined(USART_PRESC_PRESCALER)
        peripheral->PRESC = 0U;
#endif
        // Byte payloads retain eight data bits when parity is enabled.
        peripheral->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE |
                          (C::parity == uart_parity::none
                               ? 0U
                               : USART_CR1_PCE | USART_CR1_M | (C::parity == uart_parity::odd ? USART_CR1_PS : 0U));
#if defined(USART_CR1_FIFOEN)
        if constexpr (requires { C::require_fifo; })
            if (C::require_fifo)
                peripheral->CR1 = peripheral->CR1 | USART_CR1_FIFOEN;
#endif
        return status::ok;
    }
    /// @brief Returns the flags associated with the selected transfer.
    static volatile std::uint32_t& flags(USART_TypeDef* peripheral) noexcept
    {
#if defined(USART_ISR_RXNE) || defined(USART_ISR_RXNE_RXFNE)
        return peripheral->ISR;
#else
        return peripheral->SR;
#endif
    }
    /// @brief Returns the peripheral data-register address used by DMA.
    static std::uintptr_t data_address(USART_TypeDef* peripheral, bool transmit) noexcept
    {
#if defined(USART_ISR_RXNE) || defined(USART_ISR_RXNE_RXFNE)
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<std::uintptr_t>(transmit ? &peripheral->TDR : &peripheral->RDR);
#else
        (void)transmit;
        return reinterpret_cast<std::uintptr_t>(&peripheral->DR);
#endif
    }
    /// @brief Clears the flags for the UART peripheral.
    static void clear_flags(USART_TypeDef* peripheral, const std::uint32_t mask) noexcept
    {
#if defined(USART_ICR_IDLECF)
        peripheral->ICR = mask;
#else
        const volatile auto sr = peripheral->SR;
        const volatile auto dr = peripheral->DR;
        (void)sr;
        (void)dr;
        (void)mask;
#endif
    }
    /// @brief Disables the selected backend resource.
    template<typename C>
    static void disable(const bool transmit) noexcept
    {
        auto* peripheral = device<C>();
        peripheral->CR1  = peripheral->CR1 & ~(transmit ? ((1U << 7U) | USART_CR1_TCIE)
                                                        : ((1U << 5U) | USART_CR1_IDLEIE | USART_CR1_PEIE));
        peripheral->CR3  = peripheral->CR3 & ~(transmit ? USART_CR3_DMAT : USART_CR3_DMAR);
        if (transmit ? !rx<C>().active : !tx<C>().active)
        {
            peripheral->CR3 = peripheral->CR3 & ~USART_CR3_EIE;
        }
    }
    /// @brief Cancels the active transfer and updates its completion state.
    template<typename C>
    static status cancel(const bool transmit, const status reason) noexcept
    {
        serial_guard guard;
        auto&        session = transmit ? tx<C>() : rx<C>();
        if (!session.active)
        {
            return status::ok;
        }
        disable<C>(transmit);
        if (!session.stop_dma())
        {
            session.result = status::io_error;
            return status::io_error;
        }
        session.finish(reason);
        return status::ok;
    }
    /// @brief Attempts to abort the transmit for the UART peripheral.
    template<typename C>
    static status abort_tx() noexcept
    {
        return cancel<C>(true, status::error);
    }
    /// @brief Attempts to abort the receive for the UART peripheral.
    template<typename C>
    static status abort_rx() noexcept
    {
        return cancel<C>(false, status::error);
    }
    /// @brief Attempts to cancel the active peripheral operation.
    template<typename C>
    static status abort() noexcept
    {
        const auto first  = abort_tx<C>();
        const auto second = abort_rx<C>();
        return first == status::ok ? second : first;
    }
    template<typename C>
    static status arm_uart_dma(std::span<const std::uint8_t> output, std::span<std::uint8_t> input,
                               bool circular) noexcept
    {
        const bool transmit   = !output.empty();
        auto&      session    = transmit ? tx<C>() : rx<C>();
        const auto size       = transmit ? output.size() : input.size();
        auto*      peripheral = device<C>();
        using storage         = serial_storage<peripheral_kind::uart, serial_identity<C>()>;
        auto& resource        = transmit ? storage::tx_dma : storage::rx_dma;
        resource              = serial_dma<peripheral_kind::uart, C>(transmit);
        auto& opposite        = transmit ? rx<C>() : tx<C>();
        if (opposite.active && opposite.dma && resource && resource.control == opposite.dma->control)
        {
            session.completion      = nullptr;
            session.data_completion = nullptr;
            session.finish(status::invalid_argument);
            return status::invalid_argument;
        }
        session.dma       = &resource;
        const auto result = resource.start(data_address(peripheral, transmit),
                                           // The register
                                           // interface encodes pointers as numeric addresses.
                                           // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
                                           reinterpret_cast<std::uintptr_t>(transmit ? output.data() : input.data()),
                                           size, transmit, circular);
        if (result != status::ok)
        {
            session.completion      = nullptr;
            session.data_completion = nullptr;
            if (session.stop_dma())
            {
                session.finish(result);
            }
            else
            {
                session.result = status::io_error;
            }
            return result;
        }
        peripheral->CR3 = peripheral->CR3 | (transmit ? USART_CR3_DMAT : USART_CR3_DMAR);
        return status::ok;
    }
    /// @brief Submits the configured transfer to the backend driver.
    template<typename C, auto H>
    static status submit(std::span<const std::uint8_t> output, std::span<std::uint8_t> input, bool to_idle = false,
                         bool circular = false) noexcept
    {
        const bool transmit = !output.empty();
        auto&      session  = transmit ? tx<C>() : rx<C>();
        const auto size     = transmit ? output.size() : input.size();
        if (!size || size > 65535U || (circular && (size < 2U || size % 2U)))
        {
            return status::invalid_argument;
        }
        constexpr auto mode = configured_transfer_mode<C>();
        if (circular && mode != transfer_mode::dma)
        {
            return status::unsupported;
        }
        if constexpr (mode == transfer_mode::polled || std::is_same_v<decltype(H), std::nullptr_t>)
        {
            if constexpr (!serial_has_time<peripheral_kind::uart, C>)
            {
                return status::unsupported;
            }
        }
        serial_guard guard;
        if (!session.claim(guard))
        {
            return status::busy;
        }
        session.reset();
        session.tx       = output;
        session.rx       = input;
        session.idle     = to_idle;
        session.circular = circular;
        session.started  = serial_now<peripheral_kind::uart, C>();
        if constexpr (requires { H(status::ok, input); })
        {
            session.data_completion = [](status result_status, std::span<std::uint8_t> data) noexcept
            { H(result_status, data); };
        }
        else if constexpr (!std::is_same_v<decltype(H), std::nullptr_t>)
        {
            session.completion = serial_complete<H>;
        }
        auto* peripheral = device<C>();
        if constexpr (mode == transfer_mode::dma)
        {
            if (const auto result = arm_uart_dma<C>(output, input, circular); result != status::ok)
            {
                return result;
            }
        }
        else
        {
            peripheral->CR1 = peripheral->CR1 | (transmit ? (1U << 7U) : (1U << 5U) | USART_CR1_PEIE);
        }
        if (to_idle || circular)
        {
            clear_flags(peripheral, 1U << 4U);
            peripheral->CR1 = peripheral->CR1 | USART_CR1_IDLEIE;
        }
        peripheral->CR3 = peripheral->CR3 | USART_CR3_EIE;
        return status::ok;
    }
    /// @brief Checks the deadline for the active operation.
    template<typename C>
    static void check_deadline(serial_operation<peripheral_kind::uart>& session, const bool transmit) noexcept
    {
        if constexpr (serial_has_time<peripheral_kind::uart, C>)
        {
            if (session.active && !session.circular &&
                static_cast<std::uint32_t>(serial_now<peripheral_kind::uart, C>() - session.started) >=
                    serial_timeout<C>())
            {
                (void)cancel<C>(transmit, status::timeout);
            }
        }
    }
    /// @brief Queries the current or most recently completed transmit status.
    template<typename C>
    static status tx_status() noexcept
    {
        check_deadline<C>(tx<C>(), true);
        return tx<C>().result.load(std::memory_order_acquire);
    }
    /// @brief Queries the current or most recently completed receive status.
    template<typename C>
    static status rx_status() noexcept
    {
        check_deadline<C>(rx<C>(), false);
        return rx<C>().result.load(std::memory_order_acquire);
    }
    /// @brief Queries the current or most recently completed transfer status.
    template<typename C>
    static status transfer_status() noexcept
    {
        const auto first  = tx_status<C>();
        const auto second = rx_status<C>();
        if (first == status::busy || second == status::busy)
        {
            return status::busy;
        }
        return first == status::ok ? second : first;
    }
    /// @brief Reports newly received UART bytes through the data-completion callback.
    template<typename C>
    static void report(const std::size_t end) noexcept
    {
        auto& session = rx<C>();
        if (end > session.reported)
        {
            auto data        = session.rx.subspan(session.reported, end - session.reported);
            session.reported = end;
            if (session.data_completion)
            {
                session.data_completion(status::ok, data);
            }
        }
    }
    template<typename C>
    static void service_dma_direction(auto* session, bool transmit) noexcept
    {
        if (!session->active || !session->dma)
        {
            return;
        }

        const auto  generation    = session->generation;
        const auto& resource      = *session->dma;
        const auto  pending_flags = *resource.flags;
        *resource.clear           = pending_flags & (resource.complete_mask | resource.half_mask | resource.error_mask);
        if (pending_flags & resource.error_mask)
        {
            (void)cancel<C>(transmit, status::io_error);
            return;
        }
        if (!transmit && session->circular)
        {
            if (pending_flags & resource.half_mask)
            {
                report<C>(session->rx.size() / 2U);
            }
            if (!session->active || session->generation != generation)
            {
                return;
            }
            if (pending_flags & resource.complete_mask)
            {
                report<C>(session->rx.size());
                if (session->active && session->generation == generation)
                {
                    session->reported = 0U;
                }
            }
        }
        else if (pending_flags & resource.complete_mask)
        {
            if (!resource.stop())
            {
                session->result = status::io_error;
                return;
            }
            if (transmit)
            {
                p_disable_dma_tx<C>();
                device<C>()->CR1 = device<C>()->CR1 | USART_CR1_TCIE;
            }
            else
            {
                disable<C>(false);
                session->finish(status::ok, session->rx.size());
            }
        }
    }
    /// @brief Handles the DMA interrupt for the UART peripheral.
    template<typename C>
    static status handle_dma_interrupt() noexcept
    {
        serial_guard guard;
        auto&        receiver    = rx<C>();
        auto&        transmitter = tx<C>();
        for (auto* session : {&transmitter, &receiver})
        {
            service_dma_direction<C>(session, session == &transmitter);
        }
        return transfer_status<C>();
    }
    /// @brief Disables transmit DMA for the selected peripheral.
    template<typename C>
    static void p_disable_dma_tx() noexcept
    {
        device<C>()->CR3 = device<C>()->CR3 & ~USART_CR3_DMAT;
    }
    template<typename C>
    static void finish_idle_receive() noexcept
    {
        auto& receiver = rx<C>();
        if (receiver.dma)
        {
            if (receiver.circular)
            {
                report<C>(receiver.rx.size() - receiver.dma->remaining());
            }
            else
            {
                disable<C>(false);
                if (receiver.stop_dma())
                {
                    receiver.finish(status::ok, receiver.rx.size() - receiver.dma->remaining());
                }
                else
                {
                    receiver.result = status::io_error;
                }
            }
        }
        else
        {
            disable<C>(false);
            receiver.finish(status::ok, receiver.received);
        }
    }
    /// @brief Handles the interrupt for the UART peripheral.
    template<typename C>
    static status handle_interrupt() noexcept
    {
        serial_guard guard;
        auto*        peripheral          = device<C>();
        auto&        current_transmitter = tx<C>();
        auto&        receiver            = rx<C>();
        auto         pending_flags       = flags(peripheral);
        if (pending_flags & 0xFU)
        {
            clear_flags(peripheral, pending_flags & 0xFU);
            // Receiver errors must not cancel an independently owned transmitter.
            if (receiver.active)
            {
                (void)cancel<C>(false, status::io_error);
            }
        }
        if (receiver.active && !receiver.dma && (pending_flags & (1U << 5U)))
        {
            // The register interface
            // encodes pointers as numeric addresses.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
            receiver.rx[receiver.received++] =
                *reinterpret_cast<volatile std::uint8_t*>(data_address(peripheral, false));
            if (receiver.received == receiver.rx.size())
            {
                disable<C>(false);
                receiver.finish(status::ok, receiver.received);
            }
        }
        if (receiver.active && (receiver.idle || receiver.circular) && (pending_flags & (1U << 4U)))
        {
            clear_flags(peripheral, 1U << 4U);
            finish_idle_receive<C>();
        }
        if (current_transmitter.active && !current_transmitter.dma && (pending_flags & (1U << 7U)) &&
            current_transmitter.written < current_transmitter.tx.size())
        {
            // The register interface
            // encodes pointers as numeric addresses.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
            *reinterpret_cast<volatile std::uint8_t*>(data_address(peripheral, true)) =
                current_transmitter.tx[current_transmitter.written++];
            if (current_transmitter.written == current_transmitter.tx.size())
            {
                peripheral->CR1 = (peripheral->CR1 & ~(1U << 7U)) | USART_CR1_TCIE;
            }
            // The sampled TC predates the last write.
            pending_flags = pending_flags & ~(1U << 6U);
        }
        if (current_transmitter.active && (peripheral->CR1 & USART_CR1_TCIE) && (pending_flags & (1U << 6U)))
        {
#if defined(USART_ICR_TCCF)
            peripheral->ICR = USART_ICR_TCCF;
#endif
            disable<C>(true);
            current_transmitter.finish(status::ok);
        }
        return transfer_status<C>();
    }
    /// @brief Writes data using the configured backend.
    template<typename C, auto H>
    static status write(std::span<const std::uint8_t> data, std::uint16_t /*unused*/ = 0U) noexcept
    {
        auto           value = submit<C, H>(data, {});
        constexpr bool blocking =
            configured_transfer_mode<C>() == transfer_mode::polled || std::is_same_v<decltype(H), std::nullptr_t>;
        if constexpr (blocking)
        {
            while (value == status::ok && tx<C>().active.load(std::memory_order_acquire) &&
                   tx<C>().result.load(std::memory_order_acquire) == status::busy)
            {
                if constexpr (configured_transfer_mode<C>() == transfer_mode::dma)
                {
                    (void)handle_dma_interrupt<C>();
                }
                (void)handle_interrupt<C>();
            }
        }
        return value == status::ok && blocking ? tx<C>().result.load(std::memory_order_acquire) : value;
    }
    /// @brief Reads data using the configured backend.
    template<typename C, auto H>
    static status read(std::span<std::uint8_t> data, std::uint16_t /*unused*/ = 0U) noexcept
    {
        auto           value = submit<C, H>({}, data);
        constexpr bool blocking =
            configured_transfer_mode<C>() == transfer_mode::polled || std::is_same_v<decltype(H), std::nullptr_t>;
        if constexpr (blocking)
        {
            while (value == status::ok && rx<C>().active.load(std::memory_order_acquire) &&
                   rx<C>().result.load(std::memory_order_acquire) == status::busy)
            {
                if constexpr (configured_transfer_mode<C>() == transfer_mode::dma)
                {
                    (void)handle_dma_interrupt<C>();
                }
                (void)handle_interrupt<C>();
            }
        }
        return value == status::ok && blocking ? rx<C>().result.load(std::memory_order_acquire) : value;
    }
    /// @brief Starts UART reception until the buffer fills or the line becomes idle.
    template<typename C, auto H>
    static status start_receive_to_idle(std::span<std::uint8_t> data) noexcept
    {
        if constexpr (configured_transfer_mode<C>() == transfer_mode::polled)
        {
            return status::unsupported;
        }
        else
        {
            return submit<C, H>({}, data, true);
        }
    }
    /// @brief Starts continuous reception into a circular buffer.
    template<typename C, auto H>
    static status start_circular_rx(std::span<std::uint8_t> data) noexcept
    {
        return submit<C, H>({}, data, true, true);
    }
};
#endif
/// @brief Implements native bus transfers for the selected configuration.
template<peripheral_kind Kind>
struct native_bus_engine
{
    using hardware = native_serial_engine<Kind>;
    /// @brief Stops the hardware for the serial transfer.
    template<typename C>
    static bool stop_hardware(const bool reset = true) noexcept
    {
        if constexpr (std::is_same_v<decltype(hardware::template stop<C>(reset)), bool>)
        {
            return hardware::template stop<C>(reset);
        }
        else
        {
            hardware::template stop<C>(reset);
            return true;
        }
    }
    /// @brief Returns the stored state associated with the configuration.
    template<typename C>
    static auto& state()
    {
        return serial_storage<Kind, serial_identity<C>()>::bus;
    }
    /// @brief Initializes the configured backend resource.
    template<typename C>
    static status initialize() noexcept
    {
        serial_guard guard;
        if (state<C>().active)
        {
            return status::busy;
        }
        return hardware::template setup<C>();
    }
    /// @brief Cancels the active transfer and updates its completion state.
    template<typename C>
    static status cancel(const status reason) noexcept
    {
        serial_guard guard;
        auto&        session = state<C>();
        if (!session.active)
        {
            return status::ok;
        }
        const bool idle = stop_hardware<C>();
        if (!session.stop_dma() || !idle)
        {
            session.result = status::io_error;
            return status::io_error;
        }
        session.finish(reason);
        return status::ok;
    }
    /// @brief Attempts to cancel the active peripheral operation.
    template<typename C>
    static status abort() noexcept
    {
        return cancel<C>(status::error);
    }
    /// @brief Queries the current or most recently completed transfer status.
    template<typename C>
    static status transfer_status() noexcept
    {
        auto& session = state<C>();
        if constexpr (serial_has_time<Kind, C>)
        {
            if (session.active &&
                static_cast<std::uint32_t>(serial_now<Kind, C>() - session.started) >= serial_timeout<C>())
            {
                (void)cancel<C>(status::timeout);
            }
        }
        return session.result.load(std::memory_order_acquire);
    }
    /// @brief Completes the active transfer and updates its state.
    template<typename C>
    static status complete(const status value) noexcept
    {
        auto&      session = state<C>();
        const bool idle    = stop_hardware<C>(value != status::ok);
        if (!session.stop_dma() || !idle)
        {
            session.result = status::io_error;
            return status::io_error;
        }
        session.finish(value);
        return value;
    }
    template<typename C>
    static status validate_transfer(std::span<const std::uint8_t> transmit_buffer,
                                    std::span<std::uint8_t> receive_buffer, [[maybe_unused]] std::uint16_t address,
                                    bool probe) noexcept
    {
        if ((!probe && transmit_buffer.empty() && receive_buffer.empty()) || transmit_buffer.size() > 65535U ||
            receive_buffer.size() > 65535U)
        {
            return status::invalid_argument;
        }
        if constexpr (Kind == peripheral_kind::spi)
        {
            if (!transmit_buffer.empty() && !receive_buffer.empty() && transmit_buffer.size() != receive_buffer.size())
            {
                return status::invalid_argument;
            }
        }
        if constexpr (Kind == peripheral_kind::i2c)
        {
            if (address > (C::address_mode == i2c_address_mode::seven_bit ? 127U : 1023U))
            {
                return status::invalid_argument;
            }
        }
        return status::ok;
    }
    /// @brief Submits the configured transfer to the backend driver.
    template<typename C, auto H>
    static status submit(std::span<const std::uint8_t> transmit_buffer, std::span<std::uint8_t> receive_buffer,
                         std::uint16_t address = 0U, bool repeated = false, bool probe = false) noexcept
    {
        if (const auto result = validate_transfer<C>(transmit_buffer, receive_buffer, address, probe);
            result != status::ok)
        {
            return result;
        }
        constexpr bool blocking =
            configured_transfer_mode<C>() == transfer_mode::polled || std::is_same_v<decltype(H), std::nullptr_t>;
        if constexpr (blocking)
        {
            if constexpr (!serial_has_time<Kind, C>)
            {
                return status::unsupported;
            }
        }
        status value{status::busy};
        {
            serial_guard guard;
            auto&        session = state<C>();
            if (!session.claim(guard))
            {
                return status::busy;
            }
            session.reset();
            session.tx       = transmit_buffer;
            session.rx       = receive_buffer;
            session.address  = address;
            session.repeated = repeated;
            if constexpr (configured_transfer_mode<C>() == transfer_mode::dma)
            {
                session.dma  = &serial_storage<Kind, serial_identity<C>()>::bus_dma;
                *session.dma = {};
            }
            session.started = serial_now<Kind, C>();
            if constexpr (!std::is_same_v<decltype(H), std::nullptr_t>)
            {
                session.completion = serial_complete<H>;
            }
            value = hardware::template start<C>();
            if (value != status::ok)
            {
                session.completion = nullptr;
                // A failed rollback retains ownership until a later abort can stop DMA.
                if (session.stop_dma())
                {
                    session.finish(value);
                }
                else
                {
                    session.result = status::io_error;
                }
                return value;
            }
        }
        if constexpr (blocking)
        {
            while (state<C>().active.load(std::memory_order_acquire) &&
                   state<C>().result.load(std::memory_order_acquire) == status::busy)
            {
                if constexpr (configured_transfer_mode<C>() == transfer_mode::dma)
                {
                    (void)handle_dma_interrupt<C>();
                }
                (void)handle_interrupt<C>();
            }
            return state<C>().result.load(std::memory_order_acquire);
        }
        return value;
    }
    /// @brief Writes data using the configured backend.
    template<typename C, auto H>
    static status write(std::span<const std::uint8_t> transmit_buffer, std::uint16_t first = 0U) noexcept
    {
        return submit<C, H>(transmit_buffer, {}, first);
    }
    /// @brief Reads data using the configured backend.
    template<typename C, auto H>
    static status read(std::span<std::uint8_t> receive_buffer, std::uint16_t first = 0U) noexcept
    {
        return submit<C, H>({}, receive_buffer, first);
    }
    /// @brief Transfers data using the configured peripheral.
    template<typename C, auto H>
    static status transfer(std::span<const std::uint8_t> transmit_buffer,
                           std::span<std::uint8_t>       receive_buffer) noexcept
    {
        return submit<C, H>(transmit_buffer, receive_buffer);
    }
    /// @brief Starts a write followed by a read using the configured backend.
    template<typename C, auto H>
    static status write_read(std::span<const std::uint8_t> transmit_buffer, std::span<std::uint8_t> receive_buffer,
                             std::uint16_t first) noexcept
    {
        if (transmit_buffer.empty() || receive_buffer.empty())
        {
            return status::invalid_argument;
        }
        return submit<C, H>(transmit_buffer, receive_buffer, first, true);
    }
    /// @brief Probes the addressed device.
    template<typename C>
    static status probe(std::uint16_t address) noexcept
    {
        if constexpr (serial_slave<C>())
        {
            return status::unsupported;
        }
        else
        {
            return submit<C, nullptr>({}, {}, address, false, true);
        }
    }
    /// @brief Handles the interrupt for the serial transfer.
    template<typename C>
    static status handle_interrupt() noexcept
    {
        serial_guard guard;
        if (state<C>().active)
        {
            hardware::template service<C>();
        }
        return transfer_status<C>();
    }
    /// @brief Handles the DMA interrupt for the serial transfer.
    template<typename C>
    static status handle_dma_interrupt() noexcept
    {
        serial_guard guard;
        auto&        session = state<C>();
        if (!session.active || !session.dma)
        {
            return transfer_status<C>();
        }
        const auto generation = session.generation;
        for (const bool transmit : {false, true})
        {
            const auto& resource = transmit ? session.dma->tx : session.dma->rx;
            if (!resource)
            {
                continue;
            }
            const auto flags = *resource.flags;
            *resource.clear  = flags & (resource.complete_mask | resource.half_mask | resource.error_mask);
            if (flags & resource.error_mask)
            {
                return complete<C>(status::io_error);
            }
            if (flags & resource.complete_mask)
            {
                if (!resource.stop())
                {
                    session.result = status::io_error;
                    return status::io_error;
                }
                if (transmit)
                {
                    session.tx_done = true;
                    session.written = session.tx.size();
                }
                else
                {
                    session.rx_done  = true;
                    session.received = session.rx.size();
                }
                hardware::template dma_complete<C>(transmit);
                if (!session.active || session.generation != generation)
                {
                    return session.result;
                }
            }
        }
        if (session.active)
        {
            hardware::template service<C>();
        }
        return transfer_status<C>();
    }
};

#if defined(SPI_CR1_SPE)
/// @brief Implements native serial transfers for a peripheral kind.
template<>
struct native_serial_engine<peripheral_kind::spi> : native_bus_engine<peripheral_kind::spi>
{
    /// @brief Returns the device selected by the configuration.
    template<typename C>
    static auto* device()
    {
        return serial_instance<peripheral_kind::spi, SPI_TypeDef, C>();
    }
    /// @brief Sets up the selected peripheral or transfer resource.
    template<typename C>
    static status setup() noexcept
    {
        auto*      peripheral = device<C>();
        const auto clock      = serial_clock<peripheral_kind::spi, C>();
        unsigned   divisor    = 0U;
        if constexpr (!serial_slave<C>())
        {
            if (!clock)
            {
                return status::unsupported;
            }
            if (C::clock_hz == 0U || C::clock_hz < clock / 256U)
            {
                return status::invalid_argument;
            }
            while (divisor < 7U && (clock >> (divisor + 1U)) > C::clock_hz)
            {
                ++divisor;
            }
        }
        if (C::duplex_mode != spi_duplex_mode::full && C::duplex_mode != spi_duplex_mode::half &&
            C::duplex_mode != spi_duplex_mode::simplex_rx && C::duplex_mode != spi_duplex_mode::simplex_tx)
        {
            return status::invalid_argument;
        }
        peripheral->CR1 = 0U;
#if defined(SPI_CFG1_DSIZE)
        peripheral->CFG1 = 7U | (divisor << 28U);
        peripheral->CFG2 = SPI_CFG2_SSM | (serial_slave<C>() ? 0U : SPI_CFG2_MASTER) |
                           (C::clock_polarity == spi_clock_polarity::idle_high ? SPI_CFG2_CPOL : 0U) |
                           (C::clock_phase == spi_clock_phase::second_edge ? SPI_CFG2_CPHA : 0U) |
                           (C::bit_order == spi_bit_order::lsb_first ? SPI_CFG2_LSBFRST : 0U);
        if constexpr (serial_slave<C>())
        {
            peripheral->CFG2 = peripheral->CFG2 & ~SPI_CFG2_SSM;
        }
        constexpr auto direction_bits = []() -> std::uint32_t
        {
            switch (C::duplex_mode)
            {
            case spi_duplex_mode::half:
                return SPI_CFG2_COMM;
            case spi_duplex_mode::simplex_tx:
                return SPI_CFG2_COMM_0;
            case spi_duplex_mode::simplex_rx:
                return SPI_CFG2_COMM_1;
            default:
                return 0U;
            }
        }();
        peripheral->CFG2 = peripheral->CFG2 | direction_bits;
        peripheral->CR1  = SPI_CR1_SSI;
#else
        peripheral->CR1 = (serial_slave<C>() ? 0U : SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI) | (divisor << 3U) |
                          (C::clock_polarity == spi_clock_polarity::idle_high ? SPI_CR1_CPOL : 0U) |
                          (C::clock_phase == spi_clock_phase::second_edge ? SPI_CR1_CPHA : 0U) |
                          (C::bit_order == spi_bit_order::lsb_first ? SPI_CR1_LSBFIRST : 0U);
        constexpr auto direction_bits = []() -> std::uint32_t
        {
            switch (C::duplex_mode)
            {
            case spi_duplex_mode::half:
                return SPI_CR1_BIDIMODE;
            case spi_duplex_mode::simplex_tx:
                return SPI_CR1_BIDIMODE | SPI_CR1_BIDIOE;
            case spi_duplex_mode::simplex_rx:
                return SPI_CR1_RXONLY;
            default:
                return 0U;
            }
        }();
        peripheral->CR1 = peripheral->CR1 | direction_bits;
        peripheral->CR2 = 0U;
#if defined(SPI_CR2_DS)
        peripheral->CR2 = (7U << 8U) | SPI_CR2_FRXTH;
#endif
#endif
        return status::ok;
    }
    /// @brief Returns the peripheral data-register address used by DMA.
    template<typename C>
    static std::uintptr_t data_address(const bool is_transmit) noexcept
    {
        auto* peripheral = device<C>();
#if defined(SPI_CFG1_DSIZE)
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<std::uintptr_t>(is_transmit ? &peripheral->TXDR : &peripheral->RXDR);
#else
        (void)is_transmit;
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<std::uintptr_t>(&peripheral->DR);
#endif
    }
#if !defined(SPI_CFG1_DSIZE)
    /// @brief Checks whether the serial bus is idle.
    template<typename C>
    static bool wire_idle() noexcept
    {
        auto* peripheral = device<C>();
        // Classic master RXONLY does not provide a usable end-of-transfer BSY indication.
        if constexpr (!serial_slave<C>() && C::duplex_mode == spi_duplex_mode::simplex_rx)
        {
            return !(peripheral->CR1 & SPI_CR1_SPE) && !(peripheral->SR & SPI_SR_RXNE);
        }
        else
        {
            return !(peripheral->SR & SPI_SR_BSY);
        }
    }
#endif
    /// @brief Stops the active peripheral operation.
    template<typename C>
    static bool stop(bool /*unused*/ = true) noexcept
    {
        auto* peripheral = device<C>();
#if defined(SPI_CFG1_DSIZE)
        peripheral->IER  = 0U;
        peripheral->CFG1 = peripheral->CFG1 & ~(SPI_CFG1_RXDMAEN | SPI_CFG1_TXDMAEN);
        if constexpr (!serial_slave<C>())
        {
            if ((peripheral->CR1 & SPI_CR1_CSTART) && !(peripheral->SR & (SPI_SR_EOT | SPI_SR_SUSP)))
            {
                peripheral->CR1 = peripheral->CR1 | SPI_CR1_CSUSP;
                unsigned budget = 1024U;
                while (!(peripheral->SR & (SPI_SR_SUSP | SPI_SR_EOT)) && --budget)
                {
                }
                if (!budget)
                {
                    return false;
                }
            }
        }
        peripheral->CR1  = peripheral->CR1 & ~SPI_CR1_SPE;
        peripheral->IFCR = 0xFFFFFFFFU;
#else
        peripheral->CR2 =
            peripheral->CR2 & ~(SPI_CR2_TXEIE | SPI_CR2_RXNEIE | SPI_CR2_ERRIE | SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN);
        peripheral->CR1 = peripheral->CR1 & ~SPI_CR1_SPE;
        // Four byte reads drain the largest classic SPI RX FIFO, including a late receive-only frame.
        for (unsigned sample_index = 0; sample_index < 4U; ++sample_index)
        {
            // The register interface
            // encodes pointers as numeric addresses.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
            const volatile auto data = *reinterpret_cast<volatile std::uint8_t*>(data_address<C>(false));
            (void)data;
        }
        unsigned budget = 1024U;
        while (!wire_idle<C>() && --budget)
        {
        }
        if (!budget)
        {
            return false;
        }
        // Clear OVR by DR then SR reads, never by writing the status register.
        const volatile auto data_register   = peripheral->DR;
        const volatile auto status_register = peripheral->SR;
        (void)data_register;
        (void)status_register;
#endif
        return true;
    }
    /// @brief Checks whether the selected mode requires transmission.
    template<typename C>
    static bool needs_tx() noexcept
    {
        return C::duplex_mode == spi_duplex_mode::full || !state<C>().tx.empty();
    }
    /// @brief Checks whether the selected mode requires reception.
    template<typename C>
    static bool needs_rx() noexcept
    {
        return C::duplex_mode == spi_duplex_mode::full || !state<C>().rx.empty();
    }
    template<typename C>
    static status arm_spi_dma(std::size_t count) noexcept
    {
        auto&      session  = state<C>();
        const bool transmit = needs_tx<C>();
        const bool receive  = needs_rx<C>();
        if (transmit)
        {
            session.dma->tx = serial_dma<peripheral_kind::spi, C>(true);
        }
        if (receive)
        {
            session.dma->rx = serial_dma<peripheral_kind::spi, C>(false);
        }
        if (transmit && receive && session.dma->tx && session.dma->tx.control == session.dma->rx.control)
        {
            return status::invalid_argument;
        }
        if (receive)
        {
            auto value = session.dma->rx.start(
                data_address<C>(false),
                // The register interface encodes pointers as
                // numeric addresses.
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
                reinterpret_cast<std::uintptr_t>(session.rx.empty() ? &session.dummy : session.rx.data()), count, false,
                false, !session.rx.empty());
            if (value != status::ok)
            {
                return value;
            }
        }
        if (transmit)
        {
            auto value = session.dma->tx.start(
                data_address<C>(true),
                // The register interface encodes pointers as
                // numeric addresses.
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
                reinterpret_cast<std::uintptr_t>(session.tx.empty() ? &session.dummy : session.tx.data()), count, true,
                false, !session.tx.empty());
            if (value != status::ok)
            {
                return value;
            }
        }
        return status::ok;
    }
    /// @brief Starts the configured peripheral operation.
    template<typename C>
    static status start() noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        if ((C::duplex_mode != spi_duplex_mode::full && !session.tx.empty() && !session.rx.empty()) ||
            (C::duplex_mode == spi_duplex_mode::simplex_tx && session.tx.empty()) ||
            (C::duplex_mode == spi_duplex_mode::simplex_rx && session.rx.empty()))
        {
            return status::invalid_argument;
        }
        const bool transmit = needs_tx<C>();
        const bool receive  = needs_rx<C>();
        if (peripheral->CR1 & SPI_CR1_SPE)
        {
            return status::busy;
        }
#if defined(SPI_CFG1_DSIZE)
        if (C::duplex_mode == spi_duplex_mode::half)
        {
            peripheral->CR1 = transmit ? peripheral->CR1 | SPI_CR1_HDDIR : peripheral->CR1 & ~SPI_CR1_HDDIR;
        }
#else
        if (C::duplex_mode == spi_duplex_mode::half)
        {
            peripheral->CR1 = transmit ? peripheral->CR1 | SPI_CR1_BIDIOE : peripheral->CR1 & ~SPI_CR1_BIDIOE;
        }
#endif
        const auto     count = session.tx.empty() ? session.rx.size() : session.tx.size();
        constexpr bool dma   = configured_transfer_mode<C>() == transfer_mode::dma;
        if constexpr (dma)
        {
            if (const auto result = arm_spi_dma<C>(count); result != status::ok)
            {
                return result;
            }
        }
#if defined(SPI_CFG1_DSIZE)
        peripheral->IFCR = 0xFFFFFFFFU;
        peripheral->CR2  = static_cast<std::uint32_t>(count);
        peripheral->IER  = SPI_IER_EOTIE | SPI_IER_OVRIE | SPI_IER_MODFIE | SPI_IER_UDRIE |
                          (dma ? 0U : (receive ? SPI_IER_RXPIE : 0U) | (transmit ? SPI_IER_TXPIE : 0U));
        if constexpr (dma)
        {
            peripheral->CFG1 =
                peripheral->CFG1 | (transmit ? SPI_CFG1_TXDMAEN : 0U) | (receive ? SPI_CFG1_RXDMAEN : 0U);
        }
        peripheral->CR1 = peripheral->CR1 | SPI_CR1_SPE;
        if constexpr (!serial_slave<C>())
        {
            peripheral->CR1 = peripheral->CR1 | SPI_CR1_CSTART;
        }
#else
        peripheral->CR2 = peripheral->CR2 | SPI_CR2_ERRIE |
                          (dma ? (transmit ? SPI_CR2_TXDMAEN : 0U) | (receive ? SPI_CR2_RXDMAEN : 0U)
                               : (transmit ? SPI_CR2_TXEIE : 0U) | (receive ? SPI_CR2_RXNEIE : 0U));
        peripheral->CR1 = peripheral->CR1 | SPI_CR1_SPE;
#endif
        return status::ok;
    }
    /// @brief Handles completion of a DMA transfer.
    template<typename C>
    static void dma_complete(bool transmit) noexcept
    {
        auto* peripheral = device<C>();
#if defined(SPI_CFG1_DSIZE)
        peripheral->CFG1 = peripheral->CFG1 & ~(transmit ? SPI_CFG1_TXDMAEN : SPI_CFG1_RXDMAEN);
#else
        peripheral->CR2 = peripheral->CR2 & ~(transmit ? SPI_CR2_TXDMAEN : SPI_CR2_RXDMAEN);
        // TXE is the drain interrupt until BSY drops; callback is never emitted by DMA TC alone.
        if (!transmit && !needs_tx<C>() && !serial_slave<C>())
        {
            peripheral->CR1 = peripheral->CR1 & ~SPI_CR1_SPE;
        }
        if ((!needs_tx<C>() || state<C>().tx_done) && (!needs_rx<C>() || state<C>().rx_done))
        {
            peripheral->CR2 = peripheral->CR2 | SPI_CR2_TXEIE;
        }
#endif
    }
    template<typename C>
    static void service_fifo(std::uint32_t flags, std::size_t count) noexcept
    {
        auto& session = state<C>();
#if defined(SPI_CFG1_DSIZE)
        constexpr auto rx_ready = SPI_SR_RXP;
        constexpr auto tx_ready = SPI_SR_TXP;
#else
        auto*          peripheral = device<C>();
        constexpr auto rx_ready   = SPI_SR_RXNE;
        constexpr auto tx_ready   = SPI_SR_TXE;
#endif
        if (needs_rx<C>() && (flags & rx_ready) && session.received < count)
        {
#if !defined(SPI_CFG1_DSIZE)
            // Receive-only masters have no TSIZE: stop clocks before consuming the final DR byte.
            if (!needs_tx<C>() && !serial_slave<C>() && session.received + 1U == count)
            {
                peripheral->CR1 = peripheral->CR1 & ~SPI_CR1_SPE;
            }
#endif
            // The register interface
            // encodes pointers as numeric addresses.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
            const auto value = *reinterpret_cast<volatile std::uint8_t*>(data_address<C>(false));
            if (!session.rx.empty())
            {
                session.rx[session.received] = value;
            }
            ++session.received;
        }
        if (needs_tx<C>() && (flags & tx_ready) && session.written < count)
        {
            // The register interface
            // encodes pointers as numeric addresses.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
            *reinterpret_cast<volatile std::uint8_t*>(data_address<C>(true)) =
                session.tx.empty() ? 0xFFU : session.tx[session.written];
            ++session.written;
        }
    }
    /// @brief Services the active serial transfer.
    template<typename C>
    static void service() noexcept
    {
        auto&      session    = state<C>();
        auto*      peripheral = device<C>();
        const auto flags      = peripheral->SR;
        const auto count      = session.tx.empty() ? session.rx.size() : session.tx.size();
#if defined(SPI_CFG1_DSIZE)
        constexpr auto errors = SPI_SR_OVR | SPI_SR_MODF | SPI_SR_UDR;
#else
        constexpr auto errors = SPI_SR_OVR | SPI_SR_MODF;
#endif
        if (flags & errors)
        {
            (void)complete<C>(status::io_error);
            return;
        }
        if (!session.dma)
        {
            service_fifo<C>(flags, count);
        }
        const bool drained =
            (!needs_tx<C>() ||
             (session.dma ? session.tx_done || session.dma->tx.remaining() == 0U : session.written == count)) &&
            (!needs_rx<C>() ||
             (session.dma ? session.rx_done || session.dma->rx.remaining() == 0U : session.received == count));
#if defined(SPI_CFG1_DSIZE)
        if (drained && (flags & SPI_SR_EOT))
        {
            (void)complete<C>(status::ok);
        }
#else
        if constexpr (!serial_slave<C>() && C::duplex_mode == spi_duplex_mode::simplex_rx)
        {
            if (drained && (peripheral->SR & SPI_SR_RXNE))
            {
                // The register interface
                // encodes pointers as numeric addresses.
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
                const volatile auto data = *reinterpret_cast<volatile std::uint8_t*>(data_address<C>(false));
                (void)data;
            }
        }
        if (drained && wire_idle<C>())
        {
            (void)complete<C>(status::ok);
        }
        else if (!session.dma && (!needs_tx<C>() || session.written == count))
        {
            peripheral->CR2 = drained ? peripheral->CR2 | SPI_CR2_TXEIE : peripheral->CR2 & ~SPI_CR2_TXEIE;
        }
#endif
    }
};
#endif

#if defined(I2C_CR1_PE)
/// @brief Implements native serial transfers for a peripheral kind.
template<>
struct native_serial_engine<peripheral_kind::i2c> : native_bus_engine<peripheral_kind::i2c>
{
    /// @brief Returns the device selected by the configuration.
    template<typename C>
    static auto* device()
    {
        return serial_instance<peripheral_kind::i2c, I2C_TypeDef, C>();
    }
    /// @brief Sets up the selected peripheral or transfer resource.
    template<typename C>
    static status setup() noexcept
    {
        auto* peripheral = device<C>();
        peripheral->CR1  = 0U;
#if defined(I2C_CR2_NBYTES)
        if constexpr (requires { C::timing; })
        {
            peripheral->TIMINGR = C::timing;
        }
        else if constexpr (requires { C::binding::timing; })
        {
            peripheral->TIMINGR = C::binding::timing;
        }
        else if constexpr (requires { serial_board<peripheral_kind::i2c, C>::timing(); })
        {
            peripheral->TIMINGR = serial_board<peripheral_kind::i2c, C>::timing();
        }
        else
        {
            return status::unsupported;  // Timing depends on board rise/fall times and analog filtering.
        }
        peripheral->CR2 = 0U;
        if constexpr (serial_slave<C>())
        {
            if (C::own_address > (C::address_mode == i2c_address_mode::seven_bit ? 127U : 1023U))
            {
                return status::invalid_argument;
            }
            peripheral->OAR1 =
                I2C_OAR1_OA1EN | (C::address_mode == i2c_address_mode::seven_bit ? C::own_address << 1U
                                                                                 : C::own_address | I2C_OAR1_OA1MODE);
        }
        else
        {
            peripheral->OAR1 = 0U;
        }
        peripheral->CR1 = I2C_CR1_PE;
#else
        const auto clock = serial_clock<peripheral_kind::i2c, C>();
        if (clock < 2000000U || clock > 50000000U)
        {
            return status::unsupported;
        }
        if constexpr (serial_slave<C>())
        {
            if (C::own_address > (C::address_mode == i2c_address_mode::seven_bit ? 127U : 1023U))
            {
                return status::invalid_argument;
            }
        }
        if (C::clock_hz == 0U || C::clock_hz > 400000U)
        {
            return status::invalid_argument;
        }
        peripheral->CR2 = clock / 1000000U;
        if (C::clock_hz <= 100000U)
        {
            auto divider = clock / (2U * C::clock_hz);
            if (divider < 4U)
            {
                divider = 4U;
            }
            if (divider > 0xFFFU)
            {
                return status::invalid_argument;
            }
            peripheral->CCR   = divider;
            peripheral->TRISE = clock / 1000000U + 1U;
        }
        else
        {
            peripheral->CCR   = I2C_CCR_FS | clock / (3U * C::clock_hz);
            peripheral->TRISE = ((clock / 1000000U) * 300U) / 1000U + 1U;
        }
        if constexpr (serial_slave<C>())
        {
            peripheral->OAR1 =
                (1U << 14U) |
                (C::address_mode == i2c_address_mode::seven_bit ? C::own_address << 1U : 0x8000U | C::own_address);
        }
        else
        {
            peripheral->OAR1 = 1U << 14U;
        }
        peripheral->CR1 = I2C_CR1_PE | I2C_CR1_ACK;
#endif
        return status::ok;
    }
    /// @brief Returns the peripheral data-register address used by DMA.
    template<typename C>
    static std::uintptr_t data_address(const bool is_transmit) noexcept
    {
        auto* peripheral = device<C>();
#if defined(I2C_CR2_NBYTES)
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<std::uintptr_t>(is_transmit ? &peripheral->TXDR : &peripheral->RXDR);
#else
        (void)is_transmit;
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<std::uintptr_t>(&peripheral->DR);
#endif
    }
    /// @brief Stops the active peripheral operation.
    template<typename C>
    static void stop(bool reset = true) noexcept
    {
        auto* peripheral = device<C>();
#if defined(I2C_CR2_NBYTES)
        peripheral->CR1 =
            peripheral->CR1 & ~(I2C_CR1_TXIE | I2C_CR1_RXIE | I2C_CR1_ADDRIE | I2C_CR1_NACKIE | I2C_CR1_STOPIE |
                                I2C_CR1_TCIE | I2C_CR1_ERRIE | I2C_CR1_TXDMAEN | I2C_CR1_RXDMAEN);
        if constexpr (!serial_slave<C>())
        {
            if ((peripheral->ISR & I2C_ISR_BUSY) && !(peripheral->ISR & I2C_ISR_ARLO))
            {
                peripheral->CR2 = peripheral->CR2 | I2C_CR2_STOP;
            }
        }
        // Cycling PE also releases a stretched clock after cancellation.
        if (reset)
        {
            peripheral->CR1 = peripheral->CR1 & ~I2C_CR1_PE;
        }
        peripheral->ICR = 0x3F38U;
        if constexpr (serial_slave<C>())
        {
            peripheral->CR2 = peripheral->CR2 & ~I2C_CR2_NACK;
        }
        peripheral->CR1 = peripheral->CR1 | I2C_CR1_PE;
#else
        peripheral->CR2 =
            peripheral->CR2 & ~(I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN | I2C_CR2_ITERREN | I2C_CR2_DMAEN | I2C_CR2_LAST);
        if constexpr (!serial_slave<C>())
        {
            if (peripheral->SR2 & I2C_SR2_MSL)
            {
                peripheral->CR1 = peripheral->CR1 | I2C_CR1_STOP;
            }
        }
        peripheral->CR1 = (peripheral->CR1 & ~(I2C_CR1_POS | (reset ? I2C_CR1_PE : 0U))) | I2C_CR1_ACK;
        peripheral->SR1 = 0U;
        peripheral->CR1 = peripheral->CR1 | I2C_CR1_PE;
#endif
    }
    /// @brief Arms the configured DMA transfer.
    template<typename C>
    static status arm_dma(const bool transmit) noexcept
    {
        auto& session    = state<C>();
        auto& resource   = transmit ? session.dma->tx : session.dma->rx;
        resource         = serial_dma<peripheral_kind::i2c, C>(transmit);
        const auto value = resource.start(
            // The register interface encodes pointers as
            // numeric addresses.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            data_address<C>(transmit),
            reinterpret_cast<std::uintptr_t>(transmit ? session.tx.data() : session.rx.data()),
            transmit ? session.tx.size() : session.rx.size(), transmit);
        if (value != status::ok)
        {
            return value;
        }
#if defined(I2C_CR2_NBYTES)
        device<C>()->CR1 = device<C>()->CR1 | (transmit ? I2C_CR1_TXDMAEN : I2C_CR1_RXDMAEN);
#else
        device<C>()->CR2 = (device<C>()->CR2 & ~I2C_CR2_LAST) | I2C_CR2_DMAEN |
                           (!serial_slave<C>() && !transmit && session.rx.size() > 1U ? I2C_CR2_LAST : 0U);
#endif
        return status::ok;
    }
#if defined(I2C_CR2_NBYTES)
    /// @brief Configures the next frame of the active I2C transfer.
    template<typename C>
    static void frame(const bool first) noexcept
    {
        auto&      session    = state<C>();
        auto*      peripheral = device<C>();
        const auto remaining =
            session.reading ? session.rx.size() - session.received : session.tx.size() - session.written;
        const auto bytes    = remaining > 255U ? 255U : remaining;
        const auto address  = C::address_mode == i2c_address_mode::seven_bit ? session.address << 1U : session.address;
        const auto end_mode = session.repeated && !session.reading ? 0U : I2C_CR2_AUTOEND;
        peripheral->CR2     = static_cast<std::uint32_t>(address) |
                          (C::address_mode == i2c_address_mode::ten_bit ? I2C_CR2_ADD10 : 0U) |
                          (session.reading ? I2C_CR2_RD_WRN : 0U) | (static_cast<std::uint32_t>(bytes) << 16U) |
                          (remaining > 255U ? I2C_CR2_RELOAD : end_mode) | (first ? I2C_CR2_START : 0U);
    }
#endif
    /// @brief Starts the configured peripheral operation.
    template<typename C>
    static status start() noexcept
    {
        auto&          session    = state<C>();
        auto*          peripheral = device<C>();
        constexpr bool dma        = configured_transfer_mode<C>() == transfer_mode::dma;
        session.reading           = session.tx.empty() && !session.rx.empty();
        if constexpr (serial_slave<C>())
        {
            if (session.repeated)
            {
                return status::unsupported;
            }
        }
#if defined(I2C_CR2_NBYTES)
        if constexpr (!serial_slave<C>())
        {
            if (peripheral->ISR & I2C_ISR_BUSY)
            {
                return status::busy;
            }
        }
        peripheral->ICR = 0x3F38U;
        peripheral->CR1 = peripheral->CR1 | I2C_CR1_PE | I2C_CR1_ERRIE | I2C_CR1_STOPIE | I2C_CR1_NACKIE |
                          I2C_CR1_ADDRIE | I2C_CR1_TCIE;
        if constexpr (!dma)
        {
            peripheral->CR1 = peripheral->CR1 | (session.reading ? I2C_CR1_RXIE : I2C_CR1_TXIE);
        }
#else
        if constexpr (!serial_slave<C>())
        {
            if (peripheral->SR2 & I2C_SR2_BUSY)
            {
                return status::busy;
            }
        }
        peripheral->CR1 = (peripheral->CR1 & ~I2C_CR1_POS) | I2C_CR1_PE | I2C_CR1_ACK;
        peripheral->CR2 = peripheral->CR2 | I2C_CR2_ITEVTEN | I2C_CR2_ITERREN | (dma ? 0U : I2C_CR2_ITBUFEN);
#endif
        if constexpr (dma)
        {
            if (!session.tx.empty() || !session.rx.empty())
            {
                const auto value = arm_dma<C>(!session.reading);
                if (value != status::ok)
                {
                    stop<C>();
                    return value;
                }
            }
        }
        if constexpr (!serial_slave<C>())
        {
#if defined(I2C_CR2_NBYTES)
            frame<C>(true);
#else
            peripheral->CR1 = peripheral->CR1 | I2C_CR1_START;
#endif
        }
        return status::ok;
    }
    /// @brief Handles completion of a DMA transfer.
    template<typename C>
    static void dma_complete(const bool transmit) noexcept
    {
#if defined(I2C_CR2_NBYTES)
        device<C>()->CR1 = device<C>()->CR1 & ~(transmit ? I2C_CR1_TXDMAEN : I2C_CR1_RXDMAEN);
        if constexpr (serial_slave<C>())
        {
            if (!transmit)
            {
                device<C>()->CR2 = device<C>()->CR2 | I2C_CR2_NACK;
            }
        }
#else
        auto* peripheral = device<C>();
        peripheral->CR2  = peripheral->CR2 & ~I2C_CR2_DMAEN;
        if (!transmit && !serial_slave<C>())
        {
            peripheral->CR1 = peripheral->CR1 | I2C_CR1_STOP;
            (void)complete<C>(status::ok);
        }
        if constexpr (serial_slave<C>())
        {
            if (!transmit)
            {
                peripheral->CR1 = peripheral->CR1 & ~I2C_CR1_ACK;
            }
        }
#endif
    }
    // Each phase sees the same interrupt snapshot. A true result ends this service pass.
#if defined(I2C_CR2_NBYTES)
    template<typename C>
    static bool handle_bus_flags(std::uint32_t flags) noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        if (flags & (I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR))
        {
            (void)complete<C>(status::io_error);
            return true;
        }
        if (flags & I2C_ISR_ADDR)
        {
            if constexpr (serial_slave<C>())
            {
                if (((flags & I2C_ISR_DIR) != 0U) == session.reading)
                {
                    (void)complete<C>(status::io_error);
                    return true;
                }
                session.addressed = true;
            }
            peripheral->ICR = I2C_ICR_ADDRCF;
        }
        if ((flags & I2C_ISR_NACKF) &&
            !(serial_slave<C>() && !session.reading &&
              (session.dma ? session.dma->tx.remaining() == 0U : session.written == session.tx.size())))
        {
            (void)complete<C>(status::io_error);
            return true;
        }
        return false;
    }
    template<typename C>
    static void move_bytes(std::uint32_t flags) noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        if ((flags & I2C_ISR_RXNE) && session.received < session.rx.size())
        {
            session.rx[session.received++] = static_cast<std::uint8_t>(peripheral->RXDR);
            if constexpr (serial_slave<C>())
            {
                if (session.received == session.rx.size())
                {
                    peripheral->CR2 = peripheral->CR2 | I2C_CR2_NACK;
                }
            }
        }
        if ((flags & I2C_ISR_TXIS) && session.written < session.tx.size())
        {
            peripheral->TXDR = session.tx[session.written++];
        }
    }
    template<typename C>
    static bool advance_frame(std::uint32_t flags) noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        if (flags & I2C_ISR_TCR)
        {
            // In DMA mode counters advance in hardware, including at a reload boundary.
            if (session.dma)
            {
                if (session.reading)
                {
                    session.received = session.rx.size() - session.dma->rx.remaining();
                }
                else
                {
                    session.written = session.tx.size() - session.dma->tx.remaining();
                }
            }
            frame<C>(false);
        }
        if ((flags & I2C_ISR_TC) && session.repeated && !session.reading)
        {
            session.reading = true;
            if (session.dma)
            {
                if (!session.dma->tx.stop())
                {
                    session.result = status::io_error;
                    return true;
                }
                peripheral->CR1 = peripheral->CR1 & ~I2C_CR1_TXDMAEN;
                auto value      = arm_dma<C>(false);
                if (value != status::ok)
                {
                    (void)complete<C>(value);
                    return true;
                }
            }
            else
            {
                peripheral->CR1 = (peripheral->CR1 & ~I2C_CR1_TXIE) | I2C_CR1_RXIE;
            }
            frame<C>(true);
        }
        return false;
    }
#else
    template<typename C>
    static bool handle_bus_flags(std::uint32_t flags) noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        if (flags & (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR))
        {
            (void)complete<C>(status::io_error);
            return true;
        }
        if (flags & I2C_SR1_AF)
        {
            const bool done = serial_slave<C>() && !session.reading &&
                              (session.dma ? session.dma->tx.remaining() == 0U : session.written == session.tx.size());
            (void)complete<C>(done ? status::ok : status::io_error);
            return true;
        }
        if (flags & I2C_SR1_SB)
        {
            if (C::address_mode == i2c_address_mode::seven_bit)
            {
                peripheral->DR = static_cast<std::uint32_t>((session.address << 1U) | (session.reading ? 1U : 0U));
            }
            else
            {
                peripheral->DR =
                    0xF0U | ((session.address >> 7U) & 6U) | (session.reading && session.address_stage >= 2U ? 1U : 0U);
            }
        }
        if (flags & I2C_SR1_ADD10)
        {
            peripheral->DR        = session.address & 0xFFU;
            session.address_stage = 1U;
        }
        return false;
    }
    template<typename C>
    static void prepare_short_read() noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        if (session.rx.size() == 1U)
        {
            peripheral->CR1 = peripheral->CR1 & ~I2C_CR1_ACK;
        }
        if (session.rx.size() == 2U)
        {
            peripheral->CR1 = (peripheral->CR1 | I2C_CR1_POS) & ~I2C_CR1_ACK;
        }
        if (!session.dma && (session.rx.size() == 2U || session.rx.size() == 3U))
        {
            peripheral->CR2 = peripheral->CR2 & ~I2C_CR2_ITBUFEN;
        }
    }
    template<typename C>
    static bool accept_address() noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        if constexpr (!serial_slave<C>())
        {
            if (C::address_mode == i2c_address_mode::ten_bit && session.reading && session.address_stage == 1U)
            {
                const volatile auto sr1 = peripheral->SR1;
                const volatile auto sr2 = peripheral->SR2;
                (void)sr1;
                (void)sr2;
                session.address_stage = 2U;
                peripheral->CR1       = peripheral->CR1 | I2C_CR1_START;
                return true;
            }
            if (session.reading)
            {
                prepare_short_read<C>();
            }
        }
        const volatile auto sr1 = peripheral->SR1;
        const volatile auto sr2 = peripheral->SR2;
        (void)sr1;
        if constexpr (serial_slave<C>())
        {
            if (((sr2 & I2C_SR2_TRA) != 0U) == session.reading)
            {
                (void)complete<C>(status::io_error);
                return true;
            }
        }
        session.addressed = true;
        if constexpr (!serial_slave<C>())
        {
            if (session.reading && session.rx.size() == 1U)
            {
                peripheral->CR1 = peripheral->CR1 | I2C_CR1_STOP;
            }
            if (session.tx.empty() && session.rx.empty())
            {
                peripheral->CR1 = peripheral->CR1 | I2C_CR1_STOP;
                (void)complete<C>(status::ok);
                return true;
            }
        }
        return false;
    }
    template<typename C>
    static bool transmit_bytes(std::uint32_t flags) noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        if (!session.dma && (flags & I2C_SR1_TXE) && session.written < session.tx.size())
        {
            peripheral->DR = session.tx[session.written++];
        }
        if ((flags & I2C_SR1_BTF) &&
            (session.dma ? session.dma->tx.remaining() == 0U : session.written == session.tx.size()))
        {
            if constexpr (!serial_slave<C>())
            {
                if (session.repeated)
                {
                    peripheral->CR2 = peripheral->CR2 & ~I2C_CR2_DMAEN;
                    if (session.dma)
                    {
                        if (!session.dma->tx.stop())
                        {
                            session.result = status::io_error;
                            return true;
                        }
                        const auto value = arm_dma<C>(false);
                        if (value != status::ok)
                        {
                            (void)complete<C>(value);
                            return true;
                        }
                    }
                    session.reading       = true;
                    session.addressed     = false;
                    session.address_stage = 2U;
                    peripheral->CR1       = peripheral->CR1 | I2C_CR1_START;
                }
                else
                {
                    peripheral->CR1 = peripheral->CR1 | I2C_CR1_STOP;
                    (void)complete<C>(status::ok);
                    return true;
                }
            }
        }
        return false;
    }
    template<typename C>
    static bool receive_bytes(std::uint32_t flags) noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
        auto  remaining  = session.rx.size() - session.received;
        if constexpr (serial_slave<C>())
        {
            if ((flags & I2C_SR1_RXNE) && remaining)
            {
                session.rx[session.received++] = static_cast<std::uint8_t>(peripheral->DR);
                if (session.received == session.rx.size())
                {
                    peripheral->CR1 = peripheral->CR1 & ~I2C_CR1_ACK;
                }
            }
        }
        else
        {
            if (remaining > 3U && (flags & I2C_SR1_RXNE))
            {
                session.rx[session.received++] = static_cast<std::uint8_t>(peripheral->DR);
                if (session.rx.size() - session.received == 3U)
                {
                    peripheral->CR2 = peripheral->CR2 & ~I2C_CR2_ITBUFEN;
                }
            }
            else if (remaining == 3U && (flags & I2C_SR1_BTF))
            {
                peripheral->CR1                = peripheral->CR1 & ~I2C_CR1_ACK;
                session.rx[session.received++] = static_cast<std::uint8_t>(peripheral->DR);
            }
            else if (remaining == 2U && (flags & I2C_SR1_BTF))
            {
                peripheral->CR1                = peripheral->CR1 | I2C_CR1_STOP;
                session.rx[session.received++] = static_cast<std::uint8_t>(peripheral->DR);
                session.rx[session.received++] = static_cast<std::uint8_t>(peripheral->DR);
                (void)complete<C>(status::ok);
                return true;
            }
            else if (remaining == 1U && (flags & I2C_SR1_RXNE))
            {
                session.rx[session.received++] = static_cast<std::uint8_t>(peripheral->DR);
                (void)complete<C>(status::ok);
                return true;
            }
        }
        return false;
    }
#endif
    /// @brief Services the active serial transfer.
    template<typename C>
    static void service() noexcept
    {
        auto& session    = state<C>();
        auto* peripheral = device<C>();
#if defined(I2C_CR2_NBYTES)
        const auto flags = peripheral->ISR;
        if (handle_bus_flags<C>(flags))
        {
            return;
        }
        if (!session.dma)
        {
            move_bytes<C>(flags);
        }
        if constexpr (!serial_slave<C>())
        {
            if (advance_frame<C>(flags))
            {
                return;
            }
        }
        if (flags & I2C_ISR_STOPF)
        {
            bool done = session.dma ? (session.tx.empty() || session.dma->tx.remaining() == 0U) &&
                                          (session.rx.empty() || session.dma->rx.remaining() == 0U)
                                    : session.written == session.tx.size() && session.received == session.rx.size();
            (void)complete<C>(done ? status::ok : status::io_error);
        }
#else
        const auto flags = peripheral->SR1;
        if (handle_bus_flags<C>(flags))
        {
            return;
        }
        if ((flags & I2C_SR1_ADDR) && accept_address<C>())
        {
            return;
        }
        if ((session.addressed && !session.reading) && transmit_bytes<C>(flags))
        {
            return;
        }
        if ((session.addressed && session.reading && !session.dma) && receive_bytes<C>(flags))
        {
            return;
        }
        if constexpr (serial_slave<C>())
        {
            if (flags & I2C_SR1_STOPF)
            {
                const volatile auto sr1 = peripheral->SR1;
                (void)sr1;
                peripheral->CR1 = peripheral->CR1;
                const bool done = session.dma
                                      ? (session.reading ? session.dma->rx : session.dma->tx).remaining() == 0U
                                      : session.received == session.rx.size() && session.written == session.tx.size();
                (void)complete<C>(done ? status::ok : status::io_error);
            }
        }
        else if (session.dma && session.reading && session.rx_done && !(peripheral->CR1 & I2C_CR1_STOP))
        {
            (void)complete<C>(status::ok);
        }
#endif
    }
};
#endif
}  // namespace microhal::backends::stm32::ll

namespace microhal
{
#if defined(USART_CR1_UE)
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<stm32_ll_tag, peripheral_kind::uart>
    : backends::stm32::ll::native_serial_engine<peripheral_kind::uart>
{
};
#endif
#if defined(SPI_CR1_SPE)
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<stm32_ll_tag, peripheral_kind::spi>
    : backends::stm32::ll::native_serial_engine<peripheral_kind::spi>
{
};
#endif
#if defined(I2C_CR1_PE)
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<stm32_ll_tag, peripheral_kind::i2c>
    : backends::stm32::ll::native_serial_engine<peripheral_kind::i2c>
{
};
#endif
}  // namespace microhal

#endif  // MICROHAL_BACKENDS_STM32_LL_SERIAL_MODES_HPP
