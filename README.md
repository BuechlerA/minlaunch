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

## Quick install

minlaunch installs on a handheld that already runs [ROCKNIX](https://rocknix.org), in seconds, with one file.
Nothing to build, and no system files change.

[![Quick install: copy one file, start it from Ports, and minlaunch starts. Click for the full video.](docs/quick-install-preview.gif)](docs/minlaunch-quick-install.mp4)

**[Watch the quick install video](docs/minlaunch-quick-install.mp4)** (34 seconds). The computer and handheld screens in it
are mock drawings; the launcher at the end is the real one.

1. Install ROCKNIX on the handheld the usual way, if it doesn't run it yet (for the Retroid Pocket 5, see
   [Install on the Retroid Pocket 5](#install-on-the-retroid-pocket-5) with the official image).
2. Download **[Install-minlaunch.sh](https://github.com/BuechlerA/minlaunch/releases/latest/download/Install-minlaunch.sh)**.
3. Connect the handheld to Wi-Fi. Then copy the file to its `games-roms` share, into the `ports` folder:
   - Mac: Finder → **Go → Connect to Server** → `smb://<the handheld's IP address>`
   - Windows: File Explorer → `\\<the handheld's IP address>`
   The IP address is in EmulationStation's network settings.
4. On the handheld, restart it (or update the game lists in EmulationStation's menu), open **Ports** and start
   **Install-minlaunch**. minlaunch starts a moment later.

With SSH instead of steps 3 and 4:

```bash
ssh root@<the handheld's IP address>
curl -fsSLo /tmp/install.sh https://github.com/BuechlerA/minlaunch/releases/latest/download/Install-minlaunch.sh && bash /tmp/install.sh
```

To update, run a newer installer the same way. To go back to EmulationStation for a while, use
**Tools → Switch to EmulationStation**. To remove minlaunch completely, use **Tools → Uninstall minlaunch**.

<details>
<summary>What the installer changes</summary>

- It puts minlaunch in `/storage/.config/minlaunch/app` (the storage partition, which ROCKNIX updates don't touch).
- It adds one setting to start minlaunch instead of EmulationStation:
  `/storage/.config/system.d/essway.service.d/minlaunch.conf`.
- It adds **Switch to Minimal UI** and **Uninstall minlaunch** to Tools, and sets `ui.frontend=minlaunch`.
- At each start, minlaunch makes copies of ROCKNIX's `start_es.sh` and `runemu.sh` with its two small changes, from the
  files of the ROCKNIX version you run. If a future ROCKNIX changes those files too much, it falls back to EmulationStation.
- The installer checks its own checksum, refuses to run anywhere but ROCKNIX on aarch64, and logs to
  `/storage/.config/minlaunch/install.log`.

</details>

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

## Install on the Retroid Pocket 5

You need a microSD card of 4 GB or more the first time. ROCKNIX's only supported way onto the RP5's internal storage
is a tool that runs from a copy already booted off an SD card.

**1. Write the image to the SD card**

Open the `.img.gz` from either section above in [balenaEtcher](https://etcher.balena.io) or
[Raspberry Pi Imager](https://www.raspberrypi.com/software/). Both unpack it themselves. Pick the SD card and write.
This erases the card.

**2. Install the ROCKNIX bootloader (once, in Android)**

1. Put the card in the RP5 and start Android as usual.
2. Copy the `openabl` folder from the card to Android's internal storage.
3. Open **Settings → Handheld Settings → Advanced → Run Script as Root**.
4. Run `backup_abl.sh` first, then `flash_abl.sh`. Keep the backup it makes: `restore_backup_abl.sh` uses it to put
   back the original bootloader.

**3. Start ROCKNIX from the card**

1. Restart while holding **Vol−**.
2. Under **Device model**, pick **Retroid Pocket 5**, or **Retroid Pocket 5 Visionox** if your unit has that screen.
3. Choose **Start**. It boots straight into minlaunch.
4. Copy your games into `roms/<system>` on the card, for example `roms/gba`.

From then on, holding **Vol−** at power-on lets you choose ROCKNIX, and a normal start goes to Android.

**4. Optional: move it to internal storage**

1. Go to **Tools → Switch to EmulationStation** and turn on Wi-Fi and SSH in its settings. The root password is there too.
2. Connect with `ssh root@<the RP5's IP address>` and run `installtointernal`.
3. It asks how much space to leave for Android's data, shrinks that partition, and copies ROCKNIX over, minlaunch included.
4. **This wipes Android's user data**, like a factory reset, so back up anything you need first. Android itself stays installed.
5. Afterwards you can remove the card. ROCKNIX recommends this step only for people who could recover the device if
   something goes wrong.

If something looks wrong, these files help: `/var/log/start_es.log`, `/tmp/launch_error.log` and the folder
`/storage/.config/minlaunch/`.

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
| `installer/` | The one-file installer for a running ROCKNIX, and its start and uninstall scripts |
| `rocknix/` | ROCKNIX package recipe, patches and installer |
| `tools/` | Release and installer builder, official-image patcher, demo and quick-install video recorders |

## License

minlaunch is free software under the GPL, version 2 or later ([LICENSE](LICENSE)).
The Rubik font is under the SIL Open Font License. The console silhouettes are from RetroArch's assets (CC BY 4.0) and
are added at build time with their credit. minlaunch is inspired by MinUI but contains none of its code or assets, and is
not affiliated with MinUI or ROCKNIX. Details are in [NOTICE.md](NOTICE.md).
