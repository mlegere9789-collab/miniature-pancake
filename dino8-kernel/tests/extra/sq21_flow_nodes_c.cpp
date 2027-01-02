// Squad "flow", wave 21, file C: Dash Pattern on closed curves with a seam, on several curves, and its output tree paths.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a hand-worked
// walk along the perimeter of a square written next to it; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;
using dino8::kernel::Point3d;

Value Square() { return Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 4, 0), Point3d(0, 4, 0)}, true)); }
Value Line(double len) { return Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(len, 0, 0)}, false)); }

// The control points (the vertices of a polyline curve) of one dash, as "x,y;x,y;..." rounded to 9 places, to compare with a hand-worked list.
std::string Vertices(const Value& v) {
  std::string s;
  if (v.kind != Kind::Curve || !v.curve) return "(not a curve)";
  const ON_NurbsCurve& nc = v.curve->raw();
  char b[96];
  for (int i = 0; i < nc.CVCount(); ++i) {
    ON_3dPoint p;
    nc.GetCV(i, p);
    std::snprintf(b, sizeof b, "%s%.9g,%.9g", i ? ";" : "", std::fabs(p.x) < 5e-10 ? 0.0 : p.x, std::fabs(p.y) < 5e-10 ? 0.0 : p.y);
    s += b;
  }
  return s;
}
// The length of a polyline dash: the sum of the distances between its vertices (a curve with a corner is not measured by quadrature here).
double LengthOf(const Value& v) {
  if (!v.curve) return -1;
  const ON_NurbsCurve& nc = v.curve->raw();
  double sum = 0;
  for (int i = 1; i < nc.CVCount(); ++i) { ON_3dPoint a, b; nc.GetCV(i - 1, a); nc.GetCV(i, b); sum += a.DistanceTo(b); }
  return sum;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-6101 Dash Pattern: the seam of a closed curve, several curves in one call, and the output tree paths (the part of D8-GH-CURVE-0037 its own test leaves out).
// Clauses: (1) ports: Curve, Pattern (list of numbers), Seam (number, may be empty) in; Dashes out; (2) the square (0,0), (4,0), (4,4), (0,4) walked counter-clockwise with the pattern [3,1] and the seam at the corner (4,0) (the parameter of its second control point) gives four dashes of length 3
// whose vertices are (4,0)-(4,3), (4,4)-(1,4), (0,4)-(0,1) and (0,0)-(3,0) in that order, the last cut where the curve returns to the seam; (3) a seam in the middle of a side, at (4,2), gives the dashes (4,2)-(4,4)-(3,4), (2,4)-(0,4)-(0,3), (0,2)-(0,0)-(1,0) and (2,0)-(4,0)-(4,1) (each runs round one corner, length 3);
// (4) a seam at either end of the domain, or none, starts at the curve's own start (0,0): (0,0)-(3,0), (4,0)-(4,3), (4,4)-(1,4), (0,4)-(0,1); (5) a seam outside the domain (below the start or above the end), not a number, or given for an open curve is flagged with no dashes; (6) two lines of length 10 and 4 in one list with the pattern [2,1]: the dashes of the
// first go to branch {0;0} (four dashes [0,2], [3,5], [6,8], [9,10]) and those of the second to {0;1} (two dashes [0,2], [3,4]), in that order; (7) a single curve keeps its dashes in branch {0}; (8) a tree of curves with {0}: two lines and {1}: one line gives {0;0}, {0;1} and {1}; (9) one seam applies to a
// closed curve in a list while a line next to it gets none; (10) the same after .dflow save and load; within 1e-9.
D8_EXTRA_TEST(Sq21FlowDashPatternSeamSeveralCurvesAndPaths) {
  Chk(InPalette("Dash Pattern", "Curve", "Division"), "Dash Pattern is in the palette under Curve > Division");
  Chk(Palette("Dash Pattern") && PortSignature(Palette("Dash Pattern")->inputs) == "Curve:Curve:item, Pattern:Number:list, Seam:Number:item" && PortSignature(Palette("Dash Pattern")->outputs) == "Dashes:Curve:item", "Dash Pattern: the ports, in order, with their kinds");
  const Value sq = Square();
  const ON_NurbsCurve& snc = sq.curve->raw();
  const double t_corner = snc.Knot(1);                       // the parameter of the second vertex (4,0)
  const double t_mid = 0.5 * (snc.Knot(1) + snc.Knot(2));    // the middle of the side (4,0)-(4,4): the point (4,2)
  const double t_start = snc.Domain().Min(), t_end = snc.Domain().Max();
  Chk(Near(snc.PointAt(t_corner).x, 4, 1e-12) && Near(snc.PointAt(t_corner).y, 0, 1e-12) && Near(snc.PointAt(t_mid).x, 4, 1e-12) && Near(snc.PointAt(t_mid).y, 2, 1e-12), "the test's own seam parameters sit at (4,0) and (4,2)");
  auto run = [&](const Value& curve, bool has_seam, double seam) {
    auto r = std::make_unique<Rig>("Dash Pattern");
    r->Feed(0, L({curve}));
    r->FeedNums(1, {3, 1});
    if (has_seam) r->Set(2, N(seam));
    return r;
  };
  struct Row { const char* name; bool has; double seam; std::vector<std::string> dashes; };
  const Row rows[] = {
      {"seam at a corner", true, t_corner, {"4,0;4,3", "4,4;1,4", "0,4;0,1", "0,0;3,0"}},
      {"seam in a side", true, t_mid, {"4,2;4,4;3,4", "2,4;0,4;0,3", "0,2;0,0;1,0", "2,0;4,0;4,1"}},
      {"seam at the start", true, t_start, {"0,0;3,0", "4,0;4,3", "4,4;1,4", "0,4;0,1"}},
      {"seam at the end", true, t_end, {"0,0;3,0", "4,0;4,3", "4,4;1,4", "0,4;0,1"}},
      {"no seam", false, 0, {"0,0;3,0", "4,0;4,3", "4,4;1,4", "0,4;0,1"}},
  };
  for (const Row& w : rows) {
    auto r = run(sq, w.has, w.seam);
    BothWays(*r, std::string("Dash Pattern ") + w.name, [&](Rig& x, const std::string& what) {
      const std::vector<Value> d = x.Items(0);
      Chk(x.node->error.empty() && d.size() == w.dashes.size(), what + ": " + std::to_string(w.dashes.size()) + " dashes");
      for (size_t i = 0; i < d.size() && i < w.dashes.size(); ++i) {
        // a dash round a corner has its vertices (start, corner, end); compare as the hand-worked list
        Chk(Vertices(d[i]) == w.dashes[i], what + ": dash " + std::to_string(i) + " is " + w.dashes[i] + " (got " + Vertices(d[i]) + ")");
        Chk(Near(LengthOf(d[i]), 3, 1e-9), what + ": dash " + std::to_string(i) + " has length 3 (got " + Join({LengthOf(d[i])}) + ")");
      }
      Chk(x.Out(0).branches.size() == 1 && x.Out(0).branches[0].path == std::vector<int>({0}), what + ": one curve keeps its dashes in branch {0} (" + Dump(x.Out(0)).substr(0, 12) + ")");
    });
  }
  {
    const double bad[] = {t_start - 0.5, t_end + 0.5, std::nan("")};
    for (double s : bad) {
      auto r = run(sq, true, s);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "a seam of " + Join({s}) + " is flagged, no dashes");
    }
    Rig o("Dash Pattern");
    o.Feed(0, L({Line(10)}));
    o.FeedNums(1, {2, 1});
    o.Set(2, N(3));
    o.Solve();
    Chk(!o.node->error.empty() && o.Out(0).ItemCount() == 0, "a seam on an open curve is flagged, no dashes");
    Rig oe("Dash Pattern");
    oe.Feed(0, L({Line(10)}));
    oe.FeedNums(1, {2, 1});
    oe.Solve();
    Chk(oe.node->error.empty() && oe.Out(0).ItemCount() == 4, "an open curve with no seam is dashed as before (4 dashes)");
  }
  {
    Rig r("Dash Pattern");
    r.Feed(0, L({Line(10), Line(4)}));
    r.FeedNums(1, {2, 1});
    BothWays(r, "Dash Pattern two lines", [&](Rig& x, const std::string& what) {
      const Tree& o = x.Out(0);
      Chk(o.branches.size() == 2 && o.branches[0].path == std::vector<int>({0, 0}) && o.branches[1].path == std::vector<int>({0, 1}), what + ": one branch per curve, {0;0} then {0;1} (" + Dump(o).substr(0, 40) + ")");
      if (o.branches.size() != 2) return;
      auto ends = [](const Branch& b) {
        std::vector<double> v;
        for (const Value& d : b.items) { v.push_back(d.curve->PointAt(d.curve->Domain().min).x); v.push_back(d.curve->PointAt(d.curve->Domain().max).x); }
        return v;
      };
      Chk(SameNums(ends(o.branches[0]), {0, 2, 3, 5, 6, 8, 9, 10}, 1e-9), what + ": the first line gets [0,2] [3,5] [6,8] [9,10] (got " + Join(ends(o.branches[0])) + ")");
      Chk(SameNums(ends(o.branches[1]), {0, 2, 3, 4}, 1e-9), what + ": the second line gets [0,2] [3,4] (got " + Join(ends(o.branches[1])) + ")");
    });
  }
  {
    Rig r("Dash Pattern");
    Tree t;
    t.Add(Line(10), {0}); t.Add(Line(4), {0});
    t.Add(Line(6), {1});
    r.Feed(0, t);
    r.FeedNums(1, {2, 1});
    r.Solve();
    const Tree& o = r.Out(0);
    Chk(o.branches.size() == 3 && o.branches[0].path == std::vector<int>({0, 0}) && o.branches[1].path == std::vector<int>({0, 1}) && o.branches[2].path == std::vector<int>({1}), "a tree {0}: two lines, {1}: one line gives {0;0}, {0;1} and {1} (" + Dump(o).substr(0, 40) + ")");
    Chk(o.branches.size() == 3 && o.branches[0].items.size() == 4 && o.branches[1].items.size() == 2 && o.branches[2].items.size() == 2, "with 4, 2 and 2 dashes (line 6 with [2,1] gives [0,2] and [3,5])");
  }
  {
    Rig r("Dash Pattern");
    r.Feed(0, L({sq, Line(10)}));
    r.FeedNums(1, {3, 1});
    r.Set(2, N(t_corner));
    r.Solve();
    // the seam is one number for the whole call: the square starts at (4,0); the line, being open, is flagged but the square's dashes stay
    const Tree& o = r.Out(0);
    Chk(!r.node->error.empty() && o.branches.size() == 1 && o.branches[0].path == std::vector<int>({0, 0}) && o.branches[0].items.size() == 4 && Vertices(o.branches[0].items[0]) == "4,0;4,3", "a seam given for a list holding a closed and an open curve dashes the square from the seam and flags the line");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
