// Squad "flow", wave 13: the measuring nodes (Plane.Normal, Vector Length, Curve Length, Area). Each test builds a real Flow graph, solves
// it headlessly, saves it to .dflow text and reloads it. Expected values are closed forms derived in the comment above each test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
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
const double kPi13 = 3.14159265358979323846;

// Adds a generator node in front of input 0 of the node under test: its typed inputs are `vals` (port order), its output 0 is wired in.
Node* Generator(Rig& r, const char* type, const std::vector<Value>& vals, int out_port = 0) {
  Node* g = r.g.Add(type, -300.f, 0.f);
  for (size_t i = 0; g && i < vals.size(); ++i) {
    g->inputs[i].user_value = vals[i];
    g->inputs[i].has_user_value = true;
  }
  if (g) r.g.Connect(g->id, out_port, r.node->id, 0);
  return g;
}
double Len(const char* type, const std::vector<Value>& vals) {
  Rig r("Curve Length");
  if (!r.node || !Generator(r, type, vals)) return std::nan("");
  r.Solve();
  return r.Num(0);
}
Value Pl(double ox, double oy, double oz, Vector3d x, Vector3d y) {
  Plane p;
  p.origin = Point3d(ox, oy, oz);
  p.x = x;
  p.y = y;
  return Value::PlaneV(p);
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1689 Plane.Normal: the normal of a plane.
// Clauses: (1) the output is the unit vector along x cross y: world XY -> (0,0,1); axes X and -Y -> (0,0,-1); axes Z and X -> (0,1,0); axes (1,0,0) and (0,s,s), s = 1/sqrt 2, -> (0,-s,s);
// (2) the lengths of the axes do not matter: axes (2,0,0) and (0,3,0) -> (0,0,1); (3) the origin does not matter; (4) the axes need not be perpendicular: X and (1,1,0) -> (0,0,1);
// (5) parallel axes (or a zero axis) have no normal: flagged, no output; (6) the node inverts the "Plane Normal" component (origin + normal -> plane): normals (1,2,2) -> (1/3,2/3,2/3), (0,0,-5) -> (0,0,-1), (-3,4,0) -> (-0.6,0.8,0) (hand: lengths 3 and 5); (7) a list of planes gives a list of normals in order; (8) .dflow save.
D8_EXTRA_TEST(Sq13FlowPlaneNormalIsTheUnitCrossProduct) {
  Chk(InPalette("Plane.Normal", "Vector", "Plane"), "Plane.Normal is in the palette under Vector > Plane");
  Chk(Documented("Plane.Normal"), "Plane.Normal carries a description in the palette");
  const double s = 1.0 / std::sqrt(2.0);
  struct Row { const char* name; Value plane; double nx, ny, nz; };
  const Row rows[] = {
      {"world XY", Pl(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0)), 0, 0, 1},
      {"X and -Y", Pl(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, -1, 0)), 0, 0, -1},
      {"Z and X", Pl(0, 0, 0, Vector3d(0, 0, 1), Vector3d(1, 0, 0)), 0, 1, 0},
      {"Y and Z", Pl(0, 0, 0, Vector3d(0, 1, 0), Vector3d(0, 0, 1)), 1, 0, 0},
      {"tilted", Pl(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, s, s)), 0, -s, s},
      {"long axes", Pl(0, 0, 0, Vector3d(2, 0, 0), Vector3d(0, 3, 0)), 0, 0, 1},
      {"tiny axes", Pl(0, 0, 0, Vector3d(1e-4, 0, 0), Vector3d(0, 2e-4, 0)), 0, 0, 1},
      {"very tiny axes", Pl(0, 0, 0, Vector3d(1e-5, 0, 0), Vector3d(0, 1e-5, 0)), 0, 0, 1},
      {"cross product 2e-12", Pl(0, 0, 0, Vector3d(2e-12, 0, 0), Vector3d(0, 1, 0)), 0, 0, 1},
      {"moved origin", Pl(10, -20, 30, Vector3d(1, 0, 0), Vector3d(0, 1, 0)), 0, 0, 1},
      {"oblique axes", Pl(0, 0, 0, Vector3d(1, 0, 0), Vector3d(1, 1, 0)), 0, 0, 1},
      {"oblique reversed", Pl(0, 0, 0, Vector3d(1, 1, 0), Vector3d(1, 0, 0)), 0, 0, -1},
  };
  for (const Row& w : rows) {
    Rig r("Plane.Normal");
    if (!r.node) { Chk(false, "Plane.Normal can be added to a graph"); return; }
    r.Set(0, w.plane);
    BothWays(r, std::string("Plane.Normal ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Vector && Near(v.point.x, w.nx, 1e-12) && Near(v.point.y, w.ny, 1e-12) && Near(v.point.z, w.nz, 1e-12),
          what + ": normal (" + std::to_string(w.nx) + ", " + std::to_string(w.ny) + ", " + std::to_string(w.nz) + ") (got " + std::to_string(v.point.x) + ", " + std::to_string(v.point.y) + ", " + std::to_string(v.point.z) + ")");
    });
  }
  // parallel and zero axes
  {
    Rig p("Plane.Normal");
    p.Set(0, Pl(0, 0, 0, Vector3d(1, 0, 0), Vector3d(2, 0, 0)));
    p.Solve();
    Chk(!p.node->error.empty() && p.Out(0).ItemCount() == 0, "parallel axes: flagged, no normal");
    Rig z("Plane.Normal");
    z.Set(0, Pl(0, 0, 0, Vector3d(0, 0, 0), Vector3d(0, 1, 0)));
    z.Solve();
    Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "a zero axis: flagged, no normal");
    Rig bnd("Plane.Normal");   // a cross product of exactly 1e-12 is too short
    bnd.Set(0, Pl(0, 0, 0, Vector3d(1e-12, 0, 0), Vector3d(0, 1, 0)));
    bnd.Solve();
    Chk(!bnd.node->error.empty() && bnd.Out(0).ItemCount() == 0, "axes whose cross product is exactly 1e-12 have no normal: flagged");
    Rig o("Plane.Normal");
    o.Set(0, Pl(0, 0, 0, Vector3d(1, 0, 0), Vector3d(-3, 0, 0)));
    o.Solve();
    Chk(!o.node->error.empty() && o.Out(0).ItemCount() == 0, "opposite axes: flagged, no normal");
  }
  // inverse of the Plane Normal component
  struct Nrm { double x, y, z, ex, ey, ez; };
  const Nrm ns[] = {{1, 2, 2, 1.0 / 3, 2.0 / 3, 2.0 / 3}, {0, 0, -5, 0, 0, -1}, {-3, 4, 0, -0.6, 0.8, 0}, {0, 7, 0, 0, 1, 0}, {2, 0, 0, 1, 0, 0}};
  for (const Nrm& n : ns) {
    Rig r("Plane.Normal");
    Node* g = r.g.Add("Plane Normal", -300, 0);
    g->inputs[0].user_value = P(1, 2, 3); g->inputs[0].has_user_value = true;
    g->inputs[1].user_value = V(n.x, n.y, n.z); g->inputs[1].has_user_value = true;
    r.g.Connect(g->id, 0, r.node->id, 0);
    r.Solve();
    const Value v = r.Item(0);
    Chk(v.kind == Kind::Vector && Near(v.point.x, n.ex, 1e-12) && Near(v.point.y, n.ey, 1e-12) && Near(v.point.z, n.ez, 1e-12),
        "the normal of the plane made from normal " + Join({n.x, n.y, n.z}) + " is its unit vector (got " + Join({v.point.x, v.point.y, v.point.z}) + ")");
  }
  // lists
  {
    Rig r("Plane.Normal");
    r.FeedList(0, {rows[0].plane, rows[1].plane, rows[2].plane});
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    Chk(out.size() == 3 && Near(out[0].point.z, 1) && Near(out[1].point.z, -1) && Near(out[2].point.y, 1), "a list of planes gives a list of normals in order");
  }
  // the default plane is the world XY plane
  {
    Rig r("Plane.Normal");
    r.Solve();
    Chk(Near(r.Item(0).point.z, 1) && Near(r.Item(0).point.x, 0), "with nothing connected the plane is the world XY plane: normal (0,0,1)");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1674 Vector.Length: the length of a vector (Flow component Vector Length).
// Clauses: (1) the length is sqrt(x^2 + y^2 + z^2): (3,4,12) -> 13, (1,2,2) -> 3, (-3,-4,0) -> 5, (0,0,0) -> 0, (0,0,-7) -> 7, (1,1,1) -> sqrt 3, (1e-9,0,0) -> 1e-9, (1e6, 2e6, 2e6) -> 3e6, a vector scaled by k has |k| times the length (k = -2.5);
// (2) a list of vectors gives a list of lengths, in order; a single typed vector is broadcast against a list of other inputs only through the list rule (one length per vector); (3) the output is a number; (4) .dflow save.
// Tolerance 1e-12 relative (absolute 1e-12 x max(1, length)).
D8_EXTRA_TEST(Sq13FlowVectorLengthIsEuclidean) {
  Chk(InPalette("Vector Length", "Vector", "Vector"), "Vector Length is in the palette under Vector > Vector");
  Chk(Documented("Vector Length"), "Vector Length carries a description in the palette");
  struct Row { double x, y, z, len; };
  const Row rows[] = {{3, 4, 12, 13}, {1, 2, 2, 3}, {-3, -4, 0, 5}, {0, 0, 0, 0}, {0, 0, -7, 7}, {1, 1, 1, std::sqrt(3.0)}, {1e-9, 0, 0, 1e-9}, {1e6, 2e6, 2e6, 3e6},
                      {-7.5, 10, 0, 12.5}, {0, 6, 8, 10}, {2, 3, 6, 7}, {0.5, 0, 0, 0.5}, {-9, -12, 20, 25}, {5, -12, 0, 13}};
  Rig r("Vector Length");
  if (!r.node) { Chk(false, "Vector Length can be added to a graph"); return; }
  std::vector<Value> vs;
  for (const Row& w : rows) vs.push_back(V(w.x, w.y, w.z));
  r.FeedList(0, vs);
  BothWays(r, "Vector Length table", [&](Rig& x, const std::string& w) {
    const std::vector<Value> out = x.Items(0);
    Chk(out.size() == sizeof rows / sizeof rows[0], w + ": one length per vector (" + std::to_string(out.size()) + ")");
    for (size_t i = 0; i < out.size() && i < sizeof rows / sizeof rows[0]; ++i)
      Chk(out[i].kind == Kind::Number && Near(out[i].num, rows[i].len, 1e-12 * std::max(1.0, rows[i].len)), w + ": row " + std::to_string(i) + " length " + std::to_string(rows[i].len) + " (got " + std::to_string(out[i].num) + ")");
  });
  // scaling: |k v| = |k| |v|
  Rig k("Vector Length");
  k.Set(0, V(-2.5 * 3, -2.5 * 4, -2.5 * 12));
  BothWays(k, "Vector Length scaled", [&](Rig& x, const std::string& w) { Chk(Near(x.Num(0), 2.5 * 13, 1e-12), w + ": |-2.5 (3,4,12)| = 32.5 (got " + std::to_string(x.Num(0)) + ")"); });
  // a point is read as the vector from the origin
  Rig p("Vector Length");
  p.Set(0, P(0, 3, 4));
  p.Solve();
  Chk(Near(p.Num(0), 5, 1e-12), "a point (0,3,4) is read as the vector from the origin: 5");
  // negative control: the length is not the sum of the components or the largest one
  Chk(std::fabs(13.0 - (3 + 4 + 12)) > 1 && std::fabs(13.0 - 12) > 0.5, "negative control: 13 is neither the sum 19 nor the largest component 12");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1586 Curve.Length: the length of a curve (Flow component Curve Length).
// Clauses (closed forms, tolerance 1e-9 relative): (1) Line from (1,2,3) to (4,6,15): sqrt(9+16+144) = 13; (2) Circle radius r in any plane: 2 pi r (r = 5 and 0.25); a circle in a tilted plane has the same length;
// (3) Rectangle 4 x 7: 22; (4) open Polyline (0,0,0),(3,0,0),(3,4,0),(3,4,12): 3 + 4 + 12 = 19, and closed it adds the closing segment sqrt(9+16+144) = 13: 32; (5) Arc 3Pt through (1,0,0), (cos 45, sin 45, 0), (0,1,0): quarter circle pi/2,
// and through (1,0,0), (0,1,0), (-1,0,0): half circle pi; (6) a quadratic Bezier with controls (0,0,0), (1/2,0,0), (1,1,0) is the parabola y = x^2 on [0,1]: arc length sqrt(5)/2 + asinh(2)/4 (the antiderivative of sqrt(1 + 4x^2)); (7) a list of curves gives a list of lengths; (8) .dflow save.
D8_EXTRA_TEST(Sq13FlowCurveLengthClosedForms) {
  Chk(InPalette("Curve Length", "Curve", "Analysis"), "Curve Length is in the palette under Curve > Analysis");
  Chk(Documented("Curve Length"), "Curve Length carries a description in the palette");
  auto near_rel = [](double a, double b) { return std::fabs(a - b) <= 1e-9 * std::max(1.0, std::fabs(b)); };
  const double s = 1.0 / std::sqrt(2.0);
  const Value xy = Pl(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0));
  const Value tilted = Pl(1, 2, 3, Vector3d(1, 0, 0), Vector3d(0, s, s));
  struct Case { const char* name; double got, want; };
  const Case cases[] = {
      {"line 13", Len("Line", {P(1, 2, 3), P(4, 6, 15)}), 13.0},
      {"line reversed", Len("Line", {P(4, 6, 15), P(1, 2, 3)}), 13.0},
      {"circle r5", Len("Circle", {xy, N(5)}), 2 * kPi13 * 5},
      {"circle r0.25", Len("Circle", {xy, N(0.25)}), 2 * kPi13 * 0.25},
      {"circle tilted", Len("Circle", {tilted, N(5)}), 2 * kPi13 * 5},
      {"rectangle 4x7", Len("Rectangle", {xy, N(4), N(7)}), 22.0},
      {"rectangle tilted", Len("Rectangle", {tilted, N(4), N(7)}), 22.0},
      {"arc quarter", Len("Arc 3Pt", {P(1, 0, 0), P(s, s, 0), P(0, 1, 0)}), kPi13 / 2},
      {"arc half", Len("Arc 3Pt", {P(1, 0, 0), P(0, 1, 0), P(-1, 0, 0)}), kPi13},
      {"arc half radius 3", Len("Arc 3Pt", {P(3, 0, 0), P(0, 3, 0), P(-3, 0, 0)}), 3 * kPi13},
  };
  for (const Case& c : cases) Chk(near_rel(c.got, c.want), std::string("Curve Length of ") + c.name + ": want " + std::to_string(c.want) + " got " + std::to_string(c.got));
  // polyline, open and closed
  {
    const std::vector<Value> pts = {P(0, 0, 0), P(3, 0, 0), P(3, 4, 0), P(3, 4, 12)};
    Rig o("Curve Length");
    Node* g = o.g.Add("Polyline", -300, 0);
    Node* src = o.g.Add(SourceName(), -500, 0);
    src->text = "k" + std::to_string(NextKey());
    Sources()[src->text] = L(pts);
    o.g.Connect(src->id, 0, g->id, 0);
    o.g.Connect(g->id, 0, o.node->id, 0);
    BothWays(o, "Curve Length open polyline", [&](Rig& x, const std::string& w) { Chk(near_rel(x.Num(0), 19.0), w + ": 3 + 4 + 12 = 19 (got " + std::to_string(x.Num(0)) + ")"); });
    g->inputs[1].user_value = B(true); g->inputs[1].has_user_value = true;
    BothWays(o, "Curve Length closed polyline", [&](Rig& x, const std::string& w) { Chk(near_rel(x.Num(0), 32.0), w + ": 19 + 13 = 32 (got " + std::to_string(x.Num(0)) + ")"); });
  }
  // parabola
  {
    Rig r("Curve Length");
    Node* g = r.g.Add("Quadratic Bezier", -300, 0);
    for (size_t i = 0; i < g->inputs.size(); ++i) {
      const std::string& nm = g->def->inputs[i].name;
      if (nm == "Start") { g->inputs[i].user_value = P(0, 0, 0); g->inputs[i].has_user_value = true; }
      if (nm == "Middle") { g->inputs[i].user_value = P(0.5, 0, 0); g->inputs[i].has_user_value = true; }
      if (nm == "End") { g->inputs[i].user_value = P(1, 1, 0); g->inputs[i].has_user_value = true; }
      if (nm == "Resolution") { g->inputs[i].user_value = I(2000); g->inputs[i].has_user_value = true; }
    }
    r.g.Connect(g->id, 0, r.node->id, 0);
    r.Solve();
    const double want = std::sqrt(5.0) / 2 + std::asinh(2.0) / 4;
    // the Blender curve is a polyline of Resolution segments: its length is below the parabola's by O(1/Resolution^2)
    Chk(std::fabs(r.Num(0) - want) < 2e-6, "parabola length sqrt5/2 + asinh(2)/4 = " + std::to_string(want) + " within the polyline error (got " + std::to_string(r.Num(0)) + ")");
    Chk(r.Num(0) <= want && r.Num(0) > std::sqrt(2.0) + 0.05, "the parabola is longer than its chord sqrt 2 and the polyline is not longer than the curve");
  }
  // list
  {
    Rig q("Curve Length");
    Node* ln = q.g.Add("Line", -300, 0);
    ln->inputs[0].user_value = P(0, 0, 0); ln->inputs[0].has_user_value = true;
    Node* ends = q.g.Add(SourceName(), -500, 0);
    ends->text = "k" + std::to_string(NextKey());
    Sources()[ends->text] = L({P(3, 4, 0), P(0, 0, 9), P(1, 2, 2)});
    q.g.Connect(ends->id, 0, ln->id, 1);
    q.g.Connect(ln->id, 0, q.node->id, 0);
    BothWays(q, "Curve Length list", [&](Rig& x, const std::string& w) {
      Chk(SameNums(x.Numbers(0), {5, 9, 3}, 1e-9), w + ": three lines of length 5, 9, 3 (got " + Join(x.Numbers(0)) + ")");
    });
  }
  // nothing connected: length 0
  {
    Rig e("Curve Length");
    e.Solve();
    Chk(e.Items(0).size() == 1 && e.Num(0) == 0.0, "nothing connected gives length 0");
  }
  // negative controls: the polyline is not the chord, and a circle is not 2 r
  Chk(!near_rel(Len("Circle", {xy, N(5)}), 10.0) && !near_rel(cases[0].got, 3 + 4 + 12 + 0.0), "negative control: a circle of radius 5 is not 10 long, a line is not the sum of its coordinate differences");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1618 Surface.Area: the area of a surface (Flow component Area).
// Clauses (closed forms, tolerance 1e-6 relative: the surface area is a numerical approximation): (1) a planar surface of 4 x 7 in any plane (also tilted, also with long axes): 28; (2) the closed box of 2 x 3 x 5: 2 (6 + 10 + 15) = 62 (brep), and the mesh box the same;
// (3) a unit-square plane surface scaled 0.1 by 0.1: 0.01; (4) Plane Surface sizes of 0 give 0; (5) nothing connected: 0; (6) a list of surfaces gives a list of areas; (7) .dflow save.
D8_EXTRA_TEST(Sq13FlowAreaOfSurfacesAndBoxes) {
  Chk(InPalette("Area", "Surface", "Analysis"), "Area is in the palette under Surface > Analysis");
  Chk(Documented("Area"), "Area carries a description in the palette");
  const double s = 1.0 / std::sqrt(2.0);
  const Value xy = Pl(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0));
  const Value tilted = Pl(1, 2, 3, Vector3d(1, 0, 0), Vector3d(0, s, s));
  auto area = [&](const char* type, const std::vector<Value>& vals) {
    Rig r("Area");
    if (!r.node || !Generator(r, type, vals)) return std::nan("");
    r.Solve();
    return r.Num(0);
  };
  auto near_rel = [](double a, double b) { return std::fabs(a - b) <= 1e-6 * std::max(1.0, std::fabs(b)); };
  const double a1 = area("Plane Surface", {xy, N(4), N(7)});
  const double a2 = area("Plane Surface", {tilted, N(4), N(7)});
  const double a3 = area("Plane Surface", {xy, N(0.1), N(0.1)});
  const double a4 = area("Plane Surface", {xy, N(0), N(5)});
  const double a5 = area("Box", {P(1, 1, 1), N(2), N(3), N(5)});
  const double a6 = area("Mesh Box", {P(0, 0, 0), N(2), N(3), N(5)});
  Chk(near_rel(a1, 28), "4 x 7 plane surface: 28 (got " + std::to_string(a1) + ")");
  Chk(near_rel(a2, 28), "4 x 7 plane surface in a tilted plane: 28 (got " + std::to_string(a2) + ")");
  Chk(near_rel(a3, 0.01), "0.1 x 0.1 plane surface: 0.01 (got " + std::to_string(a3) + ")");
  Chk(near_rel(a4, 0), "a zero-width plane surface: 0 (got " + std::to_string(a4) + ")");
  Chk(near_rel(a5, 62), "box 2 x 3 x 5: 2 (6 + 10 + 15) = 62 (got " + std::to_string(a5) + ")");
  Chk(near_rel(a6, 62), "mesh box 2 x 3 x 5: 62 (got " + std::to_string(a6) + ")");
  // saved and reloaded
  {
    Rig r("Area");
    Generator(r, "Plane Surface", {xy, N(4), N(7)});
    BothWays(r, "Area of a plane surface", [&](Rig& x, const std::string& w) { Chk(near_rel(x.Num(0), 28), w + ": 28 (got " + std::to_string(x.Num(0)) + ")"); });
  }
  // lists
  {
    Rig q("Area");
    Node* ps = q.g.Add("Plane Surface", -300, 0);
    ps->inputs[0].user_value = xy; ps->inputs[0].has_user_value = true;
    ps->inputs[2].user_value = N(2); ps->inputs[2].has_user_value = true;
    Node* xs = q.g.Add(SourceName(), -500, 0);
    xs->text = "k" + std::to_string(NextKey());
    Sources()[xs->text] = Nums({1, 2, 3});
    q.g.Connect(xs->id, 0, ps->id, 1);
    q.g.Connect(ps->id, 0, q.node->id, 0);
    q.Solve();
    Chk(SameNums(q.Numbers(0), {2, 4, 6}, 1e-6), "three plane surfaces 1x2, 2x2, 3x2: areas 2, 4, 6 (got " + Join(q.Numbers(0)) + ")");
  }
  // nothing connected
  {
    Rig e("Area");
    e.Solve();
    Chk(e.Items(0).size() <= 1 && (e.Items(0).empty() || Near(e.Num(0), 0)), "nothing connected gives area 0 (or no output)");
  }
  // negative control: the box area is not its volume
  Chk(!near_rel(a5, 30), "negative control: the box area 62 is not its volume 30");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
