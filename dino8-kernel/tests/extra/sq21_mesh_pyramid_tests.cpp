// SQ21 mesh squad: pyramid and frustum solids with 3 to 32 sides (D8-AUTOCAD-SOLID3D-0006), MakePyramidMesh in mesh_sq21.h.
//
// Oracle (derived here from plane geometry, before the code was run): a regular n-gon with corner radius R has area A = (n/2) R^2 sin(2 pi / n),
// side s = 2 R sin(pi / n) and apothem a = R cos(pi / n). A polygon "inscribed" in a circle of radius r has R = r; one "circumscribed" about it (its
// sides touch the circle) has R = r / cos(pi / n), so A = n r^2 tan(pi / n). A pyramid of height h over such a base has volume A h / 3; a frustum with
// top area A2 has volume h/3 (A1 + A2 + sqrt(A1 A2)). Every side face of a pyramid is a triangle of base s and height sqrt(h^2 + a^2), so the lateral
// area is n s sqrt(h^2 + a^2) / 2; for a frustum it is n (s1 + s2) / 2 sqrt(h^2 + (a1 - a2)^2) (n trapezoids). The surface of a closed polyhedron
// has Euler characteristic 2. A square of side 6 under a height 9 has volume 6 x 6 x 9 / 3 = 108 (the circumscribed square of radius 3, and the
// square whose edge length is 6, are the same square).
#include <cmath>
#include <stdexcept>
#include <string>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
const double kPi21 = 3.14159265358979323846;

double CornerR(double r, bool circ, int n) { return circ ? r / std::cos(kPi21 / n) : r; }
double Area(double R, int n) { return 0.5 * n * R * R * std::sin(2 * kPi21 / n); }
double Side(double R, int n) { return 2 * R * std::sin(kPi21 / n); }
double Apothem(double R, int n) { return R * std::cos(kPi21 / n); }

PyramidOptions Opt(int n, double r, bool circ, double top = 0.0) {
  PyramidOptions o;
  o.sides = n;
  o.base_size = r;
  o.fit = circ ? PolygonFit::Circumscribed : PolygonFit::Inscribed;
  o.top_radius = top;
  return o;
}

bool Refused(const Point3d& c, const Point3d& e, const PyramidOptions& o) {
  try {
    (void)MakePyramidMesh(c, e, o);
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

}  // namespace

D8_EXTRA_TEST(Sq21MeshPyramidVolumeAndAreaFollowTheRegularPolygonFormulas) {
  using namespace sq10;
  // the worked example of the row: a square of side 6, height 9
  const Mesh sq = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 9), Opt(4, 3.0, true));
  d8test::Check(Near(SignedVolume(sq), 108.0, 1e-4), W("circumscribed square of radius 3 under height 9: volume 108 (got %.5f)", SignedVolume(sq)));
  const Mesh insq = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 9), Opt(4, 3.0, false));
  d8test::Check(Near(SignedVolume(insq), 54.0, 1e-4), W("inscribed square of radius 3 (side 3 sqrt 2, area 18): volume 54 (got %.5f)", SignedVolume(insq)));
  for (const int n : {3, 4, 5, 6, 8, 12, 32}) {
    for (const bool circ : {false, true}) {
      const double r = 2.0, h = 7.0;
      const double R = CornerR(r, circ, n);
      const double vol = Area(R, n) * h / 3.0;
      const double lateral = 0.5 * n * Side(R, n) * std::sqrt(h * h + Apothem(R, n) * Apothem(R, n));
      const Mesh m = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, h), Opt(n, r, circ));
      const std::string tag = "sides " + std::to_string(n) + (circ ? " circumscribed" : " inscribed");
      d8test::Check(Near(SignedVolume(m), vol, 1e-5 * vol), (tag + ": volume A h / 3").c_str());
      d8test::Check(Near(TotalArea(m), Area(R, n) + lateral, 1e-5 * (Area(R, n) + lateral)), (tag + ": surface area A + lateral").c_str());
      const Counts c = CountsOf(m);
      d8test::Check(ClosedAndConsistent(m) && c.Euler() == 2 && c.v == n + 2 && c.f == 2 * n, (tag + ": closed, Euler characteristic 2, n + 2 vertices, 2 n faces").c_str());
    }
  }
  // circumscribed and inscribed differ (negative control): same n, r
  d8test::Check(std::abs(SignedVolume(sq) - SignedVolume(insq)) > 50.0, "the fit option changes the solid");
}

