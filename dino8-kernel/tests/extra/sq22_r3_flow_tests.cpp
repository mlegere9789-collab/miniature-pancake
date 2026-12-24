// SQ22 r3 test repair for flow rows that sit on QC hold (see parity/qc/w22_r3_gate): extra assertions with independent oracles.
//
// D8-GH-SETS-0040 Concatenate: a closing brace that is followed by some other character is a stray brace (only "}}" is a literal brace). The earlier tests put the stray brace
//   at the very end of a format only, so reading the next character of the format as "a second brace" went unnoticed.
//   Worked by hand: "a}b" has a '}' at index 1 whose neighbour is 'b', not '}' -> flagged with the message about a '}' with no matching '{'; "}x{0}" likewise; "{0}}x" is the placeholder
//   {0} followed by a lone '}' and then 'x' -> flagged; whereas "}}x" is a literal '}' followed by 'x' -> "}x".
//
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;
using dino8::kernel::Point3d;
}  // namespace

D8_EXTRA_TEST(Sq22R3ConcatenateStrayClosingBraceBeforeAnotherCharacter) {
  auto run = [&](const std::string& fmt, std::string& error) {
    Rig r("Concatenate");
    r.Set(0, T(fmt));
    r.Set(1, N(7));
    r.Solve();
    error = r.node->error;
    const std::vector<std::string> t = r.Texts(0);
    return t.size() == 1 ? t[0] : std::string("<") + std::to_string(t.size()) + " items>";
  };
  const char* stray = "The format has a '}' with no matching '{'";
  for (const char* fmt : {"a}b", "}x{0}", "{0}}x", "ab}c"}) {
    std::string err;
    const std::string got = run(fmt, err);
    Chk(err == stray && got == "<0 items>", std::string("the format '") + fmt + "' has a lone closing brace: flagged with no output (got '" + got + "', error '" + err + "')");
  }
  std::string err;
  Chk(run("}}x", err) == "}x" && err.empty(), "'}}x' is a literal brace followed by x");
  Chk(run("{0}}}x", err) == "7}x" && err.empty(), "'{0}}}x' is the placeholder, a literal brace and x");
}


// D8-GH-XSECT-0008 Brep x Curve: a line that only grazes the cap of a sphere still meets it twice. Sphere of radius 5 about the origin and the line y = 4.99, z = 0 along x: the line meets the sphere where
// x^2 + 4.99^2 = 25, that is x = +-sqrt(25 - 24.9001) = +-sqrt(0.0999) = +-0.3160696...; the cap above the chord is only 0.01 high, far below any coarse tessellation of a sphere of radius 5, so the points
// must be found with the exact surface and not from a coarse facet mesh. The line (-10, 4.99, 0) -> (10, 4.99, 0) is parametrised by length, so the hits lie at the fractions (10 -+ x) / 20 of its domain.
// A line at y = 5.01 (just outside the sphere) meets nothing.
D8_EXTRA_TEST(Sq22R3BrepXCurveFindsTheTwoPointsOfAGrazingLineAndNoneBeyondTheCap) {
  auto line = [](Point3d a, Point3d b) {
    dino8::kernel::NurbsCurve c;
    ON_NurbsCurve nc;
    ON_LineCurve(ON_3dPoint(a), ON_3dPoint(b)).GetNurbForm(nc);
    c.raw() = nc;
    return Value::Curve(c);
  };
  const double gx = std::sqrt(25.0 - 4.99 * 4.99);
  {
    Rig r("Brep x Curve");
    r.Feed(0, L({Value::BrepV(dino8::kernel::Brep::Sphere(Point3d(0, 0, 0), 5.0))}));
    const Value through = line(Point3d(-10, 4.99, 0), Point3d(10, 4.99, 0));
    const ON_Interval dm = through.curve->raw().Domain();
    r.Feed(1, L({through}));
    BothWays(r, "grazing line", [&](Rig& x, const std::string& w) {
      const std::vector<Value> p = x.Items(0);
      Point3d a, b;
      const bool two = p.size() == 2 && p[0].AsPoint(a) && p[1].AsPoint(b);
      Chk(two, w + ": two points");
      if (!two) return;
      Chk(Near(a.x, -gx, 1e-8) && Near(a.y, 4.99, 1e-8) && Near(a.z, 0, 1e-8) && Near(b.x, gx, 1e-8) && Near(b.y, 4.99, 1e-8) && Near(b.z, 0, 1e-8), w + ": (-+sqrt(0.0999), 4.99, 0)");
      const std::vector<double> t = x.Numbers(1);
      Chk(t.size() == 2 && Near((t[0] - dm.Min()) / dm.Length(), (10 - gx) / 20, 1e-8) && Near((t[1] - dm.Min()) / dm.Length(), (10 + gx) / 20, 1e-8), w + ": at the fractions (10 -+ 0.3160696) / 20 of the line");
    });
  }
  {
    Rig r("Brep x Curve");
    r.Feed(0, L({Value::BrepV(dino8::kernel::Brep::Sphere(Point3d(0, 0, 0), 5.0))}));
    r.Feed(1, L({line(Point3d(-10, 5.01, 0), Point3d(10, 5.01, 0))}));
    r.Solve();
    Chk(r.Out(0).ItemCount() == 0 && r.node->error.empty(), "a line just beyond the sphere meets nothing and raises no error");
  }
}

