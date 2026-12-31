# Mupen64Plus-QtQML

[![Build macOS (Apple Silicon)](https://github.com/duleell/Mupen64Plus-QtQML4AppleSilicon/actions/workflows/build-macos.yml/badge.svg)](https://github.com/duleell/Mupen64Plus-QtQML4AppleSilicon/actions/workflows/build-macos.yml)

A Qt QML launcher. This was adapted from [Mupen64Plus-Qt](https://github.com/dh4/mupen64plus-qt) to work with [Mupen64Plus](https://mupen64plus.org/).

**This project is developed for Apple Silicon Macs (arm64 macOS).** It is a Qt 6 QML rewrite of
Mupen64Plus-Qt with native Apple Silicon support, and ships prebuilt arm64 Mupen64Plus cores and
plugins in `resources/mupen64plus-bundle` so it runs out of the box.

Requirements: macOS on Apple Silicon, Qt 6.8 or newer (developed against Qt 6.11.1).

![Mupen64Plus-QtQML](resources/demos/main.png)


## First run

1. **Unzip and move the app**: download `appMupen64PlusQtQML-macos-arm64.zip` from
   [Releases](https://github.com/duleell/Mupen64Plus-QtQML4AppleSilicon/releases), unzip it and
   move `appMupen64PlusQtQML.app` to `/Applications` (any folder works).
2. **Open it once without Gatekeeper blocking it**: the app is built without an Apple Developer ID,
   so macOS will refuse the first launch. Right-click the app - *Open* - *Open*,
   or run:
   ```
   xattr -dr com.apple.quarantine /Applications/appMupen64PlusQtQML.app
   ```
3. **Pick your ROM folder**: click `Settings` (top right) - *General Settings* - *ROM Directory* -
   `Browse` and select the folder that contains your `.z64/.n64/.v64` files (subfolders are scanned too).
4. **Choose the video plugin**: right below, select `mupen64plus-video-GLideN64` (recommended;
   `parallel` needs Vulkan, `rice` is the old fallback). Click `OK` in the title bar.
   The cover wall appears and cover art starts downloading in the background.
5. **Set up input** (optional, keyboard works out of the box): `Settings` - *Input Settings*:
   - pick `1P` and set `Device` to `Keyboard`, `Wired Gamepad` or `Bluetooth Gamepad`;
   - for a gamepad, click `Refresh` and pick it in the list; click a binding field then press the
     button / move the stick to record it (defaults come from the controller's SDL mapping);
   - `Controller Pak` defaults to `Rumble Pak`; switch it to `Memory Pak` for games that save to a
     Controller Pak (e.g. *Bug's Life*) - or right-click that game's cover and do it per game;
   - `Test Rumble` vibrates the selected pad.
   Click `OK`.
6. **Play**: double-click a cover. Save/load state inside the game with `F5` / `F7` (slot `0`-`9`).
   To switch a localized ROM between Chinese and English titles, click its name bar; hover a cover to
   see its region and serial.

Where things are stored:
- config: `~/Library/Application Support/Mupen64PlusQt/Mupen64PlusQtQML/mupen64plus/mupen64plus.cfg`
- covers cache: `~/Library/Caches/Mupen64PlusQt/Mupen64PlusQtQML/covers/`
- saves/screenshots: next to the ROM (mupen64plus working directory = ROM folder)


## First Launch and Setup

### Mupen64Plus-QtQML Settings page

The settings page covers the whole window and slides in/out with a spring animation.
`Cancel` / `OK` live in the title bar; keyboard `Esc` cancels, `Enter` confirms.
`Cancel` rolls back everything (including input bindings).

![SettingsPage](resources/demos/settings-page.png)

#### ROM Collection

You can specify ROM directories under Settings->General Settings->ROM Directory.
Mupen64Plus-QtQML searches for any `.z64`, `.v64` or `.n64` files within those directories
**and subdirectories**, and automatically refreshes your ROM list.

Hover a cover to see the ROM's **region** and **serial** (e.g. `USA NBKE`).

For localized (Chinese) ROMs, click the name bar at the bottom of a cover to switch the title
between Chinese and English; click again to switch back.

#### Game Covers

Cover images are downloaded from [libretro-thumbnails](https://github.com/libretro-thumbnails/Nintendo_-_Nintendo_64)
through jsDelivr (with a fallback mirror), and cached here:

```
~/Library/Caches/Mupen64PlusQt/Mupen64PlusQtQML/covers/<serial>.png
```

The lookup tries the No-Intro DAT name first, then variations with non-region tags removed
(`(En,Fr,De)`, `(GameCube)`, `(Rev 1)`, `(Beta)`, ...), other region names, and finally the
official name looked up by the game code.

#### Manually Updating Game Cover

Right click a game cover to pick a local cover image, or to override the Controller Pak for that game.

#### Controller Pak / Rumble Pak

Each player can use `None` / `Memory Pak` / `Rumble Pak` (Settings -> Input Settings).
The default is `Rumble Pak`. Some third-party games (e.g. *Bug's Life*) need a **Memory Pak**
to save; right click that game and choose `Controller Pak: Memory Pak (存档)`.
Since N64 has only one expansion slot per controller, in-game rumble is unavailable while a
Memory Pak is inserted - use mupen64plus save states (`F5` save / `F7` load) if you want both.

### Input Settings

Up to **4 players**, each with its own device and bindings:

- `Keyboard` (shows the keyboard diagram), `Wired Gamepad` or `Bluetooth Gamepad` (shows the N64 controller).
- Connected gamepads are listed through SDL; click `Refresh` to re-enumerate.
- Click a binding field, then press a key / gamepad button / move a stick to assign it. `Esc` cancels.
- Default gamepad bindings are derived from the controller's real SDL mapping.
- `Test Rumble` vibrates the selected pad.
- Bindings, device and Controller Pak are saved per player; generated into
  `[Input-SDL-Control1..4]` of `mupen64plus.cfg` when a game starts.

![Input Settings](resources/demos/input-settings.png)


## Mupen64Plus Working Directory

The generated configuration file can be found here:

```
~/Library/Application Support/Mupen64PlusQt/Mupen64PlusQtQML/mupen64plus/mupen64plus.cfg
```

It is regenerated from the bundled template on every game launch, replacing the input
sections `[Input-SDL-Control1..4]` (other sections are kept).

Save files and screenshots are written by mupen64plus relative to the working directory,
which is set to the ROM's directory.

### Runtime parameters of the Mupen64Plus core

#### On Screen Display

--noosd/--osd

#### Fullscreen Mod

--fullscreen/--windowed

#### Plugins

--gfx/--audio/--input/--rsp


## DEMO

![DEMO](resources/demos/demo.png)


## Bundled third-party binaries

`resources/mupen64plus-bundle` contains prebuilt macOS (Apple Silicon) binaries so the app runs
out of the box. They are third-party components, not part of this project's own code:

| Component | Used for | License / source |
|---|---|---|
| Mupen64Plus 2.6.0 core + plugins (GLideN64, parallel, Rice, audio-sdl, input-sdl, rsp-hle, rsp-cxd4, rsp-parallel) | emulator core and plugins | GPL-2.0-or-later - https://github.com/mupen64plus |
| SDL2 | used by audio/input plugins | zlib - https://www.libsdl.org |
| MoltenVK / Vulkan loader | Vulkan rendering on macOS | Apache-2.0 - https://github.com/KhronosGroup/MoltenVK |
| `m64p_test_rom.v64` | mupen64plus test ROM (replaceable demo) | from mupen64plus |

Remove that folder if you prefer to supply your own mupen64plus build; the launcher only expects
it at `appMupen64PlusQtQML.app/Contents/Resources/mupen64plus-bundle/`.



## License

This project is licensed under the BSD 3-Clause License - see [LICENSE](LICENSE).
It is based on [Mupen64Plus-Qt](https://github.com/dh4/mupen64plus-qt) (Copyright (c) 2013, Dan Hasting).

The prebuilt binaries in `resources/mupen64plus-bundle` are third-party components and keep their own
licenses (Mupen64Plus is GPL-2.0-or-later, SDL2 is zlib, MoltenVK is Apache-2.0) - see
"Bundled third-party binaries" above.

## Building

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

GitHub Actions builds `appMupen64PlusQtQML.app` on every push (macOS arm64 runner) and uploads it as
an artifact.
