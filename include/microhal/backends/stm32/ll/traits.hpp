// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file traits.hpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#pragma once

#ifndef MICROHAL_BACKENDS_STM32_LL_TRAITS_HPP
#define MICROHAL_BACKENDS_STM32_LL_TRAITS_HPP

#include <microutil/numeric.hpp>
#include "microhal/backends/stm32/pwm_timing.hpp"
#include "microhal/backends/stm32/watchdog_timing.hpp"
#include "microhal/core/backend_config.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace microhal::dma
{
enum class dma_direction : std::uint8_t;
enum class dma_priority : std::uint8_t;
}  // namespace microhal::dma

// STM32 LL HAL includes - conditional based on MCU family
#if defined(STM32C0)
#include "stm32c0xx_ll_bus.h"
#include "stm32c0xx_ll_crc.h"
#include "stm32c0xx_ll_dma.h"
#include "stm32c0xx_ll_gpio.h"
#include "stm32c0xx_ll_i2c.h"
#include "stm32c0xx_ll_rcc.h"
#include "stm32c0xx_ll_rtc.h"
#include "stm32c0xx_ll_spi.h"
#include "stm32c0xx_ll_tim.h"
#include "stm32c0xx_ll_usart.h"
#elif defined(STM32F0)
#include "stm32f0xx_ll_adc.h"
#include "stm32f0xx_ll_bus.h"
#include "stm32f0xx_ll_crc.h"
#include "stm32f0xx_ll_dac.h"
#include "stm32f0xx_ll_dma.h"
#include "stm32f0xx_ll_gpio.h"
#include "stm32f0xx_ll_i2c.h"
#include "stm32f0xx_ll_rcc.h"
#include "stm32f0xx_ll_rtc.h"
#include "stm32f0xx_ll_spi.h"
#include "stm32f0xx_ll_tim.h"
#include "stm32f0xx_ll_usart.h"
#elif defined(STM32F1)
#include "stm32f1xx_ll_bus.h"
#include "stm32f1xx_ll_crc.h"
#include "stm32f1xx_ll_dac.h"
#include "stm32f1xx_ll_dma.h"
#include "stm32f1xx_ll_gpio.h"
#include "stm32f1xx_ll_i2c.h"
#include "stm32f1xx_ll_rcc.h"
#include "stm32f1xx_ll_rtc.h"
#include "stm32f1xx_ll_spi.h"
#include "stm32f1xx_ll_tim.h"
#include "stm32f1xx_ll_usart.h"
#elif defined(STM32F2)
#include "stm32f2xx_ll_bus.h"
#include "stm32f2xx_ll_crc.h"
#include "stm32f2xx_ll_dac.h"
#include "stm32f2xx_ll_dma.h"
#include "stm32f2xx_ll_gpio.h"
#include "stm32f2xx_ll_i2c.h"
#include "stm32f2xx_ll_rcc.h"
#include "stm32f2xx_ll_rng.h"
#include "stm32f2xx_ll_rtc.h"
#include "stm32f2xx_ll_spi.h"
#include "stm32f2xx_ll_tim.h"
#include "stm32f2xx_ll_usart.h"
#elif defined(STM32F3)
#include "stm32f3xx_ll_bus.h"
#include "stm32f3xx_ll_crc.h"
#include "stm32f3xx_ll_dac.h"
#include "stm32f3xx_ll_dma.h"
#include "stm32f3xx_ll_gpio.h"
#include "stm32f3xx_ll_i2c.h"
#include "stm32f3xx_ll_rcc.h"
#include "stm32f3xx_ll_rtc.h"
#include "stm32f3xx_ll_spi.h"
#include "stm32f3xx_ll_tim.h"
#include "stm32f3xx_ll_usart.h"
#elif defined(STM32F4)
#include "stm32f4xx_ll_adc.h"
#include "stm32f4xx_ll_bus.h"
#include "stm32f4xx_ll_crc.h"
#include "stm32f4xx_ll_dac.h"
#include "stm32f4xx_ll_dma.h"
#include "stm32f4xx_ll_gpio.h"
#include "stm32f4xx_ll_i2c.h"
#include "stm32f4xx_ll_rcc.h"
#include "stm32f4xx_ll_rng.h"
#include "stm32f4xx_ll_rtc.h"
#include "stm32f4xx_ll_spi.h"
#include "stm32f4xx_ll_tim.h"
#include "stm32f4xx_ll_usart.h"
#elif defined(STM32F7)
#include "stm32f7xx_ll_bus.h"
#include "stm32f7xx_ll_crc.h"
#include "stm32f7xx_ll_dac.h"
#include "stm32f7xx_ll_dma.h"
#include "stm32f7xx_ll_gpio.h"
#include "stm32f7xx_ll_i2c.h"
#include "stm32f7xx_ll_rcc.h"
#include "stm32f7xx_ll_rng.h"
#include "stm32f7xx_ll_rtc.h"
#include "stm32f7xx_ll_spi.h"
#include "stm32f7xx_ll_tim.h"
#include "stm32f7xx_ll_usart.h"
#elif defined(STM32G0)
#include "stm32g0xx_ll_bus.h"
#include "stm32g0xx_ll_crc.h"
#include "stm32g0xx_ll_dac.h"
#include "stm32g0xx_ll_dma.h"
#include "stm32g0xx_ll_gpio.h"
#include "stm32g0xx_ll_i2c.h"
#include "stm32g0xx_ll_lpuart.h"
#include "stm32g0xx_ll_rcc.h"
#include "stm32g0xx_ll_rng.h"
#include "stm32g0xx_ll_rtc.h"
#include "stm32g0xx_ll_spi.h"
#include "stm32g0xx_ll_tim.h"
#include "stm32g0xx_ll_usart.h"
#elif defined(STM32G4)
#include "stm32g4xx_ll_adc.h"
#include "stm32g4xx_ll_bus.h"
#include "stm32g4xx_ll_crc.h"
#include "stm32g4xx_ll_dac.h"
#include "stm32g4xx_ll_dma.h"
#include "stm32g4xx_ll_gpio.h"
#include "stm32g4xx_ll_i2c.h"
#include "stm32g4xx_ll_lpuart.h"
#include "stm32g4xx_ll_rcc.h"
#include "stm32g4xx_ll_rng.h"
#include "stm32g4xx_ll_rtc.h"
#include "stm32g4xx_ll_spi.h"
#include "stm32g4xx_ll_tim.h"
#include "stm32g4xx_ll_usart.h"
#elif defined(STM32H5)
#include "stm32h5xx_ll_bus.h"
#include "stm32h5xx_ll_crc.h"
#include "stm32h5xx_ll_dac.h"
#include "stm32h5xx_ll_dma.h"
#include "stm32h5xx_ll_gpio.h"
#include "stm32h5xx_ll_i2c.h"
#include "stm32h5xx_ll_lpuart.h"
#include "stm32h5xx_ll_rcc.h"
#include "stm32h5xx_ll_rng.h"
#include "stm32h5xx_ll_rtc.h"
#include "stm32h5xx_ll_spi.h"
#include "stm32h5xx_ll_tim.h"
#include "stm32h5xx_ll_usart.h"
#elif defined(STM32H7RS)
#include "stm32h7rsxx_ll_bus.h"
#include "stm32h7rsxx_ll_crc.h"
#include "stm32h7rsxx_ll_dma.h"
#include "stm32h7rsxx_ll_gpio.h"
#include "stm32h7rsxx_ll_i2c.h"
#include "stm32h7rsxx_ll_lpuart.h"
#include "stm32h7rsxx_ll_rcc.h"
#include "stm32h7rsxx_ll_rng.h"
#include "stm32h7rsxx_ll_rtc.h"
#include "stm32h7rsxx_ll_spi.h"
#include "stm32h7rsxx_ll_tim.h"
#include "stm32h7rsxx_ll_usart.h"
#elif defined(STM32L0)
#include "stm32l0xx_ll_bus.h"
#include "stm32l0xx_ll_crc.h"
#include "stm32l0xx_ll_dac.h"
#include "stm32l0xx_ll_dma.h"
#include "stm32l0xx_ll_gpio.h"
#include "stm32l0xx_ll_i2c.h"
#include "stm32l0xx_ll_lpuart.h"
#include "stm32l0xx_ll_rcc.h"
#include "stm32l0xx_ll_rng.h"
#include "stm32l0xx_ll_rtc.h"
#include "stm32l0xx_ll_spi.h"
#include "stm32l0xx_ll_tim.h"
#include "stm32l0xx_ll_usart.h"
#elif defined(STM32L1)
#include "stm32l1xx_ll_bus.h"
#include "stm32l1xx_ll_crc.h"
#include "stm32l1xx_ll_dac.h"
#include "stm32l1xx_ll_dma.h"
#include "stm32l1xx_ll_gpio.h"
#include "stm32l1xx_ll_i2c.h"
#include "stm32l1xx_ll_rcc.h"
#include "stm32l1xx_ll_rtc.h"
#include "stm32l1xx_ll_spi.h"
#include "stm32l1xx_ll_tim.h"
#include "stm32l1xx_ll_usart.h"
#elif defined(STM32L4)
#include "stm32l4xx_ll_adc.h"
#include "stm32l4xx_ll_bus.h"
#include "stm32l4xx_ll_crc.h"
#include "stm32l4xx_ll_dac.h"
#include "stm32l4xx_ll_dma.h"
#include "stm32l4xx_ll_gpio.h"
#include "stm32l4xx_ll_i2c.h"
#include "stm32l4xx_ll_lpuart.h"
#include "stm32l4xx_ll_rcc.h"
#include "stm32l4xx_ll_rng.h"
#include "stm32l4xx_ll_rtc.h"
#include "stm32l4xx_ll_spi.h"
#include "stm32l4xx_ll_tim.h"
#include "stm32l4xx_ll_usart.h"
#elif defined(STM32L5)
#include "stm32l5xx_ll_bus.h"
#include "stm32l5xx_ll_crc.h"
#include "stm32l5xx_ll_dac.h"
#include "stm32l5xx_ll_dma.h"
#include "stm32l5xx_ll_gpio.h"
#include "stm32l5xx_ll_i2c.h"
#include "stm32l5xx_ll_lpuart.h"
#include "stm32l5xx_ll_rcc.h"
#include "stm32l5xx_ll_rng.h"
#include "stm32l5xx_ll_rtc.h"
#include "stm32l5xx_ll_spi.h"
#include "stm32l5xx_ll_tim.h"
#include "stm32l5xx_ll_usart.h"
#elif defined(STM32N6)
#include "stm32n6xx_ll_bus.h"
#include "stm32n6xx_ll_crc.h"
#include "stm32n6xx_ll_dma.h"
#include "stm32n6xx_ll_gpio.h"
#include "stm32n6xx_ll_i2c.h"
#include "stm32n6xx_ll_lpuart.h"
#include "stm32n6xx_ll_rcc.h"
#include "stm32n6xx_ll_rng.h"
#include "stm32n6xx_ll_rtc.h"
#include "stm32n6xx_ll_spi.h"
#include "stm32n6xx_ll_tim.h"
#include "stm32n6xx_ll_usart.h"
#elif defined(STM32U0)
#include "stm32u0xx_ll_bus.h"
#include "stm32u0xx_ll_crc.h"
#include "stm32u0xx_ll_dac.h"
#include "stm32u0xx_ll_dma.h"
#include "stm32u0xx_ll_gpio.h"
#include "stm32u0xx_ll_i2c.h"
#include "stm32u0xx_ll_lpuart.h"
#include "stm32u0xx_ll_rcc.h"
#include "stm32u0xx_ll_rng.h"
#include "stm32u0xx_ll_rtc.h"
#include "stm32u0xx_ll_spi.h"
#include "stm32u0xx_ll_tim.h"
#include "stm32u0xx_ll_usart.h"
#elif defined(STM32U3)
#include "stm32u3xx_ll_bus.h"
#include "stm32u3xx_ll_crc.h"
#include "stm32u3xx_ll_dac.h"
#include "stm32u3xx_ll_dma.h"
#include "stm32u3xx_ll_gpio.h"
#include "stm32u3xx_ll_i2c.h"
#include "stm32u3xx_ll_lpuart.h"
#include "stm32u3xx_ll_rcc.h"
#include "stm32u3xx_ll_rng.h"
#include "stm32u3xx_ll_rtc.h"
#include "stm32u3xx_ll_spi.h"
#include "stm32u3xx_ll_tim.h"
#include "stm32u3xx_ll_usart.h"
#elif defined(STM32U5)
#include "stm32u5xx_ll_adc.h"
#include "stm32u5xx_ll_bus.h"
#include "stm32u5xx_ll_crc.h"
#include "stm32u5xx_ll_dac.h"
#include "stm32u5xx_ll_dma.h"
#include "stm32u5xx_ll_gpio.h"
#include "stm32u5xx_ll_i2c.h"
#include "stm32u5xx_ll_lpuart.h"
#include "stm32u5xx_ll_rcc.h"
#include "stm32u5xx_ll_rng.h"
#include "stm32u5xx_ll_rtc.h"
#include "stm32u5xx_ll_spi.h"
#include "stm32u5xx_ll_tim.h"
#include "stm32u5xx_ll_usart.h"
#elif defined(STM32H7)
#include "stm32h7xx_ll_adc.h"
#include "stm32h7xx_ll_bus.h"
#include "stm32h7xx_ll_crc.h"
#include "stm32h7xx_ll_dac.h"
#include "stm32h7xx_ll_dma.h"
#include "stm32h7xx_ll_gpio.h"
#include "stm32h7xx_ll_i2c.h"
#include "stm32h7xx_ll_lpuart.h"
#include "stm32h7xx_ll_rcc.h"
#include "stm32h7xx_ll_rng.h"
#include "stm32h7xx_ll_rtc.h"
#include "stm32h7xx_ll_spi.h"
#include "stm32h7xx_ll_tim.h"
#include "stm32h7xx_ll_usart.h"
#elif defined(STM32WB)
#include "stm32wbxx_ll_bus.h"
#include "stm32wbxx_ll_crc.h"
#include "stm32wbxx_ll_dma.h"
#include "stm32wbxx_ll_gpio.h"
#include "stm32wbxx_ll_i2c.h"
#include "stm32wbxx_ll_lpuart.h"
#include "stm32wbxx_ll_rcc.h"
#include "stm32wbxx_ll_rng.h"
#include "stm32wbxx_ll_rtc.h"
#include "stm32wbxx_ll_spi.h"
#include "stm32wbxx_ll_tim.h"
#include "stm32wbxx_ll_usart.h"
#else
#if !defined(MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS)
#warning \
    "No STM32 MCU family defined. Define one of: STM32C0, STM32F0, STM32F1, STM32F2, STM32F3, STM32F4, STM32F7, STM32G0, STM32G4, STM32H5, STM32H7, STM32H7RS, STM32L0, STM32L1, STM32L4, STM32L5, STM32N6, STM32U0, STM32U3, STM32U5, STM32WB"
#endif
#endif

// Optional STM32 Cube HAL module headers used to provide LL-backend runtime paths
// for peripherals without comprehensive LL APIs across families.
#if defined(STM32C0)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32c0xx_hal_sd.h")
#include "stm32c0xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32c0xx_hal_qspi.h")
#include "stm32c0xx_hal_qspi.h"
#endif
#elif defined(STM32F0)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32f0xx_hal_sd.h")
#include "stm32f0xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32f0xx_hal_qspi.h")
#include "stm32f0xx_hal_qspi.h"
#endif
#elif defined(STM32F1)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32f1xx_hal_sd.h")
#include "stm32f1xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32f1xx_hal_qspi.h")
#include "stm32f1xx_hal_qspi.h"
#endif
#elif defined(STM32F2)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32f2xx_hal_sd.h")
#include "stm32f2xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32f2xx_hal_qspi.h")
#include "stm32f2xx_hal_qspi.h"
#endif
#elif defined(STM32F3)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32f3xx_hal_sd.h")
#include "stm32f3xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32f3xx_hal_qspi.h")
#include "stm32f3xx_hal_qspi.h"
#endif
#elif defined(STM32F4)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32f4xx_hal_sd.h")
#include "stm32f4xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32f4xx_hal_qspi.h")
#include "stm32f4xx_hal_qspi.h"
#endif
#elif defined(STM32F7)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32f7xx_hal_sd.h")
#include "stm32f7xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32f7xx_hal_qspi.h")
#include "stm32f7xx_hal_qspi.h"
#endif
#elif defined(STM32G0)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32g0xx_hal_sd.h")
#include "stm32g0xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32g0xx_hal_qspi.h")
#include "stm32g0xx_hal_qspi.h"
#endif
#elif defined(STM32G4)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32g4xx_hal_sd.h")
#include "stm32g4xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32g4xx_hal_qspi.h")
#include "stm32g4xx_hal_qspi.h"
#endif
#elif defined(STM32H5)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32h5xx_hal_sd.h")
#include "stm32h5xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32h5xx_hal_qspi.h")
#include "stm32h5xx_hal_qspi.h"
#endif
#elif defined(STM32H7RS)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32h7rsxx_hal_sd.h")
#include "stm32h7rsxx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32h7rsxx_hal_qspi.h")
#include "stm32h7rsxx_hal_qspi.h"
#endif
#elif defined(STM32L0)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32l0xx_hal_sd.h")
#include "stm32l0xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32l0xx_hal_qspi.h")
#include "stm32l0xx_hal_qspi.h"
#endif
#elif defined(STM32L1)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32l1xx_hal_sd.h")
#include "stm32l1xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32l1xx_hal_qspi.h")
#include "stm32l1xx_hal_qspi.h"
#endif
#elif defined(STM32L4)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32l4xx_hal_sd.h")
#include "stm32l4xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32l4xx_hal_qspi.h")
#include "stm32l4xx_hal_qspi.h"
#endif
#elif defined(STM32L5)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32l5xx_hal_sd.h")
#include "stm32l5xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32l5xx_hal_qspi.h")
#include "stm32l5xx_hal_qspi.h"
#endif
#elif defined(STM32N6)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32n6xx_hal_sd.h")
#include "stm32n6xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32n6xx_hal_qspi.h")
#include "stm32n6xx_hal_qspi.h"
#endif
#elif defined(STM32U0)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32u0xx_hal_sd.h")
#include "stm32u0xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32u0xx_hal_qspi.h")
#include "stm32u0xx_hal_qspi.h"
#endif
#elif defined(STM32U3)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32u3xx_hal_sd.h")
#include "stm32u3xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32u3xx_hal_qspi.h")
#include "stm32u3xx_hal_qspi.h"
#endif
#elif defined(STM32U5)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32u5xx_hal_sd.h")
#include "stm32u5xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32u5xx_hal_qspi.h")
#include "stm32u5xx_hal_qspi.h"
#endif
#elif defined(STM32H7)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32h7xx_hal_sd.h")
#include "stm32h7xx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32h7xx_hal_qspi.h")
#include "stm32h7xx_hal_qspi.h"
#endif
#elif defined(STM32WB)
#if defined(HAL_SD_MODULE_ENABLED) && __has_include("stm32wbxx_hal_sd.h")
#include "stm32wbxx_hal_sd.h"
#endif
#if defined(HAL_QSPI_MODULE_ENABLED) && __has_include("stm32wbxx_hal_qspi.h")
#include "stm32wbxx_hal_qspi.h"
#endif
#endif

