// Squad "flow", wave 17: register rows of the SPLIT remainder "saving and reloading the node's settings through .dflow" for six Blender Geometry Nodes
// primitives of the Dino Flow engine (dino8-app/src/flow): Curve Line, Star, Spiral, Mesh Circle, Cube and Ico Sphere.
//
// Each test builds a small graph around the component (typed non-default settings, one of them wired in from a Value or Integer node), solves it with the app's own
// solver, saves it to .dflow text and loads that into a new graph (sq6_splits_flow.h, SaveReloadRow): typed settings come back exactly (compared with the literals
// typed here), editor state, wires and probe values (17-digit numbers, an awkward position) come back, the reloaded graph gives the closed form again, the same graph
// with the settings at their defaults does not, and one graph undo restores a changed setting. The closed forms are written in each test and derived from the
// geometry (law of cosines, the formula of the primitive, lattice counts, the icosahedron volume formula, the divergence theorem over the raw faces), not read back.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

#include "flow/FlowBlenderCommon.h"
#include "sq6_splits_flow.h"

namespace {
using namespace sq6s;

const double kPi = 3.14159265358979323846;

bool Near3(const Point3d& p, double x, double y, double z) { return std::fabs(p.x - x) < 1e-12 && std::fabs(p.y - y) < 1e-12 && std::fabs(p.z - z) < 1e-12; }
bool HasPoint(const dino8::kernel::Mesh& m, double x, double y, double z, double tol) {
  const ON_Mesh& r = m.raw();
  for (int i = 0; i < r.VertexCount(); ++i)
    if (std::fabs(r.m_V[i].x - x) < tol && std::fabs(r.m_V[i].y - y) < tol && std::fabs(r.m_V[i].z - z) < tol) return true;
  return false;
}
// The index of the vertex at a position, or -1.
int IndexAt(const dino8::kernel::Mesh& m, double x, double y, double z, double tol) {
  const ON_Mesh& r = m.raw();
  for (int i = 0; i < r.VertexCount(); ++i)
    if (std::fabs(r.m_V[i].x - x) < tol && std::fabs(r.m_V[i].y - y) < tol && std::fabs(r.m_V[i].z - z) < tol) return i;
  return -1;
}
// True when some face (a wire edge is a face with a repeated vertex) joins the vertices a and b one after the other.
bool HasEdge(const dino8::kernel::Mesh& m, int a, int b) {
  if (a < 0 || b < 0 || a == b) return false;
  const ON_Mesh& r = m.raw();
  for (int f = 0; f < r.FaceCount(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    const int n = q.IsQuad() ? 4 : 3;
    for (int k = 0; k < n; ++k) {
      const int u = q.vi[k], v = q.vi[(k + 1) % n];
      if ((u == a && v == b) || (u == b && v == a)) return true;
    }
  }
  return false;
}
// The number of different undirected edges of the faces of a mesh (a quad has 4, a triangle 3).
int EdgeCount(const dino8::kernel::Mesh& m) {
  const ON_Mesh& r = m.raw();
  std::set<std::pair<int, int>> e;
  for (int f = 0; f < r.FaceCount(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    const int n = q.IsQuad() ? 4 : 3;
    for (int k = 0; k < n; ++k) { const int a = q.vi[k], b = q.vi[(k + 1) % n]; e.insert({std::min(a, b), std::max(a, b)}); }
  }
  return static_cast<int>(e.size());
}
// Area of the faces of a mesh: half the length of the cross product of two edges per triangle (a quad as two triangles).
double MeshArea(const dino8::kernel::Mesh& m) {
  const ON_Mesh& r = m.raw();
  auto tri = [&](int a, int b, int c) {
    const ON_3dVector u(r.m_V[b].x - r.m_V[a].x, r.m_V[b].y - r.m_V[a].y, r.m_V[b].z - r.m_V[a].z), v(r.m_V[c].x - r.m_V[a].x, r.m_V[c].y - r.m_V[a].y, r.m_V[c].z - r.m_V[a].z);
    return 0.5 * ON_CrossProduct(u, v).Length();
  };
  double s = 0;
  for (int f = 0; f < r.FaceCount(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    s += tri(q.vi[0], q.vi[1], q.vi[2]);
    if (q.IsQuad()) s += tri(q.vi[0], q.vi[2], q.vi[3]);
  }
  return s;
}
}  // namespace

// D8-BLENDER-GEONODE-0030 (Curve Line), Direction mode. Mode 1, Start (0.1234567891, 2, 3) (more than 6 digits), Direction (3, 4, 12) (length 13), Length 26 wired from a Value node:
// the line ends at Start + (3, 4, 12) / 13 * 26 = Start + (6, 8, 24) = (6.1234567891, 10, 27); two points, one open spline, length 26. The default line runs (0,0,0) to (0,0,1).
D8_EXTRA_TEST(Sq17SplDflowCurveLine) {
  auto build = [](Graph& g, bool on) {
    Node* len = g.Add("Value", -300, 0);
    Node* line = g.Add("Curve Line", 0, 0);
    if (on) {
      Type(len, 0, N(26));
      Type(line, 0, I(1));
      Type(line, 1, P(0.1234567891, 2, 3));
      Type(line, 3, V(3, 4, 12));
    }
    Link(g, len, 0, line, 4);
    return line;
  };
  auto verify = [](const Node& n) {
    Why w;
    const PolyPts c = ReadPoly(Item(n, 0));
    w.Is("the node gave no poly spline", c.ok);
    w.Is("the line is open", !c.closed);
    w.Num("point count", static_cast<double>(c.pts.size()), 2);
    if (c.pts.size() == 2) {
      w.Num("start x", c.pts[0].x, 0.1234567891); w.Num("start y", c.pts[0].y, 2); w.Num("start z", c.pts[0].z, 3);
      w.Num("end x", c.pts[1].x, 6.1234567891); w.Num("end y", c.pts[1].y, 10); w.Num("end z", c.pts[1].z, 27);
      w.Num("length", c.pts[0].DistanceTo(c.pts[1]), 26);
    }
    return w.first;
  };
  SaveReloadRow("Curve Line", build, verify, {{"Value", 0, N(26)}, {"Curve Line", 0, I(1)}, {"Curve Line", 1, P(0.1234567891, 2, 3)}, {"Curve Line", 3, V(3, 4, 12)}}, {"Curve Line", 3, V(0, 0, 1)});
  // Points mode (the default Mode 0): the line from Start (1,2,3), wired from a Construct Point node, to the typed End (4,6,15): its length is sqrt(3^2 + 4^2 + 12^2) = 13
  auto build_pts = [](Graph& g, bool on) {
    Node* s = g.Add("Construct Point", -300, 0);
    Node* line = g.Add("Curve Line", 0, 0);
    if (on) {
      Type(s, 0, N(1)); Type(s, 1, N(2)); Type(s, 2, N(3));
      Type(line, 2, P(4, 6, 15));
    }
    Link(g, s, 0, line, 1);
    return line;
  };
  auto verify_pts = [](const Node& n) {
    Why w;
    const PolyPts c = ReadPoly(Item(n, 0));
    w.Is("the node gave no poly spline", c.ok);
    w.Num("point count", static_cast<double>(c.pts.size()), 2);
    if (c.pts.size() == 2) {
      w.Num("start x", c.pts[0].x, 1); w.Num("start y", c.pts[0].y, 2); w.Num("start z", c.pts[0].z, 3);
      w.Num("end x", c.pts[1].x, 4); w.Num("end y", c.pts[1].y, 6); w.Num("end z", c.pts[1].z, 15);
      w.Num("length", c.pts[0].DistanceTo(c.pts[1]), 13);
    }
    return w.first;
  };
  SaveReloadRow("Curve Line (Points mode)", build_pts, verify_pts, {{"Construct Point", 0, N(1)}, {"Construct Point", 1, N(2)}, {"Construct Point", 2, N(3)}, {"Curve Line", 2, P(4, 6, 15)}}, {"Curve Line", 2, P(4, 6, 16)});
  // the zero-length limit: a line shorter than 1e-12 is flagged, one of exactly 1e-12 and one of 1e-10 are lines; the default line runs (0,0,0) to (0,0,1)
  struct Len { double z; bool ok; };
  for (const Len& w : {Len{0, false}, Len{5e-13, false}, Len{1e-12, true}, Len{1e-10, true}}) {
    Graph g;
    Node* line = g.Add("Curve Line", 0, 0);
    Type(line, 1, P(0, 0, 0)); Type(line, 2, P(0, 0, w.z));
    Solve(g);
    const PolyPts c = ReadPoly(Item(*line, 0));
    Chk(w.ok ? (c.ok && c.pts.size() == 2 && line->error.empty()) : (!c.ok && !line->error.empty()), "a line from (0,0,0) to (0,0," + Fmt(w.z) + ") is " + (w.ok ? "made" : "flagged, no line"));
  }
  {
    Graph g;
    Node* line = g.Add("Curve Line", 0, 0);
    Solve(g);
    const PolyPts c = ReadPoly(Item(*line, 0));
    Chk(c.ok && c.pts.size() == 2 && Near3(c.pts[0], 0, 0, 0) && Near3(c.pts[1], 0, 0, 1), "the default line runs (0,0,0) to (0,0,1)");
  }
}

// D8-BLENDER-GEONODE-0036 (Star). Points 5 (wired from an Integer node), Inner Radius 1, Outer Radius 3, Twist 0.3: ten vertices, outer vertex i at (3 cos(2 pi i / 5), 3 sin(2 pi i / 5)) and
// inner vertex i at (cos(2 pi (i + 1/2) / 5 + 0.3), sin(...)), alternating outer, inner; the edge from an outer vertex to the inner one after it has length sqrt(ro^2 + ri^2 - 2 ro ri cos(pi/5 + tw)) and
// the edge from an inner vertex to the next outer one sqrt(ro^2 + ri^2 - 2 ro ri cos(pi/5 - tw)) (law of cosines); the curve is closed; all z = 0.
D8_EXTRA_TEST(Sq17SplDflowStar) {
  auto build = [](Graph& g, bool on) {
    Node* pts = g.Add("Integer", -300, 0);
    Node* star = g.Add("Star", 0, 0);
    if (on) {
      Type(pts, 0, I(5));
      Type(star, 1, N(1));
      Type(star, 2, N(3));
      Type(star, 3, N(0.3));
    }
    Link(g, pts, 0, star, 0);
    return star;
  };
  auto verify = [](const Node& n) {
    Why w;
    const PolyPts c = ReadPoly(Item(n, 0));
    w.Is("the node gave no poly spline", c.ok);
    w.Is("the star is closed", c.closed);
    w.Num("vertex count", static_cast<double>(c.pts.size()), 10);
    const double ro = 3, ri = 1, tw = 0.3;
    if (c.pts.size() == 10) {
      for (int i = 0; i < 5; ++i) {
        const double to = 2 * kPi * i / 5, ti = 2 * kPi * (i + 0.5) / 5 + tw;
        const Point3d& po = c.pts[static_cast<size_t>(2 * i)];
        const Point3d& pi_ = c.pts[static_cast<size_t>(2 * i + 1)];
        w.Num("outer x", po.x, ro * std::cos(to)); w.Num("outer y", po.y, ro * std::sin(to)); w.Num("outer z", po.z, 0);
        w.Num("inner x", pi_.x, ri * std::cos(ti)); w.Num("inner y", pi_.y, ri * std::sin(ti)); w.Num("inner z", pi_.z, 0);
        const Point3d& next = c.pts[static_cast<size_t>((2 * i + 2) % 10)];
        w.Num("edge outer to inner", po.DistanceTo(pi_), std::sqrt(ro * ro + ri * ri - 2 * ro * ri * std::cos(kPi / 5 + tw)));
        w.Num("edge inner to outer", pi_.DistanceTo(next), std::sqrt(ro * ro + ri * ri - 2 * ro * ri * std::cos(kPi / 5 - tw)));
      }
    }
    return w.first;
  };
  SaveReloadRow("Star", build, verify, {{"Integer", 0, I(5)}, {"Star", 1, N(1)}, {"Star", 2, N(3)}, {"Star", 3, N(0.3)}}, {"Star", 3, N(0)});
  // Points is limited to 3 .. 10000: 3 gives six vertices, 2 and 1 and -4 are read as 3, 10000 gives 20000 vertices, 12000 is read as 10000; the default (nothing typed) is 8 points
  struct Cnt { long long typed; int vertices; };
  for (const Cnt& w : {Cnt{3, 6}, Cnt{2, 6}, Cnt{1, 6}, Cnt{-4, 6}, Cnt{10000, 20000}, Cnt{12000, 20000}, Cnt{4, 8}}) {
    Graph g;
    Node* star = g.Add("Star", 0, 0);
    Type(star, 0, I(w.typed));
    Solve(g);
    const PolyPts c = ReadPoly(Item(*star, 0));
    Chk(c.ok && c.closed && static_cast<int>(c.pts.size()) == w.vertices, "Points " + std::to_string(w.typed) + " gives " + std::to_string(w.vertices) + " vertices in a closed star (got " + std::to_string(c.pts.size()) + ")");
  }
  {
    Graph g;
    Node* star = g.Add("Star", 0, 0);
    Solve(g);
    const PolyPts c = ReadPoly(Item(*star, 0));
    Chk(c.ok && c.closed && c.pts.size() == 16 && Near3(c.pts[0], 2, 0, 0) && std::fabs(c.pts[1].x - std::cos(kPi / 8)) < 1e-12 && std::fabs(c.pts[1].y - std::sin(kPi / 8)) < 1e-12, "the default star: 8 points, outer radius 2 at (2,0,0), inner radius 1 half a step later: 16 vertices");
  }
}

// D8-BLENDER-GEONODE-0034 (Spiral). Resolution 4, Rotations 2 (wired from a Value node), Start Radius 1, End Radius 3, Height 4, Reverse on: n = 4 x 2 = 8 edges, nine points; point i lies at angle -2 pi x 2 i / 8 = -pi i / 2
// (clockwise because of Reverse), radius 1 + 2 i / 8 and height 4 i / 8: (1 + i/4) (cos(-pi i / 2), sin(-pi i / 2)), z = i / 2. The default spiral is counter-clockwise and does not meet this.
D8_EXTRA_TEST(Sq17SplDflowSpiral) {
  auto build = [](Graph& g, bool on) {
    Node* rot = g.Add("Value", -300, 0);
    Node* sp = g.Add("Spiral", 0, 0);
    if (on) {
      Type(rot, 0, N(2));
      Type(sp, 0, I(4));
      Type(sp, 2, N(1));
      Type(sp, 3, N(3));
      Type(sp, 4, N(4));
      Type(sp, 5, B(true));
    }
    Link(g, rot, 0, sp, 1);
    return sp;
  };
  auto verify = [](const Node& n) {
    Why w;
    const PolyPts c = ReadPoly(Item(n, 0));
    w.Is("the node gave no poly spline", c.ok);
    w.Is("the spiral is open", !c.closed);
    w.Num("point count", static_cast<double>(c.pts.size()), 9);
    if (c.pts.size() == 9) {
      for (int i = 0; i < 9; ++i) {
        const double ang = -kPi * i / 2.0, rad = 1.0 + 2.0 * i / 8.0;
        const Point3d& p = c.pts[static_cast<size_t>(i)];
        w.Num("x", p.x, rad * std::cos(ang)); w.Num("y", p.y, rad * std::sin(ang)); w.Num("z", p.z, 4.0 * i / 8.0);
      }
    }
    return w.first;
  };
  SaveReloadRow("Spiral", build, verify, {{"Value", 0, N(2)}, {"Spiral", 0, I(4)}, {"Spiral", 2, N(1)}, {"Spiral", 3, N(3)}, {"Spiral", 4, N(4)}, {"Spiral", 5, B(true)}}, {"Spiral", 5, B(false)});
  // the edge count n = max(1, floor(Resolution x Rotations)) with Resolution 1 or more: Resolution 1, Rotations 3 -> n = 3, points (1 + 2 i/3, 0, 4 i/3) (every point at angle 2 pi i); Resolution 0 is read as 1 (same spiral);
  // Resolution 1, Rotations 1/4 -> floor(1/4) = 0, so one edge: (1,0,0) and a quarter turn at the end radius (0, 3, 4); Rotations 1/2 -> (1,0,0) and (-3,0,4)
  struct Sp { long long res; double rot; std::vector<std::vector<double>> pts; };
  const Sp sps[] = {
      {1, 3, {{1, 0, 0}, {1 + 2.0 / 3, 0, 4.0 / 3}, {1 + 4.0 / 3, 0, 8.0 / 3}, {3, 0, 4}}},
      {0, 3, {{1, 0, 0}, {1 + 2.0 / 3, 0, 4.0 / 3}, {1 + 4.0 / 3, 0, 8.0 / 3}, {3, 0, 4}}},
      {1, 0.25, {{1, 0, 0}, {0, 3, 4}}},
      {1, 0.5, {{1, 0, 0}, {-3, 0, 4}}},
  };
  for (const Sp& w : sps) {
    Graph g;
    Node* sp = g.Add("Spiral", 0, 0);
    Type(sp, 0, I(w.res)); Type(sp, 1, N(w.rot)); Type(sp, 2, N(1)); Type(sp, 3, N(3)); Type(sp, 4, N(4));
    Solve(g);
    const PolyPts c = ReadPoly(Item(*sp, 0));
    bool ok = c.ok && c.pts.size() == w.pts.size();
    for (size_t i = 0; ok && i < w.pts.size(); ++i) ok = std::fabs(c.pts[i].x - w.pts[i][0]) < 1e-9 && std::fabs(c.pts[i].y - w.pts[i][1]) < 1e-9 && std::fabs(c.pts[i].z - w.pts[i][2]) < 1e-9;
    Chk(ok, "Resolution " + std::to_string(w.res) + ", Rotations " + Fmt(w.rot) + " gives " + std::to_string(w.pts.size()) + " points on the spiral formula");
  }
  {
    // no length at all (both radii 0, height 0) is flagged
    Graph g;
    Node* sp = g.Add("Spiral", 0, 0);
    Type(sp, 2, N(0)); Type(sp, 3, N(0)); Type(sp, 4, N(0));
    Solve(g);
    Chk(!sp->error.empty() && !ReadPoly(Item(*sp, 0)).ok, "a spiral of zero length (radii 0, height 0) is flagged, no curve");
  }
}

// D8-BLENDER-GEONODE-0165 (Mesh Circle), triangle-fan fill. Vertices 6 (wired from an Integer node), Radius 3, Fill Type 2: 7 vertices (six on the circle at (3 cos(2 pi j / 6), 3 sin(2 pi j / 6), 0) and the centre), 6 triangles,
// 12 different edges (6 rim + 6 spokes), every triangle faces +Z (counter-clockwise seen from above), and the total area is the regular hexagon's (n/2) r^2 sin(2 pi / n) = 3 x 9 x sqrt 3 / 2 = 23.3826859 (single precision vertices: 1e-4).
D8_EXTRA_TEST(Sq17SplDflowMeshCircle) {
  auto build = [](Graph& g, bool on) {
    Node* cnt = g.Add("Integer", -300, 0);
    Node* mc = g.Add("Mesh Circle", 0, 0);
    if (on) {
      Type(cnt, 0, I(6));
      Type(mc, 1, N(3));
      Type(mc, 2, I(2));
    }
    Link(g, cnt, 0, mc, 0);
    return mc;
  };
  auto verify = [](const Node& n) {
    Why w;
    const Value m = Item(n, 0);
    w.Is("the node gave no mesh", m.kind == Kind::Mesh && m.mesh);
    if (m.kind == Kind::Mesh && m.mesh) {
      w.Num("vertex count", m.mesh->VertexCount(), 7);
      w.Num("face count", m.mesh->FaceCount(), 6);
      w.Num("edge count", EdgeCount(*m.mesh), 12);
      w.Num("area", MeshArea(*m.mesh), 3.0 * 9.0 * std::sqrt(3.0) / 2.0, 1e-4);
      int hits = 0;
      for (int j = 0; j < 6; ++j) if (HasPoint(*m.mesh, 3 * std::cos(2 * kPi * j / 6), 3 * std::sin(2 * kPi * j / 6), 0, 1e-5)) ++hits;
      w.Num("rim points found among the vertices", hits, 6);
      w.Is("the centre vertex is there", HasPoint(*m.mesh, 0, 0, 0, 1e-5));
      // every triangle runs counter-clockwise seen from +Z: the z of the cross product of its first two edges is positive
      const ON_Mesh& rm = m.mesh->raw();
      int up = 0;
      for (int f = 0; f < rm.FaceCount(); ++f) {
        const ON_MeshFace& q = rm.m_F[f];
        const double ux = rm.m_V[q.vi[1]].x - rm.m_V[q.vi[0]].x, uy = rm.m_V[q.vi[1]].y - rm.m_V[q.vi[0]].y, vx = rm.m_V[q.vi[2]].x - rm.m_V[q.vi[0]].x, vy = rm.m_V[q.vi[2]].y - rm.m_V[q.vi[0]].y;
        if (ux * vy - uy * vx > 0) ++up;
      }
      w.Num("triangles facing +Z", up, 6);
    }
    return w.first;
  };
  SaveReloadRow("Mesh Circle", build, verify, {{"Integer", 0, I(6)}, {"Mesh Circle", 1, N(3)}, {"Mesh Circle", 2, I(2)}}, {"Mesh Circle", 2, I(0)});
  // the other fills and the limits, counted the way Blender counts a mesh (an n-gon is one face with n corners; a wire edge is an edge only):
  // Fill Type 0 (none, the default): n points, n edges, no face; 1 (n-gon): n points, n edges, 1 face, n corners; 2 (fan): n + 1 points, 2 n edges, n faces, 3 n corners;
  // Fill Type below 0 is read as 0 and above 2 as 2; Vertices is limited to 3 .. 10000 (2 is read as 3, 12000 as 10000); the default is 32 vertices of radius 1, no fill
  struct Mc { long long n, fill; long long pts, edges, faces, corners; };
  const Mc mcs[] = {
      {6, 0, 6, 6, 0, 0}, {6, 1, 6, 6, 1, 6}, {6, 2, 7, 12, 6, 18}, {6, -3, 6, 6, 0, 0}, {6, 9, 7, 12, 6, 18},
      {2, 0, 3, 3, 0, 0}, {3, 1, 3, 3, 1, 3}, {12000, 0, 10000, 10000, 0, 0}, {5, 2, 6, 10, 5, 15},
  };
  for (const Mc& w : mcs) {
    Graph g;
    Node* mc = g.Add("Mesh Circle", 0, 0);
    Type(mc, 0, I(w.n)); Type(mc, 1, N(3)); Type(mc, 2, I(w.fill));
    Solve(g);
    const Value m = Item(*mc, 0);
    const dino8::flow::bl::MeshCounts k = m.mesh ? dino8::flow::bl::CountMesh(m.mesh->raw()) : dino8::flow::bl::MeshCounts{};
    Chk(m.mesh && k.points == w.pts && k.edges == w.edges && k.faces == w.faces && k.corners == w.corners,
        "Vertices " + std::to_string(w.n) + ", Fill Type " + std::to_string(w.fill) + ": " + std::to_string(w.pts) + " points, " + std::to_string(w.edges) + " edges, " + std::to_string(w.faces) + " faces, " + std::to_string(w.corners) + " corners (got " +
            std::to_string(k.points) + ", " + std::to_string(k.edges) + ", " + std::to_string(k.faces) + ", " + std::to_string(k.corners) + ")");
  }
  {
    // who is joined to whom: Fill Type 0 joins each rim point to the next one and to no other (6 points, radius 3); Fill Type 2 also joins the centre to every rim point
    for (int fill : {0, 2}) {
      Graph g;
      Node* mc = g.Add("Mesh Circle", 0, 0);
      Type(mc, 0, I(6)); Type(mc, 1, N(3)); Type(mc, 2, I(fill));
      Solve(g);
      const Value m = Item(*mc, 0);
      bool ring_ok = m.mesh != nullptr, no_chord = m.mesh != nullptr, spokes = m.mesh != nullptr;
      int idx[6] = {-1, -1, -1, -1, -1, -1};
      if (m.mesh) for (int j = 0; j < 6; ++j) idx[j] = IndexAt(*m.mesh, 3 * std::cos(2 * kPi * j / 6), 3 * std::sin(2 * kPi * j / 6), 0, 1e-5);
      const int ctr = m.mesh ? IndexAt(*m.mesh, 0, 0, 0, 1e-5) : -1;
      for (int j = 0; m.mesh && j < 6; ++j) {
        ring_ok = ring_ok && HasEdge(*m.mesh, idx[j], idx[(j + 1) % 6]);
        no_chord = no_chord && !HasEdge(*m.mesh, idx[j], idx[(j + 2) % 6]) && !HasEdge(*m.mesh, idx[j], idx[(j + 3) % 6]);
        spokes = spokes && HasEdge(*m.mesh, ctr, idx[j]);
      }
      Chk(ring_ok && no_chord, "Fill Type " + std::to_string(fill) + ": each rim point is joined to the next one (j, j + 1) and to no other rim point");
      Chk(fill == 2 ? spokes : (ctr < 0), fill == 2 ? "Fill Type 2: the centre is joined to all six rim points" : "Fill Type 0 has no centre vertex");
    }
  }
  {
    Graph g;
    Node* mc = g.Add("Mesh Circle", 0, 0);
    Solve(g);
    const Value m = Item(*mc, 0);
    const dino8::flow::bl::MeshCounts k = m.mesh ? dino8::flow::bl::CountMesh(m.mesh->raw()) : dino8::flow::bl::MeshCounts{};
    Chk(m.mesh && k.points == 32 && k.edges == 32 && k.faces == 0 && HasPoint(*m.mesh, 1, 0, 0, 1e-6), "the default circle: 32 points on radius 1 starting at (1,0,0), 32 edges, no face");
    Chk(m.mesh && HasPoint(*m.mesh, std::cos(2 * kPi * 8 / 32), std::sin(2 * kPi * 8 / 32), 0, 1e-6), "the default circle has the point at a quarter turn, (0,1,0)");
  }
}

// D8-BLENDER-GEONODE-0167 (Cube). Size (2, 4, 6), 3 x 3 x 3 lattice points (wired from an Integer node for Vertices X): the surface lattice has V = 27 - 1 = 26 vertices (8 corners, 12 edge midpoints, 6 face centres) and
// F = 2 (2 x 2 + 2 x 2 + 2 x 2) = 24 quads, 48 different edges (Euler: V - E + F = 2), volume 2 x 4 x 6 = 48 (divergence theorem over the raw faces), and every point (a, b, c) with a in {-1, 0, 1}, b in {-2, 0, 2}, c in {-3, 0, 3},
// except the centre, is a vertex.
D8_EXTRA_TEST(Sq17SplDflowCube) {
  auto build = [](Graph& g, bool on) {
    Node* nx = g.Add("Integer", -300, 0);
    Node* cube = g.Add("Cube", 0, 0);
    if (on) {
      Type(nx, 0, I(3));
      Type(cube, 0, V(2, 4, 6));
      Type(cube, 2, I(3));
      Type(cube, 3, I(3));
    }
    Link(g, nx, 0, cube, 1);
    return cube;
  };
  auto verify = [](const Node& n) {
    Why w;
    const Value m = Item(n, 0);
    w.Is("the node gave no mesh", m.kind == Kind::Mesh && m.mesh);
    if (m.kind == Kind::Mesh && m.mesh) {
      w.Num("vertex count", m.mesh->VertexCount(), 26);
      w.Num("face count", m.mesh->FaceCount(), 24);
      w.Num("edge count", EdgeCount(*m.mesh), 48);
      w.Num("volume", MeshVolume(*m.mesh), 48.0, 1e-4);
      int hits = 0, centre = 0;
      for (int a = -1; a <= 1; ++a)
        for (int b = -1; b <= 1; ++b)
          for (int c = -1; c <= 1; ++c) {
            if (a == 0 && b == 0 && c == 0) { centre = HasPoint(*m.mesh, 0, 0, 0, 1e-5) ? 1 : 0; continue; }
            if (HasPoint(*m.mesh, a * 1.0, b * 2.0, c * 3.0, 1e-5)) ++hits;
          }
      w.Num("lattice points found among the vertices", hits, 26);
      w.Num("the centre is not a vertex", centre, 0);
    }
    return w.first;
  };
  SaveReloadRow("Cube", build, verify, {{"Integer", 0, I(3)}, {"Cube", 0, V(2, 4, 6)}, {"Cube", 2, I(3)}, {"Cube", 3, I(3)}}, {"Cube", 2, I(2)});
  // the default cube (size 1, 2 x 2 x 2 lattice points): the 8 corners (+-1/2, +-1/2, +-1/2), 6 quads, 12 edges, volume 1;
  // an uneven lattice: size (3,5,7) with 2 x 3 x 4 points: all 24 lattice points x in {-3/2, 3/2}, y in {-5/2, 0, 5/2}, z in {-7/2, -7/6, 7/6, 7/2} are vertices (V = 24 - 0 = 24), F = 2 (1 x 2 + 2 x 3 + 1 x 3) = 22, volume 105;
  // a count below 2 is read as 2, and above 100 as 100 (V = 100 x 2 x 2 = 400 for 150 x 2 x 2)
  {
    Graph g;
    Node* cube = g.Add("Cube", 0, 0);
    Solve(g);
    const Value m = Item(*cube, 0);
    bool corners = m.mesh != nullptr;
    for (int a = -1; corners && a <= 1; a += 2) for (int b = -1; corners && b <= 1; b += 2) for (int c = -1; corners && c <= 1; c += 2) corners = HasPoint(*m.mesh, a * 0.5, b * 0.5, c * 0.5, 1e-6);
    Chk(m.mesh && corners && m.mesh->VertexCount() == 8 && m.mesh->FaceCount() == 6 && EdgeCount(*m.mesh) == 12 && std::fabs(MeshVolume(*m.mesh) - 1.0) < 1e-5, "the default cube: 8 corners at +-1/2, 6 quads, 12 edges, volume 1");
  }
  {
    Graph g;
    Node* cube = g.Add("Cube", 0, 0);
    Type(cube, 0, V(3, 5, 7)); Type(cube, 1, I(2)); Type(cube, 2, I(3)); Type(cube, 3, I(4));
    Solve(g);
    const Value m = Item(*cube, 0);
    int hits = 0;
    const double ys[3] = {-2.5, 0, 2.5}, zs[4] = {-3.5, -7.0 / 6.0, 7.0 / 6.0, 3.5};
    if (m.mesh) for (double x : {-1.5, 1.5}) for (double y : ys) for (double z : zs) if (HasPoint(*m.mesh, x, y, z, 1e-5)) ++hits;
    Chk(m.mesh && hits == 24 && m.mesh->VertexCount() == 24 && m.mesh->FaceCount() == 22 && std::fabs(MeshVolume(*m.mesh) - 105.0) < 1e-4, "size (3,5,7) with 2 x 3 x 4 points: the 24 lattice points are the vertices, 22 quads, volume 105");
  }
  struct Cl { long long n; int vertices; };
  for (const Cl& w : {Cl{1, 8}, Cl{0, 8}, Cl{-5, 8}, Cl{150, 400}}) {
    for (int axis = 0; axis < 3; ++axis) {
      Graph g;
      Node* cube = g.Add("Cube", 0, 0);
      for (int k = 0; k < 3; ++k) Type(cube, 1 + k, I(k == axis ? w.n : 2));
      Solve(g);
      const Value m = Item(*cube, 0);
      Chk(m.mesh && m.mesh->VertexCount() == w.vertices, std::string("Vertices ") + "XYZ"[axis] + " " + std::to_string(w.n) + " with 2 points in the other two directions gives " + std::to_string(w.vertices) + " vertices (limits 2 and 100) (got " + std::to_string(m.mesh ? m.mesh->VertexCount() : -1) + ")");
    }
  }
}

// D8-BLENDER-GEONODE-0171 (Ico Sphere). Radius 2 (wired from a Value node), Subdivisions 1: the icosahedron: 12 vertices, 20 triangles, 30 different edges, every vertex at distance 2 from the origin, edge a = 4 R / sqrt(10 + 2 sqrt 5),
// volume 5 (3 + sqrt 5) a^3 / 12 (divergence theorem over the raw faces), surface 5 sqrt 3 a^2. The default (radius 1) does not meet this.
D8_EXTRA_TEST(Sq17SplDflowIcoSphere) {
  auto build = [](Graph& g, bool on) {
    Node* rad = g.Add("Value", -300, 0);
    Node* ico = g.Add("Ico Sphere", 0, 0);
    if (on) {
      Type(rad, 0, N(2));
      Type(ico, 1, I(1));
    }
    Link(g, rad, 0, ico, 0);
    return ico;
  };
  auto verify = [](const Node& n) {
    Why w;
    const Value m = Item(n, 0);
    w.Is("the node gave no mesh", m.kind == Kind::Mesh && m.mesh);
    if (m.kind == Kind::Mesh && m.mesh) {
      const double a = 4.0 * 2.0 / std::sqrt(10.0 + 2.0 * std::sqrt(5.0));
      w.Num("vertex count", m.mesh->VertexCount(), 12);
      w.Num("face count", m.mesh->FaceCount(), 20);
      w.Num("edge count", EdgeCount(*m.mesh), 30);
      w.Num("volume", MeshVolume(*m.mesh), 5.0 * (3.0 + std::sqrt(5.0)) * a * a * a / 12.0, 1e-4);
      w.Num("area", MeshArea(*m.mesh), 5.0 * std::sqrt(3.0) * a * a, 1e-4);
      const ON_Mesh& r = m.mesh->raw();
      double worst = 0;
      for (int i = 0; i < r.VertexCount(); ++i) worst = std::max(worst, std::fabs(std::sqrt(static_cast<double>(r.m_V[i].x) * r.m_V[i].x + static_cast<double>(r.m_V[i].y) * r.m_V[i].y + static_cast<double>(r.m_V[i].z) * r.m_V[i].z) - 2.0));
      w.Num("worst distance of a vertex from the radius 2", worst, 0, 1e-6);
    }
    return w.first;
  };
  SaveReloadRow("Ico Sphere", build, verify, {{"Value", 0, N(2)}, {"Ico Sphere", 1, I(1)}}, {"Ico Sphere", 1, I(2)});
  // Subdivisions 2 (typed): every triangle split in four and the new points pushed onto the sphere: V = 10 x 4 + 2 = 42, F = 20 x 4 = 80, E = 3F/2 = 120 (Euler 42 - 120 + 80 = 2), all 42 vertices
  // at distance 2, the 12 icosahedron vertices (0,0,+-2) and so on are still vertices, and the volume lies between the icosahedron's and the sphere's 4/3 pi 8.
  auto build2 = [](Graph& g, bool on) {
    Node* rad = g.Add("Value", -300, 0);
    Node* ico = g.Add("Ico Sphere", 0, 0);
    if (on) {
      Type(rad, 0, N(2));
      Type(ico, 1, I(2));
    }
    Link(g, rad, 0, ico, 0);
    return ico;
  };
  auto verify2 = [](const Node& n) {
    Why w;
    const Value m = Item(n, 0);
    w.Is("the node gave no mesh", m.kind == Kind::Mesh && m.mesh);
    if (m.kind == Kind::Mesh && m.mesh) {
      w.Num("vertex count", m.mesh->VertexCount(), 42);
      w.Num("face count", m.mesh->FaceCount(), 80);
      w.Num("edge count", EdgeCount(*m.mesh), 120);
      const ON_Mesh& r = m.mesh->raw();
      double worst = 0;
      for (int i = 0; i < r.VertexCount(); ++i) worst = std::max(worst, std::fabs(std::sqrt(static_cast<double>(r.m_V[i].x) * r.m_V[i].x + static_cast<double>(r.m_V[i].y) * r.m_V[i].y + static_cast<double>(r.m_V[i].z) * r.m_V[i].z) - 2.0));
      w.Num("worst distance of a vertex from the radius 2", worst, 0, 1e-6);
      w.Is("the pole (0,0,2) is a vertex", HasPoint(*m.mesh, 0, 0, 2, 1e-5));
      w.Is("the pole (0,0,-2) is a vertex", HasPoint(*m.mesh, 0, 0, -2, 1e-5));
      const double a = 4.0 * 2.0 / std::sqrt(10.0 + 2.0 * std::sqrt(5.0)), vol = MeshVolume(*m.mesh);
      w.Is("the volume is above the icosahedron's", vol > 5.0 * (3.0 + std::sqrt(5.0)) * a * a * a / 12.0 + 1e-3);
      w.Is("the volume is below the sphere's", vol < 4.0 / 3.0 * kPi * 8.0 - 1e-3);
    }
    return w.first;
  };
  SaveReloadRow("Ico Sphere (2 subdivisions)", build2, verify2, {{"Value", 0, N(2)}, {"Ico Sphere", 1, I(2)}}, {"Ico Sphere", 1, I(1)});
  // Subdivisions below 1 is read as 1 (the icosahedron), 3 gives 10 x 16 + 2 = 162 vertices and 20 x 16 = 320 faces; the default is the unit icosahedron (12 vertices at distance 1, poles (0,0,+-1))
  for (long long sub : {0LL, -2LL}) {
    Graph g;
    Node* ico = g.Add("Ico Sphere", 0, 0);
    Type(ico, 1, I(sub));
    Solve(g);
    const Value m = Item(*ico, 0);
    Chk(m.mesh && m.mesh->VertexCount() == 12 && m.mesh->FaceCount() == 20, "Subdivisions " + std::to_string(sub) + " is read as 1: 12 vertices, 20 triangles");
  }
  {
    Graph g;
    Node* ico = g.Add("Ico Sphere", 0, 0);
    Type(ico, 1, I(3));
    Solve(g);
    const Value m = Item(*ico, 0);
    Chk(m.mesh && m.mesh->VertexCount() == 162 && m.mesh->FaceCount() == 320 && EdgeCount(*m.mesh) == 480, "Subdivisions 3: 162 vertices, 320 triangles, 480 edges");
    Graph d;
    Node* def = d.Add("Ico Sphere", 0, 0);
    Solve(d);
    const Value dm = Item(*def, 0);
    Chk(dm.mesh && dm.mesh->VertexCount() == 12 && HasPoint(*dm.mesh, 0, 0, 1, 1e-6) && HasPoint(*dm.mesh, 0, 0, -1, 1e-6), "the default Ico Sphere: 12 vertices, radius 1, poles (0,0,+-1)");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
