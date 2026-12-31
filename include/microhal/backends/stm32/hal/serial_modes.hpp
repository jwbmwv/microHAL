// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief STM32 HAL serial transfer-mode implementations.
 */
#pragma once

#ifndef MICROHAL_BACKENDS_STM32_HAL_SERIAL_MODES_HPP
#define MICROHAL_BACKENDS_STM32_HAL_SERIAL_MODES_HPP

#include <atomic>
#include <type_traits>

namespace microhal::backends::stm32::hal
{
/// @brief Converts a serial-driver result to a microHAL status.
inline status serial_status(const HAL_StatusTypeDef value) noexcept
{
    switch (value)
    {
    case HAL_OK:
        return status::ok;
    case HAL_BUSY:
        return status::busy;
    case HAL_TIMEOUT:
        return status::timeout;
    default:
        return status::io_error;
    }
}

/// @brief Attempts to claim the serial transfer resource.
template<typename Config>
bool serial_claim(std::atomic<bool>& active) noexcept
{
#if defined(__arm__) || defined(__thumb__)
    if constexpr (configured_transfer_mode<Config>() == transfer_mode::polled)
    {
        // Only serialized blocking callers can submit to this slot, never a completion ISR.
        if (active.load(std::memory_order_relaxed))
            return false;
        active.store(true, std::memory_order_relaxed);
        return true;
    }
    // Cortex-M0 has no lock-free atomic exchange.
    const auto mask = __get_PRIMASK();
    __disable_irq();
    const bool was_active = active.load(std::memory_order_acquire);
    active.store(true, std::memory_order_relaxed);
    __set_PRIMASK(mask);
    return !was_active;
#else
    return !active.exchange(true, std::memory_order_acquire);
#endif
}

/// @brief Selects a HAL serial driver for the peripheral kind.
template<peripheral_kind Kind>
struct serial_driver;

#if MICROHAL_STM32_HAL_HAS_I2C || MICROHAL_STM32_HAL_HAS_SPI || MICROHAL_STM32_HAL_HAS_UART || \
    MICROHAL_STM32_HAL_HAS_SAI
/// @brief Stops DMA for the active serial transfer.
template<typename Dma>
inline status serial_stop_dma(Dma* dma) noexcept
{
    if (dma == nullptr)
    {
        return status::ok;
    }
#if defined(HAL_DMA_ERROR_TIMEOUT)
    const bool timed_out = (HAL_DMA_GetError(dma) & HAL_DMA_ERROR_TIMEOUT) != 0U;
#else
    const bool timed_out = false;
#endif
    const auto state = HAL_DMA_GetState(dma);
    if ((state != HAL_DMA_STATE_READY && state != HAL_DMA_STATE_RESET) || timed_out)
    {
        return serial_status(HAL_DMA_Abort(dma));
    }
    return status::ok;
}
#endif

#if MICROHAL_STM32_HAL_HAS_I2C
/// @brief Selects a HAL serial driver for the peripheral kind.
template<>
struct serial_driver<peripheral_kind::i2c>
{
    using handle_type = I2C_HandleTypeDef;
    /// @brief Returns the backend handle for the selected configuration.
    template<typename Config>
    static auto& handle() noexcept
    {
        return i2c_api::handle<Config>();
    }
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        return i2c_api::initialize<Config>() ? status::ok : status::io_error;
    }
    /// @brief Checks whether the selected peripheral is ready.
    static bool ready(handle_type& h) noexcept { return HAL_I2C_GetState(&h) == HAL_I2C_STATE_READY; }
    /// @brief Returns the backend error associated with the operation.
    static status error(handle_type& h) noexcept { return i2c_api::error_status(h); }
    /// @brief Stops the active peripheral operation.
    static status stop(handle_type& h) noexcept
    {
        __HAL_I2C_DISABLE(&h);
        auto result = HAL_OK;
        if (serial_stop_dma(h.hdmatx) != status::ok)
            result = HAL_ERROR;
        if (serial_stop_dma(h.hdmarx) != status::ok)
            result = HAL_ERROR;
        if (HAL_I2C_DeInit(&h) != HAL_OK)
            result = HAL_ERROR;
        return serial_status(result);
    }
#if defined(USE_HAL_I2C_REGISTER_CALLBACKS) && USE_HAL_I2C_REGISTER_CALLBACKS == 1
    static constexpr bool callbacks = true;
    /// @brief Returns the driver's transmit-completion callback slot.
    template<typename Config>
    static auto& tx_callback(handle_type& h) noexcept
    {
        if constexpr (serial_slave_enabled<Config>())
            return h.SlaveTxCpltCallback;
        else
            return h.MasterTxCpltCallback;
    }
    /// @brief Returns the driver's receive-completion callback slot.
    template<typename Config>
    static auto& rx_callback(handle_type& h) noexcept
    {
        if constexpr (serial_slave_enabled<Config>())
            return h.SlaveRxCpltCallback;
        else
            return h.MasterRxCpltCallback;
    }
    /// @brief Returns the callback slot for a driver error.
    static auto& error_callback(handle_type& h) noexcept { return h.ErrorCallback; }
#else
    static constexpr bool callbacks = false;
#endif
    /// @brief Starts the configured peripheral operation.
    template<typename Config>
    static status start(handle_type& h, const std::span<const std::uint8_t> tx, const std::span<std::uint8_t> rx,
                        const std::uint16_t address, const bool first, const bool last) noexcept
    {
        constexpr auto mode = configured_transfer_mode<Config>();
        if constexpr (serial_slave_enabled<Config>())
        {
            if (!first || !last)
                return status::unsupported;
            const auto count = static_cast<std::uint16_t>(rx.empty() ? tx.size() : rx.size());
            if constexpr (mode == transfer_mode::polled)
                return serial_status(
                    rx.empty() ? HAL_I2C_Slave_Transmit(&h, hal_tx_buffer(tx.data()), count, timeout_for<Config>())
                               : HAL_I2C_Slave_Receive(&h, rx.data(), count, timeout_for<Config>()));
            else if constexpr (mode == transfer_mode::dma)
            {
                if ((rx.empty() ? h.hdmatx : h.hdmarx) == nullptr)
                    return status::unsupported;
                return serial_status(rx.empty() ? HAL_I2C_Slave_Transmit_DMA(&h, hal_tx_buffer(tx.data()), count)
                                                : HAL_I2C_Slave_Receive_DMA(&h, rx.data(), count));
            }
            else
                return serial_status(rx.empty() ? HAL_I2C_Slave_Transmit_IT(&h, hal_tx_buffer(tx.data()), count)
                                                : HAL_I2C_Slave_Receive_IT(&h, rx.data(), count));
        }
        const auto addr =
            Config::address_mode == i2c_address_mode::seven_bit ? static_cast<std::uint16_t>(address << 1U) : address;
        if constexpr (mode == transfer_mode::polled)
        {
            if (!first || !last)
                return status::unsupported;
            return serial_status(
                rx.empty() ? HAL_I2C_Master_Transmit(&h, addr, hal_tx_buffer(tx.data()),
                                                     static_cast<std::uint16_t>(tx.size()), timeout_for<Config>())
                           : HAL_I2C_Master_Receive(&h, addr, rx.data(), static_cast<std::uint16_t>(rx.size()),
                                                    timeout_for<Config>()));
        }
        if constexpr (mode == transfer_mode::dma)
            if ((rx.empty() ? h.hdmatx : h.hdmarx) == nullptr)
                return status::unsupported;
        if (!first || !last)
        {
#if defined(I2C_FIRST_FRAME) && defined(I2C_LAST_FRAME)
            const auto frame = first ? I2C_FIRST_FRAME : I2C_LAST_FRAME;
            if constexpr (mode == transfer_mode::dma)
                return serial_status(rx.empty()
                                         ? HAL_I2C_Master_Seq_Transmit_DMA(&h, addr, hal_tx_buffer(tx.data()),
                                                                           static_cast<std::uint16_t>(tx.size()), frame)
                                         : HAL_I2C_Master_Seq_Receive_DMA(
                                               &h, addr, rx.data(), static_cast<std::uint16_t>(rx.size()), frame));
            else
                return serial_status(rx.empty()
                                         ? HAL_I2C_Master_Seq_Transmit_IT(&h, addr, hal_tx_buffer(tx.data()),
                                                                          static_cast<std::uint16_t>(tx.size()), frame)
                                         : HAL_I2C_Master_Seq_Receive_IT(&h, addr, rx.data(),
                                                                         static_cast<std::uint16_t>(rx.size()), frame));
#else
            return status::unsupported;
#endif
        }
        if constexpr (mode == transfer_mode::dma)
            return serial_status(
                rx.empty() ? HAL_I2C_Master_Transmit_DMA(&h, addr, hal_tx_buffer(tx.data()),
                                                         static_cast<std::uint16_t>(tx.size()))
                           : HAL_I2C_Master_Receive_DMA(&h, addr, rx.data(), static_cast<std::uint16_t>(rx.size())));
        else
            return serial_status(
                rx.empty() ? HAL_I2C_Master_Transmit_IT(&h, addr, hal_tx_buffer(tx.data()),
                                                        static_cast<std::uint16_t>(tx.size()))
                           : HAL_I2C_Master_Receive_IT(&h, addr, rx.data(), static_cast<std::uint16_t>(rx.size())));
    }
};
#endif

#if MICROHAL_STM32_HAL_HAS_SPI
/// @brief Selects a HAL serial driver for the peripheral kind.
template<>
struct serial_driver<peripheral_kind::spi>
{
    using handle_type = SPI_HandleTypeDef;
    /// @brief Returns the backend handle for the selected configuration.
    template<typename Config>
    static auto& handle() noexcept
    {
        return spi_api::handle<Config>();
    }
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        return spi_api::initialize<Config>() ? status::ok : status::io_error;
    }
    /// @brief Checks whether the selected peripheral is ready.
    static bool ready(handle_type& h) noexcept { return HAL_SPI_GetState(&h) == HAL_SPI_STATE_READY; }
    /// @brief Returns the backend error associated with the operation.
    static status error(handle_type& h) noexcept
    {
        return HAL_SPI_GetError(&h) == HAL_SPI_ERROR_NONE ? status::ok : status::io_error;
    }
    /// @brief Stops the active peripheral operation.
    static status stop(handle_type& h) noexcept
    {
        const auto stopped = serial_status(HAL_SPI_Abort(&h));
        if (stopped != status::ok)
            return stopped;
        const auto tx = serial_stop_dma(h.hdmatx);
        const auto rx = serial_stop_dma(h.hdmarx);
        return tx == status::ok ? rx : tx;
    }
