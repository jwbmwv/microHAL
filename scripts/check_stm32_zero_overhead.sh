#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

# Called by the STM32F407 matrix target with its compiler and unlinked probe object.
set -euo pipefail

compiler=${1:?expected Arm C++ compiler}
object=${2:?expected STM32 probe object}
objcopy=$("$compiler" -print-prog-name=objcopy)
objdump=$("$compiler" -print-prog-name=objdump)
work=$(mktemp -d)
trap 'rm -f "$work"/{direct,facade}.{bin,rel}; rmdir "$work"' EXIT

for probe in gpio uart polled_uart spi i2c pwm pwm16 adc timer; do
  for path in direct facade; do
    section=".text.${probe}_${path}"
    "$objcopy" -O binary -j "$section" "$object" "$work/$path.bin"
    if [[ ! -s "$work/$path.bin" ]]; then
      echo "Missing or empty STM32 probe: $section" >&2
      exit 1
    fi
    # Branch placement can change offsets. Compare relocation kinds, targets and multiplicity instead.
    "$objdump" -r -j "$section" "$object" | awk '/R_ARM_/ {print $2, $3}' | sort > "$work/$path.rel"
  done

  direct=$(wc -c < "$work/direct.bin")
  facade=$(wc -c < "$work/facade.bin")
  echo "STM32F407 $probe: facade $facade bytes, direct $direct bytes"
  if (( facade > direct )) || ! diff -u "$work/direct.rel" "$work/facade.rel"; then
    echo "STM32 $probe: facade grew or changed the referenced operations" >&2
    exit 1
  fi

  # Reject pairs that both compiled to stubs, even if their sizes match.
  case "$probe" in
    uart|polled_uart) expected=HAL_UART_Transmit ;;
    spi) expected=HAL_SPI_Transmit ;;
    i2c) expected=HAL_I2C_Master_Transmit ;;
    adc) expected=adc_detail ;;
    gpio|pwm|pwm16|timer)
      if [[ "$probe" == gpio || "$probe" == timer ]] && ! cmp -s "$work/direct.bin" "$work/facade.bin"; then
        echo "STM32 $probe: register access differs from the LL call" >&2
        exit 1
      fi
      instruction=str
      if [[ "$probe" == timer ]]; then instruction=ldr; fi
      # The PWM guard reads one shared claim byte. Require that data reference and reject helper calls.
      if [[ "$probe" == pwm || "$probe" == pwm16 ]]; then
        if [[ $(wc -l < "$work/facade.rel") != 1 ]] ||
           ! grep -Eq '^R_ARM_ABS32 [^ ]*timer_cc14compare_claims' "$work/facade.rel"; then
          echo "STM32 $probe: expected only the timer compare claim reference" >&2
          exit 1
        fi
      elif [[ -s "$work/facade.rel" ]]; then
        echo "STM32 $probe: unexpected external reference" >&2
        exit 1
      fi
      if ! "$objdump" -d -j ".text.${probe}_facade" "$object" | grep -E "[[:space:]]$instruction([.]w)?[[:space:]]" > /dev/null; then
        echo "STM32 $probe: expected inline register access without external helpers" >&2
        exit 1
      fi
      continue ;;
  esac
  if ! grep -q "$expected" "$work/facade.rel"; then
    echo "STM32 $probe: missing $expected operation" >&2
    exit 1
  fi
done
