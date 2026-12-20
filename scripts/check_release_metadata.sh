#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# Verifies that a release tag, the VERSION file, include/microhal/version.hpp and CHANGELOG.md describe the
# same release, and optionally writes that release's CHANGELOG section to a file for use as release notes.
#
# Usage: scripts/check_release_metadata.sh vMAJOR.MINOR.PATCH [notes-output-file]
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
tag="${1:?usage: check_release_metadata.sh vMAJOR.MINOR.PATCH [notes-output-file]}"
notes_file="${2:-}"

fail() {
  echo "[microHAL release] $*" >&2
  exit 1
}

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

changelog="$root_dir/CHANGELOG.md"
section="$(awk -v heading="## [$version] - " '
  index($0, heading) == 1 { in_section = 1; next }
  in_section && /^## / { exit }
  in_section { print }
' "$changelog")"
if ! grep -q -E "^## \[$(printf '%s' "$version" | sed 's/\./\\./g')\] - [0-9]{4}-[0-9]{2}-[0-9]{2}\$" "$changelog"; then
  fail "CHANGELOG.md has no '## [$version] - YYYY-MM-DD' heading."
fi
if [[ -z "$(tr -d '[:space:]' <<<"$section")" ]]; then
  fail "the CHANGELOG.md section for $version is empty."
fi

if [[ -n "$notes_file" ]]; then
  printf '%s\n' "$section" >"$notes_file"
fi

echo "[microHAL release] $tag matches VERSION, include/microhal/version.hpp and CHANGELOG.md."
