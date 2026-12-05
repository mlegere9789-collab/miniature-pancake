// Register rows of the SPLIT remainder "saving and reloading the node's settings through .dflow" for eleven Blender Geometry Nodes
// components of the Dino Flow engine (dino8-app/src/flow): Is Spline Cyclic, Field Min & Max, Attribute Statistic, Split Edges,
// Geometry Proximity, Reverse Curve, Bezier Segment, Dual Mesh, Cone, Set Spline Cyclic and Domain Size.
//
// Each test builds a small graph around the component (generators typed with non-default settings), solves it with the app's own
// solver, saves it to .dflow text and loads that into a new graph (sq6_splits_flow.h, SaveReloadRow): the typed settings come back
// exactly (compared with the literals typed here), the editor state is kept, the reloaded graph gives the closed-form values again,
// the same graph with the settings at their defaults does not, and one graph undo restores a changed setting. The closed forms are
// written below in each test: a series' statistics from the arithmetic-series formulas, mesh counts from the lattice formulas,
// Bezier points by de Casteljau (a recursion that shares no code with the node's Bernstein sum), volumes by the divergence theorem
// over the raw mesh faces, the octahedron volume 4/3 a b c.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>

#include "sq6_splits_flow.h"

namespace {
using namespace sq6s;

const double kPi = 3.14159265358979323846;

// The point at parameter t of the cubic Bezier curve with these four control points, by repeated linear interpolation (de Casteljau).
Point3d DeCasteljau(const Point3d& a, const Point3d& b, const Point3d& c, const Point3d& d, double t) {
  auto lerp = [t](const Point3d& p, const Point3d& q) { return Point3d(p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.z + (q.z - p.z) * t); };
  const Point3d ab = lerp(a, b), bc = lerp(b, c), cd = lerp(c, d);
  const Point3d abc = lerp(ab, bc), bcd = lerp(bc, cd);
  return lerp(abc, bcd);
}

// ---- the series the statistics rows read: Series(start, step, count) is start + k step, k = 0 .. count - 1 (an arithmetic series).
// n = 8, start s = 1/3, step 2.5: min s, max s + 17.5, sum n s + step n (n - 1) / 2 = 8 s + 70, mean s + 8.75, range 17.5; variance of equally spaced
// values step^2 (n^2 - 1)/12 = 6.25 x 63 / 12 = 32.8125, sd its square root; median (the upper of the two middle values) element 4 = s + 10.
const double kStart = 1.0 / 3.0, kStep = 2.5;
const int kCount = 8;

Node* BuildSeries(Graph& g, bool on, Node*& series) {
  series = g.Add("Series", -300, 0);
  if (on) {
    Type(series, 0, N(kStart));
    Type(series, 1, N(kStep));
    Type(series, 2, I(kCount));
  }
  return series;
}

const std::vector<Typed> kSeriesTyped = {{"Series", 0, N(kStart)}, {"Series", 1, N(kStep)}, {"Series", 2, I(kCount)}};
const Typed kSeriesShorter = {"Series", 2, I(3)};

}  // namespace

// D8-BLENDER-GEONODE-0146 (Is Spline Cyclic). Line from the origin to (0.1, 3.2, 4.3), made cyclic by Set Spline Cyclic (typed true), read by Is
// Spline Cyclic: the answer is true (1). The default Set Spline Cyclic (false) would leave the line open and answer 0.
D8_EXTRA_TEST(Sq6SplDflowIsSplineCyclic) {
  auto build = [](Graph& g, bool on) {
    Node* line = g.Add("Curve Line", -400, 0);
    Node* cyc = g.Add("Set Spline Cyclic", -200, 0);
    Node* is = g.Add("Is Spline Cyclic", 0, 0);
    if (on) {
      Type(line, 2, P(0.1, 3.2, 4.3));
      Type(cyc, 1, B(true));
    }
    Link(g, line, 0, cyc, 0);
    Link(g, cyc, 0, is, 0);
    return is;
  };
  auto verify = [](const Node& n) {
    Why w;
    w.Is("the node gave no output", !Items(n, 0).empty());
    w.Num("Cyclic", Num(n, 0), 1.0);
    return w.first;
  };
  SaveReloadRow("Is Spline Cyclic", build, verify, {{"Curve Line", 2, P(0.1, 3.2, 4.3)}, {"Set Spline Cyclic", 1, B(true)}}, {"Set Spline Cyclic", 1, B(false)});
}

