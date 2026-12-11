// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Linear sample-rate converter for interleaved stereo 16-bit sound, shared by the
// Switch and desktop runners. It keeps its position and the previous block's last
// sample, so consecutive blocks join without clicks.
//
// Used when a core changes its sample rate mid-game (mGBA follows the GBA's sound
// resolution: Pokemon Emerald switches from 32768 Hz to 65536 Hz) while the audio
// device stays open at the first rate, and on desktop for small pacing corrections.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

struct AudioResampler {
 double phase = 0;            // position of the next output sample after the last input sample
 int16_t prevL = 0, prevR = 0; // last input sample of the previous block
 std::vector<int16_t> out;

 // factor = output rate / input rate (0.5 halves the number of samples).
 // Returns the block to play: the input itself when no conversion is needed.
 const int16_t* process(const int16_t* in, size_t frames, double factor, size_t& outFrames) {
  if (frames == 0) { outFrames = 0; return in; }
  if (std::fabs(factor - 1) < 1e-6 || !(factor > 0)) {
   outFrames = frames;
   prevL = in[frames * 2 - 2];
   prevR = in[frames * 2 - 1];
   return in;
  }
  const double step = 1.0 / factor; // input samples advanced per output sample
  out.clear();
  out.reserve(size_t(double(frames) * factor + 2) * 2);
  // Position -1 is the previous block's last sample.
  double pos = phase - 1;
  while (pos < double(frames) - 1) {
   long i = long(std::floor(pos));
   double frac = pos - double(i);
   int aL = i < 0 ? prevL : in[i * 2], aR = i < 0 ? prevR : in[i * 2 + 1];
   int bL = in[(i + 1) * 2], bR = in[(i + 1) * 2 + 1];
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
