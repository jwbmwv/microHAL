#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

backend_files=(
  "$root_dir/include/microhal/backends/stm32/hal/traits.hpp"
  "$root_dir/include/microhal/backends/stm32/ll/traits.hpp"
  "$root_dir/include/microhal/backends/kinetis/espresso/traits.hpp"
  "$root_dir/include/microhal/backends/nordic/nrfx/traits.hpp"
  "$root_dir/include/microhal/backends/zephyr/traits.hpp"
  "$root_dir/include/microhal/backends/nuttx/traits.hpp"
  "$root_dir/include/microhal/backends/mock/traits.hpp"
)

peripherals=(
  gpio i2c spi qspi uart rtc flash timer adc dac can usb ethernet sd dma pwm watchdog i2s rcc crc
)

extract_struct_block() {
  local file="$1"
  local name="$2"
  # STM32 HAL and LL instantiate the same ADC facade.
  if [[ "$name" == adc && "$file" == */stm32/* ]] &&
    grep -Fq '"microhal/backends/stm32/adc_api.inc"' "$file"; then
    file="$root_dir/include/microhal/backends/stm32/adc_api.inc"
  fi
  awk -v name="$name" '
    $0 ~ "^[[:space:]]*struct " name "_api final" { in_block = 1 }
    in_block { print }
    in_block && $0 ~ /^[[:space:]]*};/ { exit }
  ' "$file"
}

extract_capability_block() {
  local file="$1"
  local name="$2"
  awk -v name="$name" '
    $0 ~ "static consteval struct " name "_capability " name "_capability[(][)] noexcept" {
      in_block = 1
    }
    in_block {
      print
      line = $0
      sub(/\/\/.*/, "", line)
      open_count = gsub(/\{/, "{", line)
      close_count = gsub(/\}/, "}", line)
      started = started || open_count > 0
      depth += open_count - close_count
      if (started && depth == 0) {
        exit
      }
    }
  ' "$file"
}

is_supported_capability() {
  local file="$1"
  local name="$2"
  local capability_block
  capability_block="$(extract_capability_block "$file" "$name")"
  if [[ -z "$capability_block" ]]; then
    return 1
  fi

  grep -q "\.supported[[:space:]]*=[[:space:]]*true" <<<"$capability_block"
}

has_placeholder_markers() {
  local block="$1"
  grep -E -q "return false;[[:space:]]*//|TODO|[Pp]laceholder|Requires .*from Config|would require|not commonly available|Configuration typically done in devicetree" <<<"$block"
}

violations=()
inspected=0

for file in "${backend_files[@]}"; do
  if [[ ! -f "$file" ]]; then
    continue
  fi

  rel_file="${file#$root_dir/}"

  for peripheral in "${peripherals[@]}"; do
    if ! is_supported_capability "$file" "$peripheral"; then
      continue
    fi

    inspected=$((inspected + 1))
    struct_block="$(extract_struct_block "$file" "$peripheral")"
    if [[ -z "$struct_block" ]]; then
      violations+=("$rel_file: supported ${peripheral} capability, but ${peripheral}_api struct is missing")
      continue
    fi

    if has_placeholder_markers "$struct_block"; then
      violations+=("$rel_file: ${peripheral}_capability.supported=true but ${peripheral}_api contains placeholder markers")
    fi
  done
done

# A check that inspects nothing is vacuous; fail loudly if the extraction patterns stop matching the headers.
if [[ $inspected -eq 0 ]]; then
  echo "[microHAL policy] No supported capability blocks were found; the extraction patterns no longer match." >&2
  exit 2
fi

if [[ ${#violations[@]} -gt 0 ]]; then
  echo "[microHAL policy] Capability claims vs placeholder implementation check failed:"
  for item in "${violations[@]}"; do
    echo "  - $item"
  done
  echo ""
  echo "Policy: if *_capability().supported is true, corresponding *_api should not contain obvious placeholder markers."
  exit 1
fi

echo "[microHAL policy] Capability claim placeholder check passed (${inspected} supported peripheral APIs inspected)."
