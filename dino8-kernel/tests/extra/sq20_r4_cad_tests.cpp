// SQ20 r4 test repair, drafting rows (kernel headers cad2d_*.h). Each expected value is derived in the comment above its check from closed forms (point-to-segment distance, the cubic
// Bezier blossom weights, the cross-product distance to a line); none is an output of the code under test.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_io.h"
#include "dino8/kernel/cad2d_sketch.h"
#include "dino8/kernel/cad2d_text.h"
#include "dino8/kernel/cad2d_units_calc.h"
#include "dino8/kernel/cad2d_ws.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
using c2::P2;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
double Rad(double deg) { return deg * c2::kPi / 180.0; }

}  // namespace

// D8-AUTOCAD-DRAW-0052 (SKETCH). The recorded points are simplified by the Douglas-Peucker rule before the spline fit, and the spline pieces are Bezier cubics. Hand-derived facts:
// (1) distance of a point to a segment from (0,0) to (1,0): (3,1) is nearest the end (1,0): hypot(2,1) = sqrt5; (-1,1) is nearest (0,0): sqrt2; (0.5,2) projects inside: 2; on a segment
//     of zero length it is the distance to the point: (3,4) to (0,0) is 5.
// (2) Douglas-Peucker on (0,0), (1,0.2), (2,1), (3,0.1), (4,0): the chord (0,0)-(4,0) lies at distances 0.2, 1, 0.1 from the inner points; the worst is index 2 (1). Tolerance 2: nothing
//     exceeds it, kept {0,4}. Tolerance 0.5: index 2 is kept; of the two halves, (1,0.2) to the chord (0,0)-(2,1) is |1*1 - 0.2*2| / sqrt5 = 0.6/sqrt5 = 0.268 and (3,0.1) to the chord (2,1)-(4,0)
//     is |2*(-0.9) - (-1)*1| / sqrt5 = 0.8/sqrt5 = 0.358, both under 0.5: kept {0,2,4}. Tolerance 0.25: both exceed it: kept {0,1,2,3,4}.
// (3) cubic Bezier through control points b0 (0,1), b1 (1,2), b2 (3,4), b3 (5,0): the Bernstein weights are (1-t)^3, 3(1-t)^2 t, 3(1-t) t^2, t^3. At t = 0: b0; t = 1: b3; t = 1/2 weights
//     1/8, 3/8, 3/8, 1/8: x = (0 + 3 + 9 + 5)/8 = 17/8, y = (1 + 6 + 12 + 0)/8 = 19/8; t = 1/4 weights 27/64, 27/64, 9/64, 1/64: x = (0 + 27 + 27 + 5)/64 = 59/64, y = (27 + 54 + 36 + 0)/64 = 117/64.
D8_EXTRA_TEST(Sq20R4SketchHelpersHaveTheirClosedFormValues) {
  using namespace c2::sketch_detail;
  const P2 o{0, 0}, e{1, 0};
  d8test::Check(Near(DistToSegment({3, 1}, o, e), std::sqrt(5.0)) && Near(DistToSegment({-1, 1}, o, e), std::sqrt(2.0)) && Near(DistToSegment({0.5, 2}, o, e), 2.0) && Near(DistToSegment({3, 4}, o, o), 5.0),
                "segment distance: beyond the far end sqrt5, beyond the near end sqrt2, inside 2, on a zero-length segment 5");
  const std::vector<P2> pts = {{0, 0}, {1, 0.2}, {2, 1}, {3, 0.1}, {4, 0}};
  const auto big = Simplify(pts, 2.0), mid = Simplify(pts, 0.5), fine = Simplify(pts, 0.25);
  d8test::Check(big == std::vector<size_t>({0, 4}), "Douglas-Peucker with tolerance 2 keeps only the two ends");
  d8test::Check(mid == std::vector<size_t>({0, 2, 4}), "Douglas-Peucker with tolerance 0.5 keeps the ends and the farthest point (index 2)");
  d8test::Check(fine == std::vector<size_t>({0, 1, 2, 3, 4}), "Douglas-Peucker with tolerance 0.25 keeps all five points");
  // (2b) more Douglas-Peucker cases, all by hand. (a) worst point first: (0,0), (1,1), (2,0.2), (3,0.1), (4,0), tolerance 0.5: index 1 is 1 from the chord (0,0)-(4,0) so it is kept; the chord (1,1)-(4,0)
  //      has direction (3,-1), length sqrt10; (2,0.2) is at |3*(-0.8) - (-1)*1| / sqrt10 = 1.4 / sqrt10 = 0.443 and (3,0.1) at |3*(-0.9) + 2| / sqrt10 = 0.7 / sqrt10 = 0.221, both under 0.5: kept {0,1,4}.
  //      (b) a tie: (0,0), (1,1), (2,1), (3,0), tolerance 0.5: both middle points are 1 from the chord (0,0)-(3,0); the first of equal candidates is taken, then (2,1) is 1/sqrt5 = 0.447 from the
  //      chord (1,1)-(3,0), under 0.5: kept {0,1,3} (the last of the ties would give {0,2,3}). (c) a deviation equal to the tolerance is not over it: (0,0), (1,0.5), (2,0) at tolerance 0.5: {0,2}.
  //      (d) a point beyond the end of the chord is measured to the end of the segment: (0,0), (10.2,0), (10,0) at tolerance 0.5: the distance of (10.2,0) to the segment (0,0)-(10,0) is 0.2, under 0.5:
  //      {0,2}; at tolerance 0.1 it is over: {0,1,2}.
  d8test::Check(Simplify({{0, 0}, {1, 1}, {2, 0.2}, {3, 0.1}, {4, 0}}, 0.5) == std::vector<size_t>({0, 1, 4}), "Douglas-Peucker: the first interior point can be the farthest: kept 0, 1, 4");
  d8test::Check(Simplify({{0, 0}, {1, 1}, {2, 1}, {3, 0}}, 0.5) == std::vector<size_t>({0, 1, 3}), "Douglas-Peucker: of two equally far points the first is taken: kept 0, 1, 3");
  d8test::Check(Simplify({{0, 0}, {1, 0.5}, {2, 0}}, 0.5) == std::vector<size_t>({0, 2}), "Douglas-Peucker: a deviation equal to the tolerance is dropped");
  d8test::Check(Simplify({{0, 0}, {10.2, 0}, {10, 0}}, 0.5) == std::vector<size_t>({0, 2}) && Simplify({{0, 0}, {10.2, 0}, {10, 0}}, 0.1) == std::vector<size_t>({0, 1, 2}), "Douglas-Peucker: a point past the chord end is measured to its end point");
  const c2::Bezier3 b = {P2{0, 1}, P2{1, 2}, P2{3, 4}, P2{5, 0}};
  const P2 t0 = BezierPoint(b, 0.0), t1 = BezierPoint(b, 1.0), th = BezierPoint(b, 0.5), tq = BezierPoint(b, 0.25);
  d8test::Check(Near(t0.x, 0) && Near(t0.y, 1) && Near(t1.x, 5) && Near(t1.y, 0), "Bezier cubic: the ends are the first and last control points");
  d8test::Check(Near(th.x, 17.0 / 8) && Near(th.y, 19.0 / 8) && Near(tq.x, 59.0 / 64) && Near(tq.y, 117.0 / 64), "Bezier cubic: t = 1/2 gives (17/8, 19/8) and t = 1/4 gives (59/64, 117/64)");
}