#if defined(STM32C0) || defined(STM32F0) || defined(STM32F1) || defined(STM32F2) || defined(STM32F3) ||   \
    defined(STM32F4) || defined(STM32F7) || defined(STM32G0) || defined(STM32G4) || defined(STM32H5) ||   \
    defined(STM32H7) || defined(STM32H7RS) || defined(STM32L0) || defined(STM32L1) || defined(STM32L4) || \
    defined(STM32L5) || defined(STM32N6) || defined(STM32U0) || defined(STM32U3) || defined(STM32U5) ||   \
    defined(STM32WB)
#define MICROHAL_STM32_LL_FAMILY_SELECTED 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_FAMILY_SELECTED 0
#endif

#if defined(STM32H5) || defined(STM32H7RS) || defined(STM32N6) || defined(STM32U3) || defined(STM32U5)
#define MICROHAL_STM32_LL_DMA_RUNTIME 0
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_DMA_RUNTIME 1
#endif

#if defined(STM32F1) || defined(STM32F2) || defined(STM32F4) || defined(STM32F7) || defined(STM32H5) ||   \
    defined(STM32H7) || defined(STM32H7RS) || defined(STM32L1) || defined(STM32L4) || defined(STM32L5) || \
    defined(STM32N6) || defined(STM32U3) || defined(STM32U5)
#define MICROHAL_STM32_LL_SD_RUNTIME 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_SD_RUNTIME 0
#endif

#if defined(STM32C0) && __has_include("stm32c0xx_ll_iwdg.h")
#include "stm32c0xx_ll_iwdg.h"
#elif defined(STM32F0) && __has_include("stm32f0xx_ll_iwdg.h")
#include "stm32f0xx_ll_iwdg.h"
#elif defined(STM32F1) && __has_include("stm32f1xx_ll_iwdg.h")
#include "stm32f1xx_ll_iwdg.h"
#elif defined(STM32F2) && __has_include("stm32f2xx_ll_iwdg.h")
#include "stm32f2xx_ll_iwdg.h"
#elif defined(STM32F3) && __has_include("stm32f3xx_ll_iwdg.h")
#include "stm32f3xx_ll_iwdg.h"
#elif defined(STM32F4) && __has_include("stm32f4xx_ll_iwdg.h")
#include "stm32f4xx_ll_iwdg.h"
#elif defined(STM32F7) && __has_include("stm32f7xx_ll_iwdg.h")
#include "stm32f7xx_ll_iwdg.h"
#elif defined(STM32G0) && __has_include("stm32g0xx_ll_iwdg.h")
#include "stm32g0xx_ll_iwdg.h"
#elif defined(STM32G4) && __has_include("stm32g4xx_ll_iwdg.h")
#include "stm32g4xx_ll_iwdg.h"
#elif defined(STM32H5) && __has_include("stm32h5xx_ll_iwdg.h")
#include "stm32h5xx_ll_iwdg.h"
#elif defined(STM32H7) && __has_include("stm32h7xx_ll_iwdg.h")
#include "stm32h7xx_ll_iwdg.h"
#elif defined(STM32H7RS) && __has_include("stm32h7rsxx_ll_iwdg.h")
#include "stm32h7rsxx_ll_iwdg.h"
#elif defined(STM32L0) && __has_include("stm32l0xx_ll_iwdg.h")
#include "stm32l0xx_ll_iwdg.h"
#elif defined(STM32L1) && __has_include("stm32l1xx_ll_iwdg.h")
#include "stm32l1xx_ll_iwdg.h"
#elif defined(STM32L4) && __has_include("stm32l4xx_ll_iwdg.h")
#include "stm32l4xx_ll_iwdg.h"
#elif defined(STM32L5) && __has_include("stm32l5xx_ll_iwdg.h")
#include "stm32l5xx_ll_iwdg.h"
#elif defined(STM32N6) && __has_include("stm32n6xx_ll_iwdg.h")
#include "stm32n6xx_ll_iwdg.h"
#elif defined(STM32U0) && __has_include("stm32u0xx_ll_iwdg.h")
#include "stm32u0xx_ll_iwdg.h"
#elif defined(STM32U3) && __has_include("stm32u3xx_ll_iwdg.h")
#include "stm32u3xx_ll_iwdg.h"
#elif defined(STM32U5) && __has_include("stm32u5xx_ll_iwdg.h")
#include "stm32u5xx_ll_iwdg.h"
#elif defined(STM32WB) && __has_include("stm32wbxx_ll_iwdg.h")
#include "stm32wbxx_ll_iwdg.h"
#endif

#if MICROHAL_ENABLE_STM32_HAL
#include "microhal/backends/stm32/hal/traits.hpp"
#endif
#include "microhal/backends/stm32/adc_registers.hpp"
#include "microhal/backends/stm32/ll/serial_modes.hpp"
#if defined(TIM_CCER_CC1E)
#include "microhal/backends/stm32/timer_cc_engine.hpp"
#endif
#include "microhal/core/traits.hpp"

namespace microhal::backends::stm32::ll
{

inline constexpr bool family_has_rng =
#if defined(STM32F2) || defined(STM32F4) || defined(STM32F7) || defined(STM32G0) || defined(STM32G4) ||   \
    defined(STM32H5) || defined(STM32H7) || defined(STM32H7RS) || defined(STM32L0) || defined(STM32L4) || \
    defined(STM32L5) || defined(STM32N6) || defined(STM32U0) || defined(STM32U3) || defined(STM32U5) ||   \
    defined(STM32WB)
    true;
#else
    false;
#endif

inline constexpr bool family_has_lpuart =
#if defined(STM32G0) || defined(STM32G4) || defined(STM32H5) || defined(STM32H7) || defined(STM32H7RS) || \
    defined(STM32L0) || defined(STM32L4) || defined(STM32L5) || defined(STM32N6) || defined(STM32U0) ||   \
    defined(STM32U3) || defined(STM32U5) || defined(STM32WB)
    true;
#else
    false;
#endif

#if defined(I2C1) || defined(I2C2) || defined(I2C3) || defined(I2C4) || defined(I2C5) || defined(I2C6)
#define MICROHAL_STM32_LL_HAS_I2C 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_HAS_I2C 0
#endif

#if defined(SPI1) || defined(SPI2) || defined(SPI3) || defined(SPI4) || defined(SPI5) || defined(SPI6)
#define MICROHAL_STM32_LL_HAS_SPI 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_HAS_SPI 0
#endif

#if defined(USART1) || defined(USART2) || defined(USART3) || defined(UART4) || defined(UART5) || defined(USART6) ||  \
    defined(UART7) || defined(UART8) || defined(UART9) || defined(UART10) || defined(USART10) || defined(USART11) || \
    defined(USART12) || defined(UART11) || defined(UART12) || defined(LPUART1) || defined(LPUART2) || defined(LPUART3)
#define MICROHAL_STM32_LL_HAS_UART 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_HAS_UART 0
#endif

#if defined(TIM1) || defined(TIM2) || defined(TIM3) || defined(TIM4) || defined(TIM5) || defined(TIM6) ||       \
    defined(TIM7) || defined(TIM8) || defined(TIM9) || defined(TIM10) || defined(TIM11) || defined(TIM12) ||    \
    defined(TIM13) || defined(TIM14) || defined(TIM15) || defined(TIM16) || defined(TIM17) || defined(TIM18) || \
    defined(TIM19) || defined(TIM20) || defined(TIM23) || defined(TIM24)
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_HAS_TIM 1
#else
#define MICROHAL_STM32_LL_HAS_TIM 0
// NOLINTEND(cppcoreguidelines-macro-usage)
#endif

#if defined(ADC1) || defined(ADC2) || defined(ADC3) || defined(ADC4) || defined(ADC5)
#define MICROHAL_STM32_LL_HAS_ADC 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_HAS_ADC 0
#endif

#if defined(DAC) || defined(DAC1) || defined(DAC2) || defined(DAC3) || defined(DAC4)
#define MICROHAL_STM32_LL_HAS_DAC 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_HAS_DAC 0
#endif

#if defined(QUADSPI) && defined(HAL_QSPI_MODULE_ENABLED)
#define MICROHAL_STM32_LL_HAS_QSPI 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_HAS_QSPI 0
#endif

#if (defined(SDIO) || defined(SDMMC1)) && defined(HAL_SD_MODULE_ENABLED) && MICROHAL_STM32_LL_SD_RUNTIME
#define MICROHAL_STM32_LL_HAS_SD 1
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_STM32_LL_HAS_SD 0
#endif

inline constexpr std::uint32_t family_gpio_port_count =
#if defined(GPIOA)
    1U +
#else
    0U +
#endif
#if defined(GPIOB)
    1U +
#else
    0U +
#endif
#if defined(GPIOC)
    1U +
#else
    0U +
#endif
#if defined(GPIOD)
    1U +
#else
    0U +
#endif
#if defined(GPIOE)
    1U +
#else
    0U +
#endif
#if defined(GPIOF)
    1U +
#else
    0U +
#endif
#if defined(GPIOG)
    1U +
#else
    0U +
#endif
#if defined(GPIOH)
    1U +
#else
    0U +
#endif
#if defined(GPIOI)
    1U +
#else
    0U +
#endif
#if defined(GPIOJ)
    1U +
#else
    0U +
#endif
#if defined(GPIOK)
    1U +
#else
    0U +
#endif
    0U;

inline constexpr std::uint32_t i2c_instance_count =
#if defined(I2C1)
    1U +
#else
    0U +
#endif
#if defined(I2C2)
    1U +
#else
    0U +
#endif
#if defined(I2C3)
    1U +
#else
    0U +
#endif
#if defined(I2C4)
    1U +
#else
    0U +
#endif
#if defined(I2C5)
    1U +
#else
    0U +
#endif
#if defined(I2C6)
    1U +
#else
    0U +
#endif
    0U;

inline constexpr std::uint32_t spi_instance_count =
#if defined(SPI1)
    1U +
#else
    0U +
#endif
#if defined(SPI2)
    1U +
#else
    0U +
#endif
#if defined(SPI3)
    1U +
#else
    0U +
#endif
#if defined(SPI4)
    1U +
#else
    0U +
#endif
#if defined(SPI5)
    1U +
#else
    0U +
#endif
#if defined(SPI6)
    1U +
#else
    0U +
#endif
    0U;

inline constexpr std::uint32_t uart_instance_count =
#if defined(USART1)
    1U +
#else
    0U +
#endif
#if defined(USART2)
    1U +
#else
    0U +
#endif
#if defined(USART3)
    1U +
#else
    0U +
#endif
#if defined(UART4)
    1U +
#else
    0U +
#endif
#if defined(UART5)
    1U +
#else
    0U +
#endif
#if defined(USART6)
    1U +
#else
    0U +
#endif
#if defined(UART7)
    1U +
#else
    0U +
#endif
#if defined(UART8)
    1U +
#else
    0U +
#endif
#if defined(UART9)
    1U +
#else
    0U +
#endif
#if defined(UART10)
    1U +
#else
    0U +
#endif
#if defined(USART10)
    1U +
#else
    0U +
#endif
#if defined(USART11)
    1U +
#else
    0U +
#endif
#if defined(USART12)
    1U +
#else
    0U +
#endif
#if defined(UART11)
    1U +
#else
    0U +
#endif
#if defined(UART12)
    1U +
#else
    0U +
#endif
#if defined(LPUART1)
    1U +
#else
    0U +
#endif
#if defined(LPUART2)
    1U +
#else
    0U +
#endif
#if defined(LPUART3)
    1U +
#else
    0U +
#endif
    0U;

inline constexpr std::uint32_t timer_instance_count =
#if defined(TIM1)
    1U +
#else
    0U +
#endif
#if defined(TIM2)
    1U +
#else
    0U +
#endif
#if defined(TIM3)
    1U +
#else
    0U +
#endif
#if defined(TIM4)
    1U +
#else
    0U +
#endif
#if defined(TIM5)
    1U +
#else
    0U +
#endif
#if defined(TIM6)
    1U +
#else
    0U +
#endif
#if defined(TIM7)
    1U +
#else
    0U +
#endif
#if defined(TIM8)
    1U +
#else
    0U +
#endif
#if defined(TIM9)
    1U +
#else
    0U +
#endif
#if defined(TIM10)
    1U +
#else
    0U +
#endif
#if defined(TIM11)
    1U +
#else
    0U +
#endif
#if defined(TIM12)
    1U +
#else
    0U +
#endif
#if defined(TIM13)
    1U +
#else
    0U +
#endif
#if defined(TIM14)
    1U +
#else
    0U +
#endif
#if defined(TIM15)
    1U +
#else
    0U +
#endif
#if defined(TIM16)
    1U +
#else
    0U +
#endif
#if defined(TIM17)
    1U +
#else
    0U +
#endif
#if defined(TIM18)
    1U +
#else
    0U +
#endif
#if defined(TIM19)
    1U +
#else
    0U +
#endif
#if defined(TIM20)
    1U +
#else
    0U +
#endif
#if defined(TIM23)
    1U +
#else
    0U +
#endif
#if defined(TIM24)
    1U +
#else
    0U +
#endif
    0U;

inline constexpr std::uint32_t adc_instance_count =
#if defined(ADC1)
    1U +
#else
    0U +
#endif
#if defined(ADC2)
    1U +
#else
    0U +
#endif
#if defined(ADC3)
    1U +
#else
    0U +
#endif
#if defined(ADC4)
    1U +
#else
    0U +
#endif
#if defined(ADC5)
    1U +
#else
    0U +
#endif
    0U;

inline constexpr std::uint32_t dac_instance_count =
#if defined(DAC1)
    1U +
#else
    0U +
#endif
#if defined(DAC2)
    1U +
#else
    0U +
#endif
#if defined(DAC3)
    1U +
#else
    0U +
#endif
#if defined(DAC4)
    1U +
#else
    0U +
#endif
#if !defined(DAC1) && !defined(DAC2) && !defined(DAC3) && !defined(DAC4) && defined(DAC)
    1U +
#else
    0U +
#endif
    0U;

inline constexpr std::uint32_t dma_controller_count =
#if defined(DMA1)
    1U +
#else
    0U +
#endif
#if defined(DMA2)
    1U +
#else
    0U +
#endif
    0U;

/// @brief Returns the peripheral base address selected by the configuration.
template<typename Config>
consteval std::uintptr_t peripheral_base_address() noexcept
{
    if constexpr (requires { Config::base_address; })
    {
        return Config::base_address;
    }
    else if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::base_address; })
        {
            return binding::base_address;
        }
        else
        {
            static_assert(
                dependent_false_v<Config>,
                "microHAL: STM32 LL peripheral configs must expose binding::base_address or Config::base_address.");
            return 0U;
        }
    }
    else
    {
        static_assert(
            dependent_false_v<Config>,
            "microHAL: STM32 LL peripheral configs must expose binding::base_address or Config::base_address.");
        return 0U;
    }
}

/// @brief Returns the peripheral instance selected by the configuration.
template<typename PeripheralType, typename Config>
constexpr auto peripheral_instance() noexcept -> PeripheralType*
{
    // The register interface
    // encodes pointers as numeric addresses.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
    return reinterpret_cast<PeripheralType*>(peripheral_base_address<Config>());
}