// D8-BLENDER-GEONODE-0057 (Field Min & Max). Series of 8 values from 1/3 in steps of 2.5: min 1/3, max 1/3 + 17.5. Typed 1/3 needs 17 digits to come
// back exactly. A series of 3 values would have max 1/3 + 5.
D8_EXTRA_TEST(Sq6SplDflowFieldMinMax) {
  auto build = [](Graph& g, bool on) {
    Node* series = nullptr;
    BuildSeries(g, on, series);
    Node* mm = g.Add("Field Min & Max", 0, 0);
    Link(g, series, 0, mm, 0);
    return mm;
  };
  auto verify = [](const Node& n) {
    Why w;
    w.Num("Min", Num(n, 0), kStart, 1e-14);
    w.Num("Max", Num(n, 1), kStart + 17.5, 1e-13);
    return w.first;
  };
  SaveReloadRow("Field Min & Max", build, verify, kSeriesTyped, kSeriesShorter);
}

// D8-BLENDER-GEONODE-0004 (Attribute Statistic). The same series: Mean s + 8.75, Median s + 10, Sum 8 s + 70, Min s, Max s + 17.5, Range 17.5,
// Standard Deviation sqrt(32.8125), Variance 32.8125 (equally spaced values: step^2 (n^2 - 1) / 12).
D8_EXTRA_TEST(Sq6SplDflowAttributeStatistic) {
  auto build = [](Graph& g, bool on) {
    Node* series = nullptr;
    BuildSeries(g, on, series);
    Node* st = g.Add("Attribute Statistic", 0, 0);
    Link(g, series, 0, st, 0);
    return st;
  };
  auto verify = [](const Node& n) {
    Why w;
    w.Num("Mean", Num(n, 0), kStart + 8.75, 1e-13);
    w.Num("Median", Num(n, 1), kStart + 10.0, 1e-13);
    w.Num("Sum", Num(n, 2), 8 * kStart + 70.0, 1e-12);
    w.Num("Min", Num(n, 3), kStart, 1e-14);
    w.Num("Max", Num(n, 4), kStart + 17.5, 1e-13);
    w.Num("Range", Num(n, 5), 17.5, 1e-13);
    w.Num("Standard Deviation", Num(n, 6), std::sqrt(32.8125), 1e-12);
    w.Num("Variance", Num(n, 7), 32.8125, 1e-12);
    return w.first;
  };
  SaveReloadRow("Attribute Statistic", build, verify, kSeriesTyped, kSeriesShorter);
}

// D8-BLENDER-GEONODE-0252 (Split Edges). Cube of size (2, 4, 6) with 3 x 2 x 2 lattice points: V = 3 2 2 - (1)(0)(0) = 12, F = 2 (2 1 + 1 1 + 2 1) = 10
// quads. Split Edges with Selection typed false changes nothing (12 vertices, 10 faces, volume 2 x 4 x 6 = 48); the default Selection true would
// give every face its own corners (40 vertices).
D8_EXTRA_TEST(Sq6SplDflowSplitEdges) {
  auto build = [](Graph& g, bool on) {
    Node* cube = g.Add("Cube", -300, 0);
    Node* split = g.Add("Split Edges", 0, 0);
    if (on) {
      Type(cube, 0, V(2, 4, 6));
      Type(cube, 1, I(3));
      Type(split, 1, B(false));
    }
    Link(g, cube, 0, split, 0);
    return split;
  };
  auto verify = [](const Node& n) {
    Why w;
    const Value m = Item(n, 0);
    w.Is("the node gave no mesh", m.kind == Kind::Mesh && m.mesh);
    if (m.kind == Kind::Mesh && m.mesh) {
      w.Num("vertex count", m.mesh->VertexCount(), 12);
      w.Num("face count", m.mesh->FaceCount(), 10);
      w.Num("volume", MeshVolume(*m.mesh), 48.0, 1e-4);
    }
    return w.first;
  };
  SaveReloadRow("Split Edges", build, verify, {{"Cube", 0, V(2, 4, 6)}, {"Cube", 1, I(3)}, {"Split Edges", 1, B(false)}}, {"Split Edges", 1, B(true)});
}