#if defined(USE_HAL_SPI_REGISTER_CALLBACKS) && USE_HAL_SPI_REGISTER_CALLBACKS == 1
    static constexpr bool callbacks = true;
    /// @brief Returns the driver's transmit-completion callback slot.
    static auto& tx_callback(handle_type& h) noexcept { return h.TxCpltCallback; }
    /// @brief Returns the driver's receive-completion callback slot.
    static auto& rx_callback(handle_type& h) noexcept { return h.RxCpltCallback; }
    /// @brief Returns the callback slot for a simultaneous transmit and receive.
    static auto& duplex_callback(handle_type& h) noexcept { return h.TxRxCpltCallback; }
    /// @brief Returns the callback slot for a driver error.
    static auto& error_callback(handle_type& h) noexcept { return h.ErrorCallback; }
#else
    static constexpr bool callbacks = false;
#endif
    /// @brief Starts the configured peripheral operation.
    template<typename Config>
    static status start(handle_type& h, const std::span<const std::uint8_t> tx, const std::span<std::uint8_t> rx,
                        std::uint16_t, bool, bool) noexcept
    {
        constexpr auto mode = configured_transfer_mode<Config>();
        if constexpr (Config::duplex_mode == spi_duplex_mode::simplex_rx)
            if (!tx.empty())
                return status::unsupported;
        if constexpr (Config::duplex_mode == spi_duplex_mode::simplex_tx)
            if (!rx.empty())
                return status::unsupported;
        if constexpr (Config::duplex_mode != spi_duplex_mode::full)
            if (!tx.empty() && !rx.empty())
                return status::unsupported;
        const auto count = static_cast<std::uint16_t>(tx.empty() ? rx.size() : tx.size());
        if constexpr (mode == transfer_mode::polled)
        {
            if (tx.empty())
                return serial_status(HAL_SPI_Receive(&h, rx.data(), count, timeout_for<Config>()));
            if (rx.empty())
                return serial_status(HAL_SPI_Transmit(&h, hal_tx_buffer(tx.data()), count, timeout_for<Config>()));
            return serial_status(
                HAL_SPI_TransmitReceive(&h, hal_tx_buffer(tx.data()), rx.data(), count, timeout_for<Config>()));
        }
        if constexpr (mode == transfer_mode::dma)
        {
            if ((!tx.empty() && h.hdmatx == nullptr) || (!rx.empty() && h.hdmarx == nullptr))
                return status::unsupported;
            // Master receive on two-line SPI also transmits dummy bytes.
            if (!serial_slave_enabled<Config>() && tx.empty() && h.Init.Direction == SPI_DIRECTION_2LINES &&
                h.hdmatx == nullptr)
                return status::unsupported;
            if (tx.empty())
                return serial_status(HAL_SPI_Receive_DMA(&h, rx.data(), count));
            if (rx.empty())
                return serial_status(HAL_SPI_Transmit_DMA(&h, hal_tx_buffer(tx.data()), count));
            return serial_status(HAL_SPI_TransmitReceive_DMA(&h, hal_tx_buffer(tx.data()), rx.data(), count));
        }
        else
        {
            if (tx.empty())
                return serial_status(HAL_SPI_Receive_IT(&h, rx.data(), count));
            if (rx.empty())
                return serial_status(HAL_SPI_Transmit_IT(&h, hal_tx_buffer(tx.data()), count));
            return serial_status(HAL_SPI_TransmitReceive_IT(&h, hal_tx_buffer(tx.data()), rx.data(), count));
        }
    }
};
#endif

#if MICROHAL_STM32_HAL_HAS_UART
/// @brief Selects a HAL serial driver for the peripheral kind.
template<>
struct serial_driver<peripheral_kind::uart>
{
    using handle_type = UART_HandleTypeDef;
    /// @brief Returns the backend handle for the selected configuration.
    template<typename Config>
    static auto& handle() noexcept
    {
        return uart_api::handle<Config>();
    }
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        return uart_api::initialize<Config>() ? status::ok : status::io_error;
    }
    /// @brief Checks whether the selected peripheral is ready.
    static bool ready(handle_type& h) noexcept { return HAL_UART_GetState(&h) == HAL_UART_STATE_READY; }
    /// @brief Returns the backend error associated with the operation.
    static status error(handle_type& h) noexcept
    {
        return HAL_UART_GetError(&h) == HAL_UART_ERROR_NONE ? status::ok : status::io_error;
    }
    /// @brief Reports the transmit error for the active transfer.
    static bool transmit_error(handle_type& h) noexcept
    {
        return (HAL_UART_GetError(&h) & HAL_UART_ERROR_DMA) != 0U && h.hdmatx != nullptr &&
               HAL_DMA_GetError(h.hdmatx) != HAL_DMA_ERROR_NONE;
    }
    /// @brief Reports the receive error for the active transfer.
    static bool receive_error(handle_type& h) noexcept
    {
        return !transmit_error(h) || (HAL_UART_GetError(&h) & ~HAL_UART_ERROR_DMA) != 0U ||
               (h.hdmarx != nullptr && HAL_DMA_GetError(h.hdmarx) != HAL_DMA_ERROR_NONE);
    }
    /// @brief Stops the active peripheral operation.
    static status stop(handle_type& h) noexcept { return serial_status(HAL_UART_Abort(&h)); }
    /// @brief Checks whether the selected transfer direction is ready.
    static bool direction_ready(handle_type& h, bool tx) noexcept
    {
        return (tx ? h.gState : h.RxState) == HAL_UART_STATE_READY;
    }
    /// @brief Stops the selected UART transfer direction.
    static status stop_direction(handle_type& h, bool tx) noexcept
    {
        const auto stopped = serial_status(tx ? HAL_UART_AbortTransmit(&h) : HAL_UART_AbortReceive(&h));
        if (stopped != status::ok)
            return stopped;
        // HAL clears DMAT/DMAR before aborting DMA. Retry a timed-out DMA abort even
        // when a later UART abort sees the request bit already cleared.
        return serial_stop_dma(tx ? h.hdmatx : h.hdmarx);
    }
    /// @brief Reports whether the selected transfer mode is circular.
    static bool circular(handle_type& h) noexcept
    {
#if defined(DMA_CIRCULAR)
        return h.hdmarx != nullptr && h.hdmarx->Init.Mode == DMA_CIRCULAR;
#elif defined(DMA_LINKEDLIST_CIRCULAR)
        return h.hdmarx != nullptr && h.hdmarx->Mode == DMA_LINKEDLIST_CIRCULAR;
#else
        (void)h;
        return false;
#endif
    }
    /// @brief Reports whether transmit DMA is configured for circular operation.
    static bool tx_circular(handle_type& h) noexcept
    {
#if defined(DMA_CIRCULAR)
        return h.hdmatx != nullptr && h.hdmatx->Init.Mode == DMA_CIRCULAR;
#elif defined(DMA_LINKEDLIST_CIRCULAR)
        return h.hdmatx != nullptr && h.hdmatx->Mode == DMA_LINKEDLIST_CIRCULAR;
#else
        (void)h;
        return false;
#endif
    }
    /// @brief Handles the peripheral interrupt.
    static void interrupt(handle_type& h) noexcept { HAL_UART_IRQHandler(&h); }
    /// @brief Handles the DMA interrupt for the active transfer.
    static void dma_interrupt(handle_type& h) noexcept
    {
        if (h.hdmatx != nullptr)
            HAL_DMA_IRQHandler(h.hdmatx);
        if (h.hdmarx != nullptr && h.hdmarx != h.hdmatx)
            HAL_DMA_IRQHandler(h.hdmarx);
    }
#if defined(USE_HAL_UART_REGISTER_CALLBACKS) && USE_HAL_UART_REGISTER_CALLBACKS == 1
    static constexpr bool callbacks = true;
    /// @brief Returns the driver's transmit-completion callback slot.
    static auto& tx_callback(handle_type& h) noexcept { return h.TxCpltCallback; }
    /// @brief Returns the driver's receive-completion callback slot.
    static auto& rx_callback(handle_type& h) noexcept { return h.RxCpltCallback; }
    /// @brief Returns the callback slot for a driver error.
    static auto& error_callback(handle_type& h) noexcept { return h.ErrorCallback; }
#if defined(HAL_UART_RECEPTION_TOIDLE)
    static constexpr bool idle_supported = true;
    /// @brief Returns the driver's event-callback slot.
    static auto& event_callback(handle_type& h) noexcept { return h.RxEventCallback; }
    /// @brief Checks whether the UART receive event reached the half-buffer point.
    static bool half_event(handle_type& h) noexcept { return HAL_UARTEx_GetRxEventType(&h) == HAL_UART_RXEVENT_HT; }
    /// @brief Checks whether the UART receive event completed the full buffer.
    static bool full_event(handle_type& h) noexcept { return HAL_UARTEx_GetRxEventType(&h) == HAL_UART_RXEVENT_TC; }
    /// @brief Starts UART reception until the buffer fills or the line becomes idle.
    template<typename Config>
    static status start_idle(handle_type& h, std::span<std::uint8_t> rx) noexcept
    {
        if constexpr (configured_transfer_mode<Config>() == transfer_mode::dma)
        {
            if (h.hdmarx == nullptr)
                return status::unsupported;
#if defined(DMA_LINKEDLIST_CIRCULAR)
            if (circular(h) && (h.hdmarx->LinkedListQueue == nullptr || h.hdmarx->LinkedListQueue->Head == nullptr))
                return status::unsupported;
#endif
            return serial_status(HAL_UARTEx_ReceiveToIdle_DMA(&h, rx.data(), static_cast<std::uint16_t>(rx.size())));
        }
        else if constexpr (configured_transfer_mode<Config>() == transfer_mode::interrupt)
            return serial_status(HAL_UARTEx_ReceiveToIdle_IT(&h, rx.data(), static_cast<std::uint16_t>(rx.size())));
        return status::unsupported;
    }
#else
    static constexpr bool idle_supported = false;
#endif
#else
    static constexpr bool callbacks      = false;
    static constexpr bool idle_supported = false;
