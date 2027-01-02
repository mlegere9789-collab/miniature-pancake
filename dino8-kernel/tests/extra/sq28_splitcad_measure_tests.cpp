// SQ28 splitcad: residual AREA and mass-property rows of the cad-2d split family. Kernel code under test: include/dino8/kernel/cad2d_sq19_edit.h (PolygonMeasure, CircleMeasure, RegionMeasure,
// AreaTotal) and cad2d_sq23_mass.h (RegionMassProperties).
// Oracle: data/sq28_splitcad_data.h from tools/xo/family_harness/gen_splitcad.py: exact rational vertex formulas of a polygon (shoelace area and centroid, the closed sums for the second moments
// and the product) and, for arc sides, Green's theorem integrated with a 4000-interval Simpson rule, itself checked in the generator against the circle, semicircle and triangle closed forms.
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <string>
#include <vector>

#include "data/sq28_splitcad_data.h"
#include "dino8/kernel/cad2d_sq19_edit.h"
#include "dino8/kernel/cad2d_sq23_mass.h"
#include "sq28_splitcad_support.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using c2::P2;

std::vector<P2> Pts(const std::vector<double>& v) {
  std::vector<P2> p;
  for (std::size_t i = 0; i + 1 < v.size(); i += 2) p.push_back({v[i], v[i + 1]});
  return p;
}
bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b)); }
c2::sq23::MassLoop Loop(const std::vector<double>& v) {
  c2::sq23::MassLoop l;
  for (std::size_t i = 0; i + 2 < v.size(); i += 3) l.push_back({{v[i], v[i + 1]}, v[i + 2]});
  return l;
}
}  // namespace

// D8-AUTOCAD-SPLIT-0047 (narrowed): the figures of the AREA command for polygons, circles, regions with islands and the add/subtract running total.
D8_EXTRA_TEST(Sq28SplitcadAreaFiguresOfPolygonsCirclesRegionsAndTotals) {
  using namespace c2::sq19;
  // clause: D8-AUTOCAD-SPLIT-0047 1
  // A polygon given by its corner points (3 or more, either sense) has the area of the shoelace sum, a perimeter that includes the closing side and the centroid of the area; fewer than three points,
  // collinear points and a doubled area below 1e-14 give nothing and leave the result untouched.
  for (const sq28data::AreaCase& c : sq28data::kArea) {
    if (!c.islands.empty()) continue;
    AreaFigure f;
    f.area = -7;
    f.perimeter = -7;
    f.centroid = {-7, -7};
    const bool ok = PolygonMeasure(Pts(c.outer), f);
    const bool same = ok == c.ok && (c.ok ? Rel(f.area, c.area, 1e-12) && Rel(f.perimeter, c.per, 1e-12) && Rel(f.centroid.x, c.cx, 1e-12) && Rel(f.centroid.y, c.cy, 1e-12)
                                         : f.area == -7 && f.perimeter == -7 && f.centroid.x == -7 && f.centroid.y == -7);
    sq28::Report("polygon area", c.label, same, "wrong figure or acceptance");
  }
  // clause: D8-AUTOCAD-SPLIT-0047 2
  // A circle selected as an object has the area pi r^2, the perimeter 2 pi r and its centre as centroid.
  for (const sq28data::CircleCase& c : sq28data::kCircle) {
    const AreaFigure f = CircleMeasure({c.cx, c.cy}, c.r);
    const bool ok = Rel(f.area, c.area, 1e-13) && Rel(f.perimeter, c.per, 1e-13) && f.centroid.x == c.cx && f.centroid.y == c.cy;
    sq28::Report("circle area", ("circle r " + std::to_string(c.r)).c_str(), ok, "wrong figure");
  }
  // clause: D8-AUTOCAD-SPLIT-0047 3
  // A region is its outer loop less its islands: the area is the outer area less the island areas, the perimeter counts every boundary and the centroid is the area-weighted one with the islands
  // negative; an island that leaves no area (as large as the outer loop or larger), an island that is not a polygon, or a bad outer loop gives nothing and leaves the result untouched.
  for (const sq28data::AreaCase& c : sq28data::kArea) {
    std::vector<std::vector<P2>> isl;
    for (const std::vector<double>& i : c.islands) isl.push_back(Pts(i));
    AreaFigure f;
    f.area = -7;
    f.perimeter = -7;
    f.centroid = {-7, -7};
    const bool ok = RegionMeasure(Pts(c.outer), isl, f);
    const bool same = ok == c.ok && (c.ok ? Rel(f.area, c.area, 1e-12) && Rel(f.perimeter, c.per, 1e-12) && Rel(f.centroid.x, c.cx, 1e-12) && Rel(f.centroid.y, c.cy, 1e-12)
                                         : f.area == -7 && f.perimeter == -7 && f.centroid.x == -7 && f.centroid.y == -7);
    sq28::Report("region area", c.label, same, "wrong figure or acceptance");
  }
  // clause: D8-AUTOCAD-SPLIT-0047 4
  // The running total of the command: each figure is added or subtracted in turn, the total can go negative, and starts at 0.
  for (const sq28data::TotalCase& c : sq28data::kTotal) {
    AreaTotal t;
    bool ok = t.Total() == 0.0;
    for (std::size_t i = 0; i < c.adds.size(); ++i) {
      if (c.adds[i]) t.Add(c.values[i]);
      else t.Subtract(c.values[i]);
      ok = ok && std::fabs(t.Total() - c.totals[i]) <= 1e-12;
    }
    sq28::Report("area total", c.label, ok, "wrong total");
  }
}

