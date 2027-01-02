// SQ11 outscape: output sizing, noise and path motion tests for the Register rows D8-ENSCAPE-QUALITY-0004 (resolution scale), D8-ENSCAPE-QUALITY-0005
// (noise falls with the square root of the sample count) and D8-ENSCAPE-ASSETS-0011 (constant speed along a path). Functions under test: PlanResolutionScale,
// AreaDownsample, BilinearUpsample, PolylineLength, PointAlongPath, AssetPositionOnPath in dino8/kernel/outscape_output.h and RefineProgressively in
// outscape_refine.h. Oracles: sizes and means worked by hand, a linear ramp that bilinear sampling must reproduce, the variance of a mean of independent
// uniform samples (sigma / sqrt(N), sigma^2 = 1/12), and polyline lengths worked from the Pythagorean theorem.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_output.h"
#include "dino8/kernel/outscape_refine.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
double SumOf(const std::vector<double>& v) {
  double s = 0.0;
  for (double x : v) s += x;
  return s;
}
// xorshift64* (Vigna): a generator unrelated to the code under test
uint64_t Xs(uint64_t* s) {
  *s ^= *s >> 12;
  *s ^= *s << 25;
  *s ^= *s >> 27;
  return *s * 2685821657736338717ull;
}
double U01(uint64_t* s) { return static_cast<double>(Xs(s) >> 11) / 9007199254740992.0; }

}  // namespace

