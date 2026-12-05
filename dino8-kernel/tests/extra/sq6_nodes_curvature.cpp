// Squad "nodes", third batch: Offset Curve Loose and Mesh Curvature. One test per Register row. Each test builds a real Flow graph around the
// component, solves it headlessly, saves it to .dflow text, reloads it, solves again and compares BOTH results with values worked out by hand
// in the comment above the test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

constexpr double kPiDigits = 3.14159265358979323846;

struct V3 { double x, y, z; };

dino8::kernel::NurbsCurve CurveOf(const ON_NurbsCurve& nc) {
  dino8::kernel::NurbsCurve c;
  c.raw() = nc;
  return c;
}

// The control points of a curve value, in order; empty when the value is not a curve.
std::vector<V3> ControlPoints(const Value& v) {
  std::vector<V3> out;
  if (v.kind != Kind::Curve || !v.curve) return out;
  const ON_NurbsCurve& nc = v.curve->raw();
  for (int i = 0; i < nc.CVCount(); ++i) { ON_3dPoint p; nc.GetCV(i, p); out.push_back({p.x, p.y, p.z}); }
  return out;
}

bool SameCvs(const std::vector<V3>& got, const std::vector<V3>& want, double tol) {
  if (got.size() != want.size()) return false;
  for (size_t i = 0; i < got.size(); ++i)
    if (!(Near(got[i].x, want[i].x, tol) && Near(got[i].y, want[i].y, tol) && Near(got[i].z, want[i].z, tol))) return false;
  return true;
}

ON_NurbsCurve Polyline(const std::vector<V3>& pts) {
  ON_Polyline pl;
  for (const V3& p : pts) pl.Append(ON_3dPoint(p.x, p.y, p.z));
  ON_NurbsCurve nc;
  ON_PolylineCurve(pl).GetNurbForm(nc);
  return nc;
}