// Workspaces (D8-AUTOCAD-CMDLINE-0088, -0089 and -0157). A new manager has one workspace, Drafting, which is current and whose saved layout is the live interface; the four palettes start
// with the arrangement written in the table below (the documented starting layout of the product: Properties and Layers docked right, Tool Palettes docked left, Command Line docked at
// the bottom). Rules, each worked out by hand: saving under a name that exists is refused unless replacing is asked for (the default is NOT to replace), replacing keeps the settings
// of the workspace (the settings belong to the workspace, not to its layout), a new name starts without settings, a rename shows in the list under its new spelling; a name is refused when
// empty, when 256 long, accepted at 255; a palette state is valid with width and height of exactly 50 each separately, invalid at 49.999, valid at transparency 0 and 90, invalid at -1 and 91,
// and invalid for a non-finite location or size.
D8_EXTRA_TEST(Sq20R4WorkspaceStartingLayoutNamesAndReplacing) {
  namespace c2 = dino8::kernel::cad2d;
  using c2::DockState;
  using c2::PaletteState;
  c2::WorkspaceManager m;
  struct Row { const char* name; PaletteState st; };
  const Row table[] = {{"Properties", {320, 600, 1500, 80, DockState::DockRight, 0}},
                       {"Layers", {320, 400, 1500, 700, DockState::DockRight, 0}},
                       {"ToolPalettes", {260, 600, 20, 80, DockState::DockLeft, 0}},
                       {"CommandLine", {900, 120, 300, 900, DockState::DockBottom, 0}}};
  bool start = m.ui().size() == 4;
  for (const Row& r : table) start = start && m.ui().count(r.name) == 1 && m.ui().at(r.name) == r.st;
  d8test::Check(start, "a new manager: the four palettes have the starting layout table");
  const c2::InterfaceLayout* dl = m.Layout("Drafting");
  bool saved_same = dl != nullptr && dl->size() == 4;
  for (const Row& r : table) saved_same = saved_same && dl != nullptr && dl->count(r.name) == 1 && dl->at(r.name) == r.st;
  d8test::Check(saved_same && m.List().size() == 1 && m.List()[0] == "Drafting" && m.current() == "Drafting" && m.Has("DRAFTING"), "a new manager: one workspace Drafting, current, holding the starting layout");
  d8test::Check(m.Save("Plan") && !m.Save("Plan") && !m.Save("PLAN") && m.Save("PLAN", true) && m.List().size() == 2 && m.List()[1] == "Plan", "saving again under a used name is refused unless replacing is asked; the default is not to replace");
  d8test::Check(m.SetSetting("Plan", "units", "mm") && m.Save("plan", true), "settings can be added to a workspace and the workspace saved over");
  std::string v;
  d8test::Check(m.GetSetting("Plan", "units", v) && v == "mm", "replacing a workspace keeps its settings");
  d8test::Check(!m.GetSetting("Fresh", "units", v) && m.Save("Fresh") && !m.GetSetting("Fresh", "units", v) && m.SetSetting("Fresh", "k", "x") && m.GetSetting("Fresh", "k", v) && v == "x", "a workspace saved under a new name starts without settings");
  d8test::Check(m.Rename("Fresh", "Fresher") && m.List().size() == 3 && m.List()[0] == "Drafting" && m.List()[1] == "Fresher" && m.List()[2] == "Plan" && !m.Has("Fresh") && m.Has("fresher"), "a rename shows in the list under the new spelling");
  d8test::Check(!c2::WorkspaceManager::ValidName("") && c2::WorkspaceManager::ValidName("a") && c2::WorkspaceManager::ValidName(std::string(255, 'n')) && !c2::WorkspaceManager::ValidName(std::string(256, 'n')) && !m.Save(""), "a name needs 1 to 255 characters");
  PaletteState p{50, 50, 0, 0, DockState::Floating, 0};
  d8test::Check(c2::PaletteStateValid(p), "palette state: width 50, height 50, transparency 0 is valid");
  PaletteState w49 = p, h49 = p, w_only = p, h_only = p, t90 = p, tm1 = p, t91 = p;
  w49.width = 49.999;
  h49.height = 49.999;
  w_only.height = 300;
  h_only.width = 300;
  t90.transparency = 90;
  tm1.transparency = -1;
  t91.transparency = 91;
  d8test::Check(!c2::PaletteStateValid(w49) && !c2::PaletteStateValid(h49) && c2::PaletteStateValid(w_only) && c2::PaletteStateValid(h_only) && c2::PaletteStateValid(t90) && !c2::PaletteStateValid(tm1) && !c2::PaletteStateValid(t91),
                "palette state: 49.999 refused in either size, 50 accepted in either, transparency -1 and 91 refused, 90 accepted");
  PaletteState nx = p, ny = p, nw = p, nh = p;
  nx.x = std::numeric_limits<double>::infinity();
  ny.y = std::nan("");
  nw.width = std::numeric_limits<double>::infinity();
  nh.height = std::nan("");
  d8test::Check(!c2::PaletteStateValid(nx) && !c2::PaletteStateValid(ny) && !c2::PaletteStateValid(nw) && !c2::PaletteStateValid(nh), "palette state: a non-finite x, y, width or height is refused");
  m.ui()["Layers"].width = 10;
  d8test::Check(!m.Save("Bad") && !m.Has("Bad") && !m.Save("Plan", true), "an invalid live palette blocks saving, a replacement included");
}

