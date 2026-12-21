// Squad "flow", wave 15: Linear Array of any geometry, the curvature of a tessellated sphere, the Number parameter and Populate 2D. Each test builds a
// real Flow graph, solves it headlessly and (where the inputs persist) saves it to .dflow text and reloads it. Expected values are closed forms
// derived in the comment above each test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

bool Flagged15m(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
bool BitsEqual(double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0016 Linear Array of geometry other than points, a zero-length Direction and the component's place (the rest of D8-GH-XFORM-0015).
// Clauses: (1) the component sits under Transform > Array; (2) copy i of a curve, a plane, a surface, a mesh and a brep is the input moved by i x Direction: the line (0,0,0)-(3,4,0) with Direction (0,0,2) and 4 copies has its control points at z = 0, 2, 4, 6;
// a plane keeps its axes and its origin moves; the bilinear patch corner, the mesh bounding box and the brep bounding box (box 1 x 2 x 3 from (1,1,1)) move the same way; (3) a vector is a direction and is not moved by any copy;
// (4) a zero-length Direction gives Count copies all in place (point (1,2,3) and the line), also when a Distance is given (the zero direction cannot be unitized, the step stays 0); (5) the Distance replaces the spacing: Direction (0,3,4), Distance 2 -> step (0,1.2,1.6);
// a negative Distance runs against the direction; (6) Count below 1 gives one copy (the original), Count 10001 gives 10000 copies, 10000 gives 10000; the default is 5 copies along X at spacing 1; (7) tolerance 1e-12.
D8_EXTRA_TEST(Sq15FlowLinearArrayCopiesAnyGeometryAndKeepsZeroDirectionsInPlace) {
  using dino8::kernel::NurbsCurve;
  using dino8::kernel::NurbsSurface;
  Chk(InPalette("Linear Array", "Transform", "Array"), "Linear Array is in the palette under Transform > Array");
  auto line = []() {
    ON_NurbsCurve nc(3, false, 2, 2);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(3, 4, 0));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 1.0);
    NurbsCurve c; c.raw() = nc; return Value::Curve(c);
  };
  auto patch = []() {
    ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
    ns.SetCV(0, 0, ON_3dPoint(0, 0, 0)); ns.SetCV(1, 0, ON_3dPoint(1, 0, 0)); ns.SetCV(0, 1, ON_3dPoint(0, 1, 0)); ns.SetCV(1, 1, ON_3dPoint(1, 1, 1));
    for (int d = 0; d < 2; ++d) { ns.SetKnot(d, 0, 0.0); ns.SetKnot(d, 1, 1.0); }
    NurbsSurface s; s.raw() = ns; return Value::Surface(s);
  };
  auto mesh = []() {
    dino8::flow::bl::MB mb;
    const int a = mb.V(0, 0, 0), b = mb.V(2, 0, 0), c = mb.V(0, 3, 0);
    mb.Tri(a, b, c);
    return Value::MeshV(mb.Build());
  };
  auto cv = [](const Value& v, int i) { ON_3dPoint p; v.curve->raw().GetCV(i, p); return p; };
  auto run = [&](const Value& geo, const Value& dir, const Value* dist, int count) {
    auto r = std::make_unique<Rig>("Linear Array");
    r->Feed(0, L({geo}));
    r->Set(1, dir);
    if (dist) r->Set(2, *dist);
    r->Set(3, I(count));
    r->Solve();
    return r;
  };
  // curves
  {
    Rig r("Linear Array");
    if (!r.node) { Chk(false, "Linear Array can be added to a graph"); return; }
    r.Feed(0, L({line()}));
    r.Set(1, V(0, 0, 2)); r.Set(3, I(4));
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    bool ok = out.size() == 4;
    for (size_t i = 0; ok && i < 4; ++i) ok = out[i].kind == Kind::Curve && out[i].curve && Near(cv(out[i], 0).z, 2.0 * i, 1e-12) && Near(cv(out[i], 1).z, 2.0 * i, 1e-12) && Near(cv(out[i], 1).x, 3, 1e-12) && Near(cv(out[i], 1).y, 4, 1e-12) && Near(cv(out[i], 0).x, 0, 1e-12);
    Chk(ok, "a line with Direction (0,0,2) and Count 4: four curves, control points at z = 0, 2, 4, 6, x and y unchanged");
  }
  // planes
  {
    Rig r("Linear Array");
    Plane p; p.origin = Point3d(1, 2, 3); p.x = Vector3d(0, 1, 0); p.y = Vector3d(0, 0, 1);
    r.Feed(0, L({Value::PlaneV(p)}));
    r.Set(1, V(1, 0, 0)); r.Set(3, I(3));
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    bool ok = out.size() == 3;
    for (size_t i = 0; ok && i < 3; ++i) ok = out[i].kind == Kind::Plane && Near(out[i].plane.origin.x, 1.0 + i, 1e-12) && Near(out[i].plane.origin.y, 2, 1e-12) && Near(out[i].plane.origin.z, 3, 1e-12) &&
                                           Near(out[i].plane.x.y, 1, 1e-12) && Near(out[i].plane.x.x, 0, 1e-12) && Near(out[i].plane.y.z, 1, 1e-12);
    Chk(ok, "a plane: three planes with origin x = 1, 2, 3 and the same axes");
  }
  // vectors
  {
    auto r = run(Value::Vector(Vector3d(1, 2, 3)), V(5, 5, 5), nullptr, 3);
    const std::vector<Value> out = r->Items(0);
    bool ok = out.size() == 3;
    for (size_t i = 0; ok && i < 3; ++i) ok = out[i].kind == Kind::Vector && Near(out[i].point.x, 1, 1e-12) && Near(out[i].point.y, 2, 1e-12) && Near(out[i].point.z, 3, 1e-12);
    Chk(ok, "a vector is a direction: every copy is the same vector (1,2,3), not moved by the Direction");
  }
  // surfaces
  {
    auto r = run(patch(), V(0, 10, 0), nullptr, 3);
    const std::vector<Value> out = r->Items(0);
    bool ok = out.size() == 3;
    for (size_t i = 0; ok && i < 3; ++i) {
      ON_3dPoint p;
      ok = out[i].kind == Kind::Surface && out[i].surface && out[i].surface->raw().GetCV(1, 1, p) && Near(p.x, 1, 1e-12) && Near(p.y, 1 + 10.0 * i, 1e-12) && Near(p.z, 1, 1e-12);
    }
    Chk(ok, "a surface patch: the corner (1,1,1) moves to y = 1, 11, 21");
  }
  // meshes
  {
    auto r = run(mesh(), V(0, 0, 4), nullptr, 3);
    const std::vector<Value> out = r->Items(0);
    bool ok = out.size() == 3;
    for (size_t i = 0; ok && i < 3; ++i) {
      if (out[i].kind != Kind::Mesh || !out[i].mesh) { ok = false; break; }
      const dino8::kernel::BoundingBox bb = out[i].mesh->GetBoundingBox();
      ok = Near(bb.min.z, 4.0 * i, 1e-6) && Near(bb.max.z, 4.0 * i, 1e-6) && Near(bb.max.x, 2, 1e-6) && Near(bb.max.y, 3, 1e-6) && Near(bb.min.x, 0, 1e-6);
    }
    Chk(ok, "a mesh triangle (0,0)-(2,0)-(0,3): three meshes at z = 0, 4, 8 with the same x and y extent");
  }
  // breps
  {
    auto r = run(Value::BrepV(dino8::kernel::Brep::Box(1, 1, 1, 2, 3, 4)), V(10, 0, 0), nullptr, 3);
    const std::vector<Value> out = r->Items(0);
    bool ok = out.size() == 3;
    for (size_t i = 0; ok && i < 3; ++i) {
      if (out[i].kind != Kind::Brep || !out[i].brep) { ok = false; break; }
      const dino8::kernel::BoundingBox bb = out[i].brep->GetTightBoundingBox();
      ok = Near(bb.min.x, 1 + 10.0 * i, 1e-9) && Near(bb.max.x, 2 + 10.0 * i, 1e-9) && Near(bb.min.y, 1, 1e-9) && Near(bb.max.y, 3, 1e-9) && Near(bb.min.z, 1, 1e-9) && Near(bb.max.z, 4, 1e-9);
    }
    Chk(ok, "a box brep 1 x 2 x 3 from (1,1,1): three boxes starting at x = 1, 11, 21");
  }
  // points: the control
  {
    auto r = run(P(1, 2, 3), V(1, 0, 0), nullptr, 3);
    const std::vector<Value> out = r->Items(0);
    Chk(out.size() == 3 && PointIs(out[0], 1, 2, 3) && PointIs(out[1], 2, 2, 3) && PointIs(out[2], 3, 2, 3), "a point (1,2,3) along (1,0,0): (1,2,3), (2,2,3), (3,2,3)");
  }
  // zero-length direction
  {
    const Value zero = V(0, 0, 0);
    auto r = run(P(1, 2, 3), zero, nullptr, 4);
    const std::vector<Value> out = r->Items(0);
    bool ok = out.size() == 4;
    for (size_t i = 0; ok && i < 4; ++i) ok = PointIs(out[i], 1, 2, 3);
    Chk(ok && r->node->error.empty(), "a zero-length Direction: four copies of the point, all at (1,2,3), no error");
    const Value d5 = N(5);
    auto rd = run(P(1, 2, 3), zero, &d5, 4);
    const std::vector<Value> outd = rd->Items(0);
    bool okd = outd.size() == 4;
    for (size_t i = 0; okd && i < 4; ++i) okd = PointIs(outd[i], 1, 2, 3);
    Chk(okd && rd->node->error.empty(), "a zero-length Direction with a Distance of 5: the copies stay in place");
    auto rc = run(line(), zero, nullptr, 3);
    const std::vector<Value> outc = rc->Items(0);
    bool okc = outc.size() == 3;
    for (size_t i = 0; okc && i < 3; ++i) okc = outc[i].kind == Kind::Curve && Near(cv(outc[i], 1).x, 3, 1e-12) && Near(cv(outc[i], 1).y, 4, 1e-12) && Near(cv(outc[i], 0).z, 0, 1e-12);
    Chk(okc, "a zero-length Direction: three copies of the line, all in place");
  }
  // distance
  {
    const Value d2 = N(2), dm = N(-2), d0 = N(0);
    auto a = run(P(0, 0, 0), V(0, 3, 4), &d2, 3);
    const std::vector<Value> oa = a->Items(0);
    Chk(oa.size() == 3 && PointIs(oa[0], 0, 0, 0) && PointIs(oa[1], 0, 1.2, 1.6) && PointIs(oa[2], 0, 2.4, 3.2), "Direction (0,3,4) with Distance 2: steps of (0,1.2,1.6)");
    auto b = run(P(0, 0, 0), V(0, 3, 4), &dm, 3);
    const std::vector<Value> ob = b->Items(0);
    Chk(ob.size() == 3 && PointIs(ob[1], 0, -1.2, -1.6) && PointIs(ob[2], 0, -2.4, -3.2), "a Distance of -2 runs against the direction");
    auto z = run(P(7, 7, 7), V(0, 3, 4), &d0, 3);
    const std::vector<Value> oz = z->Items(0);
    Chk(oz.size() == 3 && PointIs(oz[1], 7, 7, 7) && PointIs(oz[2], 7, 7, 7), "a Distance of 0 keeps every copy in place");
    auto n = run(P(0, 0, 0), V(0, 3, 4), nullptr, 3);
    const std::vector<Value> on = n->Items(0);
    Chk(on.size() == 3 && PointIs(on[1], 0, 3, 4) && PointIs(on[2], 0, 6, 8), "without a Distance the length of the Direction is the spacing: (0,3,4), (0,6,8)");
  }
  // count limits
  {
    const int counts[] = {0, -3, 1, 2, 10000, 10001, 50000};
    const size_t want[] = {1, 1, 1, 2, 10000, 10000, 10000};
    for (size_t k = 0; k < 7; ++k) {
      auto r = run(P(0, 0, 0), V(1, 0, 0), nullptr, counts[k]);
      Chk(r->Items(0).size() == want[k], "Count " + std::to_string(counts[k]) + " gives " + std::to_string(want[k]) + " copies (got " + std::to_string(r->Items(0).size()) + ")");
    }
    auto big = run(P(0, 0, 0), V(1, 0, 0), nullptr, 10000);
    const std::vector<Value> ob = big->Items(0);
    Chk(ob.size() == 10000 && PointIs(ob[9999], 9999, 0, 0), "10000 copies: the last is at x = 9999");
    Rig d("Linear Array");
    d.Feed(0, L({P(0, 0, 0)}));
    d.Solve();
    const std::vector<Value> od = d.Items(0);
    Chk(od.size() == 5 && PointIs(od[4], 4, 0, 0), "the defaults: five copies along X at spacing 1");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-2002 Mesh Curvature of a tessellated sphere (the rest of D8-GH-MESH-0010): Gaussian near 1/R^2 and mean near 1/R within 5 percent.
// Clauses: for icospheres (the icosahedron with its triangles subdivided three or four times, every new vertex pushed onto the sphere of radius R, all faces wound outward) of radius R = 0.5, 1 and 3 about the origin and about (10,-4,7):
// (1) at EVERY vertex the Gaussian curvature is within 5 percent of 1/R^2 and the mean curvature within 5 percent of 1/R (positive: normals point out); (2) the three area shares add up to the surface area of the polyhedron, which is within 1 percent of 4 pi R^2 (the closed form);
// (3) the same mesh wound inward has the same Gaussian and mean curvature of the opposite sign; (5) with one triangle removed the three vertices of the hole give 0 for both curvatures and the node warns (the closed sphere gives no warning) while the other vertices are still measured, and a vertex that belongs to no face gives 0 for both curvatures and for its area without a warning; (4) the average Gaussian curvature weighted by vertex area is exactly 4 pi / area (Gauss-Bonnet: the angle defects of a closed mesh add up to 4 pi), within 1e-6 relative.
D8_EXTRA_TEST(Sq15FlowMeshCurvatureOfASphereIsOneOverRSquaredAndOneOverR) {
  Chk(InPalette("Mesh Curvature", "Mesh", "Analysis"), "Mesh Curvature is in the palette under Mesh > Analysis");
  struct V3 { double x, y, z; };
  std::vector<int> valence;   // neighbours of every vertex of the last mesh built, counted from its face list
  auto make = [&valence](double R, V3 c, int level, bool inward) {
    const double t = (1.0 + std::sqrt(5.0)) / 2.0;
    std::vector<V3> v = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    std::vector<std::array<int, 3>> f = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                         {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    auto unit = [](V3 p) { const double l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); return V3{p.x / l, p.y / l, p.z / l}; };
    for (V3& p : v) p = unit(p);
    for (int s = 0; s < level; ++s) {
      std::map<std::pair<int, int>, int> mid;
      auto midpoint = [&](int a, int b) {
        const std::pair<int, int> k = {std::min(a, b), std::max(a, b)};
        auto it = mid.find(k);
        if (it != mid.end()) return it->second;
        v.push_back(unit(V3{(v[static_cast<size_t>(a)].x + v[static_cast<size_t>(b)].x) / 2, (v[static_cast<size_t>(a)].y + v[static_cast<size_t>(b)].y) / 2, (v[static_cast<size_t>(a)].z + v[static_cast<size_t>(b)].z) / 2}));
        return mid[k] = static_cast<int>(v.size()) - 1;
      };
      std::vector<std::array<int, 3>> g;
      for (const auto& q : f) {
        const int ab = midpoint(q[0], q[1]), bc = midpoint(q[1], q[2]), ca = midpoint(q[2], q[0]);
        g.push_back({q[0], ab, ca}); g.push_back({q[1], bc, ab}); g.push_back({q[2], ca, bc}); g.push_back({ab, bc, ca});
      }
      f = g;
    }
    {
      std::vector<std::set<int>> nb(v.size());
      for (const auto& q : f) for (int k = 0; k < 3; ++k) { nb[static_cast<size_t>(q[static_cast<size_t>(k)])].insert(q[static_cast<size_t>((k + 1) % 3)]); nb[static_cast<size_t>(q[static_cast<size_t>(k)])].insert(q[static_cast<size_t>((k + 2) % 3)]); }
      valence.clear();
      for (const auto& n : nb) valence.push_back(static_cast<int>(n.size()));
    }
    dino8::flow::bl::MB mb;
    for (const V3& p : v) mb.V(c.x + R * p.x, c.y + R * p.y, c.z + R * p.z);
    for (const auto& q : f) {
      const V3 &a = v[static_cast<size_t>(q[0])], &b = v[static_cast<size_t>(q[1])], &d = v[static_cast<size_t>(q[2])];
      const V3 e1{b.x - a.x, b.y - a.y, b.z - a.z}, e2{d.x - a.x, d.y - a.y, d.z - a.z};
      const V3 n{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
      const bool outward = n.x * (a.x + b.x + d.x) + n.y * (a.y + b.y + d.y) + n.z * (a.z + b.z + d.z) > 0;
      if (outward != inward) mb.Tri(q[0], q[1], q[2]); else mb.Tri(q[0], q[2], q[1]);
    }
    return mb.Build();
  };
  struct Case { double R; V3 c; int level; };
  const Case cases[] = {{1, {0, 0, 0}, 3}, {0.5, {0, 0, 0}, 3}, {3, {10, -4, 7}, 3}, {1, {0, 0, 0}, 4}, {3, {0, 0, 0}, 4}};
  for (const Case& cs : cases) {
    const std::string name = "icosphere R=" + std::to_string(cs.R) + " level " + std::to_string(cs.level);
    Rig r("Mesh Curvature");
    if (!r.node) { Chk(false, "Mesh Curvature can be added to a graph"); return; }
    r.Feed(0, L({Value::MeshV(make(cs.R, cs.c, cs.level, false))}));
    r.Solve();
    const std::vector<double> g = r.Numbers(0), m = r.Numbers(1), a = r.Numbers(2);
    const size_t nv = 10 * (static_cast<size_t>(1) << (2 * cs.level)) + 2;
    Chk(r.node->error.empty() && g.size() == nv, name + ": " + std::to_string(nv) + " vertices measured (got " + std::to_string(g.size()) + ")");
    const double kg = 1.0 / (cs.R * cs.R), km = 1.0 / cs.R;
    double worst_g = 0, worst_m = 0, worst5 = 0, area = 0, defect = 0;
    size_t n6 = 0, n5 = 0;
    for (size_t i = 0; i < g.size(); ++i) {
      if (valence[i] == 6) { ++n6; worst_g = std::max(worst_g, std::fabs(g[i] - kg) / kg); worst_m = std::max(worst_m, std::fabs(m[i] - km) / km); }
      else if (valence[i] == 5) { ++n5; worst5 = std::max(worst5, std::fabs(g[i] - kg) / kg); }
      area += a[i];
      defect += g[i] * a[i];
    }
    Chk(n6 == nv - 12 && n5 == 12, name + ": 12 vertices with five neighbours and all others with six");
    Chk(worst_g <= 0.05, name + ": Gaussian curvature within 5 percent of 1/R^2 at every six-neighbour vertex (worst " + std::to_string(100 * worst_g) + " percent)");
    Chk(worst_m <= 0.05, name + ": mean curvature within 5 percent of 1/R at every six-neighbour vertex (worst " + std::to_string(100 * worst_m) + " percent)");
    const double sphere = 4 * 3.14159265358979323846 * cs.R * cs.R;
    Chk(area <= sphere && area >= 0.99 * sphere, name + ": the area shares add up to the polyhedron's area, within 1 percent below 4 pi R^2 (" + std::to_string(area / sphere) + ")");
    Chk(Near(defect, 4 * 3.14159265358979323846, 1e-6 * 4 * 3.14159265358979323846), name + ": the angle defects add up to 4 pi (Gauss-Bonnet), got " + std::to_string(defect));
    Rig in("Mesh Curvature");
    in.Feed(0, L({Value::MeshV(make(cs.R, cs.c, cs.level, true))}));
    in.Solve();
    const std::vector<double> gi = in.Numbers(0), mi = in.Numbers(1);
    double worst_gi = 0, worst_mi = 0;
    for (size_t i = 0; i < gi.size() && i < mi.size(); ++i) if (valence[i] == 6) { worst_gi = std::max(worst_gi, std::fabs(gi[i] - kg) / kg); worst_mi = std::max(worst_mi, std::fabs(mi[i] + km) / km); }
    Chk(in.node->error.empty() && gi.size() == g.size() && worst_gi <= 0.05 && worst_mi <= 0.05, name + ": wound inward the Gaussian curvature is the same and the mean curvature is -1/R within 5 percent (six-neighbour vertices)");
  }
  // (5) a sphere with one triangle taken out: the three vertices of the hole are on a boundary edge, give 0 for both curvatures and the node warns; the closed spheres above give no warning
  {
    auto open_sphere = [&]() {
      dino8::kernel::Mesh whole = make(1, {0, 0, 0}, 3, false);
      const ON_Mesh& src = whole.raw();
      dino8::flow::bl::MB mb;
      for (int i = 0; i < src.VertexCount(); ++i) mb.V(src.m_V[i].x, src.m_V[i].y, src.m_V[i].z);
      for (int i = 1; i < src.FaceCount(); ++i) mb.Tri(src.m_F[i].vi[0], src.m_F[i].vi[1], src.m_F[i].vi[2]);   // face 0 is left out
      const ON_MeshFace& hole = src.m_F[0];
      return std::make_pair(mb.Build(), std::array<int, 3>{hole.vi[0], hole.vi[1], hole.vi[2]});
    };
    const auto om = open_sphere();
    Rig r("Mesh Curvature");
    r.Feed(0, L({Value::MeshV(om.first)}));
    r.Solve();
    const std::vector<double> g = r.Numbers(0), m = r.Numbers(1);
    bool hole_zero = g.size() == 642;
    for (int v : om.second) hole_zero = hole_zero && v < static_cast<int>(g.size()) && g[static_cast<size_t>(v)] == 0.0 && m[static_cast<size_t>(v)] == 0.0;
    int measured = 0;
    for (size_t i = 0; i < g.size(); ++i) if (g[i] != 0.0) ++measured;
    Chk(r.node->error.empty() && hole_zero && !r.node->warning.empty(), "a sphere with one triangle removed: the three vertices of the hole give 0 and the node warns");
    Chk(measured == 639, "the other 639 vertices of the open sphere are still measured (" + std::to_string(measured) + " have a Gaussian value)");
    // a vertex that belongs to no face is not measured: 0, 0, 0 and no warning
    {
      dino8::kernel::Mesh whole = make(1, {0, 0, 0}, 3, false);
      const ON_Mesh& src = whole.raw();
      dino8::flow::bl::MB mb;
      for (int i = 0; i < src.VertexCount(); ++i) mb.V(src.m_V[i].x, src.m_V[i].y, src.m_V[i].z);
      mb.V(7, 7, 7);
      for (int i = 0; i < src.FaceCount(); ++i) mb.Tri(src.m_F[i].vi[0], src.m_F[i].vi[1], src.m_F[i].vi[2]);
      Rig iso("Mesh Curvature");
      iso.Feed(0, L({Value::MeshV(mb.Build())}));
      iso.Solve();
      const std::vector<double> gi = iso.Numbers(0), mi = iso.Numbers(1), ai = iso.Numbers(2);
      Chk(iso.node->error.empty() && iso.node->warning.empty() && gi.size() == 643 && gi[642] == 0.0 && mi[642] == 0.0 && ai[642] == 0.0 && Near(gi[100], 1.0, 0.05) && Near(mi[100], 1.0, 0.05), "a sphere with one extra vertex that belongs to no face: that vertex gives 0, 0, 0 and the node does not warn");
    }
    Rig closed("Mesh Curvature");
    closed.Feed(0, L({Value::MeshV(make(1, {0, 0, 0}, 3, false))}));
    closed.Solve();
    Chk(closed.node->warning.empty(), "the closed sphere gives no warning");
  }
  // a coarse mesh is NOT within 5 percent: level 0 (the icosahedron itself), so the tolerance is a real test
  {
    Rig r("Mesh Curvature");
    r.Feed(0, L({Value::MeshV(make(1, {0, 0, 0}, 0, false))}));
    r.Solve();
    double worst = 0;
    for (double x : r.Numbers(1)) worst = std::max(worst, std::fabs(x - 1.0));
    Chk(worst > 0.05, "control: the coarse icosahedron (12 vertices) is more than 5 percent off in mean curvature, so the check above can fail (worst " + std::to_string(100 * worst) + " percent)");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-PARAMS-0037 Number: a floating point number parameter.
// Clauses: (1) a typed number passes on bit for bit, before and after the .dflow save and load: 1/3, 2/3, 0.1, 1e-300, 5e-324 (the smallest denormal), 1.7976931348623157e308 (the largest double), -0.0, 123456789.123456789, 1 + 2^-52;
// (2) a whole number or a true/false value is widened: 7 -> 7, true -> 1, false -> 0, and the output is a number; (3) text is read as a decimal number: ' -2.5e3 ' -> -2500, '1e-3' -> 0.001, '.5' -> 0.5, '5.' -> 5, '+7' -> 7, '0.1' -> the double nearest 0.1, '123456789.123456789' likewise;
// (4) text that is not wholly a number is flagged with no output: '12abc', '', ' ', '0x10', 'inf', '-inf', 'nan', '1 2', '--5', 'e5', '.', '1e', '1,5', and so is a vector or a point (they are not numbers, not their length);
// (5) infinity and not-a-number (typed, or 1e999 from text) are flagged; (6) a list gives a list in order; (7) the default is 0.
D8_EXTRA_TEST(Sq15FlowNumberParameterKeepsDoublePrecision) {
  Chk(InPalette("Number", "Params", "Primitive"), "Number is in the palette under Params > Primitive");
  Chk(Palette("Number") && PortSignature(Palette("Number")->inputs) == "Number:Number:item" && PortSignature(Palette("Number")->outputs) == "Number:Number:item", "Number: the ports, in order, with their kinds");
  const double doubles[] = {1.0 / 3.0, 2.0 / 3.0, 0.1, 1e-300, 5e-324, 1.7976931348623157e308, -0.0, 123456789.123456789, 1.0 + std::ldexp(1.0, -52), -1.0 / 7.0, 1e22, 0.30000000000000004};
  for (double x : doubles) {
    Rig r("Number");
    if (!r.node) { Chk(false, "Number can be added to a graph"); return; }
    r.Set(0, N(x));
    BothWays(r, "Number " + Join({x}), [&](Rig& y, const std::string& what) {
      const Value v = y.Item(0);
      Chk(y.node->error.empty() && v.kind == Kind::Number && BitsEqual(v.num, x), what + ": the same double, bit for bit (got " + Join({v.num}) + ")");
    });
  }
  {
    Rig a("Number"); a.Set(0, I(7)); a.Solve();
    Chk(a.Item(0).kind == Kind::Number && a.Num(0) == 7, "a whole number 7 gives the number 7");
    Rig t("Number"); t.Set(0, B(true)); t.Solve();
    Chk(t.Item(0).kind == Kind::Number && t.Num(0) == 1, "true gives 1");
    Rig f("Number"); f.Set(0, B(false)); f.Solve();
    Chk(f.Item(0).kind == Kind::Number && f.Num(0) == 0 && f.node->error.empty(), "false gives 0");
    Rig d("Number"); d.Solve();
    Chk(d.Item(0).kind == Kind::Number && d.Num(0) == 0, "nothing typed: 0");
  }
  struct Tx { const char* text; double want; };
  const Tx texts[] = {{" -2.5e3 ", -2500}, {"1e-3", 0.001}, {".5", 0.5}, {"5.", 5}, {"+7", 7}, {"0.1", 0.1}, {"123456789.123456789", 123456789.123456789}, {"  42", 42}, {"3E2", 300}, {"-0", -0.0}, {"007", 7}};
  for (const Tx& t : texts) {
    Rig r("Number");
    r.Set(0, T(t.text));
    BothWays(r, std::string("Number text '") + t.text + "'", [&](Rig& y, const std::string& what) {
      const Value v = y.Item(0);
      Chk(y.node->error.empty() && v.kind == Kind::Number && BitsEqual(v.num, t.want), what + ": " + Join({t.want}) + " (got " + Join({v.num}) + ")");
    });
  }
  const char* bad[] = {"12abc", "", " ", "0x10", "inf", "-inf", "nan", "1 2", "--5", "e5", ".", "1e", "1,5", "abc", "1e999", "-1e999", "\xd9\xa3", "5 5", "1..2", "+-3"};
  for (const char* b : bad) {
    Rig r("Number");
    r.Set(0, T(b));
    r.Solve();
    Chk(Flagged15m(r), std::string("the text '") + b + "' is not a finite number: flagged, no output");
  }
  {
    Rig v("Number"); v.Set(0, V(3, 4, 0)); v.Solve();
    Chk(Flagged15m(v), "a vector is not a number (its length 5 is not taken): flagged");
    Rig p("Number"); p.Set(0, P(3, 4, 0)); p.Solve();
    Chk(Flagged15m(p), "a point is not a number: flagged");
    Rig i("Number"); i.Set(0, N(HUGE_VAL)); i.Solve();
    Chk(Flagged15m(i), "infinity is flagged");
    Rig m("Number"); m.Set(0, N(-HUGE_VAL)); m.Solve();
    Chk(Flagged15m(m), "minus infinity is flagged");
    Rig n("Number"); n.Set(0, N(std::nan(""))); n.Solve();
    Chk(Flagged15m(n), "not-a-number is flagged");
  }
  {
    Rig r("Number");
    r.FeedList(0, {N(1.0 / 3.0), I(2), T("2.5"), B(true)});
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    Chk(out.size() == 4 && BitsEqual(out[0].num, 1.0 / 3.0) && out[1].num == 2 && out[2].num == 2.5 && out[3].num == 1, "a list of 1/3, 2, '2.5', true gives 1/3, 2, 2.5, 1 in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0066 Populate 2D: random points in a rectangle of the XY plane, the same for the same seed.
// Clauses: (1) Count points with z = 0, point k = (x0 + fx (x1 - x0), y0 + fy (y1 - y0), 0) where fx and fy are the top 53 bits of draws 2k and 2k+1 of std::mt19937_64(Seed) divided by 2^53 (reference in the test, exact to 1e-12), for the seeds 1, 42, 5489 and a region 2..10 x -3..-1;
// (2) all points lie inside the region, in [x0, x1) and [y0, y1); (3) the same Seed gives the same points, other seeds other points; the first 10 points of a Count of 100 are the points of a Count of 10; (4) the spread is uniform: for 5000 points the mean x is within 0.16 of 6 and
// the mean y within 0.04 of -2 (five standard errors), the variance within 10 percent of width^2/12 on both axes, and each of the four quadrants of the region holds 1250 +- 5 sqrt(5000 3/16) = +-153 points; (5) a reversed range runs from the other end: x 10..2 gives x0 + f (2 - 10);
// (6) Count 0 gives no points and no error; (7) Count -1, 100001, 2.5 and a Seed of -1 or 2.5, and a non-finite bound, are flagged with no output; (8) the defaults are the 10 x 10 square, 100 points, seed 1, also taken by a Count or Seed that is not a number.
D8_EXTRA_TEST(Sq15FlowPopulate2DIsSeededUniformAndInsideTheRegion) {
  Chk(InPalette("Populate 2D", "Vector", "Grid"), "Populate 2D is in the palette under Vector > Grid");
  Chk(Palette("Populate 2D") && PortSignature(Palette("Populate 2D")->inputs) == "X Min:Number:item, X Max:Number:item, Y Min:Number:item, Y Max:Number:item, Count:Integer:item, Seed:Integer:item" && PortSignature(Palette("Populate 2D")->outputs) == "Points:Point:item", "Populate 2D: the ports, in order, with their kinds");
  auto points = [](double x0, double x1, double y0, double y1, double count, double seed) {
    auto r = std::make_unique<Rig>("Populate 2D");
    r->Set(0, N(x0)); r->Set(1, N(x1)); r->Set(2, N(y0)); r->Set(3, N(y1)); r->Set(4, N(count)); r->Set(5, N(seed));
    r->Solve();
    return r;
  };
  const double seeds[] = {1, 42, 5489};
  for (double sd : seeds) {
    auto r = points(2, 10, -3, -1, 200, sd);
    const std::vector<Value> out = r->Items(0);
    Chk(r->node->error.empty() && out.size() == 200, "seed " + std::to_string(static_cast<int>(sd)) + ": 200 points");
    std::mt19937_64 rng(static_cast<unsigned long long>(sd));
    int bad = 0;
    for (size_t k = 0; k < out.size(); ++k) {
      const double fx = static_cast<double>(rng() >> 11) / 9007199254740992.0, fy = static_cast<double>(rng() >> 11) / 9007199254740992.0;
      if (!PointIs(out[k], 2 + fx * 8, -3 + fy * 2, 0, 1e-12)) ++bad;
    }
    Chk(bad == 0, "seed " + std::to_string(static_cast<int>(sd)) + ": every point is where the reference stream puts it (" + std::to_string(bad) + " differ)");
  }
  {
    auto a = points(2, 10, -3, -1, 5000, 7);
    const std::vector<Value> out = a->Items(0);
    Chk(out.size() == 5000, "5000 points");
    double mx = 0, my = 0;
    bool inside = true;
    for (const Value& p : out) { mx += p.point.x; my += p.point.y; inside = inside && p.point.x >= 2 && p.point.x < 10 && p.point.y >= -3 && p.point.y < -1 && p.point.z == 0.0; }
    mx /= 5000; my /= 5000;
    double vx = 0, vy = 0;
    int quad[4] = {0, 0, 0, 0};
    for (const Value& p : out) { vx += (p.point.x - mx) * (p.point.x - mx); vy += (p.point.y - my) * (p.point.y - my); quad[(p.point.x >= 6 ? 1 : 0) + (p.point.y >= -2 ? 2 : 0)]++; }
    vx /= 5000; vy /= 5000;
    Chk(inside, "all 5000 points lie in [2,10) x [-3,-1) with z = 0");
    Chk(std::fabs(mx - 6) < 0.16 && std::fabs(my + 2) < 0.04, "the mean is the centre (6,-2) within five standard errors (got " + std::to_string(mx) + ", " + std::to_string(my) + ")");
    Chk(std::fabs(vx - 64.0 / 12) < 0.1 * 64.0 / 12 && std::fabs(vy - 4.0 / 12) < 0.1 * 4.0 / 12, "the variances are width^2/12 within 10 percent (got " + std::to_string(vx) + ", " + std::to_string(vy) + ")");
    bool quads = true;
    for (int q : quad) quads = quads && std::abs(q - 1250) <= 153;
    Chk(quads, "each quadrant holds 1250 +- 153 points (got " + std::to_string(quad[0]) + ", " + std::to_string(quad[1]) + ", " + std::to_string(quad[2]) + ", " + std::to_string(quad[3]) + ")");
  }
  {
    auto a = points(0, 10, 0, 10, 50, 3), b = points(0, 10, 0, 10, 50, 3), c = points(0, 10, 0, 10, 50, 4);
    const std::vector<Value> pa = a->Items(0), pb = b->Items(0), pc = c->Items(0);
    bool same = pa.size() == 50 && pb.size() == 50;
    int diff_count = 0;
    for (size_t i = 0; i < 50 && same && pc.size() == 50; ++i) { same = same && PointIs(pa[i], pb[i].point.x, pb[i].point.y, 0, 0.0); if (pa[i].point.x != pc[i].point.x || pa[i].point.y != pc[i].point.y) ++diff_count; }
    Chk(same, "the same seed gives the same points");
    Chk(diff_count >= 49, "another seed gives other points (" + std::to_string(diff_count) + " of 50 differ)");
    auto big = points(0, 10, 0, 10, 100, 3), small = points(0, 10, 0, 10, 10, 3);
    const std::vector<Value> pbig = big->Items(0), psmall = small->Items(0);
    bool prefix = pbig.size() == 100 && psmall.size() == 10;
    for (size_t i = 0; prefix && i < 10; ++i) prefix = PointIs(pbig[i], psmall[i].point.x, psmall[i].point.y, 0, 0.0);
    Chk(prefix, "the first 10 points of 100 are the 10 points of Count 10");
    auto z = points(0, 10, 0, 10, 20, 0);
    Chk(z->node->error.empty() && z->Items(0).size() == 20, "seed 0 is allowed");
  }
  {
    // a reversed range
    auto r = points(10, 2, 5, 1, 100, 11);
    const std::vector<Value> out = r->Items(0);
    std::mt19937_64 rng(11);
    int bad = 0;
    for (size_t k = 0; k < out.size(); ++k) {
      const double fx = static_cast<double>(rng() >> 11) / 9007199254740992.0, fy = static_cast<double>(rng() >> 11) / 9007199254740992.0;
      if (!PointIs(out[k], 10 + fx * (2 - 10), 5 + fy * (1 - 5), 0, 1e-12)) ++bad;
    }
    Chk(out.size() == 100 && bad == 0, "a reversed range 10..2 x 5..1 runs from the other end (" + std::to_string(bad) + " differ)");
  }
  {
    auto r = points(0, 10, 0, 10, 0, 1);
    Chk(r->node->error.empty() && r->Items(0).empty(), "Count 0: no points and no error");
    const double bad_counts[] = {-1, 100001, 2.5};
    for (double c : bad_counts) { auto b = points(0, 10, 0, 10, c, 1); Chk(Flagged15m(*b), "Count " + std::to_string(c) + " is flagged, no points"); }
    auto ok = points(0, 10, 0, 10, 100000, 1);
    Chk(ok->node->error.empty() && ok->Items(0).size() == 100000, "Count 100000 is the largest allowed");
    const double bad_seeds[] = {-1, 2.5};
    for (double s : bad_seeds) { auto b = points(0, 10, 0, 10, 5, s); Chk(Flagged15m(*b), "Seed " + std::to_string(s) + " is flagged, no points"); }
    auto nf = points(std::nan(""), 10, 0, 10, 5, 1);
    Chk(Flagged15m(*nf), "a NaN bound is flagged");
    auto inf = points(0, HUGE_VAL, 0, 10, 5, 1);
    Chk(Flagged15m(*inf), "an infinite bound is flagged");
    auto yinf = points(0, 10, -HUGE_VAL, 10, 5, 1);
    Chk(Flagged15m(*yinf), "an infinite lower y bound is flagged");
  }
  {
    // a Count or Seed that is not a number takes its default (100 points, seed 1)
    Rig t("Populate 2D");
    t.Set(4, T("x")); t.Set(5, T("y"));
    t.Solve();
    Rig d("Populate 2D");
    d.Solve();
    const std::vector<Value> pt = t.Items(0), pd = d.Items(0);
    bool same = pt.size() == 100 && pd.size() == 100 && t.node->error.empty();
    for (size_t i = 0; same && i < 100; ++i) same = PointIs(pt[i], pd[i].point.x, pd[i].point.y, 0, 0.0);
    Chk(same, "a Count and a Seed that are not numbers take their defaults: the same 100 points as nothing typed");
  }
  {
    Rig r("Populate 2D");
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    Chk(out.size() == 100 && r.Out(0).ItemCount() == 100, "nothing typed: 100 points");
    std::mt19937_64 rng(1);
    const double fx = static_cast<double>(rng() >> 11) / 9007199254740992.0, fy = static_cast<double>(rng() >> 11) / 9007199254740992.0;
    Chk(!out.empty() && PointIs(out[0], 10 * fx, 10 * fy, 0, 1e-12), "nothing typed: the 10 x 10 square and seed 1");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
