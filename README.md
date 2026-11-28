# minlaunch

A small, fast game launcher for [ROCKNIX](https://rocknix.org) handhelds, made for the Retroid Pocket 5.
It replaces EmulationStation's interface with one list of your systems and games, and starts every game through ROCKNIX's
own `runemu.sh`, so every emulator and core keeps working.

[![minlaunch in motion. Click for the full demo video.](docs/demo-preview.gif)](docs/minlaunch-demo.mp4)

**[Watch the full demo video](docs/minlaunch-demo.mp4)** (69 seconds, 1080p at 60 fps, with captions).
It is recorded frame by frame from minlaunch itself, with a mock game library. The game screens in it are placeholders.

| Main list | Game list | Recently Played |
|---|---|---|
| ![Main list](docs/main-list.png) | ![Game list with a resume point](docs/game-list.png) | ![Recently Played](docs/recently-played.png) |

## What it does

- Shows only systems that have games, plus **Recently Played** and **Tools**. Each system has its own color and a faint
  silhouette of its console in the background.
- Cleans up names: "Golden Sun (USA, Europe)" shows as "Golden Sun". A `.cue` hides its `.bin` files,
  and a folder with a same-named `.m3u` shows as one game.
- **Resume:** quitting a game saves a resume point (a dot after the name). **X** continues from it, **A** starts fresh.
  A game that was running at power-off continues at the next boot.
- **In-game menu:** RetroArch's quick menu, trimmed to Resume, Restart, Save/Load State, Options and Close.
- PSP, DS, Dreamcast and Saturn start in RetroArch cores instead of standalone apps, so they get resume points too.
  Change this in `config/defaults.cfg`. A choice made in ROCKNIX's `system.cfg` always wins.
- Animated: the selection slides, lists scroll smoothly, screens slide in and out, and starting a game grows the
  selection into a full-screen card. It only draws while something moves.
- Settings stay in EmulationStation: **Tools → Switch to EmulationStation**, and back with **Switch to Minimal UI**.

Controls: **D-pad** move, **A** open/play, **B** back, **X** resume, **Left/Right** page, **L1/R1** jump by letter.

## Add it to a ROCKNIX build

```bash
git clone https://github.com/ROCKNIX/distribution rocknix
git clone https://github.com/BuechlerA/minlaunch
minlaunch/rocknix/install.sh rocknix
cd rocknix && make SM8250
```

`rocknix/install.sh <rocknix checkout>` adds the package recipe `projects/ROCKNIX/packages/ui/minlaunch/package.mk`
and applies the three small ROCKNIX changes in `rocknix/patches/`. Like other ROCKNIX packages, the recipe downloads
a pinned commit of this repository from GitHub and checks it against `PKG_SHA256`. The finished image is in `rocknix/target/`.

- `--local` builds your checkout's files instead of the pinned commit, to try changes before pushing them.
- `--arm64-host` also applies fixes for building ROCKNIX on an arm64 machine (for example a Linux VM on Apple Silicon).

To move ROCKNIX to a newer minlaunch, set `PKG_VERSION` in `rocknix/package.mk` to the new commit and update
`PKG_SHA256` (`curl -sL https://github.com/BuechlerA/minlaunch/archive/<commit>.tar.gz | sha256sum`).

## Try it on an official ROCKNIX image

`tools/patch-official-image.sh` adds minlaunch to an official SM8250 image without building ROCKNIX.
Run it as root on an aarch64 Linux machine:

```bash
sudo tools/patch-official-image.sh ROCKNIX-SM8250.aarch64-<date>.img.gz /path/to/retroarch-assets out/
```

It runs the tests against the image's own libraries before repacking it.

## Develop on a PC

Needs SDL2, SDL2_image and SDL2_ttf development packages
(on Debian/Ubuntu: `libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev fonts-dejavu-core`).

```bash
make test
```

This builds minlaunch, drives it off-screen with scripted button presses at 1920 × 1080, checks the launch commands it
would run, and saves screenshots in `out/screens/`. `minlaunch --script ... --record FILE` writes every frame, which
`tools/make-demo-video.py` turns into a demo video with a mock game library.

## Layout

| Path | What |
|---|---|
| `src/` | The launcher (`minlaunch.c`, one file, C and SDL2) |
| `scripts/` | Start script, EmulationStation switch, Tools entry, `make-consoles` |
| `config/` | Default emulators, RetroArch menu trim, console art list |
| `fonts/` | Rubik (OFL) |
| `test/` | Off-screen tests |
| `rocknix/` | ROCKNIX package recipe, patches and installer |
| `tools/` | Official-image patcher, demo video recorder |

## License

minlaunch is free software under the GPL, version 2 or later ([LICENSE](LICENSE)).
The Rubik font is under the SIL Open Font License. The console silhouettes are from RetroArch's assets (CC BY 4.0) and
are added at build time with their credit. minlaunch is inspired by MinUI but contains none of its code or assets, and is
not affiliated with MinUI or ROCKNIX. Details are in [NOTICE.md](NOTICE.md).
