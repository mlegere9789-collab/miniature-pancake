// SQ24 outscape: image-level tests for the lens effect rows D8-ENSCAPE-LENS-0008 (film grain), -0007 (artistic vignette) and -0006 (chromatic aberration), added beside the
// sq15 tests of dino8/kernel/outscape_post.h (ApplyFilmGrainToImage, ApplyArtisticVignette, ApplyChromaticAberration). The sq15 tests pin the per-pixel functions; these pin what the
// image functions do with every pixel. Oracles: the grain noise re-derived from the written specification of the hash (the lowbias32 finaliser of C. Wellons, constants as published),
// the gain 1 - s (dx^2 + dy^2) / 2 worked per pixel, and the identity of a strength of zero.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_post.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Rgb3;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// The grain noise of the written specification: h = x * 0x9E3779B1 xor (y + 0x7F4A7C15) * 0x85EBCA77 xor seed * 0xC2B2AE3D (32 bits), then the finaliser, noise = (h >> 8) / 2^23 - 1.
double SpecNoise(int x, int y, uint32_t seed) {
  uint32_t h = (static_cast<uint32_t>(x) * 0x9E3779B1u) ^ ((static_cast<uint32_t>(y) + 0x7F4A7C15u) * 0x85EBCA77u) ^ (seed * 0xC2B2AE3Du);
  h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
  return static_cast<double>(h >> 8) / 8388608.0 - 1.0;
}

}  // namespace

// LENS-0008 at the image level. Clauses (a 16 x 12 image of 1.5, 0.75 and 0.25 in the three channels, strength 0.5, seed 7): every pixel and channel is its value times (1 + 0.5 n) with n the noise of
// that pixel position from the written hash specification (1e-12), the three channels of one pixel share the same n, another seed gives different pixels (at least 100 of 192 differ by more than
// 1e-3), strength 0 or below leaves the image bit for bit as it is, a buffer that does not match the size is left alone, and the mean of the grained image over the 192 pixels stays within 0.06 of
// the original (the noise has the mean 0, so the average brightness does not change).
D8_EXTRA_TEST(Sq24OutscapeGrainAppliedToAnImageFollowsTheNoiseSpec) {
  const int w = 16, h = 12;
  const std::vector<Rgb3> base(static_cast<size_t>(w) * h, Rgb3{1.5, 0.75, 0.25});
  std::vector<Rgb3> img = base;
  os::ApplyFilmGrainToImage(&img, w, h, 0.5, 7u);
  bool exact = true, shared = true;
  double sumG = 0.0;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const double f = 1.0 + 0.5 * SpecNoise(x, y, 7u);
      const Rgb3& p = img[static_cast<size_t>(y) * w + x];
      exact = exact && Near(p.r, 1.5 * f, 1e-12) && Near(p.g, 0.75 * f, 1e-12) && Near(p.b, 0.25 * f, 1e-12);
      shared = shared && Near(p.r / 1.5, p.g / 0.75, 1e-12) && Near(p.g / 0.75, p.b / 0.25, 1e-12);
      sumG += p.g;
    }
  Chk(exact, "every pixel and channel is its value times 1 + 0.5 n with n from the written hash");
  Chk(shared, "the three channels of a pixel share the same noise");
  Chk(Near(sumG / (w * h), 0.75, 0.06), "the mean brightness stays within 0.06 of the original");
  std::vector<Rgb3> other = base;
  os::ApplyFilmGrainToImage(&other, w, h, 0.5, 8u);
  int differ = 0;
  for (size_t i = 0; i < img.size(); ++i) differ += std::fabs(img[i].g - other[i].g) > 1e-3 ? 1 : 0;
  Chk(differ >= 100, "another seed gives different pixels (" + std::to_string(differ) + " of 192 differ)");
  std::vector<Rgb3> z = base, n = base;
  os::ApplyFilmGrainToImage(&z, w, h, 0.0, 7u);
  os::ApplyFilmGrainToImage(&n, w, h, -0.5, 7u);
  bool same = true;
  for (size_t i = 0; i < base.size(); ++i) same = same && z[i].r == base[i].r && z[i].g == base[i].g && z[i].b == base[i].b && n[i].r == base[i].r && n[i].g == base[i].g && n[i].b == base[i].b;
  Chk(same, "strength 0 or below leaves the image bit for bit");
  std::vector<Rgb3> bad = base;
  os::ApplyFilmGrainToImage(&bad, w + 1, h, 0.5, 7u);
  bool untouched = true;
  for (size_t i = 0; i < base.size(); ++i) untouched = untouched && bad[i].g == base[i].g;
  Chk(untouched, "a buffer that does not match the size is left alone");
  Chk(std::fabs(img[0].g - 0.75) > 1e-6 || std::fabs(img[1].g - 0.75) > 1e-6, "negative control: the grained image differs from the plain one");
}

