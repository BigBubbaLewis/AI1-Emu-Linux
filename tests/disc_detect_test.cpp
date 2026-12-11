// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Disc images in the library: a .cue sheet is the game and the track files it lists are
// hidden; Sega CD and PlayStation data tracks are told apart by their headers; CHD images
// follow their folder; Genesis .bin cartridges are unchanged. Synthetic files only.
#include "platform_library.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
static int failures = 0;
static void check(bool ok, const char* what) { if (!ok) { std::printf("FAIL: %s\n", what); ++failures; } }
static void writeFile(const fs::path& p, size_t size, size_t at = 0, const std::string& text = "") {
 fs::create_directories(p.parent_path());
 std::string data(size, '\0');
 if (!text.empty()) data.replace(at, text.size(), text);
 std::ofstream(p, std::ios::binary).write(data.data(), std::streamsize(data.size()));
}
static void writeText(const fs::path& p, const std::string& text) { fs::create_directories(p.parent_path()); std::ofstream(p) << text; }

int main() {
 fs::path root = fs::temp_directory_path() / "ai1emu-disc-detect-test";
 std::error_code ec;
 fs::remove_all(root, ec);
 fs::path roms = root / "roms";
 // PlayStation: raw 2352-byte sectors, "PLAYSTATION" in the volume descriptor (sector 16).
 writeFile(roms / "ps1" / "Test Game (Track 1).bin", 0x9400, 0x9320, "PLAYSTATION");
 writeFile(roms / "ps1" / "Test Game (Track 2).bin", 4096);
 writeText(roms / "ps1" / "Test Game.cue", "FILE \"Test Game (Track 1).bin\" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\nFILE \"Test Game (Track 2).bin\" BINARY\r\n  TRACK 02 AUDIO\r\n    INDEX 01 00:00:00\r\n");
 // Sega CD in an unrelated folder: recognised from the data track, not the folder name.
 writeFile(roms / "discs" / "Sega Disc.bin", 0x1000, 0x10, "SEGADISCSYSTEM");
 writeText(roms / "discs" / "Sega Disc.cue", "FILE \"Sega Disc.bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n");
 // Sega CD .iso (2048-byte sectors) on its own.
 writeFile(roms / "segacd" / "Other Disc.iso", 0x1000, 0, "SEGADISCSYSTEM");
 // CHD: the folder decides.
 writeFile(roms / "ps1" / "Compressed.chd", 64);
 writeFile(roms / "segacd" / "Compressed.chd", 64);
 writeFile(roms / "misc" / "Unknown.chd", 64);
 // PlayStation .bin without a .cue (2048-byte sectors).
 writeFile(roms / "ps1" / "Lone.bin", 0x8100, 0x8008, "PLAYSTATION");
 // A Genesis cartridge is still a Genesis game.
 writeFile(roms / "genesis" / "Cart.bin", 0x400, 0x100, "SEGA MEGA DRIVE");

 auto is = [&](const fs::path& p, Platform want) { return detectPlatform(p.string()) == want; };
 check(is(roms / "ps1" / "Test Game.cue", Platform::PS1), "PS1 .cue from its data track");
 check(is(roms / "ps1" / "Test Game (Track 1).bin", Platform::Unknown), "PS1 data track hidden");
 check(is(roms / "ps1" / "Test Game (Track 2).bin", Platform::Unknown), "PS1 audio track hidden");
 check(is(roms / "discs" / "Sega Disc.cue", Platform::SegaCD), "Sega CD .cue from its data track");
 check(is(roms / "discs" / "Sega Disc.bin", Platform::Unknown), "Sega CD track hidden");
 check(is(roms / "segacd" / "Other Disc.iso", Platform::SegaCD), "Sega CD .iso");
 check(is(roms / "ps1" / "Compressed.chd", Platform::PS1), "CHD in ps1/");
 check(is(roms / "segacd" / "Compressed.chd", Platform::SegaCD), "CHD in segacd/");
 check(is(roms / "misc" / "Unknown.chd", Platform::Unknown), "CHD elsewhere ignored");
 check(is(roms / "ps1" / "Lone.bin", Platform::PS1), "PS1 .bin without a sheet");
 check(is(roms / "genesis" / "Cart.bin", Platform::Genesis), "Genesis .bin unchanged");

 auto games = scanLibrary(root.string() + "/");
 check(games.size() == 7, "library lists each disc once");
 for (auto& g : games) check(fs::path(g).extension() != ".bin" || g.find("Lone") != std::string::npos || g.find("Cart") != std::string::npos, "no track files in the library");
 check(platformInfo(Platform::PS1).core == std::string("pcsx-rearmed.nro"), "PS1 runs in PCSX ReARMed");
 check(platformInfo(Platform::SegaCD).core == std::string("genesis-plus-gx.nro"), "Sega CD runs in Genesis Plus GX");

 fs::remove_all(root, ec);
 if (failures) { std::printf("%d failures\n", failures); return 1; }
 std::printf("PASS: disc images (cue sheets, hidden tracks, Sega CD and PS1 headers, CHD by folder, Genesis .bin unchanged)\n");
 return 0;
}
