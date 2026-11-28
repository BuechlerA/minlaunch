# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
# Builds minlaunch for this machine and runs its tests. For the device, see rocknix/install.sh.

all:
	$(MAKE) -C src

test: all
	MINLAUNCH_FONT=$${MINLAUNCH_FONT:-/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf} test/run-tests.sh src/minlaunch out/screens

# Console art from a retroarch-assets checkout: make consoles ASSETS=/path/to/retroarch-assets
consoles:
	@test -n "$(ASSETS)" || { echo "set ASSETS to a retroarch-assets checkout"; exit 1; }
	scripts/make-consoles config/consoles.map "$(ASSETS)/src/xmb/monochrome" out/consoles
	cp "$(ASSETS)/COPYING" out/consoles/LICENSE-CC-BY-4.0.txt

clean:
	$(MAKE) -C src clean
	rm -rf out

.PHONY: all test consoles clean
