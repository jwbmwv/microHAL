# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_MICRO_HAL)
  find_path(MICROUTIL_INCLUDE_DIR microutil/bit_field.hpp
    HINTS ENV MICROUTIL_INCLUDE_DIR "${ZEPHYR_MICROUTIL_MODULE_DIR}/include"
    REQUIRED NO_CMAKE_FIND_ROOT_PATH)
  zephyr_compile_definitions(MICROHAL_BACKENDS_EXPLICIT=1 MICROHAL_ENABLE_ZEPHYR=1)
  zephyr_library()
  zephyr_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../include "${MICROUTIL_INCLUDE_DIR}")
  zephyr_library_sources(${CMAKE_CURRENT_SOURCE_DIR}/module_anchor.cpp)

  if(CONFIG_MICRO_HAL_SUPPRESS_MISSING_MCU_WARNINGS)
    zephyr_compile_definitions(MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS=1)
  endif()

  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    zephyr_library_compile_options(-fno-exceptions -fno-rtti)
  endif()
endif()
