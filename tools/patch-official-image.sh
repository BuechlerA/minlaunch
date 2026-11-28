#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Adds minlaunch to an official ROCKNIX SM8250 image, without building ROCKNIX.
# Run as root on an aarch64 Linux machine:
#   sudo tools/patch-official-image.sh <official .img.gz> <retroarch-assets checkout> <output dir>
# Needs: gcc, libsdl2-dev, libsdl2-image-dev, libsdl2-ttf-dev, fonts-dejavu-core, squashfs-tools,
# mtools, parted, patch, pigz, python3.
set -euo pipefail

IN="$(realpath "$1")"
ASSETS="$(realpath "$2")"
OUT="$(realpath -m "$3")"
PKG="$(cd "$(dirname "$0")/.." && pwd)"
FONT=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf
export MTOOLS_SKIP_CHECK=1

[ "$(uname -m)" = "aarch64" ] || { echo "run this on an aarch64 machine" >&2; exit 1; }
[ "$(id -u)" = 0 ] || { echo "run this as root (keeps file owners in the system image)" >&2; exit 1; }

W="$(mktemp -d /var/tmp/minlaunch-img.XXXXXX)"
trap 'rm -rf "${W}"' EXIT
mkdir -p "${OUT}"

name="$(basename "${IN}" .img.gz)"
img="${W}/${name}-minlaunch.img"
echo "== unpack ${name}"
pigz -dc "${IN}" >"${img}"

# Offset of the first (FAT "system") partition.
start=$(parted -sm "${img}" unit B print | awk -F: '$1 == "1" { sub(/B$/, "", $2); print $2 }')
[ -n "${start}" ] || { echo "no partition 1 in ${img}" >&2; exit 1; }
fat="${img}@@${start}"
mcopy -i "${fat}" ::SYSTEM "${W}/SYSTEM"
unsquashfs -q -d "${W}/root" "${W}/SYSTEM" >/dev/null
R="${W}/root"

echo "== build minlaunch"
gcc -O2 -Wall -Wextra -Wno-format-truncation "${PKG}/src/minlaunch.c" -o "${W}/minlaunch" -lSDL2 -lSDL2_image -lSDL2_ttf -lm
strip "${W}/minlaunch"

echo "== install minlaunch"
install -D -m 0755 "${W}/minlaunch" "${R}/usr/bin/minlaunch"
install -m 0755 "${PKG}/scripts/start_minlaunch.sh" "${PKG}/scripts/minlaunch-switch" "${R}/usr/bin/"
install -D -m 0644 "${PKG}/config/retroarch-overrides.cfg" "${R}/usr/share/minlaunch/retroarch-overrides.cfg"
install -m 0644 "${PKG}/config/defaults.cfg" "${R}/usr/share/minlaunch/defaults.cfg"
install -m 0644 "${FONT}" "${R}/usr/share/minlaunch/font.ttf"
install -m 0644 "${PKG}"/fonts/Rubik-*.ttf "${R}/usr/share/minlaunch/"
install -m 0644 "${PKG}/fonts/OFL.txt" "${R}/usr/share/minlaunch/Rubik-OFL.txt"
python3 "${PKG}/scripts/make-consoles" "${PKG}/config/consoles.map" "${ASSETS}/src/xmb/monochrome" "${R}/usr/share/minlaunch/consoles"
install -m 0644 "${ASSETS}/COPYING" "${R}/usr/share/minlaunch/consoles/LICENSE-CC-BY-4.0.txt"
install -D -m 0755 "${PKG}/scripts/Switch to Minimal UI.sh" "${R}/usr/config/modules/Switch to Minimal UI.sh"

echo "== apply the start_es.sh and runemu.sh changes"
patch --no-backup-if-mismatch "${R}/usr/bin/start_es.sh" <"${PKG}/rocknix/patches/start_es.sh.patch"
patch --no-backup-if-mismatch "${R}/usr/bin/runemu.sh" <"${PKG}/rocknix/patches/runemu.sh.patch"

echo "== check minlaunch against the image's own libraries"
cat >"${W}/run-in-image" <<EOF
#!/bin/sh
exec "${R}/usr/lib/ld-linux-aarch64.so.1" --library-path "${R}/usr/lib" "${R}/usr/bin/minlaunch" "\$@"
EOF
chmod +x "${W}/run-in-image"
MINLAUNCH_FONT="${R}/usr/share/minlaunch/font.ttf" MINLAUNCH_FONT_DIR="${R}/usr/share/minlaunch" MINLAUNCH_CONSOLES="${R}/usr/share/minlaunch/consoles" "${PKG}/test/run-tests.sh" "${W}/run-in-image" "${OUT}/screens"
python3 "${PKG}/test/check-defaults.py" "${R}/usr/share/minlaunch/defaults.cfg" \
  "${R}/usr/config/emulationstation/es_systems.cfg" "${R}/usr/lib/libretro"

echo "== repack SYSTEM"
sed -i "s/^OS_BUILD=.*/OS_BUILD=\"minlaunch\"/" "${R}/etc/os-release"
mksquashfs "${R}" "${W}/SYSTEM.new" -comp zstd -Xcompression-level 19 -b 1048576 -noappend -no-progress >/dev/null
printf '%s  target/SYSTEM\n' "$(md5sum "${W}/SYSTEM.new" | cut -d' ' -f1)" >"${W}/SYSTEM.md5"
mdel -i "${fat}" ::SYSTEM ::SYSTEM.md5
mcopy -i "${fat}" "${W}/SYSTEM.new" ::SYSTEM
mcopy -i "${fat}" "${W}/SYSTEM.md5" ::SYSTEM.md5
# Zero the space the old SYSTEM used, so the image compresses as well as the original.
free=$(mdir -i "${fat}" :: | awk '/bytes free/ { gsub(/[^0-9]/, "", $0); print $0 }')
if [ -n "${free}" ] && [ "${free}" -gt 1048576 ]; then
  head -c $((free - 1048576)) /dev/zero >"${W}/zero"
  mcopy -i "${fat}" "${W}/zero" ::ZERO && mdel -i "${fat}" ::ZERO
  rm -f "${W}/zero"
fi

echo "== verify"
mcopy -n -i "${fat}" ::SYSTEM "${W}/SYSTEM.check"
cmp "${W}/SYSTEM.new" "${W}/SYSTEM.check"
unsquashfs -l "${W}/SYSTEM.check" | grep -c -E "minlaunch|Switch to Minimal UI"

echo "== compress"
pigz -c "${img}" >"${OUT}/${name}-minlaunch.img.gz"
(cd "${OUT}" && sha256sum "${name}-minlaunch.img.gz" >"${name}-minlaunch.img.gz.sha256")
chown -R --reference="$(dirname "${OUT}")" "${OUT}" 2>/dev/null || true
ls -la "${OUT}"
