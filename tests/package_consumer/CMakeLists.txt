# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.24)

project(microhal_package_consumer LANGUAGES CXX)

option(MICROHAL_TEST_ADD_SUBDIRECTORY "Test source-tree consumption instead of find_package" OFF)
set(MICROHAL_TEST_CONSUMER_BACKENDS "" CACHE STRING
  "Backends the consumer selects for itself with target_compile_definitions (the documented find_package route)")
set(MICROHAL_TEST_EXPECTED_BACKEND_COUNT "" CACHE STRING
  "Number of backends the consumer must see when it does not select any itself (for example one baked in at install)")
set(_consumer_cxx_standard "${CMAKE_CXX_STANDARD}")

file(READ "${CMAKE_CURRENT_LIST_DIR}/../../VERSION" MICROHAL_EXPECTED_VERSION)
string(STRIP "${MICROHAL_EXPECTED_VERSION}" MICROHAL_EXPECTED_VERSION)
string(REPLACE "." ";" _expected_version_parts "${MICROHAL_EXPECTED_VERSION}")
list(GET _expected_version_parts 0 _expected_major)
list(GET _expected_version_parts 1 _expected_minor)
list(GET _expected_version_parts 2 _expected_patch)
math(EXPR MICROHAL_EXPECTED_VERSION_NUMBER "${_expected_major} * 10000 + ${_expected_minor} * 100 + ${_expected_patch}")

if(MICROHAL_TEST_ADD_SUBDIRECTORY)
  get_filename_component(_microhal_source_dir "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
  add_subdirectory(${_microhal_source_dir} microhal EXCLUDE_FROM_ALL)

  # A subproject must not build microHAL's tests or examples unless the consumer asks for them.
  get_property(_microhal_subproject_targets DIRECTORY ${_microhal_source_dir} PROPERTY BUILDSYSTEM_TARGETS)
  list(REMOVE_ITEM _microhal_subproject_targets microhal)
  if(_microhal_subproject_targets)
    message(FATAL_ERROR "microHAL defined test or example targets as a subproject: ${_microhal_subproject_targets}")
  endif()

  if(_consumer_cxx_standard MATCHES "^(20|23|26)$")
    get_directory_property(_microhal_cxx_standard DIRECTORY ${_microhal_source_dir} DEFINITION CMAKE_CXX_STANDARD)
    if(NOT _microhal_cxx_standard STREQUAL _consumer_cxx_standard)
      message(FATAL_ERROR
        "microHAL changed the requested C++${_consumer_cxx_standard} to C++${_microhal_cxx_standard}")
    endif()
  endif()
else()
  find_package(microhal ${MICROHAL_EXPECTED_VERSION} CONFIG REQUIRED)
  if(NOT microhal_VERSION STREQUAL MICROHAL_EXPECTED_VERSION)
    message(FATAL_ERROR "Expected microHAL package version ${MICROHAL_EXPECTED_VERSION}, got ${microhal_VERSION}")
  endif()
endif()

add_executable(microhal_package_consumer main.cpp)
target_link_libraries(microhal_package_consumer PRIVATE microhal::microhal)
# main.cpp reads the enabled-backend macros; the exported target must not need to provide anything else.
target_compile_definitions(microhal_package_consumer PRIVATE MICROHAL_SUPPRESS_MISSING_MCU_WARNINGS=1
  MICROHAL_TEST_EXPECTED_VERSION_NUMBER=${MICROHAL_EXPECTED_VERSION_NUMBER})
if(MICROHAL_TEST_CONSUMER_BACKENDS)
  list(LENGTH MICROHAL_TEST_CONSUMER_BACKENDS _consumer_backend_count)
  target_compile_definitions(microhal_package_consumer PRIVATE
    MICROHAL_BACKENDS_EXPLICIT=1 MICROHAL_TEST_EXPECTED_BACKEND_COUNT=${_consumer_backend_count})
  foreach(_consumer_backend IN LISTS MICROHAL_TEST_CONSUMER_BACKENDS)
    target_compile_definitions(microhal_package_consumer PRIVATE MICROHAL_ENABLE_${_consumer_backend}=1)
  endforeach()
elseif(NOT MICROHAL_TEST_EXPECTED_BACKEND_COUNT STREQUAL "")
  target_compile_definitions(microhal_package_consumer PRIVATE
    MICROHAL_TEST_EXPECTED_BACKEND_COUNT=${MICROHAL_TEST_EXPECTED_BACKEND_COUNT})
endif()
if(NOT _consumer_cxx_standard STREQUAL "")
  target_compile_definitions(microhal_package_consumer PRIVATE
    MICROHAL_TEST_CXX_STANDARD=${_consumer_cxx_standard})
endif()

enable_testing()
add_test(NAME microhal_package_consumer COMMAND microhal_package_consumer)