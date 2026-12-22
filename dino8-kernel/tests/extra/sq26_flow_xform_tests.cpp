// Squad "flow", wave 26, transform components: Rotate Direction, plus the turning (Rotate 3D) and the moving (Move) of curves, surfaces, solids (breps) and meshes.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a hand-worked
// rotation or translation, a quaternion rotation written in the test (a separate route from the node's Rodrigues matrix), or a closed form (box and cylinder volume and area).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/surface.h"
#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

const double kPi = 3.14159265358979323846;
std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }
bool VecIs(const Vector3d& v, double x, double y, double z, double tol) { return Near(v.x, x, tol) && Near(v.y, y, tol) && Near(v.z, z, tol); }

Vector3d QuatRotate(const Vector3d& v, const Vector3d& axis, double angle) {  // v' = q v q*, q = (cos(a/2), sin(a/2) k): a separate route from the Rodrigues matrix
  Vector3d k = axis;
  k.Unitize();
  const double w = std::cos(angle / 2), s = std::sin(angle / 2);
  const Vector3d q(k.x * s, k.y * s, k.z * s);
  const Vector3d t = 2.0 * ON_CrossProduct(q, v);
  return v + w * t + ON_CrossProduct(q, t);
}

// ---------------------------------------------------------------------------------------------------------------------
// Rotate Direction. Clauses: (1) ports Geometry, Center, From, To in; Geometry and Angle out; (2) hand-worked turns: From X to Y about the origin turns (1,0,0) to (0,1,0) and keeps (0,0,5), angle pi/2; From X to (1,1,0) turns (2,0,0) to (sqrt2, sqrt2, 0), angle pi/4;
// the centre is kept and the turn is about it ((2,1,1) about (1,1,1) from X to Y is (1,2,1)); the lengths of From and To do not matter ((5,0,0) to (0,0.1,0) is the same quarter turn); (3) equal directions (1,2,3) and (2,4,6) leave a point where it is and give angle 0; (4) opposite directions
// turn half a turn (angle pi) about From x e with e the world axis of the smallest |component| of From (X, Y, Z first on ties): From (1,0,0) to (-3,0,0) turns (0,1,0) to (0,-1,0), (1,0,0) to (-1,0,0) and keeps (0,0,2); From (0,0,1) to (0,0,-1) is about Y: (1,0,0) to (-1,0,0), (0,1,0) kept; From (1,1,0) to (-1,-1,0) is about
// (1,-1,0): (1,1,0) to (-1,-1,0), (1,-1,0) kept and (0,0,1) to (0,0,-1); From (1,0,0.5) to (-1,0,-0.5) has e = Y, so the axis is (-0.5,0,1) and (0,0,1) goes to (-0.8,0,0.6), (0,1,0) to (0,-1,0); From (0,1,0) to (0,-1,0) has e = X (the smallest components 0 and 0 tie, X first), so the axis is Y x X = -Z: (1,0,0) to (-1,0,0), (0,1,0) to (0,-1,0), (0,0,1) kept; (5) 24 scattered direction pairs: the vector From is carried onto the direction of To with its own length, the angle output is atan2(|F x T|, F.T), a point
// is turned as the quaternion route about the axis F x T through the centre says, the centre is a fixed point and distances to it are kept; (6) a zero vector, a NaN or infinite vector or centre are flagged with no output; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowRotateDirectionAlignsVectors) {
  Chk(InPalette("Rotate Direction", "Transform", "Euclidean"), "Rotate Direction is in the palette under Transform > Euclidean");
  Chk(Palette("Rotate Direction") && PortSignature(Palette("Rotate Direction")->inputs) == "Geometry:Any:item, Center:Point:item, From:Vector:item, To:Vector:item" && PortSignature(Palette("Rotate Direction")->outputs) == "Geometry:Any:item, Angle:Number:item",
      "Rotate Direction: ports in order");
  auto run = [&](const std::vector<Value>& g, const Point3d& c, const Vector3d& f, const Vector3d& t) {
    auto r = std::make_unique<Rig>("Rotate Direction");
    r->FeedList(0, g);
    r->FeedList(1, {P(c.x, c.y, c.z)});
    r->FeedList(2, {V(f.x, f.y, f.z)});
    r->FeedList(3, {V(t.x, t.y, t.z)});
    return r;
  };
  const Point3d o(0, 0, 0);
  struct Hand { const char* name; Point3d centre; Vector3d from, to; std::vector<Point3d> pts, want; double angle; };
  const double s2 = std::sqrt(2.0);
  const Hand hand[] = {
      {"x to y", o, Vector3d(1, 0, 0), Vector3d(0, 1, 0), {Point3d(1, 0, 0), Point3d(0, 0, 5), Point3d(0, 1, 0)}, {Point3d(0, 1, 0), Point3d(0, 0, 5), Point3d(-1, 0, 0)}, kPi / 2},
      {"x to the diagonal", o, Vector3d(1, 0, 0), Vector3d(1, 1, 0), {Point3d(2, 0, 0)}, {Point3d(s2, s2, 0)}, kPi / 4},
      {"about a centre", Point3d(1, 1, 1), Vector3d(1, 0, 0), Vector3d(0, 1, 0), {Point3d(2, 1, 1), Point3d(1, 1, 1)}, {Point3d(1, 2, 1), Point3d(1, 1, 1)}, kPi / 2},
      {"lengths do not matter", o, Vector3d(5, 0, 0), Vector3d(0, 0.1, 0), {Point3d(1, 0, 0)}, {Point3d(0, 1, 0)}, kPi / 2},
      {"equal directions", Point3d(3, 3, 3), Vector3d(1, 2, 3), Vector3d(2, 4, 6), {Point3d(7, 8, 9)}, {Point3d(7, 8, 9)}, 0},
      {"opposite along x", o, Vector3d(1, 0, 0), Vector3d(-3, 0, 0), {Point3d(0, 1, 0), Point3d(1, 0, 0), Point3d(0, 0, 2)}, {Point3d(0, -1, 0), Point3d(-1, 0, 0), Point3d(0, 0, 2)}, kPi},
      {"opposite along z", o, Vector3d(0, 0, 1), Vector3d(0, 0, -1), {Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, 1)}, {Point3d(-1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, -1)}, kPi},
      {"opposite along the diagonal", o, Vector3d(1, 1, 0), Vector3d(-1, -1, 0), {Point3d(1, 1, 0), Point3d(1, -1, 0), Point3d(0, 0, 1)}, {Point3d(-1, -1, 0), Point3d(1, -1, 0), Point3d(0, 0, -1)}, kPi},
      {"equal directions, exactly parallel", o, Vector3d(1, 0, 0), Vector3d(3, 0, 0), {Point3d(2, 5, 7)}, {Point3d(2, 5, 7)}, 0},
      {"equal within 1e-14 counts as equal (angle exactly 0)", o, Vector3d(1, 0, 0), Vector3d(1, 1e-14, 0), {Point3d(0, 1, 0)}, {Point3d(0, 1, 0)}, 0},
      {"opposite within 1e-14 counts as opposite (angle exactly pi)", o, Vector3d(1, 0, 0), Vector3d(-1, 1e-14, 0), {Point3d(0, 1, 0)}, {Point3d(0, -1, 0)}, kPi},
      {"the boundary 1e-12 is not equal", o, Vector3d(1, 0, 0), Vector3d(1, 1e-12, 0), {Point3d(0, 1, 0)}, {Point3d(-1e-12, 1, 0)}, 1e-12},
      {"opposite with the Y axis as the helper axis", o, Vector3d(1, 0, 0.5), Vector3d(-1, 0, -0.5), {Point3d(0, 1, 0), Point3d(0, 0, 1), Point3d(1, 0, 0.5)}, {Point3d(0, -1, 0), Point3d(-0.8, 0, 0.6), Point3d(-1, 0, -0.5)}, kPi},
      {"opposite with a negative component", o, Vector3d(0, -3, 0), Vector3d(0, 2, 0), {Point3d(1, 0, 0), Point3d(0, 0, 1), Point3d(0, 5, 0)}, {Point3d(-1, 0, 0), Point3d(0, 0, 1), Point3d(0, -5, 0)}, kPi},
      {"nearly opposite is not opposite", o, Vector3d(1, 0, 0), Vector3d(-1, 0.01, 0), {Point3d(1, 0, 0), Point3d(0, 0, 4)}, {Point3d(-1 / std::sqrt(1.0001), 0.01 / std::sqrt(1.0001), 0), Point3d(0, 0, 4)}, kPi - std::atan(0.01)},
      {"nearly equal is not equal", o, Vector3d(1, 0, 0), Vector3d(1, 1e-7, 0), {Point3d(0, 1, 0)}, {Point3d(-std::sin(std::atan(1e-7)), std::cos(std::atan(1e-7)), 0)}, std::atan(1e-7)},
      {"opposite along y", o, Vector3d(0, 1, 0), Vector3d(0, -1, 0), {Point3d(0, 0, 1), Point3d(1, 0, 0), Point3d(0, 1, 0)}, {Point3d(0, 0, 1), Point3d(-1, 0, 0), Point3d(0, -1, 0)}, kPi},
  };
  for (const Hand& h : hand) {
    std::vector<Value> g;
    for (const Point3d& p : h.pts) g.push_back(P(p.x, p.y, p.z));
    auto r = run(g, h.centre, h.from, h.to);
    BothWays(*r, std::string("Rotate Direction ") + h.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.Out(0).ItemCount() == h.pts.size(), what + ": no error (" + x.node->error + ")");
      for (size_t i = 0; i < h.pts.size(); ++i)
        Chk(PointIs(x.Item(0, i), h.want[i].x, h.want[i].y, h.want[i].z, 1e-12), what + ": point " + std::to_string(i) + " goes to (" + F(h.want[i].x) + ", " + F(h.want[i].y) + ", " + F(h.want[i].z) + ") (got " + F(x.Item(0, i).point.x) + ", " + F(x.Item(0, i).point.y) + ", " + F(x.Item(0, i).point.z) + ")");
      Chk(Near(x.Num(1), h.angle, 1e-9), what + ": angle " + F(h.angle) + " (got " + F(x.Num(1)) + ")");
      if (std::string(h.name).find("exactly") != std::string::npos) Chk(x.Num(1) == h.angle, what + ": the angle is exactly " + F(h.angle));
      if (std::string(h.name).find("boundary") != std::string::npos) Chk(Near(x.Num(1), 1e-12, 1e-20), what + ": the angle is the 1e-12 of the input, not snapped to 0");
    });
  }
  {  // scattered pairs
    unsigned s = 8675309u;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0 * 2.0 - 1.0; };
    int done = 0;
    bool ok = true;
    for (int i = 0; i < 60 && done < 24; ++i) {
      const Vector3d f(rnd() * 5, rnd() * 5, rnd() * 5), t(rnd() * 3, rnd() * 3, rnd() * 3);
      const Vector3d cr = ON_CrossProduct(f, t);
      if (f.Length() < 0.2 || t.Length() < 0.2 || cr.Length() < 1e-3 * f.Length() * t.Length()) continue;
      ++done;
      const Point3d c(rnd() * 4, rnd() * 4, rnd() * 4), p(rnd() * 6, rnd() * 6, rnd() * 6);
      auto r = run({V(f.x, f.y, f.z), P(p.x, p.y, p.z), P(c.x, c.y, c.z)}, c, f, t);
      r->Solve();
      const double ang = std::atan2(cr.Length(), f * t);
      Vector3d tu = t;
      tu.Unitize();
      const Value fv = r->Item(0, 0), pv = r->Item(0, 1), cv = r->Item(0, 2);
      const Vector3d dp = QuatRotate(p - c, cr, ang);
      ok = ok && r->node->error.empty() && fv.kind == Kind::Vector && Near(fv.point.x, tu.x * f.Length(), 1e-12) && Near(fv.point.y, tu.y * f.Length(), 1e-12) && Near(fv.point.z, tu.z * f.Length(), 1e-12) &&
           Near(r->Num(1), ang, 1e-9) && PointIs(pv, c.x + dp.x, c.y + dp.y, c.z + dp.z, 1e-12) && PointIs(cv, c.x, c.y, c.z, 1e-12) && Near(pv.point.DistanceTo(c), p.DistanceTo(c), 1e-12);
    }
    Chk(done == 24 && ok, "Rotate Direction: 24 scattered direction pairs carry From onto To, give the angle, agree with the quaternion route and keep the centre");
  }
  {  // the defaults: centre the origin, From the X axis, To the Y axis
    Rig r("Rotate Direction");
    r.FeedList(0, {P(1, 0, 0), P(0, 0, 3)});
    r.Solve();
    Chk(r.node->error.empty() && PointIs(r.Item(0, 0), 0, 1, 0, 1e-12) && PointIs(r.Item(0, 1), 0, 0, 3, 1e-12) && Near(r.Num(1), kPi / 2, 1e-12), "Rotate Direction: the defaults turn X onto Y about the origin");
    Rig c("Rotate Direction");
    c.FeedList(0, {P(3, 2, 2)});
    c.FeedList(1, {P(2, 2, 2)});
    c.Solve();
    Chk(PointIs(c.Item(0), 2, 3, 2, 1e-12), "Rotate Direction: a given centre with the default directions: (3,2,2) about (2,2,2) goes to (2,3,2)");
    for (int port : {1, 2, 3}) {
      Rig t("Rotate Direction");
      t.FeedList(0, {P(1, 2, 3)});
      t.FeedList(port, {T("abc")});
      t.Solve();
      Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Rotate Direction refuses text on input " + std::to_string(port));
    }
  }
  {  // refused
    const double nan = std::nan(""), inf = 1.0 / 0.0 * 1.0;
    struct Bad { const char* name; Point3d c; Vector3d f, t; };
    const Bad bad[] = {{"zero From", o, Vector3d(0, 0, 0), Vector3d(1, 0, 0)}, {"zero To", o, Vector3d(1, 0, 0), Vector3d(0, 0, 0)}, {"NaN From", o, Vector3d(nan, 0, 1), Vector3d(1, 0, 0)},
                       {"infinite To", o, Vector3d(1, 0, 0), Vector3d(0, inf, 0)}, {"infinite centre", Point3d(inf, 0, 0), Vector3d(1, 0, 0), Vector3d(0, 1, 0)}};
    for (const Bad& b : bad) {
      auto r = run({P(1, 2, 3)}, b.c, b.f, b.t);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0 && r->Out(1).ItemCount() == 0, std::string("Rotate Direction refuses ") + b.name);
      const bool zero_case = std::string(b.name).find("zero") != std::string::npos;
      Chk(r->node->error.find(zero_case ? "zero" : "finite") != std::string::npos, std::string("Rotate Direction names the reason for ") + b.name + " (" + r->node->error + ")");
    }
  }
}

