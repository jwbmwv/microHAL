// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Exercises the STM32 HAL bxCAN lifecycle (initialize/configure_timing) against a HAL fake that models the
// HAL_CAN state machine: Stop only from LISTENING, Start only from READY, and failures leave the handle in ERROR.
#include <cstdint>
#include <iostream>

enum HAL_StatusTypeDef : std::uint8_t
{
    HAL_OK,
    HAL_ERROR,
    HAL_BUSY,
    HAL_TIMEOUT
};
enum FunctionalState : std::uint8_t
{
    DISABLE = 0,
    ENABLE  = 1
};
enum HAL_CAN_StateTypeDef : std::uint8_t
{
    HAL_CAN_STATE_RESET,
    HAL_CAN_STATE_READY,
    HAL_CAN_STATE_LISTENING,
    HAL_CAN_STATE_SLEEP_PENDING,
    HAL_CAN_STATE_SLEEP_ACTIVE,
    HAL_CAN_STATE_ERROR
};

struct CAN_TypeDef
{
    std::uint32_t reserved;
};
struct CAN_InitTypeDef
{
    std::uint32_t   Prescaler, Mode, SyncJumpWidth, TimeSeg1, TimeSeg2;
    FunctionalState TimeTriggeredMode, AutoBusOff, AutoWakeUp, AutoRetransmission, ReceiveFifoLocked,
        TransmitFifoPriority;
};
struct CAN_HandleTypeDef
{
    CAN_TypeDef*                  Instance;
    CAN_InitTypeDef               Init;
    volatile HAL_CAN_StateTypeDef State;
};
struct CAN_TxHeaderTypeDef
{
    std::uint32_t   StdId, ExtId, IDE, RTR, DLC;
    FunctionalState TransmitGlobalTime;
};
struct CAN_RxHeaderTypeDef
{
    std::uint32_t StdId, ExtId, IDE, RTR, DLC;
};
struct CAN_FilterTypeDef
{
    std::uint32_t FilterIdHigh, FilterIdLow, FilterMaskIdHigh, FilterMaskIdLow, FilterFIFOAssignment, FilterBank,
        FilterMode, FilterScale, FilterActivation;
};

// Register encodings as in the bxCAN HAL: field value is (quanta - 1) at the BTR bit position.
inline constexpr auto CAN_MODE_NORMAL             = 0x0U;
inline constexpr auto CAN_MODE_LOOPBACK           = 0x40000000U;
inline constexpr auto CAN_MODE_SILENT             = 0x80000000U;
inline constexpr auto CAN_MODE_SILENT_LOOPBACK    = 0xC0000000U;
inline constexpr auto CAN_SJW_1TQ                 = (0U << 24U);
inline constexpr auto CAN_SJW_2TQ                 = (1U << 24U);
inline constexpr auto CAN_SJW_3TQ                 = (2U << 24U);
inline constexpr auto CAN_SJW_4TQ                 = (3U << 24U);
inline constexpr auto CAN_BS1_1TQ                 = (0U << 16U);
inline constexpr auto CAN_BS1_2TQ                 = (1U << 16U);
inline constexpr auto CAN_BS1_3TQ                 = (2U << 16U);
inline constexpr auto CAN_BS1_4TQ                 = (3U << 16U);
inline constexpr auto CAN_BS1_5TQ                 = (4U << 16U);
inline constexpr auto CAN_BS1_6TQ                 = (5U << 16U);
inline constexpr auto CAN_BS1_7TQ                 = (6U << 16U);
inline constexpr auto CAN_BS1_8TQ                 = (7U << 16U);
inline constexpr auto CAN_BS1_9TQ                 = (8U << 16U);
inline constexpr auto CAN_BS1_10TQ                = (9U << 16U);
inline constexpr auto CAN_BS1_11TQ                = (10U << 16U);
inline constexpr auto CAN_BS1_12TQ                = (11U << 16U);
inline constexpr auto CAN_BS1_13TQ                = (12U << 16U);
inline constexpr auto CAN_BS1_14TQ                = (13U << 16U);
inline constexpr auto CAN_BS1_15TQ                = (14U << 16U);
inline constexpr auto CAN_BS1_16TQ                = (15U << 16U);
inline constexpr auto CAN_BS2_1TQ                 = (0U << 20U);
inline constexpr auto CAN_BS2_2TQ                 = (1U << 20U);
inline constexpr auto CAN_BS2_3TQ                 = (2U << 20U);
inline constexpr auto CAN_BS2_4TQ                 = (3U << 20U);
inline constexpr auto CAN_BS2_5TQ                 = (4U << 20U);
inline constexpr auto CAN_BS2_6TQ                 = (5U << 20U);
inline constexpr auto CAN_BS2_7TQ                 = (6U << 20U);
inline constexpr auto CAN_BS2_8TQ                 = (7U << 20U);
inline constexpr auto CAN_ID_STD                  = 0x0U;
inline constexpr auto CAN_ID_EXT                  = 0x4U;
inline constexpr auto CAN_RTR_DATA                = 0x0U;
inline constexpr auto CAN_RTR_REMOTE              = 0x2U;
inline constexpr auto CAN_RX_FIFO0                = 0x0U;
inline constexpr auto CAN_RX_FIFO1                = 0x1U;
inline constexpr auto CAN_FILTERMODE_IDMASK       = 0x0U;
inline constexpr auto CAN_FILTERSCALE_32BIT       = 0x1U;
inline constexpr auto CAN_FILTER_ENABLE           = 0x1U;
inline constexpr auto CAN_IT_RX_FIFO0_MSG_PENDING = 0x2U;
// Only tested with defined(); enables the backend's legacy bxCAN path.
#define CAN1 (reinterpret_cast<CAN_TypeDef*>(0x40006400U))

