#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
"""Records a demo video of minlaunch on a mock game library, with its real animations.

The launcher is the real minlaunch source, built for the PC and driven off-screen with
scripted button presses at the RP5's 1920x1080. Every frame it draws is recorded at 60 fps.
It reads the built image's own es_systems.cfg and Tools scripts. Games don't run: their
screens are mock cards.

Needs a built ROCKNIX SM8250 tree (for es_systems.cfg, the Tools scripts and retroarch-assets),
gcc, libsdl2-dev, libsdl2-image-dev, libsdl2-ttf-dev and ffmpeg:
  tools/make-demo-video.py <built rocknix checkout> <output dir>
"""
import glob
import os
import shutil
import subprocess
import sys
import tempfile

SRC, OUT = (os.path.abspath(p) for p in sys.argv[1:3])
PKG = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMG = f"{SRC}/build.ROCKNIX-SM8250.aarch64/image/system"
FONTS = f"{PKG}/fonts"
ASSETS = sorted(glob.glob(f"{SRC}/build.*/build/retroarch-assets-*"))[0]
BLACK, BOLD, MED = (f"{FONTS}/Rubik-{w}.ttf" for w in ("Black", "Bold", "Medium"))
W, H, STRIP, FPS = 1920, 1080, 120, 60

T = tempfile.mkdtemp(prefix="minlaunch-demo.")
ST = f"{T}/storage"
ROMS = f"{ST}/roms"
HOME = f"{T}/home"

LIBRARY = {
    "gb": ["Tetris (World) (Rev 1).gb", "Kirby's Dream Land (USA, Europe).gb",
           "Pokemon - Red Version (USA, Europe) (SGB Enhanced).gb", "Super Mario Land (World) (Rev 1).gb",
           "Metroid II - Return of Samus (World).gb"],
    "gbc": ["Legend of Zelda, The - Link's Awakening DX (USA, Europe) (Rev 2) (SGB Enhanced).gbc",
            "Pokemon - Crystal Version (USA, Europe) (Rev 1).gbc", "Wario Land 3 (World) (En,Ja).gbc",
            "Dragon Warrior Monsters (USA, Europe).gbc"],
    "gba": ["Advance Wars (USA).gba", "Advance Wars 2 - Black Hole Rising (USA, Australia).gba",
            "Castlevania - Aria of Sorrow (USA).gba", "Drill Dozer (USA).gba",
            "F-Zero - Maximum Velocity (USA, Europe).gba", "Final Fantasy Tactics Advance (USA, Australia).gba",
            "Fire Emblem (USA, Australia).gba", "Golden Sun (USA, Europe).gba",
            "Golden Sun - The Lost Age (USA, Europe).gba", "Kirby & The Amazing Mirror (USA).gba",
            "Legend of Zelda, The - The Minish Cap (USA).gba", "Mario & Luigi - Superstar Saga (USA, Australia).gba",
            "Mario Kart - Super Circuit (USA).gba", "Metroid - Zero Mission (USA).gba", "Metroid Fusion (USA).gba",
            "Mother 3 (Japan) [T-En by Tomato v1.1].gba", "Pokemon - Emerald Version (USA, Europe).gba",
            "Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "Sonic Advance (USA) (En,Ja).gba",
            "Super Mario Advance 4 - Super Mario Bros. 3 (USA) (Rev 1).gba", "Wario Land 4 (USA, Europe).gba",
            "WarioWare, Inc. - Mega Microgame$! (USA).gba"],
    "nes": ["Super Mario Bros. 3 (USA) (Rev 1).nes", "Mega Man 2 (USA).nes", "Legend of Zelda, The (USA) (Rev 1).nes",
            "Metroid (USA).nes", "Castlevania (USA) (Rev 1).nes", "Punch-Out!! (USA).nes"],
    "snes": ["Super Metroid (Japan, USA) (En,Ja).sfc", "Chrono Trigger (USA).sfc", "Super Mario World (USA).sfc",
             "Legend of Zelda, The - A Link to the Past (USA).sfc", "Donkey Kong Country (USA) (Rev 2).sfc",
             "EarthBound (USA).sfc", "Final Fantasy III (USA) (Rev 1).sfc", "Secret of Mana (USA).sfc",
             "Super Mario Kart (USA).sfc", "Kirby Super Star (USA).sfc", "Super Mario RPG (USA).sfc"],
    "megadrive": ["Sonic The Hedgehog 2 (World) (Rev A).md", "Streets of Rage 2 (USA).md", "Gunstar Heroes (USA).md",
                  "Phantasy Star IV (USA).md"],
    "n64": ["Super Mario 64 (USA).z64", "Mario Kart 64 (USA).z64",
            "Legend of Zelda, The - Ocarina of Time (USA) (Rev 2).z64", "Paper Mario (USA).z64"],
    "nds": ["Mario Kart DS (USA, Australia) (En,Fr,De,Es,It).nds", "Pokemon - HeartGold Version (USA).nds",
            "Professor Layton and the Curious Village (USA).nds", "Castlevania - Dawn of Sorrow (USA).nds"],
    "psx": ["Castlevania - Symphony of the Night (USA).chd", "Spyro the Dragon (USA).chd"],
    "psp": ["Daxter (USA).cso", "Patapon (USA).iso", "God of War - Chains of Olympus (USA).cso",
            "Monster Hunter Freedom Unite (USA).iso"],
    "dreamcast": ["Sonic Adventure 2 (USA).chd", "Crazy Taxi (USA).chd", "Jet Grind Radio (USA).chd"],
}
STATES = [("gba", "Pokemon - Emerald Version (USA, Europe)"), ("gba", "Metroid Fusion (USA)"),
          ("snes", "Super Metroid (Japan, USA) (En,Ja)"), ("psp", "Daxter (USA)"),
          ("nds", "Pokemon - HeartGold Version (USA)")]
