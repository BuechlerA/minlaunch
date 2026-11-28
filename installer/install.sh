#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
#
# minlaunch installer for ROCKNIX (aarch64 handhelds, made for the Retroid Pocket 5).
# Puts minlaunch on the storage partition and makes it the frontend. Changes no system files,
# so ROCKNIX updates keep working, and Tools > Uninstall minlaunch takes it all back out.
#
# Run it from EmulationStation: copy this file into roms/ports, then start it from Ports.
# Or over SSH:  bash "Install minlaunch.sh"     (add --no-restart to stay in the current frontend)
#
# minlaunch is GPL-2.0-or-later; the files below are its build for ROCKNIX, with their licenses.
# Source: https://github.com/BuechlerA/minlaunch

VERSION="@VERSION@"
PAYLOAD_SHA256="@PAYLOAD_SHA256@"
HOME_DIR=/storage/.config/minlaunch
APP="${HOME_DIR}/app"
LOG="${HOME_DIR}/install.log"
SELF="$(readlink -f "$0")"

mkdir -p "${HOME_DIR}" || { echo "minlaunch: /storage is not writable" >&2; exit 1; }
exec > >(tee "${LOG}") 2>&1
echo "minlaunch ${VERSION} installer, $(date)"

fail() { echo "minlaunch: $*" >&2; echo "Nothing was changed."; exit 1; }

[ "$(uname -m)" = "aarch64" ] || fail "this build is for aarch64 handhelds"
grep -q '^OS_NAME="ROCKNIX"' /etc/os-release 2>/dev/null || fail "this is not ROCKNIX"
. /etc/profile

# Unpack and check the files carried below the marker line.
TMP="$(mktemp -d "${HOME_DIR}/.install.XXXXXX")" || fail "cannot write to ${HOME_DIR}"
trap 'rm -rf "${TMP}"' EXIT
line=$(awk '/^__PAYLOAD_BELOW__$/ { print NR + 1; exit }' "${SELF}")
[ -n "${line}" ] || fail "this installer is incomplete; download it again"
tail -n +"${line}" "${SELF}" | base64 -d >"${TMP}/payload.tar.gz" 2>/dev/null
echo "${PAYLOAD_SHA256}  ${TMP}/payload.tar.gz" | sha256sum -c - >/dev/null 2>&1 || fail "this installer is damaged; download it again"
tar -xzf "${TMP}/payload.tar.gz" -C "${TMP}" || fail "cannot unpack"
"${TMP}/minlaunch/bin/minlaunch" --version >/dev/null 2>&1 || fail "minlaunch does not run on this system (missing libraries?)"

# Swap in the new files.
rm -rf "${APP}.old"
[ -d "${APP}" ] && mv "${APP}" "${APP}.old"
mv "${TMP}/minlaunch" "${APP}" || { [ -d "${APP}.old" ] && mv "${APP}.old" "${APP}"; fail "cannot install into ${APP}"; }
rm -rf "${APP}.old"
"${APP}/prepare.sh" "${TMP}/check" || echo "Warning: this ROCKNIX's start_es.sh looks different; minlaunch may fall back to EmulationStation."

# Start minlaunch through the frontend service (the last service in UI_SERVICE).
for svc in ${UI_SERVICE}; do FRONTEND="${svc}"; done
FRONTEND="${FRONTEND:-essway.service}"
mkdir -p "/storage/.config/system.d/${FRONTEND}.d"
cat >"/storage/.config/system.d/${FRONTEND}.d/minlaunch.conf" <<EOF
# Added by the minlaunch installer. Remove with Tools > Uninstall minlaunch.
[Service]
ExecStart=
ExecStart=${APP}/start.sh
EOF

mkdir -p /storage/.config/modules
cp "${APP}/Switch to Minimal UI.sh" "${APP}/Uninstall minlaunch.sh" /storage/.config/modules/
set_setting ui.frontend minlaunch
systemctl daemon-reload 2>/dev/null

# An installer copied into Ports would show up as a game in minlaunch; it is not needed anymore.
case "${SELF}" in /storage/roms/ports/*) rm -f "${SELF}" ;; esac

echo "minlaunch ${VERSION} installed in ${APP}."
echo "Switch back any time with Tools > Switch to EmulationStation; remove it with Tools > Uninstall minlaunch."
if [ "$1" != "--no-restart" ]; then
  echo "Starting minlaunch..."
  systemctl --no-block restart "${FRONTEND}" 2>/dev/null
fi
exit 0
__PAYLOAD_BELOW__