// Dimension variables and overrides (D8-AUTOCAD-SYSVAR-0006, D8-AUTOCAD-DIM-0047). Hand-derived: a dimension with an override but no usable style still reads the override (3 for DIMTXT) and,
// with no DIMSCALE anywhere, scales by 1: the drawn text size is 3; with nothing for the name it is 0 (not 1); the measured text of 2.5 with no DIMLFAC and no DIMDEC anywhere uses the factor 1
// and 4 decimals: "2.5000"; an override of DIMDEC 1 gives "2.5" and DIMLFAC 2 doubles to "5.0000". A style that holds a variable returns true with its value (and one without the variable false).
// Ranges (inclusive): DIMASZ 0 valid, DIMTXT 0 invalid (its range starts at 1e-9), DIMLFAC 0 invalid but 0.5 and -0.5 valid, DIMTOFL takes 0 and 1 only (0.5 and 2 refused), DIMTOFL imperial default 0.
D8_EXTRA_TEST(Sq20R4DimVariableFallbacksAndRanges) {
  std::map<std::string, c2::DimStyle> styles;
  styles["Plan"] = c2::DimStyle{"Plan", c2::DimDefaults(false)};
  styles["Bare"] = c2::DimStyle{"Bare", {}};
  c2::Dimension orphan{"Missing", {}}, bare{"Bare", {}}, plan{"Plan", {}};
  std::vector<c2::Dimension*> o{&orphan}, b{&bare}, pl{&plan};
  double v = -7;
  d8test::Check(c2::EffectiveDimVar(styles, plan, "DIMTXT", v) && Near(v, 0.18) && c2::EffectiveDimVar(styles, plan, "dimtofl", v) && Near(v, 0.0), "a style value is returned with true; DIMTOFL of the imperial defaults is 0");
  d8test::Check(!c2::EffectiveDimVar(styles, bare, "DIMTXT", v) && !c2::EffectiveDimVar(styles, orphan, "DIMTXT", v), "a style without the variable, and a missing style, give false");
  d8test::Check(Near(c2::DimScaledSize(styles, orphan, "DIMTXT"), 0.0) && Near(c2::DimScaledSize(styles, bare, "DIMASZ"), 0.0), "a size with no value anywhere is 0, not 1");
  d8test::Check(c2::DimOverrideSet(o, "DIMTXT", 3.0) && Near(c2::DimScaledSize(styles, orphan, "DIMTXT"), 3.0) && c2::DimOverrideSet(b, "DIMTXT", 3.0) && Near(c2::DimScaledSize(styles, bare, "DIMTXT"), 3.0), "an override alone gives the size with a scale of 1: 3");
  d8test::Check(c2::DimMeasurementText(styles, orphan, 2.5) == "2.5000", "measured text with no DIMLFAC and no DIMDEC: factor 1 and 4 decimals, 2.5000");
  d8test::Check(c2::DimOverrideSet(o, "DIMDEC", 1) && c2::DimMeasurementText(styles, orphan, 2.5) == "2.5" && c2::DimOverrideSet(o, "DIMDEC", 4) && c2::DimOverrideSet(o, "DIMLFAC", 2) && c2::DimMeasurementText(styles, orphan, 2.5) == "5.0000", "DIMDEC 1 gives 2.5; DIMLFAC 2 with 4 decimals gives 5.0000");
  c2::DimOverrideClear(o);
  d8test::Check(c2::DimOverrideSet(pl, "DIMASZ", 0.0) && Near(c2::DimScaledSize(styles, plan, "DIMASZ"), 0.0) && c2::DimOverrideSet(pl, "DIMEXO", 0.0) && c2::DimOverrideSet(pl, "DIMTOFL", 1) && c2::DimOverrideSet(pl, "DIMTOFL", 0), "a zero override of DIMASZ, DIMEXO and both values of DIMTOFL are accepted");
  d8test::Check(!c2::DimOverrideSet(pl, "DIMTXT", 0.0) && !c2::DimOverrideSet(pl, "DIMLFAC", 0.0) && c2::DimOverrideSet(pl, "DIMLFAC", 0.5) && c2::DimOverrideSet(pl, "DIMLFAC", -0.5) && !c2::DimOverrideSet(pl, "DIMTOFL", 0.5) && !c2::DimOverrideSet(pl, "DIMTOFL", 2) && !c2::DimOverrideSet(pl, "DIMDEC", 2.5) && !c2::DimOverrideSet(pl, "DIMTAD", 4.5),
                "overrides refused: DIMTXT 0, DIMLFAC 0, DIMTOFL 0.5 and 2, fractional DIMDEC and DIMTAD; DIMLFAC +-0.5 accepted");
  c2::DimVars vars;
  d8test::Check(c2::SetDimVar(vars, "DIMASZ", 0.0) && !c2::SetDimVar(vars, "DIMTXT", 0.0) && c2::SetDimVar(vars, "DIMTXT", 1e-9) && !c2::SetDimVar(vars, "DIMTXT", 1e-10) && !c2::SetDimVar(vars, "DIMLFAC", 0.0) && !c2::SetDimVar(vars, "DIMTOFL", 0.5) && c2::SetDimVar(vars, "DIMTOFL", 0.0) && !c2::SetDimVar(vars, "DIMDEC", std::nan("")),
                "variables: DIMASZ 0 accepted, DIMTXT from 1e-9, DIMLFAC 0 refused, DIMTOFL whole numbers only, NaN refused");
}

