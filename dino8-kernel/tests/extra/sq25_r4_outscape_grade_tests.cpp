// SQ25 r4 test-repair squad: Outscape output encoding rows D8-ENSCAPE-EXPOSURE-0022 (display or linear encoding) and D8-ENSCAPE-EXPOSURE-0024 (dithered eight-bit output).
// The earlier tests judge the dither by its statistics, which a different but equally random hash would also pass. These tests pin the noise to a separate reference
// computation (the published 32-bit integer hash "lowbias32" of C. Wellons, 2018, public domain, written out again here in different form) and the code of a pixel to the
// rounding rule written in the row statement, and they pin the two sanitising helpers of the encoder to their definitions.
#include <cmath>
#include <cstdint>
#include <limits>

#include "dino8/kernel/outscape_grade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

// lowbias32 by its definition: x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16 (all arithmetic modulo 2^32).
uint32_t RefHash(uint32_t x) {
  x = x ^ (x >> 16);
  x = static_cast<uint32_t>((static_cast<uint64_t>(x) * 0x7feb352dULL) & 0xFFFFFFFFULL);
  x = x ^ (x >> 15);
  x = static_cast<uint32_t>((static_cast<uint64_t>(x) * 0x846ca68bULL) & 0xFFFFFFFFULL);
  x = x ^ (x >> 16);
  return x;
}
// The pixel key of the dither: (x * 0x9E3779B1) xor ((y + 0x7F4A7C15) * 0x85EBCA77), the two odd multipliers of the golden ratio and of xxHash, modulo 2^32.
uint32_t RefKey(int x, int y) {
  const uint64_t a = (static_cast<uint64_t>(static_cast<uint32_t>(x)) * 0x9E3779B1ULL) & 0xFFFFFFFFULL;
  const uint64_t b = ((static_cast<uint64_t>(static_cast<uint32_t>(y)) + 0x7F4A7C15ULL) & 0xFFFFFFFFULL) * 0x85EBCA77ULL & 0xFFFFFFFFULL;
  return static_cast<uint32_t>(a ^ b);
}
// Triangular noise: the sum of two uniform values of width 1 (the top 24 bits of two hashes, divided by 2^24) minus 1; the second hash is of the key xor 0xC2B2AE35.
double RefNoise(int x, int y) {
  const uint32_t key = RefKey(x, y);
  const double u1 = static_cast<double>(RefHash(key) >> 8) / 16777216.0;
  const double u2 = static_cast<double>(RefHash(key ^ 0xC2B2AE35U) >> 8) / 16777216.0;
  return u1 + u2 - 1.0;
}
}  // namespace

// D8-ENSCAPE-EXPOSURE-0024 (the noise). Oracle: the reference hash above, evaluated for every pixel of a 64 x 64 block, for a block that starts at negative coordinates, and for a few far
// pixels; the noise of the encoder must equal it exactly (same bits: both are sums of the same two exact binary fractions). A hash with a step dropped or a changed shift gives other
// values for most pixels; the statistics of the noise would not show that.
D8_EXTRA_TEST(Sq25R4DitherNoiseIsTheReferenceHashOfThePixel) {
  bool same = true;
  int bad = 0;
  for (int y = -16; y < 64; ++y)
    for (int x = -16; x < 64; ++x)
      if (DitherNoise(x, y) != RefNoise(x, y)) { same = false; ++bad; }
  d8test::Check(same && bad == 0, "dither noise: every pixel of the 80 x 80 block equals the reference hash");
  for (int p : {1000, 4095, 65535, 100000, 2147483647}) {
    d8test::Check(DitherNoise(p, 7) == RefNoise(p, 7) && DitherNoise(7, p) == RefNoise(7, p) && DitherNoise(p, p) == RefNoise(p, p), "dither noise: far pixels equal the reference hash");
  }
  // the two halves of the key differ: swapping x and y gives another noise for most pixels
  int different = 0;
  for (int k = 1; k < 64; ++k) if (DitherNoise(k, 3) != DitherNoise(3, k)) ++different;
  d8test::Check(different > 55, "dither noise: the pixel (x, y) and the pixel (y, x) get different values");
}

