#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Starts an installed minlaunch. Called from the start_es.sh copy made by prepare.sh.
. /etc/profile

APP=/storage/.config/minlaunch/app
export SDL_VIDEO_WAYLAND_WMCLASS="minlaunch"
export MINLAUNCH_CONFIRM="$(get_setting minlaunch.confirm)"
[ -z "${MINLAUNCH_CONFIRM}" ] && export MINLAUNCH_CONFIRM="east"
export MINLAUNCH_FONT_DIR="${APP}/share" MINLAUNCH_FONT="${APP}/share/font.ttf" \
       MINLAUNCH_CONSOLES="${APP}/share/consoles" MINLAUNCH_DEFAULTS="${APP}/share/defaults.cfg" \
       MINLAUNCH_RA_OVERRIDES="${APP}/share/retroarch-overrides.cfg" \
       MINLAUNCH_SWITCH_CMD="${APP}/minlaunch-switch emulationstation"
[ -x /run/minlaunch/runemu.sh ] && export MINLAUNCH_RUNEMU=/run/minlaunch/runemu.sh

### RetroArch's PPSSPP core reads PPSSPP's assets from the BIOS folder
if [ ! -e /storage/roms/bios/PPSSPP/ppge_atlas.zim ] && [ -d /usr/config/ppsspp/assets ]; then
  mkdir -p /storage/roms/bios/PPSSPP
  cp -rn /usr/config/ppsspp/assets/. /storage/roms/bios/PPSSPP/
fi

set_kill set "minlaunch"
exec "${APP}/bin/minlaunch"
