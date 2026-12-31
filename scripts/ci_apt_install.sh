#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 James Baldwin
# SPDX-License-Identifier: Apache-2.0

#
# Installs Ubuntu packages on a GitHub-hosted runner: bash ./scripts/ci_apt_install.sh <package>...
#
# GitHub-hosted runner images ship third-party apt sources (packages.microsoft.com) that microHAL CI does not
# use. When one of them is unavailable, `apt-get update` fails before any microHAL code is built, so on
# GitHub-hosted runners those sources are disabled first. Self-hosted runners are left unchanged. The package
# index update is retried in both cases.
set -euo pipefail

if [[ $# -eq 0 ]]; then
  echo "usage: $0 <package>..." >&2
  exit 2
fi

if [[ "${RUNNER_ENVIRONMENT:-}" == "github-hosted" ]]; then
  shopt -s nullglob
  for source in /etc/apt/sources.list.d/*.list /etc/apt/sources.list.d/*.sources; do
    if grep -q 'packages\.microsoft\.com' "$source"; then
      echo "Disabling unused apt source ${source}"
      sudo mv "$source" "${source}.disabled"
    fi
  done
fi

attempts=3
for ((attempt = 1; ; ++attempt)); do
  if sudo apt-get update; then
    break
  fi
  if ((attempt == attempts)); then
    echo "apt-get update failed after ${attempts} attempts" >&2
    exit 1
  fi
  sleep $((attempt * 10))
done

sudo apt-get install --yes "$@"