#if defined(GPIOA)
// Helper to get GPIO port
/// @brief Returns the configured GPIO port.
template<std::uint8_t PortIndex>
consteval GPIO_TypeDef* gpio_port() noexcept
{
    constexpr std::array<GPIO_TypeDef*, 11> ports = {GPIOA,
#if defined(GPIOB)
                                                     GPIOB,
#else
                                                     nullptr,
#endif
#if defined(GPIOC)
                                                     GPIOC,
#else
                                                     nullptr,
#endif
#if defined(GPIOD)
                                                     GPIOD,
#else
                                                     nullptr,
#endif
#if defined(GPIOE)
                                                     GPIOE,
#else
                                                     nullptr,
#endif
#if defined(GPIOF)
                                                     GPIOF,
#else
                                                     nullptr,
#endif
#if defined(GPIOG)
                                                     GPIOG,
#else
                                                     nullptr,
#endif
#if defined(GPIOH)
                                                     GPIOH,
#else
                                                     nullptr,
#endif
#if defined(GPIOI)
                                                     GPIOI,
#else
                                                     nullptr,
#endif
#if defined(GPIOJ)
                                                     GPIOJ,
#else
                                                     nullptr,
#endif
#if defined(GPIOK)
                                                     GPIOK
#else
                                                     nullptr
#endif
    };
    return ports[PortIndex];
}

// Map microHAL gpio_mode to LL mode
/// @brief Converts the GPIO configuration to its low-level mode.
consteval std::uint32_t ll_gpio_mode(const gpio_mode mode) noexcept
{
    switch (mode)
    {
    case gpio_mode::input:
        return LL_GPIO_MODE_INPUT;
    case gpio_mode::output:
        return LL_GPIO_MODE_OUTPUT;
    case gpio_mode::alternate:
        return LL_GPIO_MODE_ALTERNATE;
    case gpio_mode::analog:
        return LL_GPIO_MODE_ANALOG;
    default:
        return LL_GPIO_MODE_INPUT;
    }
}

// Map microHAL gpio_pull to LL pull
/// @brief Converts the GPIO pull setting to its low-level value.
consteval std::uint32_t ll_gpio_pull(const gpio_pull pull) noexcept
{
    switch (pull)
    {
    case gpio_pull::none:
#if defined(LL_GPIO_PULL_NO)
        return LL_GPIO_PULL_NO;
#else
        return LL_GPIO_PULL_DOWN;
#endif
    case gpio_pull::up:
        return LL_GPIO_PULL_UP;
    case gpio_pull::down:
        return LL_GPIO_PULL_DOWN;
    default:
#if defined(LL_GPIO_PULL_NO)
        return LL_GPIO_PULL_NO;
#else
        return LL_GPIO_PULL_DOWN;
#endif
    }
}

// Map microHAL gpio_speed to LL speed
/// @brief Converts the GPIO speed setting to its low-level value.
consteval std::uint32_t ll_gpio_speed(const gpio_speed speed) noexcept
{
    switch (speed)
    {
    case gpio_speed::low:
        return LL_GPIO_SPEED_FREQ_LOW;
    case gpio_speed::medium:
        return LL_GPIO_SPEED_FREQ_MEDIUM;
    case gpio_speed::high:
        return LL_GPIO_SPEED_FREQ_HIGH;
    case gpio_speed::very_high:
#if defined(LL_GPIO_SPEED_FREQ_VERY_HIGH)
        return LL_GPIO_SPEED_FREQ_VERY_HIGH;
#else
        return LL_GPIO_SPEED_FREQ_HIGH;
#endif
    default:
        return LL_GPIO_SPEED_FREQ_LOW;
    }
}

/// @brief Returns the configured GPIO port index.
template<typename PinConfig>
consteval std::uint8_t gpio_port_index() noexcept
{
    if constexpr (requires { PinConfig::port_index; })
    {
        return PinConfig::port_index;
    }
    else if constexpr (requires { typename PinConfig::binding; })
    {
        using binding = typename PinConfig::binding;
        if constexpr (requires { binding::port_index; })
        {
            return binding::port_index;
        }
        else
        {
            static_assert(dependent_false_v<PinConfig>,
                          "microHAL: STM32 LL GPIO bindings must expose binding::port_index or PinConfig::port_index.");
            return 0U;
        }
    }
    else
    {
        static_assert(dependent_false_v<PinConfig>,
                      "microHAL: STM32 LL GPIO bindings must expose binding::port_index or PinConfig::port_index.");
        return 0U;
    }
}

/// @brief Returns the configured GPIO pin index.
template<typename PinConfig>
consteval std::uint8_t gpio_pin_index() noexcept
{
    if constexpr (requires { PinConfig::pin_index; })
    {
        return PinConfig::pin_index;
    }
    else if constexpr (requires { typename PinConfig::binding; })
    {
        using binding = typename PinConfig::binding;
        if constexpr (requires { binding::pin_index; })
        {
            return binding::pin_index;
        }
        else
        {
            static_assert(dependent_false_v<PinConfig>,
                          "microHAL: STM32 LL GPIO bindings must expose binding::pin_index or PinConfig::pin_index.");
            return 0U;
        }
    }
    else
    {
        static_assert(dependent_false_v<PinConfig>,
                      "microHAL: STM32 LL GPIO bindings must expose binding::pin_index or PinConfig::pin_index.");
        return 0U;
    }
}

/// @brief Returns the GPIO alternate-function selection from the configuration.
template<typename PinConfig>
consteval std::uint8_t gpio_alternate_function() noexcept
{
    if constexpr (requires { typename PinConfig::binding; })
    {
        using binding = typename PinConfig::binding;
        if constexpr (requires { binding::alternate_function; })
        {
            return binding::alternate_function;
        }
    }
    else if constexpr (requires { PinConfig::alternate_function; })
    {
        return PinConfig::alternate_function;
    }

    return gpio_no_alternate;
}

/// @brief Adapts a transmit buffer for a non-const vendor API.
template<typename T>
[[nodiscard]] inline T* hal_tx_buffer(const T* data) noexcept
{
    return const_cast<T*>(data);
}

/// @brief Returns the configured SD clock divider.
template<typename Config>
consteval std::uint32_t sd_clock_divider() noexcept
{
    if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::clock_divider; })
        {
            return binding::clock_divider;
        }
    }

    constexpr std::uint32_t source_clock_hz = 48'000'000U;
    constexpr std::uint32_t divider =
        (Config::clock_hz == 0U) ? source_clock_hz
                                 : microutil::ceil_div(source_clock_hz, static_cast<std::uint32_t>(Config::clock_hz));
    return (divider > 2U) ? (divider - 2U) : 0U;
}

/// @brief Selects the SD hardware-flow-control setting.
template<typename Config>
consteval bool sd_hardware_flow_control() noexcept
{
    if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::hardware_flow_control; })
        {
            return binding::hardware_flow_control;
        }
    }

    return false;
}

#if defined(SDIO)
/// @brief Returns the STM32 SD host instance selected by the configuration.
template<typename Config>
constexpr auto stm32_sd_instance() noexcept -> decltype(SDIO)
{
    if constexpr (requires { Config::base_address; })
    {
        return reinterpret_cast<decltype(SDIO)>(Config::base_address);
    }
    else if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::base_address; })
        {
            return reinterpret_cast<decltype(SDIO)>(binding::base_address);
        }
        else
        {
            static_assert(dependent_false_v<Config>,
                          "microHAL: STM32 LL SD configs must expose binding::base_address or instance_index.");
            return nullptr;
        }
    }
    else if constexpr (requires { Config::instance_index; })
    {
        static_assert(Config::instance_index == 0U,
                      "microHAL: STM32 LL SD currently maps only instance_index 0 to SDIO.");
        return SDIO;
    }
    else
    {
        static_assert(dependent_false_v<Config>,
                      "microHAL: STM32 LL SD configs must expose binding::base_address or instance_index.");
        return nullptr;
    }
}
#elif defined(SDMMC1)
/// @brief Returns the STM32 SD host instance selected by the configuration.
template<typename Config>
constexpr auto stm32_sd_instance() noexcept -> decltype(SDMMC1)
{
    if constexpr (requires { Config::base_address; })
    {
        return reinterpret_cast<decltype(SDMMC1)>(Config::base_address);
    }
    else if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::base_address; })
        {
            return reinterpret_cast<decltype(SDMMC1)>(binding::base_address);
        }
        else
        {
            static_assert(dependent_false_v<Config>,
                          "microHAL: STM32 LL SD configs must expose binding::base_address or instance_index.");
            return nullptr;
        }
    }
    else if constexpr (requires { Config::instance_index; })
    {
        static_assert(Config::instance_index == 0U,
                      "microHAL: STM32 LL SD currently maps only instance_index 0 to SDMMC1.");
        return SDMMC1;
    }
    else
    {
        static_assert(dependent_false_v<Config>,
                      "microHAL: STM32 LL SD configs must expose binding::base_address or instance_index.");
        return nullptr;
    }
}
#endif

/// @brief Selects the STM32 SD bus-width setting.
template<typename Config>
consteval std::uint32_t stm32_sd_bus_width() noexcept
{
#if defined(SDIO_BUS_WIDE_1B)
    constexpr std::uint32_t one_bit   = SDIO_BUS_WIDE_1B;
    constexpr std::uint32_t four_bit  = SDIO_BUS_WIDE_4B;
    constexpr std::uint32_t eight_bit = SDIO_BUS_WIDE_8B;
#elif defined(SDMMC_BUS_WIDE_1B)
    constexpr std::uint32_t one_bit   = SDMMC_BUS_WIDE_1B;
    constexpr std::uint32_t four_bit  = SDMMC_BUS_WIDE_4B;
    constexpr std::uint32_t eight_bit = SDMMC_BUS_WIDE_8B;
#else
    constexpr std::uint32_t one_bit   = 0U;
    constexpr std::uint32_t four_bit  = 0U;
    constexpr std::uint32_t eight_bit = 0U;
#endif

    switch (Config::bus_width)
    {
    case sd_bus_width::one:
        return one_bit;
    case sd_bus_width::four:
        return four_bit;
    case sd_bus_width::eight:
        return eight_bit;
    default:
        return one_bit;
    }
}

#if defined(QUADSPI)
/// @brief Returns the STM32 QSPI instance selected by the configuration.
template<typename Config>
constexpr auto stm32_qspi_instance() noexcept -> decltype(QUADSPI)
{
    if constexpr (requires { Config::base_address; })
    {
        return reinterpret_cast<decltype(QUADSPI)>(Config::base_address);
    }
    else if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::base_address; })
        {
            return reinterpret_cast<decltype(QUADSPI)>(binding::base_address);
        }
        else
        {
            static_assert(dependent_false_v<Config>,
                          "microHAL: STM32 LL QSPI configs must expose binding::base_address or instance_index.");
            return nullptr;
        }
    }
    else if constexpr (requires { Config::instance_index; })
    {
        static_assert(Config::instance_index == 0U,
                      "microHAL: STM32 LL QSPI currently maps only instance_index 0 to QUADSPI.");
        return QUADSPI;
    }
    else
    {
        static_assert(dependent_false_v<Config>,
                      "microHAL: STM32 LL QSPI configs must expose binding::base_address or instance_index.");
        return nullptr;
    }
}
#endif

/// @brief Returns the configured DMA instance index.
template<typename Config>
consteval std::uint8_t dma_instance_index() noexcept
{
    if constexpr (requires { Config::instance_index; })
    {
        return Config::instance_index;
    }
    else if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::instance_index; })
        {
            return binding::instance_index;
        }
        else
        {
            static_assert(
                dependent_false_v<Config>,
                "microHAL: STM32 LL DMA configs must expose binding::instance_index or Config::instance_index.");
            return 0U;
        }
    }
    else
    {
        static_assert(dependent_false_v<Config>,
                      "microHAL: STM32 LL DMA configs must expose binding::instance_index or Config::instance_index.");
        return 0U;
    }
}

/// @brief Returns the configured DMA stream index.
template<typename Config>
consteval std::uint8_t dma_stream_index() noexcept
{
    if constexpr (requires { Config::stream; })
    {
        return Config::stream;
    }
    else if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::stream; })
        {
            return binding::stream;
        }
        else
        {
            static_assert(dependent_false_v<Config>,
                          "microHAL: STM32 LL DMA configs must expose binding::stream or Config::stream.");
            return 0U;
        }
    }
    else
    {
        static_assert(dependent_false_v<Config>,
                      "microHAL: STM32 LL DMA configs must expose binding::stream or Config::stream.");
        return 0U;
    }
}

/// @brief Returns the DMA channel index selected by the configuration.
template<typename Config>
consteval std::uint8_t dma_channel_index() noexcept
{
    if constexpr (requires { Config::channel; })
    {
        return Config::channel;
    }
    else if constexpr (requires { typename Config::binding; })
    {
        using binding = typename Config::binding;
        if constexpr (requires { binding::channel; })
        {
            return binding::channel;
        }
        else
        {
            static_assert(dependent_false_v<Config>,
                          "microHAL: STM32 LL DMA configs must expose binding::channel or Config::channel.");
            return 0U;
        }
    }
    else
    {
        static_assert(dependent_false_v<Config>,
                      "microHAL: STM32 LL DMA configs must expose binding::channel or Config::channel.");
        return 0U;
    }
}

/// @brief Returns the DMA controller selected by the configuration.
template<typename Config>
consteval DMA_TypeDef* dma_controller() noexcept
{
#if defined(DMA2)
    constexpr std::array<DMA_TypeDef*, 2U> controllers{DMA1, DMA2};
    static_assert((dma_instance_index<Config>() >= 1U) && (dma_instance_index<Config>() <= controllers.size()),
                  "microHAL: STM32 LL DMA instance_index must select DMA1 or DMA2.");
    return controllers[dma_instance_index<Config>() - 1U];
#elif defined(DMA1)
    static_assert(dma_instance_index<Config>() == 1U,
                  "microHAL: STM32 LL backend exposes DMA1 only on this MCU family.");
    return DMA1;
#else
    return nullptr;
#endif
}

/// @brief Resolves the low-level DMA target.
template<typename Config>
consteval std::uint32_t dma_ll_target() noexcept
{
#if defined(DMA1_Stream0)
    static_assert(dma_stream_index<Config>() < 8U, "microHAL: STM32 LL DMA stream index must be in the range [0, 7].");
    switch (dma_stream_index<Config>())
    {
    case 0U:
        return LL_DMA_STREAM_0;
    case 1U:
        return LL_DMA_STREAM_1;
    case 2U:
        return LL_DMA_STREAM_2;
    case 3U:
        return LL_DMA_STREAM_3;
    case 4U:
        return LL_DMA_STREAM_4;
    case 5U:
        return LL_DMA_STREAM_5;
    case 6U:
        return LL_DMA_STREAM_6;
    case 7U:
        return LL_DMA_STREAM_7;
    default:
        break;
    }
#elif defined(DMA1_Channel1)
    static_assert(dma_stream_index<Config>() < 8U,
                  "microHAL: STM32 LL DMA channel-backed stream index must be in the range [0, 7].");
    switch (dma_stream_index<Config>())
    {
    case 0U:
        return LL_DMA_CHANNEL_1;
#if defined(LL_DMA_CHANNEL_2)
    case 1U:
        return LL_DMA_CHANNEL_2;
#endif
#if defined(LL_DMA_CHANNEL_3)
    case 2U:
        return LL_DMA_CHANNEL_3;
#endif
#if defined(LL_DMA_CHANNEL_4)
    case 3U:
        return LL_DMA_CHANNEL_4;
#endif
#if defined(LL_DMA_CHANNEL_5)
    case 4U:
        return LL_DMA_CHANNEL_5;
#endif
#if defined(LL_DMA_CHANNEL_6)
    case 5U:
        return LL_DMA_CHANNEL_6;
#endif
#if defined(LL_DMA_CHANNEL_7)
    case 6U:
        return LL_DMA_CHANNEL_7;
#endif
#if defined(LL_DMA_CHANNEL_8)
    case 7U:
        return LL_DMA_CHANNEL_8;
#endif
    default:
        break;
    }
#elif defined(DMA1_Channel0)
    static_assert(dma_stream_index<Config>() < 16U,
                  "microHAL: STM32 LL DMA channel-backed stream index must be in the range [0, 15].");
    switch (dma_stream_index<Config>())
    {
    case 0U:
        return LL_DMA_CHANNEL_0;
#if defined(LL_DMA_CHANNEL_1)
    case 1U:
        return LL_DMA_CHANNEL_1;
#endif
#if defined(LL_DMA_CHANNEL_2)
    case 2U:
        return LL_DMA_CHANNEL_2;
#endif
#if defined(LL_DMA_CHANNEL_3)
    case 3U:
        return LL_DMA_CHANNEL_3;
#endif
#if defined(LL_DMA_CHANNEL_4)
    case 4U:
        return LL_DMA_CHANNEL_4;
#endif
#if defined(LL_DMA_CHANNEL_5)
    case 5U:
        return LL_DMA_CHANNEL_5;
#endif
#if defined(LL_DMA_CHANNEL_6)
    case 6U:
        return LL_DMA_CHANNEL_6;
#endif
#if defined(LL_DMA_CHANNEL_7)
    case 7U:
        return LL_DMA_CHANNEL_7;
#endif
#if defined(LL_DMA_CHANNEL_8)
    case 8U:
        return LL_DMA_CHANNEL_8;
#endif
#if defined(LL_DMA_CHANNEL_9)
    case 9U:
        return LL_DMA_CHANNEL_9;
#endif
#if defined(LL_DMA_CHANNEL_10)
    case 10U:
        return LL_DMA_CHANNEL_10;
#endif
#if defined(LL_DMA_CHANNEL_11)
    case 11U:
        return LL_DMA_CHANNEL_11;
#endif
#if defined(LL_DMA_CHANNEL_12)
    case 12U:
        return LL_DMA_CHANNEL_12;
#endif
#if defined(LL_DMA_CHANNEL_13)
    case 13U:
        return LL_DMA_CHANNEL_13;
#endif
#if defined(LL_DMA_CHANNEL_14)
    case 14U:
        return LL_DMA_CHANNEL_14;
#endif
#if defined(LL_DMA_CHANNEL_15)
    case 15U:
        return LL_DMA_CHANNEL_15;
#endif
    default:
        break;
    }
#endif

    return 0U;
}