#endif
    /// @brief Starts the configured peripheral operation.
    template<typename Config>
    static status start(handle_type& h, const std::span<const std::uint8_t> tx, const std::span<std::uint8_t> rx,
                        std::uint16_t, bool, bool) noexcept
    {
        constexpr auto mode  = configured_transfer_mode<Config>();
        const auto     count = static_cast<std::uint16_t>(tx.empty() ? rx.size() : tx.size());
        if constexpr (mode == transfer_mode::polled)
            return serial_status(rx.empty()
                                     ? HAL_UART_Transmit(&h, hal_tx_buffer(tx.data()), count, timeout_for<Config>())
                                     : HAL_UART_Receive(&h, rx.data(), count, timeout_for<Config>()));
        if constexpr (mode == transfer_mode::dma)
        {
            if ((rx.empty() ? h.hdmatx : h.hdmarx) == nullptr)
                return status::unsupported;
            return serial_status(rx.empty() ? HAL_UART_Transmit_DMA(&h, hal_tx_buffer(tx.data()), count)
                                            : HAL_UART_Receive_DMA(&h, rx.data(), count));
        }
        else
            return serial_status(rx.empty() ? HAL_UART_Transmit_IT(&h, hal_tx_buffer(tx.data()), count)
                                            : HAL_UART_Receive_IT(&h, rx.data(), count));
    }
};
#endif

#if MICROHAL_STM32_HAL_HAS_SPI && defined(HAL_I2S_MODULE_ENABLED) && defined(I2S_STANDARD_PHILIPS)
/// @brief Selects a HAL serial driver for the peripheral kind.
template<>
struct serial_driver<peripheral_kind::i2s>
{
    using handle_type = I2S_HandleTypeDef;
    /// @brief Returns the backend handle for the selected configuration.
    template<typename Config>
    static auto& handle() noexcept
    {
        return i2s_api::handle<Config>();
    }
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        auto& h           = handle<Config>();
        h.Instance        = peripheral_instance<SPI_TypeDef, Config>();
        h.Init.Mode       = Config::mode == i2s_mode::master_tx   ? I2S_MODE_MASTER_TX
                            : Config::mode == i2s_mode::master_rx ? I2S_MODE_MASTER_RX
                            : Config::mode == i2s_mode::slave_tx  ? I2S_MODE_SLAVE_TX
                                                                  : I2S_MODE_SLAVE_RX;
        h.Init.Standard   = Config::standard == i2s_standard::philips         ? I2S_STANDARD_PHILIPS
                            : Config::standard == i2s_standard::msb_justified ? I2S_STANDARD_MSB
                            : Config::standard == i2s_standard::lsb_justified ? I2S_STANDARD_LSB
                            : Config::standard == i2s_standard::pcm_short     ? I2S_STANDARD_PCM_SHORT
                                                                              : I2S_STANDARD_PCM_LONG;
        h.Init.DataFormat = I2S_DATAFORMAT_16B;
        h.Init.MCLKOutput = Config::enable_master_clock ? I2S_MCLKOUTPUT_ENABLE : I2S_MCLKOUTPUT_DISABLE;
        h.Init.AudioFreq  = Config::sample_rate;
        h.Init.CPOL       = I2S_CPOL_LOW;
#if defined(I2S_CLOCK_PLL)
        h.Init.ClockSource = I2S_CLOCK_PLL;
#endif
        return serial_status(HAL_I2S_Init(&h));
    }
    /// @brief Checks whether the selected peripheral is ready.
    static bool ready(handle_type& h) noexcept { return HAL_I2S_GetState(&h) == HAL_I2S_STATE_READY; }
    /// @brief Returns the backend error associated with the operation.
    static status error(handle_type& h) noexcept
    {
        return h.ErrorCode == HAL_I2S_ERROR_NONE ? status::ok : status::io_error;
    }
    /// @brief Stops the active peripheral operation.
    static status stop(handle_type& h) noexcept
    {
#if defined(I2S_IT_TXE) && defined(I2S_IT_RXNE)
        __HAL_I2S_DISABLE_IT(&h, I2S_IT_TXE | I2S_IT_RXNE | I2S_IT_ERR);
#else
        __HAL_I2S_DISABLE_IT(&h, I2S_IT_TXP | I2S_IT_RXP | I2S_IT_ERR);
#endif
        __HAL_I2S_DISABLE(&h);
        auto result = HAL_OK;
        if (serial_stop_dma(h.hdmatx) != status::ok)
            result = HAL_ERROR;
        if (serial_stop_dma(h.hdmarx) != status::ok)
            result = HAL_ERROR;
        if (HAL_I2S_DeInit(&h) != HAL_OK)
            result = HAL_ERROR;
        return serial_status(result);
    }
#if defined(USE_HAL_I2S_REGISTER_CALLBACKS) && USE_HAL_I2S_REGISTER_CALLBACKS == 1
    static constexpr bool callbacks = true;
    /// @brief Returns the driver's transmit-completion callback slot.
    static auto& tx_callback(handle_type& h) noexcept { return h.TxCpltCallback; }
    /// @brief Returns the driver's receive-completion callback slot.
    static auto& rx_callback(handle_type& h) noexcept { return h.RxCpltCallback; }
    /// @brief Returns the callback slot for a driver error.
    static auto& error_callback(handle_type& h) noexcept { return h.ErrorCallback; }
#else
    static constexpr bool callbacks = false;
#endif
    /// @brief Starts the configured peripheral operation.
    template<typename Config>
    static status start(handle_type& h, const std::span<const std::uint16_t> tx, const std::span<std::uint16_t> rx,
                        std::uint16_t, bool, bool) noexcept
    {
        constexpr bool transmit = Config::mode == i2s_mode::master_tx || Config::mode == i2s_mode::slave_tx;
        if (transmit != rx.empty())
            return status::unsupported;
        constexpr auto mode  = configured_transfer_mode<Config>();
        const auto     count = static_cast<std::uint16_t>(tx.empty() ? rx.size() : tx.size());
        if constexpr (mode == transfer_mode::polled)
            return serial_status(rx.empty()
                                     ? HAL_I2S_Transmit(&h, hal_tx_buffer(tx.data()), count, timeout_for<Config>())
                                     : HAL_I2S_Receive(&h, rx.data(), count, timeout_for<Config>()));
        if constexpr (mode == transfer_mode::dma)
        {
            if ((rx.empty() ? h.hdmatx : h.hdmarx) == nullptr)
                return status::unsupported;
            return serial_status(rx.empty() ? HAL_I2S_Transmit_DMA(&h, hal_tx_buffer(tx.data()), count)
                                            : HAL_I2S_Receive_DMA(&h, rx.data(), count));
        }
        else
            return serial_status(rx.empty() ? HAL_I2S_Transmit_IT(&h, hal_tx_buffer(tx.data()), count)
                                            : HAL_I2S_Receive_IT(&h, rx.data(), count));
    }
};
#endif

#if MICROHAL_STM32_HAL_HAS_SAI
/**
 * SAI audio block serving the I2S facade when a configuration's base address selects an SAI block.
 * Finite transfers leave the block enabled so back-to-back submissions continue without a gap; prepare()
 * restarts the block only when a latched FIFO or frame fault, or a drained transmit FIFO, would otherwise
 * fail the next transfer as soon as its error interrupts are enabled.
 */
struct sai_driver
{
    using handle_type = SAI_HandleTypeDef;
    /// @brief Returns the backend handle for the selected configuration.
    template<typename Config>
    static auto& handle() noexcept
    {
        return i2s_api::sai_handle<Config>();
    }
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        constexpr bool master   = Config::mode == i2s_mode::master_tx || Config::mode == i2s_mode::master_rx;
        constexpr auto protocol = []() -> std::uint32_t
        {
            switch (Config::standard)
            {
            case i2s_standard::philips:
                return SAI_I2S_STANDARD;
            case i2s_standard::msb_justified:
                return SAI_I2S_MSBJUSTIFIED;
            case i2s_standard::lsb_justified:
                return SAI_I2S_LSBJUSTIFIED;
            case i2s_standard::pcm_short:
                return SAI_PCM_SHORT;
            default:
                return SAI_PCM_LONG;
            }
        }();
        auto& device_handle       = handle<Config>();
        device_handle.Instance    = peripheral_instance<SAI_Block_TypeDef, Config>();
        constexpr auto audio_mode = []() -> std::uint32_t
        {
            switch (Config::mode)
            {
            case i2s_mode::master_tx:
                return SAI_MODEMASTER_TX;
            case i2s_mode::master_rx:
                return SAI_MODEMASTER_RX;
            case i2s_mode::slave_tx:
                return SAI_MODESLAVE_TX;
            default:
                return SAI_MODESLAVE_RX;
            }
        }();
        device_handle.Init.AudioMode     = audio_mode;
        device_handle.Init.Synchro       = SAI_ASYNCHRONOUS;
        device_handle.Init.SynchroExt    = SAI_SYNCEXT_DISABLE;
        device_handle.Init.OutputDrive   = SAI_OUTPUTDRIVE_DISABLE;
        device_handle.Init.NoDivider     = SAI_MASTERDIVIDER_ENABLE;
        device_handle.Init.FIFOThreshold = SAI_FIFOTHRESHOLD_1QF;
        // Slaves take their bit clock from the bus, so skip the HAL's kernel-clock divider calculation.
        device_handle.Init.AudioFrequency = master ? Config::sample_rate : SAI_AUDIO_FREQUENCY_MCKDIV;
        device_handle.Init.Mckdiv         = 0U;
        device_handle.Init.MonoStereoMode = SAI_STEREOMODE;
        device_handle.Init.CompandingMode = SAI_NOCOMPANDING;
        device_handle.Init.TriState       = SAI_OUTPUT_NOTRELEASED;
#if defined(SAI_MCK_OUTPUT_ENABLE)
        device_handle.Init.MckOutput = Config::enable_master_clock ? SAI_MCK_OUTPUT_ENABLE : SAI_MCK_OUTPUT_DISABLE;
#endif
#if defined(SAI_MCK_OVERSAMPLING_DISABLE)
        device_handle.Init.MckOverSampling = SAI_MCK_OVERSAMPLING_DISABLE;
#endif
#if defined(SAI_PDM_CLOCK1_ENABLE)
        device_handle.Init.PdmInit.Activation = DISABLE;
#endif
        if constexpr (requires { Config::binding::configure_sai(device_handle); })
        {
            const auto configured =
                microhal::detail::as_status([&] { return Config::binding::configure_sai(device_handle); });
            if (configured != status::ok)
            {
                return configured;
            }
        }
        return serial_status(HAL_SAI_InitProtocol(&device_handle, protocol, SAI_PROTOCOL_DATASIZE_16BIT, 2U));
    }
    /// @brief Checks whether the selected peripheral is ready.
    static bool ready(handle_type& device_handle) noexcept
    {
        return HAL_SAI_GetState(&device_handle) == HAL_SAI_STATE_READY;
    }
    /// @brief Returns the backend error associated with the operation.
    static status error(handle_type& device_handle) noexcept
    {
        return device_handle.ErrorCode == HAL_SAI_ERROR_NONE ? status::ok : status::io_error;
    }
    /// @brief Restarts the block when a latched fault or drained transmit FIFO would break the next transfer.
    static status prepare(handle_type& device_handle, const bool transmit) noexcept
    {
        constexpr std::uint32_t faults  = SAI_FLAG_OVRUDR | SAI_FLAG_AFSDET | SAI_FLAG_LFSDET | SAI_FLAG_WCKCFG;
        const std::uint32_t     flags   = device_handle.Instance->SR;
        const bool              drained = transmit && (device_handle.Instance->CR1 & SAI_xCR1_SAIEN) != 0U &&
                             (flags & SAI_xSR_FLVL) == SAI_FIFOSTATUS_EMPTY;
        if ((flags & faults) == 0U && !drained)
        {
            return status::ok;
        }
        const auto aborted = HAL_SAI_Abort(&device_handle);
        // HAL_SAI_Abort clears the flags before the block finishes its last frame, which can latch a new underrun.
        if (aborted == HAL_OK)
        {
            device_handle.Instance->CLRFR = faults;
        }
        return serial_status(aborted);
    }
    /// @brief Stops the active peripheral operation.
    static status stop(handle_type& device_handle) noexcept
    {
        auto result = HAL_SAI_Abort(&device_handle);
        if (serial_stop_dma(device_handle.hdmatx) != status::ok)
        {
            result = HAL_ERROR;
        }
        if (serial_stop_dma(device_handle.hdmarx) != status::ok)
        {
            result = HAL_ERROR;
        }
        if (HAL_SAI_DeInit(&device_handle) != HAL_OK)
        {
            result = HAL_ERROR;
        }
        return serial_status(result);
    }
    /// @brief Dispatches the SAI block interrupt.
    static void dispatch_interrupt(handle_type& device_handle) noexcept { HAL_SAI_IRQHandler(&device_handle); }
