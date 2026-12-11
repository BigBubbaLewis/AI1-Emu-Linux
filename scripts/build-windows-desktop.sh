#!/usr/bin/env bash
# Builds the Windows preview that plays games: the AI1 Emu library plus one runner
# program per emulator core (as on Switch and Linux, cores with different licenses
# are never linked together). Cross-compiled with MinGW-w64 on Linux or WSL, fully
# static (no DLLs to ship).
#
# Ubuntu / WSL:
#   sudo apt install build-essential cmake rsync mingw-w64 python3
# (licence notices for the static MinGW-w64 and GCC runtimes are copied from /usr/share/doc)
# SDL2 2.28.5 and zlib 1.3.1 are built from build/v03-dependency-sources/.
#
# Output: build/windows-desktop/AI1-Emu-v<version>-Windows-Preview-x64.zip
# Usage: bash scripts/build-windows-desktop.sh   (FORCE_CORES=1 rebuilds the cores)
set -euo pipefail
cd "$(dirname "$0")/.."
version="$(sed -n 's/.*AI1EMU_VERSION "\(.*\)".*/\1/p' source/app_version.h)"
out="$PWD/build/windows-desktop"
work="${AI1EMU_WINDOWS_WORK:-$HOME/.cache/ai1emu-windows-build}"   # off the Windows drive (faster under WSL)
deps="$PWD/build/v03-dependency-sources"
host=x86_64-w64-mingw32
CC="$host-gcc-posix"; CXX="$host-g++-posix"; AR="$host-ar"; WINDRES="$host-windres"
command -v "$CXX" >/dev/null || { CC="$host-gcc"; CXX="$host-g++"; }
jobs="$(nproc)"
bin="$work/bin"
mkdir -p "$out" "$work/obj" "$work/cores" "$bin/cores"

# --- zlib -------------------------------------------------------------------------
if [ ! -f "$work/zlib/lib/libz.a" ]; then
  echo "Building zlib"
  rm -rf "$work/zlib-1.3.1" && tar -xzf "$deps/zlib-1.3.1.tar.gz" -C "$work"
  make -C "$work/zlib-1.3.1" -f win32/Makefile.gcc PREFIX="$host-" -j"$jobs" libz.a >"$work/zlib-make.log"
  mkdir -p "$work/zlib/lib" "$work/zlib/include"
  cp "$work/zlib-1.3.1/libz.a" "$work/zlib/lib/"; cp "$work/zlib-1.3.1/"{zlib.h,zconf.h} "$work/zlib/include/"
fi

# --- SDL2 -------------------------------------------------------------------------
if [ ! -f "$work/sdl2/lib/libSDL2.a" ]; then
  echo "Building SDL2"
  rm -rf "$work/SDL2-2.28.5" && tar -xzf "$deps/SDL2-2.28.5.tar.gz" -C "$work"
  (cd "$work/SDL2-2.28.5" && ./configure --host="$host" CC="$CC" CXX="$CXX" --prefix="$work/sdl2" \
     --disable-shared --enable-static >"$work/sdl-configure.log" \
   && make -j"$jobs" >"$work/sdl-make.log" && make install >/dev/null)
fi
sdl_cflags="-I$work/sdl2/include/SDL2 -I$work/zlib/include"
sdl_libs="$(sh "$work/sdl2/bin/sdl2-config" --static-libs)"

# --- Emulator cores (static archives) ---------------------------------------------
cores="$work/cores"
copy_core() { rsync -a --delete --exclude='*.o' --exclude='*.a' --exclude='*.d' --exclude='*.so' --exclude='*.dll' --exclude='.git' "vendor/$1/" "$cores/$1-src/"; }
archive() { # archive <tree> <out.a> [object names to leave out]
  local tree=$1 lib=$2; shift 2
  local skip=(); for name in "$@"; do skip+=(! -name "$name"); done
  rm -f "$lib"; find "$tree" -name '*.o' "${skip[@]}" -print0 | xargs -0 "$AR" rcs "$lib"
}
need() { [ "${FORCE_CORES:-0}" = 1 ] || [ ! -f "$1" ]; }
coremake() { make CC="$CC" CXX="$CXX" AR="$AR" platform=win -j"$jobs" "$@"; }

