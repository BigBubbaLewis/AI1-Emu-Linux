// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Desktop runners only: frame-timing and audio statistics, written to the core log
// when a game closes, so smoothness problems can be measured rather than guessed.
// On Switch every hook compiles to nothing.
#pragma once
#ifdef __SWITCH__
#define RUNNER_STAT(x) do {} while (0)
#else
#define RUNNER_STAT(x) do { x; } while (0)
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace runner_stats {
struct Stats {
 std::vector<float> runMs;        // time spent inside retro_run per emulated frame
 std::vector<float> presentGapMs; // time between presented frames
 std::vector<float> videoMs;      // time inside the video callback (upload, draw, present)
 double lastPresent = 0, runStart = 0;
 unsigned resyncs = 0;            // pacing fell more than 150 ms behind and reset
 unsigned underruns = 0;          // audio queue was empty when new samples arrived
 unsigned overflows = 0;          // audio queue was cleared for being too long
 double expectedGapMs = 1000.0 / 60;
 double queuedBytes = 0, clearedBytes = 0, firstAudio = 0, lastAudio = 0; // audio device consumption check
 unsigned lastQueue = 0;
};
inline Stats& get() { static Stats s; return s; }
inline double now() { return double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency()); }
inline void present() {
 auto& s = get();
 double t = now();
 if (s.lastPresent > 0) s.presentGapMs.push_back(float((t - s.lastPresent) * 1000));
 s.lastPresent = t;
}
inline void run(double seconds) { get().runMs.push_back(float(seconds * 1000)); }
inline float percentile(std::vector<float> v, double p) {
 if (v.empty()) return 0;
 std::sort(v.begin(), v.end());
 return v[std::min(v.size() - 1, size_t(p * (v.size() - 1) + .5))];
}
inline float mean(const std::vector<float>& v) { double t = 0; for (float x : v) t += x; return v.empty() ? 0 : float(t / v.size()); }
// Writes a summary through the runner's logger (printf-style).
template <class Log>
inline void report(Log log, SDL_Renderer* renderer, double fps, int audioRate) {
 auto& s = get();
 SDL_RendererInfo info{};
 SDL_GetRendererInfo(renderer, &info);
 SDL_DisplayMode mode{};
 SDL_GetCurrentDisplayMode(0, &mode);
 unsigned hitches = 0;
 for (float g : s.presentGapMs) if (g > s.expectedGapMs * 1.5f) ++hitches;
 log("Timing: video driver %s, renderer %s%s, display %d Hz, core %.3f fps, audio %d Hz\n", SDL_GetCurrentVideoDriver(), info.name,
     (info.flags & SDL_RENDERER_PRESENTVSYNC) ? " (vsync)" : "", mode.refresh_rate, fps, audioRate);
 log("Timing: %zu frames emulated; retro_run ms mean %.2f, p99 %.2f, max %.2f\n", s.runMs.size(), mean(s.runMs), percentile(s.runMs, .99),
     percentile(s.runMs, 1));
 log("Timing: %zu frames shown; gap ms mean %.2f, p1 %.2f, p99 %.2f, max %.2f; gaps over %.1f ms: %u\n", s.presentGapMs.size(), mean(s.presentGapMs),
     percentile(s.presentGapMs, .01), percentile(s.presentGapMs, .99), percentile(s.presentGapMs, 1), s.expectedGapMs * 1.5, hitches);
 log("Timing: video callback ms mean %.2f, p99 %.2f, max %.2f\n", mean(s.videoMs), percentile(s.videoMs, .99), percentile(s.videoMs, 1));
 if (s.lastAudio > s.firstAudio) { double used = s.queuedBytes - s.clearedBytes - s.lastQueue; log("Timing: audio sent %.0f bytes/s, device played %.0f bytes/s (expected %d), cleared %.0f bytes\n", s.queuedBytes / (s.lastAudio - s.firstAudio), used / (s.lastAudio - s.firstAudio), audioRate * 4, s.clearedBytes); }
 log("Timing: pacing resets %u, audio underruns %u, audio overflows %u\n", s.resyncs, s.underruns, s.overflows);
}
} // namespace runner_stats
#endif
