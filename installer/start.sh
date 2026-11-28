#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Starts the frontend for an installed minlaunch (replaces the frontend service's ExecStart).
# Runs ROCKNIX's own start_es.sh, with minlaunch started where it would start EmulationStation.
# Falls back to plain EmulationStation when EmulationStation is chosen or anything is missing.

APP=/storage/.config/minlaunch/app
RUN=/run/minlaunch
. /etc/profile

emulationstation_ui() { exec /usr/bin/start_es.sh; }

[ "$(get_setting ui.frontend)" = "emulationstation" ] && emulationstation_ui
[ -x "${APP}/bin/minlaunch" ] || emulationstation_ui
"${APP}/prepare.sh" "${RUN}" || emulationstation_ui
[ -x "${RUN}/runemu.sh" ] && export MINLAUNCH_RUNEMU="${RUN}/runemu.sh"
exec /bin/bash "${RUN}/start_es.sh"