namespace fake
{
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
inline int                  init_calls{}, start_calls{}, stop_calls{};
inline HAL_StatusTypeDef    init_result{HAL_OK}, start_result{HAL_OK}, stop_result{HAL_OK};
inline HAL_CAN_StateTypeDef state_at_init{HAL_CAN_STATE_RESET};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void reset_calls()
{
    init_calls = start_calls = stop_calls = 0;
    init_result = start_result = stop_result = HAL_OK;
}
}  // namespace fake

HAL_StatusTypeDef HAL_CAN_Init(CAN_HandleTypeDef* handle)
{
    ++fake::init_calls;
    fake::state_at_init = handle->State;
    if (fake::init_result != HAL_OK)
    {
        handle->State = HAL_CAN_STATE_ERROR;
        return fake::init_result;
    }
    handle->State = HAL_CAN_STATE_READY;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_CAN_Start(CAN_HandleTypeDef* handle)
{
    ++fake::start_calls;
    if (handle->State != HAL_CAN_STATE_READY)
    {
        return HAL_ERROR;
    }
    if (fake::start_result != HAL_OK)
    {
        handle->State = HAL_CAN_STATE_ERROR;
        return fake::start_result;
    }
    handle->State = HAL_CAN_STATE_LISTENING;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_CAN_Stop(CAN_HandleTypeDef* handle)
{
    ++fake::stop_calls;
    if (handle->State != HAL_CAN_STATE_LISTENING)
    {
        return HAL_ERROR;
    }
    if (fake::stop_result != HAL_OK)
    {
        return fake::stop_result;
    }
    handle->State = HAL_CAN_STATE_READY;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_CAN_AddTxMessage(CAN_HandleTypeDef* /*unused*/, const CAN_TxHeaderTypeDef* /*unused*/,
                                       const std::uint8_t* /*unused*/, std::uint32_t* /*unused*/)
{
    return HAL_OK;
}
HAL_StatusTypeDef HAL_CAN_GetRxMessage(CAN_HandleTypeDef* /*unused*/, std::uint32_t /*unused*/,
                                       CAN_RxHeaderTypeDef* /*unused*/, std::uint8_t* /*unused*/)
{
    return HAL_ERROR;
}
HAL_StatusTypeDef HAL_CAN_ConfigFilter(CAN_HandleTypeDef* /*unused*/, const CAN_FilterTypeDef* /*unused*/)
{
    return HAL_OK;
}
HAL_StatusTypeDef HAL_CAN_ActivateNotification(CAN_HandleTypeDef* /*unused*/, std::uint32_t /*unused*/)
{
    return HAL_OK;
}

#include "microhal/backends/stm32/hal/traits.hpp"
#include "microhal/can/can.hpp"

namespace
{
using microhal::can_bit_timing;
using microhal::status;

struct can1_binding final
{
    static constexpr std::uintptr_t base_address{0x40006400U};
    static constexpr std::uint32_t  clock_hz{36'000'000U};
};
using can_cfg = microhal::can::can_config<1U, 500'000U, microhal::can_mode::normal, false, true, can1_binding>;
using can_bus = microhal::can::bus<microhal::stm32_hal_tag, can_cfg>;
using can_api = microhal::backends::stm32::hal::can_api;

// 1 Mbit/s at 36 MHz: prescaler 2, 1 + (3 + 11) + 3 = 18 quanta.
constexpr can_bit_timing one_mbit{2U, 2U, 3U, 11U, 3U};

// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
int failures{};

void expect(const bool condition, const char* what)
{
    if (!condition)
    {
        std::cout << "FAIL: " << what << '\n';
        ++failures;
    }
}

CAN_HandleTypeDef& handle()
{
    return can_api::handle<can_cfg>();
}

void put_in_state(const HAL_CAN_StateTypeDef state)
{
    handle().State = state;
    fake::reset_calls();
}

void reset_handle_is_rejected_without_hal_calls()
{
    put_in_state(HAL_CAN_STATE_RESET);
    expect(can_bus::configure_timing(one_mbit) == status::error, "RESET handle must be rejected");
    expect(fake::stop_calls + fake::init_calls + fake::start_calls == 0, "RESET handle must not reach the HAL");
    expect(handle().State == HAL_CAN_STATE_RESET, "RESET handle must stay untouched");
}

void initialize_starts_the_controller()
{
    put_in_state(HAL_CAN_STATE_RESET);
    expect(can_bus::initialize() == status::ok, "initialize must succeed");
    expect(fake::init_calls == 1 && fake::start_calls == 1, "initialize must Init then Start");
    expect(handle().State == HAL_CAN_STATE_LISTENING, "initialize must leave the controller LISTENING");
    expect(handle().Init.Prescaler == can_api::initial_timing<can_cfg>().prescaler,
           "initial prescaler derived from binding::clock_hz");
}

void invalid_timing_is_rejected_before_stopping()
{
    put_in_state(HAL_CAN_STATE_LISTENING);
    const auto previous_prescaler = handle().Init.Prescaler;
    expect(can_bus::configure_timing(can_bit_timing{}) == status::invalid_argument, "zero timing is invalid");
    // Valid CAN timing that bxCAN cannot encode: BS1 = 10 + 10 > 16 quanta.
    expect(can_bus::configure_timing(can_bit_timing{2U, 1U, 10U, 10U, 3U}) == status::invalid_argument,
           "BS1 beyond 16 quanta is invalid for bxCAN");
    expect(can_bus::configure_timing(can_bit_timing{2U, 1U, 1U, 2U, 9U}) == status::invalid_argument,
           "BS2 beyond 8 quanta is invalid for bxCAN");
    expect(fake::stop_calls + fake::init_calls + fake::start_calls == 0, "invalid timing must not touch the HAL");
    expect(handle().State == HAL_CAN_STATE_LISTENING, "invalid timing must keep the controller running");
    expect(handle().Init.Prescaler == previous_prescaler, "invalid timing must not change Init");
}

void listening_controller_is_stopped_and_restarted()
{
    put_in_state(HAL_CAN_STATE_LISTENING);
    expect(can_bus::configure_timing(one_mbit) == status::ok, "LISTENING reconfiguration must succeed");
    expect(fake::stop_calls == 1 && fake::init_calls == 1 && fake::start_calls == 1, "LISTENING: Stop, Init, Start");
    expect(fake::state_at_init == HAL_CAN_STATE_READY, "Init must run on a stopped controller");
    expect(handle().State == HAL_CAN_STATE_LISTENING, "controller must be running again");
    expect(handle().Init.Prescaler == 2U, "prescaler programmed");
    expect(handle().Init.SyncJumpWidth == CAN_SJW_2TQ, "SJW programmed");
    expect(handle().Init.TimeSeg1 == CAN_BS1_14TQ, "BS1 is propagation + phase 1");
    expect(handle().Init.TimeSeg2 == CAN_BS2_3TQ, "BS2 programmed");
}

void stopped_and_failed_controllers_are_reinitialized_without_stop()
{
    for (const auto state : {HAL_CAN_STATE_READY, HAL_CAN_STATE_ERROR})
    {
        put_in_state(state);
        expect(can_bus::configure_timing(one_mbit) == status::ok, "READY/ERROR reconfiguration must succeed");
        expect(fake::stop_calls == 0, "HAL_CAN_Stop accepts only LISTENING and must not be called");
        expect(fake::init_calls == 1 && fake::start_calls == 1, "READY/ERROR: Init, Start");
        expect(handle().State == HAL_CAN_STATE_LISTENING, "controller must be running after reconfiguration");
    }
}

void hal_failures_propagate_and_stop_the_sequence()
{
    put_in_state(HAL_CAN_STATE_LISTENING);
    fake::stop_result = HAL_TIMEOUT;
    expect(can_bus::configure_timing(one_mbit) == status::error, "Stop failure is reported");
    expect(fake::init_calls == 0 && fake::start_calls == 0, "Stop failure must not re-initialize");

    put_in_state(HAL_CAN_STATE_READY);
    fake::init_result = HAL_ERROR;
    expect(can_bus::configure_timing(one_mbit) == status::error, "Init failure is reported");
    expect(fake::start_calls == 0, "Init failure must not start the controller");
    expect(handle().State == HAL_CAN_STATE_ERROR, "Init failure leaves ERROR");

    // Recovery from that failure: the ERROR handle is re-initialized directly.
    fake::reset_calls();
    expect(can_bus::configure_timing(one_mbit) == status::ok, "ERROR handle can be reconfigured");

    put_in_state(HAL_CAN_STATE_READY);
    fake::start_result = HAL_ERROR;
    expect(can_bus::configure_timing(one_mbit) == status::error, "Start failure is reported");
    expect(fake::init_calls == 1, "Start failure happens after Init");
    expect(handle().State == HAL_CAN_STATE_ERROR, "Start failure leaves ERROR");

    put_in_state(HAL_CAN_STATE_RESET);
    fake::start_result = HAL_ERROR;
    expect(can_bus::initialize() == status::error, "initialize reports Start failure");
}
}  // namespace

int main()
{
    reset_handle_is_rejected_without_hal_calls();
    initialize_starts_the_controller();
    invalid_timing_is_rejected_before_stopping();
    listening_controller_is_stopped_and_restarted();
    stopped_and_failed_controllers_are_reinitialized_without_stop();
    hal_failures_propagate_and_stop_the_sequence();
    if (failures == 0)
    {
        std::puts("stm32_hal_can_state: all checks passed");
    }
    return failures == 0 ? 0 : 1;
}
