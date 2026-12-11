// SPDX-License-Identifier: MIT
// Host test for AudioResampler (mid-game sample-rate changes, e.g. Pokemon Emerald 32768 -> 65536 Hz).
#include "audio_resample.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main() {
 // Pass-through at factor 1 returns the input unchanged.
 {
  AudioResampler r;
  std::vector<int16_t> in{1, 2, 3, 4, 5, 6};
  size_t n = 0;
  const int16_t* out = r.process(in.data(), 3, 1.0, n);
  CHECK(out == in.data() && n == 3);
 }
 // 65536 Hz in, 32768 Hz device: total output stays at half the input over many blocks
 // of uneven size (no drift), and a ramp stays a smooth ramp across block edges.
 {
  AudioResampler r;
  const double factor = 32768.0 / 65536.0;
  long long inTotal = 0, outTotal = 0;
  int value = 0, lastOut = -1;
  bool smooth = true;
  for (int block = 0; block < 600; ++block) {
   size_t frames = 1090 + size_t(block % 7); // mGBA's block sizes vary a little
   std::vector<int16_t> in(frames * 2);
   for (size_t i = 0; i < frames; ++i) { in[i * 2] = int16_t(value % 30000); in[i * 2 + 1] = int16_t(-(value % 30000)); ++value; }
   size_t n = 0;
   const int16_t* out = r.process(in.data(), frames, factor, n);
   for (size_t i = 0; i < n; ++i) {
    int v = out[i * 2];
    CHECK(out[i * 2 + 1] == -v);
    // Two input steps per output step. The very first output is the silent "previous" sample.
    if (lastOut >= 0 && !(block == 0 && i == 1) && v > lastOut && v - lastOut != 2) smooth = false;
    lastOut = v;
   }
   inTotal += (long long)frames;
   outTotal += (long long)n;
  }
  CHECK(std::llabs(outTotal - inTotal / 2) <= 1);
  CHECK(smooth);
 }
 // Upsampling (factor 2) doubles the count and interpolates between neighbours.
 {
  AudioResampler r;
  std::vector<int16_t> in{0, 0, 100, 100, 200, 200, 300, 300};
  size_t n = 0;
  const int16_t* out = r.process(in.data(), 4, 2.0, n);
  CHECK(n == 8);
  if (n == 8) CHECK(out[2] == 0 && out[4] == 0 && out[6] == 50 && out[8] == 100 && out[14] == 250);
 }
 // Single-sample blocks (the core's one-sample callback) still convert correctly.
 {
  AudioResampler r;
  long long outTotal = 0;
  for (int i = 0; i < 1000; ++i) { int16_t s[2] = {int16_t(i), int16_t(i)}; size_t n = 0; r.process(s, 1, 0.5, n); outTotal += (long long)n; }
  CHECK(std::llabs(outTotal - 500) <= 1);
 }
 if (failures) { std::printf("audio_resample_test: %d failure(s)\n", failures); return 1; }
 std::printf("audio_resample_test passed\n");
 return 0;
}
