#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build}"
if [[ "$BUILD_DIR" != /* ]]; then
    BUILD_DIR="$REPO_ROOT/$BUILD_DIR"
fi
CLANG_TIDY="${CLANG_TIDY:-clang-tidy}"
TIDY_INCLUDE_REGEX="${TIDY_INCLUDE_REGEX:-}"

if [[ ! -f "$BUILD_DIR/compile_commands.json" ]]; then
    echo "Error: $BUILD_DIR/compile_commands.json not found. Configure a hosted preset first." >&2
    exit 1
fi
if ! command -v "$CLANG_TIDY" &>/dev/null; then
    echo "Error: $CLANG_TIDY not found. Install clang-tidy or set CLANG_TIDY=<path>." >&2
    exit 1
fi

SOURCES="$(python3 - "$REPO_ROOT" "$BUILD_DIR" "$TIDY_INCLUDE_REGEX" <<'PY'
import json
from pathlib import Path
import re
import sys

root = Path(sys.argv[1]).resolve()
build = Path(sys.argv[2]).resolve()
pattern = re.compile(sys.argv[3])
with (build / "compile_commands.json").open() as database:
    commands = json.load(database)
files = set()
for command in commands:
    file = Path(command["file"])
    if not file.is_absolute():
        file = Path(command["directory"]) / file
    file = file.resolve()
    if (root in file.parents and build not in file.parents
            and file.suffix in (".cpp", ".c") and pattern.search(str(file))):
        files.add(str(file))
if not files:
    sys.exit("Error: no repository translation units matched the compilation database.")
print("\n".join(sorted(files)))
PY
)"

status=0
while IFS= read -r file; do
    if ! "$CLANG_TIDY" -p "$BUILD_DIR" "$file" "$@"; then
        status=1
    fi
done <<< "$SOURCES"
exit "$status"
