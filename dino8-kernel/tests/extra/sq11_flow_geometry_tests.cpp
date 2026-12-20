// Squad "flow", wave 11: procedural textures (Checker, Gradient), Curve to Polyline and the Mesh to Points frame outputs.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves
// again. Expected values are hand-worked tables or analytic derivations written in the test (cell parity, closed-form gradients,
// the deviation of a parabola from its chord, symmetric solids whose vertex normals are radial); nothing is read from the node.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
// Each component documents itself: the palette entry carries a description of what it does and which corners it settles.
bool Documented(const std::string& type) {
  const NodeDef* d = Palette(type);
  return d && d->description.size() > 60;
}

Value Col(float r, float g, float b) { Colour c; c.r = r; c.g = g; c.b = b; return Value::ColourV(c); }

// A degree-2 Bezier curve (0,0,0) (0.5,0,0) (1,1,0): x = t, y = t^2 on t in [0,1]  (B(t) = (1-t)^2 P0 + 2t(1-t) P1 + t^2 P2).
Value Parabola() {
  ON_NurbsCurve nc(3, false, 3, 3);
  nc.MakeClampedUniformKnotVector(1.0);
  nc.SetCV(0, ON_3dPoint(0, 0, 0));
  nc.SetCV(1, ON_3dPoint(0.5, 0, 0));
  nc.SetCV(2, ON_3dPoint(1, 1, 0));
  dino8::kernel::NurbsCurve c;
  c.raw() = nc;
  return Value::Curve(c);
}

Value PolyCrv(const std::vector<ON_3dPoint>& pts) {
  ON_Polyline pl;
  for (const ON_3dPoint& p : pts) pl.Append(p);
  ON_PolylineCurve pc(pl);
  ON_NurbsCurve nc;
  pc.GetNurbForm(nc);
  dino8::kernel::NurbsCurve c;
  c.raw() = nc;
  return Value::Curve(c);
}

