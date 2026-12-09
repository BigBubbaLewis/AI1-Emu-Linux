// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Desktop stand-in for the Switch software keyboard: a typing box drawn over the
// current screen in the app's theme. Enter (or controller A) accepts, Esc (or B)
// cancels, Backspace deletes, Ctrl+V pastes. Used through keyboard.h's previewKeyboard.
#pragma once
#include <SDL.h>
#include "desktop_input.h"
#include "ui_kit.h"
#include <functional>
#include <string>

namespace desktop {

inline void popUtf8(std::string& s) {
 while (!s.empty()) {
  unsigned char c = static_cast<unsigned char>(s.back());
  s.pop_back();
  if ((c & 0xC0) != 0x80) break; // stop after removing the lead byte
 }
}

inline bool textEntry(ui::Painter& p, const std::function<void()>& drawBehind, const std::string& guide, const std::string& initial,
                      std::string& out, size_t maxLength = 200) {
 std::string text = initial;
 bool done = false, accepted = false;
 SDL_StartTextInput();
 SDL_FlushEvent(SDL_TEXTINPUT);
 uint32_t lastPad = desktop::controllerBits();
 while (!done) {
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
   if (e.type == SDL_QUIT) { SDL_PushEvent(&e); done = true; break; }
   if (e.type == SDL_TEXTINPUT) { std::string add = e.text.text; if (text.size() + add.size() <= maxLength) text += add; }
   if (e.type == SDL_KEYDOWN) {
    auto key = e.key.keysym.sym;
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) { accepted = done = true; }
    else if (key == SDLK_ESCAPE) done = true;
    else if (key == SDLK_BACKSPACE) popUtf8(text);
    else if (key == SDLK_v && (e.key.keysym.mod & KMOD_CTRL)) {
     if (char* clip = SDL_GetClipboardText()) { std::string add = clip; SDL_free(clip); for (char& c : add) if (c == '\n' || c == '\r') c = ' '; if (text.size() + add.size() <= maxLength) text += add; }
    }
   }
   if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED) desktop::openControllers();
  }
  uint32_t padNow = desktop::controllerBits(), down = padNow & ~lastPad;
  lastPad = padNow;
  if (down & pad::A) accepted = done = true;
  else if (down & pad::B) done = true;

  if (drawBehind) drawBehind();
  auto& t = p.theme;
  p.fill(0, 0, 1280, 720, {0, 0, 0, 140});
  const int w = 760, h = 214, x = (1280 - w) / 2, y = 220;
  p.shadow(x, y, w, h, p.radius(24), 2);
  p.round(x, y, w, h, p.radius(24), t.surf);
  p.text(guide, x + 32, y + 26, 22, t.text, ui::Heavy, w - 64);
  p.round(x + 32, y + 70, w - 64, 56, p.radius(14), t.surf2);
  int shown = p.text(text.empty() ? std::string("Type here") : text, x + 52, y + 86, 20, text.empty() ? t.muted : t.text, ui::Bold, w - 104);
  if ((SDL_GetTicks() / 500) % 2 == 0) p.fill(x + 52 + (text.empty() ? 0 : shown) + 2, y + 84, 2, 28, t.acc);
  int bx = x + w - 32;
  auto hint = [&](const std::string& padLabel, const std::string& label, bool primary) {
   int lw = p.measure(label, 16, ui::Bold);
   bx -= lw;
   p.text(label, bx, y + h - 50, 16, t.text, ui::Bold);
   std::string key = ui::keyLabel(padLabel);
   int kw = key.size() > 1 ? std::max(30, p.measure(key, 14, ui::Heavy) + 16) : 30;
   bx -= kw + 9;
   p.button(padLabel, bx, y + h - 41, primary ? t.acc : t.btn, primary ? t.accText : t.btnText);
   bx -= 26;
  };
  hint("B", "Cancel", false);
  hint("A", "OK", true);
  SDL_RenderPresent(p.r);
  SDL_Delay(12);
 }
 SDL_StopTextInput();
 // Let go of Enter / Esc / A / B first, so the key that closed the box is not seen again.
 for (Uint32 start = SDL_GetTicks(); SDL_GetTicks() - start < 600;) {
  SDL_PumpEvents();
  const Uint8* k = SDL_GetKeyboardState(nullptr);
  if (!k[SDL_SCANCODE_RETURN] && !k[SDL_SCANCODE_KP_ENTER] && !k[SDL_SCANCODE_ESCAPE] && !(desktop::controllerBits() & (pad::A | pad::B))) break;
  SDL_Delay(10);
 }
 SDL_FlushEvents(SDL_KEYDOWN, SDL_TEXTINPUT);
 if (accepted) out = text;
 return accepted;
}

} // namespace desktop