D8_EXTRA_TEST(Sq21MeshPyramidFrustumFollowsTheTruncatedVolumeFormula) {
  using namespace sq10;
  for (const int n : {3, 6, 7, 32}) {
    for (const bool circ : {false, true}) {
      const double r1 = 3.0, r2 = 1.5, h = 4.0;
      const double R1 = CornerR(r1, circ, n), R2 = CornerR(r2, circ, n);
      const double A1 = Area(R1, n), A2 = Area(R2, n);
      const double vol = h / 3.0 * (A1 + A2 + std::sqrt(A1 * A2));
      const double da = Apothem(R1, n) - Apothem(R2, n);
      const double lateral = 0.5 * n * (Side(R1, n) + Side(R2, n)) * std::sqrt(h * h + da * da);
      const Mesh m = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, h), Opt(n, r1, circ, r2));
      const std::string tag = "frustum sides " + std::to_string(n) + (circ ? " circumscribed" : " inscribed");
      d8test::Check(Near(SignedVolume(m), vol, 1e-5 * vol), (tag + ": volume h/3 (A1 + A2 + sqrt(A1 A2))").c_str());
      d8test::Check(Near(TotalArea(m), A1 + A2 + lateral, 1e-5 * (A1 + A2 + lateral)), (tag + ": surface area A1 + A2 + lateral").c_str());
      const Counts c = CountsOf(m);
      d8test::Check(ClosedAndConsistent(m) && c.Euler() == 2 && c.v == 2 * n + 2 && c.f == 3 * n, (tag + ": closed, Euler characteristic 2, 2 n + 2 vertices, 3 n faces").c_str());
    }
  }
  // a top radius of zero is the pointed pyramid, a positive one gives a flat top instead of the apex (negative control)
  const Mesh point = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 4), Opt(6, 3.0, false));
  const Mesh flat = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 4), Opt(6, 3.0, false, 0.5));
  d8test::Check(SignedVolume(flat) > SignedVolume(point) && CountsOf(point).v == 8 && CountsOf(flat).v == 14, "a positive top radius replaces the apex by a flat top: more volume than the pointed pyramid, 14 versus 8 vertices");
}