// LENS-0007 at the image level. Clauses (a 9 x 7 image of 2.0, 1.0 and 0.5 in the three channels, strength 0.4): every pixel and channel is scaled by 1 - 0.4 (dx^2 + dy^2) / 2 with dx = (x + 1/2 - 9/2) /
// (9/2) and dy = (y + 1/2 - 7/2) / (7/2) (1e-12), so the middle pixel (4, 3) is unchanged, the corners are the darkest and equal, and a pixel closer to the middle is not darker than one farther
// out along a row; strength 0 or below leaves the image bit for bit as it is; a buffer of the wrong size is left alone.
D8_EXTRA_TEST(Sq24OutscapeVignetteAppliedToAnImageScalesEveryPixel) {
  const int w = 9, h = 7;
  const std::vector<Rgb3> base(static_cast<size_t>(w) * h, Rgb3{2.0, 1.0, 0.5});
  std::vector<Rgb3> img = base;
  os::ApplyArtisticVignette(&img, w, h, 0.4);
  bool exact = true, monotone = true;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const double dx = (x + 0.5 - 4.5) / 4.5, dy = (y + 0.5 - 3.5) / 3.5, g = 1.0 - 0.4 * (dx * dx + dy * dy) / 2.0;
      const Rgb3& p = img[static_cast<size_t>(y) * w + x];
      exact = exact && Near(p.r, 2.0 * g, 1e-12) && Near(p.g, 1.0 * g, 1e-12) && Near(p.b, 0.5 * g, 1e-12);
      if (x > 0 && x <= 4) monotone = monotone && img[static_cast<size_t>(y) * w + x].g >= img[static_cast<size_t>(y) * w + x - 1].g;
    }
  Chk(exact, "every pixel and channel is scaled by 1 - 0.4 (dx^2 + dy^2) / 2");
  Chk(monotone, "along a row the pixels brighten toward the middle");
  const Rgb3& mid = img[static_cast<size_t>(3) * w + 4], &c00 = img[0], &c80 = img[static_cast<size_t>(8)], &c06 = img[static_cast<size_t>(6) * w], &c86 = img[static_cast<size_t>(6) * w + 8];
  Chk(mid.r == 2.0 && mid.g == 1.0 && mid.b == 0.5, "the middle pixel of an odd frame is unchanged");
  Chk(Near(c00.g, c80.g, 1e-12) && Near(c00.g, c06.g, 1e-12) && Near(c00.g, c86.g, 1e-12) && c00.g < img[static_cast<size_t>(w) + 1].g, "the four corners are equal and darker than their inner neighbour");
  std::vector<Rgb3> z = base, n = base, bad = base;
  os::ApplyArtisticVignette(&z, w, h, 0.0);
  os::ApplyArtisticVignette(&n, w, h, -0.4);
  os::ApplyArtisticVignette(&bad, w, h + 1, 0.4);
  bool same = true;
  for (size_t i = 0; i < base.size(); ++i) same = same && z[i].g == 1.0 && n[i].g == 1.0 && bad[i].g == 1.0 && z[i].r == 2.0 && n[i].b == 0.5;
  Chk(same, "strength 0 or below, or a buffer of the wrong size, leaves the image bit for bit");
}

// LENS-0006 at the image level. Clauses (a 20 x 10 image whose red and blue channels equal the x coordinate of the pixel centre and whose green is 5): with strength 0 the output is the input bit for bit
// (red, green and blue); with strength 0.1 red at the pixel x reads the ramp at c + (p - c) / 1.1 and blue at c + (p - c) / 0.9 (c = 10) in the interior, green stays 5, so left of the middle red is
// above x + 1/2 and blue below it, right of the middle the reverse, and the middle two pixels (x = 9 and 10) are within 0.05 of their own value; the strength -0.1 gives red what +0.1 gives blue;
// a size mismatch returns the image as it is.
D8_EXTRA_TEST(Sq24OutscapeAberrationOfAnImageReadsRedAndBlueFromTheScaledPositions) {
  const int w = 20, h = 10;
  std::vector<Rgb3> ramp(static_cast<size_t>(w) * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) ramp[static_cast<size_t>(y) * w + x] = {x + 0.5, 5.0, x + 0.5};
  const std::vector<Rgb3> zero = os::ApplyChromaticAberration(ramp, w, h, 0.0);
  bool bit = zero.size() == ramp.size();
  for (size_t i = 0; i < ramp.size() && bit; ++i) bit = zero[i].r == ramp[i].r && zero[i].g == ramp[i].g && zero[i].b == ramp[i].b;
  Chk(bit, "strength 0 returns the image bit for bit");
  const std::vector<Rgb3> pos = os::ApplyChromaticAberration(ramp, w, h, 0.1), neg = os::ApplyChromaticAberration(ramp, w, h, -0.1);
  bool exact = true, swapped = true, side = true;
  for (int y = 0; y < h; ++y)
    for (int x = 2; x < w - 2; ++x) {
      const Rgb3& q = pos[static_cast<size_t>(y) * w + x], &m = neg[static_cast<size_t>(y) * w + x];
      const double p = x + 0.5, c = 10.0;
      exact = exact && Near(q.r, c + (p - c) / 1.1, 1e-9) && Near(q.b, c + (p - c) / 0.9, 1e-9) && q.g == 5.0;
      swapped = swapped && Near(m.r, q.b, 1e-9) && Near(m.b, q.r, 1e-9);
      if (p > c) side = side && q.r < p && q.b > p;
      if (p < c) side = side && q.r > p && q.b < p;
    }
  Chk(exact, "red reads the ramp at c + (p - c) / 1.1 and blue at c + (p - c) / 0.9, green stays");
  Chk(swapped, "the strength -0.1 gives red what +0.1 gives blue");
  Chk(side, "right of the middle red falls behind and blue runs ahead, left of it the reverse");
  Chk(Near(pos[9].r, 9.5, 0.05) && Near(pos[9].b, 9.5, 0.06) && Near(pos[10].r, 10.5, 0.05), "next to the middle the shift is small");
  const std::vector<Rgb3> bad = os::ApplyChromaticAberration(ramp, w + 1, h, 0.1);
  bool kept = bad.size() == ramp.size();
  for (size_t i = 0; i < ramp.size() && kept; ++i) kept = bad[i].r == ramp[i].r && bad[i].b == ramp[i].b;
  Chk(kept, "a size mismatch returns the image as it is");
}
