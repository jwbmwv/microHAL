// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief Kinetis serial transfer-mode implementations.
 */
#pragma once

#ifndef MICROHAL_BACKENDS_KINETIS_ESPRESSO_SERIAL_MODES_HPP
#define MICROHAL_BACKENDS_KINETIS_ESPRESSO_SERIAL_MODES_HPP

#include <microutil/counter.hpp>
#include "microhal/core/traits.hpp"
#include <array>
#include <atomic>
#include <span>
#include <type_traits>

// Native resource contract (Config::binding):
// - instance: a non-null I2C_Type*, LPI2C_Type*, SPI_Type*, LPSPI_Type*,
//   UART_Type*, LPUART_Type*, or I2S_Type* matching the facade.
// - source_clock_hz: the actual enabled peripheral input clock.
// - now_ms(): wrapping uint32_t monotonic milliseconds, required for synchronous
//   calls, even when the selected engine is interrupt/DMA.
// - idle(): optional bounded wait/yield hook; it must not mask completion IRQs.
// - I2C/SAI DMA: dma_handle; UART/LPUART DMA: tx_dma_handle and rx_dma_handle;
//   DSPI EDMA: rx_dma_handle, intermediary_dma_handle, tx_dma_handle;
//   LPSPI EDMA: rx_dma_handle and tx_dma_handle.
// DMA resources are actual initialized edma_handle_t*/dma_handle_t*, never
// channel numbers. EDMA is preferred if both drivers are present. The board owns
// clock gates, pin mux, DMA/DMAMUX initialization, channel/request routing, IRQ
// priorities, and DMA cache maintenance/alignment. Reserve these resources for
// this engine: do not replace the SDK's callbacks/handles from legacy code.
// SPI optionally accepts sdk_config (typed SDK master config) and transfer_flags
// (native CTAR/PCS/continuous flags). UART optionally accepts a typed sdk_config.
// SAI uses modern >=2.4 transceiver APIs: Philips stereo 16-bit, channel 0,
// asynchronous clocking, master/slave TX/RX. Master clock output is board-owned
// and enable_master_clock=true is explicitly rejected here.
// Buffers must remain valid until completion/abort; async errors are also
// observable with transfer_status(). Abort suppresses the user callback.
// Polled paths are direct register/FIFO engines, never SDK blocking calls or
// IRQ-state-machine pumping. They use timeout_ms (default 1000ms) for the entire
// operation plus a stagnant-clock watchdog. Polled I2C combined transactions are
// unsupported; LPI2C polled RX is limited to one receive command (256 bytes).
// Polled SPI accepts CTAR0 (8-bit), PCS, and within-transfer continuous PCS only;
// every operation releases PCS. LPI2C polling errors disable the master:
// initialize() is required before reuse. SAI TX completion, like the SDK's TX
// callback, denotes buffer consumption, not final on-wire bit completion.
// Classic I2C cancellation/errors disable the controller without invoking the
// SDK's potentially unbounded abort; initialize() is required before reuse.
// A still-busy bus reports timeout even though local buffer access is stopped.

// These engines deliberately do not call the SDK's blocking transfer routines:
// several MCUXpresso drivers default to an infinite retry count.
#if MICROHAL_KINETIS_SDK_PRESENT
#if __has_include("fsl_dspi.h")
#include "fsl_dspi.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_DSPI 1
#else
#define MICROHAL_KINETIS_SERIAL_DSPI 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_lpspi.h")
#include "fsl_lpspi.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_LPSPI 1
#else
#define MICROHAL_KINETIS_SERIAL_LPSPI 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_sai.h")
#include "fsl_sai.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_SAI 1
#else
#define MICROHAL_KINETIS_SERIAL_SAI 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_i2c_edma.h")
#include "fsl_i2c_edma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_I2C_EDMA 1
#else
#define MICROHAL_KINETIS_SERIAL_I2C_EDMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_lpi2c_edma.h")
#include "fsl_lpi2c_edma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_LPI2C_EDMA 1
#else
#define MICROHAL_KINETIS_SERIAL_LPI2C_EDMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_dspi_edma.h")
#include "fsl_dspi_edma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_DSPI_EDMA 1
#else
#define MICROHAL_KINETIS_SERIAL_DSPI_EDMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_lpspi_edma.h")
#include "fsl_lpspi_edma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_LPSPI_EDMA 1
#else
#define MICROHAL_KINETIS_SERIAL_LPSPI_EDMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_uart_edma.h")
#include "fsl_uart_edma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_UART_EDMA 1
#else
#define MICROHAL_KINETIS_SERIAL_UART_EDMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_lpuart_edma.h")
#include "fsl_lpuart_edma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_LPUART_EDMA 1
#else
#define MICROHAL_KINETIS_SERIAL_LPUART_EDMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_sai_edma.h")
#include "fsl_sai_edma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_SAI_EDMA 1
#else
#define MICROHAL_KINETIS_SERIAL_SAI_EDMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_i2c_dma.h")
#include "fsl_i2c_dma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_I2C_DMA 1
#else
#define MICROHAL_KINETIS_SERIAL_I2C_DMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_uart_dma.h")
#include "fsl_uart_dma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_UART_DMA 1
#else
#define MICROHAL_KINETIS_SERIAL_UART_DMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
#if __has_include("fsl_lpuart_dma.h")
#include "fsl_lpuart_dma.h"
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_LPUART_DMA 1
#else
#define MICROHAL_KINETIS_SERIAL_LPUART_DMA 0
#endif
#else
#define MICROHAL_KINETIS_SERIAL_DSPI 0
#define MICROHAL_KINETIS_SERIAL_LPSPI 0
#define MICROHAL_KINETIS_SERIAL_SAI 0
#define MICROHAL_KINETIS_SERIAL_I2C_EDMA 0
#define MICROHAL_KINETIS_SERIAL_LPI2C_EDMA 0
#define MICROHAL_KINETIS_SERIAL_DSPI_EDMA 0
#define MICROHAL_KINETIS_SERIAL_LPSPI_EDMA 0
#define MICROHAL_KINETIS_SERIAL_UART_EDMA 0
#define MICROHAL_KINETIS_SERIAL_LPUART_EDMA 0
#define MICROHAL_KINETIS_SERIAL_SAI_EDMA 0
#define MICROHAL_KINETIS_SERIAL_I2C_DMA 0
#define MICROHAL_KINETIS_SERIAL_UART_DMA 0
#define MICROHAL_KINETIS_SERIAL_LPUART_DMA 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif

namespace microhal::backends::kinetis::espresso::serial
{
struct unavailable
{
};
/// @brief Selects the driver matching the supplied serial peripheral instance.
template<typename T>
unavailable select(T*) noexcept;
/// @brief Selects the driver matching the supplied serial peripheral instance.
inline unavailable select(...) noexcept;
/// @brief Provides an identity token for a serial-resource owner.
template<typename Binding>
inline constexpr unsigned owner_token = 0;
/// @brief Returns the configured timeout in milliseconds.
template<typename Config>
constexpr std::uint32_t timeout_ms() noexcept
{
    if constexpr (requires { Config::timeout_ms; })
    {
        return Config::timeout_ms;
    }
    return 1000U;
}

/// @brief Identifies a synchronous serial completion handler.
template<auto Handler>
inline constexpr bool synchronous_handler = []
{
    if constexpr (requires { Handler == nullptr; })
    {
        return Handler == nullptr;
    }
    else
    {
        return false;
    }
}();

/// @brief Invokes the configured completion handler.
template<auto Handler>
void notify(status value) noexcept
{
    if constexpr (!synchronous_handler<Handler>)
    {
        if constexpr (requires { Handler(value); })
        {
            Handler(value);
        }
        else if constexpr (requires { Handler(); })
        {
            Handler();
        }
        else
        {
            static_assert(dependent_false_v<decltype(Handler)>, "Serial handler must accept status or no arguments");
        }
    }
}

/// @brief Tracks a deadline for a polled serial operation.
template<typename Config>
struct poll_deadline
{
    using B             = typename Config::binding;
    std::uint32_t start = B::now_ms(), last = start, spins{};
    /// @brief Checks whether the operation's deadline has expired.
    bool expired() noexcept
    {
        const std::uint32_t now = B::now_ms();
        if (now != last)
        {
            last  = now;
            spins = 0U;
        }
        return microutil::has_elapsed(now, start, timeout_ms<Config>()) || ++spins == 1'000'000U;
    }
    /// @brief Invokes the optional idle hook while polling.
    void idle() noexcept
    {
        if constexpr (requires { B::idle(); })
        {
            B::idle();
        }
    }
};

/// @brief Polls until the operation is no longer busy or the deadline expires.
template<typename Config, typename Predicate>
status poll_until(poll_deadline<Config>& deadline, Predicate predicate) noexcept
{
    for (;;)
    {
        if (deadline.expired())
        {
            return status::timeout;
        }
        const auto result = predicate();
        if (result != status::busy)
        {
            return result;
        }
        deadline.idle();
    }
}

#if MICROHAL_KINETIS_SDK_PRESENT && MICROHAL_KINETIS_HAS_I2C_DRIVER
inline status i2c_byte_status(auto* base, bool ack) noexcept
{
    const auto flags = base->S;
    if (flags & I2C_S_IAL_MASK)
    {
        return status::io_error;
    }
    if (!(flags & I2C_S_IICIF_MASK))
    {
        return status::busy;
    }
    if (ack && (flags & I2C_S_RXAK_MASK))
    {
        return status::io_error;
    }
    return status::ok;
}
/// @brief Polls an I2C transfer.
template<typename Config, typename S>
status poll_i2c(S& session) noexcept
{
    auto* base    = session.base;
    auto& request = session.transfer;
    if (request.subaddressSize != 0U)
    {
        return status::unsupported;
    }
    if (base->S & I2C_S_BUSY_MASK)
    {
        return status::busy;
    }
    poll_deadline<Config> deadline;
    I2C_EnableDMA(base, false);
    const auto saved = base->C1;
    base->C1         = static_cast<std::uint8_t>((base->C1 & ~I2C_C1_IICIE_MASK) | I2C_C1_MST_MASK | I2C_C1_TX_MASK);
    const auto wait_byte  = [&](bool ack) { return poll_until(deadline, [&] { return i2c_byte_status(base, ack); }); };
    const auto clear      = [&] { base->S = I2C_S_IICIF_MASK | I2C_S_IAL_MASK; };
    const auto write_byte = [&](std::uint8_t value)
    {
#if defined(FSL_FEATURE_I2C_HAS_DOUBLE_BUFFERING) && FSL_FEATURE_I2C_HAS_DOUBLE_BUFFERING
        const auto ready =
            poll_until(deadline, [&] { return (base->S2 & I2C_S2_EMPTY_MASK) ? status::ok : status::busy; });
        if (ready != status::ok)
            return ready;
#endif
        clear();
        base->D = value;
        return wait_byte(true);
    };
    auto result =
        write_byte(static_cast<std::uint8_t>((request.slaveAddress << 1U) | (request.direction == kI2C_Read)));
    if (result == status::ok && request.direction == kI2C_Write)
    {
        for (std::size_t sample_index = 0U; sample_index != request.dataSize && result == status::ok; ++sample_index)
        {
            result = write_byte(std::span{request.data, request.dataSize}[sample_index]);
        }
    }
    if (result == status::ok && request.direction == kI2C_Read)
    {
        base->C1 = base->C1 & static_cast<std::uint8_t>(~I2C_C1_TX_MASK);
        if (request.dataSize == 1U)
        {
            base->C1 = base->C1 | I2C_C1_TXAK_MASK;
        }
        else
        {
            base->C1 = base->C1 & static_cast<std::uint8_t>(~I2C_C1_TXAK_MASK);
        }
        clear();
        (void)base->D;
        for (std::size_t sample_index = 0U; sample_index != request.dataSize && result == status::ok; ++sample_index)
        {
            result = wait_byte(false);
            if (result != status::ok)
            {
                break;
            }
            if (sample_index + 1U == request.dataSize)
            {
                base->C1 = base->C1 & static_cast<std::uint8_t>(~I2C_C1_MST_MASK);
            }
            else if (sample_index + 2U == request.dataSize)
            {
                base->C1 = base->C1 | I2C_C1_TXAK_MASK;
            }
            clear();
            std::span{request.data, request.dataSize}[sample_index] = base->D;
        }
    }
    // Avoid I2C_MasterStop: some SDKs implement it as an infinite wait.
    base->C1           = base->C1 & static_cast<std::uint8_t>(~I2C_C1_MST_MASK);
    const auto stopped = poll_until(deadline, [&] { return (base->S & I2C_S_BUSY_MASK) ? status::busy : status::ok; });
    base->C1           = static_cast<std::uint8_t>(saved & ~(I2C_C1_MST_MASK | I2C_C1_TXAK_MASK | I2C_C1_IICIE_MASK));
    clear();
    return stopped != status::ok ? stopped : result;
}
#endif

#if MICROHAL_KINETIS_SDK_PRESENT && MICROHAL_KINETIS_HAS_LPI2C_DRIVER
inline status lpi2c_flag_status(auto* base, std::uint32_t mask) noexcept
{
    const auto flags = LPI2C_MasterGetStatusFlags(base);
    if (flags & kLPI2C_MasterPinLowTimeoutFlag)
    {
        return status::timeout;
    }
    if (flags & kLPI2C_MasterErrorFlags)
    {
        return status::io_error;
    }
    return (flags & mask) ? status::ok : status::busy;
}
/// @brief Polls an LPI2C transfer.
template<typename Config, typename S>
status poll_lpi2c(S& session) noexcept
{
    auto* base    = session.base;
    auto& request = session.transfer;
    if (request.subaddressSize != 0U)
    {
        return status::unsupported;
    }
    // More than one receive command must be queued before data reception, or
    // the controller can NACK at a command boundary. Keep this single-command
    // engine explicit rather than silently splitting a bus transaction.
    if (request.direction == kLPI2C_Read && request.dataSize > 256U)
    {
        return status::unsupported;
    }
    if (LPI2C_MasterGetStatusFlags(base) & kLPI2C_MasterBusBusyFlag)
    {
        return status::busy;
    }
    poll_deadline<Config> deadline;
    base->MIER = 0U;
    base->MDER = 0U;
    base->MCR  = base->MCR | LPI2C_MCR_RTF_MASK | LPI2C_MCR_RRF_MASK;
    LPI2C_MasterClearStatusFlags(base, kLPI2C_MasterClearFlags);
    const auto wait_flag = [&](std::uint32_t mask)
    { return poll_until(deadline, [&] { return lpi2c_flag_status(base, mask); }); };
    const auto command = [&](std::uint32_t value)
    {
        const auto result = wait_flag(kLPI2C_MasterTxReadyFlag);
        if (result == status::ok)
        {
            base->MTDR = value;
        }
        return result;
    };
    auto result = command(LPI2C_MTDR_CMD(4U) | (request.slaveAddress << 1U) | (request.direction == kLPI2C_Read));
    for (std::size_t sample_index = 0U; sample_index != request.dataSize && result == status::ok;)
    {
        if (request.direction == kLPI2C_Write)
        {
            result = command(std::span{request.data, request.dataSize}[sample_index++]);
        }
        else
        {
            const std::size_t count = (request.dataSize - sample_index) > 256U ? 256U : request.dataSize - sample_index;
            result                  = command(LPI2C_MTDR_CMD(1U) | (count - 1U));
            for (std::size_t i = 0U; i != count && result == status::ok; ++i)
            {
                result = wait_flag(kLPI2C_MasterRxReadyFlag);
                if (result == status::ok)
                {
                    std::span{request.data, request.dataSize}[sample_index++] = static_cast<std::uint8_t>(base->MRDR);
                }
            }
        }
    }
    if (result == status::ok)
    {
        result = command(LPI2C_MTDR_CMD(2U));
    }
    if (result == status::ok)
    {
        result = wait_flag(kLPI2C_MasterStopDetectFlag);
    }
    if (result != status::ok)
    {
        base->MCR       = base->MCR & ~LPI2C_MCR_MEN_MASK;
        base->MCR       = base->MCR | LPI2C_MCR_RTF_MASK | LPI2C_MCR_RRF_MASK;
        session.faulted = true;
    }
    LPI2C_MasterClearStatusFlags(base, kLPI2C_MasterClearFlags);
    return result;
}
#endif

#if MICROHAL_KINETIS_SERIAL_DSPI
/// @brief Polls a DSPI transfer.
template<typename Config, typename S>
status poll_dspi(S& session) noexcept
{
    auto*                   base    = session.base;
    auto&                   request = session.transfer;
    constexpr std::uint32_t allowed =
        (7U << DSPI_MASTER_CTAR_SHIFT) | (7U << DSPI_MASTER_PCS_SHIFT) | kDSPI_MasterPcsContinuous;
    if (request.configFlags & ~allowed)
    {
        return status::unsupported;
    }
    poll_deadline<Config> deadline;
    base->RSER = 0U;
    DSPI_StopTransfer(base);
    DSPI_FlushFifo(base, true, true);
    DSPI_ClearStatusFlags(base, kDSPI_TxCompleteFlag | kDSPI_EndOfQueueFlag | kDSPI_RxFifoOverflowFlag);
    dspi_command_data_config_t command{};
    DSPI_GetDefaultDataCommandConfig(&command);
    command.whichCtar = (request.configFlags >> DSPI_MASTER_CTAR_SHIFT) & 7U;
    command.whichPcs  = 1U << ((request.configFlags >> DSPI_MASTER_PCS_SHIFT) & 7U);
    if (command.whichCtar != 0U)
    {
        return status::unsupported;
    }
    const auto wait_flag = [&](std::uint32_t mask)
    {
        return poll_until(deadline,
                          [&]
                          {
                              const auto flags = DSPI_GetStatusFlags(base);
                              if (flags & kDSPI_RxFifoOverflowFlag)
                              {
                                  return status::io_error;
                              }
                              return (flags & mask) ? status::ok : status::busy;
                          });
    };
    DSPI_StartTransfer(base);
    status result = status::ok;
    for (std::size_t sample_index = 0U; sample_index != request.dataSize && result == status::ok; ++sample_index)
    {
        result = wait_flag(kDSPI_TxFifoFillRequestFlag);
        if (result != status::ok)
        {
            break;
        }
        command.isPcsContinuous =
            (sample_index + 1U != request.dataSize) && (request.configFlags & kDSPI_MasterPcsContinuous);
        command.isEndOfQueue = sample_index + 1U == request.dataSize;
        DSPI_MasterWriteData(base, &command,
                             request.txData == nullptr ? 0xFFU
                                                       : std::span{request.txData, request.dataSize}[sample_index]);
        DSPI_ClearStatusFlags(base, kDSPI_TxFifoFillRequestFlag);
        result = wait_flag(kDSPI_RxFifoDrainRequestFlag);
        if (result != status::ok)
        {
            break;
        }
        const auto value = DSPI_ReadData(base);
        if (request.rxData != nullptr)
        {
            std::span{request.rxData, request.dataSize}[sample_index] = static_cast<std::uint8_t>(value);
        }
        DSPI_ClearStatusFlags(base, kDSPI_RxFifoDrainRequestFlag);
    }
    if (result == status::ok)
    {
        result = wait_flag(kDSPI_EndOfQueueFlag);
    }
    DSPI_StopTransfer(base);
    DSPI_FlushFifo(base, true, true);
    return result;
}
#endif

#if MICROHAL_KINETIS_SERIAL_LPSPI
inline status lpspi_flag_status(auto* base, std::uint32_t mask) noexcept
{
    const auto flags = LPSPI_GetStatusFlags(base);
    if (flags & (kLPSPI_TransmitErrorFlag | kLPSPI_ReceiveErrorFlag))
    {
        return status::io_error;
    }
    return (flags & mask) ? status::ok : status::busy;
}
/// @brief Polls an LPSPI transfer.
template<typename Config, typename S>
status poll_lpspi(S& session) noexcept
{
    auto*                   base    = session.base;
    auto&                   request = session.transfer;
    constexpr std::uint32_t allowed = (3U << LPSPI_MASTER_PCS_SHIFT) | kLPSPI_MasterPcsContinuous;
    if (request.configFlags & ~allowed)
    {
        return status::unsupported;
    }
    poll_deadline<Config> deadline;
    if (LPSPI_GetStatusFlags(base) & kLPSPI_ModuleBusyFlag)
    {
        return status::busy;
    }
    base->IER = 0U;
    base->DER = 0U;
    LPSPI_FlushFifo(base, true, true);
    LPSPI_ClearStatusFlags(base, kLPSPI_TransferCompleteFlag | kLPSPI_TransmitErrorFlag | kLPSPI_ReceiveErrorFlag);
    const auto original = base->TCR;
    base->TCR = (original & ~(LPSPI_TCR_PCS_MASK | LPSPI_TCR_CONT_MASK | LPSPI_TCR_CONTC_MASK | LPSPI_TCR_TXMSK_MASK |
                              LPSPI_TCR_RXMSK_MASK)) |
                LPSPI_TCR_PCS((request.configFlags >> LPSPI_MASTER_PCS_SHIFT) & 3U) |
                ((request.configFlags & kLPSPI_MasterPcsContinuous) ? LPSPI_TCR_CONT_MASK : 0U);
    const auto wait_flag = [&](std::uint32_t mask)
    { return poll_until(deadline, [&] { return lpspi_flag_status(base, mask); }); };
    status result = status::ok;
    for (std::size_t sample_index = 0U; sample_index != request.dataSize && result == status::ok; ++sample_index)
    {
        result = wait_flag(kLPSPI_TxDataRequestFlag);
        if (result != status::ok)
        {
            break;
        }
        if (sample_index + 1U == request.dataSize && (request.configFlags & kLPSPI_MasterPcsContinuous))
        {
            base->TCR = (base->TCR & ~LPSPI_TCR_CONT_MASK) | (sample_index != 0U ? LPSPI_TCR_CONTC_MASK : 0U);
        }
        LPSPI_WriteData(base,
                        request.txData == nullptr ? 0xFFU : std::span{request.txData, request.dataSize}[sample_index]);
        result = wait_flag(kLPSPI_RxDataReadyFlag);
        if (result != status::ok)
        {
            break;
        }
        const auto value = LPSPI_ReadData(base);
        if (request.rxData != nullptr)
        {
            std::span{request.rxData, request.dataSize}[sample_index] = static_cast<std::uint8_t>(value);
        }
    }
    if (result == status::ok)
    {
        result = wait_flag(kLPSPI_TransferCompleteFlag);
    }
    if (result == status::ok)
    {
        result = poll_until(
            deadline, [&] { return (LPSPI_GetStatusFlags(base) & kLPSPI_ModuleBusyFlag) ? status::busy : status::ok; });
    }
    if (result != status::ok)
    {
        LPSPI_Enable(base, false);
        LPSPI_FlushFifo(base, true, true);
        LPSPI_Enable(base, true);
    }
    base->TCR = original;
    return result;
}
#endif

struct no_dma
{
};

/// @brief Performs no operation in this backend configuration.
template<typename S>
void quiesce_i2c(S& /*unused*/) noexcept
{
}
/// @brief Identifies the classic I2C base type used by the serial backend.
template<typename Base>
inline constexpr bool classic_i2c_base = false;
#if MICROHAL_KINETIS_SDK_PRESENT && MICROHAL_KINETIS_HAS_I2C_DRIVER
/// @brief Identifies the classic I2C base type used by the serial backend.
template<>
inline constexpr bool classic_i2c_base<I2C_Type> = true;
/// @brief Stops activity on the classic I2C peripheral before reuse.
template<typename S>
void quiesce_classic_i2c(S& session) noexcept
{
    // SDK I2C_MasterTransferAbort may wait forever for IICIF. Disable local
    // access directly; DMA cancellation must already have stopped the channel.
    I2C_EnableDMA(session.base, false);
    session.base->C1 = static_cast<std::uint8_t>(
        session.base->C1 & ~(I2C_C1_IICIE_MASK | I2C_C1_MST_MASK | I2C_C1_TX_MASK | I2C_C1_TXAK_MASK));
    I2C_Enable(session.base, false);
    session.faulted       = true;
    session.cancel_result = (session.base->S & I2C_S_BUSY_MASK) ? status::timeout : status::ok;
}
/// @brief Quiesces the I2C transfer when the selected driver requires it.
template<typename S>
void quiesce_i2c(S& session) noexcept
    requires std::is_same_v<decltype(session.base), I2C_Type*>
{
    quiesce_classic_i2c(session);
}
#endif

// ARMv6-M does not provide exclusive load/store instructions. Use the CMSIS
// interrupt mask instead of atomic RMWs that would require libatomic there.
struct interrupt_guard
{
    interrupt_guard(const interrupt_guard&)            = delete;
    interrupt_guard& operator=(const interrupt_guard&) = delete;
    interrupt_guard(interrupt_guard&&)                 = delete;
    interrupt_guard& operator=(interrupt_guard&&)      = delete;

#if MICROHAL_KINETIS_SDK_PRESENT && (defined(__arm__) || defined(__thumb__))
    std::uint32_t mask     = __get_PRIMASK();
    bool          acquired = true;
    /// @brief Acquires the interrupt-state guard.
    interrupt_guard() noexcept { __disable_irq(); }
    /// @brief Releases resources owned by this guard when it is destroyed.
    ~interrupt_guard() { __set_PRIMASK(mask); }
#else
    interrupt_guard() noexcept              = default;
    inline static std::atomic_flag lock     = ATOMIC_FLAG_INIT;
    bool                           acquired = !lock.test_and_set(std::memory_order_acquire);
    /// @brief Releases resources owned by this guard when it is destroyed.
    ~interrupt_guard()
    {
        if (acquired)
        {
            lock.clear(std::memory_order_release);
        }
    }
#endif
};

// One slot per physical peripheral, not per Config or callback instantiation.
// The board must reserve this peripheral and its DMA channels for this engine;
// legacy SDK users must not replace its SDK handle while it is initialized.
/// @brief Implements the configured peripheral transfer engine.
template<typename Driver>
struct engine
{
    using base_type = typename Driver::base_type;
    struct state
    {
        base_type*                       base{};
        const void*                      owner{};
        typename Driver::handle_type     handle{};
        typename Driver::dma_handle_type dma_handle{};
        typename Driver::transfer_type   transfer{};
        std::atomic<unsigned>            phase{0U};  // idle, running, completed, cancelling
        status                           result{status::error};
        status                           cancel_result{status::ok};
        void (*callback)(status) noexcept {};
        transfer_mode mode{transfer_mode::automatic};
        bool          initialized{};
        bool          faulted{};
        bool          reading{};
    };
    inline static std::array<state, 8> states{};
    /// @brief Advances the state of the current transfer phase.
    static bool change_phase(state& session, unsigned& expected, unsigned desired) noexcept
    {
        interrupt_guard guard;
        if (!guard.acquired)
        {
            return false;
        }
        const auto phase = session.phase.load(std::memory_order_acquire);
        if (phase != expected)
        {
            expected = phase;
            return false;
        }
        session.phase.store(desired, std::memory_order_release);
        return true;
    }

