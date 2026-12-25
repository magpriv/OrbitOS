# Making Capsule the home screen (ARK-4 custom launcher)

Written 17 Dec 2026. **Nothing here has been done to the card.** No card or ARK file was touched; the script and Capsule 0.4.1 were tested on fake folders and in the emulator only.

**Where this comes from.** The ARK-4 source (github.com/PSP-Archive/ARK-4, commit 7c03c37, 2 Aug 2026) and the ARK files in `the ARK-4 release folder ` (dated May 2026, the set on the card). The source is a little newer than the card's binaries; the launcher code path is old and stable, but treat the two points marked **(check)** as unproven until tried on the PSP.

## The answer in short
- **Yes.** With ARK's `launcher` setting on, quitting any game comes back to `ms0:/PSP/SAVEDATA/ARK_01234/VBOOT.PBP` instead of Sony's menu. If that file is Capsule, you land in Capsule. It also starts Capsule at power-on.
- It is two things, both on the Memory Stick: **one file** (`VBOOT.PBP`) and **one line** (`always, launcher, on` in `ARK_01234/SETTINGS.TXT`). Nothing is written to the PSP itself.
- There are four separate ways back to Sony's menu, and two of them work even if Capsule is broken.

## How it works (from the source)
| What | Where in ARK | Meaning |
|---|---|---|
| The setting | `core/systemctrl/src/plugin.c` (`launcher` → `se_config.launcher_mode`), read from `ARK_01234/SETTINGS.TXT` at every start, before Sony's menu loads | One line turns it on or off. It is re-read each time anything starts, so a change takes effect on the next exit or reboot. |
| The redirect | `core/systemctrl/src/loadercore.c` (hook on `vsh_module`) | Every time the PSP is about to show Sony's menu (power-on, or a game quitting), ARK instead calls `sctrlArkExitLauncher()`. |
| What gets started | `core/systemctrl/src/exitgame.c` `sctrlArkExitLauncher()` | Runs `<ARK folder>/VBOOT.PBP` as a normal homebrew (apitype 0x141). Capsule needs no special build to be it. |
| Quit combos in a game | same file | **L + R + START + Down** = quit to the launcher. HOME > Quit does the same thing in launcher mode. |
| Recovery | `loader/rebootex/main.c` (cIPL), `exitgame.c` | **Hold R while powering on from fully off**: ARK's recovery menu (`RECOVERY.PRX`, which is on the card). It ignores SETTINGS.TXT and plugins. It has "Custom Firmware Settings > Autoboot Launcher". |
| No custom firmware at all | `loader/rebootex/main.c` | **Hold HOME while powering on from fully off**: the cIPL steps aside and plain Sony 6.61 boots. |
| Skip settings once | `exitgame.c` `checkControllerInput()` | Holding **SELECT** while something starts skips SETTINGS.TXT for that start, so `launcher` counts as off. **(check)** |
| The XMB's own door | `extras/modules/xmbctrl/main.c` | Sony's menu has a **Custom Launcher** item under Game that runs `VBOOT.PBP`, and **Settings > Custom Firmware Settings > Autoboot Launcher** to flip the setting. Both work with `launcher` off. |

Two things to know:
1. **In launcher mode, "exit" always means "restart the launcher".** ARK's own menu behaves the same. A plain quit from Capsule would just restart Capsule. To reach Sony's menu the `launcher` line has to be off at that moment, which is what Capsule's "Sony's menu" item does (see "What Capsule does about it").
2. **Never leave `launcher` on with no `VBOOT.PBP` in the folder.** ARK then asks for Sony's menu, which redirects to the launcher again; from the source that looks like a restart loop **(check)**. It is not a brick (HOME or R at power-on, or taking the card out, gets you in), but avoid it: always copy, never move or delete.

## Before anything: film the before
Power on to Sony's menu, open a game, quit, land on Sony's menu. That is the shot this change replaces.

