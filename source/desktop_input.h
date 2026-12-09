// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Desktop (Windows/Linux) keyboard and game-controller input as pad:: bits, shared
// by the desktop library and the desktop emulator runners so both use one mapping.
// Keys: arrows, A/B/X/Y (Enter = A, Esc = B), Q/E = L/R, 1/2 = ZL/ZR,
// = and - = Plus/Minus, 3/4 = stick clicks, Tab = Plus+Minus (opens the game menu).
// Controllers use SDL's standard layout, mapped by button label.
// Using the keyboard switches on-screen hints to key names; using a controller
// switches them back to button names (ui::keyboardHints).
#pragma once
#include <SDL.h>
#include "ui_kit.h"
#include <utility>
#include <vector>

namespace desktop {

inline std::vector<SDL_GameController*>& controllers() { static std::vector<SDL_GameController*> list; return list; }

// Call after SDL_Init and whenever a controller is added or removed.
inline void openControllers() {
 auto& list = controllers();
 for (auto* c : list) SDL_GameControllerClose(c);
 list.clear();
 if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER) && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) return;
 for (int i = 0; i < SDL_NumJoysticks(); ++i)
  if (SDL_IsGameController(i))
   if (auto* c = SDL_GameControllerOpen(i)) list.push_back(c);
}
inline void closeControllers() {
 for (auto* c : controllers()) SDL_GameControllerClose(c);
 controllers().clear();
}

inline uint32_t keyboardBits() {
 const Uint8* k = SDL_GetKeyboardState(nullptr);
 uint32_t bits = 0;
 static const std::pair<SDL_Scancode, uint32_t> keys[] = {
  {SDL_SCANCODE_A, pad::A}, {SDL_SCANCODE_RETURN, pad::A}, {SDL_SCANCODE_B, pad::B}, {SDL_SCANCODE_ESCAPE, pad::B}, {SDL_SCANCODE_X, pad::X}, {SDL_SCANCODE_Y, pad::Y},
  {SDL_SCANCODE_Q, pad::L}, {SDL_SCANCODE_E, pad::R}, {SDL_SCANCODE_1, pad::ZL}, {SDL_SCANCODE_2, pad::ZR}, {SDL_SCANCODE_EQUALS, pad::Plus}, {SDL_SCANCODE_MINUS, pad::Minus},
  {SDL_SCANCODE_UP, pad::Up}, {SDL_SCANCODE_DOWN, pad::Down}, {SDL_SCANCODE_LEFT, pad::Left}, {SDL_SCANCODE_RIGHT, pad::Right}, {SDL_SCANCODE_3, pad::LStick}, {SDL_SCANCODE_4, pad::RStick},
  {SDL_SCANCODE_TAB, pad::Plus | pad::Minus}};
 for (auto& key : keys) if (k[key.first]) bits |= key.second;
 if (bits) ui::keyboardHints = true;
 return bits;
}

constexpr int stickDeadzone = 16000;

inline uint32_t controllerBits() {
 uint32_t bits = 0;
 static const std::pair<SDL_GameControllerButton, uint32_t> buttons[] = {
  {SDL_CONTROLLER_BUTTON_A, pad::A}, {SDL_CONTROLLER_BUTTON_B, pad::B}, {SDL_CONTROLLER_BUTTON_X, pad::X}, {SDL_CONTROLLER_BUTTON_Y, pad::Y},
  {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, pad::L}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, pad::R}, {SDL_CONTROLLER_BUTTON_START, pad::Plus}, {SDL_CONTROLLER_BUTTON_BACK, pad::Minus},
  {SDL_CONTROLLER_BUTTON_DPAD_UP, pad::Up}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, pad::Down}, {SDL_CONTROLLER_BUTTON_DPAD_LEFT, pad::Left}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, pad::Right},
  {SDL_CONTROLLER_BUTTON_LEFTSTICK, pad::LStick}, {SDL_CONTROLLER_BUTTON_RIGHTSTICK, pad::RStick}};
 for (auto* c : controllers()) {
  for (auto& b : buttons) if (SDL_GameControllerGetButton(c, b.first)) bits |= b.second;
  if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > stickDeadzone) bits |= pad::ZL;
  if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > stickDeadzone) bits |= pad::ZR;
  int x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
  if (x < -stickDeadzone) bits |= pad::Left;
  if (x > stickDeadzone) bits |= pad::Right;
  if (y < -stickDeadzone) bits |= pad::Up;
  if (y > stickDeadzone) bits |= pad::Down;
 }
 if (bits) ui::keyboardHints = false;
 return bits;
}

// Stick position of the first controller, -32768..32767, y up positive (as on Switch).
inline void stick(int index, int& x, int& y) {
 x = y = 0;
 if (controllers().empty()) return;
 auto* c = controllers().front();
 x = SDL_GameControllerGetAxis(c, index ? SDL_CONTROLLER_AXIS_RIGHTX : SDL_CONTROLLER_AXIS_LEFTX);
 y = -SDL_GameControllerGetAxis(c, index ? SDL_CONTROLLER_AXIS_RIGHTY : SDL_CONTROLLER_AXIS_LEFTY);
}

} // namespace desktop