#if defined(USE_HAL_SAI_REGISTER_CALLBACKS) && USE_HAL_SAI_REGISTER_CALLBACKS == 1
    static constexpr bool callbacks = true;
    /// @brief Returns the driver's transmit-completion callback slot.
    static auto& tx_callback(handle_type& device_handle) noexcept { return device_handle.TxCpltCallback; }
    /// @brief Returns the driver's receive-completion callback slot.
    static auto& rx_callback(handle_type& device_handle) noexcept { return device_handle.RxCpltCallback; }
    /// @brief Returns the callback slot for a driver error.
    static auto& error_callback(handle_type& device_handle) noexcept { return device_handle.ErrorCallback; }
#else
    static constexpr bool callbacks = false;
#endif
    /// @brief Starts the configured peripheral operation using @p Mode.
    template<typename Config, transfer_mode Mode = configured_transfer_mode<Config>()>
    static status start(handle_type& device_handle, const std::span<const std::uint16_t> transmit_buffer,
                        const std::span<std::uint16_t> receive_buffer, std::uint16_t /*unused*/, bool /*unused*/,
                        bool /*unused*/) noexcept
    {
        constexpr bool transmit = Config::mode == i2s_mode::master_tx || Config::mode == i2s_mode::slave_tx;
        if (transmit != receive_buffer.empty())
        {
            return status::unsupported;
        }
        const auto count = static_cast<std::uint16_t>(transmit ? transmit_buffer.size() : receive_buffer.size());
        if constexpr (Mode == transfer_mode::dma)
        {
            const auto* dma = transmit ? device_handle.hdmatx : device_handle.hdmarx;
            if (dma == nullptr)
            {
                return status::unsupported;
            }
#if defined(DMA_CIRCULAR)
            if (dma->Init.Mode == DMA_CIRCULAR)
            {
                return status::unsupported;
            }
#elif defined(DMA_LINKEDLIST_CIRCULAR)
            if (dma->Mode == DMA_LINKEDLIST_CIRCULAR)
                return status::unsupported;
#endif
        }
        const auto prepared = prepare(device_handle, transmit);
        if (prepared != status::ok)
        {
            return prepared;
        }
        if constexpr (Mode == transfer_mode::polled)
        {
            const auto result =
                transmit ? HAL_SAI_Transmit(&device_handle, hal_tx_buffer_as_bytes(transmit_buffer.data()), count,
                                            timeout_for<Config>())
                         // The SDK and application use
                         // different element types for the same buffer.
                         // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
                         : HAL_SAI_Receive(&device_handle, reinterpret_cast<std::uint8_t*>(receive_buffer.data()),
                                           count, timeout_for<Config>());
            if (result == HAL_ERROR && (device_handle.ErrorCode & HAL_SAI_ERROR_TIMEOUT) != 0U)
            {
                return status::timeout;
            }
            return serial_status(result);
        }
        else if constexpr (Mode == transfer_mode::dma)
        {
            return serial_status(
                transmit ? HAL_SAI_Transmit_DMA(&device_handle, hal_tx_buffer_as_bytes(transmit_buffer.data()), count)
                         // The SDK and application use different
                         // element types for the same buffer.
                         // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
                         : HAL_SAI_Receive_DMA(&device_handle, reinterpret_cast<std::uint8_t*>(receive_buffer.data()),
                                               count));
        }
        else
        {
            return serial_status(
                transmit ? HAL_SAI_Transmit_IT(&device_handle, hal_tx_buffer_as_bytes(transmit_buffer.data()), count)
                         // The SDK and application use different
                         // element types for the same buffer.
                         // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
                         : HAL_SAI_Receive_IT(&device_handle, reinterpret_cast<std::uint8_t*>(receive_buffer.data()),
                                              count));
        }
    }
};
#endif

struct serial_slot
{
    std::atomic<bool>   active{false};
    std::atomic<status> result{status::unsupported};
};

/**
 * @brief Implements serial transfers using the selected HAL driver.
 * @tparam Kind    Peripheral kind served by the engine.
 * @tparam Driver  HAL driver adapter; defaults to the kind's SPI/I2C/UART/I2S driver.
 */
