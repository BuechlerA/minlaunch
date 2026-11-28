# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)

BINARY = minlaunch
CFLAGS ?= -O2
LIBRARIES = -lSDL2 -lSDL2_image -lSDL2_ttf -lm

all:
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-format-truncation minlaunch.c -o $(BINARY) $(LDFLAGS) $(LIBRARIES)

clean:
	rm -f $(BINARY)
