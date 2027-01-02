# A Koopa's Revenge 2 3DS

A native Nintendo 3DS port of **A Koopa's Revenge 2**, Lambta's Flash sequel. You
are a koopa again, this time rescuing the seven Koopalings across five worlds of
Mario's kingdom.

This is not an emulator. The game's SWF is recompiled ahead of time:
its vector art is rasterized into textures, its timelines become C tables, and its
ActionScript becomes C functions. A small runtime then plays all of that the way
Flash Player 8 did, drawing on the 3DS GPU at the original 30 fps. It is the
same method, and largely the same runtime, as
[A Koopa's Revenge 3DS](https://github.com/bavrumov/koopas-revenge-3ds).

**Status: 1.0.6** (1.0.1 fixes the `.cia`'s music: stutter, silence after sleep, a freeze on quit; 1.0.2 ignores the press or touch that closes the pause menu; 1.0.3 speeds up 1-5's rain, extends its water and clouds to the widescreen edges, and adds scroll bars to the medals and level lists; 1.0.4 fixes mirrored sprites drawn upside down, such as the 1-6 boss; 1.0.5 speeds up 3-1's bubbles; 1.0.6 speeds up the snow and 4-3's ice blocks). Plays on an Old 3DS at the original 30 fps almost throughout
(tested through the tutorial, the airship hub, 1-1 and 1-2, and every level's start
on the desktop build). Brief dips happen when a new area's art loads.

<p align="center">
  <img src="meta/banner.png" alt="banner" width="384">
</p>

## Features

- Every level of the five worlds, the hub, the switch palaces and the secret levels, with the original music and sounds
- **Widescreen top screen.** Levels are drawn at 0.6x, so the full height fits and you see more of the level to each side than Flash showed. At a room's walls the screen is closed off where the original's camera stops, and the game's wipe covers the whole screen
- **A bottom screen that adds to the game:**
  - in levels: the level's name, lives, coins, star coins, your item box, Koopalings rescued, medals and the button map
  - on the map and in the game's menu: which buttons do what (the game says "press P": that's SELECT)
  - a frame-rate counter
  - in menus and dialogs: a touch copy of the screen, so you can tap the buttons (the save-file screens are mouse-only in the original)
  - START pauses: resume, save / load state, level select, medals, music on/off, exit
- **Level select:** jump to any level you have beaten, as the hub doors would
- **The game's 20 medals**, kept on the SD card, with a note on the top screen when you earn one
- The game's three save files, kept on the SD card. Save from its own pause menu (SELECT) on the map screen, as in the original
- **Save state (suspend):** one slot, anywhere, even mid-level: START → Save state, and Load state later, also after restarting the game. It never touches the game's own save files.
- Runs on Old and New 3DS

## Install

### `.cia` (HOME Menu)

Scan this with FBI (*Remote Install → Scan QR Code*) to download and install the latest release:

<p align="center">
  <img src="meta/qr_cia.png" alt="QR code for the latest .cia" width="200">
</p>

Or download `koopas_revenge_2_3ds.cia` from the [releases](../../releases) page and install it with FBI,
or put it in `/cias/` on the SD card and install it from FBI's *SD* browser.

The QR code links to the latest release, so scanning it again always gets the newest version.

**Updating:** an installed `.cia` doesn't update itself. Install the new one over it, by scanning
the QR code again or from `/cias/`: it has the same title ID, so it replaces the old version. Saves live in `sdmc:/3ds/koopas_revenge_2_3ds/`,
so updating keeps them, and the `.3dsx` and the `.cia` share them. A save state made by an older
version may not load in a newer one (the port says so); the game's own save files always carry over.

### `.3dsx` (Homebrew Launcher)

Copy `koopas_revenge_2_3ds.3dsx` to `/3ds/` on your SD card and start it from the Homebrew Launcher.

Saves and a log are written to `sdmc:/3ds/koopas_revenge_2_3ds/`.

## Controls