D8_EXTRA_TEST(Sq21MeshPyramidAxisEndpointSetsTheHeightAndLean) {
  using namespace sq10;
  // axis from (1, 2, 3) to (3, 6, 7): direction (2, 4, 4) / 6, height 6
  const Point3d c(1, 2, 3), e(3, 6, 7);
  const int n = 5;
  const double r = 2.0, h = 6.0;
  const double R = r;
  const Mesh m = MakePyramidMesh(c, e, Opt(n, r, false));
  d8test::Check(Near(SignedVolume(m), Area(R, n) * h / 3.0, 1e-4), "leaning pyramid: volume A h / 3 with h = |axis end - base centre| = 6");
  const Vector3d ax = Vector3d(2, 4, 4) / 6.0;
  bool apex = false;
  int ring = 0;
  bool ring_ok = true;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    const Point3d p = Vtx(m, i);
    if (Near(p.x, 3.0, 1e-5) && Near(p.y, 6.0, 1e-5) && Near(p.z, 7.0, 1e-5)) apex = true;
    const Vector3d d = p - c;
    if (Near(d * ax, 0.0, 1e-5) && d.Length() > 1e-3) {
      ++ring;
      ring_ok = ring_ok && Near(d.Length(), R, 1e-5);
    }
  }
  d8test::Check(apex, "the apex is exactly the axis end point");
  // first base corner: along (world z) x axis = (-4, 2, 0) / 6 normalised = (-2, 1, 0) / sqrt 5, then counter-clockwise seen from the axis end
  const Vector3d u0 = Vector3d(-2, 1, 0) / std::sqrt(5.0);
  const Vector3d v0 = ON_CrossProduct(ax, u0);
  bool corners = true;
  for (int k = 0; k < n; ++k) {
    const double a = 2 * kPi21 * k / n;
    const Point3d want = c + u0 * (R * std::cos(a)) + v0 * (R * std::sin(a));
    corners = corners && (Vtx(m, k) - want).Length() < 1e-5;
  }
  d8test::Check(corners, "base corner k sits at angle 2 pi k / n from the direction (world z x axis), counter-clockwise about the axis");
  d8test::Check(ring == n && ring_ok, "the n base corners lie in the plane through the base centre perpendicular to the axis, at distance R");
  // vertical axis: the first corner points along +x, the next along angle 2 pi / n
  const Mesh vert = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 2), Opt(5, 3.0, false));
  d8test::Check((Vtx(vert, 0) - Point3d(3, 0, 0)).Length() < 1e-5 && (Vtx(vert, 1) - Point3d(3 * std::cos(2 * kPi21 / 5), 3 * std::sin(2 * kPi21 / 5), 0)).Length() < 1e-5, "vertical axis: corner 0 on +x, corner 1 at 72 degrees");
  // a nearly vertical axis (|z| > 0.99) that is not exactly vertical: the first corner is the x direction projected into the base plane
  {
    const Point3d c0(0, 0, 0), e0(0.5, 0, 5);
    const Mesh tilt = MakePyramidMesh(c0, e0, Opt(6, 2.0, false));
    const Vector3d at = Vector3d(0.5, 0, 5) / std::sqrt(25.25);
    Vector3d ux = Vector3d(1, 0, 0) - at * at.x;
    ux = ux / ux.Length();
    bool ok = true;
    for (int k = 0; k < 6; ++k) {
      const Vector3d vv = ON_CrossProduct(at, ux);
      const double ang = 2 * kPi21 * k / 6;
      const Point3d want = c0 + ux * (2.0 * std::cos(ang)) + vv * (2.0 * std::sin(ang));
      ok = ok && (Vtx(tilt, k) - want).Length() < 1e-5 && Near((Vtx(tilt, k) - c0) * at, 0.0, 1e-5);
    }
    d8test::Check(ok, "a nearly vertical axis: corners lie in the plane perpendicular to the axis, the first one along the world x direction projected into that plane");
  }
  // a downward axis still gives an outward solid
  const Mesh down = MakePyramidMesh(Point3d(0, 0, 5), Point3d(0, 0, 2), Opt(3, 2.0, false));
  d8test::Check(ClosedAndConsistent(down) && Near(SignedVolume(down), Area(2.0, 3) * 3.0 / 3.0, 1e-4), "a pyramid pointing down (axis end below the base) has positive volume A h / 3");
  // consecutive base corners are one polygon side apart (regular polygon)
  const Mesh hex = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 1), Opt(6, 2.0, true));
  bool regular = true;
  const double R6 = CornerR(2.0, true, 6);
  for (int k = 0; k < 6; ++k) regular = regular && Near((Vtx(hex, k) - Vtx(hex, (k + 1) % 6)).Length(), Side(R6, 6), 1e-5) && Near((Vtx(hex, k) - Point3d(0, 0, 0)).Length(), R6, 1e-5);
  d8test::Check(regular, "the circumscribed hexagon of radius 2 has six equal sides 2 R sin(30 deg) at corner radius 2 / cos(30 deg)");
}

