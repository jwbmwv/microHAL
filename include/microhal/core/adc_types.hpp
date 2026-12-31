// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

#pragma once

#ifndef MICROHAL_CORE_ADC_TYPES_HPP
#define MICROHAL_CORE_ADC_TYPES_HPP

#include <cstdint>

namespace microhal
{
/// External trigger selector values are the device's unshifted EXTSEL encoding.
enum class adc_trigger_edge : std::uint8_t
{
    software,
    rising,
    falling,
    both
};
}  // namespace microhal

#endif  // MICROHAL_CORE_ADC_TYPES_HPP