RECENTS = [("gba", "Pokemon - Emerald Version (USA, Europe).gba"), ("snes", "Super Metroid (Japan, USA) (En,Ja).sfc"),
           ("psp", "Daxter (USA).cso"), ("nds", "Pokemon - HeartGold Version (USA).nds")]


def sh(*cmd, **kw):
    return subprocess.run(cmd, check=True, **kw)


def touch(p):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "a").close()


def make_library():
    for sysname, games in LIBRARY.items():
        for g in games:
            touch(f"{ROMS}/{sysname}/{g}")
    with open(f"{ROMS}/psx/Crash Bandicoot (USA).cue", "w") as f:
        f.write('FILE "Crash Bandicoot (USA).bin" BINARY\n  TRACK 01 MODE2/2352\n')
    touch(f"{ROMS}/psx/Crash Bandicoot (USA).bin")
    ff = f"{ROMS}/psx/Final Fantasy VII (USA)"
    discs = [f"Final Fantasy VII (USA) (Disc {i}).chd" for i in (1, 2, 3)]
    for d in discs:
        touch(f"{ff}/{d}")
    with open(f"{ff}/Final Fantasy VII (USA).m3u", "w") as f:
        f.write("\n".join(discs) + "\n")
    touch(f"{ROMS}/psp/PSP/SAVEDATA/UCUS98634/PARAM.SFO")
    for sysname, base in STATES:
        touch(f"{ROMS}/savestates/{sysname}/{base}.state.auto")

    for name in os.listdir(f"{IMG}/usr/config/modules"):
        if name.endswith(".sh"):
            touch(f"{ST}/.config/modules/{name}")
    os.makedirs(f"{ST}/.config/gmu/playlists", exist_ok=True)
    os.symlink("/usr/bin/start_gmu.sh", f"{ST}/.config/gmu/playlists/Start Music Player.sh")

    with open(f"{IMG}/usr/config/emulationstation/es_systems.cfg") as f:
        xml = f.read().replace("/storage/", f"{ST}/")
    with open(f"{T}/es_systems.cfg", "w") as f:
        f.write(xml)

    os.makedirs(HOME)
    with open(f"{HOME}/recent.txt", "w") as f:
        for sysname, g in RECENTS:
            f.write(f"{sysname}\t{ROMS}/{sysname}/{g}\n")
    os.makedirs(f"{T}/power/battery")
    for k, v in (("type", "Battery"), ("capacity", "82"), ("status", "Discharging")):
        with open(f"{T}/power/battery/{k}", "w") as f:
            f.write(v + "\n")
    touch(f"{T}/system.cfg")


