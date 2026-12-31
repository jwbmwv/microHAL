# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.24)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" MICROHAL_VERSION)
string(STRIP "${MICROHAL_VERSION}" MICROHAL_VERSION)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT DEFINED CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

project(microhal VERSION ${MICROHAL_VERSION} LANGUAGES C CXX)

# include/microhal/version.hpp is checked in so header-only consumers (Zephyr modules, add_subdirectory,
# plain include paths) need no generated file. Keep it in lockstep with VERSION.
set(_microhal_version_header "${CMAKE_CURRENT_SOURCE_DIR}/include/microhal/version.hpp")
foreach(_part MAJOR MINOR PATCH STRING)
  if(_part STREQUAL "STRING")
    set(_value_pattern "\"[0-9.]+\"")
  else()
    set(_value_pattern "[0-9]+")
  endif()
  file(STRINGS "${_microhal_version_header}" _line REGEX "^#define MICROHAL_VERSION_${_part} ${_value_pattern}$")
  string(REGEX REPLACE "^#define MICROHAL_VERSION_${_part} \"?([0-9.]+)\"?$" "\\1" _microhal_header_${_part} "${_line}")
endforeach()
if(NOT "${_microhal_header_MAJOR}.${_microhal_header_MINOR}.${_microhal_header_PATCH}" STREQUAL "${PROJECT_VERSION}"
   OR NOT "${_microhal_header_STRING}" STREQUAL "${PROJECT_VERSION}")
  message(FATAL_ERROR
    "include/microhal/version.hpp (${_microhal_header_MAJOR}.${_microhal_header_MINOR}."
    "${_microhal_header_PATCH}, string \"${_microhal_header_STRING}\") does not match VERSION (${PROJECT_VERSION}).")
endif()

include(cmake/microhal-options.cmake)
include(GNUInstallDirs)

add_library(microhal INTERFACE)

if(NOT TARGET micro::core)
  find_package(microUtil 1.0.0 CONFIG REQUIRED)
endif()
# Parent projects can supply micro::core without adding it to the microHAL export set.
target_link_libraries(microhal INTERFACE
  "$<BUILD_INTERFACE:micro::core>"
  "$<INSTALL_INTERFACE:$<1:micro::core>>")
add_library(microhal::microhal ALIAS microhal)

