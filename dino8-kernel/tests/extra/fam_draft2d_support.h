// Shared checks of the draft2d family: one runner per Register row (unpacking one table case into a call of the code under test and flattening the result
// into numbers) and one comparison of the result with the oracle's. Expected values are in data/fam_draft2d_data.h (Python oracle); nothing here computes
// an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_draft2d.h"
#include "dino8/kernel/cad2d_sq12_modify.h"
#include "dino8/kernel/cad2d_sq16_dim.h"
#include "dino8/kernel/cad2d_sq19_dim.h"
#include "fam_draft2d_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_draft2d {

namespace dd = dino8::kernel::cad2d::draft2d;
namespace c2 = dino8::kernel::cad2d;
using Runner = std::vector<double> (*)(const Case&);
using Vec = std::vector<double>;

inline int I(double x) { return static_cast<int>(x); }
inline double Wrap(double deg) { return deg > 360.0 - 1e-9 ? deg - 360.0 : deg; }

inline std::vector<dd::Pt> Pts(const Vec& v) {
  std::vector<dd::Pt> out;
  for (std::size_t i = 0; i + 1 < v.size(); i += 2) out.push_back({v[i], v[i + 1]});
  return out;
}
inline std::vector<dd::Vertex> Verts(const Vec& v) {
  std::vector<dd::Vertex> out;
  for (std::size_t i = 0; i + 2 < v.size(); i += 3) out.push_back({v[i], v[i + 1], v[i + 2]});
  return out;
}
inline Vec Flat(const std::vector<dd::Pt>& v) {
  Vec out;
  for (const dd::Pt& p : v) {
    out.push_back(p.x);
    out.push_back(p.y);
  }
  return out;
}
inline Vec FlatV(const std::vector<dd::Vertex>& v) {
  Vec out;
  for (const dd::Vertex& p : v) {
    out.push_back(p.x);
    out.push_back(p.y);
    out.push_back(p.bulge);
  }
  return out;
}
inline Vec FlatArc(const dd::ArcShape& a) {
  return {a.cx, a.cy, a.r, Wrap(a.start_deg), Wrap(a.end_deg), Wrap(a.sweep_deg), a.sx, a.sy, a.ex, a.ey};
}
inline std::string Str(const Vec& v) {
  std::string s;
  for (double c : v) s.push_back(static_cast<char>(static_cast<int>(c)));
  return s;
}
inline Vec Codes(const std::string& s) {
  Vec out;
  for (unsigned char c : s) out.push_back(static_cast<double>(c));
  return out;
}
inline dd::Affine Aff(const Vec& v) { return {v.at(0), v.at(1), v.at(2), v.at(3), v.at(4), v.at(5)}; }
inline Vec FlatAff(const std::vector<dd::Affine>& v) {
  Vec out;
  for (const dd::Affine& m : v) out.insert(out.end(), m.begin(), m.end());
  return out;
}