#if MICROHAL_STM32_LL_DMA_RUNTIME
/// @brief Selects the low-level DMA direction.
template<typename Config>
consteval std::uint32_t dma_ll_direction() noexcept
{
    switch (static_cast<std::uint8_t>(Config::direction))
    {
    case 0U:
        return LL_DMA_DIRECTION_PERIPH_TO_MEMORY;
    case 1U:
        return LL_DMA_DIRECTION_MEMORY_TO_PERIPH;
    case 2U:
        return LL_DMA_DIRECTION_MEMORY_TO_MEMORY;
    default:
        return LL_DMA_DIRECTION_MEMORY_TO_MEMORY;
    }
}

/// @brief Selects the low-level DMA priority.
template<typename Config>
consteval std::uint32_t dma_ll_priority() noexcept
{
    switch (static_cast<std::uint8_t>(Config::priority))
    {
    case 0U:
        return LL_DMA_PRIORITY_LOW;
    case 1U:
        return LL_DMA_PRIORITY_MEDIUM;
    case 2U:
        return LL_DMA_PRIORITY_HIGH;
    case 3U:
        return LL_DMA_PRIORITY_VERYHIGH;
    default:
        return LL_DMA_PRIORITY_MEDIUM;
    }
}

/// @brief Selects the low-level DMA request.
template<typename Config>
consteval std::uint32_t dma_ll_request() noexcept
{
#if defined(DMA1_Stream0) && defined(LL_DMA_CHANNEL_0)
    static_assert(dma_channel_index<Config>() < 8U,
                  "microHAL: STM32 LL DMA channel index must be in the range [0, 7].");
    switch (dma_channel_index<Config>())
    {
    case 0U:
        return LL_DMA_CHANNEL_0;
    case 1U:
        return LL_DMA_CHANNEL_1;
    case 2U:
        return LL_DMA_CHANNEL_2;
    case 3U:
        return LL_DMA_CHANNEL_3;
    case 4U:
        return LL_DMA_CHANNEL_4;
    case 5U:
        return LL_DMA_CHANNEL_5;
    case 6U:
        return LL_DMA_CHANNEL_6;
    case 7U:
        return LL_DMA_CHANNEL_7;
    default:
        break;
    }

    return LL_DMA_CHANNEL_0;
#elif defined(LL_DMA_REQUEST_0)
    return static_cast<std::uint32_t>(LL_DMA_REQUEST_0 + dma_channel_index<Config>());
#else
    return dma_channel_index<Config>();
#endif
}

/// @brief Selects the DMA source increment mode.
template<typename Config>
consteval std::uint32_t dma_source_increment_mode() noexcept
{
    if constexpr (static_cast<std::uint8_t>(Config::direction) == 0U)
    {
        return LL_DMA_PERIPH_NOINCREMENT;
    }

    return LL_DMA_PERIPH_INCREMENT;
}

/// @brief Selects the DMA destination increment mode.
template<typename Config>
consteval std::uint32_t dma_destination_increment_mode() noexcept
{
    if constexpr (static_cast<std::uint8_t>(Config::direction) == 1U)
    {
        return LL_DMA_MEMORY_NOINCREMENT;
    }

    return LL_DMA_MEMORY_INCREMENT;
}
#endif

/// @brief Builds the low-level DMA initialization settings for a transfer.
template<typename Config>
static auto dma_init(std::uint32_t src_addr, std::uint32_t dst_addr,
                     std::uint32_t length) noexcept -> LL_DMA_InitTypeDef
{
#if MICROHAL_STM32_LL_DMA_RUNTIME == 0
    (void)src_addr;
    (void)dst_addr;
    (void)length;
    return {};
#else
    LL_DMA_InitTypeDef init{};
    init.PeriphOrM2MSrcAddress  = src_addr;
    init.MemoryOrM2MDstAddress  = dst_addr;
    init.Direction              = dma_ll_direction<Config>();
    init.Mode                   = Config::circular_mode ? LL_DMA_MODE_CIRCULAR : LL_DMA_MODE_NORMAL;
    init.PeriphOrM2MSrcIncMode  = dma_source_increment_mode<Config>();
    init.MemoryOrM2MDstIncMode  = dma_destination_increment_mode<Config>();
    init.PeriphOrM2MSrcDataSize = LL_DMA_PDATAALIGN_BYTE;
    init.MemoryOrM2MDstDataSize = LL_DMA_MDATAALIGN_BYTE;
    init.NbData                 = length;
    init.Priority               = dma_ll_priority<Config>();

#if defined(STM32F2) || defined(STM32F4) || defined(STM32F7)
    init.Channel  = dma_ll_request<Config>();
    init.FIFOMode = LL_DMA_FIFOMODE_DISABLE;
#if defined(LL_DMA_MBURST_SINGLE)
    init.MemBurst = LL_DMA_MBURST_SINGLE;
#endif
#if defined(LL_DMA_PBURST_SINGLE)
    init.PeriphBurst = LL_DMA_PBURST_SINGLE;
#endif
#elif defined(STM32H7)
    init.PeriphRequest = dma_ll_request<Config>();
    init.FIFOMode      = LL_DMA_FIFOMODE_DISABLE;
#if defined(LL_DMA_MBURST_SINGLE)
    init.MemBurst = LL_DMA_MBURST_SINGLE;
#endif
#if defined(LL_DMA_PBURST_SINGLE)
    init.PeriphBurst = LL_DMA_PBURST_SINGLE;
#endif
#elif defined(STM32U5)
    init.Request = dma_ll_request<Config>();
#elif defined(STM32C0) || defined(STM32F0) || defined(STM32G0) || defined(STM32G4) || defined(STM32L0) || \
    defined(STM32L4) || defined(STM32L5) || defined(STM32U0) || defined(STM32WB)
    []<typename Init>(Init& value)
    {
        if constexpr (requires { value.PeriphRequest; })
            value.PeriphRequest = dma_ll_request<Config>();
    }(init);
#endif

    return init;
#endif
}

/// @brief Enables the selected DMA channel or stream.
template<typename Config>
static void dma_enable() noexcept
{
#if defined(DMA1_Stream0)
    LL_DMA_EnableStream(dma_controller<Config>(), dma_ll_target<Config>());
#elif defined(DMA1_Channel1) || defined(DMA1_Channel0)
    LL_DMA_EnableChannel(dma_controller<Config>(), dma_ll_target<Config>());
#endif
}

/// @brief Disables the selected DMA channel or stream.
template<typename Config>
static void dma_disable() noexcept
{
#if defined(DMA1_Stream0)
    LL_DMA_DisableStream(dma_controller<Config>(), dma_ll_target<Config>());
#elif defined(DMA1_Channel1) || defined(DMA1_Channel0)
    LL_DMA_DisableChannel(dma_controller<Config>(), dma_ll_target<Config>());
#endif
}
#endif

struct gpio_api final
{
    /// @brief Configures the selected backend resource.
    template<typename PinConfig>
    static void configure() noexcept
    {
#if defined(GPIOA)
        LL_GPIO_InitTypeDef init{};
        init.Pin  = (1U << gpio_pin_index<PinConfig>());
        init.Mode = ll_gpio_mode(PinConfig::mode);
#if defined(STM32F1)
        if constexpr (PinConfig::mode == gpio_mode::input && PinConfig::pull == gpio_pull::none)
            init.Mode = LL_GPIO_MODE_FLOATING;
#endif
        init.Pull       = ll_gpio_pull(PinConfig::pull);
        init.Speed      = ll_gpio_speed(PinConfig::speed);
        init.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
        if constexpr (PinConfig::mode == gpio_mode::alternate)
        {
#if !defined(STM32F1)
            init.Alternate = gpio_alternate_function<PinConfig>();
#endif
        }
        LL_GPIO_Init(gpio_port<gpio_port_index<PinConfig>()>(), &init);
#endif
    }

    /// @brief Writes data using the configured backend.
    template<typename PinConfig>
    static void write(const bool level) noexcept
    {
#if defined(GPIOA)
        if (level) [[likely]]
        {
            LL_GPIO_SetOutputPin(gpio_port<gpio_port_index<PinConfig>()>(), (1U << gpio_pin_index<PinConfig>()));
        }
        else [[unlikely]]
        {
            LL_GPIO_ResetOutputPin(gpio_port<gpio_port_index<PinConfig>()>(), (1U << gpio_pin_index<PinConfig>()));
        }
#else
        (void)level;
#endif
    }

    /// @copybrief microhal::gpio::pin::read
    template<typename PinConfig>
    static bool read() noexcept
    {
#if defined(GPIOA)
        return LL_GPIO_IsInputPinSet(gpio_port<gpio_port_index<PinConfig>()>(), (1U << gpio_pin_index<PinConfig>())) !=
               0U;
#else
        return false;
#endif
    }

    /// @copybrief microhal::gpio::pin::toggle
    template<typename PinConfig>
    static status toggle() noexcept
    {
#if defined(GPIOA)
        LL_GPIO_TogglePin(gpio_port<gpio_port_index<PinConfig>()>(), (1U << gpio_pin_index<PinConfig>()));
        return status::ok;
#else
        (void)sizeof(PinConfig);
        return status::unsupported;
#endif
    }

    /// @brief Enables the pin interrupt through the STM32 HAL GPIO driver.
    /// @return @ref status::unsupported unless the STM32 HAL backend is enabled; otherwise @ref status::ok.
    /// @note The pin configuration must select an interrupt trigger and provide `binding::enable_interrupt<Handler>()`.
    template<typename PinConfig, auto Handler>
    static status enable_interrupt() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return microhal::detail::as_status(
            [] { return backends::stm32::hal::gpio_api::template enable_interrupt<PinConfig, Handler>(); });
#else
        (void)sizeof(PinConfig);
        (void)Handler;
        return status::unsupported;
#endif
    }

    /// @brief Disables the pin interrupt through the STM32 HAL GPIO driver.
    /// @return @ref status::unsupported unless the STM32 HAL backend is enabled; otherwise the HAL backend status.
    template<typename PinConfig>
    static status disable_interrupt() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::gpio_api::template disable_interrupt<PinConfig>();
#else
        (void)sizeof(PinConfig);
        return status::unsupported;
#endif
    }
};

struct i2c_api final
{
    /// @copybrief microhal::i2c::master::initialize
    template<typename Config>
    static status initialize() noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::i2c>::template initialize<Config>();
    }

    /// @copybrief microhal::i2c::master::write_blocking
    template<typename Config>
    static status write_blocking(const std::uint8_t addr, const std::uint8_t* data, const std::size_t length) noexcept
    {
        return write_blocking<Config>(std::span<const std::uint8_t>{data, length}, addr);
    }

    /// @copybrief microhal::i2c::master::write_blocking
    template<typename Config>
    static status write_blocking(const std::span<const std::uint8_t> payload, const std::uint16_t address) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::i2c>::template write<Config, nullptr>(payload, address);
    }

    /// @copybrief microhal::i2c::master::read_blocking
    template<typename Config>
    static status read_blocking(const std::span<std::uint8_t> payload, const std::uint16_t address) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::i2c>::template read<Config, nullptr>(payload, address);
    }

    /// @copybrief microhal::i2c::master::probe
    template<typename Config>
    static status probe(const std::uint16_t address) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::i2c>::template probe<Config>(address);
    }

    /// @brief Writes data and then reads data using the blocking transfer path.
    template<typename Config>
    static status write_read_blocking(const std::span<const std::uint8_t> tx_payload,
                                      const std::span<std::uint8_t> rx_payload, const std::uint16_t address) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::i2c>::template write_read<Config, nullptr>(
            tx_payload, rx_payload, address);
    }

    /// @brief Starts an asynchronous write followed by a read.
    template<typename Config, auto Handler>
    static status write_read_async(const std::span<const std::uint8_t> tx_payload,
                                   const std::span<std::uint8_t> rx_payload, const std::uint16_t address) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::i2c>::template write_read<Config, Handler>(
            tx_payload, rx_payload, address);
    }

    /// @brief Starts the transfer for the I2C peripheral.
    template<typename Config, auto Handler>
    static status start_transfer(const std::span<std::uint8_t> payload, const std::uint16_t address) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::i2c>::template write<Config, Handler>(payload, address);
    }
};

struct spi_api final
{
    /// @copybrief microhal::spi::master::initialize
    template<typename Config>
    static status initialize() noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::spi>::template initialize<Config>();
    }

    /// @brief Transfers data using the configured peripheral.
    template<typename Config>
    static status transfer(const std::uint8_t* tx_data, std::uint8_t* rx_data, const std::size_t length) noexcept
    {
        return transfer<Config>(std::span<const std::uint8_t>{tx_data, length},
                                std::span<std::uint8_t>{rx_data, length});
    }

    /// @brief Transfers data using the configured peripheral.
    template<typename Config>
    static status transfer(const std::span<const std::uint8_t> tx_payload,
                           const std::span<std::uint8_t>       rx_payload) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::spi>::template transfer<Config, nullptr>(tx_payload,
                                                                                                       rx_payload);
    }

    /// @copybrief microhal::spi::master::write_blocking
    template<typename Config>
    static status write_blocking(const std::span<const std::uint8_t> payload) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::spi>::template write<Config, nullptr>(payload);
    }

    /// @copybrief microhal::spi::master::read_blocking
    template<typename Config>
    static status read_blocking(const std::span<std::uint8_t> payload) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::spi>::template read<Config, nullptr>(payload);
    }

    /// @brief Starts an asynchronous transfer using the configured peripheral.
    template<typename Config, auto Handler>
    static status transfer_async(const std::span<const std::uint8_t> tx_payload,
                                 const std::span<std::uint8_t>       rx_payload) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::spi>::template transfer<Config, Handler>(tx_payload,
                                                                                                       rx_payload);
    }
};

struct qspi_api final
{
#if MICROHAL_STM32_LL_HAS_QSPI
    /// @brief Returns the backend handle for the selected configuration.
    template<typename Config>
    static auto& handle() noexcept
    {
        static QSPI_HandleTypeDef handle_storage{};
        return handle_storage;
    }
#endif

    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static status initialize() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return microhal::detail::as_status([]
                                           { return backends::stm32::hal::qspi_api::template initialize<Config>(); });
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::qspi::controller::command_write
    template<typename Config>
    static status command_write(const qspi_command& request, const std::span<const std::uint8_t> payload) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::qspi_api::template command_write<Config>(request, payload);
#else
        (void)request;
        (void)payload;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::qspi::controller::command_read
    template<typename Config>
    static status command_read(const qspi_command& request, const std::span<std::uint8_t> payload) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::qspi_api::template command_read<Config>(request, payload);
#else
        (void)request;
        (void)payload;
        return status::unsupported;
#endif
    }

    /// @brief Enters the configured QSPI memory-mapped mode.
    template<typename Config>
    static status enter_memory_mapped(const qspi_command& request) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::qspi_api::template enter_memory_mapped<Config>(request);
#else
        (void)request;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::qspi::controller::exit_memory_mapped
    template<typename Config>
    static status exit_memory_mapped() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::qspi_api::template exit_memory_mapped<Config>();
#else
        return status::unsupported;
#endif
    }
};

struct uart_api final
{
    /// @copybrief microhal::uart::port::initialize
    template<typename Config>
    static status initialize() noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::uart>::template initialize<Config>();
    }

    /// @copybrief microhal::uart::port::write_blocking
    template<typename Config>
    static status write_blocking(std::span<const std::uint8_t> payload) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::uart>::template write<Config, nullptr>(payload);
    }

    /// @copybrief microhal::uart::port::read_blocking
    template<typename Config>
    static status read_blocking(std::span<std::uint8_t> payload) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::uart>::template read<Config, nullptr>(payload);
    }

    /// @brief Starts an asynchronous receive operation.
    template<typename Config, auto Handler>
    static status start_async_rx(std::span<std::uint8_t> payload) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::uart>::template read<Config, Handler>(payload);
    }

    /// @brief Starts an asynchronous transmit operation.
    template<typename Config, auto Handler>
    static status start_async_tx(std::span<const std::uint8_t> payload) noexcept
    {
        return serial_mode_api<stm32_ll_tag, peripheral_kind::uart>::template write<Config, Handler>(payload);
    }

    /// @brief Reports @ref status::unsupported because this backend does not implement autobaud.
    template<typename UartConfig, typename AutobaudConfig>
    static status arm_autobaud() noexcept
    {
        (void)sizeof(UartConfig);
        (void)sizeof(AutobaudConfig);
        return status::unsupported;
    }

    /// @brief Reports @ref status::unsupported because this backend does not implement autobaud.
    template<typename UartConfig>
    static status apply_autobaud(const std::uint32_t baud_rate) noexcept
    {
        (void)sizeof(UartConfig);
        (void)baud_rate;
        return status::unsupported;
    }
};

