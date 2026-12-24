// Squad "flow", wave 24, geometry components: Sphere 4Pt, Convex Hull 3D, Length Parameter, Rotate 3D and Rectangular Grid.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again.
// Every expected value is a closed form, a hand-worked example or a separate re-derivation written in the test (a quaternion rotation, a bilinear
// patch, a divergence-theorem volume); nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }
bool VecValIs(const Value& v, double x, double y, double z, double tol) { return v.kind == Kind::Vector && Near(v.point.x, x, tol) && Near(v.point.y, y, tol) && Near(v.point.z, z, tol); }

// ---------------------------------------------------------------------------------------------------------------------
// Sphere 4Pt. Clauses: (1) ports A B C D (points) in, Sphere (brep), Centre (point), Radius (number) out; (2) three hand-worked tetrahedra: the right-corner one
// (0,0,0) (2,0,0) (0,4,0) (0,0,6) has centre (1,2,3) and radius sqrt(56)/2 (the far corner of the box is a diameter end); the regular one (1,1,1) (1,-1,-1) (-1,1,-1) (-1,-1,1)
// has centre 0 and radius sqrt 3; one built on a known sphere (centre (-3,5,7.5), radius 2.5) from four directions; (3) the order of the points does not matter; (4) the solid has the
// closed-form volume 4/3 pi r^3 and is centred on the centre; (5) four points in one plane, three on a line and repeated points are refused with no output; (6) the planarity rule is relative:
// at scale 1e6 a lift of 0.1 is flat (refused) and a lift of 10 is a sphere with centre (s/2, s/2, h/2) and radius^2 = s^2/2 + h^2/4; (7) a non-point or non-finite input is refused;
// (8) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowSphere4PtThroughFourPoints) {
  Chk(InPalette("Sphere 4Pt", "Surface", "Primitive"), "Sphere 4Pt is in the palette under Surface > Primitive");
  Chk(Palette("Sphere 4Pt") && PortSignature(Palette("Sphere 4Pt")->inputs) == "A:Point:item, B:Point:item, C:Point:item, D:Point:item" &&
          PortSignature(Palette("Sphere 4Pt")->outputs) == "Sphere:Brep:item, Centre:Point:item, Radius:Number:item",
      "Sphere 4Pt: ports in order");
  auto make = [&](const Point3d& a, const Point3d& b, const Point3d& c, const Point3d& d) {
    auto r = std::make_unique<Rig>("Sphere 4Pt");
    const Point3d p[4] = {a, b, c, d};
    for (int i = 0; i < 4; ++i) r->FeedList(i, {P(p[i].x, p[i].y, p[i].z)});
    return r;
  };
  struct Case { const char* name; Point3d p[4]; Point3d centre; double radius; };
  const double s3 = std::sqrt(3.0);
  // known sphere: centre (-3,5,7.5) radius 2.5, points at centre + r * unit direction (the last direction (-2,2,1)/3 is a unit vector)
  const Point3d kc(-3, 5, 7.5);
  const double kr = 2.5;
  const Case cases[] = {
      {"right-corner tetrahedron", {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(0, 4, 0), Point3d(0, 0, 6)}, Point3d(1, 2, 3), std::sqrt(56.0) / 2},
      {"regular tetrahedron", {Point3d(1, 1, 1), Point3d(1, -1, -1), Point3d(-1, 1, -1), Point3d(-1, -1, 1)}, Point3d(0, 0, 0), s3},
      {"built on a known sphere", {Point3d(kc.x + kr, kc.y, kc.z), Point3d(kc.x, kc.y + kr, kc.z), Point3d(kc.x, kc.y, kc.z + kr),
                                   Point3d(kc.x - kr * 2 / 3, kc.y + kr * 2 / 3, kc.z + kr / 3)}, kc, kr},
  };
  for (const Case& cs : cases) {
    auto r = make(cs.p[0], cs.p[1], cs.p[2], cs.p[3]);
    BothWays(*r, std::string("Sphere 4Pt ") + cs.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty(), what + ": no error (" + x.node->error + ")");
      Chk(PointIs(x.Item(1), cs.centre.x, cs.centre.y, cs.centre.z, 1e-9), what + ": centre " + F(cs.centre.x) + "," + F(cs.centre.y) + "," + F(cs.centre.z));
      Chk(Near(x.Num(2), cs.radius, 1e-9), what + ": radius " + F(cs.radius) + " (got " + F(x.Num(2)) + ")");
      for (int i = 0; i < 4; ++i) Chk(Near(cs.p[i].DistanceTo(Point3d(x.Item(1).point.x, x.Item(1).point.y, x.Item(1).point.z)), x.Num(2), 1e-9), what + ": point " + std::to_string(i) + " is on the sphere");
      const Value sph = x.Item(0);
      Chk(sph.kind == Kind::Brep && sph.brep != nullptr, what + ": the sphere is a solid brep");
      if (sph.brep) {
        const double v = sph.brep->Volume();
        const double want = 4.0 / 3.0 * 3.14159265358979323846 * cs.radius * cs.radius * cs.radius;
        Chk(std::fabs(v - want) <= 1e-5 * want, what + ": volume 4/3 pi r^3 = " + F(want) + " (got " + F(v) + ")");
        ON_BoundingBox bb;
        sph.brep->raw().GetTightBoundingBox(bb);
        Chk(Near(0.5 * (bb.m_min.x + bb.m_max.x), cs.centre.x, 1e-6) && Near(0.5 * (bb.m_min.y + bb.m_max.y), cs.centre.y, 1e-6) && Near(0.5 * (bb.m_min.z + bb.m_max.z), cs.centre.z, 1e-6) &&
                Near(bb.m_max.x - bb.m_min.x, 2 * cs.radius, 1e-6), what + ": the solid is centred on the centre with diameter 2r");
      }
    });
  }
  {  // the order of the four points does not matter
    const Point3d* q = cases[0].p;
    const int perms[][4] = {{3, 2, 1, 0}, {1, 0, 3, 2}, {2, 3, 0, 1}};
    for (const auto& pm : perms) {
      auto r = make(q[pm[0]], q[pm[1]], q[pm[2]], q[pm[3]]);
      r->Solve();
      Chk(PointIs(r->Item(1), 1, 2, 3, 1e-9) && Near(r->Num(2), std::sqrt(56.0) / 2, 1e-9), "Sphere 4Pt: the order of the points does not change the sphere");
    }
  }
  {  // refused: four points in a plane, three on a line, a repeated point
    struct Bad { const char* name; Point3d p[4]; };
    const Bad bad[] = {{"coplanar square", {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 0)}},
                       {"three on a line", {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0), Point3d(0, 1, 1)}},
                       {"repeated point", {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, 0)}},
                       {"tilted plane", {Point3d(0, 0, 0), Point3d(1, 0, 1), Point3d(0, 1, 2), Point3d(1, 1, 3)}}};
    for (const Bad& b : bad) {
      auto r = make(b.p[0], b.p[1], b.p[2], b.p[3]);
      BothWays(*r, std::string("Sphere 4Pt refuses ") + b.name, [&](Rig& x, const std::string& what) {
        Chk(!x.node->error.empty() && x.Out(0).ItemCount() == 0 && x.Out(1).ItemCount() == 0 && x.Out(2).ItemCount() == 0, what + ": flagged, no sphere");
      });
    }
  }
  {  // the planarity rule is relative to the size: flat when six times the tetrahedron volume is below 1e-6 of the cube of the longest edge from A
    const double s = 1e6;
    for (double h : {1e-1, 10.0}) {  // u = (s,0,0), v = (0,s,0), w = (s,s,h): det = s^2 h = 1e11 or 1e13 against 1e-6 * (s sqrt2)^3 = 2.83e12
      auto r = make(Point3d(0, 0, 0), Point3d(s, 0, 0), Point3d(0, s, 0), Point3d(s, s, h));
      r->Solve();
      if (h < 1.0) {
        Chk(!r->node->error.empty() && r->Out(2).ItemCount() == 0, "Sphere 4Pt: a lift of 0.1 at scale 1e6 is flat and refused");
      } else {
        // equidistance from (0,0,0) and (s,s,h): s^2/2 + c^2 = s^2/2 + (h - c)^2, so the centre is (s/2, s/2, h/2) and the radius^2 = s^2/2 + h^2/4
        Chk(r->node->error.empty() && PointIs(r->Item(1), s / 2, s / 2, h / 2, 1e-4), "Sphere 4Pt: a lift of 10 at scale 1e6 gives centre (s/2, s/2, h/2) (got " + F(r->Item(1).point.z) + ")");
        Chk(std::fabs(r->Num(2) - std::sqrt(s * s / 2 + h * h / 4)) < 1e-4, "Sphere 4Pt: radius sqrt(s^2/2 + h^2/4) (got " + F(r->Num(2)) + ")");
      }
    }
    // the same shape scaled down by 1e6 (edge 1): a lift of 1e-4 is a sphere with centre (0.5, 0.5, h/2), a lift of 1e-8 is flat
    auto t = make(Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 1e-4));
    t->Solve();
    Chk(t->node->error.empty() && Near(t->Item(1).point.x, 0.5, 1e-9) && Near(t->Item(1).point.y, 0.5, 1e-9) && Near(t->Item(1).point.z, 0.5e-4, 1e-9) && Near(t->Num(2), std::sqrt(0.5 + 0.25e-8), 1e-9),
        "Sphere 4Pt: a lift of 1e-4 on a unit square is a sphere (the rule is relative)");
    auto t2 = make(Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 1e-8));
    t2->Solve();
    Chk(!t2->node->error.empty() && t2->Out(2).ItemCount() == 0, "Sphere 4Pt: a lift of 1e-8 on a unit square is flat and refused");
  }
  {  // not points, not finite
    Rig r("Sphere 4Pt");
    r.FeedList(0, {P(0, 0, 0)});
    r.FeedList(1, {P(1, 0, 0)});
    r.FeedList(2, {P(0, 1, 0)});
    r.FeedList(3, {T("not a point")});
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(2).ItemCount() == 0, "Sphere 4Pt: an input that is not a point is flagged");
    auto n = make(Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, std::nan("")));
    n->Solve();
    Chk(!n->node->error.empty() && n->Out(2).ItemCount() == 0, "Sphere 4Pt: a point with a NaN coordinate is flagged");
    auto inf = make(Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, 1.0 / 0.0 * 1.0));
    inf->Solve();
    Chk(!inf->node->error.empty() && inf->Out(2).ItemCount() == 0, "Sphere 4Pt: a point at infinity is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Convex Hull 3D. Clauses: (1) ports Points (list) in; Hull (mesh) and Vertices (points) out; (2) the 8 corners of a cube of side 2 with interior points, face centres, edge midpoints and repeated corners give a
// hull of 8 vertices and 12 triangles, a closed surface (every edge in two faces: V - E + F = 2) with outward faces, volume 8 and area 24; the Vertices are exactly the 8 corners; (3) the twelve corners of a regular icosahedron
// (0, +-1, +-phi) and cyclic permutations: 12 vertices, 20 triangles, volume 5/12 (3 + sqrt 5) a^3 for the edge a = 2; (4) a tetrahedron with one point inside it: 4 vertices, 4 faces, volume |det|/6; (5) every input point
// lies inside or on every face plane of its hull (up to 1e-9), so the hull contains them all; the hull of translated or scaled points is the translated or scaled hull (scale 3 gives 27 times the volume);
// (6) fewer than four points, four points in a plane, a line, a point that is not a finite point are refused, no mesh; (7) the flatness rule is relative to the extent: a unit square with a fifth point lifted by 1e-10 is flat and
// refused, lifted by 1e-6 gives a pyramid of volume 1e-6/3; (8) the same after .dflow save and load.
struct MeshFacts { int verts = 0, faces = 0, edges = 0; double volume = 0, area = 0; bool closed = false, triangles = true; double max_plane_excess = -1e300; };

MeshFacts Facts(const Value& v, const std::vector<Point3d>& inputs) {
  MeshFacts f;
  if (v.kind != Kind::Mesh || !v.mesh) return f;
  const ON_Mesh& m = v.mesh->raw();
  f.verts = m.VertexCount();
  f.faces = m.FaceCount();
  std::map<std::pair<int, int>, int> directed;
  std::vector<Point3d> pv;
  for (int i = 0; i < f.verts; ++i) pv.push_back(Point3d(m.m_V[i].x, m.m_V[i].y, m.m_V[i].z));
  for (int i = 0; i < f.faces; ++i) {
    const ON_MeshFace& fc = m.m_F[i];
    if (fc.IsQuad()) f.triangles = false;
    const Point3d a = pv[fc.vi[0]], b = pv[fc.vi[1]], c = pv[fc.vi[2]];
    f.volume += (a.x * (b.y * c.z - b.z * c.y) - a.y * (b.x * c.z - b.z * c.x) + a.z * (b.x * c.y - b.y * c.x)) / 6.0;  // signed tetrahedron against the origin
    const Vector3d n = ON_CrossProduct(b - a, c - a);
    f.area += 0.5 * n.Length();
    Vector3d u = n;
    if (u.Unitize()) for (const Point3d& p : inputs) f.max_plane_excess = std::max(f.max_plane_excess, (p - a) * u);  // positive: the point is outside this face
    for (int e = 0; e < 3; ++e) ++directed[{fc.vi[e], fc.vi[(e + 1) % 3]}];
  }
  std::set<std::pair<int, int>> und;
  bool closed = !directed.empty();
  for (const auto& d : directed) {
    und.insert({std::min(d.first.first, d.first.second), std::max(d.first.first, d.first.second)});
    if (d.second != 1 || directed.count({d.first.second, d.first.first}) != 1) closed = false;  // every edge walked once each way
  }
  f.edges = static_cast<int>(und.size());
  f.closed = closed;
  return f;
}

std::set<std::string> PointSet(const std::vector<Value>& vs) {
  std::set<std::string> s;
  for (const Value& v : vs) s.insert(F(std::round(v.point.x * 1e6) / 1e6 + 0.0) + "," + F(std::round(v.point.y * 1e6) / 1e6 + 0.0) + "," + F(std::round(v.point.z * 1e6) / 1e6 + 0.0));
  return s;
}

D8_EXTRA_TEST(Sq24FlowConvexHull3DClosedFormSolids) {
  Chk(InPalette("Convex Hull 3D", "Mesh", "Triangulation"), "Convex Hull 3D is in the palette under Mesh > Triangulation");
  Chk(Palette("Convex Hull 3D") && PortSignature(Palette("Convex Hull 3D")->inputs) == "Points:Point:list" && PortSignature(Palette("Convex Hull 3D")->outputs) == "Hull:Mesh:item, Vertices:Point:item",
      "Convex Hull 3D: ports in order");
  auto run = [&](const std::vector<Point3d>& pts) {
    auto r = std::make_unique<Rig>("Convex Hull 3D");
    std::vector<Value> v;
    for (const Point3d& p : pts) v.push_back(P(p.x, p.y, p.z));
    r->FeedList(0, v);
    return r;
  };
  // the cube of side 2 centred on the origin, with extra points that must not become corners
  std::vector<Point3d> cube;
  for (int i = 0; i < 8; ++i) cube.push_back(Point3d(i & 1 ? 1 : -1, i & 2 ? 1 : -1, i & 4 ? 1 : -1));
  std::vector<Point3d> cube_extra = cube;
  for (const Point3d& p : {Point3d(0, 0, 0), Point3d(0.5, -0.25, 0.1), Point3d(1, 0, 0), Point3d(0, -1, 0), Point3d(0, 0, 1), Point3d(1, 1, 0), Point3d(-1, 0, 1), Point3d(1, -1, -1), Point3d(-1, -1, -1)})
    cube_extra.push_back(p);  // interior, face centres, edge midpoints, two repeated corners
  {
    auto r = run(cube_extra);
    BothWays(*r, "Convex Hull 3D cube", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty(), what + ": no error (" + x.node->error + ")");
      const MeshFacts f = Facts(x.Item(0), cube_extra);
      Chk(f.triangles && f.verts == 8 && f.faces == 12, what + ": 8 vertices and 12 triangles (got " + std::to_string(f.verts) + " and " + std::to_string(f.faces) + ")");
      Chk(f.closed && f.verts - f.edges + f.faces == 2, what + ": a closed surface, V - E + F = 2");
      Chk(Near(f.volume, 8.0, 1e-9) && Near(f.area, 24.0, 1e-9), what + ": volume 8 (outward faces) and area 24 (got " + F(f.volume) + ", " + F(f.area) + ")");
      Chk(f.max_plane_excess <= 1e-9, what + ": every input point is inside every face plane (excess " + F(f.max_plane_excess) + ")");
      Chk(PointSet(x.Items(1)) == PointSet([&] { std::vector<Value> v; for (const Point3d& p : cube) v.push_back(P(p.x, p.y, p.z)); return v; }()) && x.Items(1).size() == 8, what + ": Vertices are exactly the 8 corners");
    });
  }
  {  // regular icosahedron, edge 2: vertices (0, +-1, +-phi) and cyclic permutations
    const double phi = (1.0 + std::sqrt(5.0)) / 2.0;
    std::vector<Point3d> ico;
    for (int a = -1; a <= 1; a += 2)
      for (int b = -1; b <= 1; b += 2) {
        ico.push_back(Point3d(0, a, b * phi));
        ico.push_back(Point3d(a, b * phi, 0));
        ico.push_back(Point3d(b * phi, 0, a));
      }
    ico.push_back(Point3d(0, 0, 0));
    auto r = run(ico);
    BothWays(*r, "Convex Hull 3D icosahedron", [&](Rig& x, const std::string& what) {
      const MeshFacts f = Facts(x.Item(0), ico);
      Chk(f.triangles && f.verts == 12 && f.faces == 20 && f.closed && f.edges == 30, what + ": 12 vertices, 20 triangles, 30 edges (got " + std::to_string(f.verts) + ", " + std::to_string(f.faces) + ", " + std::to_string(f.edges) + ")");
      const double want = 5.0 / 12.0 * (3.0 + std::sqrt(5.0)) * 8.0;  // 5/12 (3 + sqrt 5) a^3 with a = 2
      Chk(Near(f.volume, want, 2e-6), what + ": volume 5/12 (3 + sqrt5) a^3 = " + F(want) + " (got " + F(f.volume) + ")");
      const double area = 5.0 * std::sqrt(3.0) * 4.0;  // 5 sqrt3 a^2
      Chk(Near(f.area, area, 2e-6), what + ": area 5 sqrt3 a^2 = " + F(area) + " (got " + F(f.area) + ")");
    });
  }
  {  // tetrahedron (0,0,0) (3,0,0) (0,2,0) (0,0,6) plus the point (0.5,0.5,0.5) inside it: volume 3*2*6/6 = 6
    const std::vector<Point3d> tet = {Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(0, 2, 0), Point3d(0, 0, 6), Point3d(0.5, 0.5, 0.5)};
    auto r = run(tet);
    r->Solve();
    const MeshFacts f = Facts(r->Item(0), tet);
    Chk(f.verts == 4 && f.faces == 4 && f.closed && Near(f.volume, 6.0, 1e-9) && f.max_plane_excess <= 1e-9, "Convex Hull 3D: a tetrahedron with a point inside has 4 vertices, 4 faces, volume 6");
    Chk(r->Items(1).size() == 4, "Convex Hull 3D: the inside point is not a vertex");
    const std::vector<Point3d> tet4(tet.begin(), tet.begin() + 4);  // exactly four points are enough for a solid hull
    auto r4 = run(tet4);
    r4->Solve();
    const MeshFacts f4 = Facts(r4->Item(0), tet4);
    Chk(r4->node->error.empty() && f4.verts == 4 && f4.faces == 4 && f4.closed && Near(f4.volume, 6.0, 1e-9), "Convex Hull 3D: exactly four points not in one plane give the tetrahedron, volume 6");
    // translation and scale: the hull of the points moved by (10,-20,5) and scaled by 3 has 27 times the volume
    std::vector<Point3d> moved;
    for (const Point3d& p : tet) moved.push_back(Point3d(10 + 3 * p.x, -20 + 3 * p.y, 5 + 3 * p.z));
    auto m = run(moved);
    m->Solve();
    const MeshFacts g = Facts(m->Item(0), moved);
    Chk(g.verts == 4 && Near(g.volume, 6.0 * 27.0, 1e-7), "Convex Hull 3D: scaled by 3 and moved, the volume is 27 times as large (got " + F(g.volume) + ")");
  }
  {  // refused inputs
    struct Bad { const char* name; std::vector<Point3d> pts; };
    std::vector<Point3d> tilted;
    for (int i = 0; i < 8; ++i) tilted.push_back(Point3d(i % 3, i / 3, 2 * (i % 3) - (i / 3) + 4));  // all in the plane z = 2x - y + 4
    const Bad bad[] = {{"three points", {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)}},
                       {"square in a plane", {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 0), Point3d(0.5, 0.5, 0)}},
                       {"tilted plane", tilted},
                       {"a line", {Point3d(0, 0, 0), Point3d(1, 1, 1), Point3d(2, 2, 2), Point3d(3, 3, 3)}},
                       {"one repeated point", {Point3d(1, 1, 1), Point3d(1, 1, 1), Point3d(1, 1, 1), Point3d(1, 1, 1)}},
                       {"a NaN coordinate", {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, std::nan(""))}}};
    for (const Bad& b : bad) {
      auto r = run(b.pts);
      BothWays(*r, std::string("Convex Hull 3D refuses ") + b.name, [&](Rig& x, const std::string& what) {
        Chk(!x.node->error.empty() && x.Out(0).ItemCount() == 0 && x.Out(1).ItemCount() == 0, what + ": flagged, no mesh");
      });
    }
    Rig w("Convex Hull 3D");
    w.FeedList(0, {P(0, 0, 0), P(1, 0, 0), P(0, 1, 0), T("not a point"), P(0, 0, 1)});
    w.Solve();
    Chk(!w.node->error.empty() && w.Out(0).ItemCount() == 0, "Convex Hull 3D: an item that is not a point is flagged");
  }
  {  // the flatness rule is relative to the extent (a unit square has extent sqrt 2)
    for (double lift : {1e-10, 1e-6}) {
      const std::vector<Point3d> pts = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 0), Point3d(0.5, 0.5, lift)};
      auto r = run(pts);
      r->Solve();
      if (lift < 1e-9) {
        Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Convex Hull 3D: a lift of 1e-10 over a unit square is flat and refused");
      } else {
        const MeshFacts f = Facts(r->Item(0), pts);
        Chk(r->node->error.empty() && f.verts == 5 && Near(f.volume, lift / 3.0, 1e-9), "Convex Hull 3D: a lift of 1e-6 over a unit square is a pyramid of volume 1e-6/3 (got " + F(f.volume) + ")");
      }
    }
    // the same shapes 1e4 times larger: the rule scales with the size (a lift of 1e-6 is flat at extent 1.4e4)
    const double k = 1e4;
    auto big = run({Point3d(0, 0, 0), Point3d(k, 0, 0), Point3d(0, k, 0), Point3d(k, k, 0), Point3d(k / 2, k / 2, 1e-6)});
    big->Solve();
    Chk(!big->node->error.empty() && big->Out(0).ItemCount() == 0, "Convex Hull 3D: a lift of 1e-6 over a square of side 1e4 is flat and refused");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Length Parameter. Clauses: (1) ports Curve, Length (number, default 0), Normalised (boolean, default false) in; Parameter and Point out; (2) on the open polyline (0,0) (3,0) (3,4) (0,4) of length 3 + 4 + 3 = 10 the point at