D8_EXTRA_TEST(Sq21MeshPyramidBaseCanBeSizedByEdgeLength) {
  using namespace sq10;
  PyramidOptions o;
  o.sides = 4;
  o.base_size = 6.0;
  o.base_by = PyramidBaseBy::EdgeLength;
  const Mesh sq = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 9), o);
  d8test::Check(Near(SignedVolume(sq), 108.0, 1e-4), "base edge length 6 on a square, height 9: volume 108");
  o.fit = PolygonFit::Circumscribed;
  d8test::Check(Near(SignedVolume(MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 9), o)), 108.0, 1e-4), "the fit option does not change a base sized by edge length");
  // hexagon of side 2 has corner radius 2; triangle of side sqrt 3 has corner radius 1
  o.sides = 6;
  o.base_size = 2.0;
  o.fit = PolygonFit::Inscribed;
  const Mesh hex = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 3), o);
  bool all2 = true;
  for (int k = 0; k < 6; ++k) all2 = all2 && Near((Vtx(hex, k) - Point3d(0, 0, 0)).Length(), 2.0, 1e-5) && Near((Vtx(hex, k) - Vtx(hex, (k + 1) % 6)).Length(), 2.0, 1e-5);
  d8test::Check(all2 && (Vtx(hex, 0) - Point3d(2, 0, 0)).Length() < 1e-5, "a hexagon of edge 2 has corner radius 2, its first corner on +x");
  o.sides = 3;
  o.base_size = std::sqrt(3.0);
  const Mesh tri = MakePyramidMesh(Point3d(0, 0, 0), Point3d(0, 0, 3), o);
  d8test::Check(Near((Vtx(tri, 0) - Point3d(0, 0, 0)).Length(), 1.0, 1e-5) && Near(SignedVolume(tri), Area(1.0, 3) * 3.0 / 3.0, 1e-5), "a triangle of edge sqrt 3 has corner radius 1 and volume A h / 3");
}

D8_EXTRA_TEST(Sq21MeshPyramidRefusesBadSidesSizesAndAxis) {
  const Point3d a(0, 0, 0), b(0, 0, 1);
  d8test::Check(!Refused(a, b, Opt(3, 1.0, false)) && !Refused(a, b, Opt(32, 1.0, false)), "3 and 32 sides are accepted");
  d8test::Check(Refused(a, b, Opt(2, 1.0, false)) && Refused(a, b, Opt(33, 1.0, false)) && Refused(a, b, Opt(0, 1.0, false)) && Refused(a, b, Opt(-4, 1.0, false)), "2, 33, 0 and negative side counts are refused");
  d8test::Check(Refused(a, b, Opt(4, 0.0, false)) && Refused(a, b, Opt(4, -1.0, false)) && Refused(a, b, Opt(4, std::nan(""), false)) && Refused(a, b, Opt(4, INFINITY, false)), "a base size that is not finite and positive is refused");
  d8test::Check(Refused(a, b, Opt(4, 1.0, false, -0.5)) && Refused(a, b, Opt(4, 1.0, false, std::nan(""))) && !Refused(a, b, Opt(4, 1.0, false, 0.0)), "a negative or NaN top radius is refused, zero is the pointed pyramid");
  d8test::Check(Refused(a, a, Opt(4, 1.0, false)), "a zero-length axis is refused");
  bool all_refused = true;
  const double bads[3] = {std::nan(""), INFINITY, -INFINITY};
  for (const double bad : bads)
    for (int k = 0; k < 3; ++k) {
      Point3d p(0, 0, 0), q(0, 0, 1);
      (k == 0 ? p.x : k == 1 ? p.y : p.z) = bad;
      all_refused = all_refused && Refused(p, q, Opt(4, 1.0, false));  // only the base centre is not finite
      Point3d p2(0, 0, 0), q2(0, 0, 1);
      (k == 0 ? q2.x : k == 1 ? q2.y : q2.z) = bad;
      all_refused = all_refused && Refused(p2, q2, Opt(4, 1.0, false));  // only the axis end is not finite
    }
  d8test::Check(all_refused, "a NaN or infinite coordinate in the base centre alone or in the axis end alone is refused");
}
