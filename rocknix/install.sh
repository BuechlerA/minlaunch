#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Adds the minlaunch package to a ROCKNIX source checkout (projects/ROCKNIX/packages/ui/minlaunch)
# and applies the ROCKNIX changes it needs (start_es.sh, runemu.sh, the SM8250 package list).
#   rocknix/install.sh <rocknix checkout> [--local] [--arm64-host]
# The package downloads the minlaunch commit pinned in rocknix/package.mk from GitHub.
#   --local       build this checkout's files instead (for testing changes before they are pushed)
#   --arm64-host  also apply the fixes for building ROCKNIX on an arm64 machine
set -euo pipefail

HERE="$(cd "$(dirname "$0")/.." && pwd)"
RX="$(cd "$1" && pwd)"
shift
LOCAL=0 ARM64=0
for a in "$@"; do
  case "${a}" in
    --local) LOCAL=1 ;;
    --arm64-host) ARM64=1 ;;
    *) echo "unknown option ${a}" >&2; exit 1 ;;
  esac
done
[ -f "${RX}/projects/ROCKNIX/devices/SM8250/options" ] || { echo "not a ROCKNIX checkout: ${RX}" >&2; exit 1; }
[ -f "${HERE}/rocknix/package.mk" ] || { echo "missing ${HERE}/rocknix/package.mk" >&2; exit 1; }
PKG="${RX}/projects/ROCKNIX/packages/ui/minlaunch"

# Start from an empty package folder, keeping nothing from an earlier install.
mkdir -p "${PKG}"
find "${PKG:?}" -mindepth 1 -delete
cp -a "${HERE}/rocknix/package.mk" "${PKG}/"
if [ "${LOCAL}" = 1 ]; then
  mkdir -p "${PKG}/sources"
  cp -a "${HERE}/src" "${HERE}/config" "${HERE}/fonts" "${HERE}/scripts" "${PKG}/sources/"
  find "${PKG}/sources/src" -name minlaunch -type f -delete
  sed -i.orig -e 's/^PKG_VERSION=.*/PKG_VERSION="local"/' -e '/^PKG_SHA256=/d' -e 's/^PKG_URL=.*/PKG_URL=""/' "${PKG}/package.mk"
  rm -f "${PKG}/package.mk.orig"
  echo "using this checkout's files (--local)"
fi

apply() {
  if git -C "${RX}" apply --check "$1" 2>/dev/null; then
    git -C "${RX}" apply "$1" && echo "applied $(basename "$1")"
  elif git -C "${RX}" apply --check --reverse "$1" 2>/dev/null; then
    echo "already applied $(basename "$1")"
  else
    echo "cannot apply $(basename "$1"): the ROCKNIX files changed, merge it by hand" >&2
    exit 1
  fi
}
for p in start_es.sh runemu.sh SM8250-options; do apply "${HERE}/rocknix/patches/${p}.patch"; done
if [ "${ARM64}" = 1 ]; then apply "${HERE}/rocknix/patches/arm64-host-build.patch"; fi
echo "minlaunch installed in ${PKG}"