struct rtc_api final
{
    /// @copybrief microhal::rtc::controller::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(RTC)
        LL_RTC_InitTypeDef init{};
#if defined(STM32F1)
        init.AsynchPrescaler = 32767U;
        init.OutPutSource    = LL_RTC_CALIB_OUTPUT_NONE;
#else
        init.HourFormat      = LL_RTC_HOURFORMAT_24HOUR;
        init.AsynchPrescaler = 127U;
        init.SynchPrescaler  = 255U;
#endif

        if (LL_RTC_Init(RTC, &init) == SUCCESS) [[likely]]
        {
            return true;
        }
        return false;
#else
        return false;
#endif
    }

    /// @brief Sets the time for the RTC.
    template<typename Config>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static bool set_time(const std::uint8_t hours, const std::uint8_t minutes, const std::uint8_t seconds) noexcept
    {
#if defined(RTC)
        LL_RTC_TimeTypeDef time{};
        time.Hours   = hours;
        time.Minutes = minutes;
        time.Seconds = seconds;
#if !defined(STM32F1)
        time.TimeFormat = LL_RTC_TIME_FORMAT_AM_OR_24;
#endif

        if (LL_RTC_TIME_Init(RTC, LL_RTC_FORMAT_BIN, &time) == SUCCESS) [[likely]]
        {
            return true;
        }
        return false;
#else
        (void)hours;
        (void)minutes;
        (void)seconds;
        return false;
#endif
    }

    /// @brief Returns the time for the RTC.
    template<typename Config>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static bool get_time(std::uint8_t& hours, std::uint8_t& minutes, std::uint8_t& seconds) noexcept
    {
#if defined(RTC)
#if defined(STM32F1)
        const auto counter = LL_RTC_TIME_Get(RTC);
        hours              = static_cast<std::uint8_t>((counter / 3600U) % 24U);
        minutes            = static_cast<std::uint8_t>((counter / 60U) % 60U);
        seconds            = static_cast<std::uint8_t>(counter % 60U);
#else
        hours   = LL_RTC_TIME_GetHour(RTC);
        minutes = LL_RTC_TIME_GetMinute(RTC);
        seconds = LL_RTC_TIME_GetSecond(RTC);
#endif
        return true;
#else
        (void)hours;
        (void)minutes;
        (void)seconds;
        return false;
#endif
    }

    /// @brief Reports @ref status::unsupported because this backend does not implement RTC alarms.
    template<typename Config, auto Handler, typename AlarmType>
    static status enable_alarm(const AlarmType& alarm_time) noexcept
    {
        (void)sizeof(Config);
        (void)Handler;
        (void)alarm_time;
        return status::unsupported;
    }
};

struct flash_api final
{
    /// @copybrief microhal::flash::controller::erase_region
    template<typename Config>
    static result<flash_erase_region> erase_region(const std::uint32_t address) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::flash_api::template erase_region<Config>(address);
#else
        (void)address;
        return status::unsupported;
#endif
    }

    /// @brief Erases the requested storage range through the STM32 HAL flash driver.
    /// @return @ref status::unsupported unless the STM32 HAL backend is enabled; otherwise the HAL result.
    template<typename Config>
    static status erase(const std::uint32_t address, const std::uint32_t bytes) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return microhal::detail::as_status(
            [&] { return backends::stm32::hal::flash_api::template erase<Config>(address, bytes); });
#else
        (void)address;
        (void)bytes;
        return status::unsupported;
#endif
    }

    /// @brief Programs the supplied data through the STM32 HAL flash driver.
    /// @return @ref status::unsupported unless the STM32 HAL backend is enabled; otherwise the HAL result.
    template<typename Config>
    static status program(const std::uint32_t address, const std::span<const std::uint8_t> data) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return microhal::detail::as_status(
            [&] { return backends::stm32::hal::flash_api::template program<Config>(address, data); });
#else
        (void)address;
        (void)data;
        return status::unsupported;
#endif
    }

    /// @brief Reads memory-mapped flash through the STM32 HAL flash driver.
    /// @return @ref status::unsupported unless the STM32 HAL backend is enabled; otherwise the HAL result.
    template<typename Config>
    static status read(const std::uint32_t address, const std::span<std::uint8_t> data) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return microhal::detail::as_status(
            [&] { return backends::stm32::hal::flash_api::template read<Config>(address, data); });
#else
        (void)sizeof(Config);
        (void)address;
        (void)data;
        return status::unsupported;
#endif
    }
};

struct timer_api final
{
#if MICROHAL_STM32_LL_HAS_TIM
    template<typename Config>
    static consteval std::uint32_t counter_mode() noexcept
    {
        static_assert(Config::clock_source == timer_clock_source::internal,
                      "microHAL: STM32 timer external and core-cycle clock sources are not implemented.");
        if constexpr (Config::counter_mode == timer_counter_mode::up)
        {
            return LL_TIM_COUNTERMODE_UP;
        }
        else if constexpr (Config::counter_mode == timer_counter_mode::down)
        {
            return LL_TIM_COUNTERMODE_DOWN;
        }
        else
        {
#if defined(LL_TIM_COUNTERMODE_CENTER_UP_DOWN)
            return LL_TIM_COUNTERMODE_CENTER_UP_DOWN;
#else
            static_assert(dependent_false_v<Config>,
                          "microHAL: center-aligned counting is unavailable for this STM32 family.");
            return LL_TIM_COUNTERMODE_UP;
#endif
        }
    }
#endif

    /// @brief Initializes the configured backend resource.
    template<typename Config>
    static bool initialize() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        LL_TIM_InitTypeDef init{};
        init.Prescaler     = Config::prescaler;
        init.CounterMode   = counter_mode<Config>();
        init.Autoreload    = Config::period - 1U;
        init.ClockDivision = LL_TIM_CLOCKDIVISION_DIV1;

        auto* instance = peripheral_instance<TIM_TypeDef, Config>();
        if (LL_TIM_Init(instance, &init) == SUCCESS) [[likely]]
        {
            LL_TIM_EnableCounter(instance);
            return true;
        }
        return false;
#else
        return false;
#endif
    }

    /// @copybrief microhal::timers::timer::start
    template<typename Config>
    static status start() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        LL_TIM_EnableCounter(peripheral_instance<TIM_TypeDef, Config>());
        return status::ok;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::stop
    template<typename Config>
    static status stop() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        LL_TIM_DisableCounter(peripheral_instance<TIM_TypeDef, Config>());
        return status::ok;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::set_period
    template<typename Config>
    static status set_period(const std::uint32_t period) noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        if (period == 0U)
        {
            return status::invalid_argument;
        }
        [[maybe_unused]] timer_cc::irq_guard guard{};
        timer_cc::cancel_compares<peripheral_base_address<Config>()>(peripheral_instance<TIM_TypeDef, Config>());
        LL_TIM_SetAutoReload(peripheral_instance<TIM_TypeDef, Config>(), period - 1U);
        return status::ok;
#else
        (void)period;
        return status::unsupported;
#endif
    }

    /// @brief Returns the counter for the timer.
    template<typename Config>
    static std::uint32_t get_counter() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        TIM_TypeDef* instance = peripheral_instance<TIM_TypeDef, Config>();
        return LL_TIM_GetCounter(instance);
#else
        return 0U;
#endif
    }

    /// @copybrief microhal::timers::timer::counter
    template<typename Config>
    static std::uint32_t counter() noexcept
    {
        return get_counter<Config>();
    }

    /// @copybrief microhal::timers::timer::read_counter
    template<typename Config>
    static result<std::uint32_t> read_counter() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        return get_counter<Config>();
#else
        (void)sizeof(Config);
        return status::unsupported;
#endif
    }

    /// @brief Resets the counter for the timer.
    template<typename Config>
    static status reset_counter() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        LL_TIM_SetCounter(peripheral_instance<TIM_TypeDef, Config>(), 0U);
        return status::ok;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::period
    template<typename Config>
    static result<std::uint32_t> period() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        return LL_TIM_GetAutoReload(peripheral_instance<TIM_TypeDef, Config>()) + 1U;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::capture_value
    /// @return The ticks latched by the most recent capture event (zero before the first) while the channel is enabled
    ///         through enable_capture_compare(); otherwise the raw CCRx value.
    template<typename Config, typename ChannelConfig>
    static result<std::uint32_t> capture_value() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        if (std::uint32_t latched{}; timer_cc::latched_capture<Config, ChannelConfig::channel_index>(latched))
        {
            return latched;
        }
        auto* instance = peripheral_instance<TIM_TypeDef, Config>();
        if constexpr (ChannelConfig::channel_index == 1U)
        {
            return LL_TIM_IC_GetCaptureCH1(instance);
        }
        else if constexpr (ChannelConfig::channel_index == 2U)
        {
            return LL_TIM_IC_GetCaptureCH2(instance);
        }
        else if constexpr (ChannelConfig::channel_index == 3U)
        {
            return LL_TIM_IC_GetCaptureCH3(instance);
        }
        else if constexpr (ChannelConfig::channel_index == 4U)
        {
            return LL_TIM_IC_GetCaptureCH4(instance);
        }
        else
        {
            return status::invalid_argument;
        }
#else
        (void)sizeof(Config);
        (void)sizeof(ChannelConfig);
        return status::unsupported;
#endif
    }

    /// @brief Enables input capture or one-shot compare on TIMx channel `ChannelConfig::channel_index`.
    /// @return See @ref timer_cc::enable.
    /// @note Capture uses TIx directly, rising edge unless the channel declares `capture_edge`; the board routes the
    ///       pin. Compare uses frozen output mode, drives no pin and requires up-counting. Enable the TIMx IRQ in the
    ///       NVIC and call handle_interrupt() from its vector.
    template<typename Config, typename ChannelConfig, auto Handler>
    static status enable_capture_compare() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        return timer_cc::enable<peripheral_base_address<Config>(), Config, ChannelConfig, Handler>(
            peripheral_instance<TIM_TypeDef, Config>());
#else
        (void)sizeof(Config);
        (void)sizeof(ChannelConfig);
        (void)Handler;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::set_compare
    template<typename Config, typename ChannelConfig>
    static status set_compare(const std::uint32_t ticks) noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        return timer_cc::set_compare<Config, ChannelConfig>(peripheral_instance<TIM_TypeDef, Config>(), ticks);
#else
        (void)sizeof(Config);
        (void)sizeof(ChannelConfig);
        (void)ticks;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::disable_capture_compare
    template<typename Config, typename ChannelConfig>
    static status disable_capture_compare() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        return timer_cc::disable<peripheral_base_address<Config>(), Config, ChannelConfig>(
            peripheral_instance<TIM_TypeDef, Config>());
#else
        (void)sizeof(Config);
        (void)sizeof(ChannelConfig);
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::timers::timer::handle_interrupt
    /// @note Only channels enabled through enable_capture_compare() are serviced; other TIMx flags are left alone.
    template<typename Config>
    static status handle_interrupt() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
        return timer_cc::handle_interrupt<Config>(peripheral_instance<TIM_TypeDef, Config>());
#else
        (void)sizeof(Config);
        return status::unsupported;
#endif
    }
};

#include "microhal/backends/stm32/adc_api.inc"

struct dac_api final
{
    /// @copybrief microhal::dac::converter::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if MICROHAL_STM32_LL_HAS_DAC
        LL_DAC_InitTypeDef init{};
        init.TriggerSource      = LL_DAC_TRIG_SOFTWARE;
        init.WaveAutoGeneration = LL_DAC_WAVE_AUTO_GENERATION_NONE;
        init.OutputBuffer       = LL_DAC_OUTPUT_BUFFER_ENABLE;

        if (LL_DAC_Init(DAC1, LL_DAC_CHANNEL_1, &init) == SUCCESS) [[likely]]
        {
            LL_DAC_Enable(DAC1, LL_DAC_CHANNEL_1);
            return true;
        }
        return false;
#else
        return false;
#endif
    }

    /// @brief Writes data using the configured backend.
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    template<typename Config>
    static void write(const std::uint16_t value, const std::uint8_t channel) noexcept
    {
#if MICROHAL_STM32_LL_HAS_DAC
#if defined(LL_DAC_CHANNEL_2)
        const std::uint32_t ch = (channel == 1U) ? LL_DAC_CHANNEL_1 : LL_DAC_CHANNEL_2;
#else
        if (channel != 1U)
            return;
        const std::uint32_t ch = LL_DAC_CHANNEL_1;
#endif
        LL_DAC_ConvertData12RightAligned(DAC1, ch, value);
        LL_DAC_TrigSWConversion(DAC1, ch);
#else
        (void)value;
        (void)channel;
#endif
    }

    /// @copybrief microhal::dac::converter::write_dual
    template<typename Config>
    static void write_dual(const std::uint16_t value1, const std::uint16_t value2) noexcept
    {
#if MICROHAL_STM32_LL_HAS_DAC && defined(LL_DAC_CHANNEL_2)
        LL_DAC_ConvertDualData12RightAligned(DAC1, value1, value2);
        LL_DAC_TrigSWConversion(DAC1, LL_DAC_CHANNEL_1);
#else
        (void)value1;
        (void)value2;
#endif
    }

    /// @brief Starts the configured DMA transfer.
    template<typename Config, auto Handler>
    static bool start_dma(const std::span<const std::uint16_t> data, const std::uint8_t channel) noexcept
    {
#if MICROHAL_STM32_LL_HAS_DAC
#if defined(LL_DAC_CHANNEL_2)
        const std::uint32_t ch = (channel == 1U) ? LL_DAC_CHANNEL_1 : LL_DAC_CHANNEL_2;
#else
        if (channel != 1U)
            return false;
        const std::uint32_t ch = LL_DAC_CHANNEL_1;
#endif
        LL_DAC_EnableDMAReq(DAC1, ch);
        return true;
#else
        (void)data;
        (void)channel;
        (void)Handler;
        return false;
#endif
    }

    /// @copybrief microhal::dac::converter::write_blocking
    template<typename Config>
    static bool write_blocking(const std::uint16_t value) noexcept
    {
        write<Config>(value, Config::channel);
        return true;
    }

    /// @copybrief microhal::dac::converter::start_dma_waveform
    template<typename Config, auto Handler>
    static bool start_dma_waveform(const std::span<const std::uint16_t> samples) noexcept
    {
        return start_dma<Config, Handler>(samples, Config::channel);
    }
};

struct can_api final
{
    /// @copybrief microhal::can::bus::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::can_api::template initialize<Config>();
#else
        return false;
#endif
    }

    /// @copybrief microhal::can::bus::configure_timing
    template<typename Config>
    static status configure_timing(const microhal::can_bit_timing& timing) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::can_api::template configure_timing<Config>(timing);
#else
        (void)timing;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::can::bus::transmit
    template<typename Config>
    static bool transmit(const microhal::can::message& msg) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::can_api::template transmit<Config>(msg);
#else
        (void)msg;
        return false;
#endif
    }

    /// @copybrief microhal::can::bus::receive
    template<typename Config>
    static bool receive(microhal::can::message& msg) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::can_api::template receive<Config>(msg);
#else
        (void)msg;
        return false;
#endif
    }

    /// @copybrief microhal::can::bus::transmit
    template<typename Config>
    static bool transmit(const std::uint8_t* data, std::size_t length) noexcept
    {
        microhal::can::message msg{};
        msg.dlc = static_cast<std::uint8_t>((length > sizeof(msg.data)) ? sizeof(msg.data) : length);
        std::ranges::copy(std::span{data, msg.dlc}, std::begin(msg.data));
        return transmit<Config>(msg);
    }

    /// @copybrief microhal::can::bus::receive
    template<typename Config>
    static bool receive(std::uint8_t* data, std::size_t& length) noexcept
    {
        microhal::can::message msg{};
        if (!receive<Config>(msg))
        {
            return false;
        }
        length = msg.dlc;
        std::ranges::copy(std::span{msg.data}.first(length), data);
        return true;
    }

    /// @copybrief microhal::can::bus::configure_filter
    template<typename Config>
    static bool configure_filter(const std::uint32_t identifier, const std::uint32_t mask,
                                 const std::uint8_t fifo) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::can_api::template configure_filter<Config>(identifier, mask, fifo);
#else
        (void)identifier;
        (void)mask;
        (void)fifo;
        return false;
#endif
    }

    /// @brief Enables the receive interrupt for the CAN peripheral.
    template<typename Config, auto Handler>
    static bool enable_rx_interrupt() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::can_api::template enable_rx_interrupt<Config, Handler>();
#else
        return false;
#endif
    }
};

struct usb_api final
{
    /// @copybrief microhal::usb::device::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::usb_api::template initialize<Config>();
#else
        return false;
#endif
    }

    /// @copybrief microhal::usb::device::connect
    template<typename Config>
    static bool connect() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::usb_api::template connect<Config>();
#else
        return false;
#endif
    }

    /// @copybrief microhal::usb::device::disconnect
    template<typename Config>
    static bool disconnect() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::usb_api::template disconnect<Config>();
#else
        return false;
