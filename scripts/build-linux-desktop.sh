#!/usr/bin/env bash
# Builds the Linux preview: the AI1 Emu library plus emulator runners for GBA/GB/GBC
# (mGBA), NES (FCEUmm), SNES (Snes9x) and Genesis/Master System/Game Gear (Genesis
# Plus GX), packaged as build/linux-desktop/AI1-Emu-v<version>-Linux-Preview-x86_64.tar.gz.
# DS, DSi, N64 and 3DS are not in the Linux build yet.
#
# As on Switch, each emulator is a separate runner program (source/core_runner.cpp
# linked with one core), so cores with different licenses are never linked together.
# Cores are built from copies outside vendor/, leaving the Switch build objects alone.
#
# SDL2 2.28.5 is built from the bundled source and linked statically; it loads
# X11/Wayland, PulseAudio/PipeWire/ALSA and udev at run time. Build needs, on Ubuntu:
#   sudo apt install build-essential cmake rsync libsdl2-dev libcurl4-openssl-dev
# Usage: bash scripts/build-linux-desktop.sh   (FORCE_CORES=1 rebuilds the cores)
set -euo pipefail
cd "$(dirname "$0")/.."
version="$(sed -n 's/.*AI1EMU_VERSION "\(.*\)".*/\1/p' source/app_version.h)"
out="$PWD/build/linux-desktop"
work="${AI1EMU_LINUX_WORK:-$HOME/.cache/ai1emu-linux-build}"   # off the Windows drive (faster under WSL)
sdl_src="${SDL2_SOURCE:-build/v03-dependency-sources/SDL2-2.28.5.tar.gz}"
jobs="$(nproc)"
# Programs are linked and staged on the Linux filesystem: writing large files through
# the Windows-drive bridge can stall (OneDrive/antivirus), and it is case-insensitive.
bin="$work/bin"
mkdir -p "$out" "$work/obj" "$work/cores" "$bin/cores"

# --- SDL2 ------------------------------------------------------------------
if [ ! -f "$work/sdl2/lib/libSDL2.a" ]; then
  [ -f "$sdl_src" ] || { echo "Missing $sdl_src (set SDL2_SOURCE to an SDL2-2.28.5.tar.gz)"; exit 1; }
  rm -rf "$work/SDL2-2.28.5" && tar -xzf "$sdl_src" -C "$work"
  (cd "$work/SDL2-2.28.5" && ./configure --prefix="$work/sdl2" --disable-shared --enable-static \
     --enable-video-x11 --enable-video-wayland --enable-video-kmsdrm --enable-video-opengl --enable-video-opengles \
     --enable-pulseaudio --enable-pipewire --enable-alsa --enable-joystick --enable-hidapi --enable-libudev >"$work/sdl-configure.log" \
   && make -j"$jobs" >"$work/sdl-make.log" && make install >/dev/null)
fi
sdl_cflags="-I$work/sdl2/include/SDL2"
sdl_libs="$("$work/sdl2/bin/sdl2-config" --static-libs)"

# --- Emulator cores (static archives) ---------------------------------------
cores="$work/cores"
copy_core() { rsync -a --delete --exclude='*.o' --exclude='*.a' --exclude='*.d' --exclude='*.so' --exclude='.git' "vendor/$1/" "$cores/$1-src/"; }
# archive <tree> <out.a> [object names to leave out]
archive() {
  local tree=$1 lib=$2; shift 2
  local skip=(); for name in "$@"; do skip+=(! -name "$name"); done
  rm -f "$lib"; find "$tree" -name '*.o' "${skip[@]}" -print0 | xargs -0 ar rcs "$lib"
}
need() { [ "${FORCE_CORES:-0}" = 1 ] || [ ! -f "$1" ]; }

if need "$cores/mgba.a"; then
  echo "Building mGBA"
  cmake -S vendor/mgba -B "$cores/mgba-build" -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_LIBRETRO=ON -DBUILD_QT=OFF -DBUILD_SDL=OFF \
    -DBUILD_SHARED=OFF -DBUILD_STATIC=OFF -DM_CORE_GBA=ON -DM_CORE_GB=ON \
    -DUSE_FFMPEG=OFF -DUSE_ZLIB=OFF -DUSE_MINIZIP=OFF -DUSE_PNG=OFF -DUSE_LIBZIP=OFF \
    -DUSE_SQLITE3=OFF -DUSE_ELF=OFF -DUSE_LUA=OFF -DUSE_JSON_C=OFF -DUSE_FREETYPE=OFF \
    -DUSE_LZMA=OFF -DUSE_DISCORD_RPC=OFF -DENABLE_SCRIPTING=OFF -DBUILD_LTO=OFF >"$cores/mgba-cmake.log"
  cmake --build "$cores/mgba-build" --target mgba_libretro -j"$jobs" >"$cores/mgba-make.log"
  cp "$cores/mgba-build/mgba_libretro.a" "$cores/mgba.a"
