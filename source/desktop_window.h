// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Desktop window behaviour shared by the library and the emulator runners:
// fullscreen ("Big Picture") toggled with F11 and remembered, resizable windows, and
// a mouse pointer that hides itself in fullscreen when it is not being used.
// The library passes the choice to runners through AI1EMU_FULLSCREEN and the file
// that remembers it through AI1EMU_DESKTOP_FILE.
#pragma once
#include <SDL.h>
#include <cstdlib>
#include <fstream>
#include <string>
#include "third_party/stb_image.h"

namespace desktop {

// setenv is not available on Windows.
inline void setEnv(const char* name, const char* value) {
#ifdef _WIN32
 _putenv_s(name, value);
#else
 setenv(name, value, 1);
#endif
}

inline std::string settingsFile() { const char* f = std::getenv("AI1EMU_DESKTOP_FILE"); return f ? f : ""; }

inline bool savedFullscreen() {
 if (const char* e = std::getenv("AI1EMU_FULLSCREEN")) return e[0] == '1';
 std::ifstream f(settingsFile());
 std::string line;
 while (std::getline(f, line)) if (line == "fullscreen=1") return true;
 return false;
}

inline bool isFullscreen(SDL_Window* w) { return w && (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP; }

inline void setFullscreen(SDL_Window* w, bool on, bool remember) {
 if (!w) return;
 SDL_SetWindowFullscreen(w, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
 setEnv("AI1EMU_FULLSCREEN", on ? "1" : "0");
 if (!on) SDL_ShowCursor(SDL_ENABLE);
 if (remember && !settingsFile().empty()) { std::ofstream f(settingsFile()); f << "fullscreen=" << (on ? 1 : 0) << "\n"; }
}

// The AI1 Emu logo as the window's icon (title bar, taskbar, Alt-Tab). The library and the
// emulator programs both run with romfs/ in their working folder on Windows and Linux.
inline void setWindowIcon(SDL_Window* w) {
 int iw = 0, ih = 0, channels = 0;
 unsigned char* pixels = stbi_load("romfs/app-icon.png", &iw, &ih, &channels, 4);
 if (!pixels) return;
 if (SDL_Surface* icon = SDL_CreateRGBSurfaceWithFormatFrom(pixels, iw, ih, 32, iw * 4, SDL_PIXELFORMAT_RGBA32)) {
  SDL_SetWindowIcon(w, icon);
  SDL_FreeSurface(icon);
 }
 stbi_image_free(pixels);
}

// Window setup for a desktop window: logo, resizable, and fullscreen if that was chosen.
inline void prepareWindow(SDL_Window* w) {
 if (!w) return;
 setWindowIcon(w);
 SDL_SetWindowResizable(w, SDL_TRUE);
 if (savedFullscreen()) setFullscreen(w, true, false);
}

// Hides the pointer in fullscreen after 2.5 s without mouse use.
struct CursorAutoHide {
 Uint32 lastUse = 0;
 void event(const SDL_Event& e) {
  if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL) { lastUse = SDL_GetTicks(); SDL_ShowCursor(SDL_ENABLE); }
 }
 void tick(SDL_Window* w) {
  if (isFullscreen(w) && SDL_GetTicks() - lastUse > 2500) SDL_ShowCursor(SDL_DISABLE);
 }
};

} // namespace desktop