// Unit formats (D8-AUTOCAD-SYSVAR-0019). Decimal degrees: 359.999 degrees at 2 places is 360.00, which is not shown (a full turn is 0): "0.00". Surveyor's units (AUNITS 4) at precision 2 (minutes):
// 30 deg is N 60d E (90 - 30), 120 deg is N 30d W (120 - 90), 200 deg is S 70d W (270 - 200), 300 deg is S 30d E (300 - 270); 269.5 deg is just west of due south: 270 - 269.5 = 0.5 deg = 30': S 0d30' W;
// 270.5 deg is S 0d30' E. Seconds of arc at precision 5 and 6 (tenth and hundredth of a second): 45 deg 0' 0.049" shows 0.0 and at 6 shows 0.05; 45 deg 0' 0.0049" shows 0.00 at 6.
// The saved text ignores a line with an unknown name and a line with no equals sign: "FOO=1\nbare\nLUNITS=3\n" loads with LUNITS 3.
D8_EXTRA_TEST(Sq20R4UnitFormatBoundaries) {
  c2::DrawingUnits d;
  c2::SetAuprec(d, 2);
  d8test::Check(c2::FormatAngle(Rad(359.999), d) == "0.00", "decimal degrees: 359.999 at 2 places rounds to 360.00, shown as 0.00");
  c2::DrawingUnits s;
  c2::SetAunits(s, 4);
  c2::SetAuprec(s, 2);
  d8test::Check(c2::FormatAngle(Rad(30), s) == "N 60d0' E" && c2::FormatAngle(Rad(120), s) == "N 30d0' W" && c2::FormatAngle(Rad(200), s) == "S 70d0' W" && c2::FormatAngle(Rad(300), s) == "S 30d0' E", "surveyor: 30, 120, 200 and 300 degrees are N 60d E, N 30d W, S 70d W, S 30d E");
  d8test::Check(c2::FormatAngle(Rad(269.5), s) == "S 0d30' W" && c2::FormatAngle(Rad(270.5), s) == "S 0d30' E" && c2::FormatAngle(Rad(179.5), s) == "N 89d30' W" && c2::FormatAngle(Rad(89.5), s) == "N 0d30' E", "surveyor: 269.5 is S 0d30' W, 270.5 is S 0d30' E, 179.5 is N 89d30' W, 89.5 is N 0d30' E");
  c2::DrawingUnits t;
  c2::SetAunits(t, 1);
  c2::SetAuprec(t, 5);
  const double a049 = 45.0 + 0.049 / 3600.0, a0049 = 45.0 + 0.0049 / 3600.0;
  d8test::Check(c2::FormatAngle(Rad(a049), t) == "45d0'0.0\"", "dms at precision 5: 0.049 seconds shows 0.0");
  c2::SetAuprec(t, 6);
  d8test::Check(c2::FormatAngle(Rad(a049), t) == "45d0'0.05\"" && c2::FormatAngle(Rad(a0049), t) == "45d0'0.00\"", "dms at precision 6: 0.049 seconds shows 0.05, 0.0049 shows 0.00");
  c2::DrawingUnits r;
  d8test::Check(c2::UnitsFromText("FOO=1\nbare\nLUNITS=3\n", r) && r.lunits == 3 && !c2::UnitsFromText("LUNITS=9\n", r), "units text: unknown names and lines without = are ignored; a refused value fails the load");
}