// D8-BLENDER-GEONODE-0191 (Geometry Proximity). Box [-1, 1]^3 (Cube of size 2), source point (3, 0.5, -4): the nearest box point clamps each coordinate to
// [-1, 1]: (1, 0.5, -1), distance sqrt(2^2 + 0 + 3^2) = sqrt(13). The default source (the origin, inside the box) is 1 from the surface.
D8_EXTRA_TEST(Sq6SplDflowGeometryProximity) {
  auto build = [](Graph& g, bool on) {
    Node* cube = g.Add("Cube", -300, 0);
    Node* prox = g.Add("Geometry Proximity", 0, 0);
    if (on) {
      Type(cube, 0, V(2, 2, 2));
      Type(prox, 1, P(3, 0.5, -4));
    }
    Link(g, cube, 0, prox, 0);
    return prox;
  };
  auto verify = [](const Node& n) {
    Why w;
    const Value p = Item(n, 0);
    w.Is("the node gave no position", p.kind == Kind::Point);
    w.Num("position x", p.point.x, 1.0, 1e-6);
    w.Num("position y", p.point.y, 0.5, 1e-6);
    w.Num("position z", p.point.z, -1.0, 1e-6);
    w.Num("distance", Num(n, 1), std::sqrt(13.0), 1e-6);
    return w.first;
  };
  SaveReloadRow("Geometry Proximity", build, verify, {{"Cube", 0, V(2, 2, 2)}, {"Geometry Proximity", 1, P(3, 0.5, -4)}}, {"Geometry Proximity", 1, P(0, 0, 0)});
}

namespace {
const Point3d kB0(0.1234567891, 0, 0), kB1(0, 3, 0.5), kB2(4, 3, -0.25), kB3(4.5, 0, 0);
Node* BuildBezier(Graph& g, bool on, Node*& bez) {
  bez = g.Add("Bezier Segment", -300, 0);
  if (on) {
    Type(bez, 0, I(4));
    Type(bez, 1, Value::Point(kB0));
    Type(bez, 2, Value::Point(kB1));
    Type(bez, 3, Value::Point(kB2));
    Type(bez, 4, Value::Point(kB3));
  }
  return bez;
}
const std::vector<Typed> kBezierTyped = {{"Bezier Segment", 0, I(4)}, {"Bezier Segment", 1, Value::Point(kB0)}, {"Bezier Segment", 2, Value::Point(kB1)},
                                         {"Bezier Segment", 3, Value::Point(kB2)}, {"Bezier Segment", 4, Value::Point(kB3)}};
std::string CheckBezierPoints(const Value& curve, bool reversed) {
  Why w;
  const PolyPts c = ReadPoly(curve);
  w.Is("the node gave no poly spline", c.ok);
  w.Is("the spline is open", !c.closed);
  w.Num("point count", static_cast<double>(c.pts.size()), 5);
  for (size_t i = 0; i < c.pts.size() && i < 5; ++i) {
    const double t = reversed ? 1.0 - static_cast<double>(i) / 4.0 : static_cast<double>(i) / 4.0;
    const Point3d e = DeCasteljau(kB0, kB1, kB2, kB3, t);
    const std::string tag = "point " + std::to_string(i);
    w.Num((tag + " x").c_str(), c.pts[i].x, e.x, 1e-12);
    w.Num((tag + " y").c_str(), c.pts[i].y, e.y, 1e-12);
    w.Num((tag + " z").c_str(), c.pts[i].z, e.z, 1e-12);
  }
  return w.first;
}
}  // namespace

// D8-BLENDER-GEONODE-0201 (Reverse Curve). Bezier Segment, Resolution 4, controls kB0..kB3 (typed): five points B(i/4) by de Casteljau; Reverse Curve
// gives B(1 - i/4), the same points last to first. The default segment has 17 points.
D8_EXTRA_TEST(Sq6SplDflowReverseCurve) {
  auto build = [](Graph& g, bool on) {
    Node* bez = nullptr;
    BuildBezier(g, on, bez);
    Node* rev = g.Add("Reverse Curve", 0, 0);
    Link(g, bez, 0, rev, 0);
    return rev;
  };
  auto verify = [](const Node& n) { return CheckBezierPoints(Item(n, 0), true); };
  SaveReloadRow("Reverse Curve", build, verify, kBezierTyped, {"Bezier Segment", 0, I(2)});
}

