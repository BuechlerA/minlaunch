# Licenses and credits

## minlaunch

minlaunch's own code, scripts and configuration are licensed under the
**GNU General Public License, version 2 or later** (GPL-2.0-or-later). The full text is in [LICENSE](LICENSE).
Each source file carries an `SPDX-License-Identifier` line.

GPL-2.0-or-later matches ROCKNIX, the distribution minlaunch runs on, so minlaunch can be shipped as a ROCKNIX package
and its changes to ROCKNIX files can be offered back upstream.

## Third-party material in this repository

| What | Author | License | Notes |
|---|---|---|---|
| `fonts/Rubik-Medium.ttf`, `Rubik-Bold.ttf`, `Rubik-Black.ttf` | The Rubik Project Authors ([googlefonts/rubik](https://github.com/googlefonts/rubik)) | SIL Open Font License 1.1, in [fonts/OFL.txt](fonts/OFL.txt) | Static weights made from the variable font. Rubik has no Reserved Font Name. See [fonts/README.md](fonts/README.md). |
| `rocknix/patches/*.patch` | Changes to files of [ROCKNIX](https://github.com/ROCKNIX/distribution), Copyright ROCKNIX | GPL-2.0-or-later, the license of the files they change | Two small hooks (`start_es.sh`, `runemu.sh`), the SM8250 package list, and optional fixes for building ROCKNIX on an arm64 machine. |

The one-file installer (`Install-minlaunch.sh` in the releases) carries the same built files as the release archive,
with the same license files. On the device, it makes copies of ROCKNIX's `start_es.sh` and `runemu.sh` with minlaunch's
two changes, from the user's own ROCKNIX; those copies stay under ROCKNIX's GPL-2.0-or-later.

## Third-party material used at build time (not in this repository)

| What | Author | License | How it is used |
|---|---|---|---|
| Console silhouettes: RetroArch's "monochrome" XMB icons | libretro / RetroArch assets contributors ([libretro/retroarch-assets](https://github.com/libretro/retroarch-assets)) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | `scripts/make-consoles` copies the icons listed in `config/consoles.map`, renames them, removes editor metadata and sets their fill to white. It installs them with `ATTRIBUTION.txt`, which names the source and these changes, and with the license text. |
| DejaVu Sans Bold (fallback font only) | DejaVu fonts team | Bitstream Vera / DejaVu license | Copied from ROCKNIX's `dejavu` package. |
| SDL2, SDL2_image, SDL2_ttf | Sam Lantinga and contributors | zlib | Linked as shared libraries. |

## MinUI

minlaunch is inspired by the minimalism of [MinUI](https://github.com/shauninman/MinUI) by Shaun Inman.
MinUI does not publish a license, so all of its rights are reserved. minlaunch therefore contains **no MinUI code, assets,
text, artwork or branding**. It is a separate program, written from scratch, with its own name and look.
minlaunch is not affiliated with or endorsed by MinUI or its author.

## ROCKNIX

minlaunch is made to run on [ROCKNIX](https://rocknix.org), but it is not part of ROCKNIX and is not affiliated with or
endorsed by the ROCKNIX team. ROCKNIX's logo and branding are licensed CC BY-NC-SA 4.0. minlaunch does not include or use them.

## Trademarks

Console, handheld and company names (for example Nintendo, Game Boy, PlayStation, Sega, Retroid) are trademarks of their
owners. minlaunch uses them only to name the systems a game belongs to. The background art is generic silhouettes of the
hardware from retroarch-assets. Icons in that set that are logos rather than hardware are left out of `config/consoles.map`
on purpose.

## Games

minlaunch includes no games, BIOS files or other copyrighted game content. The screenshots in `docs/` and the demo video
show a mock library: empty files named like real games.
