#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Builds a fake /storage layout, drives minlaunch off-screen with scripted
# button presses, and checks the launch commands it would run.
# Usage: run-tests.sh <minlaunch binary> <output dir>
set -euo pipefail

HERE="$(dirname "$(realpath "$0")")"
if [ -d "${HERE}/../config" ]; then ROOT="${HERE}/.."; else ROOT="${HERE}/../.."; fi
BIN="$(realpath "$1")"
OUT="$(realpath -m "$2")"
T="$(mktemp -d)"
trap 'rm -rf "${T}"' EXIT
mkdir -p "${OUT}"

ROMS="${T}/roms"
mkdir -p "${ROMS}"/{gb,gba,snes,psx,psp,n64,savestates/gba,savestates/psp} "${T}/modules" "${T}/music" "${T}/home" "${T}/power/battery"

cat >"${T}/es_systems.cfg" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<systemList>
  <system>
    <name>gb</name><fullname>Nintendo Game Boy</fullname>
    <path>${ROMS}/gb</path><extension>.gb .GB .zip .ZIP</extension>
    <command>/usr/bin/runemu.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR% --controllers="%CONTROLLERSCONFIG%"</command>
    <emulators><emulator name="retroarch"><cores><core default="true">gambatte</core><core>sameboy</core></cores></emulator></emulators>
  </system>
  <system>
    <name>gba</name><fullname>Nintendo Game Boy Advance</fullname>
    <path>${ROMS}/gba</path><extension>.gba .GBA .zip .ZIP</extension>
    <command>/usr/bin/runemu.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR% --controllers="%CONTROLLERSCONFIG%"</command>
    <emulators><emulator name="retroarch"><cores><core>gpsp</core><core default="true">mgba</core></cores></emulator></emulators>
  </system>
  <system>
    <name>snes</name><fullname>Super Nintendo</fullname>
    <path>${ROMS}/snes</path><extension>.sfc .smc .zip</extension>
    <command>/usr/bin/runemu.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR% --controllers="%CONTROLLERSCONFIG%"</command>
    <emulators><emulator name="retroarch"><cores><core default="true">snes9x</core></cores></emulator></emulators>
  </system>
  <system>
    <name>psx</name><fullname>Sony PlayStation</fullname>
    <path>${ROMS}/psx</path><extension>.cue .bin .chd .m3u</extension>
    <command>/usr/bin/runemu.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR% --controllers="%CONTROLLERSCONFIG%"</command>
    <emulators><emulator name="retroarch"><cores><core default="true">pcsx_rearmed</core></cores></emulator>
      <emulator name="duckstation"><cores><core>duckstation-sa</core></cores></emulator></emulators>
  </system>
  <system>
    <name>psp</name><fullname>PlayStation Portable</fullname>
    <path>${ROMS}/psp</path><extension>.iso .cso .pbp .chd</extension>
    <command>/usr/bin/runemu.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR% --controllers="%CONTROLLERSCONFIG%"</command>
    <emulators><emulator name="ppsspp"><cores><core default="true">ppsspp-sa</core></cores></emulator>
      <emulator name="retroarch"><cores><core>ppsspp</core></cores></emulator></emulators>
  </system>
  <system>
    <name>n64</name><fullname>Nintendo 64</fullname>
    <path>${ROMS}/n64</path><extension>.z64 .n64</extension>
    <command>/usr/bin/runemu.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR%</command>
    <emulators><emulator name="retroarch"><cores><core default="true">mupen64plus_next</core></cores></emulator></emulators>
  </system>
  <system>
    <name>music</name><fullname>Music Player</fullname>
    <path>${T}/music</path><extension>.m3u .sh</extension>
    <command>/usr/bin/runemu.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR% --controllers="%CONTROLLERSCONFIG%"</command>
    <emulators><emulator name="gmu"><cores><core default="true">gmu</core></cores></emulator></emulators>
  </system>
  <system>
    <name>tools</name><fullname>Tools</fullname>
    <path>${T}/modules</path><extension>.sh</extension>
    <command>/usr/bin/run %ROM%</command>
  </system>
</systemList>
EOF

touch "${ROMS}/gb/Tetris (World) (Rev 1).gb" "${ROMS}/gb/Kirby's Dream Land (USA, Europe).gb" \
      "${ROMS}/gb/Link's Awakening (USA).gb" "${ROMS}/gb/Link's Awakening (Europe).gb" \
      "${ROMS}/gb/.hidden.gb" "${ROMS}/gb/readme.txt"