// D8-BLENDER-GEONODE-0028 (Bezier Segment). Resolution 4 and four typed control points, Start x = 0.1234567891 (needs more than 6 digits): the five
// points are the cubic at t = 0, 1/4, 1/2, 3/4, 1 by de Casteljau.
D8_EXTRA_TEST(Sq6SplDflowBezierSegment) {
  auto build = [](Graph& g, bool on) {
    Node* bez = nullptr;
    BuildBezier(g, on, bez);
    return bez;
  };
  auto verify = [](const Node& n) { return CheckBezierPoints(Item(n, 0), false); };
  SaveReloadRow("Bezier Segment", build, verify, kBezierTyped, {"Bezier Segment", 0, I(2)});
}

// D8-BLENDER-GEONODE-0046 (Dual Mesh). Cube of size (2, 4, 6): the dual joins the six face centres (+-1, 0, 0), (0, +-2, 0), (0, 0, +-3): an octahedron,
// 6 vertices, 8 triangles, volume 4/3 a b c = 4/3 x 1 x 2 x 3 = 8 (positive: the faces keep facing outward). The default cube (size 1) has centres at 0.5.
D8_EXTRA_TEST(Sq6SplDflowDualMesh) {
  auto build = [](Graph& g, bool on) {
    Node* cube = g.Add("Cube", -300, 0);
    Node* dual = g.Add("Dual Mesh", 0, 0);
    if (on) Type(cube, 0, V(2, 4, 6));
    Link(g, cube, 0, dual, 0);
    return dual;
  };
  auto verify = [](const Node& n) {
    Why w;
    const Value m = Item(n, 0);
    w.Is("the node gave no mesh", m.kind == Kind::Mesh && m.mesh);
    if (m.kind == Kind::Mesh && m.mesh) {
      w.Num("vertex count", m.mesh->VertexCount(), 6);
      w.Num("face count", m.mesh->FaceCount(), 8);
      w.Num("volume", MeshVolume(*m.mesh), 8.0, 1e-5);
      const ON_Mesh& raw = m.mesh->raw();
      int hits = 0;
      const double want[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 2, 0}, {0, -2, 0}, {0, 0, 3}, {0, 0, -3}};
      for (const auto& e : want)
        for (int i = 0; i < raw.VertexCount(); ++i)
          if (std::fabs(raw.m_V[i].x - e[0]) < 1e-6 && std::fabs(raw.m_V[i].y - e[1]) < 1e-6 && std::fabs(raw.m_V[i].z - e[2]) < 1e-6) { ++hits; break; }
      w.Num("face centres found among the vertices", hits, 6);
    }
    return w.first;
  };
  SaveReloadRow("Dual Mesh", build, verify, {{"Cube", 0, V(2, 4, 6)}}, {"Cube", 0, V(1, 1, 1)});
}

// D8-BLENDER-GEONODE-0166 (Cone). 6 vertices, 2 side segments, radius top 0.5, bottom 1.5, depth 4, n-gon caps: 3 rings of 6 vertices (radii 1.5, 1, 0.5
// at z = -2, 0, 2): V = 18; 2 x 6 side quads plus two 6-gon caps (4 triangles each): 12 + 8 = 20 mesh faces. Volume: a regular hexagon of circumradius r has
// area 3 r^2 sin(60 degrees); each slab of height 2 is a pyramid frustum h/3 (A1 + sqrt(A1 A2) + A2) = (2/3) 3 sin(60 degrees) (r1^2 + r1 r2 + r2^2): slab one
// 4.75, slab two 1.75, total (2/3)(3)(0.8660254)(6.5) = 11.2583302. The default cone (32 vertices, one segment) has other counts.
D8_EXTRA_TEST(Sq6SplDflowCone) {
  auto build = [](Graph& g, bool on) {
    Node* cone = g.Add("Cone", 0, 0);
    if (on) {
      Type(cone, 0, I(6));
      Type(cone, 1, I(2));
      Type(cone, 2, N(0.5));
      Type(cone, 3, N(1.5));
      Type(cone, 4, N(4));
      Type(cone, 5, I(1));
    }
    return cone;
  };
  auto verify = [](const Node& n) {
    Why w;
    const Value m = Item(n, 0);
    w.Is("the node gave no mesh", m.kind == Kind::Mesh && m.mesh);
    if (m.kind == Kind::Mesh && m.mesh) {
      w.Num("vertex count", m.mesh->VertexCount(), 18);
      w.Num("face count", m.mesh->FaceCount(), 20);
      const double slab1 = 4.75, slab2 = 1.75;
      w.Num("volume", std::fabs(MeshVolume(*m.mesh)), (2.0 / 3.0) * 3.0 * std::sin(kPi / 3.0) * (slab1 + slab2), 1e-4);
    }
    return w.first;
  };
  SaveReloadRow("Cone", build, verify,
                {{"Cone", 0, I(6)}, {"Cone", 1, I(2)}, {"Cone", 2, N(0.5)}, {"Cone", 3, N(1.5)}, {"Cone", 4, N(4)}, {"Cone", 5, I(1)}}, {"Cone", 0, I(8)});
}