// QUALITY-0004. Clauses: scale 2 renders at twice the width and height (1920 x 1080 gives 3840 x 2160) with 4 rendered pixels per output pixel and averages down;
// scale 0.5 renders 960 x 540 with a quarter of a pixel per output pixel and resamples up; scale 1 renders at the output size with neither;
// scale 1.5 on 100 x 50 renders 150 x 75; sizes round to the nearest pixel (0.333 on 100 x 50 gives 33 x 17) and never fall below 1 x 1; a scale that is not
// positive, an unknown scale or an output below 1 x 1 is refused with an all-zero plan. The averaging down keeps the mean of the plane (a constant plane
// stays constant, a checkerboard of 0 and 1 averages to 0.5 at factor 2, a 3 to 2 reduction of (a, b, c) gives ((a + b / 2) / 1.5, (b / 2 + c) / 1.5)); the resampling up
// reproduces a linear ramp exactly away from the border (a 2 to 4 resampling of (0, 1) gives 0, 0.25, 0.75, 1) and keeps constants.
D8_EXTRA_TEST(Sq11OutscapeResolutionScaleRendersMoreOrFewerPixels) {
  os::ScalePlan p = os::PlanResolutionScale(1920, 1080, 2.0);
  Chk(p.renderWidth == 3840 && p.renderHeight == 2160 && p.samplesPerOutputPixel == 4.0 && p.downsample && !p.upsample, "scale: 2 renders 3840 x 2160, 4 samples per output pixel, averaged down");
  p = os::PlanResolutionScale(1920, 1080, 0.5);
  Chk(p.renderWidth == 960 && p.renderHeight == 540 && p.samplesPerOutputPixel == 0.25 && !p.downsample && p.upsample, "scale: 0.5 renders 960 x 540, a quarter pixel per output pixel, resampled up");
  p = os::PlanResolutionScale(1920, 1080, 1.0);
  Chk(p.renderWidth == 1920 && p.renderHeight == 1080 && p.samplesPerOutputPixel == 1.0 && !p.downsample && !p.upsample, "scale: 1 renders at the output size");
  p = os::PlanResolutionScale(100, 50, 1.5);
  Chk(p.renderWidth == 150 && p.renderHeight == 75 && p.samplesPerOutputPixel == 2.25, "scale: 1.5 on 100 x 50 renders 150 x 75");
  p = os::PlanResolutionScale(100, 50, 0.333);
  Chk(p.renderWidth == 33 && p.renderHeight == 17 && p.upsample, "scale: 0.333 on 100 x 50 rounds to 33 x 17");
  p = os::PlanResolutionScale(100, 50, 0.337);
  Chk(p.renderWidth == 34 && p.renderHeight == 17, "scale: 0.337 on 100 x 50 rounds 33.7 up to 34 and 16.85 up to 17");
  p = os::PlanResolutionScale(10, 10, 0.01);
  Chk(p.renderWidth == 1 && p.renderHeight == 1, "scale: never below 1 x 1");
  Chk(os::PlanResolutionScale(100, 50, 0.0).renderWidth == 0 && os::PlanResolutionScale(100, 50, -2.0).renderWidth == 0 && os::PlanResolutionScale(100, 50, std::nan("")).renderWidth == 0 &&
          os::PlanResolutionScale(100, 50, INFINITY).renderWidth == 0 && os::PlanResolutionScale(0, 50, 2.0).renderWidth == 0 && os::PlanResolutionScale(100, 0, 2.0).renderHeight == 0,
      "scale: a bad scale or output size is refused");
  Chk(os::PlanResolutionScale(100, 50, 0.0).samplesPerOutputPixel == 0.0 && !os::PlanResolutionScale(100, 50, 0.0).downsample, "scale: a refused plan has no samples and no resampling");
  // area averaging
  const std::vector<double> flat(6 * 4, 0.7);
  const std::vector<double> flatOut = os::AreaDownsample(flat, 6, 4, 3, 2);
  bool constant = flatOut.size() == 6;
  for (double v : flatOut) constant = constant && Near(v, 0.7, 1e-12);
  Chk(constant, "scale: a constant plane stays constant when averaged down");
  std::vector<double> check(8 * 8);
  for (int y = 0; y < 8; ++y)
    for (int x = 0; x < 8; ++x) check[y * 8 + x] = (x + y) % 2;
  const std::vector<double> half = os::AreaDownsample(check, 8, 8, 4, 4);
  bool allHalf = half.size() == 16;
  for (double v : half) allHalf = allHalf && Near(v, 0.5, 1e-12);
  Chk(allHalf, "scale: a checkerboard of 0 and 1 averages to 0.5 at factor 2");
  const std::vector<double> three = os::AreaDownsample({2.0, 5.0, 11.0}, 3, 1, 2, 1);
  Chk(three.size() == 2 && Near(three[0], (2.0 + 2.5) / 1.5, 1e-12) && Near(three[1], (2.5 + 11.0) / 1.5, 1e-12), "scale: 3 to 2 gives the overlap-weighted means (3 and 9)");
  std::vector<double> ramp(9 * 6);
  uint64_t seed = 77;
  for (double& v : ramp) v = U01(&seed);
  const std::vector<double> r23 = os::AreaDownsample(ramp, 9, 6, 6, 4);
  Chk(Near(SumOf(r23) * (9.0 * 6.0) / (6.0 * 4.0), SumOf(ramp), 1e-9), "scale: the total light is kept when averaged down by 3 / 2");
  const std::vector<double> box = os::AreaDownsample(ramp, 9, 6, 3, 2);
  Chk(Near(box[0], (ramp[0] + ramp[1] + ramp[2] + ramp[9] + ramp[10] + ramp[11] + ramp[18] + ramp[19] + ramp[20]) / 9.0, 1e-12), "scale: an integer factor gives plain box means");
  // different factors across and down: plain box means over the (sw / dw) x (sh / dh) blocks
  {
    struct Dim { int sw, sh, dw, dh; };
    for (const Dim& d : {Dim{8, 3, 2, 3}, Dim{4, 6, 2, 2}, Dim{6, 8, 3, 1}, Dim{9, 2, 1, 2}}) {
      std::vector<double> src(static_cast<size_t>(d.sw) * d.sh);
      for (double& v : src) v = U01(&seed);
      const std::vector<double> o = os::AreaDownsample(src, d.sw, d.sh, d.dw, d.dh);
      const int bx = d.sw / d.dw, by = d.sh / d.dh;
      bool ok = o.size() == static_cast<size_t>(d.dw) * d.dh;
      for (int j = 0; j < d.dh && ok; ++j)
        for (int i = 0; i < d.dw; ++i) {
          double sum = 0.0;
          for (int y = 0; y < by; ++y)
            for (int x = 0; x < bx; ++x) sum += src[static_cast<size_t>(j * by + y) * d.sw + i * bx + x];
          if (!Near(o[static_cast<size_t>(j) * d.dw + i], sum / (bx * by), 1e-12)) ok = false;
        }
      Chk(ok, "scale: box means for " + std::to_string(d.sw) + " x " + std::to_string(d.sh) + " down to " + std::to_string(d.dw) + " x " + std::to_string(d.dh));
    }
  }
  Chk(os::PlanResolutionScale(1, 1, 2.0).renderWidth == 2 && os::PlanResolutionScale(1, 1, 2.0).renderHeight == 2 && os::PlanResolutionScale(1, 1, 2.0).samplesPerOutputPixel == 4.0,
      "scale: an output of 1 x 1 pixel is valid and renders 2 x 2 at scale 2");
  Chk(os::PlanResolutionScale(7, 3, 2.0).renderWidth == 14 && os::PlanResolutionScale(7, 3, 2.0).renderHeight == 6, "scale: width and height both follow the scale");
  // bilinear upsampling
  const std::vector<double> up = os::BilinearUpsample({0.0, 1.0}, 2, 1, 4, 1);
  Chk(up.size() == 4 && Near(up[0], 0.0, 1e-12) && Near(up[1], 0.25, 1e-12) && Near(up[2], 0.75, 1e-12) && Near(up[3], 1.0, 1e-12), "scale: 2 to 4 gives 0, 0.25, 0.75, 1");
  std::vector<double> lin(5 * 4);
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 5; ++x) lin[y * 5 + x] = 2.0 * x - 0.5 * y + 1.0;
  const std::vector<double> big = os::BilinearUpsample(lin, 5, 4, 20, 16);
  bool exact = true;
  for (int j = 0; j < 16; ++j)
    for (int i = 0; i < 20; ++i) {
      const double u = (i + 0.5) * 5.0 / 20.0 - 0.5, v = (j + 0.5) * 4.0 / 16.0 - 0.5;
      if (u < 0.0 || u > 4.0 || v < 0.0 || v > 3.0) continue;
      if (!Near(big[j * 20 + i], 2.0 * u - 0.5 * v + 1.0, 1e-12)) exact = false;
    }
  Chk(exact, "scale: a linear ramp is reproduced exactly by the resampling up");
  {
    // different factors across (3) and down (2): the ramp must still come back exactly
    const std::vector<double> big2 = os::BilinearUpsample(lin, 5, 4, 15, 8);
    bool ex2 = big2.size() == 120;
    for (int j = 0; j < 8; ++j)
      for (int i = 0; i < 15; ++i) {
        const double u = (i + 0.5) * 5.0 / 15.0 - 0.5, v = (j + 0.5) * 4.0 / 8.0 - 0.5;
        if (u < 0.0 || u > 4.0 || v < 0.0 || v > 3.0) continue;
        if (!Near(big2[j * 15 + i], 2.0 * u - 0.5 * v + 1.0, 1e-12)) ex2 = false;
      }
    Chk(ex2, "scale: a linear ramp is reproduced exactly with different factors across and down");
    // at the border the resampling holds the edge value (it does not extrapolate)
    Chk(Near(big[0], 1.0, 1e-12) && Near(big[19], 9.0, 1e-12) && Near(big[15 * 20], 1.0 - 1.5, 1e-12), "scale: the corners hold the edge values of the source, not an extrapolation");
  }
  const std::vector<double> cst = os::BilinearUpsample(std::vector<double>(3 * 3, 0.25), 3, 3, 7, 5);
  bool cc = true;
  for (double v : cst) cc = cc && Near(v, 0.25, 1e-12);
  Chk(cc && cst.size() == 35, "scale: a constant plane stays constant when resampled up");
  Chk(!Near(up[1], 0.5, 0.1), "scale: negative control, the resampling is not nearest-neighbour or a plain mix");
}

