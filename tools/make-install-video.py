#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
"""Records a short video of the quick install: download, copy, run, and minlaunch starting.

The browser, file manager, handheld menu and terminal are mock drawings made with cairo.
The ending is the real minlaunch, recorded frame by frame like tools/make-demo-video.py.

Needs a built ROCKNIX SM8250 tree (for es_systems.cfg and retroarch-assets), python3-cairo,
the Rubik font installed for fontconfig (Regular, Medium, Bold, Black), gcc, SDL2 dev packages and ffmpeg:
  tools/make-install-video.py <built rocknix checkout> <output .mp4>
"""
import glob
import math
import os
import shutil
import subprocess
import sys
import tempfile

import cairo

SRC = os.path.abspath(sys.argv[1])
OUT = os.path.abspath(sys.argv[2])
PKG = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMG = f"{SRC}/build.ROCKNIX-SM8250.aarch64/image/system"
ASSETS = sorted(glob.glob(f"{SRC}/build.*/build/retroarch-assets-*"))[0]
FONTS = f"{PKG}/fonts"
W, H, STRIP, FPS = 1920, 1080, 120, 60
VERSION = next(l.split('"')[1] for l in open(f"{PKG}/src/minlaunch.c") if l.startswith("#define MINLAUNCH_VERSION"))

T = tempfile.mkdtemp(prefix="minlaunch-install-video.")
segments, captions, clock = [], [], 0.0

BG, CARD, CARD2, LINE = (0.027, 0.027, 0.039), (0.09, 0.09, 0.115), (0.13, 0.13, 0.16), (0.2, 0.2, 0.25)
TEXT, DIM, ACC, GREEN = (1, 1, 1), (0.6, 0.6, 0.67), (0.416, 0.361, 0.961), (0.45, 0.85, 0.5)
URL = "https://github.com/BuechlerA/minlaunch/releases/latest/download/Install-minlaunch.sh"
INSTALL_LOG = [
    f"minlaunch {VERSION} installer",
    f"minlaunch {VERSION} installed in /storage/.config/minlaunch/app.",
    "Switch back any time with Tools > Switch to EmulationStation;",
    "remove it with Tools > Uninstall minlaunch.",
    "Starting minlaunch...",
]


# ---------- drawing helpers ----------

def clamp(v, a=0.0, b=1.0):
    return max(a, min(b, v))


def ease(t):
    t = clamp(t)
    return 1 - (1 - t) ** 3


def ease_io(t):
    t = clamp(t)
    return 4 * t ** 3 if t < 0.5 else 1 - (-2 * t + 2) ** 3 / 2


def prog(t, start, dur):
    return clamp((t - start) / dur)


def rrect(c, x, y, w, h, r):
    r = min(r, w / 2, h / 2)
    c.new_sub_path()
    c.arc(x + w - r, y + r, r, -math.pi / 2, 0)
    c.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
    c.arc(x + r, y + h - r, r, math.pi / 2, math.pi)
    c.arc(x + r, y + r, r, math.pi, 3 * math.pi / 2)
    c.close_path()


def fill(c, rgb, a=1.0):
    c.set_source_rgba(*rgb, a)
    c.fill()