// A mesh in double-free form for the curvature tests: vertices and polygon rings (3 or 4 corners as ordinary faces, more as an n-gon).
dino8::kernel::Mesh MeshOfRings(const std::vector<V3>& v, const std::vector<std::vector<int>>& rings) {
  bl::MB mb;
  for (const V3& p : v) mb.V(p.x, p.y, p.z);
  for (const auto& r : rings) {
    if (r.size() == 3) mb.Tri(r[0], r[1], r[2]);
    else if (r.size() == 4) mb.Quad(r[0], r[1], r[2], r[3]);
    else mb.Ngon(r);
  }
  return mb.Build();
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0076 Offset Curve Loose (Curve > Util): Offset by moving control points.
// Oracle: every control point of the control polygon moves so that the polygon's edges shift sideways by Distance (left of the direction of travel,
// seen from the plane's +z), with a mitre at the corners. Worked by hand:
//  line (0,0,0)-(4,0,0), distance 1 -> (0,1,0) (4,1,0); distance -1 -> (0,-1,0) (4,-1,0); with a plane turned over (normal -z) distance 1 goes to y = -1.
//  polyline (0,0,0) (4,0,0) (4,3,0), distance 1: the first edge moves to y = 1, the second (heading +y, left is -x) to x = 3 -> (0,1,0) (3,1,0) (3,3,0).
//  closed counter-clockwise rectangle (0,0) (4,0) (4,3) (0,3) (0,0): distance 1 -> (1,1) (3,1) (3,2) (1,2) (1,1) (inward); distance -1 -> (-1,-1) (5,-1) (5,4) (-1,4) (-1,-1).
//  cubic control polygon (0,0,0) (1,2,0) (3,2,0) (4,0,0), distance 0.5: each end point moves 0.5 along its edge's left normal ((-2,1)/sqrt 5 and (2,1)/sqrt 5), and each
//   inner point ends up 0.5 to the left of BOTH of its original edge lines (signed distance, computed by a second formula in the test).
//  Distance 0 leaves the control points where they were; the degree, knots and number of control points never change.
// A polygon that doubles back (0,0,0) (4,0,0) (1,0,0), a rational curve (a circle) and an edge along the plane normal are flagged: no curve.
D8_EXTRA_TEST(Sq6NodesOffsetCurveLooseMovesControlPoints) {
  Chk(InPalette("Offset Curve Loose", "Curve", "Util"), "Offset Curve Loose is in the palette under Curve > Util");
  auto offset = [&](const ON_NurbsCurve& nc, double d, const std::vector<V3>& want, const std::string& what, const Plane* plane = nullptr) {
    Rig r("Offset Curve Loose");
    r.Feed(0, L({Value::Curve(CurveOf(nc))}));
    r.Set(1, N(d));
    if (plane) r.Set(2, Value::PlaneV(*plane));
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const Value c = x.Item(0);
      Chk(c.kind == Kind::Curve && SameCvs(ControlPoints(c), want, 1e-12), w + ": control points as worked by hand");
      if (c.kind == Kind::Curve && c.curve) {
        Chk(c.curve->raw().Degree() == nc.Degree() && c.curve->raw().CVCount() == nc.CVCount() && c.curve->raw().KnotCount() == nc.KnotCount(), w + ": degree, knots and control point count are unchanged");
      }
    });
  };
  const ON_NurbsCurve line = Polyline({{0, 0, 0}, {4, 0, 0}});
  offset(line, 1, {{0, 1, 0}, {4, 1, 0}}, "Offset Curve Loose line +1");
  offset(line, -1, {{0, -1, 0}, {4, -1, 0}}, "Offset Curve Loose line -1");
  {
    Plane flipped;
    flipped.x = Vector3d(1, 0, 0);
    flipped.y = Vector3d(0, -1, 0);  // normal (0,0,-1)
    offset(line, 1, {{0, -1, 0}, {4, -1, 0}}, "Offset Curve Loose turned-over plane", &flipped);
  }
  offset(Polyline({{0, 0, 0}, {4, 0, 0}, {4, 3, 0}}), 1, {{0, 1, 0}, {3, 1, 0}, {3, 3, 0}}, "Offset Curve Loose L polyline");
  {
    // H7 hardening. A plane whose normal is NOT along the world Z: the XZ plane with X (1,0,0), Y (0,0,1) has the normal X x Y = (0,-1,0); seen from the tip of
    // that normal, the left of the direction +X is n x e = (0,-1,0) x (1,0,0) = (0,0,1): the line (0,0,0)-(4,0,0) with Distance 1 goes to z = 1, with -1 to z = -1.
    // The YZ plane X (0,1,0), Y (0,0,1) has the normal (1,0,0); a line (0,0,0)-(0,4,0) heads +Y, its left is n x e = (1,0,0) x (0,1,0) = (0,0,1): Distance 2 -> z = 2.
    Plane xz;
    xz.x = Vector3d(1, 0, 0);
    xz.y = Vector3d(0, 0, 1);
    offset(line, 1, {{0, 0, 1}, {4, 0, 1}}, "Offset Curve Loose line in the XZ plane, +1", &xz);
    offset(line, -1, {{0, 0, -1}, {4, 0, -1}}, "Offset Curve Loose line in the XZ plane, -1", &xz);
    Plane yz;
    yz.x = Vector3d(0, 1, 0);
    yz.y = Vector3d(0, 0, 1);
    offset(Polyline({{0, 0, 0}, {0, 4, 0}}), 2, {{0, 0, 2}, {0, 4, 2}}, "Offset Curve Loose line in the YZ plane", &yz);
    // A repeated control point: (0,0,0) (2,0,0) (2,0,0) (4,0,0) is a line with a doubled middle point; every point moves by (0,1,0) (the doubled point takes the
    // nearest edge on each side).
    offset(Polyline({{0, 0, 0}, {2, 0, 0}, {2, 0, 0}, {4, 0, 0}}), 1, {{0, 1, 0}, {2, 1, 0}, {2, 1, 0}, {4, 1, 0}}, "Offset Curve Loose with a repeated control point");
    // A repeated control point at a corner: (0,0,0) (4,0,0) (4,0,0) (4,3,0), distance 1: both copies of the corner point take the mitre of the two real edges: (3,1,0).
    offset(Polyline({{0, 0, 0}, {4, 0, 0}, {4, 0, 0}, {4, 3, 0}}), 1, {{0, 1, 0}, {3, 1, 0}, {3, 1, 0}, {3, 3, 0}}, "Offset Curve Loose with a repeated corner point");
    // A clockwise closed polygon (0,0) (0,3) (4,3) (4,0) (0,0): its left is OUTSIDE, so Distance 1 gives the larger rectangle (-1,-1) (-1,4) (5,4) (5,-1) (-1,-1).
    offset(Polyline({{0, 0, 0}, {0, 3, 0}, {4, 3, 0}, {4, 0, 0}, {0, 0, 0}}), 1, {{-1, -1, 0}, {-1, 4, 0}, {5, 4, 0}, {5, -1, 0}, {-1, -1, 0}}, "Offset Curve Loose clockwise rectangle");
    // An edge that is not in the plane: the edge (0,0,0)-(3,0,4) with the YZ plane (normal (1,0,0)): n x e = (1,0,0) x (3,0,4)/5 = (0,-4/5,0), whose unit
    // vector is (0,-1,0): Distance 5 moves both points by (0,-5,0).
    offset(Polyline({{0, 0, 0}, {3, 0, 4}}), 5, {{0, -5, 0}, {3, -5, 4}}, "Offset Curve Loose skew edge", &yz);
  }
  const ON_NurbsCurve rect = Polyline({{0, 0, 0}, {4, 0, 0}, {4, 3, 0}, {0, 3, 0}, {0, 0, 0}});
  offset(rect, 1, {{1, 1, 0}, {3, 1, 0}, {3, 2, 0}, {1, 2, 0}, {1, 1, 0}}, "Offset Curve Loose closed rectangle inward");
  offset(rect, -1, {{-1, -1, 0}, {5, -1, 0}, {5, 4, 0}, {-1, 4, 0}, {-1, -1, 0}}, "Offset Curve Loose closed rectangle outward");
  offset(rect, 0, {{0, 0, 0}, {4, 0, 0}, {4, 3, 0}, {0, 3, 0}, {0, 0, 0}}, "Offset Curve Loose distance 0");
  {
    ON_NurbsCurve cubic(3, false, 4, 4);
    cubic.MakeClampedUniformKnotVector();
    const V3 cv[4] = {{0, 0, 0}, {1, 2, 0}, {3, 2, 0}, {4, 0, 0}};
    for (int i = 0; i < 4; ++i) cubic.SetCV(i, ON_3dPoint(cv[i].x, cv[i].y, cv[i].z));
    const double d = 0.5, s5 = std::sqrt(5.0);
    Rig r("Offset Curve Loose");
    r.Feed(0, L({Value::Curve(CurveOf(cubic))}));
    r.Set(1, N(d));
    BothWays(r, "Offset Curve Loose cubic", [&](Rig& x, const std::string& w) {
      const std::vector<V3> got = ControlPoints(x.Item(0));
      Chk(got.size() == 4, w + ": four control points");
      if (got.size() != 4) return;
      Chk(Near(got[0].x, 0 + d * -2 / s5, 1e-12) && Near(got[0].y, 0 + d * 1 / s5, 1e-12), w + ": first point moves 0.5 along (-2,1)/sqrt 5");
      Chk(Near(got[3].x, 4 + d * 2 / s5, 1e-12) && Near(got[3].y, 0 + d * 1 / s5, 1e-12), w + ": last point moves 0.5 along (2,1)/sqrt 5");
      // signed distance of a point from the line through A and B, positive on the left of A -> B (seen from +z): second formula, not the node's
      auto side = [](const V3& a, const V3& b, const V3& p) {
        const double ux = b.x - a.x, uy = b.y - a.y, len = std::sqrt(ux * ux + uy * uy);
        return ((p.x - a.x) * -uy + (p.y - a.y) * ux) / len;
      };
      bool ok = true;
      for (int i = 1; i <= 2; ++i) {
        ok = ok && Near(side(cv[i - 1], cv[i], got[static_cast<size_t>(i)]), d, 1e-12) && Near(side(cv[i], cv[i + 1], got[static_cast<size_t>(i)]), d, 1e-12);
      }
      Chk(ok, w + ": each inner point is 0.5 to the left of both of its original edge lines");
    });
  }
  const struct { ON_NurbsCurve nc; const char* why; } bad[] = {
      {Polyline({{0, 0, 0}, {4, 0, 0}, {1, 0, 0}}), "a polygon that doubles back"},
      {Polyline({{0, 0, 0}, {0, 0, 5}}), "an edge along the plane normal"}};
  for (const auto& b : bad) {
    Rig r("Offset Curve Loose");
    r.Feed(0, L({Value::Curve(CurveOf(b.nc))}));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, std::string("Offset Curve Loose flags ") + b.why + " and gives no curve");
  }
  {
    ON_NurbsCurve circle;
    ON_Circle(ON_Plane::World_xy, 2.0).GetNurbForm(circle);
    Rig r("Offset Curve Loose");
    r.Feed(0, L({Value::Curve(CurveOf(circle))}));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "a rational curve (a circle) is flagged and gives no curve");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MESH-0010 Mesh Curvature (Mesh > Analysis): Mesh curvature measures (mean, Gaussian).
