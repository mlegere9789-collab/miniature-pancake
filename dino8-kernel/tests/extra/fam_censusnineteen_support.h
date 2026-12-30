// Shared checks of the censusnineteen family (Blender compositor-node pixel maths): one function per kind of table, each looping over the cases of one Register row's clause.
// Expected values are in data/fam_censusnineteen_data.h (Python oracles in tools/xo/family_harness/gen_censusnineteen.py); nothing here computes an expectation from the code under test.
// A case with an empty `want` expects the call to be refused (std::invalid_argument); every other case expects no exception.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/cmpnodes_censusnineteen.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusnineteen {

namespace k = dino8::kernel::cmpnineteen;

struct Case {
  const char* label;
  std::vector<double> in;
  std::vector<double> want;  // empty: the call is refused
  double tol;
};

inline std::string Key(const char* clause, const std::string& what) { return std::string(clause) + " " + what; }

// Runs `fn`; a refusal gives `refused = true`.
inline std::vector<double> Guard(const std::function<std::vector<double>()>& fn, bool& refused) {
  refused = false;
  try {
    return fn();
  } catch (const std::invalid_argument&) {
    refused = true;
    return {};
  }
}

inline void Compare(const char* row, const char* clause, const Case& c, const std::function<std::vector<double>()>& fn) {
  bool refused = false;
  const std::vector<double> got = Guard(fn, refused);
  if (c.want.empty()) {
    d8test::Check(refused, famh::Where(row, c.label, Key(clause, "is refused").c_str()).c_str());
    return;
  }
  d8test::Check(!refused, famh::Where(row, c.label, Key(clause, "is accepted").c_str()).c_str());
  if (refused) return;
  d8test::Check(got.size() == c.want.size(), famh::Where(row, c.label, Key(clause, "has the expected number of values").c_str()).c_str());
  if (got.size() != c.want.size()) return;
  for (std::size_t i = 0; i < got.size(); ++i) famh::CheckNumber(row, c.label, Key(clause, "value " + std::to_string(i)), got[i], c.want[i], c.tol);
}

inline k::Plane MakePlane(const std::vector<double>& in, std::size_t pos, int w, int h, int c, std::size_t limit = static_cast<std::size_t>(-1)) {
  k::Plane p;
  p.w = w;
  p.h = h;
  p.c = c;
  const std::size_t n = (w > 0 && h > 0 && c > 0) ? static_cast<std::size_t>(w) * h * c : 0;
  // the table carries exactly the values of the plane; a short table leaves a short plane, which the kernel must refuse
  for (std::size_t i = 0; i < n && i < limit && pos + i < in.size(); ++i) p.d.push_back(in[pos + i]);
  return p;
}

inline std::vector<double> WithSize(const k::Plane& p) {
  std::vector<double> o = {static_cast<double>(p.w), static_cast<double>(p.h)};
  o.insert(o.end(), p.d.begin(), p.d.end());
  return o;
}

inline int I(double v) { return static_cast<int>(std::lround(v)); }
inline k::Rgb RgbAt(const std::vector<double>& v, std::size_t i) { return {v[i], v[i + 1], v[i + 2]}; }

#define FAM19_RUN(NAME, ...)                                                                            \
  inline void NAME(const char* row, const char* clause, const std::vector<Case>& cases) {                 \
    for (const Case& c : cases) {                                                                          \
      const std::vector<double>& in = c.in;                                                                \
      Compare(row, clause, c, [&]() -> std::vector<double> { __VA_ARGS__ });                                      \
    }                                                                                                      \
  }

// in = model (0 rgb, 1 hsv, 2 ycbcr), channel, r, g, b, low, high; out = matte
FAM19_RUN(RunChannelKey, return {k::ChannelKey(RgbAt(in, 2), in[0] == 0 ? k::KeyModel::Rgb : in[0] == 1 ? k::KeyModel::Hsv : k::KeyModel::YCbCr709, I(in[1]), in[5], in[6])};)
// in = r, g, b, low, high
FAM19_RUN(RunLumaKey, return {k::LuminanceKey(RgbAt(in, 0), in[3], in[4])};)
// in = r, g, b, key r, key g, key b, tolerance, falloff
FAM19_RUN(RunChromaKey, return {k::ChromaKey(RgbAt(in, 0), RgbAt(in, 3), in[6], in[7])};)
FAM19_RUN(RunDiffKey, return {k::DifferenceKey(RgbAt(in, 0), RgbAt(in, 3), in[6], in[7])};)
// in = r, g, b, key r, key g, key b, hue, saturation, value thresholds
FAM19_RUN(RunColorKey, return {k::ColorKey(RgbAt(in, 0), RgbAt(in, 3), in[6], in[7], in[8])};)
// in = r, g, b, channel, mode, strength; out = r, g, b
FAM19_RUN(RunSpill, const k::Rgb o = k::ColorSpill(RgbAt(in, 0), I(in[3]), I(in[4]), in[5]); return {o.r, o.g, o.b};)
// in = w, h, c, data; out = w, h, data
FAM19_RUN(RunDisplay, return WithSize(k::ConvertToDisplay(MakePlane(in, 3, I(in[0]), I(in[1]), I(in[2]))));)
// in = w, h, c, kernel length, kernel, data
FAM19_RUN(RunConvolve, const std::size_t kl = static_cast<std::size_t>(I(in[3])); const std::vector<double> ker(in.begin() + 4, in.begin() + 4 + kl);
         return WithSize(k::Convolve3x3(MakePlane(in, 4 + kl, I(in[0]), I(in[1]), I(in[2])), ker));)