def text(c, s, x, y, size, face="Rubik Medium", rgb=TEXT, a=1.0, align="left"):
    """Faces: "Rubik Medium", "Rubik Bold", "Rubik Black", "DejaVu Sans Mono"."""
    if face == "Rubik Bold":
        c.select_font_face("Rubik", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
    else:
        c.select_font_face(face, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL)
    c.set_font_size(size)
    w = c.text_extents(s).x_advance
    if align == "center":
        x -= w / 2
    elif align == "right":
        x -= w
    c.move_to(x, y)
    c.set_source_rgba(*rgb, a)
    c.show_text(s)
    return w


def background(c, accent=ACC, strength=1.0):
    c.set_source_rgb(*BG)
    c.paint()
    for (cx, cy, r, a) in ((W * 0.92, H * 1.05, W * 0.75, 0.42), (0, -H * 0.1, W * 0.45, 0.16)):
        g = cairo.RadialGradient(cx, cy, 0, cx, cy, r)
        g.add_color_stop_rgba(0, *accent, a * strength)
        g.add_color_stop_rgba(1, *accent, 0)
        c.set_source(g)
        c.paint()


def window(c, x, y, w, h, title):
    rrect(c, x + 10, y + 18, w, h, 22)
    fill(c, (0, 0, 0), 0.35)
    rrect(c, x, y, w, h, 22)
    fill(c, CARD)
    c.save()
    rrect(c, x, y, w, 64, 22)
    c.rectangle(x, y + 40, w, 24)
    c.clip()
    c.set_source_rgb(*CARD2)
    c.paint()
    c.restore()
    for i in range(3):
        c.new_path()
        c.arc(x + 34 + i * 28, y + 32, 8, 0, 2 * math.pi)
        fill(c, LINE)
    text(c, title, x + w / 2, y + 42, 26, rgb=DIM, align="center")


def cursor(c, x, y, pressed=False):
    c.save()
    c.translate(x, y)
    s = 0.9 if pressed else 1.0
    c.scale(s, s)
    c.move_to(0, 0)
    for px, py in ((0, 44), (11, 33), (19, 51), (27, 47), (19, 30), (34, 30)):
        c.line_to(px, py)
    c.close_path()
    c.set_source_rgb(1, 1, 1)
    c.fill_preserve()
    c.set_source_rgb(0.05, 0.05, 0.07)
    c.set_line_width(2.5)
    c.stroke()
    c.restore()


def file_icon(c, x, y, s=1.0, a=1.0):
    w, h, f = 96 * s, 120 * s, 28 * s
    c.move_to(x, y)
    c.line_to(x + w - f, y)
    c.line_to(x + w, y + f)
    c.line_to(x + w, y + h)
    c.line_to(x, y + h)
    c.close_path()
    fill(c, (0.93, 0.93, 0.96), a)
    c.move_to(x + w - f, y)
    c.line_to(x + w - f, y + f)
    c.line_to(x + w, y + f)
    c.close_path()
    fill(c, (0.75, 0.75, 0.82), a)
    rrect(c, x + 14 * s, y + h - 46 * s, w - 28 * s, 30 * s, 8 * s)
    fill(c, ACC, a)
    text(c, ".sh", x + w / 2, y + h - 23 * s, 22 * s, face="Rubik Bold", align="center", a=a)


def folder_icon(c, x, y, s=1.0, rgb=(0.45, 0.62, 0.95)):
    rrect(c, x, y, 50 * s, 18 * s, 5 * s)
    fill(c, rgb)
    rrect(c, x, y + 10 * s, 110 * s, 80 * s, 10 * s)
    fill(c, rgb)


def check(c, x, y, size, rgb=GREEN, a=1.0):
    c.new_path()
    c.move_to(x, y - size * 0.45)
    c.line_to(x + size * 0.35, y - size * 0.1)
    c.line_to(x + size, y - size * 0.8)
    c.set_source_rgba(*rgb, a)
    c.set_line_width(size * 0.16)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.stroke()


def mock_label(c, s="Mock drawing"):
    text(c, s, W - 40, H - 30, 24, rgb=DIM, a=0.7, align="right")


# ---------- scenes (t in seconds since the scene started) ----------

def scene_title(c, t, d):
    background(c)
    a = ease(prog(t, 0, 0.6)) * (1 - ease(prog(t, d - 0.4, 0.4)))
    text(c, "minlaunch", W / 2, 420, 130, face="Rubik Black", align="center", a=a)
    text(c, "Quick install", W / 2, 540, 64, face="Rubik Bold", rgb=(0.75, 0.72, 1), align="center", a=a)
    text(c, "On a handheld that already runs ROCKNIX: three steps, about a minute.", W / 2, 640, 36,
         rgb=DIM, align="center", a=a)
    text(c, "The computer and handheld screens are mock drawings. The launcher at the end is the real one.",
         W / 2, 900, 26, rgb=DIM, align="center", a=a * 0.8)


def scene_download(c, t, d):
    background(c, strength=0.6)
    x, y, w, h = 240, 110, 1440, 860
    window(c, x, y, w, h, "Web browser")
    rrect(c, x + 160, y + 84, w - 320, 56, 28)
    fill(c, BG)
    text(c, "github.com/BuechlerA/minlaunch/releases/latest", x + 200, y + 122, 28, rgb=DIM)
    text(c, f"minlaunch {VERSION}: one-file installer", x + 80, y + 240, 52, face="Rubik Bold")
    rrect(c, x + 80, y + 268, 120, 40, 20)
    fill(c, GREEN, 0.25)
    text(c, "Latest", x + 140, y + 297, 24, rgb=GREEN, align="center")
    text(c, "Assets", x + 80, y + 380, 34, face="Rubik Bold", rgb=DIM)
    rows = [("Install-minlaunch.sh", "980 KB"), (f"minlaunch-{VERSION}-rocknix-aarch64.tar.gz", "720 KB"),
            ("SHA256SUMS", "192 B")]
    hover = prog(t, 1.6, 0.2)
    for i, (n, sz) in enumerate(rows):
        ry = y + 410 + i * 86
        rrect(c, x + 80, ry, w - 160, 72, 14)
        fill(c, ACC if i == 0 else CARD2, 0.35 * hover if i == 0 else 1)
        if i == 0:
            rrect(c, x + 80, ry, w - 160, 72, 14)
            c.set_source_rgba(*ACC, 0.9 * hover)
            c.set_line_width(3)
            c.stroke()
        text(c, n, x + 120, ry + 47, 32, face="Rubik Bold" if i == 0 else "Rubik Medium",
             rgb=TEXT if i == 0 else DIM)
        text(c, sz, x + w - 120, ry + 47, 28, rgb=DIM, align="right")
    # cursor moves to the first asset and clicks
    m = ease_io(prog(t, 0.5, 1.2))
    cx, cy = 1500 + (720 - 1500) * m, 980 + (y + 452 - 980) * m
    click = 2.0 <= t < 2.2
    if 2.0 <= t < 2.6:
        r = 20 + 60 * prog(t, 2.0, 0.6)
        c.new_path()
        c.arc(cx, cy, r, 0, 2 * math.pi)
        c.set_source_rgba(1, 1, 1, 0.35 * (1 - prog(t, 2.0, 0.6)))
        c.set_line_width(4)
        c.stroke()
    # download finished
    dl = ease(prog(t, 2.5, 0.4))
    if dl > 0:
        bx, by = x + w - 580, y + h - 190 + (1 - dl) * 30
        rrect(c, bx, by, 520, 130, 18)
        fill(c, CARD2, dl)
        file_icon(c, bx + 26, by + 20, 0.75, a=dl)
        text(c, "Install-minlaunch.sh", bx + 120, by + 58, 30, face="Rubik Bold", a=dl)
        w2 = text(c, "Downloaded", bx + 120, by + 102, 28, rgb=GREEN, a=dl)
        check(c, bx + 132 + w2, by + 102, 26, a=dl)
    cursor(c, cx, cy, click)
    mock_label(c)


def scene_copy(c, t, d):
    background(c, strength=0.6)
    lx, rx, y, w, h = 110, 1000, 180, 810, 720
    window(c, lx, y, w, h, "Downloads")
    window(c, rx, y, w, h, "SM8250 › games-roms › ports")
    text(c, "On the computer, connect to the handheld's network share:  smb://<IP address>", W / 2, 110, 32,
         rgb=DIM, align="center")
    fx, fy = lx + 120, y + 140
    file_icon(c, fx, fy)
    text(c, "Install-minlaunch.sh", fx + 48, fy + 170, 26, align="center")
    drop = t >= 3.1
    if not drop:
        text(c, "Empty folder", rx + w / 2, y + h / 2, 30, rgb=DIM, align="center")
    # drag from the left window to the right one
    m = ease_io(prog(t, 1.2, 1.8))
    sx, sy, ex, ey = fx + 48, fy + 60, rx + 168, y + 200
    px = sx + (ex - sx) * m
    py = sy + (ey - sy) * m - math.sin(m * math.pi) * 50
    if 1.0 <= t < 3.1:
        file_icon(c, px - 48, py - 60, 1.0, a=0.85)
    if drop:
        pop = ease(prog(t, 3.1, 0.35))
        s = 0.85 + 0.15 * pop
        file_icon(c, rx + 120 + (1 - s) * 48, y + 140 + (1 - s) * 60, s)
        text(c, "Install-minlaunch.sh", rx + 168, y + 310, 26, align="center", a=pop)
        ca = ease(prog(t, 3.5, 0.4))
        cw = text(c, "Copied", rx + w / 2 - 20, y + h - 60, 32, rgb=GREEN, align="center", a=ca)
        check(c, rx + w / 2 - 20 + cw / 2 + 14, y + h - 60, 28, a=ca)
    if t < 1.0:
        mm = ease_io(prog(t, 0.2, 0.8))
        cursor(c, 1700 + (sx - 1700) * mm, 1000 + (sy - 1000) * mm)
    elif not drop:
        cursor(c, px + 20, py + 20, True)
    else:
        cursor(c, ex + 20, ey + 20 + 40 * ease(prog(t, 3.1, 0.6)))
    mock_label(c)


def scene_handheld(c, t, d):
    c.set_source_rgb(0.02, 0.02, 0.03)
    c.paint()
    # a generic game-list menu, as EmulationStation shows Ports
    menu = 1 - ease(prog(t, 2.0, 0.4))
    if menu > 0:
        rrect(c, 0, 0, W, 130, 0)
        fill(c, (0.08, 0.08, 0.1), menu)
        text(c, "PORTS", 80, 85, 54, face="Rubik Black", a=menu)
        text(c, "1 GAME", 330, 85, 30, rgb=DIM, a=menu)
        rrect(c, 60, 210, 900, 96, 48)
        flash = 1 if 1.4 <= t < 1.6 else 0
        fill(c, (1, 1, 1) if not flash else (0.8, 0.78, 1), menu)
        text(c, "Install-minlaunch", 110, 274, 52, face="Rubik Bold", rgb=(0.05, 0.05, 0.07), a=menu)
        rrect(c, W - 330, H - 120, 270, 76, 38)
        fill(c, (1, 1, 1), 0.09 * menu)
        c.new_path()
        c.arc(W - 290, H - 82, 28, 0, 2 * math.pi)
        fill(c, (1, 1, 1) if not flash else ACC, menu)
        text(c, "A", W - 290, H - 71, 30, face="Rubik Bold", rgb=(0.05, 0.05, 0.07), align="center", a=menu)
        text(c, "LAUNCH", W - 245, H - 70, 32, a=menu)
    # the installer's output while it runs
    out = ease(prog(t, 2.2, 0.3)) * (1 - ease(prog(t, d - 0.6, 0.5)))
    if out > 0:
        text(c, "Installing minlaunch", 120, 260, 60, face="Rubik Black", a=out)
        for i, line in enumerate(INSTALL_LOG):
            la = ease(prog(t, 2.6 + i * 0.55, 0.25)) * out
            if la > 0:
                text(c, line, 120, 380 + i * 64, 34, face="DejaVu Sans Mono", rgb=GREEN if i == 1 else TEXT, a=la)
        if t < 2.6 + len(INSTALL_LOG) * 0.55:
            ang = t * 6
            c.new_path()
            c.arc(1700, 300, 40, ang, ang + math.pi * 1.4)
            c.set_source_rgba(*ACC, out)
            c.set_line_width(8)
            c.stroke()
    mock_label(c, "Mock drawing of the handheld's screen")


def scene_ssh(c, t, d):
    background(c, strength=0.5)
    x, y, w, h = 160, 130, 1600, 820
    window(c, x, y, w, h, "Terminal")
    rrect(c, x, y + 64, w, h - 64, 0)
    fill(c, (0.035, 0.035, 0.05))
    lines = []
    cmd1 = "ssh root@192.168.1.42"
    n1 = int(len(cmd1) * prog(t, 0.3, 0.8))
    lines.append(("~ $ " + cmd1[:n1], TEXT))
    if t > 1.4:
        cmd2 = f"curl -fsSLo /tmp/install.sh {URL} && bash /tmp/install.sh"
        n2 = int(len(cmd2) * prog(t, 1.6, 1.8))
        full = "SM8250:~ # " + cmd2[:n2]
        while full:
            lines.append((full[:72], TEXT))
            full = full[72:]
    if t > 3.8:
        for i, l in enumerate(INSTALL_LOG):
            if t > 3.9 + i * 0.35:
                lines.append((l, GREEN if i == 1 else DIM))
    for i, (l, rgb) in enumerate(lines):
        text(c, l, x + 50, y + 140 + i * 52, 32, face="DejaVu Sans Mono", rgb=rgb)
    if int(t * 2) % 2 == 0 and lines:
        lw = len(lines[-1][0]) * 19.3
        c.rectangle(x + 52 + lw, y + 140 + (len(lines) - 1) * 52 - 28, 16, 34)
        fill(c, TEXT, 0.8)
    mock_label(c, "Mock terminal. 192.168.1.42 stands for your handheld's address")


def scene_end(c, t, d):
    background(c)
    a = ease(prog(t, 0, 0.5)) * (1 - ease(prog(t, d - 0.5, 0.5)))
    text(c, "Undo any time", W / 2, 400, 90, face="Rubik Black", align="center", a=a)
    text(c, "Tools › Uninstall minlaunch", W / 2, 510, 54, face="Rubik Bold", rgb=(0.75, 0.72, 1),
         align="center", a=a)
    text(c, "github.com/BuechlerA/minlaunch", W / 2, 680, 40, rgb=DIM, align="center", a=a)


# ---------- recording ----------

def enc_args(out):
    return ["-c:v", "libx264", "-crf", "16", "-preset", "veryfast", "-pix_fmt", "yuv420p", "-r", str(FPS), out]


def drawn(fn, seconds, key, cap):
    global clock
    out = f"{T}/seg-{len(segments):02d}.mp4"
    enc = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "bgra",
                            "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-"] + enc_args(out), stdin=subprocess.PIPE)
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H)
    c = cairo.Context(surf)
    frames = int(round(seconds * FPS))
    for i in range(frames):
        c.save()
        fn(c, i / FPS, seconds)
        c.restore()
        surf.flush()
        enc.stdin.write(surf.get_data())
    enc.stdin.close()
    if enc.wait():
        sys.exit("encoding failed")
    if cap is not None:
        captions.append((clock, key, cap))
    segments.append(out)
    clock += frames / FPS


