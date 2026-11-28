#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)

# minlaunch built into the system image, or installed on /storage by the installer.
if [ -x /usr/bin/minlaunch-switch ]; then
  exec /usr/bin/minlaunch-switch minlaunch
fi
exec /storage/.config/minlaunch/app/minlaunch-switch minlaunch
