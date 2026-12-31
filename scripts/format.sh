#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

MODE="format"
while [[ $# -gt 0 ]]; do
    case "$1" in
        --check)
            MODE="check"
            ;;
        -h|--help)
            echo "Usage: bash scripts/format.sh [--check]"
            exit 0
            ;;
        *)
            echo "Error: unknown option '$1'." >&2
            exit 1
            ;;
    esac
    shift
done

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CLANG_FORMAT="${CLANG_FORMAT:-clang-format-18}"
if ! command -v "$CLANG_FORMAT" &>/dev/null; then
    echo "Error: $CLANG_FORMAT not found. Install clang-format-18 or set CLANG_FORMAT=<path>." >&2
    exit 1
fi

FILES=()
while IFS= read -r -d '' file; do
    FILES+=("$REPO_ROOT/$file")
done < <(git -C "$REPO_ROOT" ls-files -z -- '*.hpp' '*.cpp' '*.h' '*.c' '*.inc')

if [[ ${#FILES[@]} -eq 0 ]]; then
    echo "Error: no tracked source files found." >&2
    exit 1
fi

if [[ "$MODE" == "check" ]]; then
    "$CLANG_FORMAT" --dry-run --Werror --style=file "${FILES[@]}"
else
    "$CLANG_FORMAT" -i --style=file "${FILES[@]}"
fi
