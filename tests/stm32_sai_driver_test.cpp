// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Exercises SAI audio blocks behind the STM32 HAL I2S facade against a fake Cube SAI HAL.
#include <array>
#include <cassert>
#include <cstdint>

enum HAL_StatusTypeDef : std::uint8_t
{
    HAL_OK,
    HAL_ERROR,
    HAL_BUSY,
    HAL_TIMEOUT
};
enum FunctionalState : std::uint8_t
{
    DISABLE = 0U,
    ENABLE  = 1U
};

#define HAL_SAI_MODULE_ENABLED
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define USE_HAL_SAI_REGISTER_CALLBACKS 1U
#define SAI1_Block_A_BASE 0x40015804UL
// NOLINTEND(cppcoreguidelines-macro-usage)
inline constexpr auto SAI1_Block_B_BASE = 0x40015824UL;
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define SAI_I2S_STANDARD 0U
inline constexpr auto SAI_I2S_MSBJUSTIFIED        = 1U;
inline constexpr auto SAI_I2S_LSBJUSTIFIED        = 2U;
inline constexpr auto SAI_PCM_LONG                = 3U;
inline constexpr auto SAI_PCM_SHORT               = 4U;
inline constexpr auto SAI_PROTOCOL_DATASIZE_16BIT = 0U;
inline constexpr auto SAI_MODEMASTER_TX           = 0U;
inline constexpr auto SAI_MODEMASTER_RX           = 1U;
inline constexpr auto SAI_MODESLAVE_TX            = 2U;
inline constexpr auto SAI_MODESLAVE_RX            = 3U;
inline constexpr auto SAI_ASYNCHRONOUS            = 0U;
inline constexpr auto SAI_SYNCEXT_DISABLE         = 0U;
inline constexpr auto SAI_OUTPUTDRIVE_DISABLE     = 0U;
inline constexpr auto SAI_MASTERDIVIDER_ENABLE    = 0U;
inline constexpr auto SAI_FIFOTHRESHOLD_1QF       = 1U;
inline constexpr auto SAI_AUDIO_FREQUENCY_MCKDIV  = 0U;
inline constexpr auto SAI_STEREOMODE              = 0U;
inline constexpr auto SAI_NOCOMPANDING            = 0U;
inline constexpr auto SAI_OUTPUT_NOTRELEASED      = 0U;
inline constexpr auto SAI_MCK_OUTPUT_DISABLE      = 0U;
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define SAI_MCK_OUTPUT_ENABLE 1U
#define SAI_MCK_OVERSAMPLING_DISABLE 0U
#define SAI_PDM_CLOCK1_ENABLE 0x100U
// NOLINTEND(cppcoreguidelines-macro-usage)
inline constexpr auto SAI_xCR1_SAIEN                  = (1U << 16U);
inline constexpr auto SAI_xSR_FLVL                    = (7U << 16U);
inline constexpr auto SAI_FIFOSTATUS_EMPTY            = 0U;
inline constexpr auto SAI_FIFOSTATUS_LESS1QUARTERFULL = (1U << 16U);
inline constexpr auto SAI_FLAG_OVRUDR                 = (1U << 0U);
inline constexpr auto SAI_FLAG_WCKCFG                 = (1U << 2U);
inline constexpr auto SAI_FLAG_AFSDET                 = (1U << 5U);
inline constexpr auto SAI_FLAG_LFSDET                 = (1U << 6U);
inline constexpr auto HAL_SAI_ERROR_NONE              = 0U;
inline constexpr auto HAL_SAI_ERROR_OVR               = 1U;
inline constexpr auto HAL_SAI_ERROR_TIMEOUT           = 0x80U;
inline constexpr auto DMA_NORMAL                      = 0U;
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define DMA_CIRCULAR 0x100U

