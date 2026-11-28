#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Adds minlaunch to a ROCKNIX source checkout as the package projects/ROCKNIX/packages/ui/minlaunch,
# and applies the ROCKNIX changes it needs (start_es.sh, runemu.sh, the SM8250 package list).
#   rocknix/install.sh <rocknix checkout> [--arm64-host]
# --arm64-host also applies the fixes for building ROCKNIX on an arm64 machine.
set -euo pipefail

HERE="$(cd "$(dirname "$0")/.." && pwd)"
RX="$(cd "$1" && pwd)"
[ -f "${RX}/projects/ROCKNIX/devices/SM8250/options" ] || { echo "not a ROCKNIX checkout: ${RX}" >&2; exit 1; }
PKG="${RX}/projects/ROCKNIX/packages/ui/minlaunch"

# Replace the package files with this checkout's.
for d in config fonts scripts sources; do
  [ -d "${PKG:?}/${d}" ] && find "${PKG:?}/${d}" -mindepth 1 -delete
done
mkdir -p "${PKG}/sources/test"
cp -a "${HERE}/rocknix/package.mk" "${PKG}/"
cp -a "${HERE}/config" "${HERE}/fonts" "${HERE}/scripts" "${PKG}/"
cp -a "${HERE}/src/minlaunch.c" "${HERE}/src/Makefile" "${PKG}/sources/"
cp -a "${HERE}/test/run-tests.sh" "${HERE}/test/check-defaults.py" "${PKG}/sources/test/"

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
if [ "${2:-}" = "--arm64-host" ]; then apply "${HERE}/rocknix/patches/arm64-host-build.patch"; fi
echo "minlaunch installed in ${PKG}"