// A closed box mesh from integer corners (floats are exact): vertex index = x + 2 y + 4 z of the corner bits, six outward-facing quads.
Value BoxMeshValue(double x0, double y0, double z0, double x1, double y1, double z1) {
  dino8::kernel::Mesh m;
  ON_Mesh& r = m.raw();
  for (int i = 0; i < 8; ++i) r.m_V.Append(ON_3fPoint(static_cast<float>(i & 1 ? x1 : x0), static_cast<float>(i & 2 ? y1 : y0), static_cast<float>(i & 4 ? z1 : z0)));
  const int quads[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
  for (const auto& q : quads) {
    ON_MeshFace f;
    f.vi[0] = q[0]; f.vi[1] = q[1]; f.vi[2] = q[2]; f.vi[3] = q[3];
    r.m_F.Append(f);
  }
  return Value::MeshV(m);
}

std::vector<Point3d> BrepVertices(const dino8::kernel::Brep& b) {
  std::vector<Point3d> v;
  for (int i = 0; i < b.raw().m_V.Count(); ++i) v.push_back(b.raw().m_V[i].point);
  return v;
}
std::vector<Point3d> MeshVertices(const dino8::kernel::Mesh& m) {
  std::vector<Point3d> v;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) v.push_back(Point3d(m.raw().m_V[i].x, m.raw().m_V[i].y, m.raw().m_V[i].z));
  return v;
}
// Every wanted point has a vertex within tol, and there are as many vertices as wanted points.
bool SameVertexSet(const std::vector<Point3d>& got, const std::vector<Point3d>& want, double tol) {
  if (got.size() != want.size()) return false;
  for (const Point3d& w : want) {
    bool found = false;
    for (const Point3d& g : got) if (g.DistanceTo(w) <= tol) { found = true; break; }
    if (!found) return false;
  }
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Rotate 3D on surfaces, solids and meshes (the part of D8-GH-XFORM-0034 that the point, vector, polyline and plane test leaves out). Clauses: (1) a welded box solid 3 x 4 x 6 turned 0.9 rad about the axis (1,2,2) through (1,-1,2): the volume stays 72 and the area 108 (closed forms of the box), the solid stays
// a solid (IsSolid) with 8 vertices, and each of the 8 corners is where the quaternion route puts the corner of the original; (2) a welded cylinder of radius 1.5 and height 4 on the Z axis turned the same way: volume pi r^2 h = 9 pi and area 2 pi r (r + h) = 16.5 pi stay, it has the same vertices count and each vertex is the turned
// original vertex; a quarter turn about the cylinder's own axis keeps its vertex circle in place: the 2 seam vertices are turned by the quaternion route; (3) a bilinear patch through (1,0,0) (4,1,0) (1,2,3) (4,3,3) turned the same way: its four corner points are the turned corners, the parallelogram area |a x b| stays and the
// patch stays flat with the turned normal; (4) a closed box mesh 2 x 3 x 4 (24 volume, 52 area) turned: every vertex is the turned vertex (floats, 1e-5), volume and area stay and the face count is the same; (5) a cylinder mesh turned: volume and area stay (they are the same as before the turn) and every vertex is the turned vertex; (6) a different
// angle gives different corners (the angle really is used: 0.9 and -0.9 differ, the half turn about the box centre maps the box onto itself), a turn by 2 pi and a turn by 0 about any axis give the original corners; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowRotate3DTurnsSurfacesSolidsMeshes) {
  using dino8::kernel::Brep;
  using dino8::kernel::NurbsSurface;
  const Point3d centre(1, -1, 2);
  const Vector3d axis(1, 2, 2);
  const double a = 0.9;
  auto turn = [&](const Point3d& p, double angle) { const Vector3d d = QuatRotate(p - centre, axis, angle); return Point3d(centre.x + d.x, centre.y + d.y, centre.z + d.z); };
  auto run = [&](const Value& g, double angle, const Vector3d& ax, const Point3d& c) {
    auto r = std::make_unique<Rig>("Rotate 3D");
    r->FeedList(0, {g});
    r->FeedNums(1, {angle});
    r->FeedList(2, {P(c.x, c.y, c.z)});
    r->FeedList(3, {V(ax.x, ax.y, ax.z)});
    return r;
  };
  {  // the box solid
    const Brep box = Brep::BoxWelded(1, 2, 3, 4, 6, 9);
    const std::vector<Point3d> corners = {Point3d(1, 2, 3), Point3d(4, 2, 3), Point3d(1, 6, 3), Point3d(4, 6, 3), Point3d(1, 2, 9), Point3d(4, 2, 9), Point3d(1, 6, 9), Point3d(4, 6, 9)};
    std::vector<Point3d> want;
    for (const Point3d& p : corners) want.push_back(turn(p, a));
    auto r = run(Value::BrepV(box), a, axis, centre);
    BothWays(*r, "Rotate 3D box solid", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Brep && v.brep != nullptr, what + ": a brep comes out");
      if (!v.brep) return;
      Chk(Near(v.brep->Volume(), 72.0, 1e-7), what + ": the volume is still 3 x 4 x 6 = 72 (got " + F(v.brep->Volume()) + ")");
      Chk(Near(v.brep->Area(), 108.0, 1e-7), what + ": the area is still 2 (12 + 18 + 24) = 108 (got " + F(v.brep->Area()) + ")");
      Chk(v.brep->raw().IsSolid(), what + ": it is still a solid");
      Chk(SameVertexSet(BrepVertices(*v.brep), want, 1e-9), what + ": the 8 corners are the corners turned by the quaternion route");
    });
    auto neg = run(Value::BrepV(box), -a, axis, centre);
    neg->Solve();
    Chk(!SameVertexSet(BrepVertices(*neg->Item(0).brep), want, 1e-3), "Rotate 3D box solid: the angle -0.9 does not give the corners of +0.9");
    auto full = run(Value::BrepV(box), 2 * kPi, axis, centre);
    full->Solve();
    Chk(SameVertexSet(BrepVertices(*full->Item(0).brep), corners, 1e-9), "Rotate 3D box solid: a full turn gives the original corners");
    auto none = run(Value::BrepV(box), 0.0, axis, centre);
    none->Solve();
    Chk(SameVertexSet(BrepVertices(*none->Item(0).brep), corners, 1e-12), "Rotate 3D box solid: a turn by 0 gives the original corners");
    // a turn by a larger angle about the same oblique axis (2.4 rad) goes where the quaternion route puts it too
    std::vector<Point3d> want24;
    for (const Point3d& p : corners) want24.push_back(turn(p, 2.4));
    auto big = run(Value::BrepV(box), 2.4, axis, centre);
    big->Solve();
    Chk(SameVertexSet(BrepVertices(*big->Item(0).brep), want24, 1e-9) && Near(big->Item(0).brep->Volume(), 72.0, 1e-7), "Rotate 3D box solid: 2.4 rad about the oblique axis agrees with the quaternion route and keeps the volume");
    // the half turn about the vertical axis through the box centre (2.5, 4, 6) maps the box onto itself
    auto half = run(Value::BrepV(box), kPi, Vector3d(0, 0, 1), Point3d(2.5, 4, 6));
    half->Solve();
    Chk(SameVertexSet(BrepVertices(*half->Item(0).brep), corners, 1e-9), "Rotate 3D box solid: a half turn about the vertical axis through its centre maps the box onto itself");
  }
  {  // the cylinder solid
    const Brep cyl = Brep::CylinderWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 1.5, 4.0);
    const std::vector<Point3d> verts = BrepVertices(cyl);
    std::vector<Point3d> want;
    for (const Point3d& p : verts) want.push_back(turn(p, a));
    auto r = run(Value::BrepV(cyl), a, axis, centre);
    BothWays(*r, "Rotate 3D cylinder solid", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Brep && v.brep != nullptr, what + ": a brep comes out");
      if (!v.brep) return;
      Chk(Near(v.brep->Volume(), 9 * kPi, 1e-6), what + ": the volume is still pi r^2 h = 9 pi (got " + F(v.brep->Volume()) + ")");
      Chk(Near(v.brep->Area(), 16.5 * kPi, 1e-6), what + ": the area is still 2 pi r (r + h) = 16.5 pi (got " + F(v.brep->Area()) + ")");
      Chk(v.brep->raw().IsSolid() && v.brep->raw().m_F.Count() == cyl.raw().m_F.Count(), what + ": still a solid with the same faces");
      Chk(SameVertexSet(BrepVertices(*v.brep), want, 1e-9), what + ": each vertex is the turned original vertex");
    });
    // a quarter turn about the cylinder's own axis through its base centre moves the seam vertices by 90 degrees and keeps the volume
    auto q = run(Value::BrepV(cyl), kPi / 2, Vector3d(0, 0, 1), Point3d(0, 0, 0));
    q->Solve();
    std::vector<Point3d> qwant;
    for (const Point3d& p : verts) qwant.push_back(Point3d(-p.y, p.x, p.z));
    Chk(SameVertexSet(BrepVertices(*q->Item(0).brep), qwant, 1e-9) && Near(q->Item(0).brep->Volume(), 9 * kPi, 1e-6), "Rotate 3D cylinder solid: a quarter turn about its own axis sends (x, y, z) to (-y, x, z)");
  }
  {  // a flat bilinear patch
    const Point3d p00(1, 0, 0), p10(4, 1, 0), p01(1, 2, 3), p11(4, 3, 3);
    // control grid order: u slow, v fast: CV(0,0) CV(0,1) CV(1,0) CV(1,1)
    const NurbsSurface srf = NurbsSurface::FromControlGrid({p00, p01, p10, p11}, 2, 2, 1, 1);
    auto r = run(Value::Surface(srf), a, axis, centre);
    BothWays(*r, "Rotate 3D surface patch", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Surface && v.surface != nullptr, what + ": a surface comes out");
      if (!v.surface) return;
      const ON_NurbsSurface& s = v.surface->raw();
      const Point3d corners[4] = {p00, p10, p01, p11};
      const double us[4] = {s.Domain(0).Min(), s.Domain(0).Max(), s.Domain(0).Min(), s.Domain(0).Max()};
      const double vs[4] = {s.Domain(1).Min(), s.Domain(1).Min(), s.Domain(1).Max(), s.Domain(1).Max()};
      for (int i = 0; i < 4; ++i) {
        const Point3d w = turn(corners[i], a);
        const ON_3dPoint got = s.PointAt(us[i], vs[i]);
        Chk(Near(got.x, w.x, 1e-9) && Near(got.y, w.y, 1e-9) && Near(got.z, w.z, 1e-9), what + ": corner " + std::to_string(i) + " is the turned corner");
      }
      const Vector3d ea = s.PointAt(s.Domain(0).Max(), s.Domain(1).Min()) - s.PointAt(s.Domain(0).Min(), s.Domain(1).Min());
      const Vector3d eb = s.PointAt(s.Domain(0).Min(), s.Domain(1).Max()) - s.PointAt(s.Domain(0).Min(), s.Domain(1).Min());
      const Vector3d cr = ON_CrossProduct(ea, eb);
      // closed forms of the original: a = (3,1,0), b = (0,2,3): a x b = (3, -9, 6), area sqrt(9 + 81 + 36) = sqrt 126
      Chk(Near(cr.Length(), std::sqrt(126.0), 1e-9), what + ": the parallelogram area is still sqrt(126) (got " + F(cr.Length()) + ")");
      const Vector3d nw = QuatRotate(Vector3d(3, -9, 6), axis, a);
      Chk(VecIs(cr, nw.x, nw.y, nw.z, 1e-9), what + ": the normal is the turned normal");
      const Point3d mid = turn(Point3d(2.5, 1.5, 1.5), a);
      const ON_3dPoint gm = s.PointAt(0.5 * (s.Domain(0).Min() + s.Domain(0).Max()), 0.5 * (s.Domain(1).Min() + s.Domain(1).Max()));
      Chk(Near(gm.x, mid.x, 1e-9) && Near(gm.y, mid.y, 1e-9) && Near(gm.z, mid.z, 1e-9), what + ": the middle of the patch is the turned middle (the patch is not warped)");
    });
  }
  {  // the box mesh
    const Value mesh = BoxMeshValue(0, 0, 0, 2, 3, 4);
    const std::vector<Point3d> corners = MeshVertices(*mesh.mesh);
    std::vector<Point3d> want;
    for (const Point3d& p : corners) want.push_back(turn(p, a));
    auto r = run(mesh, a, axis, centre);
    BothWays(*r, "Rotate 3D box mesh", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Mesh && v.mesh != nullptr, what + ": a mesh comes out");
      if (!v.mesh) return;
      Chk(Near(v.mesh->Volume(), 24.0, 1e-4), what + ": the volume is still 2 x 3 x 4 = 24 (got " + F(v.mesh->Volume()) + ")");
      Chk(Near(v.mesh->Area(), 52.0, 1e-4), what + ": the area is still 2 (6 + 8 + 12) = 52 (got " + F(v.mesh->Area()) + ")");
      Chk(v.mesh->FaceCount() == mesh.mesh->FaceCount() && v.mesh->VertexCount() == 8, what + ": the same faces and 8 vertices");
      Chk(SameVertexSet(MeshVertices(*v.mesh), want, 1e-5), what + ": every vertex is the turned vertex");
    });
  }
  {  // a cylinder mesh
    const dino8::kernel::Mesh cm = dino8::kernel::Mesh::Cylinder(Point3d(0, 0, 0), Vector3d(0, 0, 1), 1.5, 4.0, 16, 4);
    const double vol0 = cm.Volume(), area0 = cm.Area();
    // closed forms of the 16-sided prism the mesh is: volume (n/2) r^2 sin(2 pi / n) h and area n r sin(pi / n)... (the lateral rectangles) plus the two n-gon caps
    const double n = 16, r_ = 1.5, h = 4.0;
    const double prism_vol = 0.5 * n * r_ * r_ * std::sin(2 * kPi / n) * h;
    const double prism_area = n * r_ * r_ * std::sin(2 * kPi / n) + n * 2 * r_ * std::sin(kPi / n) * h;
    Chk(Near(vol0, prism_vol, 1e-4 * prism_vol), "Rotate 3D cylinder mesh: the mesh before the turn has the volume of its 16-sided prism (setup check, got " + F(vol0) + " against " + F(prism_vol) + ")");
    Chk(Near(area0, prism_area, 1e-4 * prism_area), "Rotate 3D cylinder mesh: and the area of its 16-sided prism (setup check, got " + F(area0) + " against " + F(prism_area) + ")");
    const std::vector<Point3d> verts = MeshVertices(cm);
    std::vector<Point3d> want;
    for (const Point3d& p : verts) want.push_back(turn(p, a));
    auto r = run(Value::MeshV(cm), a, axis, centre);
    BothWays(*r, "Rotate 3D cylinder mesh", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Mesh && v.mesh != nullptr, what + ": a mesh comes out");
      if (!v.mesh) return;
      Chk(Near(v.mesh->Volume(), vol0, 1e-4 * vol0), what + ": the volume is kept (got " + F(v.mesh->Volume()) + " against " + F(vol0) + ")");
      Chk(Near(v.mesh->Area(), area0, 1e-4 * area0), what + ": the area is kept (got " + F(v.mesh->Area()) + " against " + F(area0) + ")");
      Chk(SameVertexSet(MeshVertices(*v.mesh), want, 2e-5), what + ": every vertex is the turned vertex");
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Move on curves, surfaces and meshes (the part of D8-GH-XFORM-0010 that the point test leaves out). Clauses: (1) a polyline curve with 4 vertices moved by (3,-2,5): every control vertex is the vertex plus the motion, the curve length is unchanged, the number of control points is unchanged; (2) a bilinear patch moved by (-1,4,0.5): its four corners and
// middle are moved by that vector, the parallelogram area and the normal are unchanged; (3) a closed box mesh 2 x 3 x 4 moved by (10,20,30): every vertex is moved, volume 24 and area 52 are unchanged and the bounding box is the original shifted by the motion; (4) a zero motion gives the same geometry; (5) the opposite
// motion undoes a motion; (6) a welded box solid moved by (1,1,1) has the corners moved and the volume 72; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowMoveCarriesCurvesSurfacesMeshes) {
  using dino8::kernel::Brep;
  using dino8::kernel::NurbsSurface;
  auto run = [&](const Value& g, const Vector3d& m) {
    auto r = std::make_unique<Rig>("Move");
    r->FeedList(0, {g});
    r->FeedList(1, {V(m.x, m.y, m.z)});
    return r;
  };
  {
    const std::vector<Point3d> cv = {Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(3, 4, 0), Point3d(3, 4, 12)};
    const Vector3d m(3, -2, 5);
    auto r = run(Value::Curve(bl::PolyCurve(cv, false)), m);
    BothWays(*r, "Move polyline curve", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Curve && v.curve != nullptr && v.curve->raw().CVCount() == 4, what + ": a curve with 4 control vertices comes out");
      if (!v.curve || v.curve->raw().CVCount() != 4) return;
      bool ok = true;
      for (int i = 0; i < 4; ++i) {
        ON_3dPoint q;
        v.curve->raw().GetCV(i, q);
        ok = ok && Near(q.x, cv[static_cast<size_t>(i)].x + m.x, 1e-12) && Near(q.y, cv[static_cast<size_t>(i)].y + m.y, 1e-12) && Near(q.z, cv[static_cast<size_t>(i)].z + m.z, 1e-12);
      }
      Chk(ok, what + ": every control vertex is moved by (3, -2, 5)");
      const double len = v.curve->LengthToTolerance(1e-10);
      Chk(Near(len, 3 + 4 + 12, 1e-9), what + ": the length is still 3 + 4 + 12 = 19 (got " + F(len) + ")");
    });
  }
  {
    const Point3d p00(1, 0, 0), p10(4, 1, 0), p01(1, 2, 3), p11(4, 3, 3);
    const NurbsSurface srf = NurbsSurface::FromControlGrid({p00, p01, p10, p11}, 2, 2, 1, 1);
    const Vector3d m(-1, 4, 0.5);
    auto r = run(Value::Surface(srf), m);
    BothWays(*r, "Move bilinear patch", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Surface && v.surface != nullptr, what + ": a surface comes out");
      if (!v.surface) return;
      const ON_NurbsSurface& s = v.surface->raw();
      const Point3d corners[4] = {p00, p10, p01, p11};
      const double us[4] = {s.Domain(0).Min(), s.Domain(0).Max(), s.Domain(0).Min(), s.Domain(0).Max()};
      const double vs[4] = {s.Domain(1).Min(), s.Domain(1).Min(), s.Domain(1).Max(), s.Domain(1).Max()};
      for (int i = 0; i < 4; ++i) {
        const ON_3dPoint got = s.PointAt(us[i], vs[i]);
        Chk(Near(got.x, corners[i].x + m.x, 1e-12) && Near(got.y, corners[i].y + m.y, 1e-12) && Near(got.z, corners[i].z + m.z, 1e-12), what + ": corner " + std::to_string(i) + " is moved by (-1, 4, 0.5)");
      }
      const ON_3dPoint mid = s.PointAt(0.5 * (s.Domain(0).Min() + s.Domain(0).Max()), 0.5 * (s.Domain(1).Min() + s.Domain(1).Max()));
      Chk(Near(mid.x, 2.5 + m.x, 1e-12) && Near(mid.y, 1.5 + m.y, 1e-12) && Near(mid.z, 1.5 + m.z, 1e-12), what + ": the middle is moved by the same vector");
      const Vector3d ea = s.PointAt(s.Domain(0).Max(), s.Domain(1).Min()) - s.PointAt(s.Domain(0).Min(), s.Domain(1).Min());
      const Vector3d eb = s.PointAt(s.Domain(0).Min(), s.Domain(1).Max()) - s.PointAt(s.Domain(0).Min(), s.Domain(1).Min());
      const Vector3d cr = ON_CrossProduct(ea, eb);
      Chk(VecIs(cr, 3, -9, 6, 1e-12), what + ": the normal (3, -9, 6) and the area sqrt(126) are unchanged");
    });
  }
  {
    const Value mesh = BoxMeshValue(0, 0, 0, 2, 3, 4);
    const Vector3d m(10, 20, 30);
    auto r = run(mesh, m);
    BothWays(*r, "Move box mesh", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Mesh && v.mesh != nullptr && v.mesh->VertexCount() == 8, what + ": a mesh with 8 vertices comes out");
      if (!v.mesh) return;
      std::vector<Point3d> want;
      for (const Point3d& p : MeshVertices(*mesh.mesh)) want.push_back(Point3d(p.x + m.x, p.y + m.y, p.z + m.z));
      Chk(SameVertexSet(MeshVertices(*v.mesh), want, 1e-4), what + ": every vertex is moved by (10, 20, 30)");
      Chk(Near(v.mesh->Volume(), 24.0, 1e-3) && Near(v.mesh->Area(), 52.0, 1e-3), what + ": volume 24 and area 52 are unchanged (got " + F(v.mesh->Volume()) + " and " + F(v.mesh->Area()) + ")");
      ON_BoundingBox bb;
      v.mesh->raw().GetBoundingBox(bb);
      Chk(Near(bb.m_min.x, 10, 1e-4) && Near(bb.m_min.y, 20, 1e-4) && Near(bb.m_min.z, 30, 1e-4) && Near(bb.m_max.x, 12, 1e-4) && Near(bb.m_max.y, 23, 1e-4) && Near(bb.m_max.z, 34, 1e-4), what + ": the bounding box is (10,20,30)-(12,23,34)");
    });
    auto zero = run(mesh, Vector3d(0, 0, 0));
    zero->Solve();
    Chk(SameVertexSet(MeshVertices(*zero->Item(0).mesh), MeshVertices(*mesh.mesh), 1e-12), "Move box mesh: a zero motion leaves every vertex where it was");
    auto back = run(r->Item(0), Vector3d(-10, -20, -30));
    back->Solve();
    Chk(SameVertexSet(MeshVertices(*back->Item(0).mesh), MeshVertices(*mesh.mesh), 1e-4), "Move box mesh: the opposite motion undoes the motion");
  }
  {  // no motion wired: the default motion is zero
    Rig d("Move");
    d.FeedList(0, {P(1, 2, 3), Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(1, 1, 1)}, false))});
    d.Solve();
    ON_3dPoint q;
    d.Item(0, 1).curve->raw().GetCV(1, q);
    Chk(d.node->error.empty() && PointIs(d.Item(0, 0), 1, 2, 3, 1e-12) && Near(q.x, 1, 1e-12) && Near(q.y, 1, 1e-12) && Near(q.z, 1, 1e-12), "Move: the default motion is zero (a point and a curve stay)");
  }
  {
    const Brep box = Brep::BoxWelded(1, 2, 3, 4, 6, 9);
    auto r = run(Value::BrepV(box), Vector3d(1, 1, 1));
    BothWays(*r, "Move box solid", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Brep && v.brep != nullptr, what + ": a brep comes out");
      if (!v.brep) return;
      std::vector<Point3d> want;
      for (const Point3d& p : BrepVertices(box)) want.push_back(Point3d(p.x + 1, p.y + 1, p.z + 1));
      Chk(SameVertexSet(BrepVertices(*v.brep), want, 1e-12) && Near(v.brep->Volume(), 72.0, 1e-7), what + ": the corners are moved by (1,1,1) and the volume is 72");
    });
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
