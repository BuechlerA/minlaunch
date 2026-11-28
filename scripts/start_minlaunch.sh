#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)

### Called from start_es.sh after the shared frontend setup has run.
. /etc/profile

export SDL_VIDEO_WAYLAND_WMCLASS="minlaunch"
export MINLAUNCH_CONFIRM="$(get_setting minlaunch.confirm)"
[ -z "${MINLAUNCH_CONFIRM}" ] && export MINLAUNCH_CONFIRM="east"

### RetroArch's PPSSPP core reads PPSSPP's assets from the BIOS folder
if [ ! -e /storage/roms/bios/PPSSPP/ppge_atlas.zim ] && [ -d /usr/config/ppsspp/assets ]; then
  mkdir -p /storage/roms/bios/PPSSPP
  cp -rn /usr/config/ppsspp/assets/. /storage/roms/bios/PPSSPP/
fi

set_kill set "minlaunch"
exec /usr/bin/minlaunch
