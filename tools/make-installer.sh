#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Makes the one-file installer "Install minlaunch.sh" from a release archive
# (minlaunch-<version>-rocknix-aarch64.tar.gz, the files the ROCKNIX package installs).
#   tools/make-installer.sh <release .tar.gz> <output file>
set -euo pipefail

IN="$(realpath "$1")"
OUT="$(realpath -m "$2")"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
W="$(mktemp -d)"
trap 'rm -rf "${W}"' EXIT

tar -xzf "${IN}" -C "${W}"
SRC="$(find "${W}" -mindepth 1 -maxdepth 1 -type d | head -1)"
VERSION="$(basename "${SRC}" | sed -E 's/^minlaunch-([^-]+)-.*/\1/')"
P="${W}/payload/minlaunch"
mkdir -p "${P}/bin" "${P}/share"
cp -a "${SRC}/usr/bin/minlaunch" "${SRC}/usr/bin/minlaunch-switch" "${P}/bin/"
mv "${P}/bin/minlaunch-switch" "${P}/minlaunch-switch"
cp -a "${SRC}/usr/share/minlaunch/." "${P}/share/"
cp -a "${SRC}/LICENSE" "${SRC}/NOTICE.md" "${P}/"
cp -a "${HERE}/scripts/Switch to Minimal UI.sh" "${P}/"
for f in start.sh prepare.sh start_minlaunch.sh runemu-hook.sh; do cp -a "${HERE}/installer/${f}" "${P}/"; done
cp -a "${HERE}/installer/uninstall.sh" "${P}/Uninstall minlaunch.sh"
chmod 0755 "${P}"/*.sh "${P}/minlaunch-switch" "${P}/bin/minlaunch" "${P}/Switch to Minimal UI.sh" "${P}/Uninstall minlaunch.sh"
chmod 0644 "${P}/runemu-hook.sh"
echo "${VERSION}" >"${P}/VERSION"

(cd "${W}/payload" && tar --owner=0 --group=0 --numeric-owner --sort=name -czf "${W}/payload.tar.gz" minlaunch)
SUM="$(sha256sum "${W}/payload.tar.gz" | cut -d' ' -f1)"
sed -e "s/@VERSION@/${VERSION}/" -e "s/@PAYLOAD_SHA256@/${SUM}/" "${HERE}/installer/install.sh" >"${OUT}"
base64 -w 76 "${W}/payload.tar.gz" >>"${OUT}"
chmod 0755 "${OUT}"
echo "${OUT}: minlaunch ${VERSION}, $(du -h "${OUT}" | cut -f1)"
