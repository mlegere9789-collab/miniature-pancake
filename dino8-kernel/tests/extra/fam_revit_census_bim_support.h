// Shared checks of the revit-census-bim family (lane census3): one function per kind of table, each looping over the cases of one Register row's
// clause. Expected values are in data/fam_revit_census_bim_data.h (Python oracle in tools/xo/family_harness/gen_census3.py); nothing here computes an
// expectation from the code under test. A case with an empty `want` expects the function to refuse (return false or report not ok).
#pragma once

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "dino8/kernel/sq15_bim_calc.h"
#include "dino8/kernel/sq28_bim_modify.h"
#include "dino8/kernel/struct_calc.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_revit_census_bim {

namespace bm = dino8::kernel::bim_modify2d;

struct Case {
  const char* label;
  std::vector<double> in;
  std::vector<double> want;  // empty: the call must be refused
  double tol;
};

struct LoadOp {
  int kind;  // 0 AddGroup(s = name, type, relation), 1 AddCase(s = group, name, action, load, duration), 2 AddCombination(s = name, case names; f = factors)
  std::vector<std::string> s;
  std::vector<double> f;
  bool want;
};

struct LoadScenario {
  const char* label;
  std::vector<LoadOp> ops;
  std::vector<int> counts;      // groups, cases over all groups, combinations at the end
  std::vector<double> factors;  // every factor of every combination, in order
};

inline std::string Key(const char* clause, const char* what) { return std::string(clause) + " " + what; }

// A refused request (a case with an empty `want`) must leave the caller's result list empty. The lists of the checkers below start with one
// sentinel item, so a refusal that forgets to clear the list, or clears it only after the refusal checks, is seen.
inline void CheckEmptyOnRefusal(const char* row, const char* clause, const Case& c, std::size_t items) {
  if (c.want.empty()) d8test::Check(items == 0, famh::Where(row, c.label, Key(clause, "leaves the result list empty").c_str()).c_str());
}

// Compares a computed vector with a case's expectation (element by element), or checks the refusal.
inline void CompareVector(const char* row, const char* clause, const Case& c, bool ok, const std::vector<double>& got) {
  if (c.want.empty()) {
    d8test::Check(!ok, famh::Where(row, c.label, Key(clause, "is refused").c_str()).c_str());
    return;
  }
  d8test::Check(ok, famh::Where(row, c.label, Key(clause, "is accepted").c_str()).c_str());
  d8test::Check(got.size() == c.want.size(), famh::Where(row, c.label, Key(clause, "has the expected number of values").c_str()).c_str());
  if (got.size() != c.want.size()) return;
  for (std::size_t i = 0; i < got.size(); ++i) {
    famh::CheckNumber(row, c.label, Key(clause, "value ") + std::to_string(i), got[i], c.want[i], c.tol);
  }
}

inline bm::Pt P(const std::vector<double>& v, std::size_t i) { return bm::Pt{v[i], v[i + 1]}; }

inline void Flat(const std::vector<bm::Pt>& pts, std::vector<double>& out) {
  for (const bm::Pt& p : pts) {
    out.push_back(p.x);
    out.push_back(p.y);
  }
}

// in = {px, py, ax, ay, bx, by}
inline void CheckMirror(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    bm::Pt out;
    const bool ok = bm::MirrorAcrossLine(P(c.in, 0), P(c.in, 2), P(c.in, 4), out);
    CompareVector(row, clause, c, ok, {out.x, out.y});
  }
}

// in = {px, py, cx, cy, deg}
inline void CheckRotate(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    bm::Pt out;
    const bool ok = bm::RotateAbout(P(c.in, 0), P(c.in, 2), c.in[4], out);
    CompareVector(row, clause, c, ok, {out.x, out.y});
  }
}