def touch(p):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "a").close()


def real_minlaunch(key, cap):
    """minlaunch's first start after the install: fade in, rows cascade, a few moves."""
    global clock
    st, roms = f"{T}/storage", f"{T}/storage/roms"
    library = {"gba": ["Golden Sun (USA, Europe).gba", "Metroid Fusion (USA).gba", "Advance Wars (USA).gba"],
               "snes": ["Super Metroid (Japan, USA) (En,Ja).sfc", "Chrono Trigger (USA).sfc"],
               "psp": ["Daxter (USA).cso", "Patapon (USA).iso"], "gb": ["Tetris (World) (Rev 1).gb"],
               "n64": ["Super Mario 64 (USA).z64"], "psx": ["Spyro the Dragon (USA).chd"],
               "nds": ["Mario Kart DS (USA, Australia) (En,Fr,De,Es,It).nds"],
               "dreamcast": ["Crazy Taxi (USA).chd"], "megadrive": ["Gunstar Heroes (USA).md"]}
    for sysname, games in library.items():
        for g in games:
            touch(f"{roms}/{sysname}/{g}")
    for name in os.listdir(f"{IMG}/usr/config/modules"):
        if name.endswith(".sh"):
            touch(f"{st}/.config/modules/{name}")
    with open(f"{IMG}/usr/config/emulationstation/es_systems.cfg") as f:
        xml = f.read().replace("/storage/", f"{st}/")
    open(f"{T}/es_systems.cfg", "w").write(xml)
    os.makedirs(f"{T}/home", exist_ok=True)
    os.makedirs(f"{T}/power/battery", exist_ok=True)
    for k, v in (("type", "Battery"), ("capacity", "82"), ("status", "Discharging")):
        open(f"{T}/power/battery/{k}", "w").write(v + "\n")
    touch(f"{T}/system.cfg")
    subprocess.run(["python3", f"{PKG}/scripts/make-consoles", f"{PKG}/config/consoles.map",
                    f"{ASSETS}/src/xmb/monochrome", f"{T}/consoles"], check=True)
    subprocess.run(["gcc", "-O2", "-Wall", "-Wextra", "-Wno-format-truncation", f"{PKG}/src/minlaunch.c", "-o",
                    f"{T}/minlaunch", "-lSDL2", "-lSDL2_image", "-lSDL2_ttf", "-lm"], check=True)
    env = dict(os.environ, MINLAUNCH_ES_SYSTEMS=f"{T}/es_systems.cfg", MINLAUNCH_HOME=f"{T}/home",
               MINLAUNCH_SYSTEM_CFG=f"{T}/system.cfg", MINLAUNCH_SAVESTATES=f"{roms}/savestates",
               MINLAUNCH_POWER_SUPPLY=f"{T}/power", MINLAUNCH_DEFAULTS=f"{PKG}/config/defaults.cfg",
               MINLAUNCH_RA_OVERRIDES=f"{PKG}/config/retroarch-overrides.cfg", MINLAUNCH_RA_TMP=f"{T}/ra.cfg",
               MINLAUNCH_FONT_DIR=FONTS, MINLAUNCH_CONSOLES=f"{T}/consoles", MINLAUNCH_CLOCK="9:41")
    script = "rec,wait:2200,down,wait:450,down,wait:450,down,wait:450,down,wait:1600"
    fifo = f"{T}/frames.fifo"
    os.mkfifo(fifo)
    out = f"{T}/seg-{len(segments):02d}.mp4"
    enc = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "bgra",
                            "-s", f"{W}x{H}", "-r", str(FPS), "-i", fifo] + enc_args(out))
    r = subprocess.run([f"{T}/minlaunch", "--script", script, "--record", fifo, "--fps", str(FPS)],
                       env=env, capture_output=True, text=True)
    enc.wait()
    frames = int(next(l.split()[1] for l in r.stdout.splitlines() if l.startswith("FRAMES")))
    captions.append((clock, key, cap))
    segments.append(out)
    clock += frames / FPS


