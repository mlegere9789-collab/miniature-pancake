// Shared checks of the censussixteen family (lane census16: stairs, railings, roofs, curtain grids, layered ceilings and low-ceiling zones): one function per kind of table,
// each looping over the cases of one Register row's clause. Expected values are in data/fam_censussixteen_data.h (Python oracles in tools/xo/family_harness/gen_censussixteen.py);
// nothing here computes an expectation from the code under test. A case with an empty `want` expects the call to be refused (or to give nothing).
#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/arch_calc.h"
#include "dino8/kernel/bim3_calc.h"
#include "dino8/kernel/sq15_bim_calc.h"
#include "dino8/kernel/sq28_bim_modify.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censussixteen {

namespace k = dino8::kernel;
namespace b3 = dino8::kernel::bim3;
namespace s15 = dino8::kernel::sq15;

struct Case {
  const char* label;
  std::vector<double> in;
  std::vector<double> want;  // empty: the call is refused / gives nothing
  double tol;
  std::vector<double> tols;  // optional: one tolerance per expected value (when empty every value uses tol)
};

inline std::string Key(const char* clause, const std::string& what) { return std::string(clause) + " " + what; }

inline void Compare(const char* row, const char* clause, const Case& c, const std::vector<double>& got) {
  if (c.want.empty()) {
    d8test::Check(got.empty(), famh::Where(row, c.label, Key(clause, "is refused or gives nothing").c_str()).c_str());
    return;
  }
  d8test::Check(got.size() == c.want.size(), famh::Where(row, c.label, Key(clause, "has the expected number of values").c_str()).c_str());
  if (got.size() != c.want.size()) return;
  for (std::size_t i = 0; i < got.size(); ++i) famh::CheckNumber(row, c.label, Key(clause, "value " + std::to_string(i)), got[i], c.want[i], c.tols.size() == c.want.size() ? c.tols[i] : c.tol);
}

inline k::StairRules RulesOf(double max_riser, double min_riser, double min_tread, double min_width, double bmin, double bmax) {
  k::StairRules r;
  r.max_riser = max_riser;
  r.min_riser = min_riser;
  r.min_tread = min_tread;
  r.min_width = min_width;
  r.blondel_min = bmin;
  r.blondel_max = bmax;
  return r;
}

// in = riser, tread, width, max riser, min riser, min tread, min width, blondel min, blondel max; out = riser ok, tread ok, width ok, blondel ok, all ok, 2 riser + tread, number of violations reported
inline void RunCheck(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const k::StairCheck s = k::CheckStair(c.in[0], c.in[1], c.in[2], RulesOf(c.in[3], c.in[4], c.in[5], c.in[6], c.in[7], c.in[8]));
    Compare(row, clause, c, {s.riser_ok ? 1.0 : 0.0, s.tread_ok ? 1.0 : 0.0, s.width_ok ? 1.0 : 0.0, s.blondel_ok ? 1.0 : 0.0, s.ok ? 1.0 : 0.0, s.blondel, static_cast<double>(s.violations.size())});
  }
}

// in = field (0 risers, 1 riser, 2 tread, 3 run), rise, min riser, max riser, min tread, blondel min, blondel max, preferred tread, reference risers; out = that field of each option in order
inline void RunOptions(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::vector<k::StairOption> opts = k::ProposeStairOptions(c.in[1], RulesOf(c.in[3], c.in[2], c.in[4], 1.0, c.in[5], c.in[6]), c.in[7], static_cast<int>(c.in[8]));
    std::vector<double> got;
    for (const k::StairOption& o : opts) {
      const int f = static_cast<int>(c.in[0]);
      got.push_back(f == 0 ? static_cast<double>(o.risers) : f == 1 ? o.riser : f == 2 ? o.tread : o.run);
    }
    Compare(row, clause, c, got);
  }
}

// in = risers; out = the tread count of a straight run
inline void RunTreads(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {static_cast<double>(b3::StraightRunTreads(static_cast<int>(c.in[0])))});
}

// in = sweep degrees, treads, inner radius, outer radius, walking radius; out = angle (rad), area, depth at inner, walking and outer radius
inline void RunSector(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const b3::SectorTread t = b3::SectorTreadGeometry(c.in[0], static_cast<int>(c.in[1]), c.in[2], c.in[3], c.in[4]);
    Compare(row, clause, c, {t.angle_rad, t.area, t.depth_inner, t.depth_walk, t.depth_outer});
  }
}

inline void RunPosts(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, b3::PostStations(c.in[0], c.in[1]));
}

// in = bay, baluster width, largest gap; out = count, gap
inline void RunBaluster(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const int n = b3::BalustersPerBay(c.in[0], c.in[1], c.in[2]);
    Compare(row, clause, c, {static_cast<double>(n), b3::BalusterGap(c.in[0], c.in[1], n)});
  }
}