// D8-ENSCAPE-EXPOSURE-0024 (the code). Oracle: the statement of the row: the eight-bit code is v * 255 plus the noise, rounded to the nearest code and limited to 0..255, and exactly
// 0 or less (and NaN) gives 0 and 1 or more gives 255 with no noise. The reference rounds with floor(t + 0.5) of the reference noise. Compared at every pixel of a 48 x 48 block for the values
// 0.001, 0.02, 0.2, 0.3333, 0.5, 0.75, 0.998 and 0.999999; the first mid value must also differ from the plain rounding in at least one pixel (so the noise matters).
D8_EXTRA_TEST(Sq25R4DitheredCodeIsTheRoundedValuePlusTheReferenceNoise) {
  bool same = true;
  int differsFromPlain = 0;
  for (double v : {0.001, 0.02, 0.2, 0.3333, 0.5, 0.75, 0.998, 0.999999})
    for (int y = 0; y < 48; ++y)
      for (int x = 0; x < 48; ++x) {
        double want = std::floor(v * 255.0 + RefNoise(x, y) + 0.5);
        want = want < 0.0 ? 0.0 : want > 255.0 ? 255.0 : want;
        const int got = QuantizeDithered8(v, x, y);
        if (got != static_cast<int>(want)) same = false;
        if (v == 0.3333 && got != static_cast<int>(std::floor(v * 255.0 + 0.5))) ++differsFromPlain;
      }
  d8test::Check(same, "dithered code: v * 255 plus the reference noise, rounded and limited, at every pixel");
  d8test::Check(differsFromPlain > 100, "dithered code: the noise changes the rounding of the value 0.3333 at many pixels");
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  bool ends = true;
  for (int y = 0; y < 16; ++y)
    for (int x = 0; x < 16; ++x)
      if (QuantizeDithered8(0.0, x, y) != 0 || QuantizeDithered8(-0.5, x, y) != 0 || QuantizeDithered8(nan, x, y) != 0 || QuantizeDithered8(-inf, x, y) != 0 || QuantizeDithered8(1.0, x, y) != 255 ||
          QuantizeDithered8(1.5, x, y) != 255 || QuantizeDithered8(inf, x, y) != 255)
        ends = false;
  d8test::Check(ends, "dithered code: 0 and less and NaN give code 0, 1 and more give code 255, at every pixel");
  // a value just above 0 (and just below 1) is still dithered: some pixel gets code 1 (254) and some code 0 (255)
  int ones = 0, zeros = 0, c254 = 0, c255 = 0;
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x) {
      (QuantizeDithered8(0.4 / 255.0, x, y) == 1 ? ones : zeros) += 1;
      (QuantizeDithered8(1.0 - 0.4 / 255.0, x, y) == 254 ? c254 : c255) += 1;
    }
  d8test::Check(ones > 0 && zeros > ones && c254 > 0 && c255 > c254, "dithered code: 0.4 of a code above black reaches code 1 at some pixels, 0.4 below white reaches code 254 at some pixels, but mostly stay");
}

// D8-ENSCAPE-EXPOSURE-0022 (the helpers of the encoder). Oracle: the definitions in the comments of the helpers: a scene value is made safe: NaN and negative values become 0, values above 1e30
// (and +infinity) become 1e30, everything in between (also exactly 0 and exactly 1e30) is kept; a display value: NaN becomes 0 and the rest is limited to 0..1 (exactly 0, 0.5 and 1 are kept,
// 1.0000001 becomes 1, -1e-12 becomes 0). In display mode the encoded value of a tone value of exactly 1 is exactly 1, in linear mode a value above 1 is kept: 2.5 stays 2.5 and 1e30 stays 1e30.
D8_EXTRA_TEST(Sq25R4TheSanitisingHelpersOfTheEncoderFollowTheirDefinitions) {
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  d8test::Check(SanitizeScene(nan) == 0.0 && SanitizeScene(-1e-300) == 0.0 && SanitizeScene(-inf) == 0.0 && SanitizeScene(-5.0) == 0.0, "sanitise scene: NaN and negative values become 0");
  d8test::Check(SanitizeScene(0.0) == 0.0 && SanitizeScene(1e-300) == 1e-300 && SanitizeScene(0.25) == 0.25 && SanitizeScene(7.0) == 7.0 && SanitizeScene(1e30) == 1e30 && SanitizeScene(5e29) == 5e29 && SanitizeScene(1e29) == 1e29, "sanitise scene: 0 and the values up to 1e30 are kept");
  d8test::Check(SanitizeScene(1.0000001e30) == 1e30 && SanitizeScene(1e300) == 1e30 && SanitizeScene(inf) == 1e30, "sanitise scene: values above 1e30 and +infinity become 1e30");
  d8test::Check(SanitizeDisplay(nan) == 0.0 && SanitizeDisplay(-1e-12) == 0.0 && SanitizeDisplay(-inf) == 0.0 && SanitizeDisplay(0.0) == 0.0, "sanitise display: NaN and negative values become 0");
  d8test::Check(SanitizeDisplay(0.5) == 0.5 && SanitizeDisplay(1.0) == 1.0 && SanitizeDisplay(1.0000001) == 1.0 && SanitizeDisplay(1e300) == 1.0 && SanitizeDisplay(inf) == 1.0, "sanitise display: the rest is limited to 1");
  d8test::Check(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Aces, 2.5, 1.0) == 2.5 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 1e30, 1.0) == 1e30 &&
                    EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 0.0, 5.0) == 0.0, "linear output: values above 1 and the top of the scene range are kept, black stays black");
  // a negative scene value is black whatever the scale: -2 at the scale -3 would be +6 if the sign were not removed first
  d8test::Check(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, -2.0, -3.0) == 0.0 && EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Aces, -2.0, -3.0) == 0.0 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, -inf, -1.0) == 0.0, "output: a negative scene value is black at a negative scale too");
  // an exposure scale of 0 gives black in both modes; a negative scale is made safe like a negative value
  d8test::Check(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 3.0, 0.0) == 0.0 && EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Aces, 3.0, 0.0) == 0.0 &&
                    EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 3.0, -2.0) == 0.0, "output: an exposure scale of zero (or below) gives black");
}