// DIMSPACE (D8-AUTOCAD-DIM-0066). Hand-derived. (1) Dist: (1,2) to (4,6) is 5; (-3,-4) to (0,0) is 5; (3,4) to (-3,-4) is 10. (2) Directions are lines: 30 and -150 degrees are the same direction
// (equal modulo 180), as are -1e-9 and 0 (a hair under a half turn from 0, still parallel); 0 and 5e-5, and 0 and 179.99995, are not parallel within 1e-7 degrees. (3) A shared extension line needs
// the projections of two measured points to agree within 1e-6 (tol 1e-9 x 1000): 0.5e-6 apart is shared, 1.5e-6 apart is not; the rays of angular dimensions likewise: 5e-7 degrees apart shared,
// 1.5e-6 not, and 360 - 5e-7 shared, 360 - 1.5e-6 not. Concentric needs equal centres: (5,7) with (5,7) yes, with (5,-7) or (-5,7) no. (4) Order and base: three dimensions at pos 10, 2, 6
// with base 0 (the farthest) and spacing 3 end at 10, 4 and 7; three at equal pos 5 with base 1 and spacing 2 keep their listed order: 3, 5, 7.
D8_EXTRA_TEST(Sq20R4DimSpaceNormalisationToleranceAndOrder) {
  d8test::Check(Near(c2::Dist({1, 2}, {4, 6}), 5.0) && Near(c2::Dist({-3, -4}, {0, 0}), 5.0) && Near(c2::Dist({3, 4}, {-3, -4}), 10.0), "Dist: 5, 5 and 10");
  auto lin = [](double dir, double x0, double x1, double pos) {
    c2::SpacedDim d;
    d.p0 = {x0, 0};
    d.p1 = {x1, 0};
    d.dir_deg = dir;
    d.pos = pos;
    return d;
  };
  auto spaces = [&](c2::SpacedDim a, c2::SpacedDim b) {
    std::vector<c2::SpacedDim> v = {a, b};
    return c2::DimSpace(v, 0, 1.0);
  };
  // same direction written in other forms: both of the pair measure along the same line, one measured point is shared at x = 0 along a direction at 0 mod 180 only when dir is 0 or 180; for the
  // slanted pairs the shared point is the origin, projecting to 0 on any direction.
  auto slanted = [](double dir, double pos) {
    c2::SpacedDim d;
    d.p0 = {0, 0};
    d.p1 = {3, 4};
    d.dir_deg = dir;
    d.pos = pos;
    return d;
  };
  d8test::Check(spaces(slanted(30, 1), slanted(-150, 2)) && spaces(slanted(30, 1), slanted(210, 2)) && spaces(slanted(-1e-9, 1), slanted(0, 2)), "directions 30 and -150, 30 and 210, -1e-9 and 0 are parallel");
  d8test::Check(!spaces(slanted(0, 1), slanted(5e-5, 2)) && !spaces(slanted(0, 1), slanted(179.99995, 2)) && !spaces(slanted(30, 1), slanted(60, 2)), "directions 0 and 5e-5, 0 and 179.99995, 30 and 60 are not parallel");
  d8test::Check(spaces(lin(0, 0, 10, 1), lin(0, 0.5e-6, 7, 2)) && !spaces(lin(0, 0, 10, 1), lin(0, 1.5e-6, 7, 2)) && !spaces(lin(0, 0, 10, 1), lin(0, 20, 30, 2)), "measured points 0.5e-6 apart along the direction share an extension line, 1.5e-6 and 20 do not");
  auto ang = [](double cx, double cy, double a0, double a1, double pos) {
    c2::SpacedDim d;
    d.angular = true;
    d.centre = {cx, cy};
    d.a0 = a0;
    d.a1 = a1;
    d.pos = pos;
    return d;
  };
  d8test::Check(spaces(ang(5, 7, 10, 40, 3), ang(5, 7, 40, 80, 6)) && !spaces(ang(5, 7, 10, 40, 3), ang(5, -7, 40, 80, 6)) && !spaces(ang(5, 7, 10, 40, 3), ang(-5, 7, 40, 80, 6)), "angular: the same centre (5,7) with a common ray spaces; centres (5,-7) and (-5,7) do not");
  d8test::Check(spaces(ang(0, 0, 10, 40, 3), ang(0, 0, 40 + 5e-7, 80, 6)) && !spaces(ang(0, 0, 10, 40, 3), ang(0, 0, 40 + 1.5e-6, 80, 6)) && spaces(ang(0, 0, 10, 40, 3), ang(0, 0, 400 - 5e-7, 80, 6)) && !spaces(ang(0, 0, 10, 40, 3), ang(0, 0, 400 - 1.5e-6, 80, 6)),
                "angular: rays 5e-7 degrees apart (and 360 - 5e-7) are common, 1.5e-6 apart are not");
  std::vector<c2::SpacedDim> far = {lin(0, 0, 10, 10), lin(0, 0, 25, 2), lin(0, 0, 40, 6)};
  d8test::Check(c2::DimSpace(far, 0, 3.0) && Near(far[0].pos, 10.0) && Near(far[1].pos, 4.0) && Near(far[2].pos, 7.0), "base 0 at the largest position 10 and spacing 3: positions 10, 4, 7");
  std::vector<c2::SpacedDim> tie = {lin(0, 0, 10, 5), lin(0, 0, 25, 5), lin(0, 0, 40, 5)};
  d8test::Check(c2::DimSpace(tie, 1, 2.0) && Near(tie[0].pos, 3.0) && Near(tie[1].pos, 5.0) && Near(tie[2].pos, 7.0), "equal positions keep their listed order: 3, 5, 7 around base 1");
}