std::vector<ON_3dPoint> CurvePoints(const Value& v) {
  std::vector<ON_3dPoint> r;
  if (v.kind != Kind::Curve || !v.curve) return r;
  const ON_NurbsCurve& nc = v.curve->raw();
  for (int i = 0; i < nc.CVCount(); ++i) { ON_3dPoint p; nc.GetCV(i, p); r.push_back(p); }
  return r;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0438 Checker Texture: checker pattern.
// Oracle: cell parity written out by hand. Cell = floor(coordinate * Scale) per axis; Factor 1 (Color1) when i + j + k is even, 0 (Color2) when odd.
//  Scale 1: (0.5,0.5,0.5) cell (0,0,0) even 1; (1.5,0.5,0.5) (1,0,0) odd 0; (1.5,1.5,0.5) (1,1,0) even 1; (-0.5,0.5,0.5) (-1,0,0) odd 0;
//           (-0.5,-0.5,0.5) (-1,-1,0) even 1; (-0.5,-0.5,-0.5) (-1,-1,-1) odd 0; on the boundaries (1,0,0) -> cell (1,0,0) odd 0; (0,0,0) even 1;
//           (-1,0,0) -> cell (-1,0,0) odd 0; (-1e-7,0,0) -> cell -1 odd 0; (0.5,0.5,1.5) (0,0,1) odd 0; (2.5,3.5,4.5) (2,3,4) sum 9 odd 0; (2.5,3.5,5.5) sum 10 even 1.
//  Scale 2: (0.25,0.25,0) cell (0,0,0) even 1; (0.5,0,0) cell (1,0,0) odd 0.   Scale 0.5: (1.9,0,0) cell 0 even 1; (2,0,0) cell 1 odd 0.
//  Scale -1: (0.5,0.5,0.5) cell (-1,-1,-1) odd 0.   Scale 0: every point is in cell (0,0,0): Factor 1.
//  Default Scale 5: (0.1,0,0) cell 0 even 1; (0.2,0,0) cell 1 (0.2 * 5 = 1) odd 0; (0.19,0,0) cell 0 even 1.
// The Color output is Color1 for factor 1 and Color2 for factor 0 (red and blue typed here); the default colours are 0.8 grey (Color1) and 0.2 grey (Color2).
D8_EXTRA_TEST(Sq11FlowCheckerTextureCellParity) {
  Chk(InPalette("Checker Texture", "Blender Geometry", "Texture"), "Checker Texture is in the palette under Blender Geometry > Texture");
  Chk(Documented("Checker Texture"), "Checker Texture carries a description in the palette");
  struct Row { double x, y, z, scale; double fac; };
  const std::vector<Row> rows = {
      {0.5, 0.5, 0.5, 1, 1}, {1.5, 0.5, 0.5, 1, 0}, {1.5, 1.5, 0.5, 1, 1}, {-0.5, 0.5, 0.5, 1, 0}, {-0.5, -0.5, 0.5, 1, 1}, {-0.5, -0.5, -0.5, 1, 0},
      {1, 0, 0, 1, 0}, {0, 0, 0, 1, 1}, {-1, 0, 0, 1, 0}, {-1e-7, 0, 0, 1, 0}, {0.5, 0.5, 1.5, 1, 0}, {2.5, 3.5, 4.5, 1, 0}, {2.5, 3.5, 5.5, 1, 1},
      {0.25, 0.25, 0, 2, 1}, {0.5, 0, 0, 2, 0}, {1.9, 0, 0, 0.5, 1}, {2, 0, 0, 0.5, 0}, {0.5, 0.5, 0.5, -1, 0}, {7.3, -2, 9, 0, 1},
  };
  for (const Row& w : rows) {
    Rig r("Checker Texture");
    Chk(r.node != nullptr, "Checker Texture can be added to a graph");
    if (!r.node) return;
    r.Set(0, P(w.x, w.y, w.z));
    r.Set(1, N(w.scale));
    r.Set(2, Col(1, 0, 0));
    r.Set(3, Col(0, 0, 1));
    BothWays(r, "Checker (" + std::to_string(w.x) + "," + std::to_string(w.y) + "," + std::to_string(w.z) + ") scale " + std::to_string(w.scale), [&](Rig& x, const std::string& ww) {
      Chk(x.node->error.empty() && x.Items(1).size() == 1 && x.Num(1) == w.fac, ww + ": Factor " + std::to_string(w.fac) + " (got " + std::to_string(x.Num(1)) + ")");
      const Value col = x.Item(0);
      Chk(col.kind == Kind::Colour && col.colour.r == (w.fac == 1 ? 1.f : 0.f) && col.colour.b == (w.fac == 1 ? 0.f : 1.f) && col.colour.g == 0.f,
          ww + ": the Color is " + (w.fac == 1 ? "Color1 (red)" : "Color2 (blue)"));
    });
  }
  {  // default Scale 5
    const std::vector<std::pair<double, double>> d = {{0.1, 1}, {0.2, 0}, {0.19, 1}};
    for (const auto& pr : d) {
      Rig r("Checker Texture");
      r.Set(0, P(pr.first, 0, 0));
      r.Solve();
      Chk(r.Num(1) == pr.second, "default Scale 5: x = " + std::to_string(pr.first) + " gives Factor " + std::to_string(pr.second) + " (got " + std::to_string(r.Num(1)) + ")");
    }
  }
  {  // a position list gives one factor per position, alternating along a line of unit cells
    Rig r("Checker Texture");
    r.Feed(0, L({P(0.5, 0, 0), P(1.5, 0, 0), P(2.5, 0, 0), P(3.5, 0, 0), P(-0.5, 0, 0)}));
    r.Set(1, N(1));
    r.Solve();
    Chk(SameNums(r.Numbers(1), {1, 0, 1, 0, 0}, 0.0), "positions 0.5, 1.5, 2.5, 3.5, -0.5 on the X axis alternate 1 0 1 0 0, got " + Join(r.Numbers(1)));
  }
  {  // default colours: Color1 light grey 0.8 and Color2 dark grey 0.2 when nothing is typed
    Rig a("Checker Texture"), b("Checker Texture");
    a.Set(0, P(0.1, 0, 0));
    b.Set(0, P(0.2, 0, 0));
    a.Solve(); b.Solve();
    const Value ca = a.Item(0), cb = b.Item(0);
    Chk(ca.kind == Kind::Colour && ca.colour.r == 0.8f && ca.colour.g == 0.8f && ca.colour.b == 0.8f && cb.kind == Kind::Colour && cb.colour.r == 0.2f && cb.colour.g == 0.2f && cb.colour.b == 0.2f,
        "the default Color1 is 0.8 grey (cell 0) and the default Color2 is 0.2 grey (cell 1)");
  }
  {  // a Scale that is not a number counts as the default 5: x = 0.19 is cell floor(0.95) = 0 (even, Factor 1; a Scale of 6 would give cell 1), x = 0.2 is cell 1 (odd, Factor 0)
    for (double x : {0.19, 0.2}) {
      Rig r("Checker Texture");
      r.Set(0, P(x, 0, 0));
      r.Set(1, T("not a number"));
      r.Solve();
      Chk(r.node->error.empty() && r.Items(1).size() == 1 && r.Num(1) == (x < 0.195 ? 1.0 : 0.0), "a text as Scale acts as Scale 5: x = " + std::to_string(x) + " gives Factor " + std::to_string(x < 0.195 ? 1 : 0));
    }
  }
  {  // non-finite scale or position is refused
    Rig r("Checker Texture");
    r.Set(1, N(std::nan("")));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(1).ItemCount() == 0, "a NaN Scale is flagged and gives no output");
    for (int axis = 0; axis < 3; ++axis) {
      Rig q("Checker Texture");
      q.Set(0, P(axis == 0 ? INFINITY : 0, axis == 1 ? -INFINITY : 0, axis == 2 ? std::nan("") : 0));
      q.Solve();
      Chk(!q.node->error.empty() && q.Out(1).ItemCount() == 0, "a non-finite position coordinate (axis " + std::to_string(axis) + ") is flagged and gives no output");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0439 Gradient Texture: gradient pattern, seven types.
// Oracle: the closed forms of the descriptions, evaluated by hand at the points below.
//  Linear x clamped to 0..1: x=-0.5 -> 0, 0 -> 0, 0.25 -> 0.25, 1 -> 1, 1.5 -> 1.
//  Quadratic (max(x,0))^2 limited to 1: 0.5 -> 0.25, -1 -> 0, 2 -> 1, 0.1 -> 0.01.
//  Easing 3t^2 - 2t^3 of t = clamp(x): 0 -> 0, 0.25 -> 3/16 - 2/64 = 0.15625, 0.5 -> 0.5, 0.75 -> 27/16 - 54/64 = 0.84375, 1 -> 1, -1 -> 0, 2 -> 1.
//  Diagonal (x+y)/2 clamped: (0.5,1,5) -> 0.75, (2,2,0) -> 1, (-1,0,0) -> 0, (0.2,0.4,9) -> 0.3 (z is ignored).
//  Spherical 1 - |p| limited to 0..1: (0.3,0.4,0) -> 0.5 (3-4-5 triangle), (0,0,0) -> 1, (1,1,1) -> 0, (0,0,0.25) -> 0.75, (0.6,0,0.8) -> 0 (distance exactly 1).
//  Quadratic sphere (1 - |p|)^2: (0.3,0.4,0) -> 0.25, (0,0,0) -> 1, (0,0,0.75) -> 0.0625, (3,0,0) -> 0.
//  Radial atan2(y,x)/(2 pi) + 0.5: (1,0,0) -> 0.5, (0,1,0) -> 0.75, (-1,0,0) -> 1, (0,-1,0) -> 0.25, (1,1,0) -> 0.625, (-1,-1,0) -> 0.125, (0,0,5) -> 0.5, (2,0,0) -> 0.5.
D8_EXTRA_TEST(Sq11FlowGradientTextureSevenTypes) {
  Chk(InPalette("Gradient Texture", "Blender Geometry", "Texture"), "Gradient Texture is in the palette under Blender Geometry > Texture");
  Chk(Documented("Gradient Texture"), "Gradient Texture carries a description in the palette");
  struct Row { int type; double x, y, z, fac; };
  const std::vector<Row> rows = {
      {0, -0.5, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0.25, 0, 0, 0.25}, {0, 1, 0, 0, 1}, {0, 1.5, 0, 0, 1},
      {1, 0.5, 0, 0, 0.25}, {1, -1, 0, 0, 0}, {1, 2, 0, 0, 1}, {1, 0.1, 0, 0, 0.01},
      {2, 0, 0, 0, 0}, {2, 0.25, 0, 0, 0.15625}, {2, 0.5, 0, 0, 0.5}, {2, 0.75, 0, 0, 0.84375}, {2, 1, 0, 0, 1}, {2, -1, 0, 0, 0}, {2, 2, 0, 0, 1},
      {3, 0.5, 1, 5, 0.75}, {3, 2, 2, 0, 1}, {3, -1, 0, 0, 0}, {3, 0.2, 0.4, 9, 0.3},
      {4, 0.3, 0.4, 0, 0.5}, {4, 0, 0, 0, 1}, {4, 1, 1, 1, 0}, {4, 0, 0, 0.25, 0.75}, {4, 0.6, 0, 0.8, 0},
      {5, 0.3, 0.4, 0, 0.25}, {5, 0, 0, 0, 1}, {5, 0, 0, 0.75, 0.0625}, {5, 3, 0, 0, 0},
      {6, 1, 0, 0, 0.5}, {6, 0, 1, 0, 0.75}, {6, -1, 0, 0, 1}, {6, 0, -1, 0, 0.25}, {6, 1, 1, 0, 0.625}, {6, -1, -1, 0, 0.125}, {6, 0, 0, 5, 0.5}, {6, 2, 0, 0, 0.5},
  };
  for (const Row& w : rows) {
    Rig r("Gradient Texture");
    Chk(r.node != nullptr, "Gradient Texture can be added to a graph");
    if (!r.node) return;
    r.Set(0, P(w.x, w.y, w.z));
    r.Set(1, I(w.type));
    BothWays(r, "Gradient type " + std::to_string(w.type) + " at (" + std::to_string(w.x) + "," + std::to_string(w.y) + "," + std::to_string(w.z) + ")", [&](Rig& x, const std::string& ww) {
      Chk(x.node->error.empty() && x.Items(0).size() == 1 && Near(x.Num(0), w.fac, 1e-12), ww + ": Factor " + std::to_string(w.fac) + " (got " + std::to_string(x.Num(0)) + ")");
    });
  }
  {  // nothing typed: the default position is the origin, the default type Linear
    Rig r("Gradient Texture");
    r.Solve();
    Chk(r.node->error.empty() && r.Items(0).size() == 1 && r.Num(0) == 0, "with nothing typed the Linear gradient at the origin is 0");
    Rig q("Gradient Texture");
    q.Set(1, I(4));
    q.Solve();
    Chk(q.Items(0).size() == 1 && q.Num(0) == 1, "with the default position the Spherical gradient is 1 (the origin)");
  }
  {  // the default Type is Linear
    Rig r("Gradient Texture");
    r.Set(0, P(0.4, 0.9, 0));
    r.Solve();
    Chk(Near(r.Num(0), 0.4, 1e-12), "the default Type is Linear: x = 0.4 gives 0.4, got " + std::to_string(r.Num(0)));
  }
  {  // a list of positions gives one factor each
    Rig r("Gradient Texture");
    r.Feed(0, L({P(0, 0, 0), P(0.5, 0, 0), P(1, 0, 0)}));
    r.Solve();
    Chk(SameNums(r.Numbers(0), {0, 0.5, 1}, 1e-12), "three positions on the X axis give 0, 0.5, 1 for the Linear type, got " + Join(r.Numbers(0)));
  }
  for (int bad : {-1, 7}) {
    Rig r("Gradient Texture");
    r.Set(1, I(bad));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Type " + std::to_string(bad) + " is flagged and gives no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0093 Curve to Polyline: convert a curve to a polyline by angle / length tolerance.
// Oracle (parabola y = x^2 on x in [0,1], a degree-2 Bezier with x = t):
//  The perpendicular distance from the curve to the chord of the parameter interval [a,b] is largest where the tangent is parallel to the chord, which for this curve
//  is the middle t = (a+b)/2, and equals (b-a)^2 / (4 sqrt(1 + (a+b)^2)) (vertical gap (b-a)^2/4 times the cosine of the chord slope angle). Splitting by halving the
//  parameter interval until that is <= Tolerance gives a vertex list that the test builds with this closed form (and not with the node's distance code).
//  The tangent at x has direction (1, 2x), so the turn of the tangent over [a,b] is atan(2b) - atan(2a); the Angle rule halves while that exceeds Angle.
//  Max Length: on a straight line of length 10 a segment is halved while its chord exceeds Max Length: 3 -> 5 -> 2.5 gives 4 segments; 10 stays one; 9.99 gives 2.
//  Min Length 0.3 (Tolerance 1e-9): a split is made only if both halves are at least 0.3 long. Worked by hand on the parabola: [0,1] halves at 0.5 (chords 0.559 and 0.901);
//  [0,0.5] would give chord(0,0.25) = 0.2577 < 0.3, so it stays; [0.5,1] halves at 0.75 (0.4003, 0.5039); [0.5,0.75] would give 0.1881, stays; [0.75,1] would give 0.2385, stays:
//  vertices x = 0, 0.5, 0.75, 1.
//  Square polyline with corners at the knots: exactly its 5 points (4 segments) whatever the Tolerance. A straight line: 2 points.
D8_EXTRA_TEST(Sq11FlowCurveToPolylineTolerances) {
  Chk(InPalette("Curve to Polyline", "Curve", "Util"), "Curve to Polyline is in the palette under Curve > Util");
  Chk(Documented("Curve to Polyline"), "Curve to Polyline carries a description in the palette");
  auto run = [&](const Value& crv, double tol, double ang, double minl, double maxl, std::vector<ON_3dPoint>* pts, double* count, bool* ok) {
    Rig r("Curve to Polyline");
    r.Feed(0, L({crv}));
    r.Set(1, N(tol)); r.Set(2, N(ang)); r.Set(3, N(minl)); r.Set(4, N(maxl));
    r.Solve();
    if (ok) *ok = r.node->error.empty() && r.Out(0).ItemCount() == 1;
    if (pts) *pts = CurvePoints(r.Item(0));
    if (count) *count = r.Num(1);
    return r.Item(0);
  };
  auto dev = [](double a, double b) { return (b - a) * (b - a) / (4.0 * std::sqrt(1.0 + (a + b) * (a + b))); };
  auto turn = [](double a, double b) { return std::atan(2 * b) - std::atan(2 * a); };
  // closed-form recursive reference (separate from the node): halve [a,b] while `needs_split`
  std::function<void(double, double, const std::function<bool(double, double)>&, std::vector<double>&)> refine =
      [&](double a, double b, const std::function<bool(double, double)>& needs_split, std::vector<double>& xs) {
        if (needs_split(a, b)) { const double m = 0.5 * (a + b); refine(a, m, needs_split, xs); refine(m, b, needs_split, xs); }
        else xs.push_back(b);
      };
  const Value par = Parabola();
  for (double tol : {0.1, 0.01, 0.001, 0.0001}) {
    std::vector<double> xs = {0};
    refine(0, 1, [&](double a, double b) { return dev(a, b) > tol; }, xs);
    std::vector<ON_3dPoint> got; double count = -1; bool ok = false;
    run(par, tol, 0, 0, 0, &got, &count, &ok);
    Chk(ok && got.size() == xs.size() && count == static_cast<double>(xs.size()) - 1, "parabola Tolerance " + std::to_string(tol) + ": " + std::to_string(xs.size() - 1) + " segments (got " + std::to_string(got.size()) + " points, Count " + std::to_string(count) + ")");
    bool same = got.size() == xs.size();
    for (size_t i = 0; same && i < xs.size(); ++i) same = std::fabs(got[i].x - xs[i]) < 1e-12 && std::fabs(got[i].y - xs[i] * xs[i]) < 1e-12 && got[i].z == 0;
    Chk(same, "parabola Tolerance " + std::to_string(tol) + ": the vertices are the halving points, each ON the curve (y = x^2)");
    // every segment meets the tolerance (closed form) and is needed: the previous halving level would not have met it
    bool meets = true;
    for (size_t i = 0; i + 1 < got.size(); ++i) meets = meets && dev(got[i].x, got[i + 1].x) <= tol;
    Chk(meets, "parabola Tolerance " + std::to_string(tol) + ": every segment deviates at most Tolerance from the curve");
  }
  {  // a finer tolerance gives more segments (0.1 -> 0.001)
    double c1 = 0, c2 = 0;
    run(par, 0.1, 0, 0, 0, nullptr, &c1, nullptr);
    run(par, 0.001, 0, 0, 0, nullptr, &c2, nullptr);
    Chk(c2 > c1 && c1 >= 2, "negative control: Tolerance 0.001 gives more segments than 0.1 (" + std::to_string(c2) + " vs " + std::to_string(c1) + ")");
  }
  for (double ang : {0.5, 0.2}) {
    std::vector<double> xs = {0};
    refine(0, 1, [&](double a, double b) { return turn(a, b) > ang; }, xs);
    std::vector<ON_3dPoint> got; double count = -1; bool ok = false;
    run(par, 1e6, ang, 0, 0, &got, &count, &ok);
    bool same = ok && got.size() == xs.size();
    for (size_t i = 0; same && i < xs.size(); ++i) same = std::fabs(got[i].x - xs[i]) < 1e-12;
    Chk(same && count == static_cast<double>(xs.size()) - 1, "parabola Angle " + std::to_string(ang) + " (Tolerance huge): vertices x = the halving points where the tangent turn is at most Angle, " + std::to_string(xs.size() - 1) + " segments (got " + std::to_string(got.size() - 1) + ")");
  }
  {  // Angle 0 switches the rule off: a huge Tolerance then leaves one segment
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(par, 1e6, 0, 0, 0, &got, &count, &ok);
    Chk(ok && got.size() == 2 && count == 1, "negative control: Angle 0 and a huge Tolerance leave the single chord (2 points, Count 1)");
  }
  {  // Max Length on a line of length 10
    const Value line = PolyCrv({ON_3dPoint(0, 0, 0), ON_3dPoint(10, 0, 0)});
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(line, 0.01, 0, 0, 0, &got, &count, &ok);
    Chk(ok && got.size() == 2 && count == 1 && got[0].x == 0 && got[1].x == 10, "a straight line stays 2 points (Count 1) with no length limit");
    run(line, 0.01, 0, 0, 3, &got, &count, &ok);
    bool same = ok && got.size() == 5 && count == 4;
    for (size_t i = 0; same && i < 5; ++i) same = std::fabs(got[i].x - 2.5 * static_cast<double>(i)) < 1e-12 && got[i].y == 0;
    Chk(same, "Max Length 3 on the length-10 line: 3 halves to 5 then 2.5, so 4 segments at x = 0, 2.5, 5, 7.5, 10");
    run(line, 0.01, 0, 0, 10, &got, &count, &ok);
    Chk(ok && got.size() == 2, "Max Length 10 on the length-10 line: a chord equal to Max Length is not split");
    run(line, 0.01, 0, 0, 9.99, &got, &count, &ok);
    Chk(ok && got.size() == 3 && std::fabs(got[1].x - 5) < 1e-12, "Max Length 9.99 on the length-10 line: one split at 5");
  }
  {  // Max Length measures the true chord length in space: the line (0,0,0)-(3,4,12) is 13 long (3-4-12-13 box diagonal); Max Length 7 halves it once (6.5 each) at (1.5,2,6),
     // 6.5 is not above 6.5, 6.4 halves again (3.25 each, 4 segments); an x-only or xy-only measure (3 or 5) would leave a single segment at 7 and 6.4
    const Value diag = PolyCrv({ON_3dPoint(0, 0, 0), ON_3dPoint(3, 4, 12)});
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(diag, 0.01, 0, 0, 7, &got, &count, &ok);
    Chk(ok && got.size() == 3 && count == 2 && got[1].DistanceTo(ON_3dPoint(1.5, 2, 6)) < 1e-12, "Max Length 7 on the 13-long space diagonal: one split at (1.5, 2, 6)");
    run(diag, 0.01, 0, 0, 6.5, &got, &count, &ok);
    Chk(ok && got.size() == 3, "Max Length 6.5: halves of exactly 6.5 are not split again");
    run(diag, 0.01, 0, 0, 6.4, &got, &count, &ok);
    Chk(ok && got.size() == 5 && count == 4 && got[1].DistanceTo(ON_3dPoint(0.75, 1, 3)) < 1e-12, "Max Length 6.4: four segments, the first vertex at (0.75, 1, 3)");
  }
  {  // Min Length
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(par, 1e-9, 0, 0.3, 0, &got, &count, &ok);
    bool same = ok && got.size() == 4 && count == 3;
    const double want[4] = {0, 0.5, 0.75, 1};
    for (size_t i = 0; same && i < 4; ++i) same = std::fabs(got[i].x - want[i]) < 1e-12;
    Chk(same, "Min Length 0.3 with a tiny Tolerance: vertices x = 0, 0.5, 0.75, 1 (a split is made only when both halves are at least 0.3 long), got " + std::to_string(got.size()) + " points");
    run(par, 1e-5, 0, 0, 0, &got, &count, &ok);
    Chk(ok && count > 30, "negative control: without Min Length the same tiny Tolerance gives many segments (" + std::to_string(count) + ")");
  }
  {  // quarter points matter: the cubic y = x^3 - x on x in [-1,1] has the chord y = 0 and passes through (0,0) at the middle, but is 0.375 off it at x = -0.5 and 0.5
     // (Bezier control points (-1,0) (-1/3,4/3) (1/3,-4/3) (1,0): y = 8u^3 - 12u^2 + 4u with x = 2u - 1).
    ON_NurbsCurve nc(3, false, 4, 4);
    nc.MakeClampedUniformKnotVector(1.0);
    nc.SetCV(0, ON_3dPoint(-1, 0, 0)); nc.SetCV(1, ON_3dPoint(-1.0 / 3.0, 4.0 / 3.0, 0)); nc.SetCV(2, ON_3dPoint(1.0 / 3.0, -4.0 / 3.0, 0)); nc.SetCV(3, ON_3dPoint(1, 0, 0));
    dino8::kernel::NurbsCurve cc;
    cc.raw() = nc;
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(Value::Curve(cc), 0.1, 0, 0, 0, &got, &count, &ok);
    bool on = ok && got.size() >= 3;
    for (const ON_3dPoint& p : got) on = on && std::fabs(p.y - (p.x * p.x * p.x - p.x)) < 1e-12;
    Chk(on && count >= 2 && count == static_cast<double>(got.size()) - 1, "the S-shaped cubic at Tolerance 0.1 is split although its middle lies on the chord (" + std::to_string(count) + " segments), every vertex satisfies y = x^3 - x");
    run(Value::Curve(cc), 10, 0, 0, 0, &got, &count, &ok);
    Chk(ok && got.size() == 2 && count == 1, "negative control: a Tolerance of 10 leaves the single chord of the cubic");
  }
  {  // a curve in space: P(t) = (t, t^2, t) is the Bezier with control points (0,0,0) (0.5,0,0.5) (1,1,1). Chord of [a,b]: direction (1, a+b, 1); the curve point at
     // the middle m is below the chord midpoint by (0, (b-a)^2/4, 0), so the distance to the chord is (b-a)^2/4 x sin(angle to the y axis) = (b-a)^2/4 x sqrt(2 / (2 + (a+b)^2)).
    ON_NurbsCurve nc(3, false, 3, 3);
    nc.MakeClampedUniformKnotVector(1.0);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(0.5, 0, 0.5)); nc.SetCV(2, ON_3dPoint(1, 1, 1));
    dino8::kernel::NurbsCurve cc;
    cc.raw() = nc;
    auto dev3 = [](double a, double b) { return (b - a) * (b - a) / 4.0 * std::sqrt(2.0 / (2.0 + (a + b) * (a + b))); };
    for (double tol : {0.01, 0.001}) {
      std::vector<double> xs = {0};
      refine(0, 1, [&](double a, double b) { return dev3(a, b) > tol; }, xs);
      std::vector<ON_3dPoint> got; double count = -1; bool ok = false;
      run(Value::Curve(cc), tol, 0, 0, 0, &got, &count, &ok);
      bool same = ok && got.size() == xs.size() && xs.size() > 3;
      for (size_t i = 0; same && i < xs.size(); ++i) same = std::fabs(got[i].x - xs[i]) < 1e-12 && std::fabs(got[i].y - xs[i] * xs[i]) < 1e-12 && std::fabs(got[i].z - xs[i]) < 1e-12;
      Chk(same && count == static_cast<double>(xs.size()) - 1, "space curve (t, t^2, t) Tolerance " + std::to_string(tol) + ": the vertices are the halving points of the 3-D chord distance, " + std::to_string(xs.size() - 1) + " segments (got " + std::to_string(got.size() - 1) + ")");
    }
  }
  {  // the three-quarter sample: y = 16 u (u - 1/4) (u - 1/2) (u - 1) with x = u is a degree-4 Bezier that lies on the chord y = 0 at u = 0, 1/4, 1/2, 1 and is -0.375 at u = 3/4
     // (16 x (3/4)(1/2)(1/4)(-1/4) = -3/8). Power coefficients a = 16 [0, -1/8, 7/8, -7/4, 1]; Bezier ordinates b_i = sum over k <= i of C(i,k) / C(4,k) a_k.
    const double a[5] = {0, -2, 14, -28, 16};
    auto binom = [](int n, int k) { double r = 1; for (int j = 1; j <= k; ++j) r = r * (n - k + j) / j; return r; };
    ON_NurbsCurve nc(3, false, 5, 5);
    nc.MakeClampedUniformKnotVector(1.0);
    for (int i = 0; i < 5; ++i) {
      double b = 0;
      for (int k = 0; k <= i; ++k) b += binom(i, k) / binom(4, k) * a[k];
      nc.SetCV(i, ON_3dPoint(i / 4.0, b, 0));
    }
    dino8::kernel::NurbsCurve cc;
    cc.raw() = nc;
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(Value::Curve(cc), 0.3, 0, 0, 0, &got, &count, &ok);
    bool on = ok && got.size() >= 3;
    for (const ON_3dPoint& p : got) on = on && std::fabs(p.y - 16 * p.x * (p.x - 0.25) * (p.x - 0.5) * (p.x - 1)) < 1e-9;
    Chk(on && count >= 2, "the quartic that is on its chord at 1/4 and 1/2 but 0.375 off it at 3/4 is split at Tolerance 0.3 (" + std::to_string(count) + " segments), every vertex satisfies the quartic");
    run(Value::Curve(cc), 0.4, 0, 0, 0, &got, &count, &ok);
    Chk(ok && got.size() == 2 && count == 1, "negative control: Tolerance 0.4 is above the 0.375 offset, so the single chord stays");
  }
  {  // a line traversed with zero speed at its start: P(t) = t^2 (1,1,0) (Bezier (0,0,0) (0,0,0) (1,1,0)); the tangent direction never turns, so Angle 1 splits nothing
    ON_NurbsCurve nc(3, false, 3, 3);
    nc.MakeClampedUniformKnotVector(1.0);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(0, 0, 0)); nc.SetCV(2, ON_3dPoint(1, 1, 0));
    dino8::kernel::NurbsCurve cc;
    cc.raw() = nc;
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(Value::Curve(cc), 1e6, 1.0, 0, 0, &got, &count, &ok);
    Chk(ok && got.size() == 2 && count == 1 && got[1].x == 1 && got[1].y == 1, "a straight line with a standstill at the start: Angle 1 leaves one segment");
  }
  {  // a curve whose first span is a single point (four equal control points, then (1,0,0)) has no tangent there; the second span runs along +x. No tangent turns anywhere,
     // so Angle 0.5 leaves exactly one segment per span: 3 vertices from (0,0,0) to (1,0,0), all on the x axis.
    ON_NurbsCurve nc(3, false, 4, 5);
    nc.MakeClampedUniformKnotVector(1.0);
    for (int i = 0; i < 4; ++i) nc.SetCV(i, ON_3dPoint(0, 0, 0));
    nc.SetCV(4, ON_3dPoint(1, 0, 0));
    dino8::kernel::NurbsCurve cc;
    cc.raw() = nc;
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(Value::Curve(cc), 1e6, 0.5, 0, 0, &got, &count, &ok);
    bool on_axis = ok && got.size() == 3;
    for (size_t i = 0; on_axis && i < got.size(); ++i) on_axis = got[i].y == 0 && got[i].z == 0 && got[i].x >= 0 && got[i].x <= 1;
    Chk(on_axis && count == 2 && got.front().DistanceTo(ON_3dPoint(0, 0, 0)) < 1e-12 && got.back().DistanceTo(ON_3dPoint(1, 0, 0)) < 1e-12, "a curve with a point-like first span: one segment per span at Angle 0.5 (Count 2), got " + std::to_string(count));
  }
  {  // a fold: x(t) = (t - 1/3)^2 along the x axis (Bezier abscissae 1/9, -2/9, 4/9) turns back at t = 1/3, which is never a halving point, so each level of halving leaves exactly
     // one interval around the fold (tangent turn pi > 0.5): the 24 halvings allowed give 24 outer segments and the one innermost: 25 segments, from x = 1/9 to x = 4/9.
    ON_NurbsCurve nc(3, false, 3, 3);
    nc.MakeClampedUniformKnotVector(1.0);
    nc.SetCV(0, ON_3dPoint(1.0 / 9.0, 0, 0)); nc.SetCV(1, ON_3dPoint(-2.0 / 9.0, 0, 0)); nc.SetCV(2, ON_3dPoint(4.0 / 9.0, 0, 0));
    dino8::kernel::NurbsCurve cc;
    cc.raw() = nc;
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(Value::Curve(cc), 1e6, 0.5, 0, 0, &got, &count, &ok);
    Chk(ok && count == 25 && got.size() == 26 && std::fabs(got.front().x - 1.0 / 9.0) < 1e-12 && std::fabs(got.back().x - 4.0 / 9.0) < 1e-12, "the folded curve at Angle 0.5 gives exactly 25 segments (at most 24 halvings of a span), got " + std::to_string(count));
    run(Value::Curve(cc), 1e6, 0, 0, 0, &got, &count, &ok);
    Chk(ok && count == 1, "negative control: Angle 0 leaves the folded curve as one chord");
  }
  {  // the segment limit: 100001 collinear points are 100000 segments (allowed), one more point is 100001 segments (refused); a parabola needing 2^18 or so segments is refused
    std::vector<ON_3dPoint> pl;
    for (int i = 0; i <= 100000; ++i) pl.push_back(ON_3dPoint(i, 0, 0));
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(PolyCrv(pl), 0.5, 0, 0, 0, &got, &count, &ok);
    Chk(ok && count == 100000 && got.size() == 100001, "a polyline of exactly 100000 segments is accepted");
    pl.push_back(ON_3dPoint(100001, 0, 0));
    run(PolyCrv(pl), 0.5, 0, 0, 0, &got, &count, &ok);
    Chk(!ok, "a polyline of 100001 segments is flagged and gives no output");
    std::vector<double> xs = {0};
    refine(0, 1, [&](double a, double b) { return dev(a, b) > 1e-9; }, xs);
    run(par, 1e-9, 0, 0, 0, &got, &count, &ok);
    Chk(xs.size() > 10000 && xs.size() < 100000 && ok && count == static_cast<double>(xs.size()) - 1, "a Tolerance of 1e-9 on the parabola needs " + std::to_string(xs.size() - 1) + " segments (below the limit) and gives them");
    xs = {0};
    refine(0, 1, [&](double a, double b) { return dev(a, b) > 1e-11; }, xs);
    run(par, 1e-11, 0, 0, 0, &got, &count, &ok);
    Chk(xs.size() > 100001 && !ok, "a Tolerance of 1e-11 on the parabola needs " + std::to_string(xs.size() - 1) + " segments (above the limit): flagged, no output");
  }
  {  // an open polyline of three segments (knots 0,1,2,3 are not all halving points of the domain) keeps exactly its four corners
    std::vector<ON_3dPoint> pl = {ON_3dPoint(0, 0, 0), ON_3dPoint(4, 0, 0), ON_3dPoint(4, 3, 0), ON_3dPoint(0, 3, 0)};
    for (double tol : {0.5, 0.0001}) {
      std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
      run(PolyCrv(pl), tol, 0, 0, 0, &got, &count, &ok);
      bool same = ok && got.size() == 4 && count == 3;
      for (size_t i = 0; same && i < 4; ++i) same = got[i].DistanceTo(pl[i]) < 1e-12;
      Chk(same, "the open 4-point polyline keeps exactly its 4 corners (3 segments) at Tolerance " + std::to_string(tol) + " (got " + std::to_string(got.size()) + " points)");
    }
  }
  {  // polyline curves are split at their vertices only
    std::vector<ON_3dPoint> sq = {ON_3dPoint(0, 0, 0), ON_3dPoint(4, 0, 0), ON_3dPoint(4, 3, 0), ON_3dPoint(0, 3, 0), ON_3dPoint(0, 0, 0)};
    for (double tol : {0.5, 0.0001}) {
      std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
      run(PolyCrv(sq), tol, 0, 0, 0, &got, &count, &ok);
      bool same = ok && got.size() == 5 && count == 4;
      for (size_t i = 0; same && i < 5; ++i) same = got[i].DistanceTo(sq[i]) < 1e-12;
      Chk(same, "the closed rectangle polyline keeps exactly its 5 points (4 segments) at Tolerance " + std::to_string(tol));
    }
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    const Value out = run(PolyCrv({ON_3dPoint(0, 0, 0), ON_3dPoint(1, 0, 0), ON_3dPoint(1, 1, 0)}), 0.01, 0, 0, 0, &got, &count, &ok);
    Chk(ok && got.size() == 3 && count == 2, "an open 3-point polyline keeps its 3 points (corner at the knot)");
    Chk(out.kind == Kind::Curve && out.curve && out.curve->raw().Degree() == 1, "the result is a degree-1 (polyline) curve");
  }
  {  // a circle: vertices on the circle, closed, at least one segment per quarter
    ON_Circle circ(ON_Plane(ON_3dPoint(1, 2, 0), ON_3dVector(0, 0, 1)), 3.0);
    ON_NurbsCurve nc;
    circ.GetNurbForm(nc);
    dino8::kernel::NurbsCurve c;
    c.raw() = nc;
    std::vector<ON_3dPoint> got; double count = 0; bool ok = false;
    run(Value::Curve(c), 0.05, 0, 0, 0, &got, &count, &ok);
    bool on = ok && got.size() >= 5;
    for (const ON_3dPoint& p : got) on = on && std::fabs(std::hypot(p.x - 1, p.y - 2) - 3.0) < 1e-9 && std::fabs(p.z) < 1e-12;
    Chk(on, "circle radius 3: every vertex lies on the circle (" + std::to_string(got.size()) + " points)");
    Chk(ok && got.size() >= 5 && got.front().DistanceTo(got.back()) < 1e-9 && count == static_cast<double>(got.size()) - 1, "the circle's polyline is closed (last point = first) and Count = points - 1");
    std::vector<ON_3dPoint> got2; double count2 = 0;
    run(Value::Curve(c), 0.005, 0, 0, 0, &got2, &count2, nullptr);
    Chk(count2 > count, "negative control: a tenth of the Tolerance gives more segments on the circle");
  }
  {  // refusals
    struct Bad { double tol, ang, minl, maxl; const char* why; };
    const Bad bads[] = {{0, 0, 0, 0, "Tolerance 0"}, {-1, 0, 0, 0, "a negative Tolerance"}, {0.01, -0.1, 0, 0, "a negative Angle"}, {0.01, 0, -1, 0, "a negative Min Length"}, {0.01, 0, 0, -1, "a negative Max Length"}};
    for (const Bad& b : bads) {
      bool ok = true;
      run(par, b.tol, b.ang, b.minl, b.maxl, nullptr, nullptr, &ok);
      Chk(!ok, std::string("Curve to Polyline flags ") + b.why + " and gives no output");
    }
    {  // a straight line has zero deviation, so only the rule itself can refuse Tolerance 0 and a negative Tolerance
      const Value line = PolyCrv({ON_3dPoint(0, 0, 0), ON_3dPoint(10, 0, 0)});
      bool ok = true;
      run(line, 0, 0, 0, 0, nullptr, nullptr, &ok);
      Chk(!ok, "Tolerance 0 is flagged even when the curve is a straight line");
      run(line, -0.5, 0, 0, 0, nullptr, nullptr, &ok);
      Chk(!ok, "a negative Tolerance is flagged even when the curve is a straight line");
      run(line, 0.01, 0, -0.5, 0, nullptr, nullptr, &ok);
      Chk(!ok, "a negative Min Length is flagged even when the curve is a straight line");
    }
    Rig r("Curve to Polyline");
    r.Set(0, N(3));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "something that is not a curve is flagged");
  }
  {  // settings survive save and reload
    Rig r("Curve to Polyline");
    r.Feed(0, L({par}));
    r.Set(1, N(0.01));
    BothWays(r, "Curve to Polyline reload", [&](Rig& x, const std::string& w) {
      std::vector<double> xs = {0};
      refine(0, 1, [&](double a, double b) { return dev(a, b) > 0.01; }, xs);
      Chk(x.Num(1) == static_cast<double>(xs.size()) - 1, w + ": Tolerance 0.01 gives " + std::to_string(xs.size() - 1) + " segments");
    });
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
