// Shared checks of the colornodes family: one runner per Register row (unpacking one table case into a call of the code under test) and one
// comparison of the result with the oracle's. Expected values are in data/fam_colornodes_data.h (Python oracle); nothing here computes an
// expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/colornodes_sq29.h"
#include "fam_colornodes_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace famcn {

namespace cn = dino8::kernel::colornodes;
using Runner = std::vector<double> (*)(const Case&);

inline cn::Image MkImg(double w, double h, const std::vector<double>& d) {
  cn::Image i;
  i.w = static_cast<int>(w);
  i.h = static_cast<int>(h);
  i.data = d;
  return i;
}
inline cn::Image In(const Case& c) { return MkImg(c.p[0], c.p[1], c.a); }
inline std::vector<double> Out(const cn::Image& i) {
  std::vector<double> v{static_cast<double>(i.w), static_cast<double>(i.h)};
  v.insert(v.end(), i.data.begin(), i.data.end());
  return v;
}
inline cn::Rgba Px(const std::vector<double>& v, std::size_t at) { return {v[at], v[at + 1], v[at + 2], v[at + 3]}; }
inline void Put(std::vector<double>* out, const cn::Rgba& c) {
  out->push_back(c.r);
  out->push_back(c.g);
  out->push_back(c.b);
  out->push_back(c.a);
}
inline cn::Curve CurveAt(const std::vector<double>& b, std::size_t* at, double count) {
  cn::Curve c;
  for (int i = 0; i < static_cast<int>(count); ++i) {
    c.x.push_back(b[*at]);
    c.y.push_back(b[*at + 1]);
    *at += 2;
  }
  return c;
}
inline std::vector<double> PerPixel(const Case& c, cn::Rgba (*f)(cn::ColorModel, const cn::Rgba&)) {
  std::vector<double> out;
  for (std::size_t i = 0; i + 3 < c.a.size(); i += 4) Put(&out, f(static_cast<cn::ColorModel>(static_cast<int>(c.p[0])), Px(c.a, i)));
  return out;
}