struct SAI_Block_TypeDef
{
    volatile std::uint32_t CR1, CR2, FRCR, SLOTR, IMR, SR, CLRFR, DR;
};
struct SAI_PdmInitTypeDef
{
    FunctionalState Activation;
};
struct SAI_InitTypeDef
{
    std::uint32_t AudioMode, Synchro, SynchroExt, MckOutput, OutputDrive, NoDivider, FIFOThreshold, AudioFrequency,
        Mckdiv, MckOverSampling, MonoStereoMode, CompandingMode, TriState;
    SAI_PdmInitTypeDef PdmInit;
};
enum HAL_DMA_StateTypeDef : std::uint8_t
{
    HAL_DMA_STATE_RESET,
    HAL_DMA_STATE_READY,
    HAL_DMA_STATE_BUSY
};
struct DMA_InitTypeDef
{
    std::uint32_t Mode;
};
struct DMA_HandleTypeDef
{
    DMA_InitTypeDef      Init;
    HAL_DMA_StateTypeDef State;
    void*                Parent;
};
enum HAL_SAI_StateTypeDef : std::uint8_t
{
    HAL_SAI_STATE_RESET,
    HAL_SAI_STATE_READY,
    HAL_SAI_STATE_BUSY,
    HAL_SAI_STATE_BUSY_TX,
    HAL_SAI_STATE_BUSY_RX
};
struct SAI_HandleTypeDef
{
    SAI_Block_TypeDef*   Instance;
    SAI_InitTypeDef      Init;
    DMA_HandleTypeDef*   hdmatx;
    DMA_HandleTypeDef*   hdmarx;
    HAL_SAI_StateTypeDef State;
    std::uint32_t        ErrorCode;
    void (*RxCpltCallback)(SAI_HandleTypeDef*);
    void (*TxCpltCallback)(SAI_HandleTypeDef*);
    void (*ErrorCallback)(SAI_HandleTypeDef*);
};