template<peripheral_kind Kind, typename Driver = serial_driver<Kind>>
struct serial_engine
{
    using driver        = Driver;
    using handle_type   = typename driver::handle_type;
    using callback_type = void (*)(handle_type*);
    /// @brief Returns the transmit-operation slot for the configuration.
    template<typename Config>
    static auto& tx_slot(handle_type& device_handle) noexcept
    {
        if constexpr (requires { driver::template tx_callback<Config>(device_handle); })
        {
            return driver::template tx_callback<Config>(device_handle);
        }
        else
        {
            return driver::tx_callback(device_handle);
        }
    }
    /// @brief Returns the receive-operation slot for the configuration.
    template<typename Config>
    static auto& rx_slot(handle_type& device_handle) noexcept
    {
        if constexpr (requires { driver::template rx_callback<Config>(device_handle); })
        {
            return driver::template rx_callback<Config>(device_handle);
        }
        else
        {
            return driver::rx_callback(device_handle);
        }
    }
    struct polled_operation : serial_slot
    {
        std::atomic<bool> initialized{false};
    };
    struct async_operation : polled_operation
    {
        std::atomic<bool> stopping{false};
        void (*notify)(status) noexcept {nullptr};
        callback_type tx{}, rx{}, error{};
    };
    struct i2c_operation : async_operation
    {
        std::span<std::uint8_t> next_rx;
        std::uint16_t           address{};
    };
    struct spi_operation : async_operation
    {
        callback_type duplex{};
    };
    /// @brief Returns the stored state associated with the configuration.
    template<typename Config>
    static auto& state() noexcept
    {
        using callback_operation =
            std::conditional_t<Kind == peripheral_kind::i2c, i2c_operation,
                               std::conditional_t<Kind == peripheral_kind::spi, spi_operation, async_operation>>;
        static std::conditional_t<configured_transfer_mode<Config>() == transfer_mode::polled, polled_operation,
                                  callback_operation>
            value{};
        return value;
    }
    /// @brief Invokes the configured completion handler.
    template<auto Handler>
    static void notify(const status result) noexcept
    {
        static_assert(
            requires { Handler(result); } || requires { Handler(); },
            "microHAL: completion handler must accept status or no arguments");
        if constexpr (requires { Handler(result); })
        {
            Handler(result);
        }
        else if constexpr (requires { Handler(); })
        {
            Handler();
        }
    }
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        if constexpr (configured_transfer_mode<Config>() == transfer_mode::automatic)
        {
            return status::unsupported;
        }
        if constexpr (!driver::callbacks && configured_transfer_mode<Config>() != transfer_mode::polled)
        {
            return status::unsupported;
        }
        auto& session = state<Config>();
        if (session.active.load(std::memory_order_acquire))
        {
            return status::busy;
        }
        session.initialized.store(false, std::memory_order_relaxed);
        const auto result = driver::template initialize<Config>();
        if (result != status::ok)
        {
            session.result = result;
            return result;
        }
        auto& device_handle = driver::template handle<Config>();
        if constexpr (configured_transfer_mode<Config>() == transfer_mode::dma)
        {
            if constexpr (requires { Config::binding::configure_dma(device_handle); })
            {
                const auto configured =
                    microhal::detail::as_status([&] { return Config::binding::configure_dma(device_handle); });
                if (configured != status::ok)
                {
                    session.result = configured;
                    return configured;
                }
            }
        }
        session.result.store(status::ok, std::memory_order_relaxed);
        session.initialized.store(true, std::memory_order_release);
        return status::ok;
    }
    /// @brief Restores the previously saved backend state.
    template<typename Config>
    static void restore() noexcept
    {
        if constexpr (driver::callbacks)
        {
            auto& device_handle                   = driver::template handle<Config>();
            auto& session                         = state<Config>();
            tx_slot<Config>(device_handle)        = session.tx;
            rx_slot<Config>(device_handle)        = session.rx;
            driver::error_callback(device_handle) = session.error;
            if constexpr (Kind == peripheral_kind::spi)
            {
                driver::duplex_callback(device_handle) = session.duplex;
            }
        }
    }
    /// @brief Completes the current operation and updates its state.
    template<typename Config>
    static void finish(const status result) noexcept
    {
        auto& session = state<Config>();
        if (!session.active.load())
        {
            return;
        }
        restore<Config>();
        const auto callback = session.notify;
        session.notify      = nullptr;
        if constexpr (Kind == peripheral_kind::i2c)
        {
            session.next_rx = {};
        }
        session.result.store(result, std::memory_order_release);
        session.active.store(false, std::memory_order_release);
        if (callback != nullptr)
        {
            callback(result);
        }
    }
    /// @brief Handles completion of the active transfer.
    template<typename Config>
    static void completed(handle_type* device_handle) noexcept
    {
        auto& session = state<Config>();
        if (!session.active.load() || session.stopping || device_handle != &driver::template handle<Config>())
        {
            return;
        }
        if constexpr (Kind == peripheral_kind::i2c)
        {
            if (!session.next_rx.empty())
            {
                const auto receive_buffer = session.next_rx;
                session.next_rx           = {};
                const auto result =
                    driver::template start<Config>(*device_handle, {}, receive_buffer, session.address, false, true);
                if (result != status::ok)
                {
                    session.stopping    = true;
                    const auto stopped  = driver::stop(*device_handle);
                    session.initialized = false;
                    if (stopped != status::ok)
                    {
                        session.result = stopped;
                        return;
                    }
                    session.stopping = false;
                    finish<Config>(result);
                }
                return;
            }
        }
        finish<Config>(driver::error(*device_handle));
    }
    /// @brief Handles failure of the active transfer.
    template<typename Config>
    static void failed(handle_type* device_handle) noexcept
    {
        auto& session = state<Config>();
        if (!session.active.load() || session.stopping || device_handle != &driver::template handle<Config>())
        {
            return;
        }
        const auto error    = driver::error(*device_handle);
        session.stopping    = true;
        const auto stopped  = driver::stop(*device_handle);
        session.initialized = false;
        if (stopped != status::ok)
        {
            session.result = stopped;
            return;
        }
        session.stopping = false;
        finish<Config>(error == status::ok ? status::io_error : error);
    }
    /// @brief Cancels the active transfer and updates its completion state.
    template<typename Config>
    static status cancel(const status reason) noexcept
    {
        auto& session = state<Config>();
        if (!session.active.load())
        {
            return status::ok;
        }
        if constexpr (configured_transfer_mode<Config>() != transfer_mode::polled)
        {
            session.stopping = true;
        }
        const auto result   = driver::stop(driver::template handle<Config>());
        session.initialized = false;
        if (result != status::ok)
        {
            session.result = result;
            return result;
        }
        if constexpr (configured_transfer_mode<Config>() == transfer_mode::polled)
        {
            session.result.store(reason, std::memory_order_relaxed);
            session.active.store(false, std::memory_order_release);
        }
        else
        {
            session.stopping = false;
            finish<Config>(reason);
        }
        return result;
    }
    /// @brief Attempts to cancel the active peripheral operation.
    template<typename Config>
    static status abort() noexcept
    {
        return cancel<Config>(status::error);
    }
    /// @brief Queries the current or most recently completed transfer status.
    template<typename Config>
    static status transfer_status() noexcept
    {
        return state<Config>().result.load(std::memory_order_acquire);
    }
    /// @brief Probes the addressed device.
    template<typename Config>
    static status probe(const std::uint16_t address) noexcept
    {
        if constexpr (Kind == peripheral_kind::i2c)
        {
            auto& session = state<Config>();
            if (!session.initialized.load(std::memory_order_acquire))
            {
                return session.active.load(std::memory_order_acquire) ? status::busy : status::unsupported;
            }
            if (!serial_claim<Config>(session.active))
            {
                return status::busy;
            }
            auto&      device_handle = driver::template handle<Config>();
            const auto addr          = Config::address_mode == i2c_address_mode::seven_bit
                                           ? static_cast<std::uint16_t>(address << 1U)
                                           : address;
            const auto result = serial_status(HAL_I2C_IsDeviceReady(&device_handle, addr, 1U, timeout_for<Config>()));
            session.result.store(result, std::memory_order_relaxed);
            session.active.store(false, std::memory_order_release);
            return result;
        }
        return status::unsupported;
    }
    template<typename Config, auto Handler, typename Sample>
    static status submit_with_callbacks(const std::span<const Sample> transmit_buffer,
                                        const std::span<Sample> receive_buffer, const std::uint16_t address,
                                        const bool combined) noexcept
    {
        constexpr bool synchronous   = std::is_same_v<decltype(Handler), std::nullptr_t>;
        constexpr auto mode          = configured_transfer_mode<Config>();
        auto&          session       = state<Config>();
        auto&          device_handle = driver::template handle<Config>();
        if constexpr (Kind == peripheral_kind::i2c && mode == transfer_mode::dma)
        {
            if (combined && (device_handle.hdmatx == nullptr || device_handle.hdmarx == nullptr))
            {
                session.active.store(false);
                return status::unsupported;
            }
        }
        session.stopping.store(false, std::memory_order_relaxed);
        session.result.store(status::busy, std::memory_order_relaxed);
        if constexpr (synchronous)
        {
            session.notify = nullptr;
        }
        else
        {
            session.notify = notify<Handler>;
        }
        session.tx                            = tx_slot<Config>(device_handle);
        session.rx                            = rx_slot<Config>(device_handle);
        session.error                         = driver::error_callback(device_handle);
        tx_slot<Config>(device_handle)        = completed<Config>;
        rx_slot<Config>(device_handle)        = completed<Config>;
        driver::error_callback(device_handle) = failed<Config>;
        if constexpr (Kind == peripheral_kind::spi)
        {
            session.duplex                         = driver::duplex_callback(device_handle);
            driver::duplex_callback(device_handle) = completed<Config>;
        }
        if constexpr (Kind == peripheral_kind::i2c)
        {
            session.next_rx = combined ? receive_buffer : std::span<Sample>{};
            session.address = address;
        }
        const auto result = driver::template start<Config>(
            device_handle, transmit_buffer, combined ? std::span<Sample>{} : receive_buffer, address, true, !combined);
        if (result != status::ok)
        {
            session.notify = nullptr;
            if (result == status::unsupported || result == status::invalid_argument || result == status::busy)
            {
                finish<Config>(result);
                return result;
            }
            session.stopping    = true;
            const auto stopped  = driver::stop(device_handle);
            session.initialized = false;
            if (stopped != status::ok)
            {
                session.result = stopped;
                return stopped;
            }
            session.stopping = false;
            finish<Config>(result);
            return result;
        }
        if constexpr (!synchronous)
        {
            return status::ok;
        }
        return wait_for_completion<Config>();
    }

    template<typename Config>
    static status wait_for_completion() noexcept
    {
        auto&      session = state<Config>();
        const auto start   = HAL_GetTick();
        // Completion releases the slot. A failed stop publishes an error but retains ownership.
        while (session.active.load(std::memory_order_acquire))
        {
            const auto current = session.result.load(std::memory_order_acquire);
            if (current != status::busy)
            {
                return current;
            }
            if (HAL_GetTick() - start >= timeout_for<Config>())
            {
                const auto stopped = cancel<Config>(status::timeout);
                return stopped == status::ok ? status::timeout : stopped;
            }
        }
        return session.result.load(std::memory_order_relaxed);
    }

    /// @brief Submits the configured transfer to the backend driver.
    template<typename Config, auto Handler, typename Sample>
    static status submit(const std::span<const Sample> transmit_buffer, const std::span<Sample> receive_buffer,
                         const std::uint16_t address = 0U, const bool combined = false) noexcept
    {
        constexpr bool synchronous = std::is_same_v<decltype(Handler), std::nullptr_t>;
        constexpr auto mode        = configured_transfer_mode<Config>();
        if constexpr (mode == transfer_mode::automatic || (!synchronous && mode == transfer_mode::polled))
        {
            return status::unsupported;
        }
        if (transmit_buffer.empty() && receive_buffer.empty())
        {
            return status::invalid_argument;
        }
        if (transmit_buffer.size() > UINT16_MAX || receive_buffer.size() > UINT16_MAX)
        {
            return status::invalid_argument;
        }
        auto& session = state<Config>();
        if (!session.initialized.load(std::memory_order_acquire))
        {
            return session.active.load(std::memory_order_acquire) ? status::busy : status::unsupported;
        }
        if (!serial_claim<Config>(session.active))
        {
            return status::busy;
        }
        auto& device_handle = driver::template handle<Config>();
        if (!driver::ready(device_handle))
        {
            session.active.store(false, std::memory_order_release);
            return status::busy;
        }
        if constexpr (mode == transfer_mode::dma)
        {
#if defined(DMA_CIRCULAR)
            if ((device_handle.hdmatx != nullptr && device_handle.hdmatx->Init.Mode == DMA_CIRCULAR) ||
                (device_handle.hdmarx != nullptr && device_handle.hdmarx->Init.Mode == DMA_CIRCULAR))
            {
                session.active.store(false);
                return status::unsupported;
            }
#elif defined(DMA_LINKEDLIST_CIRCULAR)
            if ((device_handle.hdmatx != nullptr && device_handle.hdmatx->Mode == DMA_LINKEDLIST_CIRCULAR) ||
                (device_handle.hdmarx != nullptr && device_handle.hdmarx->Mode == DMA_LINKEDLIST_CIRCULAR))
            {
                session.active.store(false);
                return status::unsupported;
            }
#endif
        }
        if constexpr (mode == transfer_mode::polled)
        {
            const auto result = driver::template start<Config>(device_handle, transmit_buffer, receive_buffer, address,
                                                               true, !combined);
            session.result.store(result, std::memory_order_relaxed);
            session.active.store(false, std::memory_order_release);
            return result;
        }
        else if constexpr (driver::callbacks)
        {
            return submit_with_callbacks<Config, Handler>(transmit_buffer, receive_buffer, address, combined);
        }
        else
        {
            session.active.store(false);
            return status::unsupported;
        }
    }
    /// @brief Writes data using the configured backend.
    template<typename Config, auto Handler>
    static status write(std::span<const std::uint8_t> transmit_buffer, std::uint16_t address = 0U) noexcept
    {
        return submit<Config, Handler, std::uint8_t>(transmit_buffer, {}, address);
    }
    /// @brief Reads data using the configured backend.
    template<typename Config, auto Handler>
    static status read(std::span<std::uint8_t> receive_buffer, std::uint16_t address = 0U) noexcept
    {
        return submit<Config, Handler, std::uint8_t>({}, receive_buffer, address);
    }
    /// @brief Transfers data using the configured peripheral.
    template<typename Config, auto Handler>
    static status transfer(std::span<const std::uint8_t> transmit_buffer,
                           std::span<std::uint8_t>       receive_buffer) noexcept
    {
        if (!transmit_buffer.empty() && !receive_buffer.empty() && transmit_buffer.size() != receive_buffer.size())
        {
            return status::invalid_argument;
        }
        return submit<Config, Handler, std::uint8_t>(transmit_buffer, receive_buffer);
    }
    /// @brief Starts a write followed by a read using the configured backend.
    template<typename Config, auto Handler>
    static status write_read(std::span<const std::uint8_t> transmit_buffer, std::span<std::uint8_t> receive_buffer,
                             std::uint16_t address) noexcept
    {
        if (transmit_buffer.empty() || receive_buffer.empty())
        {
            return status::invalid_argument;
        }
        return submit<Config, Handler, std::uint8_t>(transmit_buffer, receive_buffer, address, true);
    }
    /// @brief Transmits data using the configured peripheral.
    template<typename Config, auto Handler>
    static status transmit(std::span<const std::uint16_t> transmit_buffer) noexcept
    {
        return submit<Config, Handler, std::uint16_t>(transmit_buffer, {});
    }
    /// @brief Receives data using the configured peripheral.
    template<typename Config, auto Handler>
    static status receive(std::span<std::uint16_t> receive_buffer) noexcept
    {
        return submit<Config, Handler, std::uint16_t>({}, receive_buffer);
    }
    /// @brief Handles the interrupt for the serial transfer.
    template<typename Config>
    static status handle_interrupt() noexcept
    {
        if (!state<Config>().initialized.load() && !state<Config>().active.load())
        {
            return status::unsupported;
        }
        auto& device_handle = driver::template handle<Config>();
        if constexpr (Kind == peripheral_kind::i2c)
        {
            HAL_I2C_EV_IRQHandler(&device_handle);
            HAL_I2C_ER_IRQHandler(&device_handle);
        }
        if constexpr (Kind == peripheral_kind::spi)
        {
            HAL_SPI_IRQHandler(&device_handle);
        }
        if constexpr (Kind == peripheral_kind::uart)
        {
            HAL_UART_IRQHandler(&device_handle);
        }
        if constexpr (Kind == peripheral_kind::i2s)
        {
            if constexpr (requires { driver::dispatch_interrupt(device_handle); })
            {
                driver::dispatch_interrupt(device_handle);
            }
            else
            {
                HAL_I2S_IRQHandler(&device_handle);
            }
        }
        return status::ok;
    }
    /// @brief Handles the DMA interrupt for the serial transfer.
    template<typename Config>
    static status handle_dma_interrupt() noexcept
    {
        if (!state<Config>().initialized.load() && !state<Config>().active.load())
        {
            return status::unsupported;
        }
        auto& device_handle = driver::template handle<Config>();
        if (device_handle.hdmatx != nullptr)
        {
            HAL_DMA_IRQHandler(device_handle.hdmatx);
        }
        if (device_handle.hdmarx != nullptr && device_handle.hdmarx != device_handle.hdmatx)
        {
            HAL_DMA_IRQHandler(device_handle.hdmarx);
        }
        return status::ok;
    }
};
/** Independent UART direction ownership; error callbacks stop DMA before returning buffers. */
template<typename Driver>
struct uart_engine
{
    using driver        = Driver;
    using handle_type   = typename driver::handle_type;
    using callback_type = void (*)(handle_type*);
    struct async_operation : serial_slot
    {
        bool stopping{};
        void (*notify)(status) noexcept {};
        std::size_t   generation{};
        callback_type previous{};
    };
    template<typename Slot>
    struct basic_context
    {
        Slot                tx{}, rx{};
        bool                initialized{};
        std::atomic<status> result{status::unsupported};
    };
    struct interrupt_context : basic_context<async_operation>
    {
        bool          error_installed{}, aborting{}, streaming{};
        callback_type error{};
        // Only RX can own a receive-to-idle buffer or an event callback.
        void (*receive)(status, std::span<std::uint8_t>) noexcept {};
        std::span<std::uint8_t> buffer;
        void (*event)(handle_type*, std::uint16_t){};
    };
    struct dma_context : interrupt_context
    {
        std::size_t position{};
        bool        circular{}, pending_full{};
    };
    /// @brief Returns the stored state associated with the configuration.
    template<typename Config>
    static auto& state() noexcept
    {
        constexpr auto mode = configured_transfer_mode<Config>();
        static std::conditional_t<mode == transfer_mode::polled, basic_context<serial_slot>,
                                  std::conditional_t<mode == transfer_mode::dma, dma_context, interrupt_context>>
            value{};
        return value;
    }
    /// @brief Returns the state associated with the selected transfer direction.
    template<typename Config>
    static auto& direction(bool is_transmit) noexcept
    {
        auto& session = state<Config>();
        return is_transmit ? session.tx : session.rx;
    }
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        auto& session = state<Config>();
        if (session.tx.active.load(std::memory_order_acquire) || session.rx.active.load(std::memory_order_acquire))
        {
            return status::busy;
        }
        session.initialized = false;
        if constexpr (configured_transfer_mode<Config>() == transfer_mode::automatic ||
                      (!driver::callbacks && configured_transfer_mode<Config>() != transfer_mode::polled))
        {
            return status::unsupported;
        }
        auto result = driver::template initialize<Config>();
        if constexpr (configured_transfer_mode<Config>() == transfer_mode::dma &&
                      requires { Config::binding::configure_dma(driver::template handle<Config>()); })
        {
            if (result == status::ok)
            {
                result = microhal::detail::as_status(
                    [] { return Config::binding::configure_dma(driver::template handle<Config>()); });
            }
        }
        session.initialized = result == status::ok;
        session.tx.result.store(result, std::memory_order_relaxed);
        session.rx.result.store(result, std::memory_order_relaxed);
        session.result.store(result, std::memory_order_release);
        return result;
    }
    /// @brief Completes the current operation and updates its state.
    template<typename Config>
    static void finish(bool is_transmit, status result, std::span<std::uint8_t> bytes = {}) noexcept
    {
        auto& session      = state<Config>();
        auto& requested_op = direction<Config>(is_transmit);
        if (!requested_op.active)
        {
            return;
        }
        if constexpr (driver::callbacks)
        {
            auto& device_handle = driver::template handle<Config>();
            (is_transmit ? driver::tx_callback(device_handle) : driver::rx_callback(device_handle)) =
                requested_op.previous;
            if constexpr (driver::idle_supported)
            {
                if (!is_transmit && session.streaming)
                {
                    driver::event_callback(device_handle) = session.event;
                }
            }
            if (!(is_transmit ? session.rx.active.load() : session.tx.active.load()))
            {
                driver::error_callback(device_handle) = session.error;
                session.error_installed               = false;
            }
        }
        const auto notify   = requested_op.notify;
        const auto receive  = is_transmit ? nullptr : session.receive;
        requested_op.notify = nullptr;
        if (!is_transmit)
        {
            session.receive   = nullptr;
            session.buffer    = {};
            session.streaming = false;
        }
        requested_op.result.store(result, std::memory_order_release);
        session.result.store(result, std::memory_order_release);
        requested_op.stopping = false;
        requested_op.active.store(false, std::memory_order_release);
        if (receive != nullptr)
        {
            receive(result, result == status::ok ? bytes : std::span<std::uint8_t>{});
        }
        else if (notify != nullptr)
        {
            notify(result);
        }
    }
    /// @brief Cancels the active transfer and updates its completion state.
    template<typename Config>
    static status cancel(bool is_transmit, status reason) noexcept
    {
        auto& requested_op = direction<Config>(is_transmit);
        if (!requested_op.active)
        {
            return status::ok;
        }
        constexpr bool polled = configured_transfer_mode<Config>() == transfer_mode::polled;
        if constexpr (!polled)
        {
            requested_op.stopping    = true;
            state<Config>().aborting = true;
        }
        const auto stopped = driver::stop_direction(driver::template handle<Config>(), is_transmit);
        if constexpr (!polled)
        {
            state<Config>().aborting = false;
        }
        if (stopped != status::ok)
        {
            requested_op.result    = stopped;
            state<Config>().result = stopped;
            return stopped;
        }
        if constexpr (polled)
        {
            requested_op.result.store(reason, std::memory_order_relaxed);
            state<Config>().result.store(reason, std::memory_order_relaxed);
            requested_op.active.store(false, std::memory_order_release);
        }
        else
        {
            finish<Config>(is_transmit, reason);
        }
        return status::ok;
    }
    /// @brief Handles completion of a transmit operation.
    template<typename Config>
    static void tx_completed(handle_type* device_handle) noexcept
    {
        if (device_handle == &driver::template handle<Config>() && !state<Config>().tx.stopping)
        {
            finish<Config>(true, status::ok);
        }
    }
    /// @brief Handles completion of a receive operation.
    template<typename Config>
    static void rx_completed(handle_type* device_handle) noexcept
    {
        if (device_handle == &driver::template handle<Config>() && !state<Config>().rx.stopping &&
            !state<Config>().streaming)
        {
            finish<Config>(false, status::ok);
        }
    }
    /// @brief Handles failure of the active transfer.
    template<typename Config>
    static void failed(handle_type* device_handle) noexcept
    {
        if (device_handle != &driver::template handle<Config>())
        {
            return;
        }
        if (state<Config>().aborting)
        {
            return;
        }
        const auto error    = driver::error(*device_handle);
        const auto result   = error == status::ok ? status::io_error : error;
        bool       tx_error = !state<Config>().rx.active.load();
        bool       rx_error = true;
        if constexpr (requires {
                          driver::transmit_error(*device_handle);
                          driver::receive_error(*device_handle);
                      })
        {
            tx_error = driver::transmit_error(*device_handle);
            rx_error = driver::receive_error(*device_handle);
        }
        const auto tx_generation = state<Config>().tx.generation;
        if (rx_error)
        {
            (void)cancel<Config>(false, result);
        }
        if (tx_error && state<Config>().tx.generation == tx_generation)
        {
            (void)cancel<Config>(true, result);
        }
    }
    /// @brief Handles a backend event for the active operation.
    template<typename Config>
    static void event(handle_type* device_handle, std::uint16_t position) noexcept
    {
        auto& session = state<Config>();
        if (device_handle != &driver::template handle<Config>() || !session.rx.active || session.rx.stopping ||
            !session.streaming || position > session.buffer.size())
        {
            return;
        }
        if constexpr (configured_transfer_mode<Config>() == transfer_mode::dma)
        {
            if (session.circular)
            {
                return circular_event<Config>(device_handle, position);
            }
            // DMA half-transfer is progress, not the end of a finite receive.
            if (!driver::direction_ready(*device_handle, false))
            {
                return;
            }
        }
        finish<Config>(false, status::ok, session.buffer.first(position));
    }
    template<typename Config>
    static void circular_event(handle_type* device_handle, std::size_t end) noexcept
    {
        auto&      requested_op = state<Config>();
        const auto generation   = requested_op.rx.generation;
        bool       half         = false;
        bool       full         = false;
        if constexpr (requires {
                          driver::half_event(*device_handle);
                          driver::full_event(*device_handle);
                      })
        {
            half = driver::half_event(*device_handle);
            full = driver::full_event(*device_handle);
        }
        // IDLE may run before a pending DMA half/full interrupt from the same cycle.
        if (half && (requested_op.pending_full ||
                     (end <= requested_op.position && requested_op.position != requested_op.buffer.size())))
        {
            return;
        }
        if (full && requested_op.pending_full)
        {
            requested_op.pending_full = false;
            return;
        }
        if (end == requested_op.position || (end == 0U && requested_op.position == requested_op.buffer.size()))
        {
            return;
        }
        auto deliver = [&](std::size_t first, std::size_t last)
        {
            if (last > first && requested_op.receive != nullptr)
            {
                requested_op.receive(status::ok, requested_op.buffer.subspan(first, last - first));
            }
        };
        const auto previous = requested_op.position;
        if (!half && !full && end < previous && previous != requested_op.buffer.size())
        {
            requested_op.pending_full = true;
        }
        requested_op.position = end;
        if (end < previous)
        {
            deliver(previous, requested_op.buffer.size());
            if (!requested_op.rx.active || requested_op.rx.stopping || requested_op.rx.generation != generation)
            {
                return;
            }
            deliver(0U, end);
        }
        else
        {
            deliver(previous, end);
        }
    }
    /// @brief Installs the associated backend resource or callback.
    template<typename Config>
    static void install(bool is_transmit) noexcept
    {
        auto& session         = state<Config>();
        auto& requested_op    = direction<Config>(is_transmit);
        auto& device_handle   = driver::template handle<Config>();
        auto& callback        = is_transmit ? driver::tx_callback(device_handle) : driver::rx_callback(device_handle);
        requested_op.previous = callback;
        callback              = is_transmit ? tx_completed<Config> : rx_completed<Config>;
        if (!session.error_installed)
        {
            session.error                         = driver::error_callback(device_handle);
            driver::error_callback(device_handle) = failed<Config>;
            session.error_installed               = true;
        }
    }
    /// @brief Invokes the configured completion handler.
    template<auto Handler>
    static void notify(status result) noexcept
    {
        if constexpr (requires { Handler(result); })
        {
            Handler(result);
        }
        else
        {
            Handler();
        }
    }
    template<typename Config, auto Handler>
    static status submit_with_callbacks(std::span<const std::uint8_t> transmit_buffer,
                                        std::span<std::uint8_t>       receive_buffer) noexcept
    {
        constexpr bool sync          = std::is_same_v<decltype(Handler), std::nullptr_t>;
        const bool     transmit      = !transmit_buffer.empty();
        auto&          session       = state<Config>();
        auto&          requested_op  = direction<Config>(transmit);
        auto&          device_handle = driver::template handle<Config>();
        requested_op.result.store(status::busy, std::memory_order_relaxed);
        session.result.store(status::busy, std::memory_order_relaxed);
        ++requested_op.generation;
        requested_op.stopping = false;
        if constexpr (sync)
        {
            requested_op.notify = nullptr;
        }
        else
        {
            requested_op.notify = notify<Handler>;
        }
        install<Config>(transmit);
        const auto result =
            driver::template start<Config>(device_handle, transmit_buffer, receive_buffer, 0, true, true);
        if (result != status::ok)
        {
            return handle_start_failure<Config>(transmit, result);
        }
        if constexpr (!sync)
        {
            return status::ok;
        }
        const auto start = HAL_GetTick();
        while (requested_op.active.load(std::memory_order_acquire))
        {
            const auto current = requested_op.result.load(std::memory_order_acquire);
            if (current != status::busy)
            {
                return current;
            }
            if (HAL_GetTick() - start >= timeout_for<Config>())
            {
                const auto stopped = cancel<Config>(transmit, status::timeout);
                return stopped == status::ok ? status::timeout : stopped;
            }
        }
        return requested_op.result.load(std::memory_order_relaxed);
    }

    template<typename Config>
    static status handle_start_failure(bool transmit, status result) noexcept
    {
        auto& requested_op  = direction<Config>(transmit);
        requested_op.notify = nullptr;
        if (result == status::unsupported || result == status::busy || result == status::invalid_argument)
        {
            finish<Config>(transmit, result);
        }
        else
        {
            (void)cancel<Config>(transmit, result);
        }
        return requested_op.active ? requested_op.result.load() : result;
    }

    /// @brief Submits the configured transfer to the backend driver.
    template<typename Config, auto Handler>
    static status submit(std::span<const std::uint8_t> transmit_buffer, std::span<std::uint8_t> receive_buffer) noexcept
    {
        constexpr auto mode = configured_transfer_mode<Config>();
        constexpr bool sync = std::is_same_v<decltype(Handler), std::nullptr_t>;
        if constexpr (mode == transfer_mode::automatic || (!sync && mode == transfer_mode::polled))
        {
            return status::unsupported;
        }
        const bool transmit = !transmit_buffer.empty();
        if ((transmit_buffer.empty() && receive_buffer.empty()) || transmit_buffer.size() > UINT16_MAX ||
            receive_buffer.size() > UINT16_MAX)
        {
            return status::invalid_argument;
        }
        auto& session      = state<Config>();
        auto& requested_op = direction<Config>(transmit);
        if (!session.initialized)
        {
            return status::unsupported;
        }
        if (!serial_claim<Config>(requested_op.active))
        {
            return status::busy;
        }
        auto& device_handle = driver::template handle<Config>();
        if (!driver::direction_ready(device_handle, transmit))
        {
            requested_op.active.store(false, std::memory_order_release);
            return status::busy;
        }
        if constexpr (mode == transfer_mode::dma)
        {
            if (!transmit && driver::circular(device_handle))
            {
                requested_op.active = false;
                return status::unsupported;
            }
            if constexpr (requires { driver::tx_circular(device_handle); })
            {
                if (transmit && driver::tx_circular(device_handle))
                {
                    requested_op.active = false;
                    return status::unsupported;
                }
            }
        }
        if constexpr (mode == transfer_mode::polled)
        {
            const auto result =
                driver::template start<Config>(device_handle, transmit_buffer, receive_buffer, 0, true, true);
            // No completion ISR in polled mode: publish both status values with the slot release.
            requested_op.result.store(result, std::memory_order_relaxed);
            session.result.store(result, std::memory_order_relaxed);
            requested_op.active.store(false, std::memory_order_release);
            return result;
        }
        else if constexpr (driver::callbacks)
        {
            return submit_with_callbacks<Config, Handler>(transmit_buffer, receive_buffer);
        }
        requested_op.active = false;
        return status::unsupported;
    }
    /// @brief Starts the configured UART receive stream.
    template<typename Config, auto Handler, bool Circular>
    static status start_stream(std::span<std::uint8_t> buffer) noexcept
    {
        static_assert(valid_uart_receive_handler<Handler>());
        constexpr auto mode = configured_transfer_mode<Config>();
        if constexpr (!driver::idle_supported || !driver::callbacks ||
                      (mode != transfer_mode::interrupt && mode != transfer_mode::dma) ||
                      (Circular && mode != transfer_mode::dma))
        {
            return status::unsupported;
        }
        else
        {
            if (buffer.empty() || buffer.size() > UINT16_MAX || (Circular && buffer.size() < 2U))
            {
                return status::invalid_argument;
            }
            auto& session      = state<Config>();
            auto& requested_op = session.rx;
            if (!session.initialized)
            {
                return status::unsupported;
            }
            if (!serial_claim<Config>(requested_op.active))
            {
                return status::busy;
            }
            auto& device_handle = driver::template handle<Config>();
            if (!driver::direction_ready(device_handle, false))
            {
                requested_op.active = false;
                return status::busy;
            }
            if constexpr (mode == transfer_mode::dma)
            {
                if (driver::circular(device_handle) != Circular)
                {
                    requested_op.active = false;
                    return status::unsupported;
                }
            }
            requested_op.result.store(status::busy, std::memory_order_relaxed);
            session.result.store(status::busy, std::memory_order_relaxed);
            ++requested_op.generation;
            requested_op.stopping = false;
            session.streaming     = true;
            if constexpr (mode == transfer_mode::dma)
            {
                session.circular     = Circular;
                session.pending_full = false;
                session.position     = 0;
            }
            session.buffer      = buffer;
            requested_op.notify = nullptr;
            session.receive     = [](status result, std::span<std::uint8_t> bytes) noexcept { Handler(result, bytes); };
            install<Config>(false);
            session.event                         = driver::event_callback(device_handle);
            driver::event_callback(device_handle) = event<Config>;
            const auto result                     = driver::template start_idle<Config>(device_handle, buffer);
            if (result != status::ok)
            {
                session.receive = nullptr;
                return handle_start_failure<Config>(false, result);
            }
            return status::ok;
        }
    }
    /// @brief Starts UART reception until the buffer fills or the line becomes idle.
    template<typename Config, auto Handler>
    static status start_receive_to_idle(std::span<std::uint8_t> bytes) noexcept
    {
        return start_stream<Config, Handler, false>(bytes);
    }
    /// @brief Starts continuous reception into a circular buffer.
    template<typename Config, auto Handler>
    static status start_circular_rx(std::span<std::uint8_t> bytes) noexcept
    {
        return start_stream<Config, Handler, true>(bytes);
    }
    /// @brief Writes data using the configured backend.
    template<typename Config, auto Handler>
    static status write(std::span<const std::uint8_t> bytes) noexcept
    {
        return submit<Config, Handler>(bytes, {});
    }
    /// @brief Reads data using the configured backend.
    template<typename Config, auto Handler>
    static status read(std::span<std::uint8_t> bytes) noexcept
    {
        return submit<Config, Handler>({}, bytes);
    }
    /// @brief Attempts to abort the transmit for the UART peripheral.
    template<typename Config>
    static status abort_tx() noexcept
    {
        return cancel<Config>(true, status::error);
    }
    /// @brief Attempts to abort the receive for the UART peripheral.
    template<typename Config>
    static status abort_rx() noexcept
    {
        return cancel<Config>(false, status::error);
    }
    /// @brief Attempts to cancel the active peripheral operation.
    template<typename Config>
    static status abort() noexcept
    {
        const auto transmit_buffer = abort_tx<Config>();
        const auto receive_buffer  = abort_rx<Config>();
        return transmit_buffer == status::ok ? receive_buffer : transmit_buffer;
    }
    /// @brief Queries the current or most recently completed transmit status.
    template<typename Config>
    static status tx_status() noexcept
    {
        return state<Config>().tx.result.load(std::memory_order_acquire);
    }
    /// @brief Queries the current or most recently completed receive status.
    template<typename Config>
    static status rx_status() noexcept
    {
        return state<Config>().rx.result.load(std::memory_order_acquire);
    }
    /// @brief Queries the current or most recently completed transfer status.
    template<typename Config>
    static status transfer_status() noexcept
    {
        auto&      session   = state<Config>();
        const bool tx_active = session.tx.active.load(std::memory_order_acquire);
        if (tx_active)
        {
            const auto result = tx_status<Config>();
            if (result != status::busy)
            {
                return result;
            }
        }
        if (session.rx.active.load(std::memory_order_acquire))
        {
            return rx_status<Config>();
        }
        return tx_active ? status::busy : session.result.load(std::memory_order_acquire);
    }
    /// @brief Handles the interrupt for the UART peripheral.
    template<typename Config>
    static status handle_interrupt() noexcept
    {
        if (!state<Config>().initialized)
        {
            return status::unsupported;
        }
        driver::interrupt(driver::template handle<Config>());
        return status::ok;
    }
    /// @brief Handles the DMA interrupt for the UART peripheral.
    template<typename Config>
    static status handle_dma_interrupt() noexcept
    {
        if (!state<Config>().initialized)
        {
            return status::unsupported;
        }
        driver::dma_interrupt(driver::template handle<Config>());
        return status::ok;
    }
};