def finish():
    lst = f"{T}/segments.txt"
    with open(lst, "w") as f:
        f.writelines(f"file '{s}'\n" for s in segments)
    joined = f"{T}/joined.mp4"
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", lst, "-c", "copy", joined],
                   check=True)
    bold, med = f"{FONTS}/Rubik-Bold.ttf", f"{FONTS}/Rubik-Medium.ttf"
    vf = [f"pad={W}:{H + STRIP}:0:0:color=0x0b0b0f", f"drawbox=x=0:y={H}:w={W}:h=2:color=0x22222a:t=fill"]
    for i, (start, key, cap) in enumerate(captions):
        end = captions[i + 1][0] if i + 1 < len(captions) else clock + 1
        if not cap:
            continue
        on = f"between(t,{start:.3f},{end:.3f})"
        x = 60
        if key:
            kp = f"{T}/key{i}.txt"
            open(kp, "w").write(key)
            vf.append(f"drawbox=x=40:y={H + 26}:w=170:h={STRIP - 52}:color=white:t=fill:enable='{on}'")
            vf.append(f"drawtext=fontfile={bold}:textfile={kp}:fontsize=36:fontcolor=0x101014:"
                      f"x=40+(170-text_w)/2:y={H}+({STRIP}-text_h)/2:enable='{on}'")
            x = 245
        cp = f"{T}/cap{i}.txt"
        open(cp, "w").write(cap)
        vf.append(f"drawtext=fontfile={med}:textfile={cp}:fontsize=40:fontcolor=white:"
                  f"alpha='min(1,(t-{start:.3f})/0.2)':x={x}:y={H}+({STRIP}-text_h)/2:enable='{on}'")
    open(f"{T}/filter.txt", "w").write(",".join(vf))
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", joined, "-filter_script:v", f"{T}/filter.txt",
                    "-c:v", "libx264", "-crf", "21", "-preset", "medium", "-pix_fmt", "yuv420p",
                    "-movflags", "+faststart", OUT], check=True)
    print(f"{OUT}: {clock:.0f} s")


def main():
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    drawn(scene_title, 3.6, None, "")
    drawn(scene_download, 4.4, "1", "Download Install-minlaunch.sh from the latest release.")
    drawn(scene_copy, 5.0, "2", "Copy it into the handheld's games-roms › ports share, over Wi-Fi.")
    drawn(scene_handheld, 6.2, "3", "On the handheld: Ports › Install-minlaunch. It installs in seconds.")
    real_minlaunch("Done", "minlaunch starts. No image to flash, no system files changed.")
    drawn(scene_ssh, 6.6, "SSH", "Or install it with one command over SSH.")
    drawn(scene_end, 3.2, None, "")
    finish()


try:
    main()
finally:
    shutil.rmtree(T, ignore_errors=True)