namespace fake
{
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
SAI_Block_TypeDef   block_a{}, block_b{};
HAL_StatusTypeDef   abort_result = HAL_OK, dma_start_result = HAL_OK;
std::uint32_t       polled_error{}, sr_after_abort{}, protocol{}, data_size{}, slots{}, timeout{};
int                 aborts{}, deinits{}, tx_polled{}, rx_polled{}, tx_it{}, tx_dma{}, rx_dma{};
const std::uint8_t* tx_data{};
std::uint16_t       size{};
std::uint32_t       ticks{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

// Mirrors the Cube start calls: clear the error code, enable the block and leave samples queued in the FIFO.
void queued(SAI_HandleTypeDef* device_handle, const std::uint8_t* data, const std::uint16_t count)
{
    device_handle->ErrorCode = HAL_SAI_ERROR_NONE;
    tx_data                  = data;
    size                     = count;
    device_handle->Instance->CR1 |= SAI_xCR1_SAIEN;
    device_handle->Instance->SR = (device_handle->Instance->SR & ~SAI_xSR_FLVL) | SAI_FIFOSTATUS_LESS1QUARTERFULL;
}
void complete(SAI_HandleTypeDef* device_handle)
{
    const bool transmit  = device_handle->State == HAL_SAI_STATE_BUSY_TX;
    device_handle->State = HAL_SAI_STATE_READY;
    const auto callback  = transmit ? device_handle->TxCpltCallback : device_handle->RxCpltCallback;
    if (callback != nullptr)
    {
        callback(device_handle);
    }
}
}  // namespace fake

std::uint32_t HAL_GetTick()
{
    return fake::ticks++;
}
HAL_DMA_StateTypeDef HAL_DMA_GetState(const DMA_HandleTypeDef* dma)
{
    return dma->State;
}
HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef* dma)
{
    dma->State = HAL_DMA_STATE_READY;
    return HAL_OK;
}
void HAL_DMA_IRQHandler(DMA_HandleTypeDef* dma)
{
    dma->State = HAL_DMA_STATE_READY;
    fake::complete(static_cast<SAI_HandleTypeDef*>(dma->Parent));
}
// Parameter order and scalar types follow the existing API
// contract.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
HAL_StatusTypeDef HAL_SAI_InitProtocol(SAI_HandleTypeDef* device_handle, std::uint32_t protocol,
                                       std::uint32_t data_size, std::uint32_t slots)
{
    fake::protocol  = protocol;
    fake::data_size = data_size;
    fake::slots     = slots;
    // Device addresses cannot be dereferenced on the host, so each block base maps to a fake register block.
    // The register interface encodes pointers as numeric
    // addresses.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto address       = reinterpret_cast<std::uintptr_t>(device_handle->Instance);
    device_handle->Instance  = address == SAI1_Block_A_BASE ? &fake::block_a : &fake::block_b;
    device_handle->State     = HAL_SAI_STATE_READY;
    device_handle->ErrorCode = HAL_SAI_ERROR_NONE;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SAI_DeInit(SAI_HandleTypeDef* device_handle)
{
    ++fake::deinits;
    device_handle->State = HAL_SAI_STATE_RESET;
    return HAL_OK;
}
HAL_SAI_StateTypeDef HAL_SAI_GetState(const SAI_HandleTypeDef* device_handle)
{
    return device_handle->State;
}
HAL_StatusTypeDef HAL_SAI_Abort(SAI_HandleTypeDef* device_handle)
{
    ++fake::aborts;
    if (fake::abort_result != HAL_OK)
    {
        return fake::abort_result;
    }
    if (device_handle->hdmatx != nullptr)
    {
        device_handle->hdmatx->State = HAL_DMA_STATE_READY;
    }
    if (device_handle->hdmarx != nullptr)
    {
        device_handle->hdmarx->State = HAL_DMA_STATE_READY;
    }
    device_handle->Instance->IMR = 0U;
    device_handle->Instance->CR1 &= ~SAI_xCR1_SAIEN;
    device_handle->Instance->SR = fake::sr_after_abort;
    device_handle->State        = HAL_SAI_STATE_READY;
    return HAL_OK;
}
void HAL_SAI_IRQHandler(SAI_HandleTypeDef* device_handle)
{
    if ((device_handle->Instance->SR & SAI_FLAG_OVRUDR) != 0U)
    {
        device_handle->ErrorCode |= HAL_SAI_ERROR_OVR;
        if (device_handle->ErrorCallback != nullptr)
        {
            device_handle->ErrorCallback(device_handle);
        }
        return;
    }
    fake::complete(device_handle);
}
// Parameter order and scalar types follow the existing API
// contract.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
HAL_StatusTypeDef HAL_SAI_Transmit(SAI_HandleTypeDef* device_handle, const std::uint8_t* data, std::uint16_t size,
                                   std::uint32_t timeout)
{
    ++fake::tx_polled;
    fake::timeout            = timeout;
    device_handle->ErrorCode = HAL_SAI_ERROR_NONE;
    if (fake::polled_error != 0U)
    {
        device_handle->ErrorCode |= fake::polled_error;
        device_handle->Instance->CR1 &= ~SAI_xCR1_SAIEN;
        return HAL_ERROR;
    }
    fake::queued(device_handle, data, size);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SAI_Receive(SAI_HandleTypeDef* /*unused*/, std::uint8_t* /*unused*/, std::uint16_t /*unused*/,
                                  std::uint32_t /*unused*/)
{
    ++fake::rx_polled;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SAI_Transmit_IT(SAI_HandleTypeDef* device_handle, const std::uint8_t* data, std::uint16_t size)
{
    ++fake::tx_it;
    device_handle->State = HAL_SAI_STATE_BUSY_TX;
    fake::queued(device_handle, data, size);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SAI_Receive_IT(SAI_HandleTypeDef* device_handle, std::uint8_t* /*unused*/,
                                     std::uint16_t /*unused*/)
{
    device_handle->State = HAL_SAI_STATE_BUSY_RX;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SAI_Transmit_DMA(SAI_HandleTypeDef* device_handle, const std::uint8_t* data, std::uint16_t size)
{
    ++fake::tx_dma;
    device_handle->State         = HAL_SAI_STATE_BUSY_TX;
    device_handle->hdmatx->State = HAL_DMA_STATE_BUSY;
    fake::queued(device_handle, data, size);
    return fake::dma_start_result;
}
HAL_StatusTypeDef HAL_SAI_Receive_DMA(SAI_HandleTypeDef* device_handle, std::uint8_t* /*unused*/,
                                      std::uint16_t /*unused*/)
{
    ++fake::rx_dma;
    device_handle->ErrorCode     = HAL_SAI_ERROR_NONE;
    device_handle->State         = HAL_SAI_STATE_BUSY_RX;
    device_handle->hdmarx->State = HAL_DMA_STATE_BUSY;
    return HAL_OK;
}

#include "microhal/backends/stm32/hal/traits.hpp"
// serial_modes.hpp relies on the traits declarations above.
#include "microhal/backends/stm32/hal/serial_modes.hpp"
#include "microhal/i2s/i2s.hpp"

namespace
{
using microhal::i2s_mode;
using microhal::i2s_standard;
using microhal::status;
using microhal::transfer_mode;
using microhal::i2s::bound_i2s_config;
namespace hal = microhal::backends::stm32::hal;
template<typename Config>
using i2s                          = microhal::i2s::interface<microhal::stm32_hal_tag, Config>;
constexpr std::uint32_t sai_faults = SAI_FLAG_OVRUDR | SAI_FLAG_AFSDET | SAI_FLAG_LFSDET | SAI_FLAG_WCKCFG;

// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
DMA_HandleTypeDef dma_tx{}, dma_rx{};
struct block_a_binding
{
    static constexpr std::uintptr_t base_address = SAI1_Block_A_BASE;
};
struct linked_block_a_binding
{
    static constexpr std::uintptr_t base_address = SAI1_Block_A_BASE;
    static inline int               configured{};
    static void                     configure_sai(SAI_HandleTypeDef& device_handle) noexcept
    {
        ++configured;
        device_handle.Init.FIFOThreshold = 3U;
    }
    static bool configure_dma(SAI_HandleTypeDef& device_handle) noexcept
    {
        device_handle.hdmatx = &dma_tx;
        dma_tx.Parent        = &device_handle;
        return true;
    }
};
struct block_b_binding
{
    static constexpr std::uintptr_t base_address = SAI1_Block_B_BASE;
    static status                   configure_dma(SAI_HandleTypeDef& device_handle) noexcept
    {
        device_handle.hdmarx = &dma_rx;
        dma_rx.Parent        = &device_handle;
        return status::ok;
    }
};
struct spi_binding
{
    static constexpr std::uintptr_t base_address = 0x40003800UL;
};

using automatic_tx =
    bound_i2s_config<linked_block_a_binding, i2s_mode::master_tx, i2s_standard::philips, 44'100U, true>;
using polled_tx    = bound_i2s_config<block_a_binding, i2s_mode::master_tx, i2s_standard::msb_justified, 48'000U, false,
                                      false, transfer_mode::polled>;
using interrupt_tx = bound_i2s_config<block_a_binding, i2s_mode::master_tx, i2s_standard::pcm_short, 16'000U, false,
                                      false, transfer_mode::interrupt>;
using unlinked_dma_tx = bound_i2s_config<block_a_binding, i2s_mode::master_tx, i2s_standard::philips, 48'000U, false,
                                         true, transfer_mode::dma>;
using dma_rx_slave = bound_i2s_config<block_b_binding, i2s_mode::slave_rx, i2s_standard::pcm_long, 48'000U, false, true,
                                      transfer_mode::dma>;
using spi_polled   = bound_i2s_config<spi_binding, i2s_mode::master_tx, i2s_standard::philips, 48'000U, false, false,
                                      transfer_mode::polled>;
using spi_automatic = bound_i2s_config<spi_binding>;
using router        = microhal::serial_mode_api<microhal::stm32_hal_tag, microhal::peripheral_kind::i2s>;

static_assert(hal::sai_block_config<automatic_tx>() && hal::sai_block_config<dma_rx_slave>());
static_assert(!hal::sai_block_config<spi_polled>() && !hal::sai_block_config<microhal::i2s::i2s_config<0>>());
static_assert(std::is_same_v<router::engine<polled_tx>, hal::sai_engine>);
static_assert(std::is_same_v<router::engine<spi_polled>, hal::unsupported_i2s_engine>);
static_assert(microhal::backend_traits<microhal::stm32_hal_tag>::i2s_capability().instance_count == 3U + 2U);
static_assert(hal::serial_transfer_modes<microhal::peripheral_kind::i2s>().polled &&
              hal::serial_transfer_modes<microhal::peripheral_kind::i2s>().interrupt &&
              hal::serial_transfer_modes<microhal::peripheral_kind::i2s>().dma);

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
int    tx_done{}, rx_done{};
status tx_result{}, rx_result{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
void on_tx(const status result) noexcept
{
    ++tx_done;
    tx_result = result;
}
void on_rx(const status result) noexcept
{
    ++rx_done;
    rx_result = result;
}
void board_tx_callback(SAI_HandleTypeDef* /*unused*/) {}
}  // namespace

// Standard assert expands each check into a conditional in this stateful test.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
int main()
{
    std::array<std::uint16_t, 4> samples{1U, 2U, 3U, 4U};
    std::array<std::uint16_t, 4> received{};

    // Automatic mode: Init mapping, board hooks, polled blocking calls and the retained detailed status.
    using automatic = i2s<automatic_tx>;
    assert(automatic::initialize() == status::ok);
    auto& automatic_handle = hal::i2s_api::sai_handle<automatic_tx>();
    assert(automatic_handle.Instance == &fake::block_a && automatic_handle.Init.AudioMode == SAI_MODEMASTER_TX);
    assert(automatic_handle.Init.AudioFrequency == 44'100U && automatic_handle.Init.Mckdiv == 0U &&
           automatic_handle.Init.MckOutput == SAI_MCK_OUTPUT_ENABLE);
    assert(automatic_handle.Init.FIFOThreshold == 3U && linked_block_a_binding::configured == 1);
    assert(fake::protocol == SAI_I2S_STANDARD && fake::data_size == SAI_PROTOCOL_DATASIZE_16BIT && fake::slots == 2U);
    assert(automatic_handle.hdmatx == &dma_tx);
    assert(automatic::transmit_blocking(samples) == status::ok);
    assert(fake::tx_polled == 1 && fake::size == samples.size() && fake::timeout == hal::default_timeout_ms);
    // The SDK and application use different element types for
    // the same buffer.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    assert(fake::tx_data == reinterpret_cast<const std::uint8_t*>(samples.data()));
    fake::polled_error = HAL_SAI_ERROR_TIMEOUT;
    assert(automatic::transmit_blocking(samples) == status::error);
    assert(automatic::transfer_status() == status::timeout);
    fake::polled_error = 0U;
    assert(automatic::receive_blocking(received) == status::error);
    assert(automatic::transfer_status() == status::unsupported && fake::rx_polled == 0);

    // Automatic DMA: completion through the facade's DMA interrupt restores the board's callback.
    automatic_handle.TxCpltCallback = board_tx_callback;
    fake::block_a.SR                = SAI_FIFOSTATUS_LESS1QUARTERFULL;
    assert(automatic::start_dma_tx<on_tx>(samples) == status::ok);
    assert(fake::tx_dma == 1 && fake::aborts == 0 && automatic::transfer_status() == status::busy);
    assert(automatic::start_dma_tx<on_tx>(samples) == status::error && fake::tx_dma == 1);
    assert(automatic::handle_dma_interrupt() == status::ok);
    assert(tx_done == 1 && tx_result == status::ok && automatic::transfer_status() == status::ok);
    assert(automatic_handle.TxCpltCallback == board_tx_callback);
    dma_tx.Init.Mode = DMA_CIRCULAR;
    assert(automatic::start_dma_tx<on_tx>(samples) == status::error);
    assert(automatic::transfer_status() == status::unsupported && fake::tx_dma == 1 && tx_done == 1);
    assert(automatic_handle.TxCpltCallback == board_tx_callback);
    dma_tx.Init.Mode = DMA_NORMAL;

    // A running TX block with queued samples continues without a restart; a drained one is restarted and the
    // underrun latched while it stopped is cleared again.
    assert(automatic::transmit_blocking(samples) == status::ok && fake::aborts == 0);
    fake::block_a.SR     = SAI_FIFOSTATUS_EMPTY;
    fake::sr_after_abort = SAI_FLAG_OVRUDR;
    assert(automatic::transmit_blocking(samples) == status::ok);
    assert(fake::aborts == 1 && fake::block_a.CLRFR == sai_faults);
    fake::sr_after_abort = 0U;
    fake::block_a.SR     = SAI_FLAG_AFSDET | SAI_FIFOSTATUS_LESS1QUARTERFULL;
    assert(automatic::transmit_blocking(samples) == status::ok && fake::aborts == 2);
    fake::block_a.SR         = SAI_FLAG_WCKCFG;
    fake::abort_result       = HAL_BUSY;
    const auto polled_before = fake::tx_polled;
    assert(automatic::transmit_blocking(samples) == status::error);
    assert(automatic::transfer_status() == status::busy && fake::tx_polled == polled_before);
    fake::abort_result = HAL_OK;
    fake::block_a.SR   = SAI_FIFOSTATUS_LESS1QUARTERFULL;

    // Explicit polled mode reports a HAL timeout directly.
    using polled = i2s<polled_tx>;
    assert(polled::initialize() == status::ok && fake::protocol == SAI_I2S_MSBJUSTIFIED);
    assert(hal::i2s_api::sai_handle<polled_tx>().Init.MckOutput == SAI_MCK_OUTPUT_DISABLE);
    fake::polled_error = HAL_SAI_ERROR_TIMEOUT;
    assert(polled::transmit_blocking(samples) == status::timeout);
    fake::polled_error = 0U;
    assert(polled::transmit_blocking(samples) == status::ok);

    // Explicit interrupt mode completes from the SAI interrupt and rejects the wrong direction and duplex.
    using interrupt = i2s<interrupt_tx>;
    assert(interrupt::transmit_async<on_tx>(samples) == status::unsupported);
    assert(interrupt::initialize() == status::ok && fake::protocol == SAI_PCM_SHORT);
    assert(hal::i2s_api::sai_handle<interrupt_tx>().Init.FIFOThreshold == SAI_FIFOTHRESHOLD_1QF);
    assert(interrupt::transmit_async<on_tx>(samples) == status::ok && fake::tx_it == 1);
    assert(interrupt::transfer_status() == status::busy);
    assert(interrupt::handle_interrupt() == status::ok);
    assert(tx_done == 2 && tx_result == status::ok && interrupt::transfer_status() == status::ok);
    assert(interrupt::receive_async<on_rx>(received) == status::unsupported && rx_done == 0);
    assert(interrupt::transfer_blocking(samples, received) == status::unsupported);

    // Explicit DMA needs a board-linked DMA handle.
    using unlinked = i2s<unlinked_dma_tx>;
    assert(unlinked::initialize() == status::ok);
    assert(unlinked::transmit_async<on_tx>(samples) == status::unsupported && tx_done == 2);

    // Slave DMA receive: the kernel-clock divider is skipped, an RX block is never restarted for an empty
    // FIFO, and an overrun stops and deinitializes the block until it is initialized again.
    using receiver = i2s<dma_rx_slave>;
    assert(receiver::initialize() == status::ok);
    auto& slave_handle = hal::i2s_api::sai_handle<dma_rx_slave>();
    assert(slave_handle.Instance == &fake::block_b && slave_handle.Init.AudioMode == SAI_MODESLAVE_RX &&
           slave_handle.hdmarx == &dma_rx);
    assert(slave_handle.Init.AudioFrequency == SAI_AUDIO_FREQUENCY_MCKDIV && fake::protocol == SAI_PCM_LONG);
    fake::block_b.CR1        = SAI_xCR1_SAIEN;
    fake::block_b.SR         = SAI_FIFOSTATUS_EMPTY;
    const auto aborts_before = fake::aborts;
    assert(receiver::start_dma_rx<on_rx>(received) == status::ok);
    assert(fake::rx_dma == 1 && fake::aborts == aborts_before);
    fake::block_b.SR = SAI_FLAG_OVRUDR;
    assert(receiver::handle_interrupt() == status::ok);
    assert(rx_done == 1 && rx_result == status::io_error && fake::deinits == 1);
    assert(fake::aborts == aborts_before + 1 && dma_rx.State == HAL_DMA_STATE_READY);
    assert(receiver::start_dma_rx<on_rx>(received) == status::unsupported && fake::rx_dma == 1);
    assert(receiver::initialize() == status::ok);

    // A start error may leave DMA active. Neither a late IRQ nor a failed retry can release ownership.
    assert(automatic::initialize() == status::ok);
    automatic_handle.TxCpltCallback = board_tx_callback;
    const auto notifications        = tx_done;
    fake::dma_start_result          = HAL_ERROR;
    fake::abort_result              = HAL_BUSY;
    assert(automatic::start_dma_tx<on_tx>(samples) == status::error);
    assert(automatic::stop() != status::ok);
    assert(automatic_handle.TxCpltCallback != board_tx_callback);
    automatic_handle.TxCpltCallback(&automatic_handle);
    assert(automatic::initialize() != status::ok && tx_done == notifications);
    fake::abort_result     = HAL_OK;
    fake::dma_start_result = HAL_OK;
#if MICROHAL_ENABLE_STM32_HAL && MICROHAL_ENABLE_STM32_LL
    assert(microhal::backends::stm32::ll::i2s_api::abort<automatic_tx>() == status::ok);
#else
    assert(automatic::abort() == status::ok);
#endif
    assert(automatic_handle.TxCpltCallback == board_tx_callback && tx_done == notifications);
    assert(automatic::initialize() == status::ok);
    assert(automatic::start_dma_tx<on_tx>(samples) == status::ok);
    assert(automatic::stop() == status::ok);
    assert(automatic::abort() == status::ok);
    assert(i2s<spi_automatic>::stop() == status::unsupported);

    // A non-SAI address never reaches the SAI engine; this build has no SPI/I2S engine to serve it.
    assert(i2s<spi_polled>::initialize() == status::unsupported);
    assert(i2s<spi_automatic>::initialize() == status::error);
    return 0;
}
