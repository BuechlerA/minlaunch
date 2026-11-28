#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Checks that every emulator choice in minlaunch's defaults.cfg is offered by
# es_systems.cfg and, for RetroArch, that the core is installed.
# Usage: check-defaults.py <defaults.cfg> <es_systems.cfg> <libretro dir>
import os
import re
import sys

defaults, es_systems, libretro = sys.argv[1:4]

choice = {}
for line in open(defaults):
    line = line.strip()
    if not line or line.startswith("#"):
        continue
    key, _, value = line.partition("=")
    system, _, field = key.partition(".")
    choice.setdefault(system, {})[field] = value

offered = {}
text = open(es_systems).read()
for block in re.findall(r"<system>.*?</system>", text, re.S):
    name = re.search(r"<name>(.*?)</name>", block).group(1).strip()
    emulators = {}
    for emu, cores in re.findall(r'<emulator name="([^"]+)">\s*<cores>(.*?)</cores>', block, re.S):
        emulators[emu] = re.findall(r"<core[^>]*>([^<]+)</core>", cores)
    offered[name] = emulators

bad = 0
for system, c in sorted(choice.items()):
    emu, core = c.get("emulator"), c.get("core")
    problem = None
    if system not in offered:
        problem = "no such system"
    elif emu not in offered[system]:
        problem = f"emulator {emu} not offered"
    elif core not in offered[system][emu]:
        problem = f"core {core} not offered for {emu}"
    elif emu == "retroarch" and not os.path.exists(os.path.join(libretro, f"{core}_libretro.so")):
        problem = f"{core}_libretro.so not installed"
    print(f"{'FAIL' if problem else 'ok  '} - default {system}: {emu}/{core}" + (f" ({problem})" if problem else ""))
    bad |= problem is not None
sys.exit(bad)