if need "$cores/mgba.a"; then
  echo "Building mGBA"; copy_core mgba
  # The libretro core has no directory support; mGBA's build still globs every Windows file,
  # and its directory code does not compile without it. Built from a copy without that file.
  rm -f "$cores/mgba-src/src/platform/windows/vfs-w32.c"
  cmake -S "$cores/mgba-src" -B "$cores/mgba-build" -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86_64 -DCMAKE_C_COMPILER="$CC" -DCMAKE_CXX_COMPILER="$CXX" \
    -DCMAKE_RC_COMPILER="$WINDRES" -DCMAKE_FIND_ROOT_PATH="/usr/$host" \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_LIBRETRO=ON -DBUILD_QT=OFF -DBUILD_SDL=OFF \
    -DBUILD_SHARED=OFF -DBUILD_STATIC=OFF -DM_CORE_GBA=ON -DM_CORE_GB=ON \
    -DUSE_FFMPEG=OFF -DUSE_ZLIB=OFF -DUSE_MINIZIP=OFF -DUSE_PNG=OFF -DUSE_LIBZIP=OFF \
    -DUSE_SQLITE3=OFF -DUSE_ELF=OFF -DUSE_LUA=OFF -DUSE_JSON_C=OFF -DUSE_FREETYPE=OFF \
    -DUSE_LZMA=OFF -DUSE_DISCORD_RPC=OFF -DENABLE_SCRIPTING=OFF -DBUILD_LTO=OFF -DUSE_EPOXY=OFF -DSKIP_LIBRARY=ON >"$cores/mgba-cmake.log"
  cmake --build "$cores/mgba-build" --target mgba_libretro -j"$jobs" >"$cores/mgba-make.log"
  cp "$cores/mgba-build/mgba_libretro.a" "$cores/mgba.a"
fi
if need "$cores/fceumm.a"; then
  echo "Building FCEUmm"; copy_core fceumm
  coremake -C "$cores/fceumm-src" -f Makefile.libretro STATIC_LINKING=1 >"$cores/fceumm-make.log"
  archive "$cores/fceumm-src" "$cores/fceumm.a"
fi
if need "$cores/snes9x.a"; then
  echo "Building Snes9x"; copy_core snes9x
  coremake -C "$cores/snes9x-src/libretro" STATIC_LINKING=1 >"$cores/snes9x-make.log"
  archive "$cores/snes9x-src" "$cores/snes9x.a"
fi
if need "$cores/genesis-plus-gx.a"; then
  echo "Building Genesis Plus GX"; copy_core genesis-plus-gx
  coremake -C "$cores/genesis-plus-gx-src" -f Makefile.libretro STATIC_LINKING=1 >"$cores/genesis-make.log"
  # Its embedded zlib is left out so one zlib is linked, as on Switch and Linux.
  archive "$cores/genesis-plus-gx-src" "$cores/genesis-plus-gx.a" adler32.o crc32.o inflate.o inftrees.o zutil.o
fi
if need "$cores/pcsx-rearmed.a"; then
  echo "Building PCSX ReARMed"; copy_core pcsx_rearmed; rm -rf "$cores/pcsx_rearmed-src/obj" # every object here is archived
  coremake -C "$cores/pcsx_rearmed-src" -f Makefile.libretro STATIC_LINKING=1 HAVE_PHYSICAL_CDROM=0 >"$cores/pcsx-make.log"
  archive "$cores/pcsx_rearmed-src/obj" "$cores/pcsx-rearmed.a" # its static build keeps the .so name on Linux
fi

# --- Windows resources: UTF-8 file names (manifest) ---------------------------------
# activeCodePage UTF-8 (Windows 10 1903 and later) lets the app's narrow-string file
# code open games named with accents or other non-ASCII characters.
cat >"$work/obj/app.manifest" <<'EOF'
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <application xmlns="urn:schemas-microsoft-com:asm.v3">
    <windowsSettings>
      <activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>
    </windowsSettings>
  </application>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1">
    <application><supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/></application>
  </compatibility>
</assembly>
EOF
# The AI1 Emu logo (resources/ai1emu.ico, made from romfs/app-icon.png) for Explorer, the taskbar and shortcuts.
cp resources/ai1emu.ico "$work/obj/"
printf '1 24 "app.manifest"\n1 ICON "ai1emu.ico"\n' >"$work/obj/app.rc"
(cd "$work/obj" && "$WINDRES" app.rc -O coff -o app-res.o)

# --- Frontend objects -----------------------------------------------------------------
cxx() { "$CXX" -std=c++17 -O2 -DRETROVERSE_WINDOWS_PREVIEW -DAI1EMU_DESKTOP_NETWORK -DAI1EMU_WINDOWS_GAMES $sdl_cflags -Ivendor/mgba/src/platform/libretro "$@"; }
front=(windows_preview library_ui ui_kit app_data game_session online_cheats game_database platform_library core_runner cover_fetch network)
pids=()
for s in "${front[@]}"; do
  if [ ! -f "$work/obj/$s.o" ] || [ "source/$s.cpp" -nt "$work/obj/$s.o" ] || [ -n "$(find source -name '*.h' -newer "$work/obj/$s.o" -print -quit)" ]; then
    cxx -c "source/$s.cpp" -o "$work/obj/$s.o" & pids+=($!)
  fi
done
for p in "${pids[@]}"; do wait "$p"; done
shared=("$work/obj/ui_kit.o" "$work/obj/app_data.o" "$work/obj/game_session.o" "$work/obj/online_cheats.o" "$work/obj/game_database.o" "$work/obj/platform_library.o")
link() { "$CXX" -static -s "$@" -L"$work/zlib/lib" $sdl_libs -lz -lshlwapi -lws2_32 -mwindows; }

