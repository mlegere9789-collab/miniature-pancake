// SQ20 r4 test repair, drafting rows (kernel headers cad2d_*.h). Each expected value is derived in the comment above its check from closed forms (point-to-segment distance, the cubic
// Bezier blossom weights, the cross-product distance to a line); none is an output of the code under test.
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sketch.h"
#include "dino8/kernel/cad2d_ws.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
using c2::P2;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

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