    /// @brief Finds the requested backend resource.
    static state* find(base_type* base) noexcept
    {
        interrupt_guard guard;
        if (base == nullptr || !guard.acquired)
        {
            return nullptr;
        }
        state* result = nullptr;
        for (auto& session : states)
        {
            if (session.base == base)
            {
                result = &session;
                break;
            }
        }
        if (result == nullptr)
        {
            for (auto& session : states)
            {
                if (session.base == nullptr)
                {
                    session.base = base;
                    result       = &session;
                    break;
                }
            }
        }
        return result;
    }

    /// @brief Completes the active transfer and updates its state.
    static void complete(state& session, status result) noexcept
    {
        if (session.phase.load(std::memory_order_acquire) != 1U)
        {
            return;
        }
        session.result   = result;
        unsigned running = 1U;
        if (!change_phase(session, running, result == status::ok ? 2U : 3U))
        {
            return;
        }
        if (result != status::ok)
        {
            // UART error callbacks need not mean that the SDK has stopped its RX
            // engine. Quiesce IRQ/DMA access before releasing the caller's buffers.
            Driver::abort(session);
            if (session.cancel_result != status::ok)
            {
                session.result = result = session.cancel_result;
            }
            session.phase.store(2U, std::memory_order_release);
        }
        if (session.callback != nullptr)
        {
            const auto callback = session.callback;
            session.phase.store(0U, std::memory_order_release);
            callback(result);
        }
    }

    /// @brief Checks ownership of the configured resource.
    template<typename Binding>
    static state* owned() noexcept
    {
        auto* session = find(Binding::instance);
        return session != nullptr && session->owner == &owner_token<Binding> && session->initialized ? session
                                                                                                     : nullptr;
    }

    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        using B                          = typename Config::binding;
        constexpr auto mode              = configured_transfer_mode<Config>();
        constexpr bool unsupported_slave = serial_slave_enabled<Config>() && (Driver::kind == peripheral_kind::i2c ||
                                                                              Driver::kind == peripheral_kind::spi);
        if constexpr (unsupported_slave || (mode != transfer_mode::interrupt && mode != transfer_mode::dma &&
                                            !(mode == transfer_mode::polled && Driver::polled)))
        {
            return status::unsupported;
        }
        else
        {
            if constexpr (mode == transfer_mode::dma && !Driver::dma)
            {
                return status::unsupported;
            }
            auto* session = find(B::instance);
            if (session == nullptr)
            {
                return B::instance == nullptr ? status::invalid_argument : status::busy;
            }
            unsigned idle = 0U;
            if (!change_phase(*session, idle, 3U))
            {
                return status::busy;
            }
            session->initialized = false;
            const auto result    = Driver::template initialize<Config>(*session);
            if (result == status::ok)
            {
                session->owner         = &owner_token<B>;
                session->mode          = mode;
                session->initialized   = true;
                session->faulted       = false;
                session->result        = status::ok;
                session->cancel_result = status::ok;
            }
            session->phase.store(0U, std::memory_order_release);
            return result;
        }
    }

    /// @brief Waits for the interrupt or DMA callback with a bounded fallback for stalled clocks.
    template<typename Config>
    static status wait_for_completion(state* session) noexcept
    {
        using B                   = typename Config::binding;
        const std::uint32_t start = B::now_ms();
        // A broken/stopped board clock must not turn a bounded operation into
        // an infinite loop. The fallback is a finite CPU iteration budget.
        std::uint32_t spins     = 0U;
        std::uint32_t last_tick = start;
        while (session->phase.load(std::memory_order_acquire) != 2U)
        {
            const std::uint32_t now = B::now_ms();
            if (now != last_tick)
            {
                last_tick = now;
                spins     = 0U;
            }
            if (microutil::has_elapsed(now, start, timeout_ms<Config>()) || ++spins == 1'000'000U)
            {
                session->phase.store(3U, std::memory_order_release);
                Driver::abort(*session);
                session->result = status::timeout;
                session->phase.store(0U, std::memory_order_release);
                return status::timeout;
            }
            if constexpr (requires { B::idle(); })
            {
                B::idle();
            }
        }
        const auto result = session->result;
        session->phase.store(0U, std::memory_order_release);
        return result;
    }

    template<typename Config, auto Handler>
    static consteval bool supports_transfer() noexcept
    {
        using B                          = typename Config::binding;
        constexpr bool synchronous       = synchronous_handler<Handler>;
        constexpr auto mode              = configured_transfer_mode<Config>();
        constexpr bool unsupported_slave = serial_slave_enabled<Config>() && (Driver::kind == peripheral_kind::i2c ||
                                                                              Driver::kind == peripheral_kind::spi);
        return !(unsupported_slave || mode == transfer_mode::automatic ||
                 (mode == transfer_mode::polled && (!Driver::polled || !synchronous)) ||
                 (mode == transfer_mode::dma && !Driver::dma) || (synchronous && !requires { B::now_ms(); }));
    }
    /// @brief Runs the configured backend operation.
    template<typename Config, auto Handler, typename Prepare>
    static status run(Prepare prepare) noexcept
    {
        using B                    = typename Config::binding;
        constexpr bool synchronous = synchronous_handler<Handler>;
        constexpr auto mode        = configured_transfer_mode<Config>();
        if constexpr (!supports_transfer<Config, Handler>())
        {
            return status::unsupported;
        }
        else
        {
            auto* session = owned<B>();
            if (session == nullptr || session->mode != mode || session->faulted)
            {
                return status::invalid_argument;
            }
            unsigned idle = 0U;
            if (!change_phase(*session, idle, 1U))
            {
                return status::busy;
            }
            session->callback = synchronous ? nullptr : &notify<Handler>;
            session->result   = status::error;
            prepare(*session);
            if constexpr (mode == transfer_mode::polled)
            {
                const auto result = Driver::template poll<Config>(*session);
                session->result   = result;
                session->phase.store(0U, std::memory_order_release);
                return result;
            }
            else
            {
                const auto started = Driver::start(*session);
                if (started != status::ok)
                {
                    session->result = started;
                    session->phase.store(0U, std::memory_order_release);
                    return started;
                }
                if constexpr (!synchronous)
                {
                    return status::ok;
                }
                else
                {
                    return wait_for_completion<Config>(session);
                }
            }
        }
    }

    /// @brief Attempts to cancel the active peripheral operation.
    template<typename Config>
    static status abort() noexcept
    {
        auto* session = owned<typename Config::binding>();
        if (session == nullptr)
        {
            return status::invalid_argument;
        }
        unsigned phase = session->phase.load(std::memory_order_acquire);
        if (phase == 0U)
        {
            return status::ok;
        }
        if (phase == 3U || !change_phase(*session, phase, 3U))
        {
            return status::busy;
        }
        Driver::abort(*session);
        session->result = session->cancel_result == status::ok ? status::error : session->cancel_result;
        session->phase.store(0U, std::memory_order_release);
        return session->cancel_result;
    }

    /// @brief Queries the current or most recently completed transfer status.
    template<typename Config>
    static status transfer_status() noexcept
    {
        auto* session = owned<typename Config::binding>();
        if (session == nullptr || session->mode != configured_transfer_mode<Config>())
        {
            return status::invalid_argument;
        }
        const auto phase = session->phase.load(std::memory_order_acquire);
        return phase == 1U || phase == 3U ? status::busy : session->result;
    }

    /// @brief Processes the peripheral interrupt for the active operation.
    template<typename Config>
    static status irq() noexcept
    {
        auto* session = owned<typename Config::binding>();
        if (session == nullptr || session->mode != transfer_mode::interrupt)
        {
            return status::unsupported;
        }
        Driver::irq(*session);
        return status::ok;
    }
};

#if MICROHAL_KINETIS_SDK_PRESENT
/// @brief Converts a vendor result into a microHAL status.
inline status map(status_t value) noexcept
{
    if (value == kStatus_Success)
    {
        return status::ok;
    }
    if (value == kStatus_InvalidArgument)
    {
        return status::invalid_argument;
    }
#if MICROHAL_KINETIS_HAS_LPI2C_DRIVER
    if (value == kStatus_LPI2C_PinLowTimeout)
    {
        return status::timeout;
    }
#endif
    return status::io_error;
}

/// @brief Checks whether the SPI configuration uses eight-bit frames.
template<typename SdkConfig>
bool byte_spi_config(const SdkConfig& config) noexcept
{
    if constexpr (requires { config.ctarConfig.bitsPerFrame; })
    {
        return config.ctarConfig.bitsPerFrame == 8U;
    }
    else
    {
        return config.bitsPerFrame == 8U;
    }
}

/// @brief Applies the configured UART stop-bit setting to the driver configuration.
template<typename C, typename SdkConfig>
status stop_bits(SdkConfig& config) noexcept
{
    if constexpr (requires { C::stop_bits; })
    {
        if constexpr (C::stop_bits == uart_stop_bits::one_and_half)
        {
            return status::unsupported;
        }
        if constexpr (requires { config.stopBitCount; })
        {
            config.stopBitCount =
                static_cast<decltype(config.stopBitCount)>(C::stop_bits == uart_stop_bits::two ? 1U : 0U);
        }
        else if constexpr (C::stop_bits != uart_stop_bits::one)
        {
            return status::unsupported;
        }
    }
    return status::ok;
}