ENV = dict(os.environ, MINLAUNCH_ES_SYSTEMS=f"{T}/es_systems.cfg", MINLAUNCH_HOME=HOME,
           MINLAUNCH_SYSTEM_CFG=f"{T}/system.cfg", MINLAUNCH_SAVESTATES=f"{ROMS}/savestates",
           MINLAUNCH_POWER_SUPPLY=f"{T}/power", MINLAUNCH_DEFAULTS=f"{PKG}/config/defaults.cfg",
           MINLAUNCH_RA_OVERRIDES=f"{PKG}/config/retroarch-overrides.cfg", MINLAUNCH_RA_TMP=f"{T}/ra.cfg",
           MINLAUNCH_FONT_DIR=FONTS, MINLAUNCH_CONSOLES=f"{T}/consoles", MINLAUNCH_CLOCK="9:41")

segments = []   # mp4 files, in order
captions = []   # (start seconds, key, text)
clock = 0.0     # length of the video so far


def seg_path():
    return f"{T}/seg-{len(segments):02d}.mp4"


def encode_args(out):
    return ["-c:v", "libx264", "-crf", "14", "-preset", "veryfast", "-pix_fmt", "yuv420p", "-r", str(FPS), out]


def run(prefix, steps, returning=True):
    """Records one launcher session. prefix: presses done before recording starts.
    steps: (button or None, ms to wait after it, key label, caption). A caption of None keeps the last one."""
    global clock
    script = list(prefix) + ["settle"] if prefix else []
    if returning:
        script.append("return")
    script.append("rec")
    for i, (btn, ms, key, cap) in enumerate(steps):
        script.append(f"mark:{i}")
        if btn:
            script.append(btn)
        if ms:
            script.append(f"wait:{ms}")
    fifo = f"{T}/frames.fifo"
    if os.path.exists(fifo):
        os.unlink(fifo)
    os.mkfifo(fifo)
    out = seg_path()
    enc = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "bgra",
                            "-s", f"{W}x{H}", "-r", str(FPS), "-i", fifo] + encode_args(out))
    r = subprocess.run([f"{T}/minlaunch", "--script", ",".join(script), "--record", fifo, "--fps", str(FPS)],
                       env=ENV, capture_output=True, text=True)
    enc.wait()
    if r.returncode or enc.returncode:
        sys.exit(f"recording failed:\n{r.stderr}")
    marks, frames = {}, 0
    for line in r.stdout.splitlines():
        if line.startswith("MARK "):
            _, name, n = line.split()
            marks[int(name)] = int(n)
        elif line.startswith("FRAMES "):
            frames = int(line.split()[1])
        elif line.startswith(("LAUNCH", "ACTION")):
            print("   ", line.replace(T, "<mock>"))
    for i, (_, _, key, cap) in enumerate(steps):
        if cap is not None:
            captions.append((clock + marks[i] / FPS, key, cap))
    segments.append(out)
    clock += frames / FPS


def txt(s):
    d = f"{T}/text"
    os.makedirs(d, exist_ok=True)
    p = f"{d}/{len(os.listdir(d))}.txt"
    with open(p, "w") as f:
        f.write(s)
    return p


def card(seconds, c0, c1, lines, key, cap, fade_in=0.35, fade_out=0.35, extra=""):
    """A moving mock screen: a slowly drifting two-color gradient with text.
    lines: (text, font, size, color, y)."""
    global clock
    vf = [f"drawtext=fontfile={font}:textfile={txt(t)}:fontsize={size}:fontcolor={color}:x=(w-text_w)/2:y={y}"
          for t, font, size, color, y in lines]
    if extra:
        vf.insert(0, extra)
    if fade_in:
        vf.append(f"fade=t=in:st=0:d={fade_in}")
    if fade_out:
        vf.append(f"fade=t=out:st={seconds - fade_out}:d={fade_out}")
    out = seg_path()
    sh("ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi",
       "-i", f"gradients=s={W}x{H}:c0={c0}:c1={c1}:x0=0:y0=0:x1={W}:y1={H}:speed=0.012:r={FPS}:d={seconds}",
       "-vf", ",".join(vf), *encode_args(out))
    if cap is not None:
        captions.append((clock, key, cap))
    segments.append(out)
    clock += seconds


