> **This repository has moved.** AI1 Emu's source and downloads for every platform (Switch, Windows, Linux and Android) are now in [BigBubbaLewis/AI1-Emu](https://github.com/BigBubbaLewis/AI1-Emu) ([Releases](https://github.com/BigBubbaLewis/AI1-Emu/releases)). This repository is archived: its releases stay downloadable, but nothing new is added here.

<p align="center"><img src="docs/images/banner.svg" alt="AI1 Emu — All In 1 Emulator" width="100%"></p>

<p align="center"><strong>Your retro library. One place to play.</strong><br>A controller-and-touch homebrew frontend for Nintendo Switch.</p>

<p align="center"><a href="https://ai1emu-updates.freegamez.workers.dev/">Downloads</a> · <a href="#install">Install</a> · <a href="#systems">Systems</a> · <a href="CONTRIBUTING.md">Contribute</a></p>

<p align="center"><img alt="Stable channel 0.3.5" src="https://img.shields.io/badge/stable-0.3.5-2018ca"> <img alt="UI preview 0.4.0" src="https://img.shields.io/badge/UI_preview-0.4.0-e3fa3d"> <img alt="Switch homebrew" src="https://img.shields.io/badge/platform-Switch_homebrew-ed35a2"></p>

AI1 Emu brings a Home screen that picks up where you left off, a searchable library with favourites, themes you can make your own, and an in-game menu with save slots, rewind, fast forward and cheats. Gameplay works offline. Optional Windows artwork tools and in-app updates help keep your library ready to play.

## See the interface

<img src="docs/images/home.png" alt="Actual v0.5.17 Home screen from the Windows UI preview" width="100%">

<details><summary>Library, in-game menu, themes and controls</summary>

<img src="docs/images/library.png" alt="Actual v0.5.17 Library screen from the Windows UI preview" width="100%">
<img src="docs/images/game-menu.png" alt="Actual v0.5.17 in-game menu, Save state page, from the Windows UI preview" width="100%">
<img src="docs/images/game-menu-speed.png" alt="Actual v0.5.17 in-game menu, Speed page, from the Windows UI preview" width="100%">
<img src="docs/images/settings.png" alt="Actual v0.5.17 Themes settings from the Windows UI preview" width="100%">
<img src="docs/images/home-black.png" alt="Actual v0.5.17 Home screen in the Black theme from the Windows UI preview" width="100%">
<img src="docs/images/controls.png" alt="Actual v0.5.17 Controls screen from the Windows UI preview" width="100%">

</details>

These captures come from test build 0.5.17 running in the Windows preview (captured 2026-11-25 with `AI1Emu-Preview.exe --capture`), which uses the app's shared SDL2 drawing code. The library holds placeholder files named after free homebrew titles, with no cover art; play times are sample data. The preview does not emulate games: the in-game picture is generated. See the [v0.5 notes](docs/V0.5.0.md) and [known issues](docs/KNOWN-ISSUES.md).

## Download