// in = largest post spacing, baluster width, largest gap, then x, y of each path point; out = length, bays, post count, posts, baluster centres
inline void RunPlan(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<b3::P2> path;
    for (std::size_t i = 3; i + 1 < c.in.size(); i += 2) path.push_back(b3::P2{c.in[i], c.in[i + 1]});
    const b3::RailingPlan p = b3::PlanRailing(path, c.in[0], c.in[1], c.in[2]);
    std::vector<double> got = {p.length, static_cast<double>(p.bays), static_cast<double>(p.posts.size())};
    got.insert(got.end(), p.posts.begin(), p.posts.end());
    got.insert(got.end(), p.balusters.begin(), p.balusters.end());
    Compare(row, clause, c, got);
  }
}

inline std::vector<b3::StairFlight> FlightsOf(const std::vector<double>& in, std::size_t from) {
  std::vector<b3::StairFlight> f;
  for (std::size_t i = from; i + 2 < in.size(); i += 3) f.push_back(b3::StairFlight{static_cast<int>(in[i]), in[i + 1], in[i + 2]});
  return f;
}

// in = landing length, start elevation, then (risers, riser, tread) per flight; out = x, z of each profile point
inline void RunProfile(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<double> got;
    // a start elevation of zero is passed by leaving the argument out, which tests the default
    const std::vector<b3::P2> prof = c.in[1] == 0.0 ? b3::StairNosingProfile(FlightsOf(c.in, 2), c.in[0]) : b3::StairNosingProfile(FlightsOf(c.in, 2), c.in[0], c.in[1]);
    for (const b3::P2& p : prof) {
      got.push_back(p.x);
      got.push_back(p.y);
    }
    Compare(row, clause, c, got);
  }
}

// in = landing length, start elevation, railing height, follows host (0/1), station, then (risers, riser, tread) per flight; out = top rail elevation
inline void RunToprail(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::vector<b3::P2> prof = c.in[0] == -99.0 ? std::vector<b3::P2>() : b3::StairNosingProfile(FlightsOf(c.in, 5), c.in[0], c.in[1]);
    Compare(row, clause, c, {b3::TopRailElevation(prof, c.in[4], c.in[2], c.in[3] != 0.0)});
  }
}

// in = width, length, overhang, slope, four edge flags; out = facets, kind (1 hip, 2 half hip, 3 gable along x, 4 gable along y), ridge height, ridge length, eave drop, surface, volume
inline void RunRoof(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    b3::RoofRect r;
    r.width = c.in[0];
    r.length = c.in[1];
    r.overhang = c.in[2];
    r.slope = c.in[3];
    for (int i = 0; i < 4; ++i) r.edge_sloped[i] = c.in[4 + i] != 0.0;
    const b3::RoofResult o = b3::AnalyseRoof(r);
    std::vector<double> got;
    if (o.valid) {
      const double kind = o.kind == "hip" ? 1.0 : o.kind == "half-hip" ? 2.0 : o.kind == "gable-x" ? 3.0 : o.kind == "gable-y" ? 4.0 : -1.0;
      got = {static_cast<double>(o.facets), kind, o.ridge_height, o.ridge_length, o.eave_drop, o.surface_area, o.volume};
    }
    Compare(row, clause, c, got);
  }
}

// in = eave ax, ay, bx, by, eave elevation, pitch kind (0 degrees, 1 percent, 2 rise over run, 3 two elevations), p1, p2, rise on the left (0/1), point x, y;
// out = degrees, percent, elevation at the point, normal x, y, z
inline void RunPlane(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const int kind = static_cast<int>(c.in[5]);
    const k::RoofPitch p = kind == 0   ? k::PitchFromDegrees(c.in[6])
                           : kind == 1 ? k::PitchFromPercent(c.in[6])
                           : kind == 2 ? k::PitchFromRiseRun(c.in[6], c.in[7])
                                       : k::PitchFromElevation(c.in[4], c.in[4] + c.in[6], c.in[7]);
    const k::RoofPlane pl = k::RoofPlaneFromPitch(k::ArchPt2{c.in[0], c.in[1]}, k::ArchPt2{c.in[2], c.in[3]}, c.in[4], p, c.in[8] != 0.0);
    std::vector<double> got;
    if (pl.valid) {
      double nrm[3];
      k::RoofPlaneNormal(pl, nrm);
      got = {p.degrees, p.percent, k::RoofPlaneElevationAt(pl, c.in[9], c.in[10]), nrm[0], nrm[1], nrm[2]};
    }
    if (!pl.valid) {
      d8test::Check(std::isnan(k::RoofPlaneElevationAt(pl, c.in[9], c.in[10])), famh::Where(row, c.label, Key(clause, "an invalid plane has no elevation").c_str()).c_str());
      double nrm[3] = {7.0, 7.0, 7.0};
      k::RoofPlaneNormal(pl, nrm);
      d8test::Check(nrm[0] == 0.0 && nrm[1] == 0.0 && nrm[2] == 0.0, famh::Where(row, c.label, Key(clause, "an invalid plane has a zero normal").c_str()).c_str());
    }
    Compare(row, clause, c, got);
  }
}