def game(name, system, how, c0, c1, seconds, key, cap):
    card(seconds, c0, c1, [
        (system, MED, 34, "white@0.75", 420),
        (name, BLACK, 120, "white", 470),
        (how, MED, 40, "white@0.85", 640),
        ("Mock screen: the real game plays here", MED, 30, "white@0.55", 960),
    ], key, cap)


def quick_menu(name, c0, c1, seconds, key, cap):
    items = ["Resume", "Restart", "Save State", "Load State", "Options", "Close Content"]
    lines = [(name, BLACK, 60, "white", 170)]
    for i, it in enumerate(items):
        sel = it == "Close Content"
        lines.append((it, BOLD, 52, "0x101014" if sel else "white@0.85", 330 + i * 92))
    lines.append(("RetroArch's in-game menu, trimmed by minlaunch (mock drawing)", MED, 30, "white@0.55", 960))
    pill = f"drawbox=x=(iw-560)/2:y={330 + 5 * 92 - 16}:w=560:h=88:color=white@0.92:t=fill"
    card(seconds, c0, c1, lines, key, cap, fade_in=0.2, fade_out=0.3,
         extra=f"drawbox=x=0:y=0:w=iw:h=ih:color=black@0.55:t=fill,{pill}")


def title(seconds, big, small, cap=""):
    card(seconds, "0x07070a", "0x101018", [(big, BLACK, 110, "white", 400), (small, MED, 44, "white@0.7", 560)],
         None, cap)


def finish():
    lst = f"{T}/segments.txt"
    with open(lst, "w") as f:
        for s in segments:
            f.write(f"file '{s}'\n")
    joined = f"{T}/joined.mp4"
    sh("ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", lst, "-c", "copy", joined)
    vf = [f"pad={W}:{H + STRIP}:0:0:color=0x0b0b0f", f"drawbox=x=0:y={H}:w={W}:h=2:color=0x22222a:t=fill"]
    for i, (start, key, cap) in enumerate(captions):
        end = captions[i + 1][0] if i + 1 < len(captions) else clock + 1
        if not cap:
            continue
        on = f"between(t,{start:.3f},{end:.3f})"
        alpha = f"alpha='min(1,(t-{start:.3f})/0.2)'"
        x = 60
        if key:
            vf.append(f"drawbox=x=40:y={H + 26}:w=170:h={STRIP - 52}:color=white:t=fill:enable='{on}'")
            vf.append(f"drawtext=fontfile={BOLD}:textfile={txt(key)}:fontsize=36:fontcolor=0x101014:"
                      f"x=40+(170-text_w)/2:y={H}+({STRIP}-text_h)/2:enable='{on}'")
            x = 245
        vf.append(f"drawtext=fontfile={MED}:textfile={txt(cap)}:fontsize=40:fontcolor=white:{alpha}:"
                  f"x={x}:y={H}+({STRIP}-text_h)/2:enable='{on}'")
    with open(f"{T}/filter.txt", "w") as f:
        f.write(",".join(vf))
    mp4 = f"{OUT}/minlaunch-demo.mp4"
    sh("ffmpeg", "-loglevel", "error", "-y", "-i", joined, "-filter_script:v", f"{T}/filter.txt",
       "-c:v", "libx264", "-crf", "20", "-preset", "medium", "-pix_fmt", "yuv420p", "-movflags", "+faststart", mp4)
    print(f"{mp4}: {clock:.0f} s")