| 3DS | Game |
|---|---|
| D-Pad / Circle Pad | Move; Up enters doors and pipes; menus |
| A / B | Jump; OK in menus |
| X / Y | Attack (hold to dash, if you turn that on) |
| L / R | Use the item box |
| SELECT | The game's pause menu (save, skins, options, cheats) |
| START | The port's pause menu (bottom screen) |
| Touch | The bottom screen's copy of the menus |
| L + R + SELECT | The original's X + Y cheat (lives) |
| L + R + START | Quit |

The game's Controls screen offers seven keyboard layouts. Pick any: the buttons above
stay the same, because they press whatever keys the chosen layout uses.

## Building

You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) with `3ds-dev`. The
converted assets are committed, so the game builds without the SWF:

```sh
make            # koopas_revenge_2_3ds.3dsx
make cia        # koopas_revenge_2_3ds.cia (needs makerom and bannertool on PATH)
```

To regenerate the assets from the original movie, you need Python 3, cairo, ffmpeg and
vorbis-tools:

```sh
python3 -m venv tools/.venv && tools/.venv/bin/pip install -r tools/requirements.txt
make assets     # downloads the SWF from lambta.co, checks its hash, converts it
```

`make host` builds a desktop version of the runtime (no window: it writes PNG frames).
It is used to test the recompiled game quickly:

```sh
build/host/koopa --frames 300 --click "60:275;200" --dump build/frames --every 10
```

## How it works

| Stage | Tool | Output |
|---|---|---|
| Parse the SWF (Flash 8, 550x400, 30 fps) | `tools/swf.py` | characters, timelines, clip events, filters |
| Disassemble ActionScript 2 bytecode | `tools/avm1.py` | 7,311 scripts, 666 functions |
| Rasterize shapes and morphs at the largest size each is drawn, in 256 px tiles | `tools/shapes.py` (cairo) | `romfs/shapes.pak` (7,517 images) |
| Bake device fonts (Liberation, metric-compatible with Arial/Times/Courier) | `tools/fonts.py` | glyph atlases |
| Convert sounds (long MP3 → Ogg Vorbis music, short MP3 → PCM effects) | `tools/audio.py` | `romfs/sounds.pak` |
| Write timelines as C tables and each script as a C function | `tools/gen.py` | `source/gen/` |

At run time, `source/runtime/` implements the Flash 8 display list (case-sensitive names,
`attachMovie`, `swapDepths`, depth-ordered timelines), `gotoAndPlay`/`gotoAndStop` with
correct object reuse, AVM1 values, objects, prototypes and closures, `hitTest`, buttons,
`SharedObject`, `Color`, text fields, and the glow and colour-matrix filters the game uses.
Garbage is collected between frames. `source/3ds/` draws with citro3d, applies Flash
colour transforms in the texture combiners, uses the stencil buffer for masks, and plays
audio with NDSP.

The game's Newgrounds medals are kept by the port: the Newgrounds API is a stub that
records them in `medals.txt`. Nothing goes over the network.

Performance notes (what was tried on the Old 3DS, what helped, what didn't) are in
`docs/perf-notes.md`.

Diagnostics: the log in `sdmc:/3ds/koopas_revenge_2_3ds/log.txt` notes the frame rate every
ten seconds and any frame over 50 ms, with where the time went. The pause screen shows
the last frame's time and the texture memory in use.

## Credits

- **A Koopa's Revenge 2** © Lambta. The original game is free to play at [lambta.co](https://lambta.co/)
- Port structure inspired by Rena-Studios' Flash-to-3DS ports
- [stb_image, stb_vorbis](https://github.com/nothings/stb) by Sean Barrett (public domain)
- [Liberation Fonts](https://github.com/liberationfonts/liberation-fonts) (SIL Open Font License)
- [libctru](https://github.com/devkitPro/libctru) and [citro3d](https://github.com/devkitPro/citro3d)

This is a fan project and is not affiliated with Lambta or Nintendo. Mario and related
characters are trademarks of Nintendo.