fi
if need "$cores/fceumm.a"; then
  echo "Building FCEUmm"; copy_core fceumm
  make -C "$cores/fceumm-src" -f Makefile.libretro platform=unix -j"$jobs" >"$cores/fceumm-make.log"
  archive "$cores/fceumm-src" "$cores/fceumm.a"
fi
if need "$cores/snes9x.a"; then
  echo "Building Snes9x"; copy_core snes9x
  make -C "$cores/snes9x-src/libretro" platform=unix -j"$jobs" >"$cores/snes9x-make.log"
  archive "$cores/snes9x-src" "$cores/snes9x.a"
fi
if need "$cores/genesis-plus-gx.a"; then
  echo "Building Genesis Plus GX"; copy_core genesis-plus-gx
  make -C "$cores/genesis-plus-gx-src" -f Makefile.libretro platform=unix -j"$jobs" >"$cores/genesis-make.log"
  # Its embedded zlib is left out so one zlib (the system's) is linked, as on Switch.
  archive "$cores/genesis-plus-gx-src" "$cores/genesis-plus-gx.a" adler32.o crc32.o inflate.o inftrees.o zutil.o
fi
if need "$cores/pcsx-rearmed.a"; then
  echo "Building PCSX ReARMed"; copy_core pcsx_rearmed; rm -rf "$cores/pcsx_rearmed-src/obj" # every object here is archived
  make -C "$cores/pcsx_rearmed-src" -f Makefile.libretro platform=unix STATIC_LINKING=1 HAVE_PHYSICAL_CDROM=0 -j"$jobs" >"$cores/pcsx-make.log"
  archive "$cores/pcsx_rearmed-src/obj" "$cores/pcsx-rearmed.a" # its static build keeps the .so name on Linux
fi

# --- Frontend objects ---------------------------------------------------------
cxx() { g++ -std=c++17 -O2 -DRETROVERSE_WINDOWS_PREVIEW -DAI1EMU_DESKTOP_NETWORK $sdl_cflags -Ivendor/mgba/src/platform/libretro "$@"; }
front=(windows_preview library_ui ui_kit app_data game_session online_cheats game_database platform_library core_runner cover_fetch network)
pids=()
for s in "${front[@]}"; do
  if [ ! -f "$work/obj/$s.o" ] || [ "source/$s.cpp" -nt "$work/obj/$s.o" ] || [ -n "$(find source -name '*.h' -newer "$work/obj/$s.o" -print -quit)" ]; then
    cxx -c "source/$s.cpp" -o "$work/obj/$s.o" & pids+=($!)
  fi
done
for p in "${pids[@]}"; do wait "$p"; done
shared=("$work/obj/ui_kit.o" "$work/obj/app_data.o" "$work/obj/game_session.o" "$work/obj/online_cheats.o" "$work/obj/game_database.o" "$work/obj/platform_library.o")
link() { g++ "$@" $sdl_libs -lz -static-libgcc -static-libstdc++; }

# The library downloads box art over HTTPS with the system libcurl (libcurl.so.4).
link "$work/obj/windows_preview.o" "$work/obj/library_ui.o" "$work/obj/cover_fetch.o" "$work/obj/network.o" "${shared[@]}" -lcurl -o "$bin/ai1emu-library"
for core in mgba fceumm snes9x genesis-plus-gx pcsx-rearmed; do
  link "$work/obj/core_runner.o" "${shared[@]}" "$cores/$core.a" -o "$bin/cores/$core"
done

