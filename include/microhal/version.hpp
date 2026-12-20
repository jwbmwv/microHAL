// SPDX-License-Identifier: Apache-2.0
/**
 * @file version.hpp
 * @brief microHAL version macros.
 * @details The version follows Semantic Versioning; see docs/api_stability.md for what each component
 *          promises. These macros must equal the contents of the repository's VERSION file, and the
 *          CMake configure step fails when they differ.
 * @copyright Copyright (c) 2026 James Baldwin
 */

#pragma once

/// @brief Major version. Incremented for incompatible changes to the stable API.
#define MICROHAL_VERSION_MAJOR 1
/// @brief Minor version. Incremented for backward-compatible additions.
#define MICROHAL_VERSION_MINOR 0
/// @brief Patch version. Incremented for backward-compatible fixes.
#define MICROHAL_VERSION_PATCH 0
/// @brief Version as a "major.minor.patch" string literal.
#define MICROHAL_VERSION_STRING "1.0.0"
/// @brief Version as one integer, `major * 10000 + minor * 100 + patch`, for `#if` comparisons.
#define MICROHAL_VERSION_NUMBER                                                                                        \
  ((MICROHAL_VERSION_MAJOR * 10000) + (MICROHAL_VERSION_MINOR * 100) + MICROHAL_VERSION_PATCH)
