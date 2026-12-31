// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Deterministic API fixture, not an NXP SDK or hardware emulation.
#pragma once

#ifndef MICROHAL_TESTS_KINETIS_SDK_FSL_COMMON_H
#define MICROHAL_TESTS_KINETIS_SDK_FSL_COMMON_H

#include <cstddef>
#include <cstdint>
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Match the SDK macro interface used by the driver.
#define MAKE_VERSION(a, b, c) (((a) << 16) | ((b) << 8) | (c))
using status_t = int;
#if defined(__arm__) || defined(__thumb__)
inline std::uint32_t __get_PRIMASK()
{
    std::uint32_t v;
    asm volatile("mrs %0, primask" : "=r"(v));
    return v;
}
inline void __disable_irq()
{
    asm volatile("cpsid i" ::: "memory");
}
inline void __set_PRIMASK(std::uint32_t v)
{
    asm volatile("msr primask, %0" ::"r"(v) : "memory");
}
#endif
inline constexpr status_t kStatus_Success = 0, kStatus_InvalidArgument = 1;
enum : std::uint8_t
{
    kCLOCK_CoreSysClk
};
inline std::uint32_t CLOCK_GetFreq(int /*unused*/)
{
    return 48'000'000U;
}
struct edma_handle_t
{
    unsigned channel{};
};
struct dma_handle_t
{
    unsigned channel{};
};
namespace fixture
{
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
inline unsigned starts{}, aborts{}, creates{}, dma_creates{}, initializations{};
inline status_t next_status{}, completion_status{};
inline void (*pending)(void*){};
inline void*         pending_context{};
inline bool          auto_complete = true;
inline bool          poll_progress = true;
inline std::uint32_t ticks{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
inline void complete()
{
    auto  function = pending;
    auto* context  = pending_context;
    pending        = nullptr;
    if (function != nullptr)
    {
        function(context);
    }
}
template<typename Handle>
status_t start(Handle* device_handle)
{
    ++starts;
    if (next_status != kStatus_Success)
    {
        return next_status;
    }
    pending_context = device_handle;
    pending         = +[](void* context)
    {
        auto* handle = static_cast<Handle*>(context);
        handle->callback(handle->base, handle, completion_status, handle->context);
    };
    return kStatus_Success;
}
inline void abort()
{
    ++aborts;
    pending = nullptr;
}
}  // namespace fixture

inline constexpr auto I2C_S_BUSY_MASK   = 0x20U;
inline constexpr auto I2C_S_IAL_MASK    = 0x10U;
inline constexpr auto I2C_S_IICIF_MASK  = 0x02U;
inline constexpr auto I2C_S_RXAK_MASK   = 0x01U;
inline constexpr auto I2C_C1_IICIE_MASK = 0x40U;
inline constexpr auto I2C_C1_MST_MASK   = 0x20U;
inline constexpr auto I2C_C1_TX_MASK    = 0x10U;
inline constexpr auto I2C_C1_TXAK_MASK  = 0x08U;
struct fixture_i2c_status
{
    std::uint8_t flags{};
    operator std::uint8_t() const { return flags | (fixture::poll_progress ? I2C_S_IICIF_MASK : 0U); }
    fixture_i2c_status& operator=(std::uint8_t mask)
    {
        flags &= static_cast<std::uint8_t>(~mask);
        return *this;
    }
};
struct I2C_Type
{
    volatile std::uint8_t C1{}, D{}, S2{1U};
    fixture_i2c_status    S{};
};
inline void I2C_EnableDMA(I2C_Type* /*unused*/, bool /*unused*/) {}
inline void I2C_Enable(I2C_Type* /*unused*/, bool enabled)
{
    if (!enabled)
    {
        fixture::abort();
    }
}
inline constexpr auto LPI2C_MCR_MEN_MASK = 1U;
inline constexpr auto LPI2C_MCR_RTF_MASK = 0x100U;
inline constexpr auto LPI2C_MCR_RRF_MASK = 0x200U;
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Match the SDK macro interface used by the driver.
#define LPI2C_MTDR_CMD(value) ((value) << 8U)
enum : std::uint16_t
{
    kLPI2C_MasterTxReadyFlag       = 1U,
    kLPI2C_MasterRxReadyFlag       = 2U,
    kLPI2C_MasterStopDetectFlag    = 4U,
    kLPI2C_MasterPinLowTimeoutFlag = 8U,
    kLPI2C_MasterBusBusyFlag       = 16U,
    kLPI2C_MasterErrorFlags        = 0x68U,
    kLPI2C_MasterClearFlags        = 0xFF00U
};
struct LPI2C_Type
{
    volatile std::uint32_t MCR{1U}, MIER{}, MDER{}, MTDR{}, MRDR{0xA5U};
    std::uint32_t          flags{};
};
inline std::uint32_t LPI2C_MasterGetStatusFlags(LPI2C_Type* base)
{
    return base->flags | (fixture::poll_progress ? 7U : 0U);
}
inline void LPI2C_MasterClearStatusFlags(LPI2C_Type* /*unused*/, std::uint32_t /*unused*/) {}

// NOLINTBEGIN(cppcoreguidelines-macro-usage) Generate the SDK-specific names through token pasting.
#define FIXTURE_I2C(Prefix, Lower, Base, Baud)                                                                       \
    using Lower##_base_type = Base;                                                                                  \
    enum : std::uint8_t                                                                                              \
    {                                                                                                                \
        k##Prefix##_Write,                                                                                           \
        k##Prefix##_Read                                                                                             \
    };                                                                                                               \
    enum : std::uint8_t                                                                                              \
    {                                                                                                                \
        kStatus_##Prefix##_Busy = __COUNTER__ + 20,                                                                  \
        kStatus_##Prefix##_Timeout,                                                                                  \
        kStatus_##Prefix##_Nak,                                                                                      \
        kStatus_##Prefix##_Addr_Nak,                                                                                 \
        kStatus_##Prefix##_ArbitrationLost,                                                                          \
        kStatus_##Prefix##_PinLowTimeout,                                                                            \
        kStatus_##Prefix##_FifoError,                                                                                \
        kStatus_##Prefix##_BitError                                                                                  \
    };                                                                                                               \
    struct Lower##_master_config_t                                                                                   \
    {                                                                                                                \
        std::uint32_t Baud{};                                                                                        \
    };                                                                                                               \
    struct Lower##_master_transfer_t                                                                                 \
    {                                                                                                                \
        std::uint16_t slaveAddress{};                                                                                \
        int           direction{};                                                                                   \
        std::uint8_t* data{};                                                                                        \
        std::size_t   dataSize{};                                                                                    \
        std::uint32_t flags{}, subaddress{};                                                                         \
        std::uint8_t  subaddressSize{};                                                                              \
    };                                                                                                               \
    struct Lower##_master_handle_t                                                                                   \
    {                                                                                                                \
        Lower##_base_type* base{};                                                                                   \
        void*              context{};                                                                                \
        void (*callback)(Lower##_base_type*, Lower##_master_handle_t*, status_t, void*){};                           \
    };                                                                                                               \
    struct Lower##_master_edma_handle_t                                                                              \
    {                                                                                                                \
        Lower##_base_type* base{};                                                                                   \
        void*              context{};                                                                                \
        edma_handle_t*     dma{};                                                                                    \
        void (*callback)(Lower##_base_type*, Lower##_master_edma_handle_t*, status_t, void*){};                      \
    };                                                                                                               \
    inline void Prefix##_MasterGetDefaultConfig(Lower##_master_config_t*) {}                                         \
    inline void Prefix##_MasterInit(Lower##_base_type*, const Lower##_master_config_t*, std::uint32_t)               \
    {                                                                                                                \
        ++fixture::initializations;                                                                                  \
    }                                                                                                                \
    inline void Prefix##_MasterTransferCreateHandle(                                                                 \
        Lower##_base_type* current_base, Lower##_master_handle_t*                                device_handle,      \
        void (*handler_fn)(Lower##_base_type*, Lower##_master_handle_t*, status_t, void*), void* context)            \
    {                                                                                                                \
        *device_handle = {current_base, context, handler_fn};                                                        \
        ++fixture::creates;                                                                                          \
    }                                                                                                                \
    inline status_t Prefix##_MasterTransferNonBlocking(Lower##_base_type*, Lower##_master_handle_t* device_handle,   \
                                                       Lower##_master_transfer_t*)                                   \
    {                                                                                                                \
        return fixture::start(device_handle);                                                                        \
    }                                                                                                                \
    inline void Prefix##_MasterTransferAbort(Lower##_base_type*, Lower##_master_handle_t*)                           \
    {                                                                                                                \
        fixture::abort();                                                                                            \
    }                                                                                                                \
    inline void Prefix##_MasterTransferHandleIRQ(Lower##_base_type*, Lower##_master_handle_t*)                       \
    {                                                                                                                \
        fixture::complete();                                                                                         \
    }                                                                                                                \
    inline void Prefix##_MasterCreateEDMAHandle(                                                                     \
        Lower##_base_type* current_base, Lower##_master_edma_handle_t*                                device_handle, \
        void (*handler_fn)(Lower##_base_type*, Lower##_master_edma_handle_t*, status_t, void*), void* context,       \
        edma_handle_t* dma)                                                                                          \
    {                                                                                                                \
        *device_handle = {current_base, context, dma, handler_fn};                                                   \
        ++fixture::dma_creates;                                                                                      \
    }                                                                                                                \
    inline status_t Prefix##_MasterTransferEDMA(Lower##_base_type*, Lower##_master_edma_handle_t* device_handle,     \
                                                Lower##_master_transfer_t*)                                          \
    {                                                                                                                \
        return fixture::start(device_handle);                                                                        \
    }                                                                                                                \
    inline void Prefix##_MasterTransferAbortEDMA(Lower##_base_type*, Lower##_master_edma_handle_t*)                  \
    {                                                                                                                \
        fixture::abort();                                                                                            \
    }
// NOLINTEND(cppcoreguidelines-macro-usage)
FIXTURE_I2C(I2C, i2c, I2C_Type, baudRate_Bps)
FIXTURE_I2C(LPI2C, lpi2c, LPI2C_Type, baudRate_Hz)
#undef FIXTURE_I2C

inline constexpr auto DSPI_MASTER_CTAR_SHIFT = 0U;
inline constexpr auto DSPI_MASTER_PCS_SHIFT  = 4U;
inline constexpr auto LPSPI_MASTER_PCS_SHIFT = 4U;
inline constexpr auto LPSPI_TCR_PCS_MASK     = 0x300U;
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Match the SDK macro interface used by the driver.
#define LPSPI_TCR_PCS(value) ((value) << 8U)
inline constexpr auto LPSPI_TCR_CONT_MASK  = 0x10000U;
inline constexpr auto LPSPI_TCR_CONTC_MASK = 0x20000U;
inline constexpr auto LPSPI_TCR_TXMSK_MASK = 0x40000U;
inline constexpr auto LPSPI_TCR_RXMSK_MASK = 0x80000U;
enum
{
    kDSPI_TxCompleteFlag         = 1U,
    kDSPI_EndOfQueueFlag         = 2U,
    kDSPI_RxFifoOverflowFlag     = 4U,
    kDSPI_TxFifoFillRequestFlag  = 8U,
    kDSPI_RxFifoDrainRequestFlag = 16U,
    kDSPI_MasterPcsContinuous    = 1U << 20U,
    kLPSPI_ModuleBusyFlag        = 1U,
    kLPSPI_TransferCompleteFlag  = 2U,
    kLPSPI_TransmitErrorFlag     = 4U,
    kLPSPI_ReceiveErrorFlag      = 8U,
    kLPSPI_TxDataRequestFlag     = 16U,
    kLPSPI_RxDataReadyFlag       = 32U,
    kLPSPI_MasterPcsContinuous   = 1U << 20U
};
struct SPI_Type
{
    volatile std::uint32_t RSER{};
    std::uint32_t          flags{}, data{}, writes{};
};
struct LPSPI_Type
{
    volatile std::uint32_t IER{}, DER{}, TCR{};
    std::uint32_t          flags{}, data{}, writes{};
};
struct dspi_command_data_config_t
{
    bool         isPcsContinuous{};
    std::uint8_t whichCtar{}, whichPcs{};
    bool         isEndOfQueue{}, clearTransferCount{};
};
inline void          DSPI_GetDefaultDataCommandConfig(dspi_command_data_config_t* /*unused*/) {}
inline std::uint32_t DSPI_GetStatusFlags(SPI_Type* base)
{
    return base->flags | (fixture::poll_progress ? 27U : 0U);
}
inline void DSPI_StopTransfer(SPI_Type* /*unused*/) {}
inline void DSPI_StartTransfer(SPI_Type* /*unused*/) {}
inline void DSPI_FlushFifo(SPI_Type* /*unused*/, bool /*unused*/, bool /*unused*/) {}
inline void DSPI_ClearStatusFlags(SPI_Type* /*unused*/, std::uint32_t /*unused*/) {}
inline void DSPI_MasterWriteData(SPI_Type* base, dspi_command_data_config_t* /*unused*/, std::uint16_t value)
{
    base->data = value;
    ++base->writes;
}
inline std::uint32_t DSPI_ReadData(SPI_Type* base)
{
    return base->data;
}
inline std::uint32_t LPSPI_GetStatusFlags(LPSPI_Type* base)
{
    return base->flags | (fixture::poll_progress ? 50U : 0U);
}
inline void LPSPI_FlushFifo(LPSPI_Type* /*unused*/, bool /*unused*/, bool /*unused*/) {}
inline void LPSPI_ClearStatusFlags(LPSPI_Type* /*unused*/, std::uint32_t /*unused*/) {}
inline void LPSPI_Enable(LPSPI_Type* /*unused*/, bool /*unused*/) {}
inline void LPSPI_WriteData(LPSPI_Type* base, std::uint32_t value)
{
    base->data = value;
    ++base->writes;
}
inline std::uint32_t LPSPI_ReadData(LPSPI_Type* base)
{
    return base->data;
}

struct dspi_master_config_t
{
    struct
    {
        std::uint32_t baudRate{}, bitsPerFrame{};
        int           cpol{}, cpha{}, direction{};
    } ctarConfig;
};
struct lpspi_master_config_t
{
    std::uint32_t baudRate{}, bitsPerFrame{};
    int           cpol{}, cpha{}, direction{};
};
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Generate the SDK-specific names through token pasting.
#define FIXTURE_SPI(Prefix, Lower, Base)                                                                           \
    using Lower##_base_type = Base;                                                                                \
    enum : std::uint8_t                                                                                            \
    {                                                                                                              \
        kStatus_##Prefix##_Busy = __COUNTER__ + 70                                                                 \
    };                                                                                                             \
    enum : std::uint8_t                                                                                            \
    {                                                                                                              \
        k##Prefix##_ClockPolarityActiveLow,                                                                        \
        k##Prefix##_ClockPolarityActiveHigh,                                                                       \
        k##Prefix##_ClockPhaseSecondEdge,                                                                          \
        k##Prefix##_ClockPhaseFirstEdge,                                                                           \
        k##Prefix##_LsbFirst,                                                                                      \
        k##Prefix##_MsbFirst                                                                                       \
    };                                                                                                             \
    struct Lower##_transfer_t                                                                                      \
    {                                                                                                              \
        std::uint8_t* txData{};                                                                                    \
        std::uint8_t* rxData{};                                                                                    \
        std::size_t   dataSize{};                                                                                  \
        std::uint32_t configFlags{};                                                                               \
    };                                                                                                             \
    struct Lower##_master_handle_t                                                                                 \
    {                                                                                                              \
        Lower##_base_type* base{};                                                                                 \
        void*              context{};                                                                              \
        void (*callback)(Lower##_base_type*, Lower##_master_handle_t*, status_t, void*){};                         \
    };                                                                                                             \
    struct Lower##_master_edma_handle_t                                                                            \
    {                                                                                                              \
        Lower##_base_type* base{};                                                                                 \
        void*              context{};                                                                              \
        void (*callback)(Lower##_base_type*, Lower##_master_edma_handle_t*, status_t, void*){};                    \
    };                                                                                                             \
    inline void Prefix##_MasterGetDefaultConfig(Lower##_master_config_t*) {}                                       \
    inline void Prefix##_MasterInit(Lower##_base_type*, const Lower##_master_config_t*, std::uint32_t)             \
    {                                                                                                              \
        ++fixture::initializations;                                                                                \
    }                                                                                                              \
    inline void Prefix##_MasterTransferCreateHandle(                                                               \
        Lower##_base_type* current_base, Lower##_master_handle_t*                                device_handle,    \
        void (*handler_fn)(Lower##_base_type*, Lower##_master_handle_t*, status_t, void*), void* context)          \
    {                                                                                                              \
        *device_handle = {current_base, context, handler_fn};                                                      \
        ++fixture::creates;                                                                                        \
    }                                                                                                              \
    inline status_t Prefix##_MasterTransferNonBlocking(Lower##_base_type*, Lower##_master_handle_t* device_handle, \
                                                       Lower##_transfer_t*)                                        \
    {                                                                                                              \
        return fixture::start(device_handle);                                                                      \
    }                                                                                                              \
    inline void Prefix##_MasterTransferAbort(Lower##_base_type*, Lower##_master_handle_t*)                         \
    {                                                                                                              \
        fixture::abort();                                                                                          \
    }                                                                                                              \
    inline void Prefix##_MasterTransferHandleIRQ(Lower##_base_type*, Lower##_master_handle_t*)                     \
    {                                                                                                              \
        fixture::complete();                                                                                       \
    }                                                                                                              \
    inline status_t Prefix##_MasterTransferEDMA(Lower##_base_type*, Lower##_master_edma_handle_t* device_handle,   \
                                                Lower##_transfer_t*)                                               \
    {                                                                                                              \
        return fixture::start(device_handle);                                                                      \
    }                                                                                                              \
    inline void Prefix##_MasterTransferAbortEDMA(Lower##_base_type*, Lower##_master_edma_handle_t*)                \
    {                                                                                                              \
        fixture::abort();                                                                                          \
    }
// NOLINTEND(cppcoreguidelines-macro-usage)
FIXTURE_SPI(DSPI, dspi, SPI_Type)
FIXTURE_SPI(LPSPI, lpspi, LPSPI_Type)
#undef FIXTURE_SPI
inline void DSPI_MasterTransferCreateHandleEDMA(SPI_Type* base, dspi_master_edma_handle_t* device_handle,
                                                void (*handler_fn)(SPI_Type*, dspi_master_edma_handle_t*, status_t,
                                                                   void*),
                                                void* context, edma_handle_t* /*unused*/, edma_handle_t* /*unused*/,
                                                edma_handle_t* /*unused*/)
{
    *device_handle = {base, context, handler_fn};
    ++fixture::dma_creates;
}
inline void LPSPI_MasterTransferCreateHandleEDMA(LPSPI_Type* base, lpspi_master_edma_handle_t* device_handle,
                                                 void (*handler_fn)(LPSPI_Type*, lpspi_master_edma_handle_t*, status_t,
                                                                    void*),
                                                 void* context, edma_handle_t* /*unused*/, edma_handle_t* /*unused*/)
{
    *device_handle = {base, context, handler_fn};
    ++fixture::dma_creates;
}

// NOLINTBEGIN(cppcoreguidelines-macro-usage) Generate the SDK-specific names through token pasting.
#define FIXTURE_UART(Prefix, Lower, Base)                                                                            \
    using Lower##_base_type = struct Base;                                                                           \
    enum : std::uint8_t                                                                                              \
    {                                                                                                                \
        kStatus_##Prefix##_TxBusy = __COUNTER__ + 90,                                                                \
        kStatus_##Prefix##_RxBusy,                                                                                   \
        kStatus_##Prefix##_TxIdle,                                                                                   \
        kStatus_##Prefix##_RxIdle                                                                                    \
    };                                                                                                               \
    enum : std::uint8_t                                                                                              \
    {                                                                                                                \
        k##Prefix##_ParityDisabled = 0,                                                                              \
        k##Prefix##_ParityEven     = 2,                                                                              \
        k##Prefix##_ParityOdd      = 3                                                                               \
    };                                                                                                               \
    enum : std::uint8_t                                                                                              \
    {                                                                                                                \
        k##Prefix##_RxOverrunFlag            = 1,                                                                    \
        k##Prefix##_NoiseErrorFlag           = 2,                                                                    \
        k##Prefix##_FramingErrorFlag         = 4,                                                                    \
        k##Prefix##_ParityErrorFlag          = 8,                                                                    \
        k##Prefix##_RxDataRegFullFlag        = 16,                                                                   \
        k##Prefix##_TxDataRegEmptyFlag       = 32,                                                                   \
        k##Prefix##_TransmissionCompleteFlag = 64                                                                    \
    };                                                                                                               \
    struct Base                                                                                                      \
    {                                                                                                                \
        std::uint32_t flags{112U};                                                                                   \
        unsigned      writes{};                                                                                      \
    };                                                                                                               \
    struct Lower##_config_t                                                                                          \
    {                                                                                                                \
        std::uint32_t baudRate_Bps{};                                                                                \
        bool          enableTx{}, enableRx{};                                                                        \
        int           parityMode{}, stopBitCount{};                                                                  \
    };                                                                                                               \
    struct Lower##_transfer_t                                                                                        \
    {                                                                                                                \
        std::uint8_t* data{};                                                                                        \
        std::size_t   dataSize{};                                                                                    \
    };                                                                                                               \
    struct Lower##_handle_t                                                                                          \
    {                                                                                                                \
        Lower##_base_type* base{};                                                                                   \
        void*              context{};                                                                                \
        void (*callback)(Lower##_base_type*, Lower##_handle_t*, status_t, void*){};                                  \
    };                                                                                                               \
    struct Lower##_edma_handle_t                                                                                     \
    {                                                                                                                \
        Lower##_base_type* base{};                                                                                   \
        void*              context{};                                                                                \
        void (*callback)(Lower##_base_type*, Lower##_edma_handle_t*, status_t, void*){};                             \
    };                                                                                                               \
    inline void     Prefix##_GetDefaultConfig(Lower##_config_t*) {}                                                  \
    inline status_t Prefix##_Init(Lower##_base_type*, const Lower##_config_t*, std::uint32_t)                        \
    {                                                                                                                \
        return fixture::next_status;                                                                                 \
    }                                                                                                                \
    inline void Prefix##_TransferCreateHandle(                                                                       \
        Lower##_base_type* current_base, Lower##_handle_t*                                device_handle,             \
        void (*handler_fn)(Lower##_base_type*, Lower##_handle_t*, status_t, void*), void* context)                   \
    {                                                                                                                \
        *device_handle = {current_base, context, handler_fn};                                                        \
        ++fixture::creates;                                                                                          \
    }                                                                                                                \
    inline status_t Prefix##_TransferSendNonBlocking(Lower##_base_type*, Lower##_handle_t* device_handle,            \
                                                     Lower##_transfer_t*)                                            \
    {                                                                                                                \
        return fixture::start(device_handle);                                                                        \
    }                                                                                                                \
    inline status_t Prefix##_TransferReceiveNonBlocking(Lower##_base_type*, Lower##_handle_t* device_handle,         \
                                                        Lower##_transfer_t*, std::size_t*)                           \
    {                                                                                                                \
        return fixture::start(device_handle);                                                                        \
    }                                                                                                                \
    inline void Prefix##_TransferAbortReceive(Lower##_base_type*, Lower##_handle_t*)                                 \
    {                                                                                                                \
        fixture::abort();                                                                                            \
    }                                                                                                                \
    inline void Prefix##_TransferAbortSend(Lower##_base_type*, Lower##_handle_t*)                                    \
    {                                                                                                                \
        fixture::abort();                                                                                            \
    }                                                                                                                \
    inline void Prefix##_TransferHandleIRQ(Lower##_base_type*, Lower##_handle_t*)                                    \
    {                                                                                                                \
        fixture::complete();                                                                                         \
    }                                                                                                                \
    inline std::uint32_t Prefix##_GetStatusFlags(Lower##_base_type* current_base)                                    \
    {                                                                                                                \
        return current_base->flags;                                                                                  \
    }                                                                                                                \
    inline std::uint8_t Prefix##_ReadByte(Lower##_base_type*)                                                        \
    {                                                                                                                \
        return 0xA5;                                                                                                 \
    }                                                                                                                \
    inline void Prefix##_WriteByte(Lower##_base_type* current_base, std::uint8_t)                                    \
    {                                                                                                                \
        ++current_base->writes;                                                                                      \
    }                                                                                                                \
    inline status_t Prefix##_WriteBlocking(Lower##_base_type*, const std::uint8_t*, std::size_t)                     \
    {                                                                                                                \
        return 1;                                                                                                    \
    }                                                                                                                \
    inline status_t Prefix##_ReadBlocking(Lower##_base_type*, std::uint8_t*, std::size_t)                            \
    {                                                                                                                \
        return 1;                                                                                                    \
    }                                                                                                                \
    inline void Prefix##_TransferCreateHandleEDMA(                                                                   \
        Lower##_base_type* current_base, Lower##_edma_handle_t*                                device_handle,        \
        void (*handler_fn)(Lower##_base_type*, Lower##_edma_handle_t*, status_t, void*), void* context,              \
        edma_handle_t*, edma_handle_t*)                                                                              \
    {                                                                                                                \
        *device_handle = {current_base, context, handler_fn};                                                        \
        ++fixture::dma_creates;                                                                                      \
    }                                                                                                                \
    inline status_t Prefix##_SendEDMA(Lower##_base_type*, Lower##_edma_handle_t* device_handle, Lower##_transfer_t*) \
    {                                                                                                                \
        return fixture::start(device_handle);                                                                        \
    }                                                                                                                \
    inline status_t Prefix##_ReceiveEDMA(Lower##_base_type*, Lower##_edma_handle_t* device_handle,                   \
                                         Lower##_transfer_t*)                                                        \
    {                                                                                                                \
        return fixture::start(device_handle);                                                                        \
    }                                                                                                                \
    inline void Prefix##_TransferAbortReceiveEDMA(Lower##_base_type*, Lower##_edma_handle_t*)                        \
    {                                                                                                                \
        fixture::abort();                                                                                            \
    }                                                                                                                \
    inline void Prefix##_TransferAbortSendEDMA(Lower##_base_type*, Lower##_edma_handle_t*)                           \
    {                                                                                                                \
        fixture::abort();                                                                                            \
    }
// NOLINTEND(cppcoreguidelines-macro-usage)
FIXTURE_UART(UART, uart, UART_Type)
FIXTURE_UART(LPUART, lpuart, LPUART_Type)
#undef FIXTURE_UART
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
inline UART_Type   fixture_uart{};
inline LPUART_Type fixture_lpuart{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
// clang-format 18.1.3 and later releases disagree on brace-initializer macro layout.
// clang-format off
#define UART_BASE_PTRS {&fixture_uart}
#define LPUART_BASE_PTRS {&fixture_lpuart}
// clang-format on

#define FSL_SAI_DRIVER_VERSION MAKE_VERSION(2, 4, 3)
struct I2S_Type
{
    // Keep the native SDK array layout and
    // initializer syntax.
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays)
    volatile std::uint32_t TCSR{}, RCSR{}, TDR[1]{}, RDR[1]{0x1234U};
    std::uint32_t          flags{};
};
inline constexpr auto I2S_TCSR_WSIE_MASK = 0x100U;
inline constexpr auto I2S_TCSR_SEIE_MASK = 0x200U;
inline constexpr auto I2S_TCSR_FWIE_MASK = 0x400U;
inline constexpr auto I2S_TCSR_FEIE_MASK = 0x800U;
inline constexpr auto I2S_TCSR_FRIE_MASK = 0x1000U;
inline constexpr auto I2S_TCSR_FWDE_MASK = 0x1U;
inline constexpr auto I2S_TCSR_FRDE_MASK = 0x2U;
enum
{
    kSAI_FIFOErrorFlag   = 0x10000U,
    kSAI_FIFOWarningFlag = 0x20000U,
    kSAI_ResetTypeFIFO   = 1U
};
inline std::uint32_t SAI_TxGetStatusFlag(I2S_Type* base)
{
    return base->flags | (fixture::poll_progress ? static_cast<std::uint32_t>(kSAI_FIFOWarningFlag) : 0U);
}
inline std::uint32_t SAI_RxGetStatusFlag(I2S_Type* base)
{
    return SAI_TxGetStatusFlag(base);
}
inline void SAI_TxEnable(I2S_Type* /*unused*/, bool /*unused*/) {}
inline void SAI_RxEnable(I2S_Type* /*unused*/, bool /*unused*/) {}
inline void SAI_TxSoftwareReset(I2S_Type* /*unused*/, int /*unused*/) {}
inline void SAI_RxSoftwareReset(I2S_Type* /*unused*/, int /*unused*/) {}
enum : std::uint8_t
{
    kStatus_SAI_TxIdle = 201,
    kStatus_SAI_RxIdle,
    kStatus_SAI_TxBusy,
    kStatus_SAI_RxBusy,
    kStatus_SAI_QueueFull
};
enum : std::uint8_t
{
    kSAI_WordWidth16bits = 16,
    kSAI_Stereo          = 2,
    kSAI_Channel0Mask    = 1,
    kSAI_Master          = 0,
    kSAI_Slave           = 1,
    kSAI_ModeAsync       = 0
};
struct sai_transceiver_t
{
    int masterSlave{}, syncMode{};
};
inline void SAI_TxSetConfig(I2S_Type* /*unused*/, sai_transceiver_t* /*unused*/) {}
inline void SAI_RxSetConfig(I2S_Type* /*unused*/, sai_transceiver_t* /*unused*/) {}
struct sai_transfer_t
{
    std::uint8_t* data{};
    std::size_t   dataSize{};
};
struct sai_handle_t
{
    I2S_Type* base{};
    void*     context{};
    void (*callback)(I2S_Type*, sai_handle_t*, status_t, void*){};
};
struct sai_edma_handle_t
{
    I2S_Type* base{};
    void*     context{};
    void (*callback)(I2S_Type*, sai_edma_handle_t*, status_t, void*){};
};
inline void SAI_Init(I2S_Type* /*unused*/) {}
inline void SAI_GetClassicI2SConfig(sai_transceiver_t* /*unused*/, int /*unused*/, int /*unused*/,
                                    std::uint32_t /*unused*/)
{
}
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Generate the SDK-specific names through token pasting.
#define FIXTURE_SAI(Direction, Operation)                                                                            \
    inline void SAI_Transfer##Direction##CreateHandle(I2S_Type* base, sai_handle_t* device_handle,                   \
                                                      void (*handler_fn)(I2S_Type*, sai_handle_t*, status_t, void*), \
                                                      void* context)                                                 \
    {                                                                                                                \
        *device_handle = {base, context, handler_fn};                                                                \
        ++fixture::creates;                                                                                          \
    }                                                                                                                \
    inline void SAI_Transfer##Direction##SetConfig(I2S_Type*, sai_handle_t*, sai_transceiver_t*) {}                  \
    inline void SAI_##Direction##SetBitClockRate(I2S_Type*, std::uint32_t, std::uint32_t, std::uint32_t,             \
                                                 std::uint32_t)                                                      \
    {                                                                                                                \
    }                                                                                                                \
    inline status_t SAI_Transfer##Operation##NonBlocking(I2S_Type*, sai_handle_t* device_handle, sai_transfer_t*)    \
    {                                                                                                                \
        return fixture::start(device_handle);                                                                        \
    }                                                                                                                \
    inline void SAI_TransferTerminate##Operation(I2S_Type*, sai_handle_t*)                                           \
    {                                                                                                                \
        fixture::abort();                                                                                            \
    }                                                                                                                \
    inline void SAI_Transfer##Direction##HandleIRQ(I2S_Type*, sai_handle_t*)                                         \
    {                                                                                                                \
        fixture::complete();                                                                                         \
    }                                                                                                                \
    inline void SAI_Transfer##Direction##CreateHandleEDMA(                                                           \
        I2S_Type* base, sai_edma_handle_t*                                        device_handle,                     \
        void (*handler_fn)(I2S_Type*, sai_edma_handle_t*, status_t, void*), void* context, edma_handle_t*)           \
    {                                                                                                                \
        *device_handle = {base, context, handler_fn};                                                                \
        ++fixture::dma_creates;                                                                                      \
    }                                                                                                                \
    inline void     SAI_Transfer##Direction##SetConfigEDMA(I2S_Type*, sai_edma_handle_t*, sai_transceiver_t*) {}     \
    inline status_t SAI_Transfer##Operation##EDMA(I2S_Type*, sai_edma_handle_t* device_handle, sai_transfer_t*)      \
    {                                                                                                                \
        return fixture::start(device_handle);                                                                        \
    }                                                                                                                \
    inline void SAI_TransferTerminate##Operation##EDMA(I2S_Type*, sai_edma_handle_t*)                                \
    {                                                                                                                \
        fixture::abort();                                                                                            \
    }
// NOLINTEND(cppcoreguidelines-macro-usage)
FIXTURE_SAI(Tx, Send)
FIXTURE_SAI(Rx, Receive)
#undef FIXTURE_SAI

struct i2c_master_dma_handle_t
{
    I2C_Type*     base{};
    void*         context{};
    dma_handle_t* dma{};
    void (*callback)(I2C_Type*, i2c_master_dma_handle_t*, status_t, void*){};
};
inline void I2C_MasterTransferCreateHandleDMA(I2C_Type* base, i2c_master_dma_handle_t* device_handle,
                                              void (*handler_fn)(I2C_Type*, i2c_master_dma_handle_t*, status_t, void*),
                                              void* context, dma_handle_t* dma)
{
    *device_handle = {base, context, dma, handler_fn};
    ++fixture::dma_creates;
}
inline status_t I2C_MasterTransferDMA(I2C_Type* /*unused*/, i2c_master_dma_handle_t* device_handle,
                                      i2c_master_transfer_t* /*unused*/)
{
    return fixture::start(device_handle);
}
inline void I2C_MasterTransferAbortDMA(I2C_Type* /*unused*/, i2c_master_dma_handle_t* /*unused*/)
{
    fixture::abort();
}

// NOLINTBEGIN(cppcoreguidelines-macro-usage) Generate the SDK-specific names through token pasting.
#define FIXTURE_SIMPLE_UART(Prefix, Lower, Base)                                                                      \
    using Lower##_base_type = Base;                                                                                   \
    struct Lower##_dma_handle_t                                                                                       \
    {                                                                                                                 \
        Lower##_base_type* base{};                                                                                    \
        void*              context{};                                                                                 \
        void (*callback)(Lower##_base_type*, Lower##_dma_handle_t*, status_t, void*){};                               \
    };                                                                                                                \
    inline void Prefix##_TransferCreateHandleDMA(                                                                     \
        Lower##_base_type* current_base, Lower##_dma_handle_t*                                device_handle,          \
        void (*handler_fn)(Lower##_base_type*, Lower##_dma_handle_t*, status_t, void*), void* context, dma_handle_t*, \
        dma_handle_t*)                                                                                                \
    {                                                                                                                 \
        *device_handle = {current_base, context, handler_fn};                                                         \
        ++fixture::dma_creates;                                                                                       \
    }                                                                                                                 \
    inline status_t Prefix##_TransferSendDMA(Lower##_base_type*, Lower##_dma_handle_t* device_handle,                 \
                                             Lower##_transfer_t*)                                                     \
    {                                                                                                                 \
        return fixture::start(device_handle);                                                                         \
    }                                                                                                                 \
    inline status_t Prefix##_TransferReceiveDMA(Lower##_base_type*, Lower##_dma_handle_t* device_handle,              \
                                                Lower##_transfer_t*)                                                  \
    {                                                                                                                 \
        return fixture::start(device_handle);                                                                         \
    }                                                                                                                 \
    inline void Prefix##_TransferAbortReceiveDMA(Lower##_base_type*, Lower##_dma_handle_t*)                           \
    {                                                                                                                 \
        fixture::abort();                                                                                             \
    }                                                                                                                 \
    inline void Prefix##_TransferAbortSendDMA(Lower##_base_type*, Lower##_dma_handle_t*)                              \
    {                                                                                                                 \
        fixture::abort();                                                                                             \
    }
// NOLINTEND(cppcoreguidelines-macro-usage)
FIXTURE_SIMPLE_UART(UART, uart, UART_Type)
FIXTURE_SIMPLE_UART(LPUART, lpuart, LPUART_Type)
#undef FIXTURE_SIMPLE_UART

#endif  // MICROHAL_TESTS_KINETIS_SDK_FSL_COMMON_H