def main():
    os.makedirs(OUT, exist_ok=True)
    make_library()
    sh("python3", f"{PKG}/scripts/make-consoles", f"{PKG}/config/consoles.map", f"{ASSETS}/src/xmb/monochrome", f"{T}/consoles")
    sh("gcc", "-O2", "-Wall", "-Wextra", "-Wno-format-truncation", f"{PKG}/src/minlaunch.c",
       "-o", f"{T}/minlaunch", "-lSDL2", "-lSDL2_image", "-lSDL2_ttf", "-lm")
    nav = 420
    down3 = ["down", "down", "down"]
    to_golden_sun = down3 + ["a", "r1", "r1", "r1", "r1"]

    title(2.6, "minlaunch", "ROCKNIX on the Retroid Pocket 5")

    # Boot, browse, jump by letter, play.
    run([], [
        (None, 2600, None, "Power on: straight to your games. Only systems that have games are listed."),
        ("down", nav, "Down", "Each system has its own color."),
        ("down", nav, "Down", None),
        ("down", 1300, "Down", None),
        ("a", 1900, "A", "A opens a system. Region and version tags are hidden."),
    ] + [("down", 75, "Hold", "Hold the D-pad to scroll." if i == 0 else None) for i in range(12)] + [
        (None, 900, "Hold", None),
        ("l1", 650, "L1", "L1 / R1 jump to the previous / next letter."),
        ("l1", 650, "L1", None),
        ("l1", 650, "L1", None),
        ("l1", 1500, "L1", None),
        ("a", 0, "A", "A starts the game right away, with no emulator menu first."),
    ], returning=False)
    game("Golden Sun", "GAME BOY ADVANCE", "RetroArch  ·  mGBA core", "0x2a1f6e", "0x6a5cf5", 3.0, "A", None)
    quick_menu("Golden Sun", "0x2a1f6e", "0x6a5cf5", 3.2, "Menu",
               "In game, the menu button opens a short menu. Close Content quits.")

    # Back in the list with a resume point.
    with open(f"{ROMS}/savestates/gba/Golden Sun (USA, Europe).state.auto", "w"):
        pass
    run(to_golden_sun, [
        (None, 2800, None, "Quitting saves a resume point: the dot and X RESUME show it."),
        ("x", 0, "X", "X continues exactly where you quit. A would start fresh."),
    ])
    game("Golden Sun", "GAME BOY ADVANCE", "RetroArch  ·  mGBA core  ·  resumed", "0x2a1f6e", "0x6a5cf5", 2.6, "X", None)

    # Recently Played, then PSP.
    run(to_golden_sun, [
        (None, 500, None, "Back in the list."),
        ("b", 1300, "B", "B goes back."),
        ("up", nav, "Up", None),
        ("up", nav, "Up", None),
        ("up", 1100, "Up", None),
        ("a", 2300, "A", "Recently Played: your last games, newest first."),
        ("down", 1500, "Down", "The color follows each game's system."),
        ("down", 1300, "Down", None),
        ("b", 1200, "B", "B goes back."),
        ("up", nav, "Up", "Up from the top wraps around to the bottom."),
        ("up", nav, "Up", None),
        ("up", 1200, "Up", None),
        ("a", 2600, "A", "PSP games run in RetroArch's PPSSPP core, so they start immediately."),
        ("x", 0, "X", None),
    ])
    game("Daxter", "PLAYSTATION PORTABLE", "RetroArch  ·  PPSSPP core  ·  resumed", "0x0f2a40", "0x4fa3d9", 2.6, "X",
         "No PPSSPP app to get through: the game itself starts.")

    # PlayStation: one entry per game. Then Tools.
    run(["up", "up", "up", "a"], [
        (None, 500, None, "Back in the list."),
        ("b", 1000, "B", "B goes back."),
        ("up", 1100, "Up", None),
        ("a", 3200, "A", "One entry per game: .cue hides .bin, multi-disc folders show once."),
        ("b", 900, "B", "B goes back."),
        ("down", nav, "Down", None),
        ("down", nav, "Down", None),
        ("down", 1100, "Down", "Tools is always last."),
        ("a", 2600, "A", "Tools: ROCKNIX's tools and app shortcuts, like the Music Player."),
    ] + [("right", 650, "Right", "Left / Right flip a page at a time." if i == 0 else None) for i in range(5)] + [
        ("right", 3000, "Right", "Last entry: Switch to EmulationStation, for settings."),
    ])

    title(3.2, "Power off mid-game", "At the next power-on, that game continues automatically.", "Resume at boot.")
    title(3.0, "minlaunch", "Tell me what to change.", "")
    finish()


try:
    main()
finally:
    shutil.rmtree(T, ignore_errors=True)
