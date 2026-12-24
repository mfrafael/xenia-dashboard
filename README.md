<div align="center">

# Xenia Dashboard

**The Xbox 360 dashboard experience for the [Xenia](https://xenia.jp/) emulator.**
Four eras of the console's interface, with its sounds and opening videos, driven by a controller.

![Xenia Dashboard, NXE](docs/screenshots/nxe.jpg)

</div>

> **Unofficial.** Not affiliated with the Xenia team or Microsoft. Supply your own Xenia and games. A personal, non-commercial project made for learning.

Version 2.0 is the dashboard written again in C++: the looks are drawn natively, straight from the consoles' own scenes.

## Four dashboards

| | |
|:--|:--|
| ![Blades](docs/screenshots/blades.jpg) **Blades** (2005) | ![NXE](docs/screenshots/nxe.jpg) **NXE** (2008) |
| ![Kinect](docs/screenshots/kinect.jpg) **Kinect** (2010) | ![Metro](docs/screenshots/metro.jpg) **Metro** (2011) |

Every one of them does everything: pick the one you like in *Settings*, or swap with **Page Up / Page Down** or a swipe on the touchpad.

## What it does

- **Library:** Xbox 360 games (discs, archives and Arcade packages, multi-disc games as one) and PC games, apart or together. Favorites, search, sorting, hidden games, play history.
- **Covers and names:** from the LaunchBox Games Database, Xenia Manager and SteamGridDB (with your own key), or any picture of yours. You choose which source wins, and whether games keep their own names.
- **Xenia:** install, update and go back a version (Canary, Edge, or official on Windows), or use your own copy. Every setting, for all games or one, game patches, community-optimized settings and profiles.
- **Games' extras:** title updates and DLC, achievements, details of each title.
- **PC games:** `.exe`, `.AppImage`, `.sh` and Windows launchers. On Linux, run them with Wine or Proton, chosen per game.
- **Couch details:** a first-run wizard, boot videos, the disc animation as a game opens, windowed, borderless or exclusive fullscreen, English and Português (Brasil).
- **Updates:** the dashboard installs new versions by itself (change it in *Settings* to be told only, or not at all); Xenia can do the same.

## Controls

A controller does everything. With a keyboard: arrows or **W A S D** move, **Enter** is A, **Esc** is B, **Tab** opens *More*, **I** opens a game's information, **Q / E** are LT / RT, **Home / End** go to the first and last game. **F1** lists the rest. The mouse clicks what you see.

## Download

Get the latest build from [**Releases**](../../releases/latest).

- **Windows:** `Xenia-Dashboard-<version>-Setup.exe` installs for your user; `-Portable.exe` needs no installing. The builds are not signed, so SmartScreen warns once (*More info › Run anyway*).
- **Linux:** `Xenia-Dashboard.AppImage`: `chmod +x` it and run. It needs OpenGL 4.5 and a system at least as new as Debian 13.

**Coming from 1.x:** 2.0 replaces it. Your game folders, library and covers are read the first time it starts; the 1.x files are left as they were.

**Where your things are kept:** `%APPDATA%\Xenia Dashboard 2.0` on Windows, `~/.local/share/xenia-dashboard-2` on Linux. With a folder named `Xenia Dashboard Data` beside the portable `.exe` or the AppImage, everything is kept there instead.

## Build from source

Linux, with clang, ninja, SDL3, OpenGL 4.5, libcurl, unzip, Python 3 and Node 22:

```sh
make test   # unit tests, sanitizers on
make app    # builds into build/
./app.sh    # runs it
```

The Windows build is made on Linux too:

```sh
tools/windows-tools.sh ~/win-tools          # fetches the toolchain, checksums verified
WIN_TOOLS=~/win-tools tools/build-windows.sh
WIN_TOOLS=~/win-tools tools/windows-folder.sh
MAKENSIS=makensis tools/windows-packages.sh dist
```

A tag `v<VERSION>` makes the release on GitHub (`.github/workflows/release.yml`).

## Credits and licence

- **[OrthoDad38/NXE](https://github.com/OrthoDad38/NXE)**: the launcher the 1.x grew from.
- **[ORION Media Center](https://github.com/XeN-Made/Orion-Media-Center)**: the interface 2.0 is built on, by way of Xiboca.
- **[@hernjon](https://github.com/hernjon)**: manual cover search, hidden games, and the ground for PC games.
- **[Xenia Manager](https://github.com/xenia-manager/xenia-manager)** and [x360db](https://github.com/xenia-manager/x360db): ideas, file formats, the game database.
- **[LaunchBox Games Database](https://gamesdb.launchbox-app.com/)** and **[SteamGridDB](https://www.steamgriddb.com/)**: pictures.
- **[Xenia](https://xenia.jp/)**: the emulator.

GPL-3.0-or-later; see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The dashboards' artwork, sounds and videos are Microsoft's and are not covered by that licence.