// in = w, h, c, dx, dy, n, data
FAM19_RUN(RunDirBlur, return WithSize(k::DirectionalBlur(MakePlane(in, 6, I(in[0]), I(in[1]), I(in[2])), I(in[3]), I(in[4]), I(in[5]))););
// in = w, h, c, threshold, data
FAM19_RUN(RunDespeckle, return WithSize(k::Despeckle(MakePlane(in, 4, I(in[0]), I(in[1]), I(in[2])), in[3]));)
// in = r, g, b, fac, n, hue curve (n), saturation curve (n), value curve (n); out = r, g, b
FAM19_RUN(RunHue, const std::size_t n = static_cast<std::size_t>(I(in[4]));
         const std::vector<double> h(in.begin() + 5, in.begin() + 5 + std::min(n, in.size() - 5));
         const std::vector<double> s(in.begin() + 5 + std::min(n, in.size() - 5), in.begin() + 5 + std::min(2 * n, in.size() - 5));
         const std::vector<double> v(in.begin() + 5 + std::min(2 * n, in.size() - 5), in.begin() + 5 + std::min(3 * n, in.size() - 5));
         const k::Rgb o = k::HueCorrect(RgbAt(in, 0), h, s, v, in[3]); return {o.r, o.g, o.b};)
// in = w, h, c, index, ids; out = w, h, mask
FAM19_RUN(RunIdMask, return WithSize(k::IdMask(MakePlane(in, 4, I(in[0]), I(in[1]), I(in[2])), I(in[3])));)
// in = w, h, c, channel, data; out = mean, standard deviation
FAM19_RUN(RunLevels, const k::LevelStats s = k::Levels(MakePlane(in, 4, I(in[0]), I(in[1]), I(in[2])), I(in[3])); return {s.mean, s.stddev};)
// in = v (3), fixed vector (3); out = unit vector (3), dot
FAM19_RUN(RunNormal, const k::NormalResult r = k::NormalNode(in[0], in[1], in[2], in[3], in[4], in[5]); return {r.x, r.y, r.z, r.dot};)
// in = w, h, c, block size, data
FAM19_RUN(RunPixelate, return WithSize(k::Pixelate(MakePlane(in, 4, I(in[0]), I(in[1]), I(in[2])), I(in[3])));)
// in = w, h, c, turns, data
FAM19_RUN(RunRotate, return WithSize(k::RotateQuarter(MakePlane(in, 4, I(in[0]), I(in[1]), I(in[2])), I(in[3])));)
// in = w, h, c, target w, target h, data
FAM19_RUN(RunScale, return WithSize(k::ScaleNearest(MakePlane(in, 5, I(in[0]), I(in[1]), I(in[2])), I(in[3]), I(in[4])));)
// in = w, h, c of the first image, w, h, c of the second, axis, position, length of the first image's data, first image, second image; out = w, h, data
FAM19_RUN(RunSplit, const std::size_t la = static_cast<std::size_t>(I(in[8]));
         return WithSize(k::SplitAt(MakePlane(in, 9, I(in[0]), I(in[1]), I(in[2]), la), MakePlane(in, 9 + la, I(in[3]), I(in[4]), I(in[5])), I(in[6]), in[7]));)
// in = w, h, c of the first image, w, h, c of the second, switch (0 off, 1 on), length of the first image's data, first image, second image; out = w, h, data
FAM19_RUN(RunSwitch, const std::size_t la = static_cast<std::size_t>(I(in[7]));
         return WithSize(k::SwitchImage(MakePlane(in, 8, I(in[0]), I(in[1]), I(in[2]), la), MakePlane(in, 8 + la, I(in[3]), I(in[4]), I(in[5])), in[6] != 0.0));)
// in = w, h, c of colour a, depth a, colour b, depth b (twelve numbers), then the four data runs each of the size its shape gives; out = w, h, colour, depth
FAM19_RUN(RunDepth, std::size_t pos = 12; k::Plane p[4];
         for (int q = 0; q < 4; ++q) {
           const int w = I(in[3 * q]), h = I(in[3 * q + 1]), c = I(in[3 * q + 2]);
           p[q] = MakePlane(in, pos, w, h, c);
           if (w > 0 && h > 0 && c > 0) pos += static_cast<std::size_t>(w) * h * c;
         }
         const k::DepthResult r = k::DepthCombine(p[0], p[1], p[2], p[3]);
         std::vector<double> o = WithSize(r.color); o.insert(o.end(), r.depth.d.begin(), r.depth.d.end()); return o;)
// in = relative x, relative y, width, height; out = pixel x, pixel y
FAM19_RUN(RunRel, const k::PixelPos p = k::RelativeToPixel(in[0], in[1], I(in[2]), I(in[3])); return {p.x, p.y};)

#undef FAM19_RUN

}  // namespace fam_censusnineteen