// Oracle: discrete differential geometry on polyhedra, worked by hand. Gaussian K = angle defect / vertex area (defect = 2 pi - sum of face angles at the
// vertex), Mean H = (1/4 * sum over the vertex's edges of length * signed dihedral angle) / vertex area (convex positive), vertex area = a 1/k share of each k-corner face.
//  Unit cube (six outward quads): every vertex has the defect 2 pi - 3 (pi/2) = pi/2, area 3 faces * 1/4 = 3/4, three edges of length 1 and dihedral pi/2:
//   K = (pi/2)/(3/4) = 2 pi/3, H = (1/4 * 3 * 1 * pi/2)/(3/4) = pi/2.  Gauss-Bonnet: sum K*A = 4 pi.  Total integrated mean curvature sum H*A = 1/2 * 12 * 1 * pi/2 = 3 pi.
//  Regular tetrahedron with edge a = 2 sqrt 2 (corners (1,1,1) (1,-1,-1) (-1,1,-1) (-1,-1,1)): defect pi, vertex area sqrt 3/4 a^2 = 2 sqrt 3, K = 4 pi/(sqrt 3 a^2),
//   dihedral (exterior) angle theta = arccos(-1/3), H = sqrt 3 theta/a; sum K*A = 4 pi.
//  L-shaped prism: polygon (0,0) (4,0) (4,1) (1,1) (1,3) (0,3) extruded by 2 with n-gon caps. The vertices on the inner (concave) edge have face angles
//   3 pi/2 (cap) + pi/2 + pi/2 (walls): defect -pi/2, area 1 (cap, 6 area / 6 corners) + 1.5 + 1 = 3.5 -> K = -pi/7; its edges: the concave vertical one (length 2, theta -pi/2),
//   rims of length 3 and 2 (theta pi/2): H = (1/4)(2(-pi/2) + 3 (pi/2) + 2 (pi/2))/3.5 = 3 pi/28. Sum K*A = 4 pi and sum H*A = 1/2 (2 * 14 * pi/2 + 2 (5 - 1) pi/2) = 9 pi.
//  A flat 3 x 3 grid of unit squares: the four inner vertices have K = 0, H = 0 and area 1; boundary vertices are not measured (0, with a warning).
// An edge shared by three faces and two faces wound against each other are flagged: no output. Something that is not a mesh is flagged.
D8_EXTRA_TEST(Sq6NodesMeshCurvatureAngleDefect) {
  Chk(InPalette("Mesh Curvature", "Mesh", "Analysis"), "Mesh Curvature is in the palette under Mesh > Analysis");
  auto run = [&](const dino8::kernel::Mesh& m, Rig& r) { r.Feed(0, L({Value::MeshV(m)})); };
  {
    std::vector<V3> v;
    for (int k = 0; k < 8; ++k) v.push_back({static_cast<double>(k & 1), static_cast<double>((k >> 1) & 1), static_cast<double>((k >> 2) & 1)});
    const std::vector<std::vector<int>> f = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    Rig r("Mesh Curvature");
    run(MeshOfRings(v, f), r);
    BothWays(r, "Mesh Curvature cube", [&](Rig& x, const std::string& w) {
      const std::vector<double> k = x.Numbers(0), h = x.Numbers(1), a = x.Numbers(2);
      bool ok = k.size() == 8 && h.size() == 8 && a.size() == 8;
      double kb = 0, hb = 0;
      for (size_t i = 0; ok && i < 8; ++i) {
        ok = Near(k[i], 2 * kPiDigits / 3, 1e-9) && Near(h[i], kPiDigits / 2, 1e-9) && Near(a[i], 0.75, 1e-9);
        kb += k[i] * a[i]; hb += h[i] * a[i];
      }
      Chk(ok, w + ": every vertex has K = 2 pi/3, H = pi/2 and area 3/4");
      Chk(Near(kb, 4 * kPiDigits, 1e-9) && Near(hb, 3 * kPiDigits, 1e-9), w + ": sum K*A = 4 pi (Gauss-Bonnet) and sum H*A = 3 pi");
    });
  }
  {
    std::vector<V3> v = {{1, 1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, -1, 1}};
    std::vector<std::vector<int>> f = {{0, 1, 2}, {0, 3, 1}, {0, 2, 3}, {1, 3, 2}};
    for (auto& tri : f) {  // wind every face outward: the tetrahedron is centred on the origin, so the normal must point away from the centroid
      const V3 a = v[static_cast<size_t>(tri[0])], b = v[static_cast<size_t>(tri[1])], c = v[static_cast<size_t>(tri[2])];
      const double nx = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y), ny = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z), nz = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
      if (nx * (a.x + b.x + c.x) + ny * (a.y + b.y + c.y) + nz * (a.z + b.z + c.z) < 0) std::swap(tri[1], tri[2]);
    }
    const double a = 2 * std::sqrt(2.0), theta = std::acos(-1.0 / 3.0), area = std::sqrt(3.0) / 4 * a * a;
    Rig r("Mesh Curvature");
    run(MeshOfRings(v, f), r);
    BothWays(r, "Mesh Curvature tetrahedron", [&](Rig& x, const std::string& w) {
      const std::vector<double> k = x.Numbers(0), h = x.Numbers(1), ar = x.Numbers(2);
      bool ok = k.size() == 4 && h.size() == 4 && ar.size() == 4;
      double kb = 0;
      for (size_t i = 0; ok && i < 4; ++i) {
        ok = Near(k[i], 4 * kPiDigits / (std::sqrt(3.0) * a * a), 1e-9) && Near(h[i], std::sqrt(3.0) * theta / a, 1e-9) && Near(ar[i], area, 1e-9);
        kb += k[i] * ar[i];
      }
      Chk(ok, w + ": K = 4 pi/(sqrt 3 a^2), H = sqrt 3 theta/a and area sqrt 3/4 a^2 at every vertex");
      Chk(Near(kb, 4 * kPiDigits, 1e-9), w + ": sum K*A = 4 pi");
    });
  }
  {
    const std::vector<std::pair<double, double>> poly = {{0, 0}, {4, 0}, {4, 1}, {1, 1}, {1, 3}, {0, 3}};
    std::vector<V3> v;
    for (const auto& p : poly) v.push_back({p.first, p.second, 0});
    for (const auto& p : poly) v.push_back({p.first, p.second, 2});
    std::vector<std::vector<int>> f;
    for (int i = 0; i < 6; ++i) f.push_back({i, (i + 1) % 6, 6 + (i + 1) % 6, 6 + i});  // walls, outward for a counter-clockwise polygon
    f.push_back({6, 7, 8, 9, 10, 11});                                                    // top cap, counter-clockwise from +z
    f.push_back({5, 4, 3, 2, 1, 0});                                                      // bottom cap, counter-clockwise from -z
    Rig r("Mesh Curvature");
    run(MeshOfRings(v, f), r);
    BothWays(r, "Mesh Curvature L prism", [&](Rig& x, const std::string& w) {
      const std::vector<double> k = x.Numbers(0), h = x.Numbers(1), a = x.Numbers(2);
      Chk(k.size() == 12 && h.size() == 12 && a.size() == 12, w + ": one value per vertex");
      if (k.size() != 12 || h.size() != 12 || a.size() != 12) return;
      double kb = 0, hb = 0;
      for (size_t i = 0; i < 12; ++i) { kb += k[i] * a[i]; hb += h[i] * a[i]; }
      Chk(Near(kb, 4 * kPiDigits, 1e-9), w + ": sum K*A = 4 pi");
      Chk(Near(hb, 9 * kPiDigits, 1e-9), w + ": sum H*A = 9 pi (concave edge counted negative)");
      Chk(Near(k[3], -kPiDigits / 7, 1e-9) && Near(h[3], 3 * kPiDigits / 28, 1e-9) && Near(a[3], 3.5, 1e-9), w + ": the vertex on the inner edge has K = -pi/7, H = 3 pi/28, area 3.5");
      Chk(Near(k[0], (kPiDigits / 2) / a[0], 1e-9), w + ": an ordinary convex corner has defect pi/2 (K = (pi/2) / area)");
    });
  }
  {
    std::vector<V3> v;
    for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) v.push_back({static_cast<double>(i), static_cast<double>(j), 0});
    std::vector<std::vector<int>> f;
    for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) f.push_back({j * 4 + i, j * 4 + i + 1, (j + 1) * 4 + i + 1, (j + 1) * 4 + i});
    Rig r("Mesh Curvature");
    run(MeshOfRings(v, f), r);
    r.Solve();
    const std::vector<double> k = r.Numbers(0), h = r.Numbers(1), a = r.Numbers(2);
    bool ok = k.size() == 16;
    for (int idx : {5, 6, 9, 10}) ok = ok && Near(k[static_cast<size_t>(idx)], 0, 1e-12) && Near(h[static_cast<size_t>(idx)], 0, 1e-12) && Near(a[static_cast<size_t>(idx)], 1.0, 1e-12);
    Chk(ok, "a flat grid: the four inner vertices have K = 0, H = 0 and area 1");
    Chk(k.size() == 16 && k[0] == 0 && h[0] == 0 && !r.node->warning.empty(), "boundary vertices give 0 and the node warns that they are not measured");
  }
  {
    Rig r("Mesh Curvature");
    run(MeshOfRings({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, -1}}, {{0, 1, 2}, {0, 1, 3}, {0, 1, 4}}), r);
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "three faces on one edge are flagged and give no output");
    Chk(r.node->error.find("shared by 3 faces") != std::string::npos, "the message says the edge is shared by 3 faces: " + r.node->error);
    Rig w("Mesh Curvature");
    run(MeshOfRings({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}}, {{0, 1, 2}, {0, 1, 3}}), w);
    w.Solve();
    Chk(!w.node->error.empty() && w.Out(0).ItemCount() == 0, "two faces wound against each other are flagged and give no output");
    Chk(w.node->error.find("wound against each other") != std::string::npos, "the message says the faces are wound against each other: " + w.node->error);
    Rig bad("Mesh Curvature");
    bad.Set(0, N(1));
    bad.Solve();
    Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "something that is not a mesh is flagged");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