// QUALITY-0005. Frames of independent noise (uniform on [0,1), standard deviation 1/sqrt(12) = 0.288675 per pixel) are averaged by RefineProgressively. Clauses:
// the standard deviation over 6000 pixels of the average of N frames is 0.288675 / sqrt(N) within 5 percent for N = 1, 4, 16, 64 (the 5 percent is four times the
// sampling error of the estimate); 4 times the samples halves it within 8 percent (the sketch's 15 percent is wider); the mean stays 0.5 within 0.01; frames past
// the limit are ignored so the noise stops falling there; a camera move restarts at the noise of a single frame.
D8_EXTRA_TEST(Sq11OutscapeNoiseFallsWithTheSquareRootOfTheSampleCount) {
  const int M = 6000;
  uint64_t seed = 123456789;
  os::ProgressiveImage img;
  img.limit = 64;
  double sdAt[65] = {0.0}, meanAt[65] = {0.0};
  for (int n = 1; n <= 64; ++n) {
    std::vector<double> frame(M);
    for (double& v : frame) v = U01(&seed);
    Chk(os::RefineProgressively(&img, n == 1, frame), "noise: frame " + std::to_string(n) + " is accepted");
    double mu = 0.0;
    for (double v : img.mean) mu += v;
    mu /= M;
    double var = 0.0;
    for (double v : img.mean) var += (v - mu) * (v - mu);
    sdAt[n] = std::sqrt(var / (M - 1));
    meanAt[n] = mu;
  }
  const double sigma = std::sqrt(1.0 / 12.0);
  for (int n : {1, 4, 16, 64}) {
    Chk(Near(sdAt[n], sigma / std::sqrt(static_cast<double>(n)), 0.05 * sigma / std::sqrt(static_cast<double>(n))), "noise: the standard deviation after " + std::to_string(n) + " samples is 0.2887 / sqrt(N)");
    Chk(Near(meanAt[n], 0.5, 0.01), "noise: the mean stays 0.5 after " + std::to_string(n) + " samples");
  }
  for (int n : {1, 4, 16}) Chk(Near(sdAt[4 * n] / sdAt[n], 0.5, 0.04), "noise: 4 times the samples halves the noise, from " + std::to_string(n) + " to " + std::to_string(4 * n));
  Chk(img.samples == 64, "noise: 64 frames averaged");
  const std::vector<double> before = img.mean;
  std::vector<double> extra(M);
  for (double& v : extra) v = U01(&seed);
  Chk(!os::RefineProgressively(&img, false, extra) && img.mean == before, "noise: a frame past the limit is ignored and the image does not change");
  Chk(os::RefineProgressively(&img, true, extra) && img.samples == 1 && img.mean == extra, "noise: a camera move restarts from the new frame alone");
  {
    // the running mean is exact for every pixel, the last included: (1,2,3,4) and (3,2,1,0) average to (2,2,2,2); a third frame (5,5,5,5) gives (3,3,3,3)
    os::ProgressiveImage tiny;
    tiny.limit = 8;
    os::RefineProgressively(&tiny, true, {1.0, 2.0, 3.0, 4.0});
    os::RefineProgressively(&tiny, false, {3.0, 2.0, 1.0, 0.0});
    Chk(tiny.samples == 2 && tiny.mean.size() == 4u && Near(tiny.mean[0], 2.0, 1e-12) && Near(tiny.mean[1], 2.0, 1e-12) && Near(tiny.mean[2], 2.0, 1e-12) && Near(tiny.mean[3], 2.0, 1e-12),
        "noise: two frames average to the exact mean in every pixel");
    os::RefineProgressively(&tiny, false, {5.0, 5.0, 5.0, 5.0});
    Chk(tiny.samples == 3 && Near(tiny.mean[0], 3.0, 1e-12) && Near(tiny.mean[3], 3.0, 1e-12), "noise: a third frame moves the mean by (x - mean) / 3");
    os::ProgressiveImage zeroLimit;
    zeroLimit.limit = 0;
    Chk(os::RefineProgressively(&zeroLimit, true, {1.0}) && !os::RefineProgressively(&zeroLimit, false, {9.0}) && zeroLimit.mean[0] == 1.0, "noise: a limit below 1 counts as 1, the first frame only");
    os::ProgressiveImage resized;
    os::RefineProgressively(&resized, true, {1.0, 1.0});
    Chk(os::RefineProgressively(&resized, false, {2.0, 2.0, 2.0}) && resized.samples == 1 && resized.mean.size() == 3u, "noise: a frame of a different size restarts the average");
  }
  Chk(sdAt[64] < 0.5 * sdAt[1], "noise: negative control, 64 samples are far quieter than 1");
}