// Section list (D8-RHINO-LAYOUT-0010). The area of an outline away from the origin: a right triangle with legs 6 and 8 at (1,1), (7,1), (1,9) has the area 6 x 8 / 2 = 24; an L-shaped
// hexagon (2,2) (8,2) (8,4) (4,4) (4,8) (2,8) is the 6 x 2 strip (12) plus the 2 x 4 column (8) = 20; with a 1 x 1 hole at (3,5) to (4,6)... that hole lies in the column: 20 - 1 = 19. The CSV
// line of a section at (1.25, -2.5, 0.0004) with the triangle: 1.250, -2.500, 0.000, 24.000.
D8_EXTRA_TEST(Sq20R4SectionAreaOfOutlinesAwayFromTheOrigin) {
  using c2::P2;
  const std::vector<P2> tri = {P2{1, 1}, P2{7, 1}, P2{1, 9}};
  const std::vector<P2> ell = {P2{2, 2}, P2{8, 2}, P2{8, 4}, P2{4, 4}, P2{4, 8}, P2{2, 8}};
  const std::vector<P2> hole = {P2{3, 5}, P2{4, 5}, P2{4, 6}, P2{3, 6}};
  d8test::Check(Near(c2::LoopArea(tri), 24.0) && Near(c2::LoopArea(ell), 20.0) && Near(c2::SectionArea({ell, hole}), 19.0) && Near(c2::SectionArea({tri}), 24.0), "areas: triangle 24, L-shape 20, L-shape with a hole 19");
  std::vector<P2> tri_rev(tri.rbegin(), tri.rend());
  d8test::Check(Near(c2::LoopArea(tri_rev), 24.0), "the same triangle in the other direction: 24");
  c2::SectionRecord sec{"T", {1.25, -2.5, 0.0004}, {tri}};
  std::string csv, err;
  d8test::Check(c2::SectionInfoCsv({sec}, csv, err) && csv == "Section,X,Y,Z,Area\r\nT,1.250,-2.500,0.000,24.000\r\n", "csv: location and area with three decimals");
  d8test::Check(c2::SectionArea({}) < 0 && !c2::SectionInfoCsv({c2::SectionRecord{"E", {0, 0, 0}, {}}}, csv, err), "no outline: negative area, the listing is refused");
  // A location of negative zero (the coordinates -0.0) prints without a sign: "0.000" on every axis (a printed "-0.000" would be a different text for the same place).
  c2::SectionRecord neg{"N", {-0.0, -0.0, -0.0}, {tri}};
  d8test::Check(c2::SectionInfoCsv({neg}, csv, err) && csv == "Section,X,Y,Z,Area\r\nN,0.000,0.000,0.000,24.000\r\n", "csv: a location of -0.0 on each axis prints as 0.000");
}

