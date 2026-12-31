#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

#
# Verifies that a release tag, VERSION and include/microhal/version.hpp describe the same release.
#
# Usage: scripts/check_release_metadata.sh vMAJOR.MINOR.PATCH
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

fail() {
  echo "[microHAL release] $*" >&2
  exit 1
}

if [[ $# -ne 1 ]]; then
  fail "usage: check_release_metadata.sh vMAJOR.MINOR.PATCH"
fi
tag="$1"
if [[ ! "$tag" =~ ^v([0-9]+)\.([0-9]+)\.([0-9]+)$ ]]; then
  fail "'$tag' is not a vMAJOR.MINOR.PATCH tag (pre-release suffixes are not supported)."
fi
version="${tag#v}"

file_version="$(tr -d '[:space:]' <"$root_dir/VERSION")"
if [[ "$file_version" != "$version" ]]; then
  fail "tag $tag does not match VERSION ($file_version)."
fi

header="$root_dir/include/microhal/version.hpp"
header_value() {
  awk -v name="$1" '$1 == "#define" && $2 == name { gsub(/"/, "", $3); print $3 }' "$header"
}
header_version="$(header_value MICROHAL_VERSION_MAJOR).$(header_value MICROHAL_VERSION_MINOR).$(header_value MICROHAL_VERSION_PATCH)"
header_string="$(header_value MICROHAL_VERSION_STRING)"
if [[ "$header_version" != "$version" || "$header_string" != "$version" ]]; then
  fail "include/microhal/version.hpp ($header_version, string '$header_string') does not match tag $tag."
fi

echo "[microHAL release] $tag matches VERSION and include/microhal/version.hpp."