| Channel | Download | Status |
| --- | --- | --- |
| Stable 0.3.5 | [Complete Switch package](https://ai1emu-updates.freegamez.workers.dev/releases/0.3.5/AI1-Emu-v0.3.5-Switch-Package.zip) | Existing multi-console release |
| UI preview 0.4.0 | [Complete Switch package](https://ai1emu-updates.freegamez.workers.dev/releases/0.4.0/AI1-Emu-v0.4.0-Switch-Package.zip) | Five-tab interface, compiled and host-tested, physical Switch validation pending |
| Source | [Published v0.4.0 source archive](https://ai1emu-updates.freegamez.workers.dev/source/0.4.0/AI1-Emu-v0.4.0-Corresponding-Source.tar.gz) | App, cores, notices, artwork tools and update service |

Use the complete package for a fresh installation. The standard in-app update channel remains on 0.3.5. Downloads are currently hosted on Cloudflare.

The v0.5 builds described below (latest: test build 0.5.17) are on a private test channel and are not a public release yet. See [known issues](docs/KNOWN-ISSUES.md).

## Install

Requires an original Switch or homebrew-enabled Switch Lite running Atmosphère, with Homebrew Menu available. Use full-memory application mode for the multi-console cores.

1. Download a complete package and extract it on your computer.
2. Merge its `switch` folder into the SD root. Preserve existing ROMs, saves and custom artwork.
3. Put your legally obtained, uncompressed game backups in the matching console folder under `switch/ai1emu/roms/`.
4. Launch AI1 Emu through Homebrew Menu in application mode.

```text
SD:/switch/ai1emu/
├── AI1Emu.nro
├── cores/
├── roms/
│   ├── gba/   gb/   gbc/   nes/   snes/
│   ├── genesis/   sms/   gg/
│   └── nds/   dsi/   n64/   3ds/
├── covers/
├── artwork-cache/
├── saves/
└── system/
```

The app creates console folders at startup. The package's `PC-tools` folder is for Windows. Run the self-contained DBI cover CMD with DBI's MTP responder open to prepare artwork. Cover availability varies by game and filename. Custom images go under `covers/<console>/` with the same basename as the ROM, including accents and version numbers.

## Systems

These systems have emulator integrations. Compatibility and speed depend on the game and core.

| System | Core | ROM extensions | Status / requirements |
| --- | --- | --- | --- |
| Game Boy Advance | mGBA | `.gba` | Owner-reported gameplay on an original Switch |
| Game Boy / Game Boy Color | mGBA | `.gb`, `.gbc` | Color-capable GB headers detected |
| NES | FCEUmm | `.nes` | Standard cartridge games |
| SNES | Snes9x | `.sfc`, `.smc` | Some enhancement-chip games need user-supplied data |
| Genesis / Mega Drive | Genesis Plus GX | `.md`, `.gen`, `.smd`, supported `.bin` | Cartridge systems |
| Master System / Game Gear | Genesis Plus GX | `.sms`, `.gg` | Cartridge systems |
| Nintendo DS | melonDS | `.nds` | Owner-reported gameplay, game-specific audio/performance issues remain |
| Nintendo DSi | melonDS | `.dsi`, DSi-only `.nds` | Experimental, own firmware/NAND required, states unsupported |
| Nintendo 64 | Mupen64Plus-Next | `.z64`, `.v64`, `.n64` | Experimental, hardware performance unverified |
| Sega CD / Mega-CD (Switch test build, PC previews) | Genesis Plus GX | `.cue` with its `.bin` tracks, `.iso`, `.chd` in `roms/segacd/` | New, unverified: own BIOS required in `system/segacd/` (`bios_CD_U.bin`, `bios_CD_E.bin` or `bios_CD_J.bin`). Only the missing-BIOS message has been checked |
| PlayStation (Switch test build, PC previews) | PCSX ReARMed | `.cue` with its `.bin` tracks, `.chd` in `roms/ps1/`, `.pbp` | New, unverified on Switch: runs without a BIOS (HLE); own `scph5501.bin` in `system/ps1/` improves compatibility. ZL/ZR are L2/R2, so quick save/load add Minus. Checked on Windows and Linux with a self-written test program only |
| Nintendo 3DS (test build 0.5.2+) | Dekopon v3.0.0-RC1 (unmodified release) | decrypted `.3ds`, `.cci`, `.cxi`, `.zcci`, `.zcxi` | Experimental, owner-reported gameplay; uses Dekopon's own menu and returns to Homebrew Menu on quit. Games in `/switch/dekopon/roms/` are listed too |

PSP remains a research topic: it needs GPU rendering in the emulator runner, which only draws software frames today. PS2 is not planned for Switch. See [system documentation](docs/V0.3-SUPPORT.md), [N64 notes](docs/V0.3.3-N64.md) and [v0.4.0 validation](docs/V0.4.0-INTEGRATION.md) for firmware and integration details. Earlier version notes are historical records.

## Controls and saves

These are the v0.5.0 controls. Earlier releases use the v0.4 layout described in their notes.

| Action | Library control |
| --- | --- |
| Navigate | D-pad / left stick, or touch and drag |
| Play | A, or tap the selected game |
| Change tab (Home, Library, Settings) | L / R |
| Favourite | Y |
| Search | X |
| Change console | ZL / ZR |
| Change sort | − (Library) |
| Settings | + |
| Back | B (press twice on Home to close) |

| Action | In-game control |
| --- | --- |
| Open the menu (save slots, rewind, speed, cheats, display, quit) | + and − together, or tap the top-right corner |
| Quick save / quick load (Slot 1) | ZR / ZL (N64 and PS1: hold − as well) |
| Fast forward | R3 (hold or toggle) |
| Rewind | Hold L3 (not on DS or N64) |

The in-game menu's **Controls** page lists the playing console's own buttons, named by its emulator (A/B/C and Mode on Genesis, Cross/Circle/Square/Triangle on PlayStation), followed by AI1 Emu's shortcuts. On Windows and Linux the page shows key names, and adds the controller button beside each key only while a controller is plugged in. Checked on Windows with test programs for GBA, NES, SNES, Genesis and PS1; the Switch build compiles with this page but has not been looked at on a Switch.

DS provides side-by-side, stacked and focused layouts, bottom-screen touch and docked virtual touch. Choosing **Save and quit** writes an automatic save, and **Resume** on Home continues from it.

Normal saves, save-state slots (with pictures), cheats and per-game settings live in the app's data folder, separated by console and game. Back up `saves/` before changing cores or moving ROM paths. State compatibility across core revisions is not guaranteed.

## Build and contribute

The frontend uses C++17, SDL2, libnx and devkitA64. Emulator sources and project build adaptations are included under `vendor/`. The recorded build used devkitA64 GCC 16.1.0 and SDL2 2.28.5.

From a configured devkitPro MSYS2 environment with Switch development packages, SDL2, curl, zlib and CMake installed, set `DEVKITPRO` to your SDK installation and run

```sh
bash scripts/build-multi-switch.sh
```

The main output is `AI1Emu.nro`. Companion NROs are generated under `build/switch/cores/`. Read [collaboration notes](COLLABORATING.md) and [contribution guidance](CONTRIBUTING.md) for the frontend, Windows preview, tests and update service.

The v0.5.0 app and all five companion NROs compile with devkitA64 GCC 16.1.0, and the host checks pass (`bash scripts/run-host-tests.sh`). Gameplay on a Switch has not been verified for v0.5.0; later test builds have owner-reported gameplay (see [known issues](docs/KNOWN-ISSUES.md)). Since 0.5.1 an optional **Performance boost** (off by default) raises the CPU to 1785 MHz, Nintendo's own maximum; since 0.5.13 it also applies to 3DS through a sys-clk profile (CPU 1785 MHz, memory 1600 MHz). Nothing runs above Nintendo's clock limits.

### Linux preview

A Linux build plays GBA, GB, GBC (mGBA), NES (FCEUmm), SNES (Snes9x) and Genesis, Master System and Game Gear (Genesis Plus GX) games with the same library and in-game menu, using keyboard, mouse or game controllers. Sega CD and PlayStation discs also play in this build (see Systems). DS, DSi, N64 and 3DS are not in the Linux build yet. As on Switch, each emulator is a separate runner program (`source/core_runner.cpp` linked with one core), so cores with different licenses are never linked together. Package it on Linux or WSL with `sudo apt install build-essential cmake rsync libsdl2-dev libcurl4-openssl-dev` (Ubuntu) and

```sh
bash scripts/build-linux-desktop.sh
```

It writes `build/linux-desktop/AI1-Emu-v<version>-Linux-Preview-x86_64.tar.gz`; extract it and run `./ai1emu`. The current Linux download is [0.5.17 Linux preview 3](https://github.com/BigBubbaLewis/AI1-Emu-Linux/releases/tag/v0.5.17-linux-preview.3), a preview pre-release (not a stable release) in the AI1-Emu-Linux repository, adding Add a game folder, covers beside games and a Controls page for each console to [Linux preview 2](https://github.com/BigBubbaLewis/AI1-Emu-Linux/releases/tag/v0.5.17-linux-preview.2), which brought PlayStation, Sega CD and the logo (the [first Linux preview](https://github.com/BigBubbaLewis/AI1-Emu-Linux/releases/tag/v0.5.17-linux-preview) remains available); it needs glibc 2.38 or newer and libcurl. Games go in `~/.local/share/ai1emu/data/roms/<console>/`, where saves and settings are kept too. In a game, Tab (or = and − together) opens the menu.

Desktop additions in the Linux build:

- **Keyboard hints**: on-screen button hints show keys (Enter, Esc, Q/E, Tab) while you use the keyboard, and controller buttons once a controller is used. Controllers are detected when plugged in.
- **Fullscreen**: F11 or `./ai1emu --fullscreen`, remembered between sessions. The mouse pointer hides while idle.
- **Portable mode**: create an empty file named `portable` next to `ai1emu` to keep all data in `userdata/` beside the app.
- **More game folders and mod folders**: in Settings → Library, **Add a game folder** opens the system's folder picker (Windows' own dialog; zenity or kdialog on Linux). Every game in the chosen folder and its subfolders is added, for example a folder of ROM hacks and translations that are complete game files. Dragging a folder onto the library window does the same. Folders are listed in `game-folders.txt` in the data folder, and F5 rescans. Covers that sit beside the games in such a folder are used automatically: `.png`, `.jpg` or Windows `.ico` icons, matched loosely by name (so `Pokemon_Black_2.ico` goes with `Pokemon - Black Version 2 (USA, Europe).nds`, and the most specific name wins); your own `covers` folder still comes first, and games without a picture get downloaded box art (host test `tests/nearby_cover_test.cpp`; on one owner folder, 31 of 38 games had a matching picture and all 31 were paired correctly). Patch files (`.ips`, `.bps`, `.ups`) are not applied. This button is in Windows preview 4 and Linux preview 3. Picking a folder by hand in the app has not been tried; a test program opened and closed the real Windows dialog and used a stand-in for zenity, and both found all four test games in nested folders.
- **Box art**: missing covers download in the background from libretro-thumbnails (see Network use).
- **Play time per console** on the About page, **theme files** (`*.theme` files in `themes/`, made with the theme editor or shared by others, appear as choices, up to four) and **automatic save backups** (the last 10 different `.sav` files are kept in `<save>.backups/` when a game closes; restoring is by copying a file back for now).
- **Performance overlay**: F3 in a game shows frames shown per second, emulation speed, milliseconds per emulated frame, CPU use and memory. GPU load is not shown because Linux has no portable source for it.
- **Crisp look**: a fifth display look that scales pixels to a whole multiple first and then smoothly to the screen, so every pixel is the same size at any window size.
- **Smoother play**: frames are timed against the audio queue, and when a core changes its sample rate mid-game (mGBA does this in Pokémon Emerald, 32768 to 65536 Hz) sound is converted to the open device's rate instead of piling up and being cut. `AI1EMU_PACING=vsync` uses vsync pacing instead.

Testing of the 0.5.17 package (built on Ubuntu 24.04 under WSL2; needs glibc 2.38 or newer), under WSLg only: the library's capture tour, each emulator running 180 frames of a small hand-written test program with the expected picture and audio samples reaching an open audio device, a host test of extra game folders, and captures of the Crisp look and the performance overlay. Owner report (2026-12-07, WSLg): opening a test program from the library, opening the in-game menu and choosing Save and quit returned to the library, and Pokémon Emerald stuttered before the pacing changes; after them, Emerald "sounds way better" (same day, WSLg).

Pokémon Emerald timing, measured with the runner's built-in statistics (`AI1EMU_TEST_FRAMES=1800`, 30 seconds from boot without input, WSLg on Windows 11, X11 video, OpenGL renderer, 60 Hz display, default settings): before the changes, 64 frames arrived more than 25 ms after the previous one and the audio queue was cleared 39 times (each an audible skip). After them, in the better of two runs, 11 late frames and no audio clears, 16.8 ms average frame gap. The other run had one 6.7-second freeze while the WSLg audio server stopped accepting sound, then 16 late frames. These are single runs on one PC under WSLg, not a benchmark. Controllers and longer play sessions have not been checked, and the package has not been tested on a physical Linux PC.

### Windows preview with games

The same library and emulator runners also build for 64-bit Windows 10 (1903 or later) and 11, cross-compiled with MinGW-w64 on Linux or WSL (`sudo apt install build-essential cmake rsync mingw-w64 python3`):

```sh
bash scripts/build-windows-desktop.sh
```

It writes `build/windows-desktop/AI1-Emu-v<version>-Windows-Preview-x64.zip`: extract it and run `AI1Emu.exe`. Everything is statically linked (no DLLs), the runners are `cores\<core>.exe` started with `CreateProcess`, and games, saves and settings live in `data\` beside the app, so the folder is portable. Box art downloads use Windows' WinHTTP. A UTF-8 manifest lets games with accented names open. `AI1Emu.exe --play <game>` starts a game directly (also on Linux). `scripts/build-windows-preview.sh` still builds the interface-only preview without emulation.

Testing of the 0.5.17 Windows package, on one Windows 11 PC (native, not WSL): each runner ran 180 frames of the test programs with the expected picture and audio reaching an open device; the library's 17-screen capture tour passed; launching Pokémon Emerald from the library with `--play` started the emulator and returned to the library. Emerald timing (same method as above, a copy named `Pokémon Emerald.gba`, Direct3D renderer, 60 Hz display): 16.8 ms average frame gap, 21 frames later than 25 ms, no audio clears, sound sent and played at the same rate. Single run, not a benchmark. Owner play, controllers and other Windows PCs have not been checked. The current Windows download is [0.5.17 Windows preview 4](https://github.com/BigBubbaLewis/AI1-Emu-Linux/releases/tag/v0.5.17-windows-preview.4), a preview pre-release (not a stable release) in the AI1-Emu-Linux repository, with Add a game folder, covers beside games and a Controls page for each console. [Windows preview 3](https://github.com/BigBubbaLewis/AI1-Emu-Linux/releases/tag/v0.5.17-windows-preview.3) added PlayStation, Sega CD and the logo to [Windows preview 2](https://github.com/BigBubbaLewis/AI1-Emu-Linux/releases/tag/v0.5.17-windows-preview.2). Preview 2 added four fixes to the [first Windows preview](https://github.com/BigBubbaLewis/AI1-Emu-Linux/releases/tag/v0.5.17-windows-preview): relative `--play` paths, closing promptly during a box-art download, the game-folders list, and a small memory leak. It was checked with the host tests and on Windows for those fixes, a box-art download and opening a game from the library.

### Switch: Emerald audio, PS1 and Sega CD (test build)

On Switch, GBA games run inside the main app (`source/main.cpp`) and other consoles in the emulator runner; both opened the audio device at the core's first sample rate and ignored later changes, so Emerald's switch to 65536 Hz made sound pile up and be cut. Both now convert sound to the device's rate (`source/audio_resample.h`, host test `tests/audio_resample_test.cpp`).

The Switch app and all six emulator programs, including the new PCSX ReARMed (PS1) runner, compile with devkitA64 GCC 16.1.0, libnx and SDL2 2.28.5 (devkitPro installed with its official Windows installer, portlibs through its package manager). **None of this has been run on a Switch yet**: the Emerald fix, PS1 and Sega CD are compiled only. On Windows and Linux the PS1 runner played a self-written test program (correct picture, 44.1 kHz sound, 599 of 600 frames shown), and Sega CD returned its missing-BIOS message; no BIOS or commercial disc was used. Disc recognition (cue sheets with hidden track files, Sega CD and PS1 headers, CHD by folder) has a host test, `tests/disc_detect_test.cpp`. The emulator runner now redraws the last picture when a core reports an unchanged frame.

Game and console testing follows the [benchmark reporting guide](docs/BENCHMARKING.md). Standardized hardware measurements have not been published yet. Reports identify the build, device, settings and measurement method.

## Credits and licensing

AI1-owned frontend and integration code uses the scoped MIT terms in [LICENSE](LICENSE). Emulator cores and third-party components retain their own terms. The full collection is not uniformly MIT licensed. Snes9x and Genesis Plus GX include noncommercial restrictions. Preserve upstream notices and review applicable terms before redistributing a package. Branding and third-party metadata have separate terms.

Thanks to the mGBA, melonDS, FCEUmm, Snes9x, Genesis Plus GX, Mupen64Plus-Next, Libretro, devkitPro, libnx, SDL2 and font communities. See [licenses](licenses/) and upstream source trees for attribution.

3DS support uses **[Dekopon](https://github.com/PalindromicBreadLoaf/dekopon)** by PalindromicBreadLoaf, based on [Azahar](https://azahar-emu.org) (the continuation of Citra), with the NXVK graphics driver (a Mesa/NVK fork). AI1 Emu distributes the unmodified v3.0.0-RC1 release binary as a separate program under GPL-2.0-or-later; its hash and source are recorded in [Dekopon-NOTICE](licenses/Dekopon-NOTICE.txt). Box art downloaded in the app comes from [libretro-thumbnails](https://github.com/libretro-thumbnails/libretro-thumbnails) (see [its notice](licenses/libretro-thumbnails-README.md)).

### Network use

Gameplay never needs the internet. When Wi-Fi is available the app contacts: the AI1 Emu update service on Cloudflare (update checks when the app opens, every 5 hours while open, and when you press the button), `raw.githubusercontent.com` (missing box art, requested by game file name), and the AI1 Emu cheat service (only when you search for cheats in a game). There are no accounts or analytics. Cover and cheat requests contain the game's title, and like any web request each one reveals your IP address to the service, which its hosting may log.

Supply your own legally obtained games and required firmware. Downloads exclude commercial ROMs, proprietary firmware, console keys and commercial cover collections. AI1 Emu is an independent homebrew project, unaffiliated with Nintendo or the original game publishers.