link "$work/obj/windows_preview.o" "$work/obj/library_ui.o" "$work/obj/cover_fetch.o" "$work/obj/network.o" "${shared[@]}" "$work/obj/app-res.o" -lwinhttp -o "$bin/AI1Emu.exe"
for core in mgba fceumm snes9x genesis-plus-gx pcsx-rearmed; do
  link "$work/obj/core_runner.o" "${shared[@]}" "$cores/$core.a" "$work/obj/app-res.o" -lpsapi -o "$bin/cores/$core.exe"
done

# --- Package --------------------------------------------------------------------------
pkg="AI1-Emu-v$version-Windows-Preview-x64"
stage="$work/stage/$pkg"; rm -rf "$work/stage"; mkdir -p "$stage/licenses" "$stage/cores" "$stage/data/roms"
cp "$bin/AI1Emu.exe" "$stage/"
cp "$bin"/cores/*.exe "$stage/cores/"
cp -r romfs "$stage/romfs"
for c in gba gb gbc nes snes genesis sms gg segacd ps1; do mkdir -p "$stage/data/roms/$c"; done
cp licenses/AI1-MIT.txt licenses/SDL2-LICENSE.txt licenses/zlib-LICENSE.txt licenses/*OFL*.txt licenses/DejaVu-LICENSE.txt \
   licenses/DATABASE-ATTRIBUTION.txt licenses/libretro-database-LICENSE.txt "$stage/licenses/"
cp vendor/mgba/LICENSE "$stage/licenses/mGBA-MPL-2.0.txt"
cp vendor/fceumm/Copying "$stage/licenses/FCEUmm-GPL-2.0.txt"
cp vendor/snes9x/LICENSE "$stage/licenses/Snes9x-LICENSE.txt"
cp vendor/genesis-plus-gx/LICENSE.txt "$stage/licenses/Genesis-Plus-GX-LICENSE.txt"
cp vendor/pcsx_rearmed/COPYING "$stage/licenses/PCSX-ReARMed-GPL-2.0.txt"
# Statically linked MinGW-w64 runtime (C runtime, winpthreads) and GCC runtime notices.
cp /usr/share/doc/mingw-w64-x86-64-dev/copyright "$stage/licenses/MinGW-w64-runtime-COPYRIGHT.txt"
for d in gcc-mingw-w64-x86-64-posix-runtime gcc-mingw-w64-base; do
  [ -f "/usr/share/doc/$d/copyright" ] && { cp "/usr/share/doc/$d/copyright" "$stage/licenses/GCC-runtime-COPYRIGHT.txt"; break; }
done
sed 's/$/\r/' >"$stage/README.txt" <<EOF
AI1 Emu $version - Windows preview (64-bit)

Plays Game Boy Advance, Game Boy, Game Boy Color, NES, SNES, Genesis / Mega Drive,
Master System, Game Gear, Sega CD and PlayStation games with the AI1 Emu
interface and in-game menu
(save states, rewind, fast forward, cheats). DS, DSi, N64 and 3DS are not in the
Windows build yet. This is a preview: expect rough edges.

Run:    AI1Emu.exe   (F11 toggles fullscreen; AI1Emu.exe --fullscreen starts fullscreen)
Games:  data\\roms\\<console>\\   (gba gb gbc nes snes genesis sms gg segacd ps1), or drag a folder of
        games onto the library window. Use your own legally obtained game files; none
        are included.
Saves:  data\\saves   - everything stays in this folder, so it can live on a USB drive.
Keys:   arrows move, Enter = A, Esc = B, X, Y, Q/E = L/R, 1/2 = ZL/ZR, = and - = Plus/Minus.
        In a game, Tab opens the menu, F3 shows the performance overlay. F5 rescans the
        library. Game controllers also work.
Needs:  64-bit Windows 10 (version 1903 or later) or Windows 11.

Each emulator is a separate program in cores\\ under its own license (see licenses\\):
mGBA (MPL-2.0), FCEUmm and PCSX ReARMed (GPL-2.0), Snes9x and Genesis Plus GX
(non-commercial terms). Sega CD needs your own BIOS in data\\system\\segacd\\; PlayStation
runs without one, and your own (scph5501.bin) in data\\system\\ps1\\ improves compatibility.
Source: https://github.com/BigBubbaLewis/AI1-Emu-Linux (including vendor\\ for the
emulator sources). AI1 Emu is an independent homebrew project, unaffiliated with
Nintendo, Sega or the game publishers.
EOF
rm -f "$work/$pkg.zip"
(cd "$work/stage" && python3 - "$pkg" <<'EOF'
import os, sys, zipfile
pkg = sys.argv[1]
with zipfile.ZipFile(pkg + ".zip", "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for folder, dirs, files in os.walk(pkg):
        dirs.sort()
        if not files and not dirs:
            z.write(folder, folder + "/")
        for name in sorted(files):
            z.write(os.path.join(folder, name))
EOF
)
cp "$work/stage/$pkg.zip" "$out/"
echo "Built $out/$pkg.zip"
