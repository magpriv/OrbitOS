# OrbitOS

OrbitOS gives the PSP a fast, modern interface in place of Sony's menu. It runs on consoles with the ARK-4 or [ARK-5](https://github.com/PSP-Arkfive/ARK-5) custom firmware and lives entirely on the memory stick: the PSP's internal memory is never touched.

Current version: **2.0** ([what's new](release-notes/OrbitOS%202.0/Release%20notes.txt))

## Screenshots

| | |
|:---:|:---:|
| ![Home](screenshots/home.png)<br>Home | ![Games](screenshots/games.png)<br>Games |
| ![Music](screenshots/music.png)<br>Music | ![Photos](screenshots/photos.png)<br>Photos |
| ![PS button](screenshots/ps-button.png)<br>PS button panel | ![Power saving](screenshots/power-saving.png)<br>Power saving |
| ![Statistics](screenshots/statistics.png)<br>Statistics | ![Saved games](screenshots/saved-games.png)<br>Save data backup |

*Screenshots of version 2.0, taken in an emulator with sample games, songs and photos.*

## Features

- **Everything in one place:** games (homebrew, ISO/CSO and PS1), music, photos, videos and files.
- **Home screen:** the PSP starts in OrbitOS and returns to it when you quit a game.
- **PS button panel:** in the menus and inside games.
- **Save data backup:** copies all your saves and restores one or all of them.
- **Statistics:** total play time, the last 7 days and your most played games.
- **Look:** five colours, and your own photo as the Home background.
- **Power saving:** switched by hand, or automatically below the battery level you choose.
- **Overclock:** games at 333 MHz, with a switch in the PS button panel.
- **USB mode:** copy files from your computer without leaving OrbitOS.
- **Updates from the PSP:** files are checked before and after copying.
- **9 languages:** English, Italian, Spanish, French, German, Portuguese, Russian, Chinese and Japanese.

## Requirements

- A PSP with ARK-4 or ARK-5 already installed. ARK-5 needs OrbitOS 2.0 or later.
- About 20 MB free on the memory stick.
- Battery at 15% or more.

| Model | Status |
|---|---|
| PSP-3004 | Tested on the console, with ARK-5 (5.3) |
| PSP-1000 | OrbitOS tested only in an emulator |
| Other models | Not tested |

## Installation

1. Connect the PSP to your computer (Settings > USB Connection).
2. Copy the `ready-installer/OrbitInstaller` folder to `PSP/GAME` on the memory stick.
3. Version 2.0 is already inside. To use another version, put its folder there. If there is more than one, the installer lets you choose.
4. Disconnect the PSP and open **Game > Memory Stick > OrbitOS Installer**.
5. Choose whether the PSP should start in OrbitOS, then press **X**.

Your games, saves and settings stay as they are. ARK's original menu is kept as `VBOOT.ARK.PBP`.

If the PSP turns off halfway through, open the installer again and repeat the installation.

> The installer has only been tested in an emulator, not yet on a real PSP. Back up your memory stick before using it.

## Updating

1. Turn on USB mode in OrbitOS.
2. Copy the three files of the new version (`EBOOT.PBP`, `orbithome.prx`, `UPDATE.TXT`) to the `ORBIT_UPDATE` folder on the memory stick.
3. Eject the PSP from your computer: the updates screen opens.

## Going back to Sony's menu

- **For a moment:** PS button > **Sony menu**.
- **For good:** Settings > Home screen > **Sony**.
- **If OrbitOS doesn't start, with ARK-5:** turn the PSP off completely, then turn it on while holding **SELECT**.
- **If OrbitOS doesn't start, with ARK-4:** turn the PSP off completely, hold **R** and turn it on, then Custom Firmware Settings > Autoboot Launcher > **Disabled**.

## Known limits

- On the PSP-1000, with the heaviest games, Sony's screen may appear instead of the PS button panel.
- While a game has a save window open, ARK doesn't allow quitting: close it and try again.
- Save data backups are on the same memory stick, so it's best to copy `ORBIT_BACKUP` to your computer too.
- Charging over USB is intermittent: a wall charger is better.
- The power saving and overclock switches inside games have only been tested in an emulator.
- Updates are checked for damaged files, but they aren't signed: only install files you trust.

## Contents

| Folder | Contents |
|---|---|
| `ready-installer/` | The installer to copy to the PSP, with version 2.0 |
| `release-notes/` | What's new and fixed in each version |
| `screenshots/` | The pictures on this page |
| `installer/`, `plugin/` | Source of the installer and of the in-game plugin |
| `lang/` | Texts in the 9 languages |
| `fonts/` | Font licences (the font files must be added by hand) |
| `assets/`, `tools/`, `test/`, `vendor/` | Icons, tools, tests and ARK-4 files |
| Main folder | OrbitOS source |

## Building

You need a Linux environment (WSL is fine) with [pspdev](https://github.com/pspdev/pspdev) and Python 3 with Pillow.

Three things are not included and must be added by hand:

- `vendor/ark/lib/libpspsystemctrl_user.a`, from the ARK-4 package (`PC/sdk/lib`);
- `plugin/lib/libpspsystemctrl_kernel.a`, from the same package (only needed for the plugin);
- three fonts in `fonts/`, with these names: `Manrope.ttf` (from [manrope](https://github.com/google/fonts/tree/main/ofl/manrope)), `NotoSansSC.ttf` (from [notosanssc](https://github.com/google/fonts/tree/main/ofl/notosanssc)) and `NotoSansJP.ttf` (from [notosansjp](https://github.com/google/fonts/tree/main/ofl/notosansjp)). On GitHub they are called `Manrope[wght].ttf`, `NotoSansSC[wght].ttf` and `NotoSansJP[wght].ttf`, so rename them.

```bash
export PSPDEV="$HOME/pspdev" PATH="$HOME/pspdev/bin:$PATH"
mkdir -p build
make package
```

The program ends up in `build/card/PSP/GAME/OrbitOS`. The in-game plugin is in `plugin/`: run `python3 plugin/bake.py` first, then `make` in that folder. The installer is in `installer/`.

To create an update package:

```bash
python3 tools/make_update.py 2.0 output-folder EBOOT.PBP orbithome.prx
```

## Licence and credits

OrbitOS is released under the **GPL-3.0** licence (see `LICENSE`).

- It uses the [ARK-4](https://github.com/PSP-Archive/ARK-4) library (GPL-3.0).
- Fonts: [Manrope](https://github.com/google/fonts/tree/main/ofl/manrope) and [Noto Sans](https://github.com/google/fonts/tree/main/ofl/notosanssc) (SIL Open Font License, texts in `fonts/`).
- Icons: [Phosphor Icons](https://phosphoricons.com) (MIT).

An amateur project, not affiliated with Sony. Use it at your own risk.