mkdir -p "${ROMS}/gb/images" && touch "${ROMS}/gb/images/Tetris.gb"
touch "${ROMS}/gba/Advance Wars (USA).gba" "${ROMS}/gba/Golden Sun (USA, Europe).gba" \
      "${ROMS}/gba/Metroid Fusion (USA).gba" "${ROMS}/gba/Mother 3 (Japan) [T-En by Tomato v1.1].gba" \
      "${ROMS}/gba/Pokemon - Emerald Version (USA, Europe).gba" "${ROMS}/gba/Zelda - The Minish Cap (USA).gba" \
      "${ROMS}/gba/Castlevania - Aria of Sorrow (USA).gba" "${ROMS}/gba/F-Zero - Maximum Velocity (USA).gba" \
      "${ROMS}/gba/Final Fantasy Tactics Advance (USA).gba" "${ROMS}/gba/Kirby & The Amazing Mirror (USA).gba" \
      "${ROMS}/gba/Mario & Luigi - Superstar Saga (USA).gba" "${ROMS}/gba/WarioWare, Inc. - Mega Microgame\$! (USA).gba"
mkdir -p "${ROMS}/gba/Hacks" && touch "${ROMS}/gba/Hacks/Fire Red Omega.gba"
touch "${ROMS}/savestates/gba/Golden Sun (USA, Europe).state.auto"
touch "${ROMS}/snes/Super Metroid (Japan, USA) (En,Ja).sfc" "${ROMS}/snes/Chrono Trigger (USA).sfc"
printf 'FILE "Crash Bandicoot (USA).bin" BINARY\n  TRACK 01 MODE2/2352\n' >"${ROMS}/psx/Crash Bandicoot (USA).cue"
touch "${ROMS}/psx/Crash Bandicoot (USA).bin"
mkdir -p "${ROMS}/psx/Final Fantasy VII (USA)"
printf 'Final Fantasy VII (USA) (Disc 1).chd\nFinal Fantasy VII (USA) (Disc 2).chd\n' >"${ROMS}/psx/Final Fantasy VII (USA)/Final Fantasy VII (USA).m3u"
touch "${ROMS}/psx/Final Fantasy VII (USA)/Final Fantasy VII (USA) (Disc 1).chd" "${ROMS}/psx/Final Fantasy VII (USA)/Final Fantasy VII (USA) (Disc 2).chd"
touch "${ROMS}/psp/Daxter (USA).cso" "${ROMS}/psp/Patapon (USA).iso"
mkdir -p "${ROMS}/psp/PSP/SAVEDATA/UCUS98634" && touch "${ROMS}/psp/PSP/SAVEDATA/UCUS98634/PARAM.SFO" "${ROMS}/psp/PSP/SAVEDATA/UCUS98634/ICON0.PNG"
touch "${ROMS}/savestates/psp/Daxter (USA).state.auto"
ln -s /usr/bin/start_gmu.sh "${T}/music/Start Music Player.sh"
touch "${T}/modules/Start PPSSPP.sh" "${T}/modules/Network Info.sh" "${T}/modules/Switch to Minimal UI.sh"
# n64 has no games, so it must not be listed

printf 'Battery\n' >"${T}/power/battery/type"
printf '72\n' >"${T}/power/battery/capacity"
printf 'Discharging\n' >"${T}/power/battery/status"
printf 'psx.emulator=duckstation\npsx.core=duckstation-sa\n' >"${T}/system.cfg"
printf 'menu_driver = "rgui"\n' >"${T}/overrides.cfg"

export MINLAUNCH_ES_SYSTEMS="${T}/es_systems.cfg" MINLAUNCH_HOME="${T}/home" \
       MINLAUNCH_SYSTEM_CFG="${T}/system.cfg" MINLAUNCH_SAVESTATES="${ROMS}/savestates" \
       MINLAUNCH_POWER_SUPPLY="${T}/power" MINLAUNCH_RA_OVERRIDES="${T}/overrides.cfg" \
       MINLAUNCH_DEFAULTS="${ROOT}/config/defaults.cfg" \
       MINLAUNCH_FONT_DIR="${MINLAUNCH_FONT_DIR:-${ROOT}/fonts}" MINLAUNCH_CLOCK=9:41 \
       MINLAUNCH_RA_TMP="${T}/ra.cfg" MINLAUNCH_SWITCH_CMD="/usr/bin/minlaunch-switch emulationstation"

fail=0
check() { # check <description> <haystack> <needle>
  if grep -qF -- "$3" <<<"$2"; then echo "ok   - $1"; else echo "FAIL - $1"; echo "       wanted: $3"; fail=1; fi
}
nocheck() {
  if grep -qF -- "$3" <<<"$2"; then echo "FAIL - $1"; echo "       unwanted: $3"; fail=1; else echo "ok   - $1"; fi
}

# 1. Root: systems with games only, sorted, Tools last. 2. GBA list. 3. resume hint.
r=$("${BIN}" --script "shot:${OUT}/1-root.bmp,down,a,shot:${OUT}/2-gba.bmp,down,down,down,down,shot:${OUT}/3-gba-resume.bmp,x" 2>&1)
check "resume launches with auto-load" "${r}" "LAUNCH [resume] /usr/bin/runemu.sh '${ROMS}/gba/Golden Sun (USA, Europe).gba' -Pgba --core=mgba --emulator=retroarch"
check "ra append enables auto-load on resume" "$(cat "${T}/ra.cfg")" 'savestate_auto_load = "true"'
check "ra append carries overrides" "$(cat "${T}/ra.cfg")" 'menu_driver = "rgui"'

