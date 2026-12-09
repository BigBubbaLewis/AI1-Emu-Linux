// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Desktop stand-ins for the few libnx calls the emulator runners use, so
// core_runner.cpp builds unchanged for Linux. Input comes from desktop_input.h;
// closing the window ends the game; "chainloading" back to the library is a
// no-op because the desktop library waits for the runner process to exit.
#pragma once
#ifdef __SWITCH__
#error "host_switch.h is for desktop builds; use <switch.h> on Switch"
#endif
#include <SDL.h>
#include <cstdint>
#include <cstdlib>
#include <string>
#include "desktop_input.h"
#include "desktop_window.h"
#include "desktop_text_entry.h"
#include "keyboard.h"

typedef uint32_t u32;
typedef uint64_t u64;
typedef uint32_t Result;
#ifndef R_FAILED
#define R_FAILED(r) ((r) != 0)
#define R_SUCCEEDED(r) ((r) == 0)
#endif

// Same bit positions as libnx.
enum : uint64_t {
 HidNpadButton_A = 1ull << 0, HidNpadButton_B = 1ull << 1, HidNpadButton_X = 1ull << 2, HidNpadButton_Y = 1ull << 3,
 HidNpadButton_StickL = 1ull << 4, HidNpadButton_StickR = 1ull << 5, HidNpadButton_L = 1ull << 6, HidNpadButton_R = 1ull << 7,
 HidNpadButton_ZL = 1ull << 8, HidNpadButton_ZR = 1ull << 9, HidNpadButton_Plus = 1ull << 10, HidNpadButton_Minus = 1ull << 11,
 HidNpadButton_Left = 1ull << 12, HidNpadButton_Up = 1ull << 13, HidNpadButton_Right = 1ull << 14, HidNpadButton_Down = 1ull << 15,
};
enum { HidNpadStyleSet_NpadStandard = 0 };
enum { AppletType_Application = 0, AppletType_SystemApplication = 1 };

struct HidAnalogStickState { int32_t x, y; };
struct PadState { uint64_t buttons = 0; HidAnalogStickState sticks[2]{}; };

namespace host {
inline bool& quitRequested() { static bool q = false; return q; }
inline bool& fullscreenToggle() { static bool t = false; return t; }
// F3 shows or hides the performance overlay; AI1EMU_STATS=1 starts with it shown.
inline bool& statsOverlay() { static bool on = [] { const char* v = std::getenv("AI1EMU_STATS"); return v && *v == '1'; }(); return on; }
inline desktop::CursorAutoHide& cursor() { static desktop::CursorAutoHide c; return c; }
// The runner's only window.
inline SDL_Window* window() { for (Uint32 id = 1; id < 8; ++id) if (auto* w = SDL_GetWindowFromID(id)) return w; return nullptr; }
inline int watchEvents(void*, SDL_Event* e) {
 if (e->type == SDL_QUIT) quitRequested() = true;
 if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_F11 && !e->key.repeat) fullscreenToggle() = true;
 if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_F3 && !e->key.repeat) statsOverlay() = !statsOverlay();
 cursor().event(*e);
 if (e->type == SDL_CONTROLLERDEVICEADDED || e->type == SDL_CONTROLLERDEVICEREMOVED) desktop::openControllers();
 return 1;
}
// SDL is initialised by the runner after padConfigureInput, so hook in on first use.
inline void ensureStarted() {
 static bool started = false;
 if (started || !SDL_WasInit(SDL_INIT_VIDEO)) return;
 started = true;
 // The library passes on whether the keyboard or a controller was in use.
 const char* hints = std::getenv("AI1EMU_HINTS");
 ui::keyboardHints = !(hints && std::string(hints) == "pad");
 desktop::openControllers();
 SDL_AddEventWatch(watchEvents, nullptr);
 if (auto* w = window()) {
  SDL_SetWindowTitle(w, "AI1 Emu");
  SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
  desktop::prepareWindow(w);
 }
}
// Window chores done once per input poll on the main thread.
inline void windowTick() {
 auto* w = window();
 if (fullscreenToggle()) { fullscreenToggle() = false; desktop::setFullscreen(w, !desktop::isFullscreen(w), true); }
 cursor().tick(w);
}
inline uint64_t fromPadBits(uint32_t b) {
 static const std::pair<uint32_t, uint64_t> map[] = {
  {pad::A, HidNpadButton_A}, {pad::B, HidNpadButton_B}, {pad::X, HidNpadButton_X}, {pad::Y, HidNpadButton_Y}, {pad::L, HidNpadButton_L}, {pad::R, HidNpadButton_R},
  {pad::ZL, HidNpadButton_ZL}, {pad::ZR, HidNpadButton_ZR}, {pad::Plus, HidNpadButton_Plus}, {pad::Minus, HidNpadButton_Minus}, {pad::Up, HidNpadButton_Up},
  {pad::Down, HidNpadButton_Down}, {pad::Left, HidNpadButton_Left}, {pad::Right, HidNpadButton_Right}, {pad::LStick, HidNpadButton_StickL}, {pad::RStick, HidNpadButton_StickR}};
 uint64_t out = 0;
 for (auto& m : map) if (b & m.first) out |= m.second;
 return out;
}
} // namespace host

// Mouse clicks also arrive as touches, so clicking the top-right corner opens the menu.
inline void padConfigureInput(int, int) { SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "1"); }
inline void padInitializeDefault(PadState* p) { *p = PadState{}; }
inline void padUpdate(PadState* p) {
 host::ensureStarted();
 SDL_PumpEvents();
 host::windowTick();
 p->buttons = host::fromPadBits(desktop::keyboardBits() | desktop::controllerBits());
 for (int i = 0; i < 2; ++i) { int x, y; desktop::stick(i, x, y); p->sticks[i] = {x, y}; }
}
inline uint64_t padGetButtons(const PadState* p) { return p->buttons; }
inline HidAnalogStickState padGetStickPos(const PadState* p, int i) { return p->sticks[i & 1]; }
inline void hidInitializeTouchScreen() {}
inline bool appletMainLoop() { host::ensureStarted(); return !host::quitRequested(); }
inline int appletGetAppletType() { return AppletType_Application; }
inline Result envSetNextLoad(const char*, const char*) { return 0; }
inline bool envHasNextLoad() { return true; }
inline Result romfsInit() { return 0; }
inline void romfsExit() {}