## Install: one script, four separate commands
`src/tools/install_launcher.py` does the steps below from the Mac, with the PSP in **Settings > USB Connection**. `<card>` is the mounted Memory Stick (for example `/Volumes/Untitled`); it is never guessed. Add `--dry-run` to any command to see exactly what it would do with nothing written. Run from `capsule/`:

| Command | What it does |
|---|---|
| `tools/install_launcher.py status <card>` | Shows the launcher line, what `VBOOT.PBP` is, and the backups. Changes nothing. |
| `tools/install_launcher.py backup <card>` | Copies the whole `PSP/SAVEDATA/ARK_01234` folder (33 files, about 3.8 MB) to `capsule/build/card-backup-ark-<date>/`, reads every file back against the card (SHA-256) and writes `BACKUP-MANIFEST.txt`. Refuses if the folder exists, or if Capsule is already installed (that would not be the original). |
| `tools/install_launcher.py stage1 <card>` | **Swap the file, setting untouched (no risk, fully testable).** ARK's own menu is written as `VBOOT.ARK.PBP` (from the checked backup), Capsule (`build/card/.../EBOOT.PBP`) as `VBOOT.PBP`. |
| `tools/install_launcher.py stage2 <card>` | **Turn it on.** Changes `always, launcher, off` to `on`. Refuses unless `VBOOT.PBP` is this Capsule build. |
| `tools/install_launcher.py off <card>` | Turns the line off again, files left in place. |
| `tools/install_launcher.py rollback <card>` | Puts every file of `ARK_01234` back from the backup, removes `VBOOT.ARK.PBP` and `SETTINGS.BAK`, and checks all 33 files match. |

What the script guarantees: it writes nothing outside `ARK_01234`; stage1, stage2, off and rollback refuse without a backup whose every file still matches its manifest; `SETTINGS.TXT` gets one value changed and every other byte kept (on is 713 bytes, off is the original 714); each file is written under a temporary name, checked, then renamed over the old one, so nothing is ever missing or half written.

**Tested on a fake card folder only** (a copy of `the ARK-4 release folder ARK_01234`): backup, each refusal, stage 1, stage 2, off (byte-identical to the original again), rollback (the whole folder byte-identical to before), and a tampered backup being rejected. Not run against the real card.

**The order on the day**
1. `status`, then `backup`. Copy the new `EBOOT.PBP` into `PSP/GAME/Capsule` as usual (that folder stays: Capsule keeps its settings, log, art and thumbnails there even when it runs as the launcher).
2. `stage1 --dry-run`, read it, then `stage1`. Eject, press ○.
3. On the PSP: **Game > Custom Launcher**. Capsule should open with your play times. Start Briarwatch and quit: you land on Sony's menu, because the setting is still off. In Capsule > Files, `PSP/SAVEDATA/ARK_01234/SETTINGS.TXT` should still open as ARK's own list of settings.
4. Turn it on, either way: in Capsule, **Settings > Home screen > Capsule**; or USB again and `stage2`.
5. Quit a game, and restart the PSP: both should land in Capsule. Film it.

## Getting back
| Situation | Do this |
|---|---|
| Want Sony's menu for a minute, Capsule works | START > **Sony's menu** > Open. Capsule turns the line off and quits; Sony's menu loads. To come back: Game > **Custom Launcher**, and Capsule turns the line on again by itself. |
| Want Sony's menu as the home screen again | Capsule > Settings > **Home screen > Sony**. From the next quit or restart it is Sony's. (Or `install_launcher.py off`.) |
| Capsule crashes or shows a black screen at power-on | Power fully off (hold the switch up until the light goes out). **Hold R, power on**: ARK recovery > Custom Firmware Settings > Autoboot Launcher > Disabled > Exit. |
| Recovery doesn't appear | Power off, **take the Memory Stick out**, power on: Sony's menu (no card, no setting). Put the card in, Settings > USB Connection, and fix the files on the Mac. |
| Anything else | Power off, **hold HOME, power on**: plain Sony firmware. Then USB Connection as above. |
| Full rollback | Over USB: `install_launcher.py rollback <card>`. By hand: set `always, launcher, off`; delete `ARK_01234/VBOOT.PBP`; rename `VBOOT.ARK.PBP` back to `VBOOT.PBP`. |