// Sheet set lock (D8-AUTOCAD-SHEETSET-0012). A lock file that cannot be created (its directory does not exist) is no lock: TryLock reports false, held() stays false, and a change handed to WithLock
// does not run. After a lock is released the holder no longer holds it (held() false) and can take it again, and a lock released twice stays released.
D8_EXTRA_TEST(Sq20R4FileLockNeedsARealLockFileAndForgetsReleasedLocks) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "sq20r4_lock_dir";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const std::string target = (dir / "set.dst").string();
  {
    std::ofstream f(target);
    f << "x";
  }
  const std::string missing = (dir / "no_such_subdir" / "set.dst").string();
  c2::FileLock bad(missing);
  bool ran = false;
  d8test::Check(!bad.TryLock() && !bad.held() && !c2::IsLocked(missing), "a lock file that cannot be created: TryLock false, nothing held");
  d8test::Check(!c2::WithLock(missing, [&]() { ran = true; }) && !ran, "WithLock on an unwritable place refuses and does not run the change");
  c2::FileLock a(target);
  d8test::Check(a.TryLock() && a.held() && c2::IsLocked(target), "the lock is taken");
  a.Unlock();
  d8test::Check(!a.held() && !c2::IsLocked(target), "after Unlock the lock is no longer held and the file is gone");
  d8test::Check(a.TryLock() && a.held() && c2::IsLocked(target), "a released lock can be taken again by the same holder");
  a.Unlock();
  a.Unlock();
  d8test::Check(!a.held() && !c2::IsLocked(target), "releasing twice leaves it released");
  fs::remove_all(dir, ec);
}