/// @brief Stands in for an I2S engine that is not compiled into this build.
struct unsupported_i2s_engine
{
    /// @brief Reports that the configured engine is unavailable.
    template<typename Config>
    static status initialize() noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that the configured engine is unavailable.
    template<typename Config, auto Handler>
    static status transmit(std::span<const std::uint16_t> /*unused*/) noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that the configured engine is unavailable.
    template<typename Config, auto Handler>
    static status receive(std::span<std::uint16_t> /*unused*/) noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that the configured engine is unavailable.
    template<typename Config>
    static status abort() noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that the configured engine is unavailable.
    template<typename Config>
    static status transfer_status() noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that the configured engine is unavailable.
    template<typename Config>
    static status handle_interrupt() noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that the configured engine is unavailable.
    template<typename Config>
    static status handle_dma_interrupt() noexcept
    {
        return status::unsupported;
    }
};

#if MICROHAL_STM32_HAL_HAS_SPI && defined(HAL_I2S_MODULE_ENABLED) && defined(I2S_STANDARD_PHILIPS)
using spi_i2s_engine = serial_engine<peripheral_kind::i2s>;
#else
using spi_i2s_engine = unsupported_i2s_engine;
#endif

#if MICROHAL_STM32_HAL_HAS_SAI
using sai_engine = serial_engine<peripheral_kind::i2s, sai_driver>;