// D8-AUTOCAD-SPLIT-0048 (narrowed): mass properties of general planar regions.
D8_EXTRA_TEST(Sq28SplitcadMassPropertiesOfGeneralRegionsAndPrincipalMoments) {
  using namespace c2::sq23;
  // clause: D8-AUTOCAD-SPLIT-0048 1
  // Regions other than an upright rectangle (a triangle, an L, a rectangle turned by 30 degrees and moved far away, a concave arrow, either sense of the loop, loops with arc sides of either bulge sign and
  // minor and major arcs, circles, a semicircle, a quarter disc, regions with one or two islands): the area, perimeter (arc lengths included), centroid, second moments and product about the origin and
  // about the centroid, radii of gyration, polar moment and the principal moments, each within the table tolerance of the closed-form value.
  for (const sq28data::MassCase& c : sq28data::kMass) {
    const MassLoop outer = Loop(c.loops.at(0));
    std::vector<MassLoop> isl;
    for (std::size_t i = 1; i < c.loops.size(); ++i) isl.push_back(Loop(c.loops[i]));
    const MassProps m = RegionMassProperties(outer, isl);
    const std::vector<double> got = {m.area, m.perimeter, m.centroid.x, m.centroid.y, m.ix, m.iy, m.ixy, m.rx, m.ry, m.ixc, m.iyc, m.ixyc, m.rxc, m.ryc, m.polar, m.i1, m.i2};
    bool ok = m.ok && got.size() == c.want.size();
    std::string why = m.ok ? "" : "not accepted";
    for (std::size_t i = 0; ok && i < got.size(); ++i)
      if (!Rel(got[i], c.want[i], c.tol)) {
        ok = false;
        why = "figure " + std::to_string(i) + " is " + std::to_string(got[i]) + " instead of " + std::to_string(c.want[i]);
      }
    sq28::Report("mass", c.label, ok, why);
  }
  // clause: D8-AUTOCAD-SPLIT-0048 2
  // The principal moments are those of the centroidal tensor: they sum to the polar moment, multiply to Ixc Iyc - Ixyc^2 and are ordered (i1 >= i2); a rectangle turned by any angle keeps b h^3/12 and h b^3/12.
  const double c30 = std::cos(30 * 3.14159265358979323846 / 180), s30 = std::sin(30 * 3.14159265358979323846 / 180);
  const std::vector<std::pair<double, double>> r = {{0, 0}, {10, 0}, {10, 5}, {0, 5}};
  MassLoop turned;
  for (const auto& p : r) turned.push_back({{c30 * p.first - s30 * p.second, s30 * p.first + c30 * p.second}, 0});
  const MassProps t = RegionMassProperties(turned);
  sq28::Report("mass", "turned rectangle: principal moments 416.667 and 104.167, i1 >= i2, sum = polar, product = Ixc Iyc - Ixyc^2",
               t.ok && Rel(t.i1, 5.0 * 1000 / 12, 1e-9) && Rel(t.i2, 10.0 * 125 / 12, 1e-9) && t.i1 >= t.i2 && Rel(t.i1 + t.i2, t.polar, 1e-12) && Rel(t.i1 * t.i2, t.ixc * t.iyc - t.ixyc * t.ixyc, 1e-9),
               "wrong principal moments");
  // clause: D8-AUTOCAD-SPLIT-0048 3
  // Refusals leave a result that is not ok with no area: no vertices, one vertex, coincident vertices, a straight two-vertex loop, collinear vertices, a NaN or infinite coordinate or bulge, an island
  // that is not a region, an island as large as the outer loop and one larger than it; a repeated vertex whose own side has a bulge changes nothing (a zero-length side is skipped).
  const MassLoop sq = {{{0, 0}, 0}, {{4, 0}, 0}, {{4, 4}, 0}, {{0, 4}, 0}};
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  const std::vector<std::pair<std::string, MassProps>> bad = {
      {"no vertices", RegionMassProperties({})},
      {"one vertex", RegionMassProperties({{{0, 0}, 0}})},
      {"two coincident vertices", RegionMassProperties({{{1, 1}, 0}, {{1, 1}, 0}})},
      {"two vertices joined by straight sides", RegionMassProperties({{{0, 0}, 0}, {{4, 0}, 0}})},
      {"three collinear vertices", RegionMassProperties({{{0, 0}, 0}, {{1, 1}, 0}, {{2, 2}, 0}})},
      {"a NaN x coordinate", RegionMassProperties({{{0, 0}, 0}, {{nan, 0}, 0}, {{0, 1}, 0}})},
      {"an infinite y coordinate", RegionMassProperties({{{0, 0}, 0}, {{4, inf}, 0}, {{0, 1}, 0}})},
      {"a NaN bulge", RegionMassProperties({{{0, 0}, nan}, {{4, 0}, 0}, {{0, 4}, 0}})},
      {"an infinite bulge", RegionMassProperties({{{0, 0}, inf}, {{4, 0}, 0}, {{0, 4}, 0}})},
      {"an island with no area", RegionMassProperties(sq, {{{{1, 1}, 0}, {{2, 2}, 0}, {{3, 3}, 0}}})},
      {"an island of one vertex", RegionMassProperties(sq, {{{{1, 1}, 0}}})},
      {"an island as large as the outer loop", RegionMassProperties(sq, {sq})},
      {"an island larger than the outer loop", RegionMassProperties(sq, {{{{-5, -5}, 0}, {{9, -5}, 0}, {{9, 9}, 0}, {{-5, 9}, 0}}})},
  };
  for (const auto& b : bad) sq28::Report("mass refusal", b.first.c_str(), !b.second.ok && b.second.area == 0.0 && b.second.perimeter == 0.0, "accepted or figures set");
}
