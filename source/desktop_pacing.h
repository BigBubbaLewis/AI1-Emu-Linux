// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Desktop runners only: smooth frame pacing with audio kept in step.
//
// vsync mode (AI1EMU_PACING=vsync; display refresh within 3% of the game's frame rate, e.g. a 59.73 fps
// Game Boy Advance game on a 60 Hz screen): one emulated frame per screen refresh, so
// every frame is shown for exactly one refresh. The game then runs at the screen's
// speed, so its sound is resampled by that small difference, plus at most 0.5% to keep
// the audio queue near its target (dynamic rate control). Pitch changes this small
// are not audible.
//
// timer mode (the default; also used when vsync does not pace close to the game's rate): frames are timed by the clock, and the frame interval is stretched or
// shortened by at most 0.5% to keep the audio queue near its target, instead of the
// queue slowly filling and being cleared (an audible skip) or running dry (a crackle).
//
// AI1EMU_PACING=timer or AI1EMU_PACING=vsync forces a mode. When a core changes its sample
// rate mid-game, sound is converted to the open device's rate (rateRatio) instead of
// reopening the device, which stalled for seconds under WSLg.
#pragma once
#ifndef __SWITCH__
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

struct DesktopPacer {
 bool vsync = false;      // current mode
 double fps = 60;         // core frame rate
 double screenHz = 0;     // measured (vsync mode) or reported refresh rate
 double base = 1;         // resample factor before correction: fps / screenHz in vsync mode
 double rateRatio = 1;    // device rate / core rate, when the core changes its sample rate mid-game
 uint32_t target = 0;     // audio queue target in bytes
 const char* reason = "";
 // Resampler state (interleaved stereo, linear, keeps its phase between blocks).
 double phase = 0;
 int16_t prevL = 0, prevR = 0;
 std::vector<int16_t> out;
 // vsync check: loop period measured over frames 30..150.
 unsigned frames = 0;
 double measureStart = 0, lastLoop = 0;

 static double now() { return double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency()); }

 void start(SDL_Window* window, SDL_Renderer* renderer, double coreFps, unsigned audioRate) {
  fps = coreFps > 1 ? coreFps : 60;
  target = uint32_t(double(audioRate) * 4 * 0.064); // 64 ms of stereo 16-bit sound
  SDL_RendererInfo info{};
  bool hasVsync = renderer && SDL_GetRendererInfo(renderer, &info) == 0 && (info.flags & SDL_RENDERER_PRESENTVSYNC);
  SDL_DisplayMode mode{};
  int display = window ? SDL_GetWindowDisplayIndex(window) : 0;
  if (SDL_GetCurrentDisplayMode(display < 0 ? 0 : display, &mode) == 0) screenHz = mode.refresh_rate;
  const char* force = std::getenv("AI1EMU_PACING");
  if (force && !std::strcmp(force, "timer")) { vsync = false; reason = "forced timer"; }
  else if (force && !std::strcmp(force, "vsync") && hasVsync) { vsync = true; reason = "forced vsync"; }
  else if (!hasVsync) { vsync = false; reason = "renderer has no vsync"; }
  // SDL2 reports whole hertz (59.94 Hz may read as 59 or 60), so the real period is measured below.
  // Timer pacing is the default: under WSLg, vsync measured worse (uneven frame times).
  // vsync pacing stays available with AI1EMU_PACING=vsync for screens where it works well.
  else { vsync = false; reason = "default"; }
  if (vsync) SDL_RenderSetVSync(renderer, 1);
  base = vsync && screenHz > 0 ? fps / screenHz : 1;
 }

 // Called once per loop pass that ran frames, after presenting. Confirms that vsync
 // really paces at a rate close to the game's; otherwise falls back to timer mode.
 void afterFrame(SDL_Renderer* renderer) {
  double t = now();
  ++frames;
  if (vsync && frames == 30) measureStart = t;
  if (vsync && frames == 150 && measureStart > 0) {
   double hz = 120 / (t - measureStart);
   if (std::fabs(hz - fps) / fps > 0.03) { vsync = false; reason = hz > fps ? "vsync did not block" : "vsync too slow"; base = 1; SDL_RenderSetVSync(renderer, 0); }
   else { screenHz = hz; base = fps / hz; }
  }
  lastLoop = t;
 }

 // Timer mode: seconds until the next frame, stretched by up to 0.5% from the audio queue.
 double interval(uint32_t queued) const {
  if (!target) return 1.0 / fps;
  double error = std::clamp((double(queued) - double(target)) / double(target), -1.0, 1.0);
  return (1.0 / fps) * (1.0 + 0.005 * error);
 }
 // vsync mode: never run faster than 0.9 x the game's rate, e.g. when a hidden window stops blocking.
 double minimumGap() const { return 0.9 / fps; }

 // Resample factor for this block: >1 adds samples (queue too short), <1 removes them.
 double factor(uint32_t queued) const {
  if (!vsync) return rateRatio;
  double error = target ? std::clamp((double(target) - double(queued)) / double(target), -1.0, 1.0) : 0;
  return rateRatio * base * (1.0 + 0.005 * error);
 }

 // Returns the block to queue: the input itself when no resampling is needed.
 const int16_t* resample(const int16_t* in, size_t frames, double f, size_t& outFrames) {
  if (std::fabs(f - 1) < 1e-6 || frames == 0) { outFrames = frames; if (frames) { prevL = in[frames * 2 - 2]; prevR = in[frames * 2 - 1]; } return in; }
  double step = 1.0 / f; // input frames advanced per output frame
  out.clear();
  out.reserve(size_t(double(frames) * f) * 2 + 8);
  // Position -1 is the last sample of the previous block, so blocks join without clicks.
  double pos = phase - 1;
  while (pos < double(frames) - 1) {
   int i = int(std::floor(pos));
   double frac = pos - i;
   int16_t aL = i < 0 ? prevL : in[i * 2], aR = i < 0 ? prevR : in[i * 2 + 1];
   int16_t bL = in[(i + 1) * 2], bR = in[(i + 1) * 2 + 1];
   out.push_back(int16_t(aL + (bL - aL) * frac));
   out.push_back(int16_t(aR + (bR - aR) * frac));
   pos += step;
  }
  phase = pos - (double(frames) - 1);
  prevL = in[frames * 2 - 2];
  prevR = in[frames * 2 - 1];
  outFrames = out.size() / 2;
  return out.data();
 }
};
#endif