// length 0, 3, 5, 7, 8.5, 10 is (0,0), (3,0), (3,2), (3,4), (1.5,4), (0,4) and Point is the curve point at Parameter; (3) Normalised 0.5 on it is length 5 (the point (3,2)), 0.85 is length 8.5, 1 the end;
// (4) on the circle of radius 5 round the origin starting at (5,0) the point at length L is (5 cos(L/5), 5 sin(L/5)) for L = 0, 1, 5, pi*5/2, 20, and the point at the whole length 10 pi is the start again;
// (5) the parameter increases with the length; (6) a length below 0 or above the curve length (by more than 1e-9 of it), a fraction outside 0..1, a value that is not finite, a missing curve are flagged with no output; a
// length 5e-9 past the end of the length-10 curve (inside the 1e-9 rule) gives the end point; (7) the same after .dflow save and load; points within 1e-7.
D8_EXTRA_TEST(Sq24FlowLengthParameterArcLength) {
  Chk(InPalette("Length Parameter", "Curve", "Analysis"), "Length Parameter is in the palette under Curve > Analysis");
  Chk(Palette("Length Parameter") && PortSignature(Palette("Length Parameter")->inputs) == "Curve:Curve:item, Length:Number:item, Normalised:Boolean:item" &&
          PortSignature(Palette("Length Parameter")->outputs) == "Parameter:Number:item, Point:Point:item",
      "Length Parameter: ports in order");
  const Value poly = Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(3, 4, 0), Point3d(0, 4, 0)}, false));
  ON_NurbsCurve circle_nc;
  ON_ArcCurve(ON_Circle(ON_Plane::World_xy, 5.0)).GetNurbForm(circle_nc);
  dino8::kernel::NurbsCurve ck;
  ck.raw() = circle_nc;
  const Value circle = Value::Curve(ck);
  auto run = [&](const Value& crv, double len, int normalised) {  // normalised: -1 leave unwired (default)
    auto r = std::make_unique<Rig>("Length Parameter");
    r->FeedList(0, {crv});
    r->FeedNums(1, {len});
    if (normalised >= 0) r->Set(2, B(normalised != 0));
    return r;
  };
  struct Pt { double len; double x, y; };
  const Pt walk[] = {{0, 0, 0}, {3, 3, 0}, {5, 3, 2}, {7, 3, 4}, {8.5, 1.5, 4}, {10, 0, 4}, {1, 1, 0}, {9.75, 0.25, 4}};
  for (const Pt& w : walk) {
    auto r = run(poly, w.len, -1);
    BothWays(*r, "Length Parameter polyline at " + F(w.len), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty(), what + ": no error (" + x.node->error + ")");
      Chk(PointIs(x.Item(1), w.x, w.y, 0, 1e-7), what + ": the point is (" + F(w.x) + ", " + F(w.y) + ") (got " + F(x.Item(1).point.x) + ", " + F(x.Item(1).point.y) + ")");
      const dino8::kernel::Point3d q = poly.curve->raw().PointAt(x.Num(0));
      Chk(Near(q.x, w.x, 1e-7) && Near(q.y, w.y, 1e-7), what + ": the curve point at Parameter is the same point");
    });
  }
  {  // normalised
    const Pt nw[] = {{0.5, 3, 2}, {0.85, 1.5, 4}, {1.0, 0, 4}, {0.0, 0, 0}, {0.3, 3, 0}};
    for (const Pt& w : nw) {
      auto r = run(poly, w.len, 1);
      BothWays(*r, "Length Parameter normalised " + F(w.len), [&](Rig& x, const std::string& what) {
        Chk(x.node->error.empty() && PointIs(x.Item(1), w.x, w.y, 0, 1e-7), what + ": the point is (" + F(w.x) + ", " + F(w.y) + ")");
      });
    }
    // Normalised false states the same number as a length: 0.5 is half a unit from the start
    auto h = run(poly, 0.5, 0);
    h->Solve();
    Chk(PointIs(h->Item(1), 0.5, 0, 0, 1e-7), "Length Parameter: Normalised false takes 0.5 as a length");
  }
  {  // circle: arc length is angle times radius
    const double pi = 3.14159265358979323846;
    const double lens[] = {0, 1, 5, pi * 5 / 2, 20, 10 * pi};
    double last = -1;
    for (double L : lens) {
      auto r = run(circle, L, -1);
      BothWays(*r, "Length Parameter circle at " + F(L), [&](Rig& x, const std::string& what) {
        Chk(x.node->error.empty(), what + ": no error (" + x.node->error + ")");
        Chk(PointIs(x.Item(1), 5 * std::cos(L / 5), 5 * std::sin(L / 5), 0, 1e-7), what + ": the point is (5 cos(L/5), 5 sin(L/5)) (got " + F(x.Item(1).point.x) + ", " + F(x.Item(1).point.y) + ")");
      });
      r->Solve();
      if (L < 10 * pi - 1) {
        Chk(r->Num(0) > last, "Length Parameter: the parameter grows with the length");
        last = r->Num(0);
      }
    }
  }
  {  // refused, and the 1e-9 slack at the end
    struct Bad { const char* name; double len; int norm; };
    const Bad bad[] = {{"negative length", -0.01, 0}, {"past the end", 10.001, 0}, {"fraction above 1", 1.0001, 1}, {"negative fraction", -0.5, 1}, {"NaN", std::nan(""), 0}, {"infinite", 1.0 / 0.0 * 1.0, 0}, {"beyond the slack", 10.0 + 5e-8, 0}};
    for (const Bad& b : bad) {
      auto r = run(poly, b.len, b.norm);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0 && r->Out(1).ItemCount() == 0, std::string("Length Parameter refuses ") + b.name);
    }
    auto edge = run(poly, 10.0 + 5e-9, 0);
    edge->Solve();
    Chk(edge->node->error.empty() && PointIs(edge->Item(1), 0, 4, 0, 1e-7), "Length Parameter: 5e-9 past the end of a curve of length 10 is within the slack and gives the end");
    auto before = run(poly, -5e-9, 0);
    before->Solve();
    Chk(before->node->error.empty() && PointIs(before->Item(1), 0, 0, 0, 1e-7), "Length Parameter: -5e-9 is within the slack and gives the start");
    auto before2 = run(poly, -5e-8, 0);  // below the 1e-9 relative slack at the start (1e-8 for this curve of length 10)
    before2->Solve();
    Chk(!before2->node->error.empty() && before2->Out(0).ItemCount() == 0, "Length Parameter: -5e-8 is beyond the slack before the start and refused");
    {  // a short curve (length 0.7 < 1): (0,0) (0.3,0) (0.3,0.4): the point at length 0.5 is (0.3, 0.2), the fraction 0.5 is length 0.35 so (0.3, 0.05)
      const Value shortc = Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(0.3, 0, 0), Point3d(0.3, 0.4, 0)}, false));
      auto a = run(shortc, 0.5, 0);
      a->Solve();
      Chk(a->node->error.empty() && PointIs(a->Item(1), 0.3, 0.2, 0, 1e-7), "Length Parameter: a curve shorter than 1 works: length 0.5 is (0.3, 0.2)");
      auto b = run(shortc, 0.5, 1);
      b->Solve();
      Chk(b->node->error.empty() && PointIs(b->Item(1), 0.3, 0.05, 0, 1e-7), "Length Parameter: a curve shorter than 1 works: fraction 0.5 is (0.3, 0.05)");
      auto tiny = run(Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(0.0004, 0, 0)}, false)), 0.0002, 0);
      tiny->Solve();
      Chk(tiny->node->error.empty() && PointIs(tiny->Item(1), 0.0002, 0, 0, 1e-9), "Length Parameter: a curve of length 0.0004 works: length 0.0002 is its middle");
    }
    {  // a curve of no length is refused
      const Value dot = Value::Curve(bl::PolyCurve({Point3d(1, 1, 0), Point3d(1, 1, 0)}, false));
      auto z = run(dot, 0, 0);
      z->Solve();
      Chk(!z->node->error.empty() && z->Out(0).ItemCount() == 0, "Length Parameter: a curve of no length is flagged");
    }
    Rig none("Length Parameter");
    none.FeedList(0, {N(3)});
    none.FeedNums(1, {1});
    none.Solve();
    Chk(!none.node->error.empty() && none.Out(0).ItemCount() == 0, "Length Parameter: an input that is not a curve is flagged");
    Rig dflt("Length Parameter");
    dflt.FeedList(0, {poly});
    dflt.Solve();
    Chk(dflt.node->error.empty() && PointIs(dflt.Item(1), 0, 0, 0, 1e-7), "Length Parameter: the default length 0 is the start of the curve");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Rotate 3D. Clauses: (1) ports Geometry, Angle (radians, default pi/4), Center (default origin), Axis (default Z) in; Geometry out; (2) hand-worked turns by +90 degrees: (1,0,0) about Z is (0,1,0), (0,1,0) about X is (0,0,1),