// D8-GH-SURFACE-0051 Box Rectangle: a closed polygon that encloses no area (all its corners on one line) has no normal, so it has no side to push: it is refused with the reason, and no box comes out.
// The four corners (0,0,0), (1,0,0), (2,0,0), (3,0,0) lie on the x axis: every term of the area vector (sum over the edges of the cross products of the corner positions) is the cross product of two vectors along x, zero.
// A zero height is refused with its own message; the same degenerate polygon with a good height still names the polygon (the polygon is looked at after the height).
D8_EXTRA_TEST(Sq22R3BoxRectangleRefusesAPolygonWithNoArea) {
  namespace bl = dino8::flow::bl;
  std::vector<Point3d> pts = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0), Point3d(3, 0, 0)};
  {
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve(pts, true))}));
    r.Set(1, N(2.0));
    r.Solve();
    Chk(r.node->error == "Box Rectangle needs a closed planar curve" && r.Out(0).ItemCount() == 0, "a polygon on one line is refused as not a closed planar curve (error '" + r.node->error + "')");
  }
  {
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve(pts, true))}));
    r.Set(1, N(0.0));
    r.Solve();
    Chk(r.node->error == "Box Rectangle needs a height other than 0" && r.Out(0).ItemCount() == 0, "a zero height is refused with its own message (error '" + r.node->error + "')");
  }
  {
    // a planar figure-eight (the corners (0,0) (1,1) (1,0) (0,1)): the two loops have equal and opposite signed areas, so the area vector is 0 although the corners are not collinear:
    // the signed area is the sum of (a.x - b.x)(a.y + b.y) over the edges = (0-1)(0+1) + (1-1)(1+0) + (1-0)(0+1) + (0-0)(1+0) = -1 + 0 + 1 + 0 = 0
    std::vector<Point3d> eight = {Point3d(0, 0, 0), Point3d(1, 1, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)};
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve(eight, true))}));
    r.Set(1, N(2.0));
    r.Solve();
    Chk(r.node->error == "Box Rectangle needs a closed planar curve" && r.Out(0).ItemCount() == 0, "a figure-eight with no net area has no side to push: refused as not a closed planar curve (error '" + r.node->error + "')");
  }
  {
    // a polygon with area does come out as a box: the unit square, height 2 -> volume 2 (the control of the refusals above)
    std::vector<Point3d> sq = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve(sq, true))}));
    r.Set(1, N(2.0));
    r.Solve();
    const std::vector<Value> b = r.Items(0);
    Chk(r.node->error.empty() && b.size() == 1 && b[0].brep && Near(std::fabs(b[0].brep->Volume()), 2.0, 1e-9), "the unit square with height 2 gives a box of volume 2");
  }
}