// in = h0, gx, gy, limit 1, pct 1, two limits (0/1), limit 2, pct 2, then x, y of each polygon point; out = full area, area below 1, area below 2, counted area
inline void RunLowceil(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<k::ArchPt2> poly;
    for (std::size_t i = 8; i + 1 < c.in.size(); i += 2) poly.push_back(k::ArchPt2{c.in[i], c.in[i + 1]});
    k::LowCeilingRule rule;
    rule.limit1 = c.in[3];
    rule.pct1 = c.in[4];
    rule.two_limits = c.in[5] != 0.0;
    rule.limit2 = c.in[6];
    rule.pct2 = c.in[7];
    const k::LowCeilingResult r = k::ZoneAreaUnderLowCeilings(poly, c.in[0], c.in[1], c.in[2], rule);
    Compare(row, clause, c, {r.full_area, r.area_below1, r.area_below2, r.counted_area});
  }
}

inline std::vector<double> GridValues(const s15::GridResult& g) {
  std::vector<double> got;
  if (!g.ok) return got;
  got.push_back(static_cast<double>(g.lines.size()));
  for (const s15::GridLine& l : g.lines) got.push_back(l.base);
  for (const s15::GridLine& l : g.lines) got.push_back(l.top);
  got.insert(got.end(), g.panels.begin(), g.panels.end());
  return got;
}

// in = length, height, rule (1 distance, 2 number, 3 largest spacing), value, justification (0 beginning, 1 centre, 2 end), offset, angle; out = line count, bases, tops, panels
inline void RunGrid(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    s15::GridSpec spec;
    const int rule = static_cast<int>(c.in[2]);
    spec.rule = rule == 1 ? s15::GridRule::FixedDistance : rule == 2 ? s15::GridRule::FixedNumber : s15::GridRule::MaxSpacing;
    spec.value = c.in[3];
    const int j = static_cast<int>(c.in[4]);
    spec.justify = j == 0 ? s15::GridJustify::Beginning : j == 1 ? s15::GridJustify::Center : s15::GridJustify::End;
    spec.offset = c.in[5];
    spec.angle_deg = c.in[6];
    const s15::GridResult g = s15::CurtainGridLines(c.in[0], c.in[1], spec);
    d8test::Check(g.error.empty() == g.ok, famh::Where(row, c.label, Key(clause, "a refusal carries a message and an acceptance none").c_str()).c_str());
    Compare(row, clause, c, GridValues(g));
  }
}

// the same input as RunGrid; out = the number of interior lines only (for layouts too long to list)
inline void RunGridcount(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    s15::GridSpec spec;
    const int rule = static_cast<int>(c.in[2]);
    spec.rule = rule == 1 ? s15::GridRule::FixedDistance : rule == 2 ? s15::GridRule::FixedNumber : s15::GridRule::MaxSpacing;
    spec.value = c.in[3];
    spec.angle_deg = c.in[6];
    const s15::GridResult g = s15::CurtainGridLines(c.in[0], c.in[1], spec);
    Compare(row, clause, c, g.ok ? std::vector<double>{static_cast<double>(g.lines.size())} : std::vector<double>());
  }
}

// in = length, height, minimum spacing, angle; out as RunGrid
inline void RunMinspace(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const s15::GridResult g = k::bim_modify2d::CurtainGridMinSpacing(c.in[0], c.in[1], c.in[2], c.in[3]);
    d8test::Check(g.error.empty() == g.ok, famh::Where(row, c.label, Key(clause, "a refusal carries a message and an acceptance none").c_str()).c_str());
    Compare(row, clause, c, GridValues(g));
  }
}

// in = base elevation, shift of the top, then (thickness, variable 0/1) per layer bottom to top; out = total, bottom of each layer, top of each layer
inline void RunStack(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::vector<b3::Layer> layers;
    for (std::size_t i = 2; i + 1 < c.in.size(); i += 2) layers.push_back(b3::Layer{"layer", c.in[i], c.in[i + 1] != 0.0});
    const b3::LayerStack s = b3::StackAtPoint(layers, c.in[0], c.in[1]);
    d8test::Check(s.error.empty() == s.valid, famh::Where(row, c.label, Key(clause, "a refusal carries a message and an acceptance none").c_str()).c_str());
    if (!s.valid) d8test::Check(s.bottom.empty() && s.top.empty(), famh::Where(row, c.label, Key(clause, "a refusal carries no elevations").c_str()).c_str());
    std::vector<double> got;
    if (s.valid) {
      got.push_back(s.total);
      got.insert(got.end(), s.bottom.begin(), s.bottom.end());
      got.insert(got.end(), s.top.begin(), s.top.end());
    }
    Compare(row, clause, c, got);
  }
}

}  // namespace fam_censussixteen
