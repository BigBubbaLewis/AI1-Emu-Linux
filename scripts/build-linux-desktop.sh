#!/usr/bin/env bash
# Builds the windowed Linux UI preview (keyboard, mouse and game controller) and
# packages it as build/linux-desktop/AI1-Emu-v<version>-Linux-UI-Preview-x86_64.tar.gz.
# Like the Windows preview it shows the real interface but does not emulate games.
#
# SDL2 2.28.5 is built from the bundled source and linked statically; it loads
# X11/Wayland, PulseAudio/PipeWire/ALSA and udev at run time, so the package only
# needs a normal desktop. Build needs the SDL2 development headers, e.g. on Ubuntu:
#   sudo apt install build-essential libsdl2-dev
# Usage: bash scripts/build-linux-desktop.sh
set -euo pipefail
cd "$(dirname "$0")/.."
version="$(sed -n 's/.*AI1EMU_VERSION "\(.*\)".*/\1/p' source/app_version.h)"
out="$PWD/build/linux-desktop"
work="${AI1EMU_LINUX_WORK:-$HOME/.cache/ai1emu-linux-build}"   # SDL build off the Windows drive (faster under WSL)
sdl_src="${SDL2_SOURCE:-build/v03-dependency-sources/SDL2-2.28.5.tar.gz}"
mkdir -p "$out" "$work"

if [ ! -f "$work/sdl2/lib/libSDL2.a" ]; then
  [ -f "$sdl_src" ] || { echo "Missing $sdl_src (set SDL2_SOURCE to an SDL2-2.28.5.tar.gz)"; exit 1; }
  rm -rf "$work/SDL2-2.28.5" && tar -xzf "$sdl_src" -C "$work"
  (cd "$work/SDL2-2.28.5" && ./configure --prefix="$work/sdl2" --disable-shared --enable-static \
     --enable-video-x11 --enable-video-wayland --enable-video-kmsdrm --enable-video-opengl --enable-video-opengles \
     --enable-pulseaudio --enable-pipewire --enable-alsa --enable-joystick --enable-hidapi --enable-libudev >"$work/sdl-configure.log" \
   && make -j"$(nproc)" >"$work/sdl-make.log" && make install >/dev/null)
  grep -E "Video drivers|Audio drivers|Input drivers" "$work/SDL2-2.28.5/config.log" 2>/dev/null || true
fi

g++ -std=c++17 -O2 -DRETROVERSE_WINDOWS_PREVIEW -I"$work/sdl2/include/SDL2" \
  source/windows_preview.cpp source/library_ui.cpp source/ui_kit.cpp source/app_data.cpp source/game_session.cpp \
  source/online_cheats.cpp source/game_database.cpp source/platform_library.cpp \
  $("$work/sdl2/bin/sdl2-config" --static-libs) -lz -static-libgcc -static-libstdc++ -o "$out/AI1Emu-Preview"

pkg="AI1-Emu-v$version-Linux-UI-Preview-x86_64"
stage="$out/$pkg"; rm -rf "$stage"; mkdir -p "$stage/licenses"
cp "$out/AI1Emu-Preview" "$stage/"
cp -r romfs "$stage/romfs"
cp licenses/AI1-MIT.txt licenses/SDL2-LICENSE.txt licenses/zlib-LICENSE.txt licenses/*OFL*.txt licenses/DejaVu-LICENSE.txt \
   licenses/DATABASE-ATTRIBUTION.txt licenses/libretro-database-LICENSE.txt "$stage/licenses/" 2>/dev/null || true
cat >"$stage/ai1emu" <<'EOF'
#!/bin/sh
# Starts the AI1 Emu UI preview. Library, saves and settings live in
# ${XDG_DATA_HOME:-~/.local/share}/ai1emu (put files in its data/roms/<console>/ folders).
app="$(cd "$(dirname "$0")" && pwd)"
home="${AI1EMU_HOME:-${XDG_DATA_HOME:-$HOME/.local/share}/ai1emu}"
mkdir -p "$home/data/roms" "$home/data/saves" "$home/data/artwork-cache" "$home/screenshots"
ln -sfn "$app/romfs" "$home/romfs"
cd "$home" && AI1EMU_PREVIEW_ROOT="$home/data" exec "$app/AI1Emu-Preview" "$@"
EOF
chmod +x "$stage/ai1emu" "$stage/AI1Emu-Preview"
cat >"$stage/README.txt" <<EOF
AI1 Emu $version - Linux UI preview (x86_64)

This shows the real AI1 Emu interface (Home, Library, Settings, themes and the
in-game menu). It does NOT emulate games yet: the in-game picture is generated.

Run:      ./ai1emu
Data:     ~/.local/share/ai1emu/data  (roms/<console>/, saves, artwork-cache)
Keys:     arrows move, Enter/A confirm, Esc/B back, X, Y, Q/E = L/R, 1/2 = ZL/ZR,
          = and - = Plus/Minus, F12 screenshot. Game controllers also work.
EOF
tar -czf "$out/$pkg.tar.gz" -C "$out" "$pkg"
echo "Built $out/$pkg.tar.gz"