# --- Package --------------------------------------------------------------------
pkg="AI1-Emu-v$version-Linux-Preview-x86_64"
# Staged on the Linux filesystem: the Windows drive is case-insensitive.
stage="$work/stage/$pkg"; rm -rf "$work/stage"; mkdir -p "$stage/licenses" "$stage/cores"
cp "$bin/ai1emu-library" "$stage/"
cp resources/ai1emu.png "$stage/"
cp "$bin"/cores/* "$stage/cores/"
cp -r romfs "$stage/romfs"
cp licenses/AI1-MIT.txt licenses/SDL2-LICENSE.txt licenses/zlib-LICENSE.txt licenses/*OFL*.txt licenses/DejaVu-LICENSE.txt \
   licenses/DATABASE-ATTRIBUTION.txt licenses/libretro-database-LICENSE.txt "$stage/licenses/"
cp vendor/mgba/LICENSE "$stage/licenses/mGBA-MPL-2.0.txt"
cp vendor/fceumm/Copying "$stage/licenses/FCEUmm-GPL-2.0.txt"
cp vendor/snes9x/LICENSE "$stage/licenses/Snes9x-LICENSE.txt"
cp vendor/genesis-plus-gx/LICENSE.txt "$stage/licenses/Genesis-Plus-GX-LICENSE.txt"
cp vendor/pcsx_rearmed/COPYING "$stage/licenses/PCSX-ReARMed-GPL-2.0.txt"
cat >"$stage/ai1emu" <<'EOF'
#!/bin/sh
# Starts AI1 Emu. Library, saves and settings live in
# ${XDG_DATA_HOME:-~/.local/share}/ai1emu (put games in its data/roms/<console>/ folders).
# Portable mode: with a file named "portable" next to this script, everything is kept
# in the "userdata" folder beside it instead (for running from an external drive).
app="$(cd "$(dirname "$0")" && pwd)"
if [ -e "$app/portable" ]; then home="$app/userdata"
else home="${AI1EMU_HOME:-${XDG_DATA_HOME:-$HOME/.local/share}/ai1emu}"; fi
mkdir -p "$home/data/roms" "$home/data/saves" "$home/data/artwork-cache" "$home/screenshots"
for console in gba gb gbc nes snes genesis sms gg segacd ps1; do mkdir -p "$home/data/roms/$console"; done
ln -sfn "$app/romfs" "$home/romfs"
# Windows carry the class "ai1emu", matched by a menu entry with the logo, so docks and
# taskbars show the AI1 Emu icon. The entry is (re)written with this folder's paths.
export SDL_VIDEO_X11_WMCLASS=ai1emu SDL_VIDEO_WAYLAND_WMCLASS=ai1emu
if [ ! -e "$app/portable" ]; then
  apps="${XDG_DATA_HOME:-$HOME/.local/share}/applications"; mkdir -p "$apps"
  printf '[Desktop Entry]\nType=Application\nName=AI1 Emu\nComment=Retro game library and emulators\nExec="%s/ai1emu"\nIcon=%s/ai1emu.png\nTerminal=false\nCategories=Game;Emulator;\nStartupWMClass=ai1emu\n' "$app" "$app" >"$apps/ai1emu.desktop"
fi
cd "$home" && AI1EMU_PREVIEW_ROOT="$home/data" exec "$app/ai1emu-library" "$@"
EOF
chmod +x "$stage/ai1emu" "$stage/ai1emu-library" "$stage"/cores/*
cat >"$stage/README.txt" <<EOF
AI1 Emu $version - Linux preview (x86_64)

Plays Game Boy Advance, Game Boy, Game Boy Color, NES, SNES, Genesis / Mega Drive,
Master System and Game Gear games with the AI1 Emu interface and in-game menu
(save states, rewind, fast forward, cheats). DS, DSi, N64 and 3DS are not in the
Linux build yet. This is a preview: expect rough edges.

Run:      ./ai1emu            (./ai1emu --fullscreen starts fullscreen; F11 toggles it)
Portable: create an empty file named "portable" next to ai1emu to keep games, saves
          and settings in the "userdata" folder beside it (e.g. on a USB drive).
Games:    ~/.local/share/ai1emu/data/roms/<console>/   (gba gb gbc nes snes genesis sms gg segacd ps1)
          Use your own legally obtained game files; none are included.
Saves:    ~/.local/share/ai1emu/data/saves
Keys:     arrows move, A or Enter = A, B or Esc = B, X, Y, Q/E = L/R, 1/2 = ZL/ZR,
          = and - = Plus/Minus. In a game, Tab (or = and - together, or clicking
          the top-right corner) opens the menu. Game controllers also work.

Each emulator is a separate program in cores/ under its own license (see licenses/):
mGBA (MPL-2.0), FCEUmm (GPL-2.0), Snes9x and Genesis Plus GX (non-commercial terms).
Source: the AI1 Emu repository, including vendor/ for the emulator sources.
EOF
rm -f "$out"/AI1-Emu-v*-Linux-*.tar.gz
tar -czf "$work/$pkg.tar.gz" -C "$work/stage" "$pkg"
cp "$work/$pkg.tar.gz" "$out/"
echo "Built $out/$pkg.tar.gz"