// (0,0,1) about Y is (1,0,0) (right-hand rule), and by -90 degrees the reverse; (3) the centre: (2,0,0) turned 180 degrees about the Z axis through (1,0,0) is (0,0,0); points on the axis line stay; (4) the axis need not be a unit
// vector (0,0,5 turns like 0,0,1); (5) an oblique axis (1,2,2) at the centre (1,-1,2) by 0.9 rad agrees with a quaternion rotation worked out in the test, for points, vectors (turned, not moved), a polyline curve
// (every vertex) and a plane (origin and axes); (6) distances between points are kept and the turn by a and then by -a gives the points back; (7) defaults give a 45 degree turn about Z: (1,0,0) -> (cos 45, sin 45, 0);
// (8) a zero axis, a NaN angle, an infinite centre are flagged and give no output; (9) the same after .dflow save and load.
Vector3d QuatRotate(const Vector3d& v, const Vector3d& axis, double angle) {  // v' = q v q*, q = (cos(a/2), sin(a/2) k): a separate route from the Rodrigues matrix
  Vector3d k = axis;
  k.Unitize();
  const double w = std::cos(angle / 2), s = std::sin(angle / 2);
  const Vector3d q(k.x * s, k.y * s, k.z * s);
  const Vector3d t = 2.0 * ON_CrossProduct(q, v);
  return v + w * t + ON_CrossProduct(q, t);
}

