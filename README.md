# Wild Riders Arcade 4K

*Wild Riders*, the 2001 SEGA arcade motorcycle game, on PC in true 4K, to use with **your own ROM**.
Free, unofficial fan project, not affiliated with SEGA.

> **No ROM is included.** Please do not ask for ROMs here. No arcade BIOS is needed.

![The launcher](images/launcher.jpg)

| | |
|---|---|
| ![Downtown](images/game-1.jpg) | ![The harbour at night](images/game-2.jpg) |

## Install (Windows 10 or 11, 64-bit)
1. Download [**Wild Riders Arcade 4K.exe**](../../raw/main/Wild%20Riders%20Arcade%204K.exe) and put it in its own folder.
2. Run it: nothing to install.
3. Choose **Add my ROM**, or drop your `wldrider.zip` on the window. You only do this once.

Windows may show a SmartScreen warning because the program is not signed: **More info > Run anyway**.

Your `wldrider.zip` must hold these 11 files. The launcher checks them, whatever their names:

| File | CRC32 | File | CRC32 |
|---|---|---|---|
| epr-23622.ic22 | `8acafa5b` | mpr-23616.ic6 | `6288848f` |
| mpr-23611.ic1 | `943bc32a` | mpr-23617.ic7 | `19298892` |
| mpr-23612.ic2 | `f71d87e5` | mpr-23618.ic8 | `67d7b659` |
| mpr-23613.ic3 | `689e783e` | mpr-23619.ic9 | `a5f4f6af` |
| mpr-23614.ic4 | `e5b8c5e5` | mpr-23620.ic10 | `67aa15a9` |
| mpr-23615.ic5 | `95c35866` | | |

## Updates
Since version 1.2, the launcher tells you when a new version is out: choose **Update now**. It downloads the latest release
from this page, checks it, replaces the program and restarts. Your ROM, save and settings are not touched.
To update from 1.0 or 1.1, replace the `.exe` once by hand and keep the `data` folder and `wildriders.cfg`.
The check can be turned off in **Game & Sound > Check for updates**; it only contacts GitHub.

## RecompLauncher
The release includes a `recomplauncher.json`: [RecompLauncher](https://recomplauncher.com) asks for your ROM, shows the settings,
starts the game directly, backs up the save and installs the updates itself (the built-in updater is off there).

## Features
- Updates from the launcher, without losing anything
- 3D drawn at the real size of your screen, up to 4K: nothing is stretched
- Game textures redrawn 2, 4 or 6 times finer
- 4:3, 16:9 and ultra-wide, with more scenery on both sides
- Rewind and fast forward (2x, 3x, 4x or maximum)
- Save anywhere with F8, load with F9
- Keyboard and gamepad, every key can be changed
- The machine's rear brake, on its own key, to drift
- Difficulty, Japanese / USA / Export versions, tutorial balloons on or off
- Cheats: police kept far behind, points up to x10, start in any of the 18 sections
- DirectX 11, Vulkan or OpenGL, with an automatic change if one fails
- Launcher and pause menu in English, French and Brazilian Portuguese (the game itself stays in English or Japanese)

## Default controls
| | Keyboard | Gamepad |
|---|---|---|
| Accelerate | Up | RT |
| Brake | Down | LT |
| Rear brake: drift | Left Ctrl | B |
| Steer | Left / Right | Left stick or D-pad |
| Pull: jump | Space | A |
| Push: slide under | Left Shift | X |
| Start | Enter | Start |
| Fast forward | Tab | RB |
| Rewind | Backspace | LB |
| Save / load | F8 / F9 | L3 / R3 |
| Pause menu | Esc | Back |
| Full screen | F11 or Alt+Enter | |

Pull just before **JUMP**, push just before **SLIDE**.

## If something goes wrong
- **It is slow:** in **Picture**, lower **Textures** first, then **Game resolution**, keep **Transparency** on Fast and **Vertical sync** on.
- **The game freezes or shows no picture:** the program changes the graphics engine by itself after a few seconds. You can also pick the engine in **Picture > Graphics engine**.
- **Your files:** the ROM copy and the save are in the `data` folder next to the program, the settings in `wildriders.cfg`.

## How it works
This is not a hand-written decompilation. The program runs the original game code from your ROM in a customized version of
the [Flycast](https://github.com/flyinghead/flycast) emulator, dedicated to this one game. This project adds a replacement
for the arcade BIOS calls the game uses, the launcher, the rewind, the wide-screen fixes, the input system and the cheats.

## Build (developers only)
Players do not need this. On Linux or WSL (Ubuntu 24.04):

```sh
sudo apt install git cmake ninja-build mingw-w64
bash source/build_windows.sh
```

The script downloads the exact Flycast version used, applies `source/flycast-changes.patch` and adds the new files from
`source/files`. The code of this project is in `source/files/core/wildhope` (the project's first name).

## License
GPL-2.0 (see `LICENSE`), like Flycast. If you share the program, share its source too.
The Knewave, Bangers and Comic Neue fonts are under the SIL Open Font License (see `licenses`).

Wild Riders and SEGA are trademarks of SEGA. The game, its images and its characters belong to their owners and are not
covered by this license.

---
🇫🇷 Notice en français : [LISEZ-MOI.txt](LISEZ-MOI.txt)