#endif
    }

    /// @copybrief microhal::usb::device::endpoint_transmit
    template<typename Config>
    static bool endpoint_transmit(const std::uint8_t endpoint, const std::span<const std::uint8_t> data) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::usb_api::template endpoint_transmit<Config>(endpoint, data);
#else
        (void)endpoint;
        (void)data;
        return false;
#endif
    }

    /// @copybrief microhal::usb::device::endpoint_receive
    template<typename Config>
    static std::uint32_t endpoint_receive(const std::uint8_t endpoint, const std::span<std::uint8_t> buffer) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::usb_api::template endpoint_receive<Config>(endpoint, buffer);
#else
        (void)endpoint;
        (void)buffer;
        return 0U;
#endif
    }
};

struct ethernet_api final
{
    /// @brief Reports @ref status::unsupported because this backend has no Ethernet driver.
    template<typename Config>
    static status initialize() noexcept
    {
        return status::unsupported;
    }

    /// @brief Reports @ref status::unsupported because this backend has no Ethernet driver.
    template<typename Config>
    static status start() noexcept
    {
        return status::unsupported;
    }

    /// @brief Reports @ref status::unsupported because this backend has no Ethernet driver.
    template<typename Config>
    static status stop() noexcept
    {
        return status::unsupported;
    }

    /// @brief Reports @ref status::unsupported because this backend has no Ethernet driver.
    template<typename Config>
    static status transmit_frame(const std::span<const std::uint8_t> frame) noexcept
    {
        (void)frame;
        return status::unsupported;
    }

    /// @brief Returns zero because Ethernet frame reception is not implemented.
    template<typename Config>
    static std::uint32_t receive_frame(const std::span<std::uint8_t> buffer) noexcept
    {
        (void)buffer;
        return 0U;
    }

    /// @brief Reports @ref status::unsupported because this backend has no Ethernet driver.
    template<typename Config>
    static status set_mac_address(const std::array<std::uint8_t, 6>& address) noexcept
    {
        (void)address;
        return status::unsupported;
    }
};

struct sd_api final
{
#if MICROHAL_STM32_LL_HAS_SD
    /// @brief Returns the backend handle for the selected configuration.
    template<typename Config>
    static auto& handle() noexcept
    {
        static SD_HandleTypeDef handle_storage{};
        return handle_storage;
    }

    /// @brief Returns the backend's SD card information.
    template<typename Config>
    static auto& card_info() noexcept
    {
        static HAL_SD_CardInfoTypeDef card_info_storage{};
        return card_info_storage;
    }
#endif

    /// @copybrief microhal::sd::card::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if MICROHAL_STM32_LL_HAS_SD
        auto& handle_storage = handle<Config>();
        auto& card           = card_info<Config>();

        handle_storage.Instance = stm32_sd_instance<Config>();
#if defined(SDIO_CLOCK_EDGE_RISING)
        handle_storage.Init.ClockEdge      = SDIO_CLOCK_EDGE_RISING;
        handle_storage.Init.ClockBypass    = SDIO_CLOCK_BYPASS_DISABLE;
        handle_storage.Init.ClockPowerSave = SDIO_CLOCK_POWER_SAVE_DISABLE;
        handle_storage.Init.HardwareFlowControl =
            sd_hardware_flow_control<Config>() ? SDIO_HARDWARE_FLOW_CONTROL_ENABLE : SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
#else
        handle_storage.Init.ClockEdge = SDMMC_CLOCK_EDGE_RISING;
#if defined(SDMMC_CLOCK_BYPASS_DISABLE)
        handle_storage.Init.ClockBypass = SDMMC_CLOCK_BYPASS_DISABLE;
#endif
        handle_storage.Init.ClockPowerSave      = SDMMC_CLOCK_POWER_SAVE_DISABLE;
        handle_storage.Init.HardwareFlowControl = sd_hardware_flow_control<Config>()
                                                      ? SDMMC_HARDWARE_FLOW_CONTROL_ENABLE
                                                      : SDMMC_HARDWARE_FLOW_CONTROL_DISABLE;
#endif
        handle_storage.Init.BusWide  = stm32_sd_bus_width<Config>();
        handle_storage.Init.ClockDiv = sd_clock_divider<Config>();

        if (HAL_SD_Init(&handle_storage) != HAL_OK) [[unlikely]]
        {
            return false;
        }

        if (HAL_SD_ConfigWideBusOperation(&handle_storage, stm32_sd_bus_width<Config>()) != HAL_OK) [[unlikely]]
        {
            return false;
        }

        return HAL_SD_GetCardInfo(&handle_storage, &card) == HAL_OK;
#else
        return false;
#endif
    }

    /// @copybrief microhal::sd::card::read_blocks
    template<typename Config>
    static bool read_blocks(const std::uint32_t start_block, const std::span<std::uint8_t> buffer) noexcept
    {
#if MICROHAL_STM32_LL_HAS_SD
        auto&                   handle_storage = handle<Config>();
        constexpr std::uint32_t block_size     = 512U;

        if (buffer.empty() || ((buffer.size() % block_size) != 0U))
        {
            return false;
        }

        return HAL_SD_ReadBlocks(&handle_storage, buffer.data(), start_block,
                                 static_cast<std::uint32_t>(buffer.size() / block_size), 1000U) == HAL_OK;
#else
        (void)start_block;
        (void)buffer;
        return false;
#endif
    }

    /// @copybrief microhal::sd::card::write_blocks
    template<typename Config>
    static bool write_blocks(const std::uint32_t start_block, const std::span<const std::uint8_t> buffer) noexcept
    {
#if MICROHAL_STM32_LL_HAS_SD
        auto&                   handle_storage = handle<Config>();
        constexpr std::uint32_t block_size     = 512U;

        if (buffer.empty() || ((buffer.size() % block_size) != 0U))
        {
            return false;
        }

        return HAL_SD_WriteBlocks(&handle_storage, hal_tx_buffer(buffer.data()), start_block,
                                  static_cast<std::uint32_t>(buffer.size() / block_size), 1000U) == HAL_OK;
#else
        (void)start_block;
        (void)buffer;
        return false;
#endif
    }

    /// @copybrief microhal::sd::card::erase_blocks
    template<typename Config>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static bool erase_blocks(const std::uint32_t start_block, const std::uint32_t block_count) noexcept
    {
#if MICROHAL_STM32_LL_HAS_SD
        auto& handle_storage = handle<Config>();

        if (block_count == 0U)
        {
            return false;
        }

        return HAL_SD_Erase(&handle_storage, start_block, start_block + block_count - 1U) == HAL_OK;
#else
        (void)start_block;
        (void)block_count;
        return false;
#endif
    }

    /// @copybrief microhal::sd::card::capacity_blocks
    template<typename Config>
    static std::uint32_t capacity_blocks() noexcept
    {
#if MICROHAL_STM32_LL_HAS_SD
        auto& handle_storage = handle<Config>();
        auto& card           = card_info<Config>();

        if (HAL_SD_GetCardInfo(&handle_storage, &card) != HAL_OK) [[unlikely]]
        {
            return 0U;
        }

        return card.LogBlockNbr;
#else
        return 0U;
#endif
    }
};

struct dma_api final
{
    /// @brief Returns the stored state of the transfer.
    template<typename Config>
    static dma_transfer_state& transfer_state() noexcept
    {
        static dma_transfer_state state{dma_transfer_state::idle};
        return state;
    }

    /// @brief Reports whether the selected resource is enabled.
    template<typename Config>
    static bool is_enabled() noexcept
    {
#if defined(DMA1_Stream0)
        return LL_DMA_IsEnabledStream(dma_controller<Config>(), dma_ll_target<Config>()) != 0U;
#elif defined(DMA1_Channel1) || defined(DMA1_Channel0)
        return LL_DMA_IsEnabledChannel(dma_controller<Config>(), dma_ll_target<Config>()) != 0U;
#else
        return false;
#endif
    }

    /// @copybrief microhal::dma::controller::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(DMA1) && MICROHAL_STM32_HAL_STREAM_DMA_RUNTIME
        return backends::stm32::hal::dma_api::template initialize<Config>();
#elif defined(DMA1) && MICROHAL_STM32_LL_DMA_RUNTIME
        if constexpr (Config::double_buffer)
        {
            return false;
        }

        LL_DMA_InitTypeDef init  = dma_init<Config>(0U, 0U, 0U);
        const bool initialized   = LL_DMA_Init(dma_controller<Config>(), dma_ll_target<Config>(), &init) == SUCCESS;
        transfer_state<Config>() = initialized ? dma_transfer_state::idle : dma_transfer_state::error;
        return initialized;
#else
        (void)sizeof(Config);
        return false;
#endif
    }

    /// @copybrief microhal::dma::controller::start_transfer
    template<typename Config, auto Handler>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static bool start_transfer(const std::uint32_t src_addr, const std::uint32_t dst_addr,
                               const std::uint32_t length) noexcept
    {
#if defined(DMA1) && MICROHAL_STM32_HAL_STREAM_DMA_RUNTIME
        return backends::stm32::hal::dma_api::template start_transfer<Config, Handler>(src_addr, dst_addr, length);
#elif defined(DMA1) && MICROHAL_STM32_LL_DMA_RUNTIME
        if constexpr (Config::double_buffer)
        {
            (void)Handler;
            transfer_state<Config>() = dma_transfer_state::error;
            return false;
        }

        if (length == 0U)
        {
            (void)Handler;
            transfer_state<Config>() = dma_transfer_state::error;
            return false;
        }

        dma_disable<Config>();

        LL_DMA_InitTypeDef init = dma_init<Config>(src_addr, dst_addr, length);
        if (LL_DMA_Init(dma_controller<Config>(), dma_ll_target<Config>(), &init) != SUCCESS) [[unlikely]]
        {
            (void)Handler;
            transfer_state<Config>() = dma_transfer_state::error;
            return false;
        }

        dma_enable<Config>();
        (void)Handler;
        transfer_state<Config>() = dma_transfer_state::active;
        return true;
#else
        (void)src_addr;
        (void)dst_addr;
        (void)length;
        (void)Handler;
        return false;
#endif
    }

    /// @copybrief microhal::dma::controller::abort
    template<typename Config>
    static bool abort() noexcept
    {
#if defined(DMA1) && MICROHAL_STM32_HAL_STREAM_DMA_RUNTIME
        return backends::stm32::hal::dma_api::template abort<Config>();
#elif defined(DMA1) && MICROHAL_STM32_LL_DMA_RUNTIME
        dma_disable<Config>();
        transfer_state<Config>() = dma_transfer_state::idle;
        return true;
#else
        return false;
#endif
    }

    /// @copybrief microhal::dma::controller::transfer_status
    template<typename Config>
    static result<dma_transfer_state> transfer_status() noexcept
    {
#if defined(DMA1) && MICROHAL_STM32_HAL_STREAM_DMA_RUNTIME
        return backends::stm32::hal::dma_api::template transfer_status<Config>();
#elif defined(DMA1) && MICROHAL_STM32_LL_DMA_RUNTIME
        auto& state = transfer_state<Config>();
        if ((state == dma_transfer_state::active) && !Config::circular_mode && !is_enabled<Config>())
        {
            state = dma_transfer_state::complete;
        }
        return state;
#else
        return status::unsupported;
#endif
    }
};

struct pwm_api final
{
#if MICROHAL_STM32_LL_HAS_TIM
    template<typename Config>
    static consteval std::uint32_t channel() noexcept
    {
        static_assert(Config::channel >= 1U && Config::channel <= 4U,
                      "microHAL: STM32 PWM channel must be 1 through 4.");
        if constexpr (Config::channel == 1U)
        {
            return LL_TIM_CHANNEL_CH1;
        }
        else if constexpr (Config::channel == 2U)
        {
            return LL_TIM_CHANNEL_CH2;
        }
        else if constexpr (Config::channel == 3U)
        {
            return LL_TIM_CHANNEL_CH3;
        }
        else
        {
            return LL_TIM_CHANNEL_CH4;
        }
    }
#endif

    /// @copybrief microhal::pwm::output::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
#if defined(TIM_CCER_CC1E)
        [[maybe_unused]] timer_cc::irq_guard guard{};
        if (timer_cc::compare_claimed<peripheral_base_address<Config>(), Config::channel>())
        {
            return false;
        }
#endif
        static_assert(!Config::enable_dead_time, "microHAL: STM32 PWM dead-time generation is not implemented.");
        static_assert(Config::prescaler <= 65'535U, "microHAL: STM32 PWM prescaler exceeds the hardware limit.");
        static_assert(Config::period >= 2U, "microHAL: STM32 PWM needs a valid binding timer clock and period.");
        // Timer base init
        LL_TIM_InitTypeDef init{};
        init.Prescaler     = Config::prescaler;
        init.CounterMode   = LL_TIM_COUNTERMODE_UP;
        init.Autoreload    = Config::period - 1U;
        init.ClockDivision = LL_TIM_CLOCKDIVISION_DIV1;

        auto* instance = peripheral_instance<TIM_TypeDef, Config>();
        if (LL_TIM_Init(instance, &init) == SUCCESS) [[likely]]
        {
            // PWM mode setup
            LL_TIM_OC_InitTypeDef oc_init{};
            oc_init.OCMode       = LL_TIM_OCMODE_PWM1;
            oc_init.OCState      = LL_TIM_OCSTATE_ENABLE;
            oc_init.CompareValue = 0U;
            oc_init.OCPolarity =
                (Config::polarity == pwm_polarity::active_high) ? LL_TIM_OCPOLARITY_HIGH : LL_TIM_OCPOLARITY_LOW;

            if (LL_TIM_OC_Init(instance, channel<Config>(), &oc_init) == SUCCESS) [[likely]]
            {
                return true;
            }
        }
        return false;
#else
        return false;
#endif
    }

    /// @copybrief microhal::pwm::output::set_duty_cycle
    template<typename Config>
    static bool set_duty_cycle(const std::uint16_t duty_permille) noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
#if defined(TIM_CCER_CC1E)
        [[maybe_unused]] timer_cc::irq_guard guard{};
        if (timer_cc::compare_claimed<peripheral_base_address<Config>(), Config::channel>())
        {
            return false;
        }
#endif
        auto*         instance    = peripheral_instance<TIM_TypeDef, Config>();
        std::uint32_t reload      = LL_TIM_GetAutoReload(instance);
        std::uint32_t compare_max = UINT32_MAX;
#if defined(IS_TIM_INSTANCE) && defined(IS_TIM_32B_COUNTER_INSTANCE)
        // The register is declared uint32_t even on 16-bit timers. Let the SDK identify those instances.
        if (IS_TIM_INSTANCE(instance) && !IS_TIM_32B_COUNTER_INSTANCE(instance))
        {
            reload      = static_cast<std::uint16_t>(reload);
            compare_max = UINT16_MAX;
        }
#endif
        std::uint32_t compare_value = ::microhal::backends::stm32::pwm_compare_value(reload, duty_permille);
        // A full-duty compare of ARR + 1 = 65536 would truncate to 0 (0% duty) in a 16-bit CCR; saturate instead.
        if (compare_value > compare_max)
        {
            compare_value = compare_max;
        }
        if constexpr (Config::channel == 1U)
        {
            LL_TIM_OC_SetCompareCH1(instance, compare_value);
        }
        else if constexpr (Config::channel == 2U)
        {
            LL_TIM_OC_SetCompareCH2(instance, compare_value);
        }
        else if constexpr (Config::channel == 3U)
        {
            LL_TIM_OC_SetCompareCH3(instance, compare_value);
        }
        else if constexpr (Config::channel == 4U)
        {
            LL_TIM_OC_SetCompareCH4(instance, compare_value);
        }
        return true;
#else
        (void)duty_permille;
        return false;
#endif
    }

    /// @copybrief microhal::pwm::output::start
    template<typename Config>
    static bool start() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
#if defined(TIM_CCER_CC1E)
        [[maybe_unused]] timer_cc::irq_guard guard{};
        if (timer_cc::compare_claimed<peripheral_base_address<Config>(), Config::channel>())
        {
            return false;
        }
#endif
        auto* instance = peripheral_instance<TIM_TypeDef, Config>();
        LL_TIM_CC_EnableChannel(instance, channel<Config>());
#if defined(IS_TIM_BREAK_INSTANCE)
        // Advanced-control timers (TIM1/TIM8, ...) gate every output behind BDTR.MOE.
        if (IS_TIM_BREAK_INSTANCE(instance))
        {
            LL_TIM_EnableAllOutputs(instance);
        }
#endif
        LL_TIM_EnableCounter(instance);
        return true;
#else
        return false;
#endif
    }

    /// @copybrief microhal::pwm::output::stop
    template<typename Config>
    static bool stop() noexcept
    {
#if MICROHAL_STM32_LL_HAS_TIM
#if defined(TIM_CCER_CC1E)
        [[maybe_unused]] timer_cc::irq_guard guard{};
        if (timer_cc::compare_claimed<peripheral_base_address<Config>(), Config::channel>())
        {
            return false;
        }
#endif
        auto* instance = peripheral_instance<TIM_TypeDef, Config>();
        LL_TIM_CC_DisableChannel(instance, channel<Config>());
        // Other channels of this timer may still be generating PWM; stop the shared counter only for the last one.
        // Complementary enables count too, since MOE also gates them (HAL_TIM_PWM_Stop applies the same rule).
        constexpr std::uint32_t output_enables = TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E | TIM_CCER_CC4E
#if defined(TIM_CCER_CC1NE) && defined(TIM_CCER_CC2NE) && defined(TIM_CCER_CC3NE)
                                                 | TIM_CCER_CC1NE | TIM_CCER_CC2NE | TIM_CCER_CC3NE
#endif
            ;
        if ((READ_REG(instance->CCER) & output_enables) == 0U)
        {
#if defined(IS_TIM_BREAK_INSTANCE)
            if (IS_TIM_BREAK_INSTANCE(instance))
            {
                LL_TIM_DisableAllOutputs(instance);
            }
#endif
            LL_TIM_DisableCounter(instance);
        }
        return true;
#else
        return false;
#endif
    }
};