D8_EXTRA_TEST(Sq24FlowRotate3DAboutAnAxisLine) {
  Chk(InPalette("Rotate 3D", "Transform", "Euclidean"), "Rotate 3D is in the palette under Transform > Euclidean");
  Chk(Palette("Rotate 3D") && PortSignature(Palette("Rotate 3D")->inputs) == "Geometry:Any:item, Angle:Number:item, Center:Point:item, Axis:Vector:item" &&
          PortSignature(Palette("Rotate 3D")->outputs) == "Geometry:Any:item", "Rotate 3D: ports in order");
  const double pi = 3.14159265358979323846;
  auto run = [&](const Value& g, double angle, const Point3d& c, const Vector3d& axis) {
    auto r = std::make_unique<Rig>("Rotate 3D");
    r->FeedList(0, {g});
    r->FeedNums(1, {angle});
    r->FeedList(2, {P(c.x, c.y, c.z)});
    r->FeedList(3, {V(axis.x, axis.y, axis.z)});
    return r;
  };
  struct Hand { const char* name; Point3d p; double angle; Point3d c; Vector3d axis; Point3d want; };
  const Hand hand[] = {
      {"x about z", Point3d(1, 0, 0), pi / 2, Point3d(0, 0, 0), Vector3d(0, 0, 1), Point3d(0, 1, 0)},
      {"y about x", Point3d(0, 1, 0), pi / 2, Point3d(0, 0, 0), Vector3d(1, 0, 0), Point3d(0, 0, 1)},
      {"z about y", Point3d(0, 0, 1), pi / 2, Point3d(0, 0, 0), Vector3d(0, 1, 0), Point3d(1, 0, 0)},
      {"x about z, reverse", Point3d(1, 0, 0), -pi / 2, Point3d(0, 0, 0), Vector3d(0, 0, 1), Point3d(0, -1, 0)},
      {"y about x, reverse", Point3d(0, 1, 0), -pi / 2, Point3d(0, 0, 0), Vector3d(1, 0, 0), Point3d(0, 0, -1)},
      {"half turn about a centre", Point3d(2, 0, 0), pi, Point3d(1, 0, 0), Vector3d(0, 0, 1), Point3d(0, 0, 0)},
      {"a point on the axis", Point3d(1, 2, 3), 1.234, Point3d(1, 2, 0), Vector3d(0, 0, 1), Point3d(1, 2, 3)},
      {"axis length 5", Point3d(1, 0, 0), pi / 2, Point3d(0, 0, 0), Vector3d(0, 0, 5), Point3d(0, 1, 0)},
      {"axis length 0.2", Point3d(0, 1, 0), pi / 2, Point3d(0, 0, 0), Vector3d(0.2, 0, 0), Point3d(0, 0, 1)},
      {"diagonal axis, 120 degrees", Point3d(1, 0, 0), 2 * pi / 3, Point3d(0, 0, 0), Vector3d(1, 1, 1), Point3d(0, 1, 0)},
  };
  for (const Hand& h : hand) {
    auto r = run(P(h.p.x, h.p.y, h.p.z), h.angle, h.c, h.axis);
    BothWays(*r, std::string("Rotate 3D ") + h.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && PointIs(x.Item(0), h.want.x, h.want.y, h.want.z, 1e-12), what + ": the point goes to (" + F(h.want.x) + ", " + F(h.want.y) + ", " + F(h.want.z) + ") (got " + F(x.Item(0).point.x) + ", " + F(x.Item(0).point.y) + ", " + F(x.Item(0).point.z) + ")");
    });
  }
  {  // oblique axis against the quaternion route; points, vector, curve, plane
    const Point3d c(1, -1, 2);
    const Vector3d axis(1, 2, 2);
    const double a = 0.9;
    auto expect_pt = [&](const Point3d& p) { const Vector3d d = QuatRotate(p - c, axis, a); return Point3d(c.x + d.x, c.y + d.y, c.z + d.z); };
    const Point3d pts[] = {Point3d(3, 4, -2), Point3d(-5, 0.5, 7), Point3d(0, 0, 0), Point3d(1, -1, 2)};
    for (const Point3d& p : pts) {
      auto r = run(P(p.x, p.y, p.z), a, c, axis);
      r->Solve();
      const Point3d w = expect_pt(p);
      Chk(PointIs(r->Item(0), w.x, w.y, w.z, 1e-12), "Rotate 3D: an oblique axis agrees with the quaternion rotation for the point (" + F(p.x) + ", " + F(p.y) + ", " + F(p.z) + ")");
      // distances to the centre and to the axis line are kept
      const Vector3d before = p - c, after = r->Item(0).point - c;
      Chk(Near(before.Length(), after.Length(), 1e-12), "Rotate 3D: the distance to the centre is kept");
    }
    // vector: turned, not moved
    auto rv = run(V(2, -3, 1), a, c, axis);
    rv->Solve();
    const Vector3d vw = QuatRotate(Vector3d(2, -3, 1), axis, a);
    Chk(rv->Item(0).kind == Kind::Vector && VecValIs(rv->Item(0), vw.x, vw.y, vw.z, 1e-12), "Rotate 3D: a vector is turned and not moved (stays a vector)");
    // polyline curve: every vertex
    const std::vector<Point3d> cv = {Point3d(0, 0, 0), Point3d(2, 1, 0), Point3d(2, 3, 5)};
    auto rc = run(Value::Curve(bl::PolyCurve(cv, false)), a, c, axis);
    rc->Solve();
    const Value out = rc->Item(0);
    bool curve_ok = out.kind == Kind::Curve && out.curve && out.curve->raw().CVCount() == 3;
    for (int i = 0; curve_ok && i < 3; ++i) {
      ON_3dPoint q;
      out.curve->raw().GetCV(i, q);
      const Point3d w = expect_pt(cv[static_cast<size_t>(i)]);
      curve_ok = Near(q.x, w.x, 1e-12) && Near(q.y, w.y, 1e-12) && Near(q.z, w.z, 1e-12);
    }
    Chk(curve_ok, "Rotate 3D: every vertex of a polyline curve is turned");
    // plane: origin and axes
    Plane pl;
    pl.origin = Point3d(4, 0, 1);
    pl.x = Vector3d(1, 0, 0);
    pl.y = Vector3d(0, 1, 0);
    auto rp = run(Value::PlaneV(pl), a, c, axis);
    rp->Solve();
    const Value po = rp->Item(0);
    const Point3d ow = expect_pt(pl.origin);
    const Vector3d xw = QuatRotate(Vector3d(1, 0, 0), axis, a), yw = QuatRotate(Vector3d(0, 1, 0), axis, a);
    Chk(po.kind == Kind::Plane && Near(po.plane.origin.x, ow.x, 1e-12) && Near(po.plane.origin.y, ow.y, 1e-12) && Near(po.plane.origin.z, ow.z, 1e-12) &&
            Near(po.plane.x.x, xw.x, 1e-12) && Near(po.plane.x.y, xw.y, 1e-12) && Near(po.plane.x.z, xw.z, 1e-12) && Near(po.plane.y.x, yw.x, 1e-12) && Near(po.plane.y.y, yw.y, 1e-12) && Near(po.plane.y.z, yw.z, 1e-12),
        "Rotate 3D: a plane's origin and axes are turned");
    // there and back
    auto back = run(rv->Item(0), -a, c, axis);
    back->Solve();
    Chk(VecValIs(back->Item(0), 2, -3, 1, 1e-12), "Rotate 3D: the turn by -a undoes the turn by a");
  }
  {  // defaults
    Rig r("Rotate 3D");
    r.FeedList(0, {P(1, 0, 0)});
    r.Solve();
    Chk(r.node->error.empty() && PointIs(r.Item(0), std::cos(pi / 4), std::sin(pi / 4), 0, 1e-12), "Rotate 3D: the defaults are a 45 degree turn about the Z axis through the origin");
  }
  {  // refused
    const Point3d o(0, 0, 0);
    struct Bad { const char* name; double angle; Point3d c; Vector3d axis; };
    const Bad bad[] = {{"zero axis", 1.0, o, Vector3d(0, 0, 0)}, {"NaN angle", std::nan(""), o, Vector3d(0, 0, 1)}, {"infinite angle", 1.0 / 0.0 * 1.0, o, Vector3d(0, 0, 1)},
                       {"infinite centre", 1.0, Point3d(1.0 / 0.0 * 1.0, 0, 0), Vector3d(0, 0, 1)}, {"NaN axis", 1.0, o, Vector3d(std::nan(""), 0, 1)}};
    for (const Bad& b : bad) {
      auto r = run(P(1, 2, 3), b.angle, b.c, b.axis);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, std::string("Rotate 3D refuses ") + b.name);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Rectangular Grid. Clauses: (1) ports Surface, U Cells (integer, default 4), V Cells (default 4), U Size, V Size (optional) in; Points, U Count, V Count out; (2) on a bilinear patch whose corners are read back from the surface,
// 3 x 2 cells give 4 x 3 = 12 points, the point at (i, j) is the bilinear blend of the four corners at (i/3, j/2) with V running fastest, the corners of the surface are included; (3) the defaults give 4 x 4 cells (25 points);
// (4) on the 10 x 6 plane rectangle a U Size of 2 gives 5 cells, 2.5 gives 4, 4 gives 3 (ceiling: 10/4 = 2.5), 10 gives 1, and 0.1 gives 100; a V Size of 2 gives 3 cells, 4 gives 2, 6 gives 1; both sizes together; a size
// replaces the count of its own direction only; (5) sizes are measured on the iso-curve through the middle: on a sheared bilinear patch with the edge lengths 10 and sqrt(13) the sizes give ceil(len / size); (6) U Count and
// V Count report the cells used; (7) a size of 0 or less, a count of 0 or 1001 or fractional, more than 1000 cells in one direction from a size, a missing surface are flagged with no output; 1000 cells exactly is accepted;
// (8) the same after .dflow save and load; points within 1e-9.
D8_EXTRA_TEST(Sq24FlowRectangularGridOnASurface) {
  Chk(InPalette("Rectangular Grid", "Surface", "Grid"), "Rectangular Grid is in the palette under Surface > Grid");
  Chk(Palette("Rectangular Grid") && PortSignature(Palette("Rectangular Grid")->inputs) == "Surface:Surface:item, U Cells:Integer:item, V Cells:Integer:item, U Size:Number:item, V Size:Number:item" &&
          PortSignature(Palette("Rectangular Grid")->outputs) == "Points:Point:item, U Count:Integer:item, V Count:Integer:item", "Rectangular Grid: ports in order");
  using dino8::kernel::NurbsSurface;
  // a bilinear patch through four corners; which grid order maps to which parameter is read back from the surface, not assumed
  const Point3d g00(0, 0, 0), g10(10, 1, 2), g01(-1, 6, 1), g11(9, 7, 5);
  const std::vector<Point3d> grid = {g00, g10, g01, g11};
  const Value patch = Value::Surface(NurbsSurface::FromControlGrid(grid, 2, 2, 1, 1));
  const ON_NurbsSurface& pn = patch.surface->raw();
  const ON_Interval du = pn.Domain(0), dv = pn.Domain(1);
  const ON_3dPoint c00 = pn.PointAt(du.Min(), dv.Min()), c10 = pn.PointAt(du.Max(), dv.Min()), c01 = pn.PointAt(du.Min(), dv.Max()), c11 = pn.PointAt(du.Max(), dv.Max());
  auto blend = [&](double s, double t) {  // the bilinear identity
    return Point3d((1 - s) * (1 - t) * c00.x + s * (1 - t) * c10.x + (1 - s) * t * c01.x + s * t * c11.x,
                   (1 - s) * (1 - t) * c00.y + s * (1 - t) * c10.y + (1 - s) * t * c01.y + s * t * c11.y,
                   (1 - s) * (1 - t) * c00.z + s * (1 - t) * c10.z + (1 - s) * t * c01.z + s * t * c11.z);
  };
  auto run = [&](const Value& srf, int cu, int cv, double usize, double vsize) {
    auto r = std::make_unique<Rig>("Rectangular Grid");
    r->FeedList(0, {srf});
    if (cu >= 0) r->Set(1, I(cu));
    if (cv >= 0) r->Set(2, I(cv));
    if (usize > 0) r->Set(3, N(usize));
    if (vsize > 0) r->Set(4, N(vsize));
    return r;
  };
  {
    auto r = run(patch, 3, 2, 0, 0);
    BothWays(*r, "Rectangular Grid 3 x 2", [&](Rig& x, const std::string& what) {
      const std::vector<Value> pts = x.Items(0);
      Chk(x.node->error.empty() && pts.size() == 12, what + ": 12 points (got " + std::to_string(pts.size()) + ")");
      bool ok = pts.size() == 12;
      for (int i = 0; ok && i <= 3; ++i)
        for (int j = 0; j <= 2; ++j) {
          const Point3d w = blend(i / 3.0, j / 2.0);
          ok = ok && PointIs(pts[static_cast<size_t>(i * 3 + j)], w.x, w.y, w.z, 1e-9);
        }
      Chk(ok, what + ": point (i, j) is the bilinear blend at (i/3, j/2), V running fastest");
      Chk(x.Item(1).kind == Kind::Integer && x.Num(1) == 3 && x.Num(2) == 2, what + ": U Count 3 and V Count 2");
      if (pts.size() == 12) Chk(PointIs(pts[0], c00.x, c00.y, c00.z, 1e-9) && PointIs(pts[11], c11.x, c11.y, c11.z, 1e-9) && PointIs(pts[2], c01.x, c01.y, c01.z, 1e-9) && PointIs(pts[9], c10.x, c10.y, c10.z, 1e-9), what + ": the four corners of the surface are in the grid");
    });
  }
  {  // defaults
    Rig r("Rectangular Grid");
    r.FeedList(0, {patch});
    r.Solve();
    Chk(r.Items(0).size() == 25 && r.Num(1) == 4 && r.Num(2) == 4, "Rectangular Grid: the defaults are 4 x 4 cells (25 points)");
  }
  {  // sizes on the 10 x 6 rectangle
    Plane pl;
    const Value rect = Value::Surface(NurbsSurface::FromControlGrid({pl.At(0, 0), pl.At(10, 0), pl.At(0, 6), pl.At(10, 6)}, 2, 2, 1, 1));
    const ON_NurbsSurface& rn = rect.surface->raw();
    const ON_3dPoint a = rn.PointAt(rn.Domain(0).Min(), rn.Domain(1).Min()), b = rn.PointAt(rn.Domain(0).Max(), rn.Domain(1).Min()), d = rn.PointAt(rn.Domain(0).Min(), rn.Domain(1).Max());
    const double lu = a.DistanceTo(b), lv = a.DistanceTo(d);  // 10 and 6 in some order: the surface's own U and V extents
    struct Sz { double us, vs; int cu, cv; };
    auto cells = [](double len, double size) { return static_cast<int>(std::ceil(len / size - 1e-9)); };
    const Sz sizes[] = {{2, 0, cells(lu, 2), 4}, {2.5, 0, cells(lu, 2.5), 4}, {4, 0, cells(lu, 4), 4}, {lu, 0, 1, 4}, {0.1, 0, cells(lu, 0.1), 4}, {0, 2, 4, cells(lv, 2)}, {0, 4, 4, cells(lv, 4)}, {0, lv, 4, 1}, {3, 5, cells(lu, 3), cells(lv, 5)}};
    for (const Sz& s : sizes) {
      auto r = run(rect, -1, -1, s.us, s.vs);
      BothWays(*r, "Rectangular Grid sizes " + F(s.us) + " x " + F(s.vs), [&](Rig& x, const std::string& what) {
        Chk(x.node->error.empty() && static_cast<int>(x.Num(1)) == s.cu && static_cast<int>(x.Num(2)) == s.cv, what + ": " + std::to_string(s.cu) + " x " + std::to_string(s.cv) + " cells (got " + F(x.Num(1)) + " x " + F(x.Num(2)) + ")");
        Chk(x.Items(0).size() == static_cast<size_t>((s.cu + 1) * (s.cv + 1)), what + ": the point count follows the cells");
      });
    }
    // closed forms on the known rectangle: the numbers 5, 4, 3, 1 and 100 for lengths 10 (and 6)
    const double big = std::max(lu, lv), lesser = std::min(lu, lv);
    Chk(Near(big, 10, 1e-9) && Near(lesser, 6, 1e-9), "the test rectangle measures 10 by 6");
    auto u2 = run(rect, -1, -1, lu > lv ? 2 : 0, lu > lv ? 0 : 2);
    u2->Solve();
    Chk(static_cast<int>(u2->Num(lu > lv ? 1 : 2)) == 5, "Rectangular Grid: size 2 along the length-10 direction gives 5 cells");
    auto u25 = run(rect, -1, -1, lu > lv ? 2.5 : 0, lu > lv ? 0 : 2.5);
    u25->Solve();
    Chk(static_cast<int>(u25->Num(lu > lv ? 1 : 2)) == 4, "Rectangular Grid: size 2.5 along length 10 gives 4 cells");
    auto u4 = run(rect, -1, -1, lu > lv ? 4 : 0, lu > lv ? 0 : 4);
    u4->Solve();
    Chk(static_cast<int>(u4->Num(lu > lv ? 1 : 2)) == 3, "Rectangular Grid: size 4 along length 10 gives 3 cells (ceiling of 2.5)");
    // a size replaces only its own direction: with U Cells 7 and a V size, U stays 7
    auto mix = run(rect, 7, -1, 0, lv > 0 ? 2 : 0);
    mix->Solve();
    Chk(static_cast<int>(mix->Num(1)) == 7 && static_cast<int>(mix->Num(2)) == cells(lv, 2), "Rectangular Grid: a size replaces the count of its own direction only");
    auto both = run(rect, 7, 9, 5, 0);
    both->Solve();
    Chk(static_cast<int>(both->Num(1)) == cells(lu, 5) && static_cast<int>(both->Num(2)) == 9, "Rectangular Grid: a U size leaves V Cells alone");
    const double lu0 = 10.0;
    struct Edge { double q; int cells; bool refused; };
    // q = 4 + 5e-10 is within the 1e-9 slack above a whole number: 4 cells; 4 + 5e-7 is beyond it: 5; 1000 + 5e-10 is accepted (1000 cells), 1000 + 5e-7 is refused; a huge size gives 1 cell
    const Edge edges[] = {{4 + 5e-10, 4, false}, {4 + 5e-7, 5, false}, {1000 + 5e-10, 1000, false}, {1000 + 5e-7, 0, true}, {1e-11, 1, false}};
    for (const Edge& e : edges) {
      auto r = run(rect, -1, -1, lu > lv ? lu0 / e.q : 0, lu > lv ? 0 : lu0 / e.q);
      r->Solve();
      const double got = r->Num(lu > lv ? 1 : 2);
      if (e.refused) Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Rectangular Grid: a quotient of 1000 + 5e-7 is refused");
      else Chk(r->node->error.empty() && static_cast<int>(got) == e.cells, "Rectangular Grid: the size for the quotient " + F(e.q) + " gives " + std::to_string(e.cells) + " cells (got " + F(got) + ")");
    }
    auto huge = run(rect, -1, -1, lu > lv ? 1e12 : 0, lu > lv ? 0 : 1e12);
    huge->Solve();
    Chk(huge->node->error.empty() && static_cast<int>(huge->Num(lu > lv ? 1 : 2)) == 1 && huge->Items(0).size() == (lu > lv ? 2u * 5u : 5u * 2u), "Rectangular Grid: a size of 1e12 gives one cell in that direction (2 x 5 points)");
  }
  {  // the sheared patch: its middle iso-curves are straight, their lengths are the distances between the edge midpoints
    const Point3d mu0 = blend(0, 0.5), mu1 = blend(1, 0.5), mv0 = blend(0.5, 0), mv1 = blend(0.5, 1);
    const double lu = mu0.DistanceTo(mu1), lv = mv0.DistanceTo(mv1);
    auto r = run(patch, -1, -1, 3, 2.5);
    r->Solve();
    const int eu = static_cast<int>(std::ceil(lu / 3 - 1e-9)), ev = static_cast<int>(std::ceil(lv / 2.5 - 1e-9));
    Chk(r->node->error.empty() && static_cast<int>(r->Num(1)) == eu && static_cast<int>(r->Num(2)) == ev, "Rectangular Grid: sizes on a sheared patch use the middle iso-curve lengths (" + std::to_string(eu) + " x " + std::to_string(ev) + ", got " + F(r->Num(1)) + " x " + F(r->Num(2)) + ")");
  }
  {  // the four corners are not a parallelogram: the three iso-curves running along the (10,1,*) edges have the lengths sqrt105 = 10.247, sqrt110 = 10.488, sqrt117 = 10.817 (edge vectors (10,1,2), (10,1,3), (10,1,4)),
     // those along the (-1,6,*) edges sqrt38 = 6.164, sqrt41 = 6.403, sqrt46 = 6.782 (read back from the surface: U runs along the (-1,6,*) edges, V along the (10,1,*) ones); sizes between them tell the middle one from an edge
    struct Pick { double us, vs; int cu, cv; };  // cells = ceil(middle length / size)
    const Pick picks[] = {{6.3, 0, 2, 4}, {6.6, 0, 1, 4}, {0, 10.4, 4, 2}, {0, 10.6, 4, 1}};
    for (const Pick& p : picks) {
      auto r = run(patch, -1, -1, p.us, p.vs);
      r->Solve();
      Chk(r->node->error.empty() && static_cast<int>(r->Num(1)) == p.cu && static_cast<int>(r->Num(2)) == p.cv,
          "Rectangular Grid: sizes " + F(p.us) + " x " + F(p.vs) + " on the non-parallelogram patch give " + std::to_string(p.cu) + " x " + std::to_string(p.cv) + " cells from the middle iso-curves (got " + F(r->Num(1)) + " x " + F(r->Num(2)) + ")");
    }
    NurbsSurface moved = *patch.surface;
    moved.raw().SetDomain(0, 2.0, 7.0);
    moved.raw().SetDomain(1, -1.0, 3.0);
    const Value shifted = Value::Surface(moved);
    auto g = run(shifted, 3, 2, 0, 0);
    g->Solve();
    const std::vector<Value> pts = g->Items(0);
    bool ok = g->node->error.empty() && pts.size() == 12;
    for (int i = 0; ok && i <= 3; ++i)
      for (int j = 0; j <= 2; ++j) {
        const Point3d w = blend(i / 3.0, j / 2.0);
        ok = ok && PointIs(pts[static_cast<size_t>(i * 3 + j)], w.x, w.y, w.z, 1e-9);
      }
    Chk(ok, "Rectangular Grid: on the same patch with the domains U [2,7] and V [-1,3] the point (i, j) is still the bilinear blend at (i/3, j/2)");
    for (const Pick& p : picks) {
      auto r = run(shifted, -1, -1, p.us, p.vs);
      r->Solve();
      Chk(r->node->error.empty() && static_cast<int>(r->Num(1)) == p.cu && static_cast<int>(r->Num(2)) == p.cv, "Rectangular Grid: sizes " + F(p.us) + " x " + F(p.vs) + " on the shifted-domain patch give " + std::to_string(p.cu) + " x " + std::to_string(p.cv) + " cells");
    }
  }
  {  // refused
    struct Bad { const char* name; int cu, cv; double us, vs; };
    const Bad bad[] = {{"zero U cells", 0, 4, 0, 0}, {"zero V cells", 4, 0, 0, 0}, {"too many cells", 1001, 4, 0, 0}, {"too many V cells", 4, 1001, 0, 0}};
    for (const Bad& b : bad) {
      Rig r("Rectangular Grid");
      r.FeedList(0, {patch});
      r.Set(1, I(b.cu));
      r.Set(2, I(b.cv));
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, std::string("Rectangular Grid refuses ") + b.name);
    }
    Rig frac("Rectangular Grid");
    frac.FeedList(0, {patch});
    frac.Set(1, N(2.5));
    frac.Solve();
    Chk(!frac.node->error.empty() && frac.Out(0).ItemCount() == 0, "Rectangular Grid refuses a fractional cell count");
    for (double s : {0.0, -1.0}) {
      Rig r("Rectangular Grid");
      r.FeedList(0, {patch});
      r.Set(3, N(s));
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Rectangular Grid refuses a U size of " + F(s));
      Rig q("Rectangular Grid");
      q.FeedList(0, {patch});
      q.Set(4, N(s));
      q.Solve();
      Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, "Rectangular Grid refuses a V size of " + F(s));
    }
    Plane pl;
    const Value rect = Value::Surface(NurbsSurface::FromControlGrid({pl.At(0, 0), pl.At(10, 0), pl.At(0, 6), pl.At(10, 6)}, 2, 2, 1, 1));
    const ON_NurbsSurface& rn = rect.surface->raw();
    const double lu = rn.PointAt(rn.Domain(0).Min(), rn.Domain(1).Min()).DistanceTo(rn.PointAt(rn.Domain(0).Max(), rn.Domain(1).Min()));
    Rig tiny("Rectangular Grid");
    tiny.FeedList(0, {rect});
    tiny.Set(lu > 7 ? 3 : 4, N(0.005));  // 10 / 0.005 = 2000 cells, or 6 / 0.005 = 1200
    tiny.Solve();
    Chk(!tiny.node->error.empty() && tiny.Out(0).ItemCount() == 0, "Rectangular Grid refuses a size that would make more than 1000 cells");
    Rig edge("Rectangular Grid");
    edge.FeedList(0, {rect});
    edge.Set(lu > 7 ? 3 : 4, N(0.01));  // exactly 1000 cells along the 10 direction, or 600 along the 6 direction
    edge.Solve();
    Chk(edge.node->error.empty() && edge.Num(lu > 7 ? 1 : 2) == 1000, "Rectangular Grid accepts exactly 1000 cells in a direction");
    Rig ok1000("Rectangular Grid");
    ok1000.FeedList(0, {patch});
    ok1000.Set(1, I(1000));
    ok1000.Set(2, I(1));
    ok1000.Solve();
    Chk(ok1000.node->error.empty() && ok1000.Items(0).size() == 2002, "Rectangular Grid: a count of 1000 is accepted (1001 x 2 points)");
    Rig none("Rectangular Grid");
    none.FeedList(0, {N(2)});
    none.Solve();
    Chk(!none.node->error.empty() && none.Out(0).ItemCount() == 0, "Rectangular Grid: an input that is not a surface is flagged");
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