target_compile_features(microhal INTERFACE cxx_std_20)
target_include_directories(microhal INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

# The INTERFACE target supplies micro::core, the include path, the C++20 minimum and the
# backend selection below. Warning policy, -fno-exceptions/-fno-rtti, the missing-MCU suppression and the
# expected backend count are applied to microHAL's own tests and examples at the end of this file.

# Backend selection.
#
# A vendor-validation build compiles against one vendor's real SDK headers. Compiling a foreign
# vendor's backend in that same translation unit is not just wasteful, it is actively unsafe:
# vendor SDKs claim generic macro names (STM32's CMSIS defines GPIOA, for example), so a foreign
# backend's feature-detection can be triggered by the wrong SDK. Vendor-validation builds therefore
# default to only the backends that match the provider under test.
set(_microhal_all_backends STM32_HAL STM32_LL KINETIS_ESPRESSO ZEPHYR NUTTX NORDIC_NRFX MOCK)
set(_microhal_selected_backends "${MICROHAL_BACKENDS}")

if(_microhal_selected_backends STREQUAL "" AND MICROHAL_VENDOR_VALIDATION)
  if(MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "STM32")
    set(_microhal_selected_backends STM32_HAL STM32_LL MOCK)
  elseif(MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "ZEPHYR")
    set(_microhal_selected_backends ZEPHYR MOCK)
  elseif(MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "NORDIC")
    set(_microhal_selected_backends NORDIC_NRFX MOCK)
  elseif(MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "NUTTX")
    set(_microhal_selected_backends NUTTX MOCK)
  endif()
endif()

if(NOT _microhal_selected_backends STREQUAL "")
  foreach(_microhal_backend IN LISTS _microhal_selected_backends)
    list(FIND _microhal_all_backends "${_microhal_backend}" _microhal_backend_index)
    if(_microhal_backend_index EQUAL -1)
      message(FATAL_ERROR
        "MICROHAL_BACKENDS entry '${_microhal_backend}' is not one of: ${_microhal_all_backends}")
    endif()
  endforeach()

  target_compile_definitions(microhal INTERFACE MICROHAL_BACKENDS_EXPLICIT=1)
  foreach(_microhal_backend IN LISTS _microhal_selected_backends)
    target_compile_definitions(microhal INTERFACE MICROHAL_ENABLE_${_microhal_backend}=1)
  endforeach()
endif()

# Number of backends visible to the compiled tests, so they can assert the registry size.
if(_microhal_selected_backends STREQUAL "")
  list(LENGTH _microhal_all_backends _microhal_backend_count)
else()
  list(LENGTH _microhal_selected_backends _microhal_backend_count)
endif()

# True when every named backend is compiled into this build (an empty selection means all of them).
function(_microhal_backends_available out_var)
  set(_available TRUE)
  if(NOT _microhal_selected_backends STREQUAL "")
    foreach(_backend IN LISTS ARGN)
      if(NOT "${_backend}" IN_LIST _microhal_selected_backends)
        set(_available FALSE)
      endif()
    endforeach()
  endif()
  set(${out_var} ${_available} PARENT_SCOPE)
endfunction()

if(MICROHAL_VENDOR_VALIDATION)
  if(MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "STM32")
    set(_microhal_supported_stm32_families
      STM32C0
      STM32F0
      STM32F1
      STM32F2
      STM32F3
      STM32F4
      STM32F7
      STM32G0
      STM32G4
      STM32H5
      STM32H7
      STM32H7RS
      STM32L0
      STM32L1
      STM32L4
      STM32L5
      STM32N6
      STM32U0
      STM32U3
      STM32U5
      STM32WB)
    list(FIND _microhal_supported_stm32_families "${MICROHAL_VENDOR_VALIDATION_STM32_FAMILY}" _microhal_family_index)
    if(_microhal_family_index EQUAL -1)
      message(FATAL_ERROR
        "MICROHAL_VENDOR_VALIDATION_STM32_FAMILY must be one of: ${_microhal_supported_stm32_families}")
    endif()

    set(_microhal_stm32_family_suffix "")
    if(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32C0")
      set(_microhal_stm32_family_suffix "c0")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32F0")
      set(_microhal_stm32_family_suffix "f0")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32F1")
      set(_microhal_stm32_family_suffix "f1")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32F2")
      set(_microhal_stm32_family_suffix "f2")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32F3")
      set(_microhal_stm32_family_suffix "f3")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32F4")
      set(_microhal_stm32_family_suffix "f4")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32F7")
      set(_microhal_stm32_family_suffix "f7")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32G0")
      set(_microhal_stm32_family_suffix "g0")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32G4")
      set(_microhal_stm32_family_suffix "g4")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32H5")
      set(_microhal_stm32_family_suffix "h5")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32H7")
      set(_microhal_stm32_family_suffix "h7")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32H7RS")
      set(_microhal_stm32_family_suffix "h7rs")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32L0")
      set(_microhal_stm32_family_suffix "l0")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32L1")
      set(_microhal_stm32_family_suffix "l1")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32L4")
      set(_microhal_stm32_family_suffix "l4")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32L5")
      set(_microhal_stm32_family_suffix "l5")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32N6")
      set(_microhal_stm32_family_suffix "n6")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32U0")
      set(_microhal_stm32_family_suffix "u0")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32U3")
      set(_microhal_stm32_family_suffix "u3")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32U5")
      set(_microhal_stm32_family_suffix "u5")
    elseif(MICROHAL_VENDOR_VALIDATION_STM32_FAMILY STREQUAL "STM32WB")
      set(_microhal_stm32_family_suffix "wb")
    endif()

    if(MICROHAL_VENDOR_VALIDATION_STM32_DEVICE STREQUAL "")
      message(FATAL_ERROR
        "MICROHAL_VENDOR_VALIDATION=ON with MICROHAL_VENDOR_VALIDATION_PROVIDER=STM32 requires MICROHAL_VENDOR_VALIDATION_STM32_DEVICE to name a concrete STM32 part macro such as STM32F407xx or STM32C011xx")
    endif()

    if(MICROHAL_VENDOR_VALIDATION_STM32_INCLUDE_DIRS STREQUAL "" AND NOT MICROHAL_VENDOR_VALIDATION_STM32_SUPPORT_ROOT STREQUAL "")
      set(_microhal_stm32_header_prefix "stm32${_microhal_stm32_family_suffix}xx")
      set(_microhal_stm32_hal_inc_dir
        "${MICROHAL_VENDOR_VALIDATION_STM32_SUPPORT_ROOT}/${_microhal_stm32_header_prefix}-hal-driver/Inc")
      set(_microhal_stm32_cmsis_inc_dir
        "${MICROHAL_VENDOR_VALIDATION_STM32_SUPPORT_ROOT}/cmsis-device-${_microhal_stm32_family_suffix}/Include")
      set(_microhal_stm32_cmsis_core_inc_dir "")
      # Prefer ST's packaged CMSIS core for STM32 vendor validation, but keep
      # the legacy upstream CMSIS_5 tree as a compatibility fallback.
      if(EXISTS "${MICROHAL_VENDOR_VALIDATION_STM32_SUPPORT_ROOT}/cmsis-core/CMSIS/Core/Include")
        set(_microhal_stm32_cmsis_core_inc_dir
          "${MICROHAL_VENDOR_VALIDATION_STM32_SUPPORT_ROOT}/cmsis-core/CMSIS/Core/Include")
      elseif(EXISTS "${MICROHAL_VENDOR_VALIDATION_STM32_SUPPORT_ROOT}/CMSIS_5/CMSIS/Core/Include")
        set(_microhal_stm32_cmsis_core_inc_dir
          "${MICROHAL_VENDOR_VALIDATION_STM32_SUPPORT_ROOT}/CMSIS_5/CMSIS/Core/Include")
      endif()
      set(_microhal_stm32_hal_conf_template
        "${_microhal_stm32_hal_inc_dir}/${_microhal_stm32_header_prefix}_hal_conf_template.h")
      set(_microhal_stm32_hal_conf_dir
        "${CMAKE_CURRENT_BINARY_DIR}/generated/stm32-hal-conf/${_microhal_stm32_header_prefix}")
      set(_microhal_stm32_hal_conf_header
        "${_microhal_stm32_hal_conf_dir}/${_microhal_stm32_header_prefix}_hal_conf.h")

      foreach(_microhal_required_path
          "${_microhal_stm32_hal_inc_dir}"
          "${_microhal_stm32_cmsis_inc_dir}"
          "${_microhal_stm32_cmsis_core_inc_dir}"
          "${_microhal_stm32_hal_conf_template}")
        if(NOT EXISTS "${_microhal_required_path}")
          message(FATAL_ERROR
            "MICROHAL STM32 vendor-validation auto-setup expected path not found: ${_microhal_required_path}")
        endif()
      endforeach()

      file(MAKE_DIRECTORY "${_microhal_stm32_hal_conf_dir}")
      configure_file("${_microhal_stm32_hal_conf_template}" "${_microhal_stm32_hal_conf_header}" COPYONLY)
      file(READ "${_microhal_stm32_hal_conf_header}" _microhal_stm32_serial_conf)
      foreach(_module ADC CRC I2C I2S IWDG RTC SAI SPI TIM UART)
        string(REGEX REPLACE "/\\*[ \t]*#define[ \t]+HAL_${_module}_MODULE_ENABLED[ \t]*\\*/"
          "#define HAL_${_module}_MODULE_ENABLED" _microhal_stm32_serial_conf "${_microhal_stm32_serial_conf}")
      endforeach()
      foreach(_serial I2C SPI UART I2S SAI ADC)
        string(REGEX REPLACE "(#define[ \t]+USE_HAL_${_serial}_REGISTER_CALLBACKS[ \t]+)0[uU]?"
          "\\11U" _microhal_stm32_serial_conf "${_microhal_stm32_serial_conf}")
      endforeach()
      file(WRITE "${_microhal_stm32_hal_conf_header}" "${_microhal_stm32_serial_conf}")

      set(MICROHAL_VENDOR_VALIDATION_STM32_INCLUDE_DIRS
        "${_microhal_stm32_hal_conf_dir};${_microhal_stm32_hal_inc_dir};${_microhal_stm32_cmsis_inc_dir};${_microhal_stm32_cmsis_core_inc_dir}")
    endif()

    if(MICROHAL_VENDOR_VALIDATION_STM32_INCLUDE_DIRS STREQUAL "")
      message(FATAL_ERROR
        "MICROHAL_VENDOR_VALIDATION=ON with MICROHAL_VENDOR_VALIDATION_PROVIDER=STM32 requires either MICROHAL_VENDOR_VALIDATION_STM32_INCLUDE_DIRS or MICROHAL_VENDOR_VALIDATION_STM32_SUPPORT_ROOT to locate the STM32 SDK headers")
    endif()

    target_compile_definitions(microhal INTERFACE
      USE_HAL_DRIVER
      USE_FULL_LL_DRIVER
      "${MICROHAL_VENDOR_VALIDATION_STM32_FAMILY}"
      "${MICROHAL_VENDOR_VALIDATION_STM32_DEVICE}")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      target_compile_options(microhal INTERFACE -fpermissive)
    endif()
    foreach(_microhal_stm32_include_dir IN LISTS MICROHAL_VENDOR_VALIDATION_STM32_INCLUDE_DIRS)
      target_include_directories(microhal SYSTEM INTERFACE
        $<BUILD_INTERFACE:${_microhal_stm32_include_dir}>)
    endforeach()
  elseif(MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "ZEPHYR")
    if(MICROHAL_VENDOR_VALIDATION_ZEPHYR_INCLUDE_DIRS STREQUAL "")
      message(FATAL_ERROR
        "MICROHAL_VENDOR_VALIDATION=ON with MICROHAL_VENDOR_VALIDATION_PROVIDER=ZEPHYR requires MICROHAL_VENDOR_VALIDATION_ZEPHYR_INCLUDE_DIRS to point at the Zephyr source and generated headers")
    endif()

    if(NOT MICROHAL_VENDOR_VALIDATION_ZEPHYR_DEFINITIONS STREQUAL "")
      target_compile_definitions(microhal INTERFACE ${MICROHAL_VENDOR_VALIDATION_ZEPHYR_DEFINITIONS})
    endif()
    foreach(_microhal_zephyr_include_dir IN LISTS MICROHAL_VENDOR_VALIDATION_ZEPHYR_INCLUDE_DIRS)
      target_include_directories(microhal INTERFACE
        $<BUILD_INTERFACE:${_microhal_zephyr_include_dir}>)
    endforeach()
  elseif(MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "NORDIC")
    if(MICROHAL_VENDOR_VALIDATION_NORDIC_INCLUDE_DIRS STREQUAL "" AND NOT MICROHAL_VENDOR_VALIDATION_NORDIC_SUPPORT_ROOT STREQUAL "")
      set(_microhal_nordic_candidate_roots
        "${MICROHAL_VENDOR_VALIDATION_NORDIC_SUPPORT_ROOT}"
        "${MICROHAL_VENDOR_VALIDATION_NORDIC_SUPPORT_ROOT}/v2.0.1"
        "${MICROHAL_VENDOR_VALIDATION_NORDIC_SUPPORT_ROOT}/v2.0.0"
        "${MICROHAL_VENDOR_VALIDATION_NORDIC_SUPPORT_ROOT}/nrf-bm/v2.0.1"
        "${MICROHAL_VENDOR_VALIDATION_NORDIC_SUPPORT_ROOT}/nrf-bm/v2.0.0")
      set(_microhal_nordic_resolved_root "")
      foreach(_microhal_nordic_candidate_root IN LISTS _microhal_nordic_candidate_roots)
        if(EXISTS "${_microhal_nordic_candidate_root}/modules/hal/nordic/nrfx/nrfx.h")
          set(_microhal_nordic_resolved_root "${_microhal_nordic_candidate_root}")
          break()
        endif()
      endforeach()

      if(NOT _microhal_nordic_resolved_root STREQUAL "")
        set(_microhal_nordic_nrfx_root "${_microhal_nordic_resolved_root}/modules/hal/nordic/nrfx")
        set(_microhal_nordic_cmsis_root "")
        if(EXISTS "${_microhal_nordic_resolved_root}/modules/hal/cmsis_6/CMSIS/Core/Include")
          set(_microhal_nordic_cmsis_root "${_microhal_nordic_resolved_root}/modules/hal/cmsis_6/CMSIS/Core/Include")
        elseif(EXISTS "${_microhal_nordic_resolved_root}/modules/hal/cmsis/CMSIS/Core/Include")
          set(_microhal_nordic_cmsis_root "${_microhal_nordic_resolved_root}/modules/hal/cmsis/CMSIS/Core/Include")
        endif()

        set(_microhal_nordic_template_header "nrfx_templates_config.h")
        if(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(^|;)NRF52840_XXAA(;|$)")
          set(_microhal_nordic_template_header "nrfx_config_nrf52840.h")
        elseif(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(^|;)NRF5340_XXAA_APPLICATION(;|$)")
          set(_microhal_nordic_template_header "nrfx_config_nrf5340_application.h")
        elseif(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(^|;)NRF5340_XXAA_NETWORK(;|$)")
          set(_microhal_nordic_template_header "nrfx_config_nrf5340_network.h")
        elseif(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(^|;)NRF54H20_XXAA(;|$)")
          set(_microhal_nordic_template_header "nrfx_config_nrf54h20_application.h")
        elseif(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(^|;)NRF54L15_XXAA(;|$)")
          set(_microhal_nordic_template_header "nrfx_config_nrf54l15_application.h")
        endif()

        set(_microhal_nordic_cmsis_core_header "core_cm4.h")
        if(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(NRF5340_XXAA_(APPLICATION|NETWORK)|NRF54H20_XXAA|NRF54L15_XXAA)")
          set(_microhal_nordic_cmsis_core_header "core_cm33.h")
        endif()

        foreach(_microhal_required_path
            "${_microhal_nordic_nrfx_root}/nrfx.h"
            "${_microhal_nordic_nrfx_root}/drivers/include/nrfx_uarte.h"
            "${_microhal_nordic_nrfx_root}/bsp/stable/mdk/nrf.h"
            "${_microhal_nordic_nrfx_root}/bsp/stable/templates/${_microhal_nordic_template_header}"
            "${_microhal_nordic_cmsis_root}/${_microhal_nordic_cmsis_core_header}")
          if(NOT EXISTS "${_microhal_required_path}")
            message(FATAL_ERROR
              "MICROHAL Nordic vendor-validation auto-setup expected path not found: ${_microhal_required_path}")
          endif()
        endforeach()

        set(_microhal_nordic_generated_config_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/nordic-nrfx")
        file(MAKE_DIRECTORY "${_microhal_nordic_generated_config_dir}")
        file(WRITE "${_microhal_nordic_generated_config_dir}/nrfx_config.h"
          "#pragma once\n#ifndef NRFX_CONFIG_H__\n#define NRFX_CONFIG_H__\n#endif\n#include <${_microhal_nordic_template_header}>\n")

        set(MICROHAL_VENDOR_VALIDATION_NORDIC_INCLUDE_DIRS
          "${_microhal_nordic_generated_config_dir};${_microhal_nordic_nrfx_root};${_microhal_nordic_nrfx_root}/drivers/include;${_microhal_nordic_nrfx_root}/hal;${_microhal_nordic_nrfx_root}/haly;${_microhal_nordic_nrfx_root}/helpers;${_microhal_nordic_nrfx_root}/templates;${_microhal_nordic_nrfx_root}/bsp/stable;${_microhal_nordic_nrfx_root}/bsp/stable/mdk;${_microhal_nordic_nrfx_root}/bsp/stable/templates;${_microhal_nordic_cmsis_root}")
      endif()
    endif()

    if(MICROHAL_VENDOR_VALIDATION_NORDIC_INCLUDE_DIRS STREQUAL "")
      message(FATAL_ERROR
        "MICROHAL_VENDOR_VALIDATION=ON with MICROHAL_VENDOR_VALIDATION_PROVIDER=NORDIC requires MICROHAL_VENDOR_VALIDATION_NORDIC_INCLUDE_DIRS or MICROHAL_VENDOR_VALIDATION_NORDIC_SUPPORT_ROOT")
    endif()

    set(_microhal_nordic_definitions ${MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS})
    if(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(^|;)NRF54L15_XXAA(;|$)" AND
       NOT MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(^|;)NRF_(APPLICATION|FLPR)(;|$)")
      list(APPEND _microhal_nordic_definitions NRF_APPLICATION)
    endif()
    if(NOT _microhal_nordic_definitions STREQUAL "")
      target_compile_definitions(microhal INTERFACE ${_microhal_nordic_definitions})
    endif()
    foreach(_microhal_nordic_include_dir IN LISTS MICROHAL_VENDOR_VALIDATION_NORDIC_INCLUDE_DIRS)
      target_include_directories(microhal INTERFACE
        $<BUILD_INTERFACE:${_microhal_nordic_include_dir}>)
    endforeach()
  elseif(MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "NUTTX")
    if(MICROHAL_VENDOR_VALIDATION_NUTTX_INCLUDE_DIRS STREQUAL "")
      message(FATAL_ERROR
        "MICROHAL_VENDOR_VALIDATION=ON with MICROHAL_VENDOR_VALIDATION_PROVIDER=NUTTX requires MICROHAL_VENDOR_VALIDATION_NUTTX_INCLUDE_DIRS, including the configured NuttX headers and board include directory")
    endif()

    target_compile_definitions(microhal INTERFACE __NUTTX__=1)
    foreach(_microhal_nuttx_include_dir IN LISTS MICROHAL_VENDOR_VALIDATION_NUTTX_INCLUDE_DIRS)
      target_include_directories(microhal INTERFACE
        $<BUILD_INTERFACE:${_microhal_nuttx_include_dir}>)
    endforeach()
  else()
    message(FATAL_ERROR
      "MICROHAL_VENDOR_VALIDATION_PROVIDER must be one of: STM32, ZEPHYR, NORDIC, NUTTX")
  endif()
endif()

# ---------------------------------------------------------------------------------------------------
# Tests and examples. Both are skipped by default when microHAL is consumed as a subproject
# (see cmake/microhal-options.cmake) and are never part of the installed package.
# ---------------------------------------------------------------------------------------------------

# Nordic and NuttX vendor validation compile only the backend-agnostic targets.
set(_microhal_build_full_matrix ON)
if(MICROHAL_VENDOR_VALIDATION AND
   (MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "NORDIC" OR
    MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "NUTTX"))
  set(_microhal_build_full_matrix OFF)
endif()

# Sources that name a backend's tag cannot compile unless that backend is part of MICROHAL_BACKENDS,
# so each one is defined only when the selection covers every backend it uses.
_microhal_backends_available(_microhal_have_stm32_hal STM32_HAL)
_microhal_backends_available(_microhal_have_nuttx NUTTX)
_microhal_backends_available(_microhal_have_mock MOCK)
_microhal_backends_available(_microhal_have_smoke_backends STM32_HAL STM32_LL)
_microhal_backends_available(_microhal_have_mock_runtime_backends MOCK STM32_HAL)
_microhal_backends_available(_microhal_have_edge_case_backends MOCK ZEPHYR STM32_HAL)
_microhal_backends_available(_microhal_have_extended_backends STM32_HAL STM32_LL ZEPHYR NUTTX KINETIS_ESPRESSO)
_microhal_backends_available(_microhal_have_all_backends ${_microhal_all_backends})

if(MICROHAL_BUILD_TESTS AND _microhal_build_full_matrix)
  if(_microhal_have_smoke_backends)
    if(MICROHAL_VENDOR_VALIDATION)
      add_library(microhal_compile_time_smoke STATIC tests/compile_time_smoke.cpp)
    else()
      add_executable(microhal_compile_time_smoke tests/compile_time_smoke.cpp)
    endif()
    target_link_libraries(microhal_compile_time_smoke PRIVATE microhal::microhal)
    if(MICROHAL_VENDOR_VALIDATION AND MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "STM32")
      add_library(microhal_stm32_serial_instantiation OBJECT tests/stm32_serial_instantiation.cpp)
      target_link_libraries(microhal_stm32_serial_instantiation PRIVATE microhal::microhal)
      add_dependencies(microhal_compile_time_smoke microhal_stm32_serial_instantiation)
      if(MICROHAL_VENDOR_VALIDATION_STM32_DEVICE STREQUAL "STM32F407xx" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        add_library(microhal_stm32_overhead_probe OBJECT EXCLUDE_FROM_ALL tests/stm32_zero_overhead_probe.cpp)
        target_link_libraries(microhal_stm32_overhead_probe PRIVATE microhal::microhal)
        target_compile_options(microhal_stm32_overhead_probe PRIVATE -O2 -ffunction-sections -fno-ipa-icf -fno-lto)
        add_custom_target(microhal_stm32_zero_overhead
          COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_stm32_zero_overhead.sh"
            "${CMAKE_CXX_COMPILER}" "$<TARGET_OBJECTS:microhal_stm32_overhead_probe>"
          DEPENDS microhal_stm32_overhead_probe VERBATIM)
        add_dependencies(microhal_compile_time_smoke microhal_stm32_zero_overhead)
      endif()
    endif()
  endif()

  if(_microhal_have_extended_backends)
    add_executable(microhal_extended_peripherals tests/extended_peripherals_test.cpp)
    target_link_libraries(microhal_extended_peripherals PRIVATE microhal::microhal)
  endif()

  if(_microhal_have_edge_case_backends)
    add_executable(microhal_edge_cases tests/edge_cases_test.cpp)
    target_link_libraries(microhal_edge_cases PRIVATE microhal::microhal)
  endif()

  if(_microhal_have_all_backends)
    add_executable(microhal_multi_backend tests/multi_backend_validation.cpp)
    target_link_libraries(microhal_multi_backend PRIVATE microhal::microhal)
  endif()
endif()

if(MICROHAL_BUILD_TESTS AND
   (NOT MICROHAL_VENDOR_VALIDATION OR MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "STM32"))
  foreach(_stm32_driver stm32_adc stm32_hal_serial stm32_ll_serial)
    if(MICROHAL_VENDOR_VALIDATION AND _stm32_driver STREQUAL "stm32_ll_serial")
      continue()
    endif()
    add_library(microhal_${_stm32_driver}_instantiation OBJECT tests/${_stm32_driver}_instantiation.cpp)
    target_link_libraries(microhal_${_stm32_driver}_instantiation PRIVATE microhal::microhal)
    if(MICROHAL_VENDOR_VALIDATION AND TARGET microhal_compile_time_smoke)
      add_dependencies(microhal_compile_time_smoke microhal_${_stm32_driver}_instantiation)
    endif()
  endforeach()
endif()

if(MICROHAL_BUILD_TESTS AND MICROHAL_VENDOR_VALIDATION AND MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "STM32")
  add_library(microhal_stm32_ll_only_instantiation OBJECT
    tests/stm32_ll_serial_instantiation.cpp tests/stm32_adc_instantiation.cpp)
  target_link_libraries(microhal_stm32_ll_only_instantiation PRIVATE micro::core)
  target_include_directories(microhal_stm32_ll_only_instantiation PRIVATE include)
  target_include_directories(microhal_stm32_ll_only_instantiation SYSTEM PRIVATE
    ${MICROHAL_VENDOR_VALIDATION_STM32_INCLUDE_DIRS})
  target_compile_definitions(microhal_stm32_ll_only_instantiation PRIVATE
    MICROHAL_BACKENDS_EXPLICIT=1 MICROHAL_ENABLE_STM32_LL=1 USE_FULL_LL_DRIVER
    MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS=1
    "${MICROHAL_VENDOR_VALIDATION_STM32_FAMILY}" "${MICROHAL_VENDOR_VALIDATION_STM32_DEVICE}")
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(microhal_stm32_ll_only_instantiation PRIVATE
      -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic)
  endif()
  if(TARGET microhal_compile_time_smoke)
    add_dependencies(microhal_compile_time_smoke microhal_stm32_ll_only_instantiation)
  endif()
endif()

# Backend-agnostic: these test targets build under any MICROHAL_BACKENDS selection.
if(MICROHAL_BUILD_TESTS)
  add_executable(microhal_backend_selection tests/backend_selection_test.cpp)
  target_link_libraries(microhal_backend_selection PRIVATE microhal::microhal)

  add_executable(microhal_backend_api_contract tests/backend_api_contract_test.cpp)
  target_link_libraries(microhal_backend_api_contract PRIVATE microhal::microhal)

  add_executable(microhal_preset_capability_expectations tests/preset_capability_expectations_test.cpp)
  target_link_libraries(microhal_preset_capability_expectations PRIVATE microhal::microhal)
endif()

if(MICROHAL_BUILD_TESTS AND MICROHAL_VENDOR_VALIDATION AND MICROHAL_VENDOR_VALIDATION_PROVIDER STREQUAL "NORDIC" AND
   MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(NRF52840_XXAA|NRF5340_XXAA_APPLICATION|NRF54H20_XXAA|NRF54L15_XXAA)")
  add_library(microhal_nordic_driver_instantiation OBJECT
    tests/nordic_nrfx_instantiation.cpp tests/nordic_acquisition_instantiation.cpp
    tests/nordic_serial_instantiation.cpp tests/nordic_system_instantiation.cpp)
  target_include_directories(microhal_nordic_driver_instantiation BEFORE PRIVATE tests/nordic)
  target_link_libraries(microhal_nordic_driver_instantiation PRIVATE microhal::microhal)
  target_compile_definitions(microhal_nordic_driver_instantiation PRIVATE
    NRFX_SPIM_ENABLED=1 NRFX_SPIS_ENABLED=1 NRFX_TWIS_ENABLED=1
    NRFX_UARTE_ENABLED=1 NRFX_TIMER_ENABLED=1
    NRFX_SAADC_ENABLED=1 NRFX_PWM_ENABLED=1 NRFX_WDT_ENABLED=1
    NRFX_GPIOTE_ENABLED=1 NRFX_TWIM_ENABLED=1 NRFX_I2S_ENABLED=1 NRFX_CLOCK_ENABLED=1
    NRFX_CONFIG_API_VER_MINOR=1)
  if(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(NRF52840_XXAA|NRF5340_XXAA_APPLICATION)")
    target_compile_definitions(microhal_nordic_driver_instantiation PRIVATE
      NRFX_QSPI_ENABLED=1 NRFX_RTC_ENABLED=1 NRFX_USBD_ENABLED=1 NRFX_NVMC_ENABLED=1)
  elseif(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "NRF54L15_XXAA")
    target_compile_definitions(microhal_nordic_driver_instantiation PRIVATE NRFX_RRAMC_ENABLED=1 NRFX_GRTC_ENABLED=1)
  elseif(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "NRF54H20_XXAA")
    target_compile_definitions(microhal_nordic_driver_instantiation PRIVATE NRFX_MRAMC_ENABLED=1 NRFX_GRTC_ENABLED=1)
  endif()
  if(DEFINED _microhal_nordic_nrfx_root)
    foreach(_driver spim spis twis uarte timer saadc pwm wdt gpiote twim)
      target_sources(microhal_nordic_driver_instantiation PRIVATE
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_${_driver}.c")
    endforeach()
    if(NOT MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "NRF54H20_XXAA")
      target_sources(microhal_nordic_driver_instantiation PRIVATE
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_i2s.c"
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_clock.c")
      target_sources(microhal_nordic_driver_instantiation PRIVATE
        "${_microhal_nordic_nrfx_root}/helpers/nrfx_flag32_allocator.c")
      if(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "NRF52840_XXAA")
        target_sources(microhal_nordic_driver_instantiation PRIVATE
          "${_microhal_nordic_nrfx_root}/helpers/nrfx_gppi_ppi.c")
      else()
        target_sources(microhal_nordic_driver_instantiation PRIVATE
          "${_microhal_nordic_nrfx_root}/helpers/nrfx_gppi_dppi.c")
        if(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "NRF54L15_XXAA")
          target_sources(microhal_nordic_driver_instantiation PRIVATE
            "${_microhal_nordic_nrfx_root}/bsp/stable/soc/interconnect/nrfx_gppi_d2ppi.c")
        endif()
      endif()
    endif()
    if(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "(NRF52840_XXAA|NRF5340_XXAA_APPLICATION)")
      target_sources(microhal_nordic_driver_instantiation PRIVATE
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_qspi.c"
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_rtc.c"
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_usbd.c"
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_nvmc.c")
    elseif(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "NRF54L15_XXAA")
      target_sources(microhal_nordic_driver_instantiation PRIVATE
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_rramc.c"
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_grtc.c")
    elseif(MICROHAL_VENDOR_VALIDATION_NORDIC_DEFINITIONS MATCHES "NRF54H20_XXAA")
      target_sources(microhal_nordic_driver_instantiation PRIVATE
        "${_microhal_nordic_nrfx_root}/drivers/src/nrfx_grtc.c")
    endif()
  endif()
  add_dependencies(microhal_backend_api_contract microhal_nordic_driver_instantiation)
endif()

# Host runtime tests use recording backends and deterministic SDK fixtures.
if(MICROHAL_BUILD_TESTS AND NOT MICROHAL_VENDOR_VALIDATION)
  foreach(_peripheral I2C SPI)
    string(TOLOWER "${_peripheral}" _peripheral_lower)
    add_executable(microhal_clock_${_peripheral_lower} tests/diagnostics/clock.cpp)
    target_link_libraries(microhal_clock_${_peripheral_lower} PRIVATE micro::core)
    target_include_directories(microhal_clock_${_peripheral_lower} PRIVATE include)
    target_compile_definitions(microhal_clock_${_peripheral_lower} PRIVATE
      MICROHAL_BACKENDS_EXPLICIT=1 MICROHAL_ENABLE_MOCK=1
      MICROHAL_TEST_${_peripheral}=1 MICROHAL_TEST_CLOCK_HZ=1U)
  endforeach()
  if(_microhal_have_mock_runtime_backends)
    add_executable(microhal_mock_runtime tests/mock_runtime_test.cpp)
    target_link_libraries(microhal_mock_runtime PRIVATE microhal::microhal)
  endif()
  if(_microhal_have_mock)
    add_executable(microhal_nordic_frontend tests/nordic_frontend_test.cpp)
    target_link_libraries(microhal_nordic_frontend PRIVATE microhal::microhal)
  endif()
  add_executable(microhal_nordic_logic tests/nordic_logic_test.cpp)
  target_link_libraries(microhal_nordic_logic PRIVATE microhal::microhal)
  add_library(microhal_nordic_instantiation OBJECT tests/nordic_acquisition_instantiation.cpp
    tests/nordic_serial_instantiation.cpp tests/nordic_system_instantiation.cpp)
  target_link_libraries(microhal_nordic_instantiation PRIVATE microhal::microhal)
  add_executable(microhal_nordic_acquisition_state tests/nordic_acquisition_state_test.cpp)
  target_link_libraries(microhal_nordic_acquisition_state PRIVATE micro::core)
  target_include_directories(microhal_nordic_acquisition_state PRIVATE tests/nordic_acquisition_fakes include)
  if(MSVC)
    target_compile_options(microhal_nordic_acquisition_state PRIVATE /UNDEBUG)
  else()
    target_compile_options(microhal_nordic_acquisition_state PRIVATE -UNDEBUG)
  endif()
  foreach(_fixture serial_state system_calendar system_rtc system_grtc system_can system_dma system_rng system_usb)
    add_executable(microhal_nordic_${_fixture} tests/nordic_${_fixture}_test.cpp)
    target_link_libraries(microhal_nordic_${_fixture} PRIVATE micro::core)
    target_include_directories(microhal_nordic_${_fixture} PRIVATE include)
    target_compile_definitions(microhal_nordic_${_fixture} PRIVATE MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS=1)
    if(MSVC)
      target_compile_options(microhal_nordic_${_fixture} PRIVATE /UNDEBUG)
    else()
      target_compile_options(microhal_nordic_${_fixture} PRIVATE -UNDEBUG)
    endif()
  endforeach()
  foreach(_xipen 0 1)
    add_executable(microhal_nordic_system_qspi${_xipen} tests/nordic_system_qspi_test.cpp)
    target_link_libraries(microhal_nordic_system_qspi${_xipen} PRIVATE micro::core)
    target_include_directories(microhal_nordic_system_qspi${_xipen} PRIVATE include)
    target_compile_definitions(microhal_nordic_system_qspi${_xipen} PRIVATE
      NRF_QSPI_HAS_XIPEN=${_xipen} MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS=1)
    if(MSVC)
      target_compile_options(microhal_nordic_system_qspi${_xipen} PRIVATE /UNDEBUG)
    else()
      target_compile_options(microhal_nordic_system_qspi${_xipen} PRIVATE -UNDEBUG)
    endif()
  endforeach()
  add_executable(microhal_stm32_serial_state tests/stm32_serial_state_test.cpp)
  target_link_libraries(microhal_stm32_serial_state PRIVATE microhal::microhal)
  foreach(_stm32_fixture stm32_adc_state stm32_adc_register stm32_adc_modern_register
      stm32_hal_uart_state stm32_hal_can_state stm32_ll_serial_state stm32_ll_serial_legacy stm32_ll_serial_modern
      stm32_ll_rng stm32_hal_gpio_exti stm32_sai_driver)
    if(_stm32_fixture STREQUAL "stm32_adc_modern_register")
      add_executable(microhal_${_stm32_fixture} tests/stm32_adc_register_test.cpp)
      target_compile_definitions(microhal_${_stm32_fixture} PRIVATE MICROHAL_TEST_ADC_MODERN=1)
    elseif(_stm32_fixture STREQUAL "stm32_ll_serial_legacy")
      add_executable(microhal_${_stm32_fixture} tests/stm32_ll_serial_state_test.cpp)
      target_compile_definitions(microhal_${_stm32_fixture} PRIVATE MICROHAL_TEST_I2C_LEGACY=1)
    elseif(_stm32_fixture STREQUAL "stm32_ll_serial_modern")
      add_executable(microhal_${_stm32_fixture} tests/stm32_ll_serial_state_test.cpp)
      target_compile_definitions(microhal_${_stm32_fixture} PRIVATE MICROHAL_TEST_SPI_MODERN=1)
    else()
      add_executable(microhal_${_stm32_fixture} tests/${_stm32_fixture}_test.cpp)
    endif()
    target_link_libraries(microhal_${_stm32_fixture} PRIVATE microhal::microhal)
    if(MSVC)
      target_compile_options(microhal_${_stm32_fixture} PRIVATE /UNDEBUG)
    else()
      target_compile_options(microhal_${_stm32_fixture} PRIVATE -UNDEBUG)
    endif()
  endforeach()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # The fake TIM register blocks are mmap()ed at their fixed STM32 addresses.
    add_executable(microhal_stm32_pwm_backend tests/stm32_pwm_backend_test.cpp)
    target_link_libraries(microhal_stm32_pwm_backend PRIVATE microhal::microhal)
    target_compile_options(microhal_stm32_pwm_backend PRIVATE -UNDEBUG)
  endif()
  foreach(_variant no_sdk sdk_common irq edma dma)
    if(_variant STREQUAL "no_sdk" OR _variant STREQUAL "sdk_common")
      set(_serial_fixture_source tests/kinetis/serial_modes_no_sdk_test.cpp)
    else()
      set(_serial_fixture_source tests/kinetis/serial_modes_test.cpp)
    endif()
    add_executable(microhal_kinetis_serial_${_variant} "${_serial_fixture_source}")
    target_link_libraries(microhal_kinetis_serial_${_variant} PRIVATE micro::core)
    target_include_directories(microhal_kinetis_serial_${_variant} PRIVATE include)
    target_compile_definitions(microhal_kinetis_serial_${_variant} PRIVATE
      MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS=1)
    if(MSVC)
      target_compile_options(microhal_kinetis_serial_${_variant} PRIVATE /UNDEBUG)
    else()
      target_compile_options(microhal_kinetis_serial_${_variant} PRIVATE -UNDEBUG)
    endif()
    if(_variant STREQUAL "sdk_common")
      target_include_directories(microhal_kinetis_serial_${_variant} PRIVATE tests/kinetis/sdk_common)
    elseif(NOT _variant STREQUAL "no_sdk")
      target_include_directories(microhal_kinetis_serial_${_variant} PRIVATE tests/kinetis/sdk)
      if(_variant STREQUAL "edma" OR _variant STREQUAL "dma")
        target_include_directories(microhal_kinetis_serial_${_variant} PRIVATE tests/kinetis/sdk_${_variant})
      endif()
    endif()
  endforeach()
endif()

if(MICROHAL_BUILD_EXAMPLES AND _microhal_build_full_matrix)
  set(_microhal_contractual_examples)

  # Vendor validation supplies SDK headers only: there is no startup code, linker script or driver
  # source to link against. The examples are therefore compiled against the real headers but not linked.
  if(MICROHAL_VENDOR_VALIDATION)
    set(_microhal_example_kind OBJECT)
  else()
    set(_microhal_example_kind EXECUTABLE)
  endif()
  function(_microhal_add_example target)
    if(_microhal_example_kind STREQUAL "OBJECT")
      add_library(${target} OBJECT ${ARGN})
    else()
      add_executable(${target} ${ARGN})
    endif()
  endfunction()

  if(_microhal_have_stm32_hal)
    foreach(_example
        stm32_adc_dma:stm32_adc_dma_sampling
        stm32_pwm_motor:stm32_pwm_motor_control
        stm32_can_comm:stm32_can_communication
        stm32_flash_log:stm32_flash_data_logging
        stm32_ethernet:stm32_ethernet_frame_io
        stm32_sd:stm32_sd_block_io)
      string(REPLACE ":" ";" _example "${_example}")
      list(GET _example 0 _example_target)
      list(GET _example 1 _example_source)
      _microhal_add_example(example_${_example_target} examples/${_example_source}.cpp)
      target_link_libraries(example_${_example_target} PRIVATE microhal::microhal)
      list(APPEND _microhal_contractual_examples example_${_example_target})
    endforeach()
  endif()

  if(_microhal_have_nuttx)
    _microhal_add_example(example_nuttx_device_paths examples/nuttx_device_path_bindings.cpp)
    target_link_libraries(example_nuttx_device_paths PRIVATE microhal::microhal)
    list(APPEND _microhal_contractual_examples example_nuttx_device_paths)
  endif()

  if(NOT MICROHAL_VENDOR_VALIDATION AND _microhal_have_stm32_hal)
    add_library(microhal_example_stm32_uart_c_shim STATIC examples/stm32_uart_c_shim.cpp)
    target_include_directories(microhal_example_stm32_uart_c_shim PUBLIC
      ${CMAKE_CURRENT_SOURCE_DIR}/examples)
    target_link_libraries(microhal_example_stm32_uart_c_shim PRIVATE microhal::microhal)

    add_executable(example_stm32_uart_c_api examples/stm32_uart_c_consumer.c)
    target_link_libraries(example_stm32_uart_c_api PRIVATE microhal_example_stm32_uart_c_shim)

    add_library(microhal_example_stm32_i2c_spi_c_shim STATIC examples/stm32_i2c_spi_c_shim.cpp)
    target_include_directories(microhal_example_stm32_i2c_spi_c_shim PUBLIC
      ${CMAKE_CURRENT_SOURCE_DIR}/examples)
    target_link_libraries(microhal_example_stm32_i2c_spi_c_shim PRIVATE microhal::microhal)

    add_executable(example_stm32_i2c_spi_c_api examples/stm32_i2c_spi_c_consumer.c)
    target_link_libraries(example_stm32_i2c_spi_c_api PRIVATE microhal_example_stm32_i2c_spi_c_shim)
    list(APPEND _microhal_contractual_examples example_stm32_uart_c_api example_stm32_i2c_spi_c_api)
  endif()

  if(_microhal_contractual_examples)
    add_custom_target(microhal_contractual_examples DEPENDS ${_microhal_contractual_examples})
  endif()
endif()

# Settings that belong to microHAL's own tests and examples, never to the INTERFACE target that
# downstream projects consume: the missing-MCU suppression, the expected backend count, the strict
# language/warning profile and warnings-as-errors. -Werror is what keeps discarded [[nodiscard]]
# statuses from creeping back into the examples that are supposed to demonstrate correct error handling.
get_property(_microhal_own_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(_microhal_target IN LISTS _microhal_own_targets)
  get_target_property(_microhal_target_type ${_microhal_target} TYPE)
  if(_microhal_target_type STREQUAL "INTERFACE_LIBRARY" OR _microhal_target_type STREQUAL "UTILITY")
    continue()
  endif()

  get_target_property(_microhal_target_links ${_microhal_target} LINK_LIBRARIES)
  if(_microhal_target_links AND "microhal::microhal" IN_LIST _microhal_target_links)
    target_compile_definitions(${_microhal_target} PRIVATE
      MICROHAL_EXPECTED_BACKEND_COUNT=${_microhal_backend_count})
    if(MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS)
      target_compile_definitions(${_microhal_target} PRIVATE MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS=1)
    endif()
    if(MICROHAL_ENABLE_STRICT AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
      target_compile_options(${_microhal_target} PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
        -Wall
        -Wextra
        -Wpedantic)
    endif()
  endif()

  if(MICROHAL_WERROR AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${_microhal_target} PRIVATE -Werror)
  endif()
endforeach()

if(MICROHAL_BUILD_TESTS)
  enable_testing()
  foreach(_xipen 0 1)
    if(TARGET microhal_nordic_system_qspi${_xipen})
      add_test(NAME microhal_nordic_system_qspi${_xipen} COMMAND microhal_nordic_system_qspi${_xipen})
    endif()
  endforeach()
  foreach(_fixture serial_state system_calendar system_rtc system_grtc system_can system_dma system_rng system_usb)
    if(TARGET microhal_nordic_${_fixture})
      add_test(NAME microhal_nordic_${_fixture} COMMAND microhal_nordic_${_fixture})
    endif()
  endforeach()
  if(TARGET microhal_nordic_acquisition_state)
    add_test(NAME microhal_nordic_acquisition_state COMMAND microhal_nordic_acquisition_state)
  endif()
  if(TARGET microhal_compile_time_smoke AND NOT MICROHAL_VENDOR_VALIDATION)
    add_test(NAME microhal_compile_time_smoke COMMAND microhal_compile_time_smoke)
  endif()
  if(TARGET microhal_extended_peripherals)
    add_test(NAME microhal_extended_peripherals COMMAND microhal_extended_peripherals)
  endif()
  if(TARGET microhal_edge_cases)
    add_test(NAME microhal_edge_cases COMMAND microhal_edge_cases)
  endif()
  if(TARGET microhal_multi_backend)
    add_test(NAME microhal_multi_backend COMMAND microhal_multi_backend)
  endif()
  add_test(NAME microhal_backend_selection COMMAND microhal_backend_selection)
  add_test(NAME microhal_backend_api_contract COMMAND microhal_backend_api_contract)
  add_test(NAME microhal_preset_capability_expectations COMMAND microhal_preset_capability_expectations)
  add_test(NAME microhal_capability_claim_policy
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_capability_claim_policy.sh)

  if(NOT MICROHAL_VENDOR_VALIDATION)
    foreach(_peripheral i2c spi)
      add_test(NAME microhal_clock_${_peripheral} COMMAND microhal_clock_${_peripheral})
    endforeach()
    set(_microhal_test_cxx_standard "${CMAKE_CXX_STANDARD}")
    if(_microhal_test_cxx_standard LESS 20 OR _microhal_test_cxx_standard STREQUAL "98")
      set(_microhal_test_cxx_standard 20)
    endif()
    add_test(NAME microhal_clock_diagnostics
      COMMAND ${CMAKE_COMMAND}
        -S ${CMAKE_CURRENT_SOURCE_DIR}/tests/diagnostics
        -B ${CMAKE_CURRENT_BINARY_DIR}/tests/diagnostics
        -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        "-DMICROUTIL_INCLUDE_DIRS=$<TARGET_PROPERTY:micro::core,INTERFACE_INCLUDE_DIRECTORIES>"
        -DCMAKE_CXX_STANDARD=${_microhal_test_cxx_standard})
    if(TARGET microhal_mock_runtime)
      add_test(NAME microhal_mock_runtime COMMAND microhal_mock_runtime)
    endif()
    add_test(NAME microhal_nordic_logic COMMAND microhal_nordic_logic)
    if(TARGET microhal_nordic_frontend)
      add_test(NAME microhal_nordic_frontend COMMAND microhal_nordic_frontend)
    endif()
    add_test(NAME microhal_stm32_serial_state COMMAND microhal_stm32_serial_state)
    foreach(_stm32_fixture stm32_adc_state stm32_adc_register stm32_adc_modern_register
        stm32_hal_uart_state stm32_hal_can_state stm32_ll_serial_state stm32_ll_serial_legacy stm32_ll_serial_modern
      stm32_ll_rng stm32_hal_gpio_exti stm32_sai_driver)
      add_test(NAME microhal_${_stm32_fixture} COMMAND microhal_${_stm32_fixture})
    endforeach()
    if(TARGET microhal_stm32_pwm_backend)
      add_test(NAME microhal_stm32_pwm_backend COMMAND microhal_stm32_pwm_backend)
    endif()
    foreach(_variant no_sdk sdk_common irq edma dma)
      add_test(NAME microhal_kinetis_serial_${_variant} COMMAND microhal_kinetis_serial_${_variant})
    endforeach()
  endif()
endif()

if(MICROHAL_BUILD_TESTS AND MICROHAL_BUILD_EXAMPLES AND NOT MICROHAL_VENDOR_VALIDATION)
  if(TARGET example_stm32_uart_c_api)
    add_test(NAME example_stm32_uart_c_api COMMAND example_stm32_uart_c_api)
  endif()
  if(TARGET example_stm32_i2c_spi_c_api)
    add_test(NAME example_stm32_i2c_spi_c_api COMMAND example_stm32_i2c_spi_c_api)
  endif()
endif()

install(DIRECTORY include/microhal
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(TARGETS microhal
  EXPORT microhal-targets)

install(EXPORT microhal-targets
  FILE microhal-targets.cmake
  NAMESPACE microhal::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/microhal)

include(CMakePackageConfigHelpers)
configure_package_config_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/microhal-config.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/microhal-config.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/microhal)

write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/microhal-config-version.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion)

install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/microhal-config.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/microhal-config-version.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/microhal)

install(FILES LICENSE NOTICE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/microhal")