struct watchdog_api final
{
#if defined(IWDG) && defined(LL_IWDG_PRESCALER_32)
    template<typename Config>
    static consteval std::uint32_t prescaler() noexcept
    {
        constexpr auto timing = ::microhal::backends::stm32::iwdg_timing_for<Config>();
        static_assert(timing.valid, "microHAL: STM32 watchdog timeout is outside the IWDG range for its LSI clock.");
        if constexpr (timing.prescaler_divisor == 4U)
            return LL_IWDG_PRESCALER_4;
        else if constexpr (timing.prescaler_divisor == 8U)
            return LL_IWDG_PRESCALER_8;
        else if constexpr (timing.prescaler_divisor == 16U)
            return LL_IWDG_PRESCALER_16;
        else if constexpr (timing.prescaler_divisor == 32U)
            return LL_IWDG_PRESCALER_32;
        else if constexpr (timing.prescaler_divisor == 64U)
            return LL_IWDG_PRESCALER_64;
        else if constexpr (timing.prescaler_divisor == 128U)
            return LL_IWDG_PRESCALER_128;
        else
            return LL_IWDG_PRESCALER_256;
    }
#endif

    /// @copybrief microhal::watchdog::timer::initialize
    template<typename Config>
    static status initialize() noexcept
    {
#if defined(IWDG) && defined(LL_IWDG_PRESCALER_32)
        static_assert(Config::independent_mode, "microHAL: STM32 only implements the independent watchdog.");
        static_assert(!Config::window_mode, "microHAL: STM32 watchdog window mode is not implemented.");
        constexpr auto timing = ::microhal::backends::stm32::iwdg_timing_for<Config>();
        static_assert(timing.valid, "microHAL: STM32 watchdog timeout is outside the IWDG range for its LSI clock.");
        // The PR/RLR/WINR update flags clear only while LSI runs, and starting IWDG is what turns LSI on, so the
        // watchdog is started before it is programmed (the reference-manual sequence, as HAL_IWDG_Init does).
        LL_IWDG_Enable(IWDG);
        LL_IWDG_EnableWriteAccess(IWDG);
        LL_IWDG_SetPrescaler(IWDG, prescaler<Config>());
        LL_IWDG_SetReloadCounter(IWDG, timing.reload);
#if defined(IWDG_WINR_WIN)
        // Window-capable parts keep WINR across a warm reset; disable the window so ordinary refreshes are accepted.
        LL_IWDG_SetWindow(IWDG, IWDG_WINR_WIN);
#endif
        std::uint32_t wait_count = 0U;
        while ((LL_IWDG_IsReady(IWDG) != 1U) && (wait_count < 1'000'000U))
        {
            ++wait_count;
        }
        if (LL_IWDG_IsReady(IWDG) != 1U)
            return status::timeout;
        // Writing RLR does not reload the down-counter; reload it so the first period uses the requested timeout.
        LL_IWDG_ReloadCounter(IWDG);
        return status::ok;
#else
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::watchdog::timer::start
    template<typename Config>
    static bool start() noexcept
    {
#if defined(IWDG) && defined(LL_IWDG_PRESCALER_32)
        LL_IWDG_Enable(IWDG);
        return true;
#else
        return false;
#endif
    }

    /// @copybrief microhal::watchdog::timer::refresh
    template<typename Config>
    static bool refresh() noexcept
    {
#if defined(IWDG) && defined(LL_IWDG_PRESCALER_32)
        LL_IWDG_ReloadCounter(IWDG);
        return true;
#else
        return false;
#endif
    }
};

/// @brief Reports whether an I2S configuration selects an SAI audio block served by the HAL engine.
template<typename Config>
consteval bool i2s_uses_sai() noexcept
{
#if MICROHAL_ENABLE_STM32_HAL
    return backends::stm32::hal::sai_block_config<Config>();
#else
    return false;
#endif
}

struct i2s_api final
{
    /// @brief Retry SAI DMA cleanup, including a failed start that still owns the block.
    template<typename Config>
    static status abort() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        if constexpr (i2s_uses_sai<Config>())
        {
            return backends::stm32::hal::i2s_api::template abort<Config>();
        }
#endif
        return status::unsupported;
    }

    template<typename Config>
        requires(configured_transfer_mode<Config>() == transfer_mode::automatic)
    static status stop() noexcept
    {
        return abort<Config>();
    }

    /// @copybrief microhal::i2s::interface::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
        if constexpr (i2s_uses_sai<Config>())
        {
#if MICROHAL_ENABLE_STM32_HAL
            return backends::stm32::hal::i2s_api::template initialize<Config>();
#else
            return false;
#endif
        }
        else
        {
#if MICROHAL_ENABLE_STM32_HAL && MICROHAL_STM32_LL_HAS_SPI && defined(LL_I2S_MODE_MASTER_TX)
            if (!backends::stm32::hal::i2s_api::template initialize<Config>())
            {
                return false;
            }

            LL_I2S_InitTypeDef init{};
            init.Mode          = LL_I2S_MODE_MASTER_TX;
            init.Standard      = LL_I2S_STANDARD_PHILIPS;
            init.DataFormat    = LL_I2S_DATAFORMAT_16B;
            init.MCLKOutput    = LL_I2S_MCLK_OUTPUT_DISABLE;
            init.AudioFreq     = LL_I2S_AUDIOFREQ_48K;
            init.ClockPolarity = LL_I2S_POLARITY_LOW;

            SPI_TypeDef* instance = peripheral_instance<SPI_TypeDef, Config>();
            if (LL_I2S_Init(instance, &init) == SUCCESS) [[likely]]
            {
                LL_I2S_Enable(instance);
                return true;
            }
            return false;
#else
            return false;
#endif
        }
    }

    /// @copybrief microhal::i2s::interface::transmit_blocking
    template<typename Config>
    static bool transmit_blocking(const std::span<const std::uint16_t> samples) noexcept
    {
        if constexpr (i2s_uses_sai<Config>())
        {
#if MICROHAL_ENABLE_STM32_HAL
            return backends::stm32::hal::i2s_api::template transmit_blocking<Config>(samples);
#else
            (void)samples;
            return false;
#endif
        }
        else
        {
#if MICROHAL_ENABLE_STM32_HAL && MICROHAL_STM32_LL_HAS_SPI && defined(LL_I2S_MODE_MASTER_TX)
            SPI_TypeDef* instance = peripheral_instance<SPI_TypeDef, Config>();
            for (const std::uint16_t sample : samples)
            {
#if defined(SPI_SR_TXP)
                while (!LL_SPI_IsActiveFlag_TXP(instance))
#else
                while (!LL_I2S_IsActiveFlag_TXE(instance))
#endif
                {
                }
                LL_I2S_TransmitData16(instance, sample);
            }
            return true;
#else
            (void)samples;
            return false;
#endif
        }
    }

    /// @copybrief microhal::i2s::interface::receive_blocking
    template<typename Config>
    static bool receive_blocking(const std::span<std::uint16_t> samples) noexcept
    {
        if constexpr (i2s_uses_sai<Config>())
        {
#if MICROHAL_ENABLE_STM32_HAL
            return backends::stm32::hal::i2s_api::template receive_blocking<Config>(samples);
#else
            (void)samples;
            return false;
#endif
        }
        else
        {
#if MICROHAL_ENABLE_STM32_HAL && MICROHAL_STM32_LL_HAS_SPI && defined(LL_I2S_MODE_MASTER_TX)
            SPI_TypeDef* instance = peripheral_instance<SPI_TypeDef, Config>();
            for (std::uint16_t& sample : samples)
            {
#if defined(SPI_SR_RXP)
                while (!LL_SPI_IsActiveFlag_RXP(instance))
#else
                while (!LL_I2S_IsActiveFlag_RXNE(instance))
#endif
                {
                }
                sample = LL_I2S_ReceiveData16(instance);
            }
            return true;
#else
            (void)samples;
            return false;
#endif
        }
    }

    /// @copybrief microhal::i2s::interface::start_dma_tx
    template<typename Config, auto Handler>
    static bool start_dma_tx(const std::span<const std::uint16_t> samples) noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backends::stm32::hal::i2s_api::template start_dma_tx<Config, Handler>(samples);
#else
        (void)samples;
        return false;
#endif
    }
};

struct rcc_api final
{
    /// @copybrief microhal::rcc::clock_controller::configure
    template<typename Config>
    static bool configure() noexcept
    {
#if defined(RCC) && defined(LL_RCC_PLLSOURCE_HSE) && defined(LL_RCC_PLLM_DIV_8) && defined(LL_RCC_PLLP_DIV_2) && \
    defined(LL_RCC_APB2_DIV_2) && defined(LL_RCC_SYS_CLKSOURCE_PLL) && defined(LL_RCC_SYS_CLKSOURCE_STATUS_PLL)
        // Example HSE + PLL configuration using LL
        LL_RCC_HSE_Enable();
        while (LL_RCC_HSE_IsReady() != 1U)
        {
        }

        LL_RCC_PLL_ConfigDomain_SYS(LL_RCC_PLLSOURCE_HSE, LL_RCC_PLLM_DIV_8, 336U, LL_RCC_PLLP_DIV_2);
        LL_RCC_PLL_Enable();
        while (LL_RCC_PLL_IsReady() != 1U)
        {
        }

        LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_1);
        LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_4);
        LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_DIV_2);

        LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PLL);
        while (LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_PLL)
        {
        }

        return true;
#else
        return false;
#endif
    }

    /// @brief Returns the system-clock frequency in hertz.
    template<typename Config>
    static std::uint32_t get_system_clock_hz() noexcept
    {
#if defined(RCC)
        LL_RCC_ClocksTypeDef clocks{};
        LL_RCC_GetSystemClocksFreq(&clocks);
        return clocks.SYSCLK_Frequency;
#else
        return 0U;
#endif
    }

    /// @copybrief microhal::rcc::clock_controller::enable_peripheral_clock
    template<typename Config>
    static status enable_peripheral_clock(const peripheral_kind peripheral, const std::uint8_t instance) noexcept
    {
#if defined(RCC)
        if constexpr (
            requires { typename Config::binding; } &&
            requires { Config::binding::enable_peripheral_clock(peripheral, instance); })
        {
            return microhal::detail::as_status(
                [peripheral, instance] { return Config::binding::enable_peripheral_clock(peripheral, instance); });
        }
        return status::unsupported;
#else
        (void)peripheral;
        (void)instance;
        return status::unsupported;
#endif
    }

    /// @copybrief microhal::rcc::clock_controller::disable_peripheral_clock
    template<typename Config>
    static status disable_peripheral_clock(const peripheral_kind peripheral, const std::uint8_t instance) noexcept
    {
#if defined(RCC)
        if constexpr (
            requires { typename Config::binding; } &&
            requires { Config::binding::disable_peripheral_clock(peripheral, instance); })
        {
            return microhal::detail::as_status(
                [peripheral, instance] { return Config::binding::disable_peripheral_clock(peripheral, instance); });
        }
        return status::unsupported;
#else
        (void)peripheral;
        (void)instance;
        return status::unsupported;
#endif
    }
};

struct crc_api final
{
    /// @copybrief microhal::crc::accelerator::initialize
    template<typename Config>
    static bool initialize() noexcept
    {
#if defined(CRC)
        LL_CRC_ResetCRCCalculationUnit(CRC);

#if defined(RNG)
        if constexpr (Config::enable_rng)
        {
            LL_RNG_Enable(RNG);
        }
#endif

        return true;
#else
        (void)sizeof(Config);
        return false;
#endif
    }

    /// @brief Calculates the configured checksum.
    template<typename Config>
    static std::uint32_t calculate(const std::span<const std::uint8_t> data) noexcept
    {
#if defined(CRC)
        LL_CRC_ResetCRCCalculationUnit(CRC);
        for (std::size_t i = 0U; i < data.size(); i += 4U)
        {
            std::uint32_t word = 0U;
            for (std::size_t j = 0U; j < 4U && (i + j) < data.size(); ++j)
            {
                word |= static_cast<std::uint32_t>(data[i + j]) << (j * 8U);
            }
            LL_CRC_FeedData32(CRC, word);
        }
        return LL_CRC_ReadData32(CRC);
#else
        (void)data;
        return 0U;
#endif
    }

    /// @copybrief microhal::crc::accelerator::reset
    template<typename Config>
    static void reset() noexcept
    {
#if defined(CRC)
        LL_CRC_ResetCRCCalculationUnit(CRC);
#endif
    }

    /// @copybrief microhal::crc::accelerator::get_random
    template<typename Config>
    static std::uint32_t get_random() noexcept
    {
#if defined(RNG)
        if constexpr (!Config::enable_rng)
        {
            return 0U;
        }

        while (!LL_RNG_IsActiveFlag_DRDY(RNG))
        {
            if (LL_RNG_IsActiveFlag_CECS(RNG) || LL_RNG_IsActiveFlag_SECS(RNG)) [[unlikely]]
            {
                return 0U;
            }
        }

        return LL_RNG_ReadRandData32(RNG);
#else
        (void)sizeof(Config);
        return 0U;
#endif
    }

    /// @brief Maximum DRDY polls read_random() makes before reporting @ref status::timeout.
    static constexpr std::uint32_t rng_ready_poll_limit{100'000U};

    /// @copybrief microhal::crc::accelerator::read_random
    /// @return One word from the hardware TRNG; @ref status::unsupported without an RNG or when `Config::enable_rng` is
    ///         false; @ref status::io_error on a clock or seed error (CECS/SECS), which the application recovers as the
    ///         reference manual describes; @ref status::timeout when no word is ready within @ref rng_ready_poll_limit
    ///         polls, for example because the RNG kernel clock is off.
    /// @note The words are raw TRNG output rather than a CSPRNG: use them as entropy to seed a DRBG. The board enables
    ///       the RNG bus and kernel clocks and any conditioning configuration before initialize().
    template<typename Config>
    static result<std::uint32_t> read_random() noexcept
    {
#if defined(RNG)
        if constexpr (!Config::enable_rng)
        {
            return status::unsupported;
        }
        else
        {
            for (std::uint32_t poll = 0U; poll < rng_ready_poll_limit; ++poll)
            {
                if (LL_RNG_IsActiveFlag_CECS(RNG) || LL_RNG_IsActiveFlag_SECS(RNG)) [[unlikely]]
                {
                    return status::io_error;
                }
                if (LL_RNG_IsActiveFlag_DRDY(RNG))
                {
                    const std::uint32_t value = LL_RNG_ReadRandData32(RNG);
                    if (LL_RNG_IsActiveFlag_CECS(RNG) || LL_RNG_IsActiveFlag_SECS(RNG)) [[unlikely]]
                    {
                        return status::io_error;
                    }
                    return value;
                }
            }
            return status::timeout;
        }
#else
        (void)sizeof(Config);
        return status::unsupported;
#endif
    }
};

}  // namespace microhal::backends::stm32::ll

namespace microhal
{

/// @brief Describes the backend's peripheral APIs and compile-time capabilities.
template<>
struct backend_traits<stm32_ll_tag> final
{
    using backend_tag  = stm32_ll_tag;
    using gpio_api     = backends::stm32::ll::gpio_api;
    using i2c_api      = backends::stm32::ll::i2c_api;
    using spi_api      = backends::stm32::ll::spi_api;
    using qspi_api     = backends::stm32::ll::qspi_api;
    using uart_api     = backends::stm32::ll::uart_api;
    using rtc_api      = backends::stm32::ll::rtc_api;
    using flash_api    = backends::stm32::ll::flash_api;
    using timer_api    = backends::stm32::ll::timer_api;
    using adc_api      = backends::stm32::ll::adc_api;
    using dac_api      = backends::stm32::ll::dac_api;
    using can_api      = backends::stm32::ll::can_api;
    using usb_api      = backends::stm32::ll::usb_api;
    using ethernet_api = backends::stm32::ll::ethernet_api;
    using sd_api       = backends::stm32::ll::sd_api;
    using dma_api      = backends::stm32::ll::dma_api;
    using pwm_api      = backends::stm32::ll::pwm_api;
    using watchdog_api = backends::stm32::ll::watchdog_api;
    using i2s_api      = backends::stm32::ll::i2s_api;
    using rcc_api      = backends::stm32::ll::rcc_api;
    using crc_api      = backends::stm32::ll::crc_api;