// D8-GH-CURVE-0037 Dash Pattern: several curves in one list are dashed one after the other, each in its own branch: the dashes of the k-th curve of a branch of several curves go to the sub-branch
// {branch; k}, while a branch holding ONE curve keeps its own path. Fixture: branch {0} holds two lines along x, 5 and 3 long; branch {1} holds one line 5 long; pattern [2] (odd, so dash 2, gap 2).
// By hand: the line 5 long has the dashes [0,2] and [4,5] (the last cut off where the curve ends) = 2 dashes; the line 3 long has [0,2] and the next dash would start at 4 > 3 = 1 dash.
// Output: {0;0} with 2 dashes, {0;1} with 1 dash, {1} with 2 dashes.
D8_EXTRA_TEST(Sq22R3DashPatternSeveralCurvesInABranchGetSubBranches) {
  namespace bl = dino8::flow::bl;
  auto line = [&](double len) { return Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(len, 0, 0)}, false)); };
  Tree t = L({line(5), line(3)}, {0});
  t.branches.push_back(L({line(5)}, {1}).branches[0]);
  Rig r("Dash Pattern");
  r.Feed(0, t);
  r.FeedNums(1, {2.0});
  BothWays(r, "Dash Pattern on two branches", [&](Rig& x, const std::string& w) {
    const Tree& out = x.Out(0);
    std::string got;
    for (const Branch& b : out.branches) got += PathString(b.path) + ":" + std::to_string(b.items.size()) + " ";
    Chk(x.node->error.empty() && out.branches.size() == 3, w + ": three branches (got " + got + ")");
    if (out.branches.size() != 3) return;
    Chk(PathString(out.branches[0].path) == "{0;0}" && out.branches[0].items.size() == 2, w + ": {0;0} holds the 2 dashes of the first curve (got " + got + ")");
    Chk(PathString(out.branches[1].path) == "{0;1}" && out.branches[1].items.size() == 1, w + ": {0;1} holds the 1 dash of the second curve (got " + got + ")");
    Chk(PathString(out.branches[2].path) == "{1}" && out.branches[2].items.size() == 2, w + ": {1} keeps its path and holds the 2 dashes of the lone curve (got " + got + ")");
  });
}

// D8-GH-CURVE-0037 Dash Pattern, the seam. A closed square (0,0) (4,0) (4,4) (0,4), perimeter 16, pattern [2] (dash 2, gap 2). Without a seam the dashes start at the start of the curve:
//   arc lengths [0,2] [4,6] [8,10] [12,14] from (0,0): (0,0)->(2,0), (4,0)->(4,2), (4,4)->(2,4), (0,4)->(0,2).
// With the seam at the corner (4,0) (the parameter a quarter of the way through the domain: each side is a quarter of the perimeter and of the parameter range alike) the first dash begins there and the pattern runs on
// in the direction of the curve: (4,0)->(4,2), (4,4)->(2,4), (0,4)->(0,2), (0,0)->(2,0). A seam on an open curve, and a seam outside the domain of a closed one, are flagged with no dashes.
// The palette entry: inputs Curve, Pattern (required) and Seam (optional), output Dashes.
D8_EXTRA_TEST(Sq22R3DashPatternStartsAtTheSeamOfAClosedCurve) {
  namespace bl = dino8::flow::bl;
  const NodeDef* def = Palette("Dash Pattern");
  Chk(def && def->inputs.size() == 3 && def->inputs[0].name == "Curve" && !def->inputs[0].optional && def->inputs[1].name == "Pattern" && !def->inputs[1].optional && def->inputs[2].name == "Seam" && def->inputs[2].optional &&
          def->outputs.size() == 1 && def->outputs[0].name == "Dashes",
      "Dash Pattern: Curve and Pattern are required, Seam is optional, the output is Dashes");
  const Value sq = Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 4, 0), Point3d(0, 4, 0)}, true));
  const dino8::kernel::Interval dm = sq.curve->Domain();
  struct Seg {
    double ax, ay, bx, by;
  };
  auto check = [&](bool with_seam, double seam, const std::vector<Seg>& want, const std::string& what) {
    Rig r("Dash Pattern");
    r.Feed(0, L({sq}));
    r.FeedNums(1, {2.0});
    if (with_seam) r.FeedNums(2, {seam});
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> d = x.Items(0);
      bool ok = x.node->error.empty() && d.size() == want.size();
      for (size_t i = 0; ok && i < d.size(); ++i) {
        if (d[i].kind != Kind::Curve || !d[i].curve) { ok = false; break; }
        const Point3d a = d[i].curve->PointAt(d[i].curve->Domain().min), b = d[i].curve->PointAt(d[i].curve->Domain().max);
        ok = Near(a.x, want[i].ax, 1e-9) && Near(a.y, want[i].ay, 1e-9) && Near(b.x, want[i].bx, 1e-9) && Near(b.y, want[i].by, 1e-9);
      }
      Chk(ok, w + ": the four dashes start and end where they should (got " + std::to_string(d.size()) + " dashes, error '" + x.node->error + "')");
    });
  };
  check(false, 0, {{0, 0, 2, 0}, {4, 0, 4, 2}, {4, 4, 2, 4}, {0, 4, 0, 2}}, "no seam");
  check(true, dm.min + 0.25 * (dm.max - dm.min), {{4, 0, 4, 2}, {4, 4, 2, 4}, {0, 4, 0, 2}, {0, 0, 2, 0}}, "seam at the corner (4,0)");
  check(true, dm.min, {{0, 0, 2, 0}, {4, 0, 4, 2}, {4, 4, 2, 4}, {0, 4, 0, 2}}, "seam at the start of the domain");
  {
    Rig r("Dash Pattern");
    r.Feed(0, L({sq}));
    r.FeedNums(1, {2.0});
    r.FeedNums(2, {dm.max + 1.0});
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "a seam beyond the domain is flagged with no dashes");
    Rig o("Dash Pattern");
    o.Feed(0, L({Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(4, 0, 0)}, false))}));
    o.FeedNums(1, {2.0});
    o.FeedNums(2, {0.5});
    o.Solve();
    Chk(!o.node->error.empty() && o.Out(0).ItemCount() == 0, "a seam on an open curve is flagged with no dashes");
  }
}