inline Vec RunG0014(const Case& c) {
  const int mode = I(c.p.at(0));
  if (mode == 0) return Flat(dd::DivideArc(c.a.at(0), c.a.at(1), c.a.at(2), c.a.at(3), c.a.at(4), I(c.p.at(1))));
  if (mode == 1) return Flat(dd::MeasureArc(c.a.at(0), c.a.at(1), c.a.at(2), c.a.at(3), c.a.at(4), c.p.at(1)));
  if (mode == 2) return Flat(dd::DividePolyline(Pts(c.a), c.p.at(2) != 0, I(c.p.at(1))));
  return Flat(dd::MeasurePolyline(Pts(c.a), c.p.at(2) != 0, c.p.at(1)));
}
inline Vec RunG0016(const Case& c) {
  if (I(c.p.at(0)) == 0) return Flat(dd::TangentCirclesToTwoCircles({c.a.at(0), c.a.at(1)}, c.a.at(2), {c.a.at(3), c.a.at(4)}, c.a.at(5), c.p.at(1)));
  return Flat(dd::TangentCirclesToLineAndCircle({c.a.at(0), c.a.at(1)}, {c.a.at(2), c.a.at(3)}, {c.a.at(4), c.a.at(5)}, c.a.at(6), c.p.at(1)));
}
inline Vec RunG0006(const Case& c) {
  const int mode = I(c.p.at(0));
  if (mode == 3) return {dd::NormalizeDegrees(c.p.at(1))};
  const dd::Pt p0{c.a.at(0), c.a.at(1)}, p1{c.a.at(2), c.a.at(3)};
  if (mode == 0) return FlatArc(dd::ArcFromStartCentreAngle(p0, p1, c.p.at(1)));
  if (mode == 1) return FlatArc(dd::ArcFromCentreStartChord(p0, p1, c.p.at(1)));
  return FlatArc(dd::ArcFromStartEndRadius(p0, p1, c.p.at(1)));
}
inline Vec RunG0008(const Case& c) {
  return FlatV(dd::RectangleOutline({c.a.at(0), c.a.at(1)}, {c.a.at(2), c.a.at(3)}, c.p.at(0), static_cast<dd::CornerKind>(I(c.p.at(1))), c.p.at(2), c.p.at(3)));
}
inline Vec RunG0040(const Case& c) { return FlatV(dd::ReversePolyline(Verts(c.a), c.p.at(0) != 0)); }
inline Vec RunG6805(const Case& c) { return FlatV(dd::FilletPolylineCorners(Pts(c.a), c.p.at(0) != 0, c.p.at(1))); }
inline Vec RunG6806(const Case& c) { return Flat(dd::ChamferPolylineCorners(Pts(c.a), c.p.at(0) != 0, c.p.at(1), c.p.at(2))); }
inline Vec RunG7701(const Case& c) {
  const int mode = I(c.p.at(0));
  if (mode == 0) return FlatAff({dd::BlockInsertMatrix({c.a.at(0), c.a.at(1)}, {c.a.at(2), c.a.at(3)}, c.p.at(1), c.p.at(2), c.p.at(3))});
  if (mode == 1) return FlatAff(dd::RectangularArrayOfBlock(Aff(c.a), I(c.p.at(1)), I(c.p.at(2)), c.p.at(3), c.p.at(4), c.p.at(5)));
  return FlatAff(dd::PolarArrayOfBlock(Aff(c.a), {c.b.at(0), c.b.at(1)}, {c.b.at(2), c.b.at(3)}, I(c.p.at(1)), c.p.at(2), c.p.at(3) != 0));
}
inline Vec RunG6403(const Case& c) {
  const int mode = I(c.p.at(0));
  if (mode == 0) return {dd::OffsetCircleRadius(c.a.at(2), c.p.at(1), c.p.at(2) != 0)};
  if (mode == 1) return FlatArc(dd::OffsetArc(c.a.at(0), c.a.at(1), c.a.at(2), c.a.at(3), c.a.at(4), c.p.at(1), c.p.at(2) != 0));
  return FlatArc(dd::OffsetArcThroughPoint(c.a.at(0), c.a.at(1), c.a.at(2), c.a.at(3), c.a.at(4), {c.a.at(5), c.a.at(6)}));
}
inline Vec RunG0025(const Case& c) {
  namespace s12 = dino8::kernel::cad2d::sq12;
  const c2::P2 a0{c.a.at(0), c.a.at(1)}, a1{c.a.at(2), c.a.at(3)}, b0{c.a.at(4), c.a.at(5)}, b1{c.a.at(6), c.a.at(7)};
  const s12::CornerResult r = s12::FilletLines(a0, a1, b0, b1, c.p.at(0), {c.b.at(0), c.b.at(1)}, {c.b.at(2), c.b.at(3)});
  if (!r.ok) return {0.0};
  return {1.0, r.corner.x, r.corner.y, r.a_end.x, r.a_end.y, r.b_end.x, r.b_end.y, r.a_far.x, r.a_far.y, r.b_far.x, r.b_far.y};
}
inline Vec RunG1016(const Case& c) { return Codes(dino8::kernel::cad2d::sq16::DimNumber(c.p.at(0), I(c.p.at(1)), Str(c.a), I(c.p.at(2)))); }
inline Vec RunG1021(const Case& c) { return Codes(dino8::kernel::cad2d::sq19::FeetInchText(c.p.at(0), I(c.p.at(1)), I(c.p.at(2)), I(c.p.at(3)), Str(c.a))); }
inline Vec RunG1022(const Case& c) { return RunG1021(c); }
inline Vec RunG0306(const Case& c) {
  dino8::kernel::cad2d::sq16::DimTextStyle st;
  std::vector<std::string> parts(1);
  for (double ch : c.d) {
    if (ch == 30.0) parts.emplace_back();
    else parts.back().push_back(static_cast<char>(static_cast<int>(ch)));
  }
  parts.resize(4);
  st.prefix = parts[0];
  st.suffix = parts[1];
  st.alt_prefix = parts[2];
  st.alt_suffix = parts[3];
  return Codes(dino8::kernel::cad2d::sq16::ComposeDimensionText(Str(c.a), Str(c.b), Str(c.c), st));
}

// Runs every case of one group: a value case must reproduce the oracle's numbers within its tolerance (size and every number compared), a refusal
// case must throw std::invalid_argument and nothing else.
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
    Vec got;
    std::string error;
    try {
      got = run(c);
    } catch (const std::exception& e) {
      error = std::string(": threw ") + e.what();
    }
    std::string bad = error;
    if (error.empty() && got.size() != c.want.size()) bad = ": result has " + std::to_string(got.size()) + " numbers, want " + std::to_string(c.want.size());
    for (std::size_t i = 0; error.empty() && bad.empty() && i < got.size(); ++i) {
      const bool same = (std::isnan(got[i]) && std::isnan(c.want[i])) || got[i] == c.want[i] || std::fabs(got[i] - c.want[i]) <= c.tol;
      if (!same) {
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

}  // namespace fam_draft2d