"Power on" in this table means from fully off, not waking from sleep: the R and HOME checks only happen on a cold start.

## What Capsule does about it (built in 0.4.1)
1. **Its files never go in ARK's folder.** Capsule keeps its own `SETTINGS.TXT` beside its EBOOT, and ARK's settings file has the same name. Started as `ARK_01234/VBOOT.PBP` (or from anywhere that isn't `PSP/GAME/<folder>/EBOOT.PBP`), it uses `ms0:/PSP/GAME/Capsule` for everything it writes. Seen in the emulator: started as `VBOOT.PBP`, its log and settings went to `PSP/GAME/Capsule` and ARK's folder was left alone.
2. **START > Sony's menu** (and the Videos "Watch" hand-off): turns the launcher line off, then quits. If the line can't be changed it says so and stays, because quitting would only restart Capsule.
3. **Coming back turns it on again.** Capsule remembers that it is meant to be the home screen (`home=1` in its own settings: set by the Settings switch, or the first time it starts as the launcher and finds the line on). Started as the launcher with the line off and `home=1`, it sets the line on. So if you ever turn the launcher off from ARK's recovery menu and then open Capsule through Custom Launcher, Capsule will turn it back on: use Capsule's own switch to turn it off for good.
4. **Settings > Home screen: Sony / Capsule.** The same line. "Capsule" is refused, with an explanation, unless Capsule is running as `VBOOT.PBP` (otherwise the line would boot ARK's own menu).
5. **HOME > Quit** while Capsule is the home screen does not quit (ARK would restart it at once); a line at the bottom says how to reach Sony's menu instead. Capsule has no Quit item of its own.
6. **Files** refuses to delete or rename `VBOOT.PBP` and `VBOOT.ARK.PBP` by name, wherever they are, on top of the existing rule for anything inside an `ARK_` folder.

**How Capsule edits ARK's SETTINGS.TXT** (`src/arkcfg.c`): only the value of the `always, launcher, ...` line changes (the last such line, as ARK reads it; per-game lines and comments are not touched); the new file is written whole as `SETTINGS.NEW` and read back; then `SETTINGS.TXT` is renamed to `SETTINGS.BAK` and `SETTINGS.NEW` to `SETTINGS.TXT` (the PSP's FAT cannot rename over an existing file, so it is two renames); if the second fails the old file is put straight back; and at every start, if `SETTINGS.TXT` is missing but `.BAK` or `.NEW` is there, it is renamed back. A missing file is never created from nothing. Tested on the Mac against ARK's real file, CRLF files, a file with no launcher line, a failed rename and a cut-short swap (`src/tools/hosttest/`, 20 checks, all pass); and once in the emulator (off to on: one line differs, `.BAK` identical to the original).

Lost with ARK's own menu: its file browser, FTP server, plugin manager and settings pages, and its "hold R while it loads" recovery. All still reachable: recovery by R at power-on, the rest by `rollback`, or from Sony's Custom Firmware Settings.

## Not checked
- **In the emulator** (it opens a visible window and cannot run hidden, so the last batch was held back): Open Sony's menu actually quitting with the line off, the line coming back on at the next start, Settings > Sony, and the Files lock on `VBOOT.PBP`. One batched run is ready: `src/tools/test_launcher_mode.sh` (two starts, about 40 seconds, prints pass/fail).
- **Only the PSP can show**: that ARK really loads Sony's menu after the line is turned off inside a running session (the source says the line is re-read on every start), what HOME > Quit looks like when Capsule declines it, and the two renames on the real card.
- Nothing was run on the PSP. The two **(check)** rows are read from source, not seen.
- The card's ARK build date vs the source read (May vs August 2026): `strings` on the card's files shows the same `launcher` setting and `VBOOT.PBP` names, but that is not a proof the code is identical.
- PS1 and ISO games return through the same exit path in the source; only homebrew launching is testable in the emulator.