// ASSETS-0011. Clauses: an asset that starts at the start of the path at time 0 is at arc length speed * t: a 14 m straight path at 1.4 m/s reaches the end after 10 s
// and is at the midpoint after 5; on the L-shaped path (0,0,0), (10,0,0), (10,5,0) of length 15 at 2 m/s, t = 2.5 is (5,0,0), t = 5 is the corner (10,0,0), t = 6.5 is
// (10,3,0); the distance covered between two instants is speed times the time between them (200 steps of 0.25 s at 2 m/s, each chord 0.5 m while on the path, the sum of chords 15 m); after the end the asset stays at the end, or with looping starts again (t = 8 at 2 m/s is arc length 16 = 1 m past the start; t = 7.5 is the start);
// a time before 0, a speed of 0 or less, or an unknown number gives the start; the length of the path is the sum of its segments (a 3-4-5 path gives 5, the L path 15);
// zero-length segments are skipped; an empty path gives the origin and a single point gives itself.
D8_EXTRA_TEST(Sq11OutscapeAssetMovesAlongItsPathAtConstantSpeed) {
  const std::vector<os::Pt3> straight = {{0, 0, 0}, {14, 0, 0}};
  os::Pt3 p = os::AssetPositionOnPath(straight, 1.4, 10.0, false);
  Chk(Near(p.x, 14.0, 1e-9) && Near(p.y, 0.0, 1e-12), "path: 1.4 m/s on a 14 m path reaches the end after 10 s");
  p = os::AssetPositionOnPath(straight, 1.4, 5.0, false);
  Chk(Near(p.x, 7.0, 1e-9), "path: after 5 s it is at the midpoint");
  p = os::AssetPositionOnPath(straight, 1.4, 0.0, false);
  Chk(p.x == 0.0 && p.y == 0.0, "path: at time 0 it is at the start");
  const std::vector<os::Pt3> ell = {{0, 0, 0}, {10, 0, 0}, {10, 5, 0}};
  Chk(Near(os::PolylineLength(ell), 15.0, 1e-12), "path: the L path is 15 m long");
  Chk(Near(os::PolylineLength({{0, 0, 0}, {3, 4, 0}}), 5.0, 1e-12) && Near(os::PolylineLength({{0, 0, 0}, {1, 2, 2}, {1, 2, 2}, {1, 2, 5}}), 6.0, 1e-12), "path: lengths 5 (3-4-5) and 3 + 3 = 6 with a repeated point");
  Chk(os::PolylineLength({}) == 0.0 && os::PolylineLength({{1, 1, 1}}) == 0.0, "path: no length for fewer than two points");
  p = os::AssetPositionOnPath(ell, 2.0, 2.5, false);
  Chk(Near(p.x, 5.0, 1e-9) && Near(p.y, 0.0, 1e-12), "path: L path at 2 m/s, 2.5 s is (5, 0)");
  p = os::AssetPositionOnPath(ell, 2.0, 5.0, false);
  Chk(Near(p.x, 10.0, 1e-9) && Near(p.y, 0.0, 1e-9), "path: 5 s is the corner (10, 0)");
  p = os::AssetPositionOnPath(ell, 2.0, 6.5, false);
  Chk(Near(p.x, 10.0, 1e-9) && Near(p.y, 3.0, 1e-9), "path: 6.5 s is (10, 3)");
  p = os::AssetPositionOnPath(ell, 2.0, 20.0, false);
  Chk(Near(p.x, 10.0, 1e-9) && Near(p.y, 5.0, 1e-9), "path: after the end the asset stays at the end");
  p = os::AssetPositionOnPath(ell, 2.0, 8.0, true);
  Chk(Near(p.x, 1.0, 1e-9) && Near(p.y, 0.0, 1e-9), "path: looping, 8 s at 2 m/s is 1 m past the start");
  p = os::AssetPositionOnPath(ell, 2.0, 7.5, true);
  Chk(Near(p.x, 0.0, 1e-9) && Near(p.y, 0.0, 1e-9), "path: looping, a whole length is the start again");
  p = os::AssetPositionOnPath(ell, 2.0, 11.5, true);
  Chk(Near(p.x, 8.0, 1e-9) && Near(p.y, 0.0, 1e-9), "path: looping, 23 m is 8 m along the second lap");
  const std::vector<os::Pt3> shortPath = {{0, 0, 0}, {0.5, 0, 0}};
  p = os::AssetPositionOnPath(shortPath, 1.0, 0.75, true);
  Chk(Near(p.x, 0.25, 1e-12), "path: looping on a path shorter than 1 m, 0.75 m of travel on 0.5 m is 0.25 m past the start");
  p = os::AssetPositionOnPath(shortPath, 1.0, 0.75, false);
  Chk(Near(p.x, 0.5, 1e-12), "path: without looping the same travel stops at the end");
  p = os::AssetPositionOnPath({{2, 2, 2}, {2, 2, 2}}, 1.0, 3.0, true);
  Chk(p.x == 2.0 && p.y == 2.0 && p.z == 2.0, "path: a path of zero length loops in place without dividing by zero");
  for (double speed : {0.0, -1.0, std::nan("")}) {
    p = os::AssetPositionOnPath(ell, speed, 4.0, false);
    Chk(p.x == 0.0 && p.y == 0.0, "path: a speed that is not positive gives the start");
  }
  p = os::AssetPositionOnPath(ell, INFINITY, 1.0, false);
  Chk(p.x == 0.0 && p.y == 0.0, "path: an infinite speed counts as an unknown number and gives the start");
  p = os::AssetPositionOnPath(ell, 2.0, INFINITY, true);
  Chk(p.x == 0.0 && p.y == 0.0, "path: an infinite time gives the start too");
  p = os::AssetPositionOnPath(ell, 2.0, -3.0, false);
  Chk(p.x == 0.0 && p.y == 0.0, "path: a time before 0 gives the start");
  p = os::AssetPositionOnPath(ell, 2.0, std::nan(""), false);
  Chk(p.x == 0.0 && p.y == 0.0, "path: an unknown time gives the start");
  Chk(os::PointAlongPath({}, 5.0).x == 0.0 && os::PointAlongPath({{4, 5, 6}}, 5.0).y == 5.0, "path: an empty path gives the origin, a single point itself");
  const std::vector<os::Pt3> dup = {{0, 0, 0}, {0, 0, 0}, {4, 0, 0}, {4, 0, 0}, {4, 3, 0}};
  p = os::PointAlongPath(dup, 5.0);
  Chk(Near(p.x, 4.0, 1e-12) && Near(p.y, 1.0, 1e-12), "path: zero-length segments are skipped");
  // equal distance per equal time over a polyline, summed as chords
  const double speed = 2.0, dt = 0.25;  // 0.5 m a step: the corner at 10 m falls on a step end, so chords equal arcs
  os::Pt3 prev = os::AssetPositionOnPath(ell, speed, 0.0, false);
  double travelled = 0.0;
  bool each = true;
  for (int i = 1; i <= 200; ++i) {
    const os::Pt3 q = os::AssetPositionOnPath(ell, speed, i * dt, false);
    const double step = os::Norm(q - prev);
    if (i * dt * speed <= 15.0 && !Near(step, speed * dt, 1e-9)) each = false;
    travelled += step;
    prev = q;
  }
  Chk(each, "path: every step of 0.25 s at 2 m/s covers 0.5 m while the asset is on the path");
  Chk(Near(travelled, 15.0, 1e-9), "path: the whole run covers the path length once the asset stops at the end");
  Chk(!Near(os::AssetPositionOnPath(ell, 2.0, 6.5, false).x, 6.5 * 2.0, 0.5), "path: negative control, the position is not the straight-line distance along x");
}