// Model view option sets (D8-ARCHICAD-GRAPHIC-0040). The escapes and the reader of the XML text, by hand. An entity that never ends ("a&b") is no text: refused. A character left over
// after the last attribute (`value="b"x`) is no attribute list: refused. The two readers replace what their output argument held before: XmlUnescape("x&amp;y") gives x&y whatever the output held,
// Attrs(` k="v"`) gives exactly the one pair k = v. An apostrophe is written as &apos; and read back; the five escapes are exactly &amp; &lt; &gt; &quot; &apos;.
D8_EXTRA_TEST(Sq20R4OptionSetXmlEdgesAndOutputReset) {
  namespace io = dino8::kernel::cad2d::io_detail;
  std::string out = "junk";
  d8test::Check(io::XmlUnescape("x&amp;y", out) && out == "x&y", "unescape replaces the old output: x&y");
  out = "junk";
  d8test::Check(!io::XmlUnescape("a&b", out) && !io::XmlUnescape("a&amp", out) && !io::XmlUnescape("a&nope;b", out), "an entity with no semicolon, and an unknown entity, are refused");
  d8test::Check(io::XmlEscape("a&b<c>d\"e'f") == "a&amp;b&lt;c&gt;d&quot;e&apos;f" && io::XmlUnescape("a&amp;b&lt;c&gt;d&quot;e&apos;f", out) && out == "a&b<c>d\"e'f", "the five characters are escaped and read back");
  std::map<std::string, std::string> at;
  at["old"] = "stale";
  d8test::Check(io::Attrs(" k=\"v\"", at) && at.size() == 1 && at.at("k") == "v", "attributes replace the old content: exactly k = v");
  d8test::Check(!io::Attrs("k=\"v\"x", at) && !io::Attrs("k=\"v\" x", at) && io::Attrs("k=\"v\" ", at), "a stray character after the last attribute is refused, trailing blanks are fine");
  d8test::Check(io::Attrs(" k =\"v\"", at) && at.size() == 1 && at.at("k") == "v" && io::Attrs("a\t=\"1\"\n b = \"2\"", at) == false, "blanks between a name and its = are not part of the name: k, not k + blank (a blank after = is no value quote: refused)");
  std::vector<dino8::kernel::cad2d::ModelViewOptionSet> sets;
  std::string err;
  d8test::Check(!dino8::kernel::cad2d::ImportOptionSets("<ModelViewOptionSets><OptionSet name=\"a&b\"/></ModelViewOptionSets>", sets, err), "an option set name with a bare ampersand is refused");
  d8test::Check(!dino8::kernel::cad2d::ImportOptionSets("<ModelViewOptionSets><OptionSet name=\"n\"><Option key=\"a\" value=\"b\"x/></OptionSet></ModelViewOptionSets>", sets, err), "a stray character in an Option tag is refused");
  d8test::Check(!dino8::kernel::cad2d::ImportOptionSets("<ModelViewOptionSets><Option key=\"a\" value=\"b\"/></ModelViewOptionSets>", sets, err), "an Option outside any OptionSet is refused");
  d8test::Check(dino8::kernel::cad2d::ImportOptionSets("<ModelViewOptionSets><OptionSet name=\"n\"><Option key=\"a\" value=\"b\"/></OptionSet></ModelViewOptionSets>", sets, err) && sets.size() == 1 && sets[0].options.size() == 1 && sets[0].options[0].second == "b", "the same tag without the stray character is accepted");
}