/**
 * Automatic-mode SAI operations. They share sai_engine's per-configuration state, so the facade's
 * transfer_status(), handle_interrupt() and handle_dma_interrupt() also report and dispatch automatic
 * transfers. Blocking calls are polled; start_dma_tx() completes from the DMA and SAI interrupts.
 */
template<typename Config>
struct sai_automatic_api
{
    using engine = sai_engine;
    using driver = sai_driver;

    /// @brief Initializes the block and, when DMA is requested, lets the board link its DMA handles.
    static status initialize() noexcept
    {
        auto& session = engine::state<Config>();
        if (session.active.load(std::memory_order_acquire))
        {
            return status::busy;
        }
        session.initialized.store(false, std::memory_order_relaxed);
        auto result = driver::initialize<Config>();
        if constexpr (Config::enable_dma &&
                      requires(SAI_HandleTypeDef& device_handle) { Config::binding::configure_dma(device_handle); })
        {
            if (result == status::ok)
            {
                result = microhal::detail::as_status(
                    [] { return Config::binding::configure_dma(driver::handle<Config>()); });
            }
        }
        session.result.store(result, std::memory_order_relaxed);
        session.initialized.store(result == status::ok, std::memory_order_release);
        return result;
    }
    /// @brief Transmits samples with a polled transfer.
    static status transmit_blocking(const std::span<const std::uint16_t> samples) noexcept
    {
        return polled(samples, {});
    }
    /// @brief Receives samples with a polled transfer.
    static status receive_blocking(const std::span<std::uint16_t> samples) noexcept { return polled({}, samples); }
#if defined(USE_HAL_SAI_REGISTER_CALLBACKS) && USE_HAL_SAI_REGISTER_CALLBACKS == 1
    static status abort() noexcept { return engine::abort<Config>(); }
    /// @brief Starts a finite DMA transmit that reports completion to @p Handler.
    template<auto Handler>
    static status start_dma_tx(const std::span<const std::uint16_t> samples) noexcept
    {
        if (samples.empty() || samples.size() > UINT16_MAX)
        {
            return status::invalid_argument;
        }
        auto& session = engine::state<Config>();
        if (!session.initialized.load(std::memory_order_acquire))
        {
            return session.active.load(std::memory_order_acquire) ? status::busy : status::unsupported;
        }
        if (!serial_claim<Config>(session.active))
        {
            return status::busy;
        }
        auto& device_handle = driver::handle<Config>();
        if (!driver::ready(device_handle))
        {
            session.active.store(false, std::memory_order_release);
            return status::busy;
        }
        session.stopping.store(false, std::memory_order_relaxed);
        session.result.store(status::busy, std::memory_order_relaxed);
        session.notify                        = engine::notify<Handler>;
        session.tx                            = driver::tx_callback(device_handle);
        session.rx                            = driver::rx_callback(device_handle);
        session.error                         = driver::error_callback(device_handle);
        driver::tx_callback(device_handle)    = engine::completed<Config>;
        driver::rx_callback(device_handle)    = engine::completed<Config>;
        driver::error_callback(device_handle) = engine::failed<Config>;
        const auto result = driver::start<Config, transfer_mode::dma>(device_handle, samples, {}, 0U, true, true);
        if (result == status::ok)
        {
            return status::ok;
        }
        session.notify = nullptr;
        // Rejections leave the block untouched; a HAL failure may have started DMA and must be stopped first.
        if (result != status::unsupported && result != status::invalid_argument && result != status::busy)
        {
            session.stopping    = true;
            const auto stopped  = driver::stop(device_handle);
            session.initialized = false;
            if (stopped != status::ok)
            {
                session.result = stopped;
                return stopped;
            }
            session.stopping = false;
        }
        engine::finish<Config>(result);
        return result;
    }
#endif

private:
    static status polled(const std::span<const std::uint16_t> transmit_buffer,
                         const std::span<std::uint16_t>       receive_buffer) noexcept
    {
        if ((transmit_buffer.empty() && receive_buffer.empty()) || transmit_buffer.size() > UINT16_MAX ||
            receive_buffer.size() > UINT16_MAX)
        {
            return status::invalid_argument;
        }
        auto& session = engine::state<Config>();
        if (!session.initialized.load(std::memory_order_acquire))
        {
            return session.active.load(std::memory_order_acquire) ? status::busy : status::unsupported;
        }
        if (!serial_claim<Config>(session.active))
        {
            return status::busy;
        }
        auto&      device_handle = driver::handle<Config>();
        const auto result        = driver::ready(device_handle)
                                       ? driver::start<Config, transfer_mode::polled>(device_handle, transmit_buffer,
                                                                                      receive_buffer, 0U, true, true)
                                       : status::busy;
        session.result.store(result, std::memory_order_relaxed);
        session.active.store(false, std::memory_order_release);
        return result;
    }
};
#else
using sai_engine = unsupported_i2s_engine;
#endif