// D8-GH-SURFACE-0051 Box Rectangle, how flat a curve has to be: the corners (0,0,0), (1,0,0), (1,1,h), (0,1,0) lie in one plane only when h = 0. Fitting a plane z = a + b x + c y by least squares to the heights
// (0, 0, h, 0) at the corners of the unit square gives a = h/4, b = c = h/2, so the corner residuals are +-h/4: the largest distance of a corner from the best plane is h/4 (h/4 times 1/sqrt(1 + b^2 + c^2), the same to first order).
// A lift of h = 1e-4 (distance 2.5e-5, far above 1e-6) is refused as not planar; a lift of h = 4e-9 (distance 1e-9, far below 1e-6) is flat enough and gives a box of volume 1 x 2 = 2 for the height 2.
D8_EXTRA_TEST(Sq22R3BoxRectangleAcceptsOnlyPlanarCurvesWithinTheFlatnessTolerance) {
  namespace bl = dino8::flow::bl;
  auto run = [&](double h, std::string& error, int& boxes, double& volume) {
    std::vector<Point3d> pts = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, h), Point3d(0, 1, 0)};
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve(pts, true))}));
    r.Set(1, N(2.0));
    r.Solve();
    error = r.node->error;
    const std::vector<Value> b = r.Items(0);
    boxes = static_cast<int>(b.size());
    volume = b.size() == 1 && b[0].brep ? std::fabs(b[0].brep->Volume()) : -1;
  };
  std::string err;
  int boxes = 0;
  double vol = 0;
  run(1e-4, err, boxes, vol);
  Chk(err == "Box Rectangle needs a closed planar curve" && boxes == 0, "a corner 1e-4 off the plane: refused as not planar (error '" + err + "')");
  run(4e-9, err, boxes, vol);
  Chk(err.empty() && boxes == 1 && Near(vol, 2.0, 1e-6), "a corner 4e-9 off the plane is flat enough: a box of volume 2 (error '" + err + "', volume " + std::to_string(vol) + ")");
  run(0.0, err, boxes, vol);
  Chk(err.empty() && boxes == 1 && Near(vol, 2.0, 1e-9), "a flat quadrilateral: a box of volume 2");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
