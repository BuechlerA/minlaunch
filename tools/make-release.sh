#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Makes the release archive minlaunch-<version>-rocknix-aarch64.tar.gz from a ROCKNIX build of the
# minlaunch package, adding the license files, then the one-file installer from it.
#   tools/make-release.sh <built rocknix checkout> <output dir>
set -euo pipefail

HERE="$(cd "$(dirname "$0")/.." && pwd)"
RX="$(realpath "$1")"
OUT="$(realpath -m "$2")"
VERSION="$(sed -n 's/^#define MINLAUNCH_VERSION "\(.*\)"/\1/p' "${HERE}/src/minlaunch.c")"
PIN="$(sed -n 's/^PKG_VERSION="\(.*\)"/\1/p' "${HERE}/rocknix/package.mk")"
PKG="$(ls -d "${RX}"/build.*/install_pkg/minlaunch-"${PIN}" | head -1)"
DEJAVU="$(ls -d "${RX}"/build.*/build/dejavu-* | head -1)"
[ -x "${PKG}/usr/bin/minlaunch" ] || { echo "build the minlaunch package (${PIN}) in ${RX} first" >&2; exit 1; }

N="minlaunch-${VERSION}-rocknix-aarch64"
W="$(mktemp -d)"
trap 'rm -rf "${W}"' EXIT
mkdir -p "${W}/${N}" "${OUT}"
cp -a "${PKG}/usr" "${W}/${N}/"
cp "${DEJAVU}/LICENSE" "${W}/${N}/usr/share/minlaunch/DejaVu-LICENSE.txt"
cp "${HERE}/LICENSE" "${HERE}/NOTICE.md" "${W}/${N}/"
sed "s/@VERSION@/${VERSION}/g" "${HERE}/installer/README-release.txt" >"${W}/${N}/README.txt"
(cd "${W}" && tar --owner=0 --group=0 --numeric-owner --sort=name -czf "${OUT}/${N}.tar.gz" "${N}")
"${HERE}/tools/make-installer.sh" "${OUT}/${N}.tar.gz" "${OUT}/Install minlaunch.sh"
(cd "${OUT}" && sha256sum "${N}.tar.gz" "Install minlaunch.sh" >"SHA256SUMS")
ls -la "${OUT}"