/**
 * Routes each I2S configuration to the SAI engine when its base address selects an SAI audio block and to
 * the SPI/I2S engine otherwise. SAI addresses never fall back to SPI/I2S, even when the SAI HAL is disabled.
 */
template<typename SpiEngine, typename SaiEngine>
struct i2s_router
{
    /// @brief Engine serving @p Config.
    template<typename Config>
    using engine = std::conditional_t<sai_block_config<Config>(), SaiEngine, SpiEngine>;
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        return engine<Config>::template initialize<Config>();
    }
    /// @brief Transmits samples using the configured transfer mode.
    template<typename Config, auto Handler>
    static status transmit(std::span<const std::uint16_t> transmit_buffer) noexcept
    {
        return engine<Config>::template transmit<Config, Handler>(transmit_buffer);
    }
    /// @brief Receives samples using the configured transfer mode.
    template<typename Config, auto Handler>
    static status receive(std::span<std::uint16_t> receive_buffer) noexcept
    {
        return engine<Config>::template receive<Config, Handler>(receive_buffer);
    }
    /// @brief Attempts to cancel the active peripheral operation.
    template<typename Config>
    static status abort() noexcept
    {
        return engine<Config>::template abort<Config>();
    }
    /// @brief Queries the current or most recently completed transfer status.
    template<typename Config>
    static status transfer_status() noexcept
    {
        return engine<Config>::template transfer_status<Config>();
    }
    /// @brief Handles the peripheral interrupt.
    template<typename Config>
    static status handle_interrupt() noexcept
    {
        return engine<Config>::template handle_interrupt<Config>();
    }
    /// @brief Handles the DMA interrupt.
    template<typename Config>
    static status handle_dma_interrupt() noexcept
    {
        return engine<Config>::template handle_dma_interrupt<Config>();
    }
};
}  // namespace microhal::backends::stm32::hal

namespace microhal
{
#if MICROHAL_STM32_HAL_HAS_I2C
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<stm32_hal_tag, peripheral_kind::i2c> : backends::stm32::hal::serial_engine<peripheral_kind::i2c>
{
};
#endif
#if MICROHAL_STM32_HAL_HAS_SPI
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<stm32_hal_tag, peripheral_kind::spi> : backends::stm32::hal::serial_engine<peripheral_kind::spi>
{
};
#endif
#if MICROHAL_STM32_HAL_HAS_UART
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<stm32_hal_tag, peripheral_kind::uart>
    : backends::stm32::hal::uart_engine<backends::stm32::hal::serial_driver<peripheral_kind::uart>>
{
};
#endif
#if (MICROHAL_STM32_HAL_HAS_SPI && defined(HAL_I2S_MODULE_ENABLED) && defined(I2S_STANDARD_PHILIPS)) || \
    MICROHAL_STM32_HAL_HAS_SAI
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<stm32_hal_tag, peripheral_kind::i2s>
    : backends::stm32::hal::i2s_router<backends::stm32::hal::spi_i2s_engine, backends::stm32::hal::sai_engine>
{
};
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<stm32_ll_tag, peripheral_kind::i2s> : serial_mode_api<stm32_hal_tag, peripheral_kind::i2s>
{
};
#endif
}  // namespace microhal

#endif  // MICROHAL_BACKENDS_STM32_HAL_SERIAL_MODES_HPP