// in = {cx, cy, deg, copy, x0, y0, x1, y1, ...}
inline void CheckRotateSet(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<bm::Pt> pts;
    for (std::size_t i = 4; i + 1 < c.in.size(); i += 2) pts.push_back(P(c.in, i));
    std::vector<bm::Pt> out{bm::Pt{9.0, 9.0}};  // a refusal must empty it
    const bool ok = bm::RotateSet(pts, P(c.in, 0), c.in[2], c.in[3] != 0.0, out);
    std::vector<double> flat;
    Flat(out, flat);
    CompareVector(row, clause, c, ok, flat);
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// in = {fromx, fromy, tox, toy, count, anchor (0 second item, 1 last item)}
inline void CheckLinearArray(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<bm::Pt> out{bm::Pt{9.0, 9.0}};  // a refusal must empty it
    const bool ok = bm::LinearArray(P(c.in, 0), P(c.in, 2), static_cast<int>(c.in[4]), c.in[5] != 0.0 ? bm::ArrayAnchor::LastItem : bm::ArrayAnchor::SecondItem, out);
    std::vector<double> flat;
    Flat(out, flat);
    CompareVector(row, clause, c, ok, flat);
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// same input, want = {number of items}
inline void CheckLinearCount(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<bm::Pt> out{bm::Pt{9.0, 9.0}};  // a refusal must empty it
    const bool ok = bm::LinearArray(P(c.in, 0), P(c.in, 2), static_cast<int>(c.in[4]), c.in[5] != 0.0 ? bm::ArrayAnchor::LastItem : bm::ArrayAnchor::SecondItem, out);
    CompareVector(row, clause, c, ok, {static_cast<double>(out.size())});
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// in = {px, py, cx, cy, count, total_deg}
inline void CheckRadialArray(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<bm::Pt> out{bm::Pt{9.0, 9.0}};  // a refusal must empty it
    const bool ok = bm::RadialArray(P(c.in, 0), P(c.in, 2), static_cast<int>(c.in[4]), c.in[5], out);
    std::vector<double> flat;
    Flat(out, flat);
    CompareVector(row, clause, c, ok, flat);
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// same input, want = {number of items}
inline void CheckRadialCount(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<bm::Pt> out{bm::Pt{9.0, 9.0}};  // a refusal must empty it
    const bool ok = bm::RadialArray(P(c.in, 0), P(c.in, 2), static_cast<int>(c.in[4]), c.in[5], out);
    CompareVector(row, clause, c, ok, {static_cast<double>(out.size())});
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// in = {ox, oy, factor, x0, y0, x1, y1, ...}
inline void CheckScale(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<bm::Pt> pts;
    for (std::size_t i = 3; i + 1 < c.in.size(); i += 2) pts.push_back(P(c.in, i));
    std::vector<bm::Pt> out{bm::Pt{9.0, 9.0}};  // a refusal must empty it
    const bool ok = bm::ScalePoints(pts, P(c.in, 0), c.in[2], out);
    std::vector<double> flat;
    Flat(out, flat);
    CompareVector(row, clause, c, ok, flat);
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// in = {ax, ay, bx, by, dist, side, copy}; want = the segments (4 numbers each)
inline void CheckOffset(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<bm::Seg> out{bm::Seg{bm::Pt{9.0, 9.0}, bm::Pt{9.0, 9.0}}};  // a refusal must empty it
    const bool ok = bm::OffsetSegments(P(c.in, 0), P(c.in, 2), c.in[4], static_cast<int>(c.in[5]), c.in[6] != 0.0, out);
    std::vector<double> flat;
    for (const bm::Seg& s : out) {
      flat.push_back(s.a.x);
      flat.push_back(s.a.y);
      flat.push_back(s.b.x);
      flat.push_back(s.b.y);
    }
    CompareVector(row, clause, c, ok, flat);
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// in = {cx, cy, sx, sy, ex, ey}; want = {radius, start_deg, end_deg, sweep_deg, length, end x, end y}
inline void CheckArcCentre(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    bm::ArcFromCentre a;
    const bool ok = bm::ArcFromCentreAndEnds(P(c.in, 0), P(c.in, 2), P(c.in, 4), a);
    CompareVector(row, clause, c, ok, {a.radius, a.start_deg, a.end_deg, a.sweep_deg, a.length, a.end_point.x, a.end_point.y});
  }
}

// in = {sx, sy, ex, ey, r, bulge}; want = {centre x, centre y, sweep_deg, length, middle x, middle y}
inline void CheckArcChord(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    bm::ArcFromChord a;
    const bool ok = bm::ArcFromEndsAndRadius(P(c.in, 0), P(c.in, 2), c.in[4], static_cast<int>(c.in[5]), a);
    CompareVector(row, clause, c, ok, {a.centre.x, a.centre.y, a.sweep_deg, a.length, a.middle.x, a.middle.y});
  }
}

// in = {cx, cy, r, n, rot_deg}; want = the corners
inline void CheckPolygon(const char* row, const char* clause, const std::vector<Case>& cases, bool around) {
  for (const Case& c : cases) {
    std::vector<bm::Pt> out{bm::Pt{9.0, 9.0}};  // a refusal must empty it
    const bool ok = around ? bm::PolygonCircumscribed(P(c.in, 0), c.in[2], static_cast<int>(c.in[3]), c.in[4], out)
                           : bm::PolygonInscribed(P(c.in, 0), c.in[2], static_cast<int>(c.in[3]), c.in[4], out);
    std::vector<double> flat;
    Flat(out, flat);
    CompareVector(row, clause, c, ok, flat);
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// same input, want = {number of corners, x and y of the first corner, x and y of the last corner}
inline void CheckPolygonCount(const char* row, const char* clause, const std::vector<Case>& cases, bool around) {
  for (const Case& c : cases) {
    std::vector<bm::Pt> out{bm::Pt{9.0, 9.0}};  // a refusal must empty it
    const bool ok = around ? bm::PolygonCircumscribed(P(c.in, 0), c.in[2], static_cast<int>(c.in[3]), c.in[4], out)
                           : bm::PolygonInscribed(P(c.in, 0), c.in[2], static_cast<int>(c.in[3]), c.in[4], out);
    std::vector<double> got;
    if (!out.empty()) got = {static_cast<double>(out.size()), out.front().x, out.front().y, out.back().x, out.back().y};
    CompareVector(row, clause, c, ok, got);
    CheckEmptyOnRefusal(row, clause, c, out.size());
  }
}

// in = {a0x, a0y, a1x, a1y, b0x, b0y, b1x, b1y}; want = {x, y, ta, tb}
inline void CheckCorner(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    bm::Corner k;
    const bool ok = bm::CornerOfSegments(P(c.in, 0), P(c.in, 2), P(c.in, 4), P(c.in, 6), k);
    CompareVector(row, clause, c, ok, {k.point.x, k.point.y, k.ta, k.tb});
  }
}

// in = {value, increment}; want = {snapped}
inline void CheckSnap(const char* row, const char* clause, const std::vector<Case>& cases, bool angle) {
  for (const Case& c : cases) {
    double out = 0.0;
    const bool ok = angle ? bm::SnapAngle(c.in[0], c.in[1], out) : bm::SnapLength(c.in[0], c.in[1], out);
    CompareVector(row, clause, c, ok, {out});
  }
}

// in = {length, height, rule (0 none, 1 fixed distance, 2 fixed number, 3 maximum spacing, 4 minimum spacing), value, justify (0 beginning, 1 centre, 2 end), offset, angle}
// want = {number of lines, bases..., tops..., panel widths...}
inline dino8::kernel::sq15::GridResult RunGrid(const Case& c) {
  namespace s15 = dino8::kernel::sq15;
  if (c.in[2] == 4.0) return bm::CurtainGridMinSpacing(c.in[0], c.in[1], c.in[3], c.in[6]);
  s15::GridSpec spec;
  spec.rule = c.in[2] == 1.0 ? s15::GridRule::FixedDistance : c.in[2] == 2.0 ? s15::GridRule::FixedNumber : c.in[2] == 3.0 ? s15::GridRule::MaxSpacing : s15::GridRule::None;
  spec.value = c.in[3];
  spec.justify = c.in[4] == 1.0 ? s15::GridJustify::Center : c.in[4] == 2.0 ? s15::GridJustify::End : s15::GridJustify::Beginning;
  spec.offset = c.in[5];
  spec.angle_deg = c.in[6];
  return s15::CurtainGridLines(c.in[0], c.in[1], spec);
}

inline void CheckGrid(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const dino8::kernel::sq15::GridResult g = RunGrid(c);
    std::vector<double> got;
    if (g.ok) {
      got.push_back(static_cast<double>(g.lines.size()));
      for (const auto& l : g.lines) got.push_back(l.base);
      for (const auto& l : g.lines) got.push_back(l.top);
      for (double w : g.panels) got.push_back(w);
    }
    CompareVector(row, clause, c, g.ok, got);
    if (!g.ok) d8test::Check(!g.error.empty(), famh::Where(row, c.label, Key(clause, "carries an error message").c_str()).c_str());
  }
}

// same input, want = {number of lines, number of panels}
inline void CheckGridCount(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const dino8::kernel::sq15::GridResult g = RunGrid(c);
    std::vector<double> got;
    if (g.ok) got = {static_cast<double>(g.lines.size()), static_cast<double>(g.panels.size())};
    CompareVector(row, clause, c, g.ok, got);
    if (!g.ok) d8test::Check(!g.error.empty(), famh::Where(row, c.label, Key(clause, "carries an error message").c_str()).c_str());
  }
}

// in = {rule (0 maximum spacing, 1 minimum clear spacing), array length, spacing, minimum clear gap, bar diameter}; want = {count, spacing, span}
inline void CheckBars(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    dino8::kernel::BarLayoutInput in;
    in.rule = c.in[0] == 0.0 ? dino8::kernel::BarLayoutRule::MaximumSpacing : dino8::kernel::BarLayoutRule::MinimumClearSpacing;
    in.array_length = c.in[1];
    in.spacing = c.in[2];
    in.min_clear = c.in[3];
    in.bar_diameter = c.in[4];
    const dino8::kernel::BarLayout b = dino8::kernel::ComputeBarLayout(in);
    std::vector<double> got;
    if (b.ok) got = {static_cast<double>(b.count), b.spacing, b.span};
    CompareVector(row, clause, c, b.ok, got);
  }
}

inline void CheckLoads(const char* row, const char* clause, const std::vector<LoadScenario>& cases) {
  namespace b8 = dino8::kernel::bim8;
  for (const LoadScenario& sc : cases) {
    b8::LoadManager m;
    int n = 0;
    for (const LoadOp& op : sc.ops) {
      bool got = false;
      if (op.kind == 0) {
        got = m.AddGroup(op.s[0], op.s[1], op.s[2]);
      } else if (op.kind == 1) {
        got = m.AddCase(op.s[0], b8::LoadCase{op.s[1], op.s[2], op.s[3], op.s[4]});
      } else {
        b8::LoadCombination comb;
        comb.name = op.s[0];
        for (std::size_t i = 0; i < op.f.size(); ++i) comb.factors.push_back(b8::LoadFactor{op.s[1 + i], op.f[i]});
        got = m.AddCombination(comb);
      }
      const std::string what = Key(clause, "operation ") + std::to_string(n++) + (op.want ? " is accepted" : " is refused");
      d8test::Check(got == op.want, famh::Where(row, sc.label, what.c_str()).c_str());
    }
    int cases_total = 0;
    for (const auto& g : m.Groups()) cases_total += static_cast<int>(g.cases.size());
    std::vector<double> factors;
    for (const auto& cb : m.Combinations())
      for (const auto& f : cb.factors) factors.push_back(f.factor);
    d8test::Check(static_cast<int>(m.Groups().size()) == sc.counts[0], famh::Where(row, sc.label, Key(clause, "group count").c_str()).c_str());
    d8test::Check(cases_total == sc.counts[1], famh::Where(row, sc.label, Key(clause, "case count").c_str()).c_str());
    d8test::Check(static_cast<int>(m.Combinations().size()) == sc.counts[2], famh::Where(row, sc.label, Key(clause, "combination count").c_str()).c_str());
    d8test::Check(factors == sc.factors, famh::Where(row, sc.label, Key(clause, "stored factors").c_str()).c_str());
  }
}

}  // namespace fam_revit_census_bim
