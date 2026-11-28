# minlaunch

A clean, fast game launcher for [ROCKNIX](https://rocknix.org) handhelds, made for the Retroid Pocket 5.
It shows one simple list of your systems and games, starts them right away, and lets you resume where you left off.
Every emulator ROCKNIX ships keeps working.

[![minlaunch in motion. Click for the full demo video.](docs/demo-preview.gif)](docs/minlaunch-demo.mp4)

[Watch the demo](docs/minlaunch-demo.mp4) (69 s, recorded from minlaunch with a mock game library).

| Main list | Game list | Recently Played |
|---|---|---|
| ![Main list](docs/main-list.png) | ![Game list with a resume point](docs/game-list.png) | ![Recently Played](docs/recently-played.png) |

## Quick install

You need a handheld that already runs ROCKNIX ([how to install it](#install-rocknix-on-the-retroid-pocket-5)) and is on Wi-Fi.

1. **Download** [Install-minlaunch.sh](https://github.com/BuechlerA/minlaunch/releases/latest/download/Install-minlaunch.sh).
2. **Copy it to the handheld.** On your computer, open the handheld's network share and put the file in
   `games-roms` → `ports`.
   - Mac: Finder → **Go → Connect to Server** → `smb://<IP address>`
   - Windows: File Explorer → `\\<IP address>`

   The handheld's IP address is in EmulationStation's network settings.
3. **Run it.** On the handheld, restart (or update the game lists), then open **Ports → Install-minlaunch**.
   minlaunch starts a few seconds later.

[![Quick install: copy one file, start it from Ports, and minlaunch starts. Click for the full video.](docs/quick-install-preview.gif)](docs/minlaunch-quick-install.mp4)

[Watch the quick install](docs/minlaunch-quick-install.mp4) (34 s; the computer and handheld screens in it are drawings).

<details>
<summary>Install over SSH instead</summary>

```bash
ssh root@<IP address>
curl -fsSLo /tmp/install.sh https://github.com/BuechlerA/minlaunch/releases/latest/download/Install-minlaunch.sh && bash /tmp/install.sh
```

</details>

**Update:** run a newer installer the same way. **Remove:** Tools → Uninstall minlaunch.

<details>
<summary>What the installer changes</summary>

- It puts minlaunch in `/storage/.config/minlaunch/app`, on the storage partition that ROCKNIX updates leave alone.
  No system files change.
- It makes the frontend service start minlaunch: `/storage/.config/system.d/essway.service.d/minlaunch.conf`.
- It adds **Switch to Minimal UI** and **Uninstall minlaunch** to Tools, and sets `ui.frontend=minlaunch`.
- At each start, minlaunch makes copies of ROCKNIX's `start_es.sh` and `runemu.sh` with its two small changes. If a future
  ROCKNIX changes those files too much, it starts EmulationStation instead.
- The installer checks its own checksum, only runs on ROCKNIX (aarch64), and logs to `/storage/.config/minlaunch/install.log`.

</details>

## Using minlaunch

| Button | Does |
|---|---|
| D-pad | Move. Hold to scroll. |
| A | Open a system, or start a game from the beginning |
| X | Resume a game where you quit (games with a dot after the name) |
| B | Back |
| Left / Right | Page up / down |
| L1 / R1 | Jump to the previous / next letter |

- **Resume:** quitting a game saves a resume point. A game that was running when you powered off continues at the next start.
- **In a game,** RetroArch's menu is trimmed to Resume, Restart, Save/Load State, Options and Close. Close returns to the list.
- **Settings** (Wi-Fi, SSH, emulator options) are in EmulationStation: **Tools → Switch to EmulationStation**.
  Come back with **Tools → Switch to Minimal UI**.
- Only systems with games are listed. Names are cleaned up ("Golden Sun (USA, Europe)" shows as "Golden Sun"), a `.cue`
  hides its `.bin` files, and a folder with a matching `.m3u` shows as one game.
- PSP, DS, Dreamcast and Saturn games run in RetroArch, so they get resume points too.
- If A and B feel swapped, run `set_setting minlaunch.confirm south` over SSH and restart.

## Install ROCKNIX on the Retroid Pocket 5

Do this once, if your RP5 doesn't run ROCKNIX yet. You need a microSD card of 4 GB or more.

1. **Write ROCKNIX to the card.** Download the `ROCKNIX-SM8250…img.gz` image from
   [ROCKNIX's releases](https://github.com/ROCKNIX/distribution/releases) and write it with
   [balenaEtcher](https://etcher.balena.io) or [Raspberry Pi Imager](https://www.raspberrypi.com/software/).
2. **Install the bootloader, in Android.** Put the card in, copy its `openabl` folder to internal storage, then open
   **Settings → Handheld Settings → Advanced → Run Script as Root** and run `backup_abl.sh`, then `flash_abl.sh`.
   Keep the backup: `restore_backup_abl.sh` puts the original bootloader back.
3. **Start ROCKNIX.** Restart while holding **Vol−**, pick **Retroid Pocket 5** (or **Retroid Pocket 5 Visionox**),
   and choose **Start**.

Put your games in `roms/<system>` on the card, for example `roms/gba`. Holding **Vol−** at power-on picks ROCKNIX;
a normal start goes to Android. Then do the [Quick install](#quick-install).

<details>
<summary>Optional: move ROCKNIX to internal storage</summary>

Turn on SSH in EmulationStation's settings (the root password is there too), connect with `ssh root@<IP address>` and run
`installtointernal`. It asks how much space to keep for Android, then copies ROCKNIX over, minlaunch included.
**It wipes Android's user data**, like a factory reset, so back up first. ROCKNIX recommends it only if you could recover
the device if something goes wrong.

</details>

## Troubleshooting

- **minlaunch doesn't appear:** check `/storage/.config/minlaunch/install.log` and `/var/log/start_es.log`.
- **A game doesn't start:** see `/tmp/launch_error.log`.
- **Something else:** please [open an issue](https://github.com/BuechlerA/minlaunch/issues) and attach those files.

## For developers

### Add it to a ROCKNIX build

```bash
git clone https://github.com/ROCKNIX/distribution rocknix
git clone https://github.com/BuechlerA/minlaunch
minlaunch/rocknix/install.sh rocknix
cd rocknix && make SM8250
```

`install.sh` adds the package recipe (`projects/ROCKNIX/packages/ui/minlaunch/package.mk`) and the three small ROCKNIX
changes in `rocknix/patches/`. The recipe downloads a pinned commit of this repository and checks its `PKG_SHA256`.
Add `--local` to build your unpushed changes, and `--arm64-host` when building on an arm64 machine.
To move to a newer commit, update `PKG_VERSION` and `PKG_SHA256`
(`curl -sL https://github.com/BuechlerA/minlaunch/archive/<commit>.tar.gz | sha256sum`).

### Try it on an official ROCKNIX image

```bash
sudo tools/patch-official-image.sh ROCKNIX-SM8250.aarch64-<date>.img.gz /path/to/retroarch-assets out/
```

Adds minlaunch to an official SM8250 image on an aarch64 Linux machine, after testing it against the image's libraries.

### Develop on a PC

```bash
make test
```

Needs the SDL2, SDL2_image and SDL2_ttf development packages
(Debian/Ubuntu: `libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev fonts-dejavu-core`).
It builds minlaunch, drives it off-screen at 1920 × 1080 with scripted button presses, checks the commands it would run,
and saves screenshots in `out/screens/`.

| Path | What |
|---|---|
| `src/` | The launcher: `minlaunch.c`, one file of C and SDL2 |
| `config/`, `fonts/`, `scripts/` | Default emulators, RetroArch menu trim, console art list, Rubik font, start scripts |
| `installer/` | The one-file installer and its start and uninstall scripts |
| `rocknix/` | ROCKNIX package recipe, patches and `install.sh` |
| `test/` | Off-screen tests |
| `tools/` | Release and installer builder, image patcher, video recorders |

## License

minlaunch is free software under the GPL, version 2 or later ([LICENSE](LICENSE)). The Rubik font is under the
SIL Open Font License, and the console silhouettes come from RetroArch's assets (CC BY 4.0), with credit.
minlaunch is inspired by MinUI but contains none of its code or assets, and is not affiliated with MinUI or ROCKNIX.
Details: [NOTICE.md](NOTICE.md).