inline std::vector<double> RunCmp0001(const Case& c) { return Out(cn::AlphaOver(MkImg(c.p[0], c.p[1], c.a), MkImg(c.p[2], c.p[3], c.b), c.p[4])); }
inline std::vector<double> RunCmp0004(const Case& c) { return Out(cn::BlankImage(static_cast<int>(c.p[0]), static_cast<int>(c.p[1]), {c.p[2], c.p[3], c.p[4], c.p[5]})); }
inline std::vector<double> RunCmp0005(const Case& c) { return Out(cn::Blur(In(c), static_cast<int>(c.p[2]), static_cast<int>(c.p[3]), c.p[4] != 0)); }
inline std::vector<double> RunCmp0008(const Case& c) {
  return cn::BoxMask(static_cast<int>(c.p[0]), static_cast<int>(c.p[1]), c.p[2], c.p[3], c.p[4], c.p[5], c.p[6], c.p[7], c.a, static_cast<cn::MaskOp>(static_cast<int>(c.p[8])));
}
inline std::vector<double> RunCmp0035(const Case& c) {
  return cn::EllipseMask(static_cast<int>(c.p[0]), static_cast<int>(c.p[1]), c.p[2], c.p[3], c.p[4], c.p[5], c.p[6], c.p[7], c.a, static_cast<cn::MaskOp>(static_cast<int>(c.p[8])));
}
inline std::vector<double> RunCmp0009(const Case& c) { return Out(cn::BrightnessContrast(In(c), c.p[2], c.p[3])); }
inline std::vector<double> RunCmp0012(const Case& c) {
  const cn::Rgba s0{c.p[4], c.p[5], c.p[6], 0}, s1{c.p[7], c.p[8], c.p[9], 0}, s2{c.p[10], c.p[11], c.p[12], 0};
  return Out(c.p[2] == 0 ? cn::ColorBalanceLgg(In(c), s0, s1, s2, c.p[3]) : cn::ColorBalanceCdl(In(c), s0, s1, s2, c.p[3]));
}
inline std::vector<double> RunCmp0016(const Case& c) { return PerPixel(c, cn::CombineColor); }
inline std::vector<double> RunCmp0075(const Case& c) { return PerPixel(c, cn::SeparateColor); }
inline std::vector<double> RunCmp0021(const Case& c) { return Out(cn::Crop(In(c), static_cast<int>(c.p[2]), static_cast<int>(c.p[3]), static_cast<int>(c.p[4]), static_cast<int>(c.p[5]))); }
inline std::vector<double> RunCurvesRgb(const Case& c) {
  std::size_t at = 0;
  const cn::Curve all = CurveAt(c.b, &at, c.p[3]), r = CurveAt(c.b, &at, c.p[4]), g = CurveAt(c.b, &at, c.p[5]), b = CurveAt(c.b, &at, c.p[6]);
  return Out(cn::CurvesRgb(In(c), all, r, g, b, c.p[2]));
}
inline std::vector<double> RunCmp0024(const Case& c) { return RunCurvesRgb(c); }
inline std::vector<double> RunShd0064(const Case& c) { return RunCurvesRgb(c); }
inline std::vector<double> RunShd0030(const Case& c) {
  std::size_t at = 0;
  const cn::Curve curve = CurveAt(c.b, &at, c.p[0]);
  std::vector<double> out;
  for (double q : c.a) out.push_back(cn::CurveEval(curve, q));
  return out;
}
inline std::vector<double> RunCmp0031(const Case& c) { return Out(cn::DilateErode(In(c), c.p[2] != 0, static_cast<int>(c.p[3]))); }
inline std::vector<double> RunCmp0037(const Case& c) { return Out(cn::Filter(In(c), static_cast<cn::FilterKind>(static_cast<int>(c.p[2])), c.p[3])); }
inline std::vector<double> RunCmp0038(const Case& c) { return Out(cn::Flip(In(c), c.p[2] != 0, c.p[3] != 0)); }
inline std::vector<double> RunCmp0039(const Case& c) { return Out(cn::Gamma(In(c), c.p[2])); }
inline std::vector<double> RunCmp0043(const Case& c) { return Out(cn::HueSaturationValue(In(c), c.p[2], c.p[3], c.p[4], c.p[5])); }
inline std::vector<double> RunCmp0049(const Case& c) { return Out(cn::InvertColor(In(c), c.p[2] != 0, c.p[3] != 0, c.p[4])); }
inline std::vector<double> RunCmp0062(const Case& c) { return cn::NormalizeValues(c.a); }
inline std::vector<double> RunCmp0066(const Case& c) { return Out(cn::Posterize(In(c), static_cast<int>(c.p[2]))); }
inline std::vector<double> RunCmp0067(const Case& c) { return Out(cn::AlphaConvert(In(c), c.p[2] != 0)); }
inline std::vector<double> RunCmp0069(const Case& c) { return Out(cn::RgbToBw(In(c))); }
inline std::vector<double> RunCmp0077(const Case& c) { return Out(cn::SetAlpha(In(c), c.b, c.p[2] != 0)); }
inline std::vector<double> RunCmp0084(const Case& c) { return Out(cn::TonemapReinhard(In(c), c.p[2], c.p[3])); }
inline std::vector<double> RunCmp0087(const Case& c) { return Out(cn::Translate(In(c), static_cast<int>(c.p[2]), static_cast<int>(c.p[3]), c.p[4] != 0, c.p[5] != 0)); }
inline std::vector<double> RunShd0050(const Case& c) {
  std::vector<double> out;
  Put(&out, cn::MixLegacy(static_cast<cn::BlendMode>(static_cast<int>(c.p[0])), c.p[1], Px(c.a, 0), Px(c.b, 0), c.p[2] != 0));
  return out;
}
inline std::vector<double> RunShd0073(const Case& c) {
  std::vector<double> out;
  for (double v : c.a) out.push_back(cn::SqueezeValue(v, c.p[0], c.p[1]));
  return out;
}
inline std::vector<double> RunShd0054(const Case& c) {
  const cn::Vec3 r = cn::NormalMap({c.a[0], c.a[1], c.a[2], 0}, {c.b[0], c.b[1], c.b[2]}, {c.b[3], c.b[4], c.b[5]}, c.p[0], c.p[1]);
  return {r.x, r.y, r.z};
}
inline std::vector<double> RunShd0077(const Case& c) {
  std::vector<double> out;
  Put(&out, cn::CheckerColor({c.a[0], c.a[1], c.a[2]}, c.p[0], Px(c.b, 0), Px(c.b, 4)));
  return out;
}

// Runs every case of one group: a value case must reproduce the oracle's numbers within its tolerance (size and every number compared), a
// refusal case must throw std::invalid_argument and nothing else.
inline void CheckGroup(const char* row, const std::vector<Case>& cases, Runner run, int group) {
  int seen = 0;
  for (const Case& c : cases) {
    if (c.group != group) continue;
    ++seen;
    if (c.refuse) {
      bool refused = false, other = false;
      try {
        run(c);
      } catch (const std::invalid_argument&) {
        refused = true;
      } catch (...) {
        other = true;
      }
      const std::string name = famh::Where(row, c.label, other ? "refused with an exception of another kind" : "invalid input refused");
      d8test::Check(refused && !other, name.c_str());
      continue;
    }
    std::vector<double> got;
    std::string error;
    try {
      got = run(c);
    } catch (const std::exception& e) {
      error = std::string(": threw ") + e.what();
    }
    std::string bad = error;
    if (error.empty() && got.size() != c.want.size()) bad = ": result has " + std::to_string(got.size()) + " numbers, want " + std::to_string(c.want.size());
    for (std::size_t i = 0; error.empty() && bad.empty() && i < got.size(); ++i) {
      if (!(std::fabs(got[i] - c.want[i]) <= c.tol)) {
        char buf[200];
        std::snprintf(buf, sizeof buf, ": number %zu is %.17g, want %.17g, tolerance %g", i, got[i], c.want[i], c.tol);
        bad = buf;
      }
    }
    const std::string name = famh::Where(row, c.label, "matches the oracle") + bad;
    d8test::Check(bad.empty(), name.c_str());
  }
  const std::string name = std::string(row) + " group " + std::to_string(group) + " has cases";
  d8test::Check(seen > 0, name.c_str());
}

}  // namespace famcn
