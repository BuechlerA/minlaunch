#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Removes an installed minlaunch and goes back to EmulationStation.
# Keeps minlaunch's recently played list in /storage/.config/minlaunch.
. /etc/profile

APP=/storage/.config/minlaunch/app
for svc in ${UI_SERVICE}; do FRONTEND="${svc}"; done
FRONTEND="${FRONTEND:-essway.service}"

rm -f /storage/.config/system.d/*.service.d/minlaunch.conf
rmdir /storage/.config/system.d/*.service.d 2>/dev/null
rm -f "/storage/.config/modules/Switch to Minimal UI.sh" "/storage/.config/modules/Uninstall minlaunch.sh"
set_setting ui.frontend emulationstation
rm -rf "${APP:?}" /run/minlaunch
echo "minlaunch removed"

systemctl daemon-reload 2>/dev/null
systemctl --no-block restart "${FRONTEND}" 2>/dev/null
exit 0