    static constexpr vendor_kind      vendor = vendor_kind::stm32;
    static constexpr backend_kind     kind   = backend_kind::stm32_cube_ll;
    static constexpr std::string_view name{"stm32-cube-ll"};
    static constexpr std::uint32_t    gpio_port_count{
        (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? backends::stm32::ll::family_gpio_port_count : 11U};
    static constexpr std::uint32_t gpio_pins_per_port{16U};
    static constexpr std::uint32_t gpio_alternate_function_count{16U};

    /// @brief Reports the backend's GPIO capabilities.
    static consteval struct gpio_capability gpio_capability() noexcept
    {
        return {.supported    = true,
                .blocking     = true,
                .non_blocking = true,
#if MICROHAL_ENABLE_STM32_HAL
                .isr = true,
#else
                .isr = false,
#endif
                .dma                = false,
                .instance_count     = gpio_port_count,
                .max_frequency_hz   = 0U,
                .alternate_function = true,
                .output_toggle      = true};
    }

    /// @brief Reports the backend's I2C capabilities.
    static consteval struct i2c_capability i2c_capability() noexcept
    {
        return {.supported =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? (backends::stm32::ll::i2c_instance_count != 0U) : true,
                .blocking     = true,
                .non_blocking = true,
                .isr          = true,
                .dma          = true,
                .instance_count =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? backends::stm32::ll::i2c_instance_count : 4U,
                .max_frequency_hz = 1'000'000U,
#if defined(I2C_CR2_NBYTES) || defined(I2C_SR1_ADD10)
                .ten_bit_addressing = true,
#endif
#if MICROHAL_STM32_LL_HAS_I2C
                .repeated_start = true,
#else
                .repeated_start = false,
#endif
                .address_probe    = (MICROHAL_STM32_LL_HAS_I2C != 0),
                .clock_stretching = true,
                .smbus_pec        = (MICROHAL_STM32_LL_HAS_I2C != 0),
                .transfer_modes   = {.polled    = MICROHAL_STM32_LL_HAS_I2C != 0,
                                     .interrupt = MICROHAL_STM32_LL_HAS_I2C != 0,
                                     .dma       = MICROHAL_STM32_LL_HAS_I2C != 0}};
    }

    /// @brief Reports the backend's SPI capabilities.
    static consteval struct spi_capability spi_capability() noexcept
    {
        return {.supported =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? (backends::stm32::ll::spi_instance_count != 0U) : true,
                .blocking     = true,
                .non_blocking = true,
                .isr          = true,
                .dma          = true,
                .instance_count =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? backends::stm32::ll::spi_instance_count : 6U,
                .max_frequency_hz = 100'000'000U,
                .transmit_only    = true,
                .receive_only     = true,
#if MICROHAL_STM32_LL_HAS_SPI
                .async_transfer = true,
#else
                .async_transfer = false,
#endif
                .transfer_modes = {.polled    = MICROHAL_STM32_LL_HAS_SPI != 0,
                                   .interrupt = MICROHAL_STM32_LL_HAS_SPI != 0,
                                   .dma       = MICROHAL_STM32_LL_HAS_SPI != 0}};
    }

    /// @brief Reports the backend's QSPI capabilities.
    static consteval struct qspi_capability qspi_capability() noexcept
    {
        return {.supported         = (MICROHAL_STM32_LL_HAS_QSPI != 0),
                .blocking          = true,
                .non_blocking      = true,
                .isr               = true,
                .dma               = true,
                .instance_count    = (MICROHAL_STM32_LL_HAS_QSPI != 0) ? 1U : 0U,
                .max_frequency_hz  = 133'000'000U,
                .quad_mode         = (MICROHAL_STM32_LL_HAS_QSPI != 0),
                .dual_mode         = (MICROHAL_STM32_LL_HAS_QSPI != 0),
                .command_transfer  = (MICROHAL_STM32_LL_HAS_QSPI != 0),
                .memory_mapped     = (MICROHAL_STM32_LL_HAS_QSPI != 0),
                .max_address_bytes = 4U};
    }

    /// @brief Reports the backend's UART capabilities.
    static consteval struct uart_capability uart_capability() noexcept
    {
        if constexpr (MICROHAL_STM32_LL_FAMILY_SELECTED != 0)
        {
            return {.supported        = true,
                    .blocking         = true,
                    .non_blocking     = true,
                    .isr              = true,
                    .dma              = true,
                    .instance_count   = backends::stm32::ll::uart_instance_count,
                    .max_frequency_hz = 12'500'000U,
#if defined(USART_CR1_FIFOEN)
                    .fifo = true,
#else
                    .fifo = false,
#endif
                    .lpuart   = backends::stm32::ll::family_has_lpuart,
                    .autobaud = false,
#if defined(USART_CR1_FIFOEN)
                    .fifo_depth = 16U,
#endif
                    .parity         = true,
                    .two_stop_bits  = true,
                    .data_bits_mask = uart_data_bits_mask(uart_data_bits::eight),
                    .transfer_modes = {.polled    = MICROHAL_STM32_LL_HAS_UART != 0,
                                       .interrupt = MICROHAL_STM32_LL_HAS_UART != 0,
                                       .dma       = MICROHAL_STM32_LL_HAS_UART != 0}};
        }

        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = true,
                .isr              = true,
                .dma              = true,
                .instance_count   = 10U,
                .max_frequency_hz = 12'500'000U,
                .fifo             = true,
                .lpuart           = true,
                .autobaud         = false,
                .fifo_depth       = 16U,
                .data_bits_mask   = uart_data_bits_mask(uart_data_bits::eight)};
    }

    /// @brief Reports the backend's RTC capabilities.
    static consteval struct rtc_capability rtc_capability() noexcept
    {
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = true,
                .isr              = true,
                .dma              = false,
                .instance_count   = 1U,
                .max_frequency_hz = 0U,
                .periodic         = true};
    }

    /// @brief Reports the backend's flash capabilities.
    static consteval struct flash_capability flash_capability() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        return backend_traits<stm32_hal_tag>::flash_capability();
#else
        return {};
#endif
    }

    /// @brief Reports the backend's timer capabilities.
    static consteval struct timer_capability timer_capability() noexcept
    {
        return {.supported =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? (backends::stm32::ll::timer_instance_count != 0U) : true,
                .blocking     = true,
                .non_blocking = true,
                .isr          = true,
                .dma          = false,
                .instance_count =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? backends::stm32::ll::timer_instance_count : 14U,
                .max_frequency_hz = 200'000'000U,
                .capture_compare  = true,
                .periodic         = true,
                .channel_count    = 4U,
                .period_readback  = true,
                .counter_reset    = true};
    }

    /// @brief Reports the backend's ADC capabilities.
    static consteval struct adc_capability adc_capability() noexcept
    {
        return {.supported =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? (backends::stm32::ll::adc_instance_count != 0U) : true,
                .blocking     = true,
                .non_blocking = true,
                .isr          = true,
                .dma          = true,
                .instance_count =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? backends::stm32::ll::adc_instance_count : 3U,
                .max_frequency_hz   = 36'000'000U,
                .resolution_bits    = 12U,
                .channel_count      = 16U,
                .differential       = true,
                .oversampling       = true,
                .sequential_scan    = true,
                .voltage_conversion = true};
    }

    /// @brief Reports the backend's DAC capabilities.
    static consteval struct dac_capability dac_capability() noexcept
    {
        return {.supported =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? (backends::stm32::ll::dac_instance_count != 0U) : true,
                .blocking     = true,
                .non_blocking = true,
                .isr          = true,
                .dma          = true,
                .instance_count =
                    (MICROHAL_STM32_LL_FAMILY_SELECTED != 0) ? backends::stm32::ll::dac_instance_count : 1U,
                .max_frequency_hz    = 0U,
                .resolution_bits     = 12U,
                .dual_mode           = true,
                .waveform_generation = true,
                .output_buffer       = true,
                .voltage_conversion  = true,
                .sequence_write      = true};
    }

    /// @brief Reports the backend's CAN capabilities.
    static consteval struct can_capability can_capability() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        if constexpr (MICROHAL_STM32_LL_FAMILY_SELECTED != 0)
        {
            return backend_traits<stm32_hal_tag>::can_capability();
        }
#endif
        return {};
    }

    /// @brief Reports the backend's USB capabilities.
    static consteval struct usb_capability usb_capability() noexcept
    {
#if MICROHAL_ENABLE_STM32_HAL
        if constexpr (MICROHAL_STM32_LL_FAMILY_SELECTED != 0)
        {
            return backend_traits<stm32_hal_tag>::usb_capability();
        }
#endif
        return {};
    }

    /// @brief Reports the backend's Ethernet capabilities.
    static consteval struct ethernet_capability ethernet_capability() noexcept
    {
        return {.supported        = false,
                .blocking         = false,
                .non_blocking     = false,
                .isr              = false,
                .dma              = false,
                .instance_count   = 0U,
                .max_frequency_hz = 0U,
                .checksum_offload = false,
                .ptp_timestamp    = false,
                .vlan_filter      = false,
                .gigabit          = false,
                .mtu_bytes        = 0U};
    }

    /// @brief Reports the backend's SD capabilities.
    static consteval struct sd_capability sd_capability() noexcept
    {
        if constexpr (MICROHAL_STM32_LL_FAMILY_SELECTED != 0)
        {
            if constexpr (MICROHAL_STM32_LL_HAS_SD == 0)
            {
                return {};
            }

            return {.supported        = true,
                    .blocking         = true,
                    .non_blocking     = true,
                    .isr              = true,
                    .dma              = true,
                    .instance_count   = 1U,
                    .max_frequency_hz = 50'000'000U,
                    .high_speed       = true,
                    .uhs              = false,
                    .bus_width_4      = true,
#if defined(SDIO_BUS_WIDE_8B) || defined(SDMMC_BUS_WIDE_8B)
                    .bus_width_8 = true,
#else
                    .bus_width_8 = false,
#endif
                    .block_size_bytes = 512U,
                    .block_io         = true,
                    .erase            = true,
                    .capacity_query   = true,
                    .bus_width_1      = true};
        }

        return {};
    }

    /// @brief Reports the backend's DMA capabilities.
    static consteval struct dma_capability dma_capability() noexcept
    {
        if constexpr (MICROHAL_STM32_LL_FAMILY_SELECTED != 0)
        {
            if constexpr (MICROHAL_STM32_LL_DMA_RUNTIME == 0)
            {
                return {};
            }

            return {.supported        = true,
                    .blocking         = false,
                    .non_blocking     = true,
                    .isr              = true,
                    .dma              = false,
                    .instance_count   = backends::stm32::ll::dma_controller_count,
                    .max_frequency_hz = 0U,
                    .stream_count     = 8U,
                    .channel_count    = 8U,
                    .mem_to_mem       = true,
                    .fifo             = true,
                    .double_buffer    = true,
                    .transfer_status  = true,
                    .abort            = true,
#if defined(DMA1) && MICROHAL_STM32_HAL_STREAM_DMA_RUNTIME
                    .completion_callback = true,
#else
                    .completion_callback = false,
#endif
                    .address_width_bits = 32U};
        }

        return {.supported           = true,
                .blocking            = false,
                .non_blocking        = true,
                .isr                 = true,
                .dma                 = false,
                .instance_count      = 2U,
                .max_frequency_hz    = 0U,
                .stream_count        = 8U,
                .channel_count       = 8U,
                .mem_to_mem          = true,
                .fifo                = true,
                .double_buffer       = true,
                .transfer_status     = true,
                .abort               = true,
                .completion_callback = false,
                .address_width_bits  = 32U};
    }

    /// @brief Reports the backend's PWM capabilities.
    static consteval struct pwm_capability pwm_capability() noexcept
    {
        return {.supported            = true,
                .blocking             = true,
                .non_blocking         = true,
                .isr                  = true,
                .dma                  = false,
                .instance_count       = 14U,
                .max_frequency_hz     = 200'000'000U,
                .channel_count        = 4U,
                .complementary_output = false,
                .dead_time            = false,
                .runtime_duty_update  = true,
                .runtime_start_stop   = true};
    }

    /// @brief Reports the backend's watchdog capabilities.
    static consteval struct watchdog_capability watchdog_capability() noexcept
    {
        return {.supported        = true,
                .blocking         = true,
                .non_blocking     = false,
                .isr              = true,
                .dma              = false,
                .instance_count   = 1U,
                .max_frequency_hz = 0U,
                .independent      = true,
                .window           = false,
                .min_timeout_ms   = 1U,
                .max_timeout_ms   = 32'768U,
                .runtime_refresh  = true,
                .reset_on_timeout = true};
    }

    /// @brief Reports the backend's I2S capabilities.
    static consteval struct i2s_capability i2s_capability() noexcept
    {
        if constexpr (MICROHAL_STM32_LL_FAMILY_SELECTED != 0)
        {
#if MICROHAL_ENABLE_STM32_HAL && (defined(SPI_I2SCFGR_I2SMOD) || MICROHAL_STM32_HAL_HAS_SAI)
            return {.supported    = true,
                    .blocking     = true,
                    .non_blocking = backends::stm32::hal::serial_transfer_modes<peripheral_kind::i2s>().interrupt,
                    .isr          = backends::stm32::hal::serial_transfer_modes<peripheral_kind::i2s>().interrupt,
#if (MICROHAL_STM32_HAL_HAS_SPI && defined(USE_HAL_I2S_REGISTER_CALLBACKS) && \
     (USE_HAL_I2S_REGISTER_CALLBACKS == 1)) ||                                \
    (MICROHAL_STM32_HAL_HAS_SAI && defined(USE_HAL_SAI_REGISTER_CALLBACKS) && (USE_HAL_SAI_REGISTER_CALLBACKS == 1))
                    .dma = true,
#else
                    .dma = false,
#endif
                    .instance_count      = 3U + backends::stm32::hal::sai_block_count,
                    .max_frequency_hz    = 42'000'000U,
                    .full_duplex         = true,
                    .master_mode         = true,
                    .slave_mode          = true,
                    .master_clock_output = true,
                    .max_sample_rate     = 192'000U,
#if (MICROHAL_STM32_HAL_HAS_SPI && defined(USE_HAL_I2S_REGISTER_CALLBACKS) && \
     (USE_HAL_I2S_REGISTER_CALLBACKS == 1)) ||                                \
    (MICROHAL_STM32_HAL_HAS_SAI && defined(USE_HAL_SAI_REGISTER_CALLBACKS) && (USE_HAL_SAI_REGISTER_CALLBACKS == 1))
                    .transmit_dma = true,
#else
                    .transmit_dma = false,
#endif
                    .receive_dma    = backends::stm32::hal::serial_transfer_modes<peripheral_kind::i2s>().dma,
                    .sample_bits    = 16U,
                    .transfer_modes = backends::stm32::hal::serial_transfer_modes<peripheral_kind::i2s>()};
#else
            return {};
#endif
        }

        return {.supported           = true,
                .blocking            = true,
                .non_blocking        = false,
                .isr                 = false,
                .dma                 = false,
                .instance_count      = 3U,
                .max_frequency_hz    = 42'000'000U,
                .full_duplex         = true,
                .master_mode         = true,
                .slave_mode          = true,
                .master_clock_output = true,
                .max_sample_rate     = 192'000U,
                .transmit_dma        = false,
                .receive_dma         = false,
                .sample_bits         = 16U};
    }

    /// @brief Reports the backend's RCC capabilities.
    static consteval struct rcc_capability rcc_capability() noexcept
    {
        return {.supported               = true,
                .blocking                = true,
                .non_blocking            = false,
                .isr                     = false,
                .dma                     = false,
                .instance_count          = 1U,
                .max_frequency_hz        = 0U,
                .pll_config              = true,
                .hse                     = true,
                .lse                     = true,
                .max_system_clock_hz     = 180'000'000U,
                .clock_configuration     = true,
                .peripheral_clock_gating = false,
                .system_clock_readback   = true};
    }

    /// @brief Reports the backend's CRC capabilities.
    static consteval struct crc_capability crc_capability() noexcept
    {
        if constexpr (MICROHAL_STM32_LL_FAMILY_SELECTED != 0)
        {
            return {.supported               = true,
                    .blocking                = true,
                    .non_blocking            = false,
                    .isr                     = false,
                    .dma                     = false,
                    .instance_count          = 1U,
                    .max_frequency_hz        = 0U,
                    .hardware_crc32          = true,
                    .programmable_polynomial = true,
                    .random_number_generator = backends::stm32::ll::family_has_rng,
                    .seed_configurable       = false,
                    .output_xor_configurable = false,
                    .checksum_width_bits     = 32U};
        }

        return {.supported               = true,
                .blocking                = true,
                .non_blocking            = false,
                .isr                     = false,
                .dma                     = false,
                .instance_count          = 1U,
                .max_frequency_hz        = 0U,
                .hardware_crc32          = true,
                .programmable_polynomial = true,
                .random_number_generator = true,
                .seed_configurable       = false,
                .output_xor_configurable = false,
                .checksum_width_bits     = 32U};
    }

    /// @brief Checks whether the GPIO pin is valid for the backend.
    template<typename PinConfig>
    static consteval bool is_valid_gpio_pin() noexcept
    {
        return (PinConfig::port_index < gpio_port_count) && (PinConfig::pin_index < gpio_pins_per_port);
    }

    /// @brief Checks whether the alternate function is valid for the backend.
    template<typename PinConfig>
    static consteval bool is_valid_alternate_function() noexcept
    {
        return (PinConfig::alternate_function == gpio_no_alternate) ||
               (PinConfig::alternate_function < gpio_alternate_function_count);
    }
};

}  // namespace microhal

#endif  // MICROHAL_BACKENDS_STM32_LL_TRAITS_HPP