// Driver descriptors bind actual SDK handles and transfer records. They never
// delegate a transfer to a board callback.
// NOLINTBEGIN(bugprone-macro-parentheses,cppcoreguidelines-macro-usage) SDK type names and template arguments must
// expand without parentheses.
#define MICROHAL_KINETIS_I2C_DRIVER(Name, Prefix, Base, Handle, Transfer, ConfigType, Baud, Read, Write, Busy, Poll) \
    struct Name                                                                                                      \
    {                                                                                                                \
        static constexpr auto kind   = peripheral_kind::i2c;                                                         \
        using base_type              = Base;                                                                         \
        using handle_type            = Handle;                                                                       \
        using transfer_type          = Transfer;                                                                     \
        static constexpr bool polled = true;                                                                         \
        /** @brief Polls the I2C transfer until completion or timeout. */                                            \
        template<typename C, typename S>                                                                             \
        static status poll(S& session) noexcept                                                                      \
        {                                                                                                            \
            return Poll<C>(session);                                                                                 \
        }                                                                                                            \
        MICROHAL_KINETIS_##Prefix##_DMA_TYPES /** @brief Initializes the I2C master and selected transfer mode. */   \
            template<typename C, typename S>                                                                         \
            static status initialize(S& session) noexcept                                                            \
        {                                                                                                            \
            using B = typename C::binding;                                                                           \
            if constexpr (!requires { B::source_clock_hz; })                                                         \
                return status::unsupported;                                                                          \
            else                                                                                                     \
            {                                                                                                        \
                if (B::source_clock_hz == 0U || C::clock_hz == 0U)                                                   \
                    return status::invalid_argument;                                                                 \
                ConfigType config{};                                                                                 \
                Prefix##_MasterGetDefaultConfig(&config);                                                            \
                config.Baud = C::clock_hz;                                                                           \
                Prefix##_MasterInit(session.base, &config, B::source_clock_hz);                                      \
                if constexpr (configured_transfer_mode<C>() == transfer_mode::dma)                                   \
                    return create_dma<B>(session);                                                                   \
                else if constexpr (configured_transfer_mode<C>() == transfer_mode::interrupt)                        \
                    Prefix##_MasterTransferCreateHandle(                                                             \
                        session.base, &session.handle,                                                               \
                        [](Base*, Handle*, status_t result, void* context) {                                         \
                            engine<Name>::complete(*static_cast<typename engine<Name>::state*>(context),             \
                                                   convert(result));                                                 \
                        },                                                                                           \
                        &session);                                                                                   \
                return status::ok;                                                                                   \
            }                                                                                                        \
        }                                                                                                            \
        /** @brief Converts an SDK I2C result to a microHAL status. */                                               \
        static status convert(status_t value) noexcept                                                               \
        {                                                                                                            \
            if (value == (Busy))                                                                                     \
                return status::busy;                                                                                 \
            if (value == kStatus_##Prefix##_Timeout)                                                                 \
                return status::timeout;                                                                              \
            return map(value);                                                                                       \
        }                                                                                                            \
        /** @brief Starts the configured I2C transfer. */                                                            \
        template<typename S>                                                                                         \
        static status start(S& session) noexcept                                                                     \
        {                                                                                                            \
            if (session.mode == transfer_mode::dma)                                                                  \
                return start_dma(session);                                                                           \
            return convert(Prefix##_MasterTransferNonBlocking(session.base, &session.handle, &session.transfer));    \
        }                                                                                                            \
        /** @brief Aborts and quiesces the active I2C transfer. */                                                   \
        template<typename S>                                                                                         \
        static void abort(S& session) noexcept                                                                       \
        {                                                                                                            \
            session.cancel_result = status::ok;                                                                      \
            if (session.mode == transfer_mode::dma)                                                                  \
                abort_dma(session);                                                                                  \
            else if constexpr (!classic_i2c_base<Base>)                                                              \
                Prefix##_MasterTransferAbort(session.base, &session.handle);                                         \
            quiesce_i2c(session);                                                                                    \
        }                                                                                                            \
        /** @brief Services the I2C transfer interrupt. */                                                           \
        template<typename S>                                                                                         \
        static void irq(S& session) noexcept                                                                         \
        {                                                                                                            \
            Prefix##_MasterTransferHandleIRQ(session.base, &session.handle);                                         \
        }                                                                                                            \
        /** @brief Prepares the SDK descriptor for an I2C transfer. */                                               \
        template<typename S>                                                                                         \
        static void prepare(S& session, std::uint8_t* data, std::size_t count, std::uint16_t address,                \
                            bool reading) noexcept                                                                   \
        {                                                                                                            \
            session.transfer              = {};                                                                      \
            session.transfer.slaveAddress = address;                                                                 \
            session.transfer.direction    = reading ? (Read) : (Write);                                              \
            session.transfer.data         = data;                                                                    \
            session.transfer.dataSize     = count;                                                                   \
            session.transfer.flags        = 0U;                                                                      \
        }                                                                                                            \
    };
// NOLINTEND(bugprone-macro-parentheses,cppcoreguidelines-macro-usage)

#define MICROHAL_KINETIS_NO_DMA                                     \
    using dma_handle_type     = no_dma;                             \
    static constexpr bool dma = false;                              \
    /** @brief Reports that DMA handle creation is unavailable. */  \
    template<typename B, typename S>                                \
    static status create_dma(S&) noexcept                           \
    {                                                               \
        return status::unsupported;                                 \
    }                                                               \
    /** @brief Reports that DMA transfers are unavailable. */       \
    template<typename S>                                            \
    static status start_dma(S&) noexcept                            \
    {                                                               \
        return status::unsupported;                                 \
    }                                                               \
    /** @brief Performs no operation because DMA is unavailable. */ \
    template<typename S>                                            \
    static void abort_dma(S&) noexcept                              \
    {                                                               \
    }

// NOLINTBEGIN(bugprone-macro-parentheses,cppcoreguidelines-macro-usage) SDK type names and template arguments must
// expand without parentheses.
#define MICROHAL_KINETIS_I2C_EDMA(Name, Prefix, Base, DmaHandle, Resource, Suffix, Create)                          \
    using dma_handle_type     = DmaHandle;                                                                          \
    static constexpr bool dma = true;                                                                               \
    /** @brief Creates the I2C DMA handle using the board binding. */                                               \
    template<typename B, typename S>                                                                                \
    static status create_dma(S& session) noexcept                                                                   \
    {                                                                                                               \
        if constexpr (requires { static_cast<Resource*>(B::dma_handle); })                                          \
        {                                                                                                           \
            if (B::dma_handle == nullptr)                                                                           \
                return status::invalid_argument;                                                                    \
            Prefix##_##Create(                                                                                      \
                session.base, &session.dma_handle, [](Base*, DmaHandle*, status_t result, void* context)            \
                { engine<Name>::complete(*static_cast<typename engine<Name>::state*>(context), convert(result)); }, \
                &session, B::dma_handle);                                                                           \
            return status::ok;                                                                                      \
        }                                                                                                           \
        return status::unsupported;                                                                                 \
    }                                                                                                               \
    /** @brief Starts the configured I2C DMA transfer. */                                                           \
    template<typename S>                                                                                            \
    static status start_dma(S& session) noexcept                                                                    \
    {                                                                                                               \
        return convert(Prefix##_MasterTransfer##Suffix(session.base, &session.dma_handle, &session.transfer));      \
    }                                                                                                               \
    /** @brief Aborts the active I2C DMA transfer. */                                                               \
    template<typename S>                                                                                            \
    static void abort_dma(S& session) noexcept                                                                      \
    {                                                                                                               \
        Prefix##_MasterTransferAbort##Suffix(session.base, &session.dma_handle);                                    \
    }
// NOLINTEND(bugprone-macro-parentheses,cppcoreguidelines-macro-usage)

#if MICROHAL_KINETIS_SERIAL_I2C_EDMA
#define MICROHAL_KINETIS_I2C_DMA_TYPES                                                                  \
    MICROHAL_KINETIS_I2C_EDMA(i2c_driver, I2C, I2C_Type, i2c_master_edma_handle_t, edma_handle_t, EDMA, \
                              MasterCreateEDMAHandle)
#elif MICROHAL_KINETIS_SERIAL_I2C_DMA
#define MICROHAL_KINETIS_I2C_DMA_TYPES                                                               \
    MICROHAL_KINETIS_I2C_EDMA(i2c_driver, I2C, I2C_Type, i2c_master_dma_handle_t, dma_handle_t, DMA, \
                              MasterTransferCreateHandleDMA)
#else
#define MICROHAL_KINETIS_I2C_DMA_TYPES MICROHAL_KINETIS_NO_DMA
#endif
#if MICROHAL_KINETIS_SERIAL_LPI2C_EDMA
#define MICROHAL_KINETIS_LPI2C_DMA_TYPES                                                                        \
    MICROHAL_KINETIS_I2C_EDMA(lpi2c_driver, LPI2C, LPI2C_Type, lpi2c_master_edma_handle_t, edma_handle_t, EDMA, \
                              MasterCreateEDMAHandle)
#else
#define MICROHAL_KINETIS_LPI2C_DMA_TYPES MICROHAL_KINETIS_NO_DMA
#endif

#if MICROHAL_KINETIS_HAS_I2C_DRIVER
// Parameter order and scalar types
// follow the existing API contract.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters,readability-non-const-parameter)
MICROHAL_KINETIS_I2C_DRIVER(i2c_driver, I2C, I2C_Type, i2c_master_handle_t, i2c_master_transfer_t, i2c_master_config_t,
                            baudRate_Bps, kI2C_Read, kI2C_Write, kStatus_I2C_Busy, poll_i2c)
/// @brief Selects the driver matching the supplied serial peripheral instance.
inline i2c_driver select(I2C_Type* /*unused*/) noexcept
{
    return {};
}
#endif
#if MICROHAL_KINETIS_HAS_LPI2C_DRIVER
// Parameter order and scalar types
// follow the existing API contract.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters,readability-non-const-parameter)
MICROHAL_KINETIS_I2C_DRIVER(lpi2c_driver, LPI2C, LPI2C_Type, lpi2c_master_handle_t, lpi2c_master_transfer_t,
                            lpi2c_master_config_t, baudRate_Hz, kLPI2C_Read, kLPI2C_Write, kStatus_LPI2C_Busy,
                            poll_lpi2c)
/// @brief Selects the driver matching the supplied serial peripheral instance.
inline lpi2c_driver select(LPI2C_Type* /*unused*/) noexcept
{
    return {};
}
#endif
#undef MICROHAL_KINETIS_I2C_DRIVER
#undef MICROHAL_KINETIS_I2C_EDMA
#undef MICROHAL_KINETIS_I2C_DMA_TYPES
#undef MICROHAL_KINETIS_LPI2C_DMA_TYPES

// NOLINTBEGIN(bugprone-macro-parentheses,cppcoreguidelines-macro-usage) SDK type names and template arguments must
// expand without parentheses.
#define MICROHAL_KINETIS_SPI_EDMA_BODY(Name, Prefix, Base, DmaHandle, Create)                                   \
    using dma_handle_type     = DmaHandle;                                                                      \
    static constexpr bool dma = true;                                                                           \
    /** @brief Creates the SPI DMA handle using the board binding. */                                           \
    template<typename B, typename S>                                                                            \
    static status create_dma(S& session) noexcept                                                               \
    {                                                                                                           \
        if constexpr (requires {                                                                                \
                          static_cast<edma_handle_t*>(B::rx_dma_handle);                                        \
                          static_cast<edma_handle_t*>(B::tx_dma_handle);                                        \
                      })                                                                                        \
        {                                                                                                       \
            if (B::rx_dma_handle == nullptr || B::tx_dma_handle == nullptr)                                     \
                return status::invalid_argument;                                                                \
            if (B::rx_dma_handle == B::tx_dma_handle)                                                           \
                return status::invalid_argument;                                                                \
            auto callback = +[](Base*, DmaHandle*, status_t result, void* context)                              \
            { engine<Name>::complete(*static_cast<typename engine<Name>::state*>(context), convert(result)); }; \
            Create                                                                                              \
        }                                                                                                       \
        return status::unsupported;                                                                             \
    }                                                                                                           \
    /** @brief Starts the configured SPI DMA transfer. */                                                       \
    template<typename S>                                                                                        \
    static status start_dma(S& session) noexcept                                                                \
    {                                                                                                           \
        return convert(Prefix##_MasterTransferEDMA(session.base, &session.dma_handle, &session.transfer));      \
    }                                                                                                           \
    /** @brief Aborts the active SPI DMA transfer. */                                                           \
    template<typename S>                                                                                        \
    static void abort_dma(S& session) noexcept                                                                  \
    {                                                                                                           \
        Prefix##_MasterTransferAbortEDMA(session.base, &session.dma_handle);                                    \
    }
// NOLINTEND(bugprone-macro-parentheses,cppcoreguidelines-macro-usage)

#if MICROHAL_KINETIS_SERIAL_DSPI_EDMA
#define MICROHAL_KINETIS_DSPI_DMA_TYPES                                                                           \
    MICROHAL_KINETIS_SPI_EDMA_BODY(                                                                               \
        dspi_driver, DSPI, SPI_Type, dspi_master_edma_handle_t,                                                   \
        if constexpr (requires { static_cast<edma_handle_t*>(B::intermediary_dma_handle); }) {                    \
            if (B::intermediary_dma_handle == nullptr)                                                            \
                return status::invalid_argument;                                                                  \
            if (B::intermediary_dma_handle == B::rx_dma_handle || B::intermediary_dma_handle == B::tx_dma_handle) \
                return status::invalid_argument;                                                                  \
            DSPI_MasterTransferCreateHandleEDMA(session.base, &session.dma_handle, callback, &session,            \
                                                B::rx_dma_handle, B::intermediary_dma_handle, B::tx_dma_handle);  \
            return status::ok;                                                                                    \
        })
#else
#define MICROHAL_KINETIS_DSPI_DMA_TYPES MICROHAL_KINETIS_NO_DMA
#endif
#if MICROHAL_KINETIS_SERIAL_LPSPI_EDMA
#define MICROHAL_KINETIS_LPSPI_DMA_TYPES                                                                               \
    MICROHAL_KINETIS_SPI_EDMA_BODY(lpspi_driver, LPSPI, LPSPI_Type, lpspi_master_edma_handle_t,                        \
                                   LPSPI_MasterTransferCreateHandleEDMA(session.base, &session.dma_handle, callback,   \
                                                                        &session, B::rx_dma_handle, B::tx_dma_handle); \
                                   return status::ok;)
#else
#define MICROHAL_KINETIS_LPSPI_DMA_TYPES MICROHAL_KINETIS_NO_DMA
#endif

// NOLINTBEGIN(bugprone-macro-parentheses,cppcoreguidelines-macro-usage) SDK type names and template arguments must
// expand without parentheses.
#define MICROHAL_KINETIS_SPI_DRIVER(Name, Prefix, Base, Handle, Transfer, ConfigType, Busy, Poll, Setup)               \
    struct Name                                                                                                        \
    {                                                                                                                  \
        static constexpr auto kind   = peripheral_kind::spi;                                                           \
        using base_type              = Base;                                                                           \
        using handle_type            = Handle;                                                                         \
        using transfer_type          = Transfer;                                                                       \
        static constexpr bool polled = true;                                                                           \
        /** @brief Polls the SPI transfer until completion or timeout. */                                              \
        template<typename C, typename S>                                                                               \
        static status poll(S& session) noexcept                                                                        \
        {                                                                                                              \
            return Poll<C>(session);                                                                                   \
        }                                                                                                              \
        MICROHAL_KINETIS_##Prefix##_DMA_TYPES /** @brief Initializes the SPI master and selected transfer mode. */     \
            template<typename C, typename S>                                                                           \
            static status initialize(S& session) noexcept                                                              \
        {                                                                                                              \
            using B = typename C::binding;                                                                             \
            if constexpr (!requires { B::source_clock_hz; })                                                           \
                return status::unsupported;                                                                            \
            else                                                                                                       \
            {                                                                                                          \
                if (B::source_clock_hz == 0U || C::clock_hz == 0U)                                                     \
                    return status::invalid_argument;                                                                   \
                ConfigType config{};                                                                                   \
                Prefix##_MasterGetDefaultConfig(&config);                                                              \
                Setup if (!byte_spi_config(config)) return status::unsupported;                                        \
                Prefix##_MasterInit(session.base, &config, B::source_clock_hz);                                        \
                return initialize_transfer<C>(session);                                                                \
            }                                                                                                          \
        }                                                                                                              \
        template<typename C, typename S>                                                                               \
        static status initialize_transfer(S& session) noexcept                                                         \
        {                                                                                                              \
            using B = typename C::binding;                                                                             \
            if constexpr (configured_transfer_mode<C>() == transfer_mode::dma)                                         \
                return create_dma<B>(session);                                                                         \
            else if constexpr (configured_transfer_mode<C>() == transfer_mode::interrupt)                              \
                Prefix##_MasterTransferCreateHandle(                                                                   \
                    session.base, &session.handle,                                                                     \
                    [](Base*, Handle*, status_t result, void* context) {                                               \
                        engine<Name>::complete(*static_cast<typename engine<Name>::state*>(context), convert(result)); \
                    },                                                                                                 \
                    &session);                                                                                         \
            return status::ok;                                                                                         \
        }                                                                                                              \
        /** @brief Converts an SDK SPI result to a microHAL status. */                                                 \
        static status convert(status_t value) noexcept                                                                 \
        {                                                                                                              \
            if (value == (Busy))                                                                                       \
                return status::busy;                                                                                   \
            return map(value);                                                                                         \
        }                                                                                                              \
        /** @brief Starts the configured SPI transfer. */                                                              \
        template<typename S>                                                                                           \
        static status start(S& session) noexcept                                                                       \
        {                                                                                                              \
            if (session.mode == transfer_mode::dma)                                                                    \
                return start_dma(session);                                                                             \
            return convert(Prefix##_MasterTransferNonBlocking(session.base, &session.handle, &session.transfer));      \
        }                                                                                                              \
        /** @brief Aborts the active SPI transfer. */                                                                  \
        template<typename S>                                                                                           \
        static void abort(S& session) noexcept                                                                         \
        {                                                                                                              \
            if (session.mode == transfer_mode::dma)                                                                    \
                abort_dma(session);                                                                                    \
            else                                                                                                       \
                Prefix##_MasterTransferAbort(session.base, &session.handle);                                           \
        }                                                                                                              \
        /** @brief Services the SPI transfer interrupt. */                                                             \
        template<typename S>                                                                                           \
        static void irq(S& session) noexcept                                                                           \
        {                                                                                                              \
            Prefix##_MasterTransferHandleIRQ(session.base, &session.handle);                                           \
        }                                                                                                              \
    };
// NOLINTEND(bugprone-macro-parentheses,cppcoreguidelines-macro-usage)

#if MICROHAL_KINETIS_SERIAL_DSPI
MICROHAL_KINETIS_SPI_DRIVER(
    dspi_driver, DSPI, SPI_Type, dspi_master_handle_t, dspi_transfer_t, dspi_master_config_t, kStatus_DSPI_Busy,
    poll_dspi, config.ctarConfig.baudRate = C::clock_hz;
    config.ctarConfig.bitsPerFrame = 8U;
    if constexpr (requires { C::clock_polarity; })
        config.ctarConfig.cpol = C::clock_polarity == spi_clock_polarity::idle_high ? kDSPI_ClockPolarityActiveLow
                                                                                    : kDSPI_ClockPolarityActiveHigh;
    if constexpr (requires { C::clock_phase; }) config.ctarConfig.cpha = C::clock_phase == spi_clock_phase::second_edge
                                                                             ? kDSPI_ClockPhaseSecondEdge
                                                                             : kDSPI_ClockPhaseFirstEdge;
    if constexpr (requires { C::bit_order; })
        config.ctarConfig.direction = C::bit_order == spi_bit_order::lsb_first ? kDSPI_LsbFirst : kDSPI_MsbFirst;
    if constexpr (requires { B::sdk_config; }) config = B::sdk_config;)
/// @brief Selects the driver matching the supplied serial peripheral instance.
inline dspi_driver select(SPI_Type* /*unused*/) noexcept
{
    return {};
}
#endif
#if MICROHAL_KINETIS_SERIAL_LPSPI
MICROHAL_KINETIS_SPI_DRIVER(
    lpspi_driver, LPSPI, LPSPI_Type, lpspi_master_handle_t, lpspi_transfer_t, lpspi_master_config_t, kStatus_LPSPI_Busy,
    poll_lpspi, config.baudRate = C::clock_hz;
    config.bitsPerFrame                                        = 8U;
    if constexpr (requires { C::clock_polarity; }) config.cpol = C::clock_polarity == spi_clock_polarity::idle_high
                                                                     ? kLPSPI_ClockPolarityActiveLow
                                                                     : kLPSPI_ClockPolarityActiveHigh;
    if constexpr (requires { C::clock_phase; }) config.cpha    = C::clock_phase == spi_clock_phase::second_edge
                                                                     ? kLPSPI_ClockPhaseSecondEdge
                                                                     : kLPSPI_ClockPhaseFirstEdge;
    if constexpr (requires { C::bit_order; })
        config.direction = C::bit_order == spi_bit_order::lsb_first ? kLPSPI_LsbFirst : kLPSPI_MsbFirst;
    if constexpr (requires { B::sdk_config; }) config = B::sdk_config;)
/// @brief Selects the driver matching the supplied serial peripheral instance.
inline lpspi_driver select(LPSPI_Type* /*unused*/) noexcept
{
    return {};
}
#endif
#undef MICROHAL_KINETIS_SPI_DRIVER
#undef MICROHAL_KINETIS_SPI_EDMA_BODY
#undef MICROHAL_KINETIS_DSPI_DMA_TYPES
#undef MICROHAL_KINETIS_LPSPI_DMA_TYPES

// NOLINTBEGIN(bugprone-macro-parentheses,cppcoreguidelines-macro-usage) SDK type names and template arguments must
// expand without parentheses.
#define MICROHAL_KINETIS_UART_EDMA(Name, Prefix, Base, DmaHandle, Resource, Suffix, Send, Receive)                     \
    using dma_handle_type     = DmaHandle;                                                                             \
    static constexpr bool dma = true;                                                                                  \
    /** @brief Creates the UART DMA handle using the board binding. */                                                 \
    template<typename B, typename S>                                                                                   \
    static status create_dma(S& session) noexcept                                                                      \
    {                                                                                                                  \
        if constexpr (requires {                                                                                       \
                          static_cast<Resource*>(B::tx_dma_handle);                                                    \
                          static_cast<Resource*>(B::rx_dma_handle);                                                    \
                      })                                                                                               \
        {                                                                                                              \
            if (B::tx_dma_handle == nullptr || B::rx_dma_handle == nullptr)                                            \
                return status::invalid_argument;                                                                       \
            if (B::tx_dma_handle == B::rx_dma_handle)                                                                  \
                return status::invalid_argument;                                                                       \
            Prefix##_TransferCreateHandle##Suffix(                                                                     \
                session.base, &session.dma_handle,                                                                     \
                [](Base*, DmaHandle*, status_t result, void* context)                                                  \
                {                                                                                                      \
                    if (result == kStatus_##Prefix##_TxIdle || result == kStatus_##Prefix##_RxIdle ||                  \
                        result == kStatus_Success)                                                                     \
                        engine<Name>::complete(*static_cast<typename engine<Name>::state*>(context), status::ok);      \
                    else                                                                                               \
                        engine<Name>::complete(*static_cast<typename engine<Name>::state*>(context), convert(result)); \
                },                                                                                                     \
                &session, B::tx_dma_handle, B::rx_dma_handle);                                                         \
            return status::ok;                                                                                         \
        }                                                                                                              \
        return status::unsupported;                                                                                    \
    }                                                                                                                  \
    /** @brief Starts the configured UART DMA transfer. */                                                             \
    template<typename S>                                                                                               \
    static status start_dma(S& session) noexcept                                                                       \
    {                                                                                                                  \
        return convert(session.reading ? Prefix##_##Receive(session.base, &session.dma_handle, &session.transfer)      \
                                       : Prefix##_##Send(session.base, &session.dma_handle, &session.transfer));       \
    }                                                                                                                  \
    /** @brief Aborts the active UART DMA transfer. */                                                                 \
    template<typename S>                                                                                               \
    static void abort_dma(S& session) noexcept                                                                         \
    {                                                                                                                  \
        if (session.reading)                                                                                           \
            Prefix##_TransferAbortReceive##Suffix(session.base, &session.dma_handle);                                  \
        else                                                                                                           \
            Prefix##_TransferAbortSend##Suffix(session.base, &session.dma_handle);                                     \
    }
// NOLINTEND(bugprone-macro-parentheses,cppcoreguidelines-macro-usage)
#if MICROHAL_KINETIS_SERIAL_UART_EDMA
#define MICROHAL_KINETIS_UART_DMA_TYPES                                                                         \
    MICROHAL_KINETIS_UART_EDMA(uart_driver, UART, UART_Type, uart_edma_handle_t, edma_handle_t, EDMA, SendEDMA, \
                               ReceiveEDMA)
#elif MICROHAL_KINETIS_SERIAL_UART_DMA
#define MICROHAL_KINETIS_UART_DMA_TYPES                                                                             \
    MICROHAL_KINETIS_UART_EDMA(uart_driver, UART, UART_Type, uart_dma_handle_t, dma_handle_t, DMA, TransferSendDMA, \
                               TransferReceiveDMA)
#else
#define MICROHAL_KINETIS_UART_DMA_TYPES MICROHAL_KINETIS_NO_DMA
#endif
#if MICROHAL_KINETIS_SERIAL_LPUART_EDMA
#define MICROHAL_KINETIS_LPUART_DMA_TYPES                                                                     \
    MICROHAL_KINETIS_UART_EDMA(lpuart_driver, LPUART, LPUART_Type, lpuart_edma_handle_t, edma_handle_t, EDMA, \
                               SendEDMA, ReceiveEDMA)
#elif MICROHAL_KINETIS_SERIAL_LPUART_DMA
#define MICROHAL_KINETIS_LPUART_DMA_TYPES                                                                  \
    MICROHAL_KINETIS_UART_EDMA(lpuart_driver, LPUART, LPUART_Type, lpuart_dma_handle_t, dma_handle_t, DMA, \
                               TransferSendDMA, TransferReceiveDMA)
#else
#define MICROHAL_KINETIS_LPUART_DMA_TYPES MICROHAL_KINETIS_NO_DMA
#endif

// NOLINTBEGIN(bugprone-macro-parentheses,cppcoreguidelines-macro-usage) SDK type names and template arguments must
// expand without parentheses.
#define MICROHAL_KINETIS_UART_DRIVER(Name, Prefix, Base, Handle, Transfer, ConfigType)                                 \
    struct Name                                                                                                        \
    {                                                                                                                  \
        static constexpr auto kind   = peripheral_kind::uart;                                                          \
        using base_type              = Base;                                                                           \
        using handle_type            = Handle;                                                                         \
        using transfer_type          = Transfer;                                                                       \
        static constexpr bool polled = true;                                                                           \
        MICROHAL_KINETIS_##Prefix##_DMA_TYPES /** @brief Converts an SDK UART result to a microHAL status. */          \
            static status                                                                                              \
            convert(status_t value) noexcept                                                                           \
        {                                                                                                              \
            if (value == kStatus_##Prefix##_TxBusy || value == kStatus_##Prefix##_RxBusy)                              \
                return status::busy;                                                                                   \
            return map(value);                                                                                         \
        }                                                                                                              \
        /** @brief Initializes the UART and selected transfer mode. */                                                 \
        template<typename C, typename S>                                                                               \
        static status initialize(S& session) noexcept                                                                  \
        {                                                                                                              \
            using B = typename C::binding;                                                                             \
            if constexpr (!requires { B::source_clock_hz; })                                                           \
                return status::unsupported;                                                                            \
            else                                                                                                       \
            {                                                                                                          \
                if (B::source_clock_hz == 0U || C::baud_rate == 0U)                                                    \
                    return status::invalid_argument;                                                                   \
                ConfigType config{};                                                                                   \
                Prefix##_GetDefaultConfig(&config);                                                                    \
                config.baudRate_Bps = C::baud_rate;                                                                    \
                config.enableTx     = true;                                                                            \
                config.enableRx     = true;                                                                            \
                if constexpr (requires { C::parity; })                                                                 \
                    config.parityMode = C::parity == uart_parity::even  ? k##Prefix##_ParityEven                       \
                                        : C::parity == uart_parity::odd ? k##Prefix##_ParityOdd                        \
                                                                        : k##Prefix##_ParityDisabled;                  \
                const auto framing = stop_bits<C>(config);                                                             \
                if (framing != status::ok)                                                                             \
                    return framing;                                                                                    \
                if constexpr (requires { B::sdk_config; })                                                             \
                    config = B::sdk_config;                                                                            \
                const auto result = convert(Prefix##_Init(session.base, &config, B::source_clock_hz));                 \
                if (result != status::ok)                                                                              \
                    return result;                                                                                     \
                return initialize_transfer<C>(session);                                                                \
            }                                                                                                          \
        }                                                                                                              \
        template<typename C, typename S>                                                                               \
        static status initialize_transfer(S& session) noexcept                                                         \
        {                                                                                                              \
            using B = typename C::binding;                                                                             \
            if constexpr (configured_transfer_mode<C>() == transfer_mode::dma)                                         \
                return create_dma<B>(session);                                                                         \
            else if constexpr (configured_transfer_mode<C>() == transfer_mode::interrupt)                              \
                Prefix##_TransferCreateHandle(                                                                         \
                    session.base, &session.handle,                                                                     \
                    [](Base*, Handle*, status_t result, void* context)                                                 \
                    {                                                                                                  \
                        if (result == kStatus_##Prefix##_TxIdle || result == kStatus_##Prefix##_RxIdle)                \
                            engine<Name>::complete(*static_cast<typename engine<Name>::state*>(context), status::ok);  \
                        else                                                                                           \
                            engine<Name>::complete(*static_cast<typename engine<Name>::state*>(context),               \
                                                   convert(result));                                                   \
                    },                                                                                                 \
                    &session);                                                                                         \
            return status::ok;                                                                                         \
        }                                                                                                              \
        /** @brief Starts the configured UART transfer. */                                                             \
        template<typename S>                                                                                           \
        static status start(S& session) noexcept                                                                       \
        {                                                                                                              \
            if (session.mode == transfer_mode::dma)                                                                    \
                return start_dma(session);                                                                             \
            return convert(                                                                                            \
                session.reading                                                                                        \
                    ? Prefix##_TransferReceiveNonBlocking(session.base, &session.handle, &session.transfer, nullptr)   \
                    : Prefix##_TransferSendNonBlocking(session.base, &session.handle, &session.transfer));             \
        }                                                                                                              \
        /** @brief Aborts the active UART transfer. */                                                                 \
        template<typename S>                                                                                           \
        static void abort(S& session) noexcept                                                                         \
        {                                                                                                              \
            if (session.mode == transfer_mode::dma)                                                                    \
                abort_dma(session);                                                                                    \
            else if (session.reading)                                                                                  \
                Prefix##_TransferAbortReceive(session.base, &session.handle);                                          \
            else                                                                                                       \
                Prefix##_TransferAbortSend(session.base, &session.handle);                                             \
        }                                                                                                              \
        /** @brief Services the UART transfer interrupt. */                                                            \
        template<typename S>                                                                                           \
        static void irq(S& session) noexcept                                                                           \
        {                                                                                                              \
            Prefix##_TransferHandleIRQ(session.base, &session.handle);                                                 \
        }                                                                                                              \
        /** @brief Polls the UART transfer until completion or timeout. */                                             \
        template<typename C, typename S>                                                                               \
        static status poll(S& session) noexcept                                                                        \
        {                                                                                                              \
            using B                       = typename C::binding;                                                       \
            const std::uint32_t start     = B::now_ms();                                                               \
            std::size_t         offset    = 0U;                                                                        \
            std::uint32_t       spins     = 0U;                                                                        \
            std::uint32_t       last_tick = start;                                                                     \
            while (                                                                                                    \
                offset != session.transfer.dataSize ||                                                                 \
                (!session.reading && !(Prefix##_GetStatusFlags(session.base) & k##Prefix##_TransmissionCompleteFlag))) \
            {                                                                                                          \
                const auto flags = Prefix##_GetStatusFlags(session.base);                                              \
                if (flags & (k##Prefix##_RxOverrunFlag | k##Prefix##_NoiseErrorFlag | k##Prefix##_FramingErrorFlag |   \
                             k##Prefix##_ParityErrorFlag))                                                             \
                    return status::io_error;                                                                           \
                const std::uint32_t now = B::now_ms();                                                                 \
                if (now != last_tick)                                                                                  \
                {                                                                                                      \
                    last_tick = now;                                                                                   \
                    spins     = 0U;                                                                                    \
                }                                                                                                      \
                if (microutil::has_elapsed(now, start, timeout_ms<C>()) || ++spins == 1'000'000U)                      \
                    return status::timeout;                                                                            \
                if (offset != session.transfer.dataSize)                                                               \
                {                                                                                                      \
                    if (session.reading && (flags & k##Prefix##_RxDataRegFullFlag))                                    \
                        (std::span{session.transfer.data, session.transfer.dataSize})[offset++] =                      \
                            Prefix##_ReadByte(session.base);                                                           \
                    else if (!session.reading && (flags & k##Prefix##_TxDataRegEmptyFlag))                             \
                        Prefix##_WriteByte(session.base,                                                               \
                                           (std::span{session.transfer.data, session.transfer.dataSize})[offset++]);   \
                }                                                                                                      \
                if constexpr (requires { B::idle(); })                                                                 \
                    B::idle();                                                                                         \
            }                                                                                                          \
            return status::ok;                                                                                         \
        }                                                                                                              \
    };
// NOLINTEND(bugprone-macro-parentheses,cppcoreguidelines-macro-usage)
#if MICROHAL_KINETIS_HAS_UART_DRIVER
MICROHAL_KINETIS_UART_DRIVER(uart_driver, UART, UART_Type, uart_handle_t, uart_transfer_t, uart_config_t)
/// @brief Selects the driver matching the supplied serial peripheral instance.
inline uart_driver select(UART_Type* /*unused*/) noexcept
{
    return {};
}
#endif
#if MICROHAL_KINETIS_HAS_LPUART_DRIVER
MICROHAL_KINETIS_UART_DRIVER(lpuart_driver, LPUART, LPUART_Type, lpuart_handle_t, lpuart_transfer_t, lpuart_config_t)
/// @brief Selects the driver matching the supplied serial peripheral instance.
inline lpuart_driver select(LPUART_Type* /*unused*/) noexcept
{
    return {};
}
#endif
#undef MICROHAL_KINETIS_UART_DRIVER
#undef MICROHAL_KINETIS_UART_EDMA
#undef MICROHAL_KINETIS_UART_DMA_TYPES
#undef MICROHAL_KINETIS_LPUART_DMA_TYPES
#undef MICROHAL_KINETIS_NO_DMA

#if MICROHAL_KINETIS_SERIAL_SAI
// The modern transceiver API is required, rather than the obsolete
// SAI_Transfer*SetFormat API. Older SDKs must use a board adapter.
#if defined(FSL_SAI_DRIVER_VERSION) && (FSL_SAI_DRIVER_VERSION >= MAKE_VERSION(2, 4, 0))
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_SAI_ENGINE 1
struct sai_driver
{
    static constexpr auto kind   = peripheral_kind::i2s;
    using base_type              = I2S_Type;
    using handle_type            = sai_handle_t;
    using transfer_type          = sai_transfer_t;
    static constexpr bool polled = true;
#if MICROHAL_KINETIS_SERIAL_SAI_EDMA
    using dma_handle_type     = sai_edma_handle_t;
    static constexpr bool dma = true;
    /// @brief Creates the DMA for the serial transfer.
    template<typename B, typename S>
    static status create_dma(S& session) noexcept
    {
        if constexpr (requires { static_cast<edma_handle_t*>(B::dma_handle); })
        {
            if (B::dma_handle == nullptr)
            {
                return status::invalid_argument;
            }
            auto callback = +[](I2S_Type*, sai_edma_handle_t*, status_t result, void* context)
            { engine<sai_driver>::complete(*static_cast<engine<sai_driver>::state*>(context), convert(result)); };
            if (session.reading)
            {
                SAI_TransferRxCreateHandleEDMA(session.base, &session.dma_handle, callback, &session, B::dma_handle);
            }
            else
            {
                SAI_TransferTxCreateHandleEDMA(session.base, &session.dma_handle, callback, &session, B::dma_handle);
            }
            return status::ok;
        }
        return status::unsupported;
    }
    /// @brief Starts the configured DMA transfer.
    template<typename S>
    static status start_dma(S& session) noexcept
    {
        return convert(session.reading ? SAI_TransferReceiveEDMA(session.base, &session.dma_handle, &session.transfer)
                                       : SAI_TransferSendEDMA(session.base, &session.dma_handle, &session.transfer));
    }
    /// @brief Attempts to abort the DMA for the serial transfer.
    template<typename S>
    static void abort_dma(S& session) noexcept
    {
        if (session.reading)
        {
            SAI_TransferTerminateReceiveEDMA(session.base, &session.dma_handle);
        }
        else
        {
            SAI_TransferTerminateSendEDMA(session.base, &session.dma_handle);
        }
    }
#else
    using dma_handle_type     = no_dma;
    static constexpr bool dma = false;
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename B, typename S>
    static status create_dma(S& /*unused*/) noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename S>
    static status start_dma(S& /*unused*/) noexcept
    {
        return status::unsupported;
    }
    /// @brief Performs no operation in this backend configuration.
    template<typename S>
    static void abort_dma(S& /*unused*/) noexcept
    {
    }
#endif
    /// @brief Converts a backend value to the corresponding microHAL representation.
    static status convert(status_t value) noexcept
    {
        if (value == kStatus_SAI_TxIdle || value == kStatus_SAI_RxIdle)
        {
            return status::ok;
        }
        if (value == kStatus_SAI_TxBusy || value == kStatus_SAI_RxBusy || value == kStatus_SAI_QueueFull)
        {
            return status::busy;
        }
        return map(value);
    }
    template<typename C, typename S>
    static status configure_transceiver(S& session, sai_transceiver_t& config) noexcept
    {
        using B = typename C::binding;
        if constexpr (configured_transfer_mode<C>() == transfer_mode::dma)
        {
            const auto result = create_dma<B>(session);
            if (result != status::ok)
            {
                return result;
            }
#if MICROHAL_KINETIS_SERIAL_SAI_EDMA
            if (session.reading)
            {
                SAI_TransferRxSetConfigEDMA(session.base, &session.dma_handle, &config);
            }
            else
            {
                SAI_TransferTxSetConfigEDMA(session.base, &session.dma_handle, &config);
            }
#endif
        }
        else if constexpr (configured_transfer_mode<C>() == transfer_mode::polled)
        {
            if (session.reading)
            {
                SAI_RxSetConfig(session.base, &config);
            }
            else
            {
                SAI_TxSetConfig(session.base, &config);
            }
        }
        else
        {
            auto callback = +[](I2S_Type*, sai_handle_t*, status_t result, void* context)
            { engine<sai_driver>::complete(*static_cast<engine<sai_driver>::state*>(context), convert(result)); };
            if (session.reading)
            {
                SAI_TransferRxCreateHandle(session.base, &session.handle, callback, &session);
                SAI_TransferRxSetConfig(session.base, &session.handle, &config);
            }
            else
            {
                SAI_TransferTxCreateHandle(session.base, &session.handle, callback, &session);
                SAI_TransferTxSetConfig(session.base, &session.handle, &config);
            }
        }
        return status::ok;
    }
    /// @brief Initializes the configured backend resource.
    template<typename C, typename S>
    static status initialize(S& session) noexcept
    {
        using B = typename C::binding;
        if constexpr (C::standard != i2s_standard::philips || C::enable_master_clock ||
                      !requires { B::source_clock_hz; })
        {
            return status::unsupported;
        }
        else
        {
            if (B::source_clock_hz == 0U || C::sample_rate == 0U)
            {
                return status::invalid_argument;
            }
            session.reading = C::mode == i2s_mode::master_rx || C::mode == i2s_mode::slave_rx;
            SAI_Init(session.base);
            sai_transceiver_t config{};
            SAI_GetClassicI2SConfig(&config, kSAI_WordWidth16bits, kSAI_Stereo, kSAI_Channel0Mask);
            config.masterSlave =
                (C::mode == i2s_mode::master_tx || C::mode == i2s_mode::master_rx) ? kSAI_Master : kSAI_Slave;
            config.syncMode = kSAI_ModeAsync;
            if (const auto result = configure_transceiver<C>(session, config); result != status::ok)
            {
                return result;
            }
            if constexpr (C::mode == i2s_mode::master_tx)
            {
                SAI_TxSetBitClockRate(session.base, B::source_clock_hz, C::sample_rate, 16U, 2U);
            }
            if constexpr (C::mode == i2s_mode::master_rx)
            {
                SAI_RxSetBitClockRate(session.base, B::source_clock_hz, C::sample_rate, 16U, 2U);
            }
            return status::ok;
        }
    }
    /// @brief Starts the configured peripheral operation.
    template<typename S>
    static status start(S& session) noexcept
    {
        if (session.mode == transfer_mode::dma)
        {
            return start_dma(session);
        }
        return convert(session.reading
                           ? SAI_TransferReceiveNonBlocking(session.base, &session.handle, &session.transfer)
                           : SAI_TransferSendNonBlocking(session.base, &session.handle, &session.transfer));
    }
    /// @brief Polls the associated backend operation.
    template<typename C, typename S>
    static status poll(S& session) noexcept
    {
        poll_deadline<C> deadline;
        // Configured channel 0, asynchronous TX/RX: neither request source is
        // enabled. FWF means TX empty / RX nonempty, safe for one word even on
        // a single-register implementation without a FIFO.
        constexpr std::uint32_t requests = I2S_TCSR_WSIE_MASK | I2S_TCSR_SEIE_MASK | I2S_TCSR_FWIE_MASK |
                                           I2S_TCSR_FEIE_MASK | I2S_TCSR_FRIE_MASK | I2S_TCSR_FWDE_MASK |
                                           I2S_TCSR_FRDE_MASK;
        if (session.reading)
        {
            session.base->RCSR = session.base->RCSR & ~requests;
            SAI_RxEnable(session.base, true);
        }
        else
        {
            session.base->TCSR = session.base->TCSR & ~requests;
            SAI_TxEnable(session.base, true);
        }
        // The SDK and application use different element types
        // for the same buffer.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto*  words  = reinterpret_cast<std::uint16_t*>(session.transfer.data);
        status result = status::ok;
        for (std::size_t sample_index = 0U; sample_index != session.transfer.dataSize / 2U && result == status::ok;
             ++sample_index)
        {
            result = poll_until(deadline,
                                [&]
                                {
                                    const auto flags = session.reading ? SAI_RxGetStatusFlag(session.base)
                                                                       : SAI_TxGetStatusFlag(session.base);
                                    if (flags & kSAI_FIFOErrorFlag)
                                    {
                                        return status::io_error;
                                    }
                                    return (flags & kSAI_FIFOWarningFlag) ? status::ok : status::busy;
                                });
            if (result != status::ok)
            {
                break;
            }
            if (session.reading)
            {
                std::span{words, session.transfer.dataSize / 2U}[sample_index] =
                    static_cast<std::uint16_t>(session.base->RDR[0]);
            }
            else
            {
                session.base->TDR[0] = std::span{words, session.transfer.dataSize / 2U}[sample_index];
            }
        }
        // Match the native transactional contract: successful TX means the
        // buffer has been copied to hardware, not that the last bit left the pin.
        if (session.reading)
        {
            SAI_RxEnable(session.base, false);
        }
        else if (result != status::ok)
        {
            SAI_TxEnable(session.base, false);
        }
        if (result != status::ok)
        {
            if (session.reading)
            {
                SAI_RxSoftwareReset(session.base, kSAI_ResetTypeFIFO);
            }
            else
            {
                SAI_TxSoftwareReset(session.base, kSAI_ResetTypeFIFO);
            }
        }
        return result;
    }
    /// @brief Attempts to cancel the active peripheral operation.
    template<typename S>
    static void abort(S& session) noexcept
    {
        if (session.mode == transfer_mode::dma)
        {
            abort_dma(session);
        }
        else if (session.reading)
        {
            SAI_TransferTerminateReceive(session.base, &session.handle);
        }
        else
        {
            SAI_TransferTerminateSend(session.base, &session.handle);
        }
    }
    /// @brief Processes the peripheral interrupt for the active operation.
    template<typename S>
    static void irq(S& session) noexcept
    {
        if (session.reading)
        {
            SAI_TransferRxHandleIRQ(session.base, &session.handle);
        }
        else
        {
            SAI_TransferTxHandleIRQ(session.base, &session.handle);
        }
    }
};
/// @brief Selects the driver matching the supplied serial peripheral instance.
inline sai_driver select(I2S_Type* /*unused*/) noexcept
{
    return {};
}
#else
#define MICROHAL_KINETIS_SERIAL_SAI_ENGINE 0
#endif
#else
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_KINETIS_SERIAL_SAI_ENGINE 0
#endif
#else
#define MICROHAL_KINETIS_SERIAL_SAI_ENGINE 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif
}  // namespace microhal::backends::kinetis::espresso::serial

namespace microhal::backends::kinetis::espresso::serial
{
/// @brief Selects a serial driver for the configuration.
template<typename Config, typename = void>
struct driver_for
{
    using type = unavailable;
};
/// @brief Selects a serial driver for the configuration.
template<typename Config>
struct driver_for<Config, std::void_t<decltype(Config::binding::instance)>>
{
    using type = decltype(select(Config::binding::instance));
};
/// @brief Names the serial driver selected for the configuration.
template<typename Config>
using driver_t = typename driver_for<Config>::type;
/// @brief Reports whether the selected driver matches the configured peripheral.
template<typename Config, peripheral_kind Kind>
inline constexpr bool matches = []
{
    if constexpr (((Kind == peripheral_kind::spi || Kind == peripheral_kind::i2c) && serial_slave_enabled<Config>()) ||
                  std::is_same_v<driver_t<Config>, unavailable>)
    {
        return false;
    }
    else
    {
        return driver_t<Config>::kind == Kind;
    }
}();

/// @brief Implements a configured serial transfer mode.
template<peripheral_kind Kind>
struct api
{
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config, auto Handler>
    static status start_receive_to_idle(std::span<std::uint8_t> /*unused*/) noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config, auto Handler>
    static status start_circular_rx(std::span<std::uint8_t> /*unused*/) noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config>
    static status abort_tx() noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config>
    static status abort_rx() noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config>
    static status tx_status() noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config>
    static status rx_status() noexcept
    {
        return status::unsupported;
    }
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config>
    static status handle_dma_interrupt() noexcept
    {
        return status::unsupported;
    }
    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
        if constexpr (!matches<Config, Kind> || serial_slave_enabled<Config>())
        {
            return status::unsupported;
        }
        else
        {
            return engine<driver_t<Config>>::template initialize<Config>();
        }
    }
    /// @brief Attempts to cancel the active peripheral operation.
    template<typename Config>
    static status abort() noexcept
    {
        if constexpr (!matches<Config, Kind> || serial_slave_enabled<Config>())
        {
            return status::unsupported;
        }
        else
        {
            return engine<driver_t<Config>>::template abort<Config>();
        }
    }
    /// @brief Queries the current or most recently completed transfer status.
    template<typename Config>
    static status transfer_status() noexcept
    {
        if constexpr (!matches<Config, Kind> || serial_slave_enabled<Config>())
        {
            return status::unsupported;
        }
        else
        {
            return engine<driver_t<Config>>::template transfer_status<Config>();
        }
    }
    /// @brief Processes the peripheral interrupt for the active operation.
    template<typename Config>
    static status irq() noexcept
    {
        if constexpr (!matches<Config, Kind> || serial_slave_enabled<Config>())
        {
            return status::unsupported;
        }
        else
        {
            return engine<driver_t<Config>>::template irq<Config>();
        }
    }
    /// @brief Handles the interrupt for the serial transfer.
    template<typename Config>
    static status handle_interrupt() noexcept
    {
        return irq<Config>();
    }
    /// @brief Reports that this operation is unsupported by the backend.
    template<typename Config>
    static status probe(std::uint16_t /*unused*/) noexcept
    {
        return status::unsupported;
    }
    /// @brief Writes data using the configured backend.
    template<typename Config, auto Handler>
    static status write(std::span<const std::uint8_t> data, std::uint16_t address = 0U) noexcept
    {
        if constexpr (Kind == peripheral_kind::spi)
        {
            return transfer<Config, Handler>(data, {});
        }
        else
        {
            // The SDK uses a mutable pointer for read-only transmit
            // data.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
            return bytes<Config, Handler>(const_cast<std::uint8_t*>(data.data()), data.size(), address, false);
        }
    }
    /// @brief Reads data using the configured backend.
    template<typename Config, auto Handler>
    static status read(std::span<std::uint8_t> data, std::uint16_t address = 0U) noexcept
    {
        if constexpr (Kind == peripheral_kind::spi)
        {
            return transfer<Config, Handler>({}, data);
        }
        else
        {
            return bytes<Config, Handler>(data.data(), data.size(), address, true);
        }
    }
    /// @brief Submits a UART or I2C byte transfer in the requested direction.
    template<typename Config, auto Handler>
    static status bytes(std::uint8_t* data, std::size_t count, std::uint16_t address, bool reading) noexcept
    {
        if constexpr (!matches<Config, Kind> || serial_slave_enabled<Config>() ||
                      (Kind != peripheral_kind::uart && Kind != peripheral_kind::i2c))
        {
            return status::unsupported;
        }
        else
        {
            if (count == 0U || data == nullptr)
            {
                return status::invalid_argument;
            }
            if constexpr (Kind == peripheral_kind::i2c)
            {
                if constexpr (requires { Config::address_mode; })
                {
                    if constexpr (Config::address_mode != i2c_address_mode::seven_bit)
                    {
                        return status::unsupported;
                    }
                }
                if (address > 0x7FU)
                {
                    return status::invalid_argument;
                }
            }
            return engine<driver_t<Config>>::template run<Config, Handler>(
                [&](auto& session)
                {
                    if constexpr (Kind == peripheral_kind::i2c)
                    {
                        driver_t<Config>::prepare(session, data, count, address, reading);
                    }
                    else
                    {
                        session.reading           = reading;
                        session.transfer          = {};
                        session.transfer.data     = data;
                        session.transfer.dataSize = count;
                    }
                });
        }
    }
    /// @brief Transfers data using the configured peripheral.
    template<typename Config, auto Handler>
    static status transfer(std::span<const std::uint8_t> transmit_buffer,
                           std::span<std::uint8_t>       receive_buffer) noexcept
    {
        if constexpr (Kind != peripheral_kind::spi || !matches<Config, Kind> || serial_slave_enabled<Config>())
        {
            return status::unsupported;
        }
        else
        {
            if ((transmit_buffer.empty() && receive_buffer.empty()) ||
                (!transmit_buffer.empty() && !receive_buffer.empty() &&
                 transmit_buffer.size() != receive_buffer.size()))
            {
                return status::invalid_argument;
            }
            return engine<driver_t<Config>>::template run<Config, Handler>(
                [&](auto& session)
                {
                    session.transfer = {};
                    session.transfer.txData =
                        // The SDK uses a mutable pointer for read-only
                        // transmit data.
                        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
                        transmit_buffer.empty() ? nullptr : const_cast<std::uint8_t*>(transmit_buffer.data());
                    session.transfer.rxData = receive_buffer.empty() ? nullptr : receive_buffer.data();
                    session.transfer.dataSize =
                        transmit_buffer.empty() ? receive_buffer.size() : transmit_buffer.size();
                    if constexpr (requires { Config::binding::transfer_flags; })
                    {
                        session.transfer.configFlags = Config::binding::transfer_flags;
                    }
                });
        }
    }
    /// @brief Starts a write followed by a read using the configured backend.
    template<typename Config, auto Handler>
    static status write_read(std::span<const std::uint8_t> transmit_buffer, std::span<std::uint8_t> receive_buffer,
                             std::uint16_t address) noexcept
    {
        // The SDK's subaddress field gives an atomic repeated-start transaction
        // without an IRQ/DMA gap or an unsafe caller-owned descriptor chain.
        if constexpr (Kind != peripheral_kind::i2c || !matches<Config, Kind> || serial_slave_enabled<Config>())
        {
            return status::unsupported;
        }
        else
        {
            if constexpr (requires { Config::address_mode; })
            {
                if constexpr (Config::address_mode != i2c_address_mode::seven_bit)
                {
                    return status::unsupported;
                }
            }
            if (transmit_buffer.empty() || receive_buffer.empty() || address > 0x7FU)
            {
                return status::invalid_argument;
            }
            if (transmit_buffer.size() > 4U)
            {
                return status::unsupported;
            }
            return engine<driver_t<Config>>::template run<Config, Handler>(
                [&](auto& session)
                {
                    driver_t<Config>::prepare(session, receive_buffer.data(), receive_buffer.size(), address, true);
                    session.transfer.subaddressSize = transmit_buffer.size();
                    session.transfer.subaddress     = 0U;
                    for (auto byte : transmit_buffer)
                    {
                        session.transfer.subaddress = (session.transfer.subaddress << 8U) | byte;
                    }
                });
        }
    }
    /// @brief Transmits data using the configured peripheral.
    template<typename Config, auto Handler>
    static status transmit(std::span<const std::uint16_t> samples) noexcept
    {
        // The SDK and
        // application use different element types for the same buffer.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast,cppcoreguidelines-pro-type-reinterpret-cast)
        return audio<Config, Handler>(reinterpret_cast<std::uint8_t*>(const_cast<std::uint16_t*>(samples.data())),
                                      samples.size_bytes(), false);
    }
    /// @brief Receives data using the configured peripheral.
    template<typename Config, auto Handler>
    static status receive(std::span<std::uint16_t> samples) noexcept
    {
        // The SDK and application use different element types
        // for the same buffer.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return audio<Config, Handler>(reinterpret_cast<std::uint8_t*>(samples.data()), samples.size_bytes(), true);
    }
    /// @brief Submits an I2S transmit or receive using byte-addressed sample storage.
    template<typename Config, auto Handler>
    // The receive contract requires writable storage even in builds
    // without the driver.
    // NOLINTNEXTLINE(readability-non-const-parameter)
    static status audio(std::uint8_t* data, std::size_t count, bool reading) noexcept
    {
        if constexpr (Kind != peripheral_kind::i2s || !matches<Config, Kind>)
        {
            return status::unsupported;
        }
        else
        {
            if (count == 0U || data == nullptr || count % 4U != 0U)
            {
                return status::invalid_argument;
            }
            constexpr bool receive_mode = Config::mode == i2s_mode::master_rx || Config::mode == i2s_mode::slave_rx;
            if (receive_mode != reading)
            {
                return status::unsupported;
            }
            return engine<driver_t<Config>>::template run<Config, Handler>(
                [&](auto& session)
                {
                    session.transfer          = {};
                    session.transfer.data     = data;
                    session.transfer.dataSize = count;
                });
        }
    }
};
}  // namespace microhal::backends::kinetis::espresso::serial

namespace microhal
{
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<kinetis_espresso_tag, peripheral_kind::i2c>
    : backends::kinetis::espresso::serial::api<peripheral_kind::i2c>
{
};
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<kinetis_espresso_tag, peripheral_kind::spi>
    : backends::kinetis::espresso::serial::api<peripheral_kind::spi>
{
};
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<kinetis_espresso_tag, peripheral_kind::uart>
    : backends::kinetis::espresso::serial::api<peripheral_kind::uart>
{
};
/// @brief Selects the serial transfer-mode implementation for the backend and peripheral.
template<>
struct serial_mode_api<kinetis_espresso_tag, peripheral_kind::i2s>
    : backends::kinetis::espresso::serial::api<peripheral_kind::i2s>
{
};
}  // namespace microhal

#endif  // MICROHAL_BACKENDS_KINETIS_ESPRESSO_SERIAL_MODES_HPP