# 4. Recently Played now exists and is first.
r=$("${BIN}" --script "shot:${OUT}/4-root-recents.bmp,a,a" 2>&1)
check "recent game relaunches fresh" "${r}" "LAUNCH /usr/bin/runemu.sh '${ROMS}/gba/Golden Sun (USA, Europe).gba'"
check "fresh launch disables auto-load" "$(cat "${T}/ra.cfg")" 'savestate_auto_load = "false"'

# 5. GB list: cleaned names, duplicates keep full names, hidden/non-rom/media files skipped.
r=$("${BIN}" --script "down,a,shot:${OUT}/5-gb.bmp,down,a" 2>&1)
check "duplicate names fall back to file names" "${r}" "s Awakening (Europe).gb' -Pgb"
check "gb default core" "${r}" "--core=gambatte --emulator=retroarch"

# 6. PSX: cue hides bin, m3u folder shows as one game, per-system emulator override applies.
r=$("${BIN}" --script "down,down,down,down,a,shot:${OUT}/6-psx.bmp,a,down,a" 2>&1)
check "cue sheet launches" "${r}" "'${ROMS}/psx/Crash Bandicoot (USA).cue' -Ppsx --core=duckstation-sa --emulator=duckstation"
check "multi-disc folder launches its m3u" "${r}" "'${ROMS}/psx/Final Fantasy VII (USA)/Final Fantasy VII (USA).m3u'"

# 7. Tools: scripts plus the switch back to EmulationStation.
r=$("${BIN}" --script "up,a,shot:${OUT}/7-tools.bmp,up,a" 2>&1)
check "switch action runs" "${r}" "ACTION /usr/bin/minlaunch-switch emulationstation"
r=$("${BIN}" --script "up,a,down,down,a" 2>&1)
nocheck "own switch-back script is hidden" "${r}" "Switch to Minimal UI"

# 8. L1/R1 letter jumps in a long list.
r=$("${BIN}" --script "down,down,a,r1,r1,shot:${OUT}/8-gba-jump.bmp,a" 2>&1)
check "R1 jumps by letter" "${r}" "F-Zero - Maximum Velocity (USA).gba"

# Quoting: a name with a single quote survives the shell.
check "single quotes are escaped" "$("${BIN}" --script "down,a,a" 2>&1)" "Kirby'\\''s Dream Land"

# 9. PSP: RetroArch's PPSSPP core by default, so resume works; the PSP save folder is hidden.
r=$("${BIN}" --script "down,down,down,a,shot:${OUT}/9-psp.bmp,x" 2>&1)
check "psp resumes through retroarch" "${r}" "LAUNCH [resume] /usr/bin/runemu.sh '${ROMS}/psp/Daxter (USA).cso' -Ppsp --core=ppsspp --emulator=retroarch"
r=$("${BIN}" --script "down,down,down,a,up,a" 2>&1)
check "psp save folder is hidden" "${r}" "LAUNCH /usr/bin/runemu.sh '${ROMS}/psp/Patapon (USA).iso'"
printf 'psp.emulator=ppsspp\n' >"${T}/system-sa.cfg"
r=$(MINLAUNCH_SYSTEM_CFG="${T}/system-sa.cfg" "${BIN}" --script "down,down,down,a,a" 2>&1)
check "system.cfg choice beats minlaunch default" "${r}" "-Ppsp --core=ppsspp-sa --emulator=ppsspp"

# 10. A system holding only ROCKNIX's built-in shortcut stays out of the main list; the shortcut is in Tools.
r=$("${BIN}" --script "up,a,shot:${OUT}/10-tools-shortcuts.bmp,down,a" 2>&1)
check "built-in shortcut runs from Tools" "${r}" "LAUNCH /usr/bin/runemu.sh '${T}/music/Start Music Player.sh' -Pmusic"
nocheck "built-in shortcut is not a recent game" "$(cat "${T}/home/recent.txt")" "Start Music Player"

# 11. Installed without the image patch: launches go through minlaunch's own copy of runemu.sh.
r=$(MINLAUNCH_RUNEMU=/storage/.config/minlaunch/run/runemu.sh "${BIN}" --script "down,a,a" 2>&1)
check "runemu copy replaces the stock path" "${r}" "LAUNCH /storage/.config/minlaunch/run/runemu.sh '${ROMS}/gb/"
check "version" "$("${BIN}" --version)" "minlaunch 0."

echo "screens: $(ls "${OUT}"/*.bmp | wc -l)"
exit ${fail}