// D8-BLENDER-GEONODE-0244 (Set Spline Cyclic). Quadrilateral 6 x 4 (corners (3,2), (-3,2), (-3,-2), (3,-2)) made cyclic by the typed true: a closed
// spline of those four points. The default Cyclic (false) opens it.
D8_EXTRA_TEST(Sq6SplDflowSetSplineCyclic) {
  auto build = [](Graph& g, bool on) {
    Node* quad = g.Add("Quadrilateral", -300, 0);
    Node* cyc = g.Add("Set Spline Cyclic", 0, 0);
    if (on) {
      Type(quad, 0, N(6));
      Type(quad, 1, N(4));
      Type(cyc, 1, B(true));
    }
    Link(g, quad, 0, cyc, 0);
    return cyc;
  };
  auto verify = [](const Node& n) {
    Why w;
    const PolyPts c = ReadPoly(Item(n, 0));
    w.Is("the node gave no poly spline", c.ok);
    w.Is("the spline is cyclic", c.closed);
    w.Num("point count", static_cast<double>(c.pts.size()), 4);
    const double want[4][2] = {{3, 2}, {-3, 2}, {-3, -2}, {3, -2}};
    for (size_t i = 0; i < c.pts.size() && i < 4; ++i) {
      w.Num("corner x", c.pts[i].x, want[i][0], 1e-12);
      w.Num("corner y", c.pts[i].y, want[i][1], 1e-12);
    }
    return w.first;
  };
  SaveReloadRow("Set Spline Cyclic", build, verify, {{"Quadrilateral", 0, N(6)}, {"Quadrilateral", 1, N(4)}, {"Set Spline Cyclic", 1, B(true)}}, {"Set Spline Cyclic", 1, B(false)});
}

// D8-BLENDER-GEONODE-0003 (Domain Size). Cube with 4 x 3 x 2 lattice points: V = 24 - (2)(1)(0) = 24; faces F = 2 (3 2 + 2 1 + 3 1) = 22 quads; every edge
// borders two quads so E = 4 F / 2 = 44 (Euler: 24 - 44 + 22 = 2); corners 4 F = 88; no splines. The default cube (2 x 2 x 2) has 8 points.
D8_EXTRA_TEST(Sq6SplDflowDomainSize) {
  auto build = [](Graph& g, bool on) {
    Node* cube = g.Add("Cube", -300, 0);
    Node* dom = g.Add("Domain Size", 0, 0);
    if (on) {
      Type(cube, 1, I(4));
      Type(cube, 2, I(3));
      Type(cube, 3, I(2));
    }
    Link(g, cube, 0, dom, 0);
    return dom;
  };
  auto verify = [](const Node& n) {
    Why w;
    w.Num("Point Count", Num(n, 0), 24);
    w.Num("Edge Count", Num(n, 1), 44);
    w.Num("Face Count", Num(n, 2), 22);
    w.Num("Face Corner Count", Num(n, 3), 88);
    w.Num("Spline Count", Num(n, 4), 0);
    return w.first;
  };
  SaveReloadRow("Domain Size", build, verify, {{"Cube", 1, I(4)}, {"Cube", 2, I(3)}, {"Cube", 3, I(2)}}, {"Cube", 1, I(2)});
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
