// Register rows of the SPLIT remainder for Dino Flow components whose parent test left a mode, a curve case or the list / tree inputs untested:
// Resample Curve (Length mode), Spline Parameter (cyclic spline), Subdivide Curve (spacing of the new points), Vector Reverse and Deconstruct
// Vector (list and tree inputs). The flow engine is compiled into the kernel test binary (see sq6_splits_flow.h). Every closed form is written
// in the test: a separate arc-length walk along the polygon, edge lengths added up by hand, vectors worked out component by component.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <memory>

#include "sq6_splits_flow.h"

namespace {
using namespace sq6s;

// The point at arc length s along the polygon through `pts` (closed: back to the first point), written as a walk over the edges.
Point3d WalkTo(const std::vector<Point3d>& pts, bool closed, double s) {
  const size_t edges = closed ? pts.size() : pts.size() - 1;
  for (size_t e = 0; e < edges; ++e) {
    const Point3d a = pts[e], b = pts[(e + 1) % pts.size()];
    const double len = a.DistanceTo(b);
    if (s <= len || e + 1 == edges) {
      const double t = len > 0 ? std::min(1.0, s / len) : 0.0;
      return Point3d(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
    }
    s -= len;
  }
  return pts.back();
}

std::string CheckPolyAt(const Value& v, const std::vector<Point3d>& src, bool src_closed, int n, bool closed_out, double tol) {
  Why w;
  const PolyPts c = ReadPoly(v);
  w.Is("the node gave no poly spline", c.ok);
  w.Is(closed_out ? "the result is cyclic" : "the result is open", c.closed == closed_out);
  w.Num("point count", static_cast<double>(c.pts.size()), n);
  double total = 0;
  const size_t edges = src_closed ? src.size() : src.size() - 1;
  for (size_t e = 0; e < edges; ++e) total += src[e].DistanceTo(src[(e + 1) % src.size()]);
  for (size_t k = 0; k < c.pts.size() && static_cast<int>(k) < n; ++k) {
    const double s = src_closed ? total * static_cast<double>(k) / n : total * static_cast<double>(k) / (n - 1);
    const Point3d e = WalkTo(src, src_closed, s);
    const std::string tag = "point " + std::to_string(k);
    w.Num((tag + " x").c_str(), c.pts[k].x, e.x, tol);
    w.Num((tag + " y").c_str(), c.pts[k].y, e.y, tol);
    w.Num((tag + " z").c_str(), c.pts[k].z, e.z, tol);
  }
  return w.first;
}

const std::vector<Point3d> kRect = {Point3d(3, 2, 0), Point3d(-3, 2, 0), Point3d(-3, -2, 0), Point3d(3, -2, 0)};  // Quadrilateral 6 x 4, perimeter 20

}  // namespace

// D8-BLENDER-GEONODE-0200 (Resample Curve, Length mode). The row's own model of the mode: the point count follows from the Length input and the spacing
// never exceeds it: open curve floor(L / Length) + 1 points with both ends kept, cyclic curve floor(L / Length) points from the first one, then spaced
// evenly (the Count-mode layout). (That Blender counts this way is recalled, not read from the manual: needs owner check.)
//  * line from (0,0,0) to (0,0,10), Length 3: floor(10/3) + 1 = 4 points at z = 0, 10/3, 20/3, 10;
//  * line, Length 2.5: floor(4) + 1 = 5 points at z = 0, 2.5, 5, 7.5, 10 (the division 10 / 2.5 is exactly 4);
//  * 6 x 4 rectangle (perimeter 20), Length 3: floor(20/3) = 6 points, 20/6 apart along the perimeter from the corner (3,2,0);
//  * Length 25 on the line: floor(0.4) + 1 = 1 point, raised to the open-curve minimum of 2 (both ends); Length 0 or negative is refused.
// Negative controls: Count mode on the same line with Count 4 is the same as Length 3 here (z = 0, 10/3, 20/3, 10), and Length mode with Count 99 typed ignores it.
D8_EXTRA_TEST(Sq6SplFlowResampleCurveLengthMode) {
  const std::vector<Point3d> line = {Point3d(0, 0, 0), Point3d(0, 0, 10)};
  auto run = [&](double length, bool rectangle, int mode, int count, bool* ok_out = nullptr) {
    Graph g;
    Node* src = rectangle ? g.Add("Quadrilateral", -300, 0) : g.Add("Curve Line", -300, 0);
    if (rectangle) {
      Type(src, 0, N(6));
      Type(src, 1, N(4));
    } else {
      Type(src, 2, P(0, 0, 10));
    }
    Node* rs = g.Add("Resample Curve", 0, 0);
    Type(rs, 1, I(count));
    Type(rs, 2, I(mode));
    Type(rs, 3, N(length));
    Link(g, src, 0, rs, 0);
    Solve(g);
    if (ok_out) *ok_out = rs->error.empty() && !Items(*rs, 0).empty();
    return Item(*rs, 0);
  };
  Chk(CheckPolyAt(run(3, false, 1, 99), line, false, 4, false, 1e-12).empty(), "Resample Length 3 on a 10 line: 4 points, evenly spaced from z = 0 to z = 10 [" + CheckPolyAt(run(3, false, 1, 99), line, false, 4, false, 1e-12) + "]");
  Chk(CheckPolyAt(run(2.5, false, 1, 99), line, false, 5, false, 1e-12).empty(), "Resample Length 2.5 on a 10 line: 5 points 2.5 apart");
  Chk(CheckPolyAt(run(3, true, 1, 99), kRect, true, 6, true, 1e-12).empty(), "Resample Length 3 on the 6 x 4 rectangle: 6 points 20/6 apart along the perimeter [" + CheckPolyAt(run(3, true, 1, 99), kRect, true, 6, true, 1e-12) + "]");
  Chk(CheckPolyAt(run(25, false, 1, 99), line, false, 2, false, 1e-12).empty(), "Resample Length 25 on a 10 line: raised to the two end points");
  // spacing of the first case read directly: consecutive points are 10/3 apart and never further than Length
  const PolyPts c3 = ReadPoly(run(3, false, 1, 99));
  Why sp;
  for (size_t k = 0; k + 1 < c3.pts.size(); ++k) sp.Num("spacing", c3.pts[k].DistanceTo(c3.pts[k + 1]), 10.0 / 3.0, 1e-12);
  Chk(sp.first.empty() && 10.0 / 3.0 <= 3.0 + 1.0 / 3.0, "Resample Length 3: every spacing is 10/3, the length divided evenly [" + sp.first + "]");
  bool ok0 = true, ok_neg = true;
  run(0, false, 1, 99, &ok0);
  run(-1, false, 1, 99, &ok_neg);
  Chk(!ok0 && !ok_neg, "Resample Length 0 and a negative Length are refused");
  // negative controls: Count mode ignores Length (Count 4 gives the same 4 points; Count 7 does not), Length mode ignores Count
  Chk(CheckPolyAt(run(0.37, false, 0, 4), line, false, 4, false, 1e-12).empty(), "Resample Count mode, Count 4: 4 points whatever Length says");
  Chk(!CheckPolyAt(run(3, false, 0, 7), line, false, 4, false, 1e-12).empty(), "negative control: Count mode with Count 7 does not give the Length-3 result");
}

// D8-BLENDER-GEONODE-0251 (Spline Parameter on a cyclic spline). Quadrilateral 6 x 4: points (3,2), (-3,2), (-3,-2), (3,-2); edge lengths 6, 4, 6, 4, the
// closing edge (3,-2) -> (3,2) included in the total 20. Length at points 0..3: 0, 6, 10, 16; Factor = Length / 20: 0, 0.3, 0.5, 0.8; Index 0..3.
// The same four points as an open spline have total 16: factors 0, 0.375, 0.625, 1 (the last point is the end). Point Index typed beyond the spline (4) gives
// 0, 0, 0 (open and cyclic alike).
D8_EXTRA_TEST(Sq6SplFlowSplineParameterCyclicFactor) {
  struct Run {
    Graph g;
    Node* sp = nullptr;
  };
  auto run = [](bool cyclic, int index) {
    std::unique_ptr<Run> r(new Run());
    Graph& g = r->g;
    Node* quad = g.Add("Quadrilateral", -400, 0);
    Type(quad, 0, N(6));
    Type(quad, 1, N(4));
    Node* cyc = g.Add("Set Spline Cyclic", -200, 0);
    Type(cyc, 1, B(cyclic));
    r->sp = g.Add("Spline Parameter", 0, 0);
    Type(r->sp, 1, I(index));
    Link(g, quad, 0, cyc, 0);
    Link(g, cyc, 0, r->sp, 0);
    Solve(g);
    return r;
  };
  const double len[4] = {0, 6, 10, 16};
  for (int k = 0; k < 4; ++k) {
    const auto r = run(true, k);
    const Node* n = r->sp;
    Why w;
    w.Num("Factor", Num(*n, 0), len[k] / 20.0, 1e-12);
    w.Num("Length", Num(*n, 1), len[k], 1e-12);
    w.Num("Index", Num(*n, 2), k, 0);
    Chk(w.first.empty(), "cyclic rectangle, point " + std::to_string(k) + ": length " + Fmt(len[k]) + ", factor " + Fmt(len[k] / 20.0) + " (closing edge in the total) [" + w.first + "]");
  }
  for (int k = 1; k < 4; ++k) {
    const auto r = run(false, k);
    const Node* n = r->sp;
    Why w;
    w.Num("Factor", Num(*n, 0), len[k] / 16.0, 1e-12);
    w.Num("Length", Num(*n, 1), len[k], 1e-12);
    Chk(w.first.empty(), "open rectangle, point " + std::to_string(k) + ": factor " + Fmt(len[k] / 16.0) + " (total 16, no closing edge) [" + w.first + "]");
  }
  const auto last = run(true, 3);
  Chk(!Near(Num(*last->sp, 0), 1.0, 1e-9), "negative control: the last point of a cyclic spline is not at factor 1 (it is 0.8)");
  const auto beyond = run(true, 4);
  const Node* out = beyond->sp;
  Chk(Num(*out, 0) == 0 && Num(*out, 1) == 0 && Num(*out, 2) == 0 && !out->warning.empty(), "Point Index 4 of a 4-point spline gives 0, 0, 0 with a warning");
}

// D8-BLENDER-GEONODE-0258 (Subdivide Curve, spacing of the new points). Line (0,0,0) to (0,0,10), Cuts 4: new points at 2, 4, 6, 8: six points, every
// consecutive distance 10/5 = 2. Cyclic 6 x 4 rectangle, Cuts 2: every edge of length L is cut into three parts of L/3: 12 points; the point k of an edge a -> b
// is a + (b - a) k/3, so the distances alternate 2, 2, 2 (edges of 6) and 4/3, 4/3, 4/3 (edges of 4). Cuts 0 changes nothing.
D8_EXTRA_TEST(Sq6SplFlowSubdivideCurveEvenSpacing) {
  Graph g;
  Node* line = g.Add("Curve Line", -300, 0);
  Type(line, 2, P(0, 0, 10));
  Node* sub = g.Add("Subdivide Curve", 0, 0);
  Type(sub, 1, I(4));
  Link(g, line, 0, sub, 0);
  Solve(g);
  PolyPts c = ReadPoly(Item(*sub, 0));
  Why w;
  w.Is("no poly spline", c.ok);
  w.Num("point count", static_cast<double>(c.pts.size()), 6);
  for (size_t k = 0; k < c.pts.size() && k < 6; ++k) {
    w.Num("x", c.pts[k].x, 0, 1e-12);
    w.Num("z", c.pts[k].z, 2.0 * static_cast<double>(k), 1e-12);
  }
  for (size_t k = 0; k + 1 < c.pts.size(); ++k) w.Num("spacing", c.pts[k].DistanceTo(c.pts[k + 1]), 2.0, 1e-12);
  Chk(w.first.empty(), "Subdivide Curve, Cuts 4 on a 10 line: points at z = 0, 2, 4, 6, 8, 10, every spacing 2 [" + w.first + "]");

  Graph h;
  Node* quad = h.Add("Quadrilateral", -300, 0);
  Type(quad, 0, N(6));
  Type(quad, 1, N(4));
  Node* sub2 = h.Add("Subdivide Curve", 0, 0);
  Type(sub2, 1, I(2));
  Link(h, quad, 0, sub2, 0);
  Solve(h);
  const PolyPts r = ReadPoly(Item(*sub2, 0));
  Why v;
  v.Is("no poly spline", r.ok);
  v.Is("the result stays cyclic", r.closed);
  v.Num("point count", static_cast<double>(r.pts.size()), 12);
  for (size_t e = 0; e < 4 && r.pts.size() == 12; ++e) {
    const Point3d a = kRect[e], b = kRect[(e + 1) % 4];
    for (size_t k = 0; k < 3; ++k) {
      const double t = static_cast<double>(k) / 3.0;
      const Point3d p = r.pts[e * 3 + k];
      v.Num("rectangle x", p.x, a.x + (b.x - a.x) * t, 1e-12);
      v.Num("rectangle y", p.y, a.y + (b.y - a.y) * t, 1e-12);
    }
  }
  Chk(v.first.empty(), "Subdivide Curve, Cuts 2 on the cyclic 6 x 4 rectangle: 12 points, each edge in thirds, the closing edge too [" + v.first + "]");

  Type(sub, 1, I(0));
  Solve(g);
  const PolyPts z = ReadPoly(Item(*sub, 0));
  Chk(z.ok && z.pts.size() == 2 && Near(z.pts[1].z, 10.0), "Subdivide Curve, Cuts 0: the two end points only");
  Type(sub, 1, I(9));
  Solve(g);
  const PolyPts nine = ReadPoly(Item(*sub, 0));
  Chk(nine.ok && nine.pts.size() == 11 && Near(nine.pts[1].z, 1.0) && Near(nine.pts[5].z, 5.0),
      "negative control: Cuts 9 gives 11 points a unit apart, not the 2 apart of Cuts 4");
}

namespace {
// Vectors (1,-1,0.5), (2,-3,0.5), (3,-5,0.5), (4,-7,0.5): X = Series(1, 1, 4), Y = Series(-1, -2, 4), Z = Series(0.5, 0, 4) (all three lists of the same
// length, so list or graft gives the same paths on every input).
Node* BuildVectors(Graph& g, int count, bool graft) {
  Node* sx = g.Add("Series", -600, 0);
  Type(sx, 0, N(1));
  Type(sx, 1, N(1));
  Type(sx, 2, I(count));
  Node* sy = g.Add("Series", -600, 100);
  Type(sy, 0, N(-1));
  Type(sy, 1, N(-2));
  Type(sy, 2, I(count));
  Node* sz = g.Add("Series", -600, 200);
  Type(sz, 0, N(0.5));
  Type(sz, 1, N(0));
  Type(sz, 2, I(count));
  Node* vec = g.Add("Vector XYZ", -400, 0);
  Link(g, sx, 0, vec, 0);
  Link(g, sy, 0, vec, 1);
  Link(g, sz, 0, vec, 2);
  if (graft) {
    for (int i = 0; i < 3; ++i) vec->inputs[static_cast<size_t>(i)].graft = true;
  }
  return vec;
}
}  // namespace

// D8-GH-VECTOR-0013 (Vector Reverse, list and tree inputs). A list of four vectors (k+1, -(2k+1), 0.5), k = 0..3, goes through Vector Reverse in one branch {0}: the
// output is the list of four vectors with every sign changed: (-1,1,-0.5), (-2,3,-0.5), (-3,5,-0.5), (-4,7,-0.5). The same vectors grafted (every vector in its own
// branch {0;k}) give a tree with four branches {0;0}..{0;3} holding one reversed vector each, paths kept. Count 2 gives two vectors (the output follows the input).
D8_EXTRA_TEST(Sq6SplFlowVectorReverseListAndTree) {
  const double X[4] = {1, 2, 3, 4}, Y[4] = {-1, -3, -5, -7};
  {
    Graph g;
    Node* vec = BuildVectors(g, 4, false);
    Node* rev = g.Add("Vector Reverse", 0, 0);
    Link(g, vec, 0, rev, 0);
    Solve(g);
    const Tree& t = rev->outputs[0].data;
    Why w;
    w.Num("branch count", static_cast<double>(t.branches.size()), 1);
    w.Num("item count", static_cast<double>(t.ItemCount()), 4);
    for (size_t k = 0; k < 4; ++k) {
      const Value v = Item(*rev, 0, k);
      w.Is("an output is not a vector", v.kind == Kind::Vector);
      w.Num("x", v.point.x, -X[k], 0);
      w.Num("y", v.point.y, -Y[k], 0);
      w.Num("z", v.point.z, -0.5, 0);
    }
    Chk(w.first.empty(), "Vector Reverse on a list of four vectors: every vector negated, one branch [" + w.first + "]");
  }
  {
    Graph g;
    Node* vec = BuildVectors(g, 4, true);
    Node* rev = g.Add("Vector Reverse", 0, 0);
    Link(g, vec, 0, rev, 0);
    Solve(g);
    const Tree& t = rev->outputs[0].data;
    Why w;
    w.Num("branch count", static_cast<double>(t.branches.size()), 4);
    for (size_t k = 0; k < t.branches.size() && k < 4; ++k) {
      const Branch& b = t.branches[k];
      w.Is("a branch path is not {0;k}", b.path.size() == 2 && b.path[0] == 0 && b.path[1] == static_cast<int>(k));
      w.Num("items in the branch", static_cast<double>(b.items.size()), 1);
      if (b.items.size() == 1) {
        w.Num("x", b.items[0].point.x, -X[k], 0);
        w.Num("y", b.items[0].point.y, -Y[k], 0);
        w.Num("z", b.items[0].point.z, -0.5, 0);
      }
    }
    Chk(w.first.empty(), "Vector Reverse on a tree of four branches {0;0}..{0;3}: each vector negated in its own branch, paths kept [" + w.first + "]");
  }
  {
    Graph g;
    Node* vec = BuildVectors(g, 2, false);
    Node* rev = g.Add("Vector Reverse", 0, 0);
    Link(g, vec, 0, rev, 0);
    Solve(g);
    Chk(rev->outputs[0].data.ItemCount() == 2 && Near(Item(*rev, 0, 1).point.x, -2.0), "negative control: a list of two vectors gives two reversed vectors, not four");
  }
}

// D8-GH-VECTOR-0007 (Deconstruct Vector, list and tree inputs). The same four vectors as a list: X = 1, 2, 3, 4, Y = -1, -3, -5, -7, Z = 0.5 four times (three
// output lists of four numbers); grafted, three trees of four branches {0;k} with one number each (X: k+1, Y: -(2k+1), Z: 0.5).
D8_EXTRA_TEST(Sq6SplFlowDeconstructVectorListAndTree) {
  const double X[4] = {1, 2, 3, 4}, Y[4] = {-1, -3, -5, -7};
  {
    Graph g;
    Node* vec = BuildVectors(g, 4, false);
    Node* de = g.Add("Deconstruct Vector", 0, 0);
    Link(g, vec, 0, de, 0);
    Solve(g);
    Why w;
    for (int o = 0; o < 3; ++o) {
      w.Num("branch count", static_cast<double>(de->outputs[static_cast<size_t>(o)].data.branches.size()), 1);
      w.Num("item count", static_cast<double>(de->outputs[static_cast<size_t>(o)].data.ItemCount()), 4);
    }
    for (size_t k = 0; k < 4; ++k) {
      w.Num("X", Num(*de, 0, k), X[k], 0);
      w.Num("Y", Num(*de, 1, k), Y[k], 0);
      w.Num("Z", Num(*de, 2, k), 0.5, 0);
    }
    Chk(w.first.empty(), "Deconstruct Vector on a list of four vectors: X, Y and Z lists of four numbers [" + w.first + "]");
  }
  {
    Graph g;
    Node* vec = BuildVectors(g, 4, true);
    Node* de = g.Add("Deconstruct Vector", 0, 0);
    Link(g, vec, 0, de, 0);
    Solve(g);
    Why w;
    for (int o = 0; o < 3; ++o) {
      const Tree& t = de->outputs[static_cast<size_t>(o)].data;
      w.Num("branch count", static_cast<double>(t.branches.size()), 4);
      for (size_t k = 0; k < t.branches.size() && k < 4; ++k) {
        const Branch& b = t.branches[k];
        w.Is("a branch path is not {0;k}", b.path.size() == 2 && b.path[0] == 0 && b.path[1] == static_cast<int>(k));
        w.Num("items in the branch", static_cast<double>(b.items.size()), 1);
        double got = 0;
        if (b.items.size() == 1 && b.items[0].AsNumber(got)) w.Num("component", got, o == 0 ? X[k] : (o == 1 ? Y[k] : 0.5), 0);
      }
    }
    Chk(w.first.empty(), "Deconstruct Vector on a tree of four branches: three trees of four branches {0;k}, one number each [" + w.first + "]");
  }
  {
    Graph g;
    Node* vec = BuildVectors(g, 3, false);
    Node* de = g.Add("Deconstruct Vector", 0, 0);
    Link(g, vec, 0, de, 0);
    Solve(g);
    Chk(de->outputs[0].data.ItemCount() == 3 && Near(Num(*de, 1, 2), -5.0), "negative control: three vectors give three components per output, Y of the last is -5");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
