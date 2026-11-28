#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Writes copies of this ROCKNIX's start_es.sh and runemu.sh with minlaunch's two changes, into <dir>.
# They are made from the running system's own files at every start, so ROCKNIX updates carry over.
#   prepare.sh <dir>   (exit 1 if start_es.sh could not be changed; a missing runemu.sh change only
#                       turns off resume auto-load and the trimmed in-game menu)

APP="$(cd "$(dirname "$0")" && pwd)"
OUT="$1"
mkdir -p "${OUT}"

# start_es.sh: start minlaunch instead of EmulationStation, and find its helpers in /usr/bin.
awk -v start="${APP}/start_minlaunch.sh" '
  /^emulationstation[[:space:]]/ && !done { print "exec \"" start "\""; done = 1; next }
  { gsub(/\$\(dirname \$0\)/, "/usr/bin"); print }
  END { exit done ? 0 : 1 }' /usr/bin/start_es.sh >"${OUT}/start_es.sh.new" || { rm -f "${OUT}/start_es.sh.new"; exit 1; }
mv "${OUT}/start_es.sh.new" "${OUT}/start_es.sh"

# runemu.sh: add minlaunch's RetroArch settings after ROCKNIX's own.
if awk -v hook="${APP}/runemu-hook.sh" '
  /^[[:space:]]*### If setsettings wrote data in the background/ && !done { while ((getline l < hook) > 0) print l; done = 1 }
  { print }
  END { exit done ? 0 : 1 }' /usr/bin/runemu.sh >"${OUT}/runemu.sh.new"; then
  chmod 0755 "${OUT}/runemu.sh.new"
  mv "${OUT}/runemu.sh.new" "${OUT}/runemu.sh"
else
  rm -f "${OUT}/runemu.sh.new" "${OUT}/runemu.sh"
  echo "minlaunch: this ROCKNIX's runemu.sh changed; resume auto-load and the trimmed menu are off" >&2
fi
exit 0
