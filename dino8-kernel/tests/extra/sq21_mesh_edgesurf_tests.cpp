// SQ21 mesh squad: the mesh of a surface spanned by four edge curves (D8-AUTOCAD-SOLID3D-0083), EdgeSurfaceMesh in mesh_sq21.h.
//
// Oracle: the bilinearly blended Coons patch of four boundary curves B(u) (bottom), T(u) (top), L(v) (left), R(v) (right) that meet at the corners
// P00 = B(0) = L(0), P10 = B(1) = R(0), P01 = T(0) = L(1), P11 = T(1) = R(1) is
//   S(u, v) = (1 - v) B(u) + v T(u) + (1 - u) L(v) + u R(v) - [(1 - u)(1 - v) P00 + u (1 - v) P10 + (1 - u) v P01 + u v P11].
// For four straight edges it is the bilinear surface of the corners. A quadratic Bezier with control points Q0, Q1, Q2 is
// (1 - t)^2 Q0 + 2 t (1 - t) Q1 + t^2 Q2 (this is computed here, not by the library). The mesh samples S at (i / (s1 - 1), j / (s2 - 1)).
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using dino8::kernel::Point3d;

Point3d Bez(const Point3d& a, const Point3d& b, const Point3d& c, double t) {
  const double w0 = (1 - t) * (1 - t), w1 = 2 * t * (1 - t), w2 = t * t;
  return Point3d(w0 * a.x + w1 * b.x + w2 * c.x, w0 * a.y + w1 * b.y + w2 * c.y, w0 * a.z + w1 * b.z + w2 * c.z);
}
Point3d Lin(const Point3d& a, const Point3d& b, double t) { return Point3d((1 - t) * a.x + t * b.x, (1 - t) * a.y + t * b.y, (1 - t) * a.z + t * b.z); }

NurbsCurve Line(const Point3d& a, const Point3d& b) { return NurbsCurve::FromControlPoints({a, b}, 1); }
NurbsCurve Quad(const Point3d& a, const Point3d& b, const Point3d& c) { return NurbsCurve::FromControlPoints({a, b, c}, 2); }

const Point3d P00(0, 0, 0), P10(6, 0, 0), P11(6, 4, 2), P01(0, 4, 1);
const Point3d Bm(3, -1, 1), Tm(3, 5, -1), Rm(7.5, 2, 0);

// the closed-form Coons point, bottom/top/right bulged, left straight
Point3d Coons(double u, double v) {
  const Point3d b = Bez(P00, Bm, P10, u), t = Bez(P01, Tm, P11, u), l = Lin(P00, P01, v), r = Bez(P10, Rm, P11, v);
  Point3d s;
  s.x = (1 - v) * b.x + v * t.x + (1 - u) * l.x + u * r.x - ((1 - u) * (1 - v) * P00.x + u * (1 - v) * P10.x + (1 - u) * v * P01.x + u * v * P11.x);
  s.y = (1 - v) * b.y + v * t.y + (1 - u) * l.y + u * r.y - ((1 - u) * (1 - v) * P00.y + u * (1 - v) * P10.y + (1 - u) * v * P01.y + u * v * P11.y);
  s.z = (1 - v) * b.z + v * t.z + (1 - u) * l.z + u * r.z - ((1 - u) * (1 - v) * P00.z + u * (1 - v) * P10.z + (1 - u) * v * P01.z + u * v * P11.z);
  return s;
}

bool Refused(const std::vector<NurbsCurve>& e, int a, int b) {
  try {
    (void)EdgeSurfaceMesh(e, a, b);
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// max distance between the mesh vertices and f(i / (s1 - 1), j / (s2 - 1))
template <class F>
double MaxGap(const Mesh& m, int s1, int s2, F f) {
  double worst = 0.0;
  for (int j = 0; j < s2; ++j)
    for (int i = 0; i < s1; ++i) {
      const Point3d want = f(double(i) / (s1 - 1), double(j) / (s2 - 1));
      worst = std::max(worst, (sq10::Vtx(m, j * s1 + i) - want).Length());
    }
  return worst;
}

}  // namespace

D8_EXTRA_TEST(Sq21MeshEdgeSurfaceOfFourLinesIsTheBilinearGridOfTheRequestedSize) {
  using namespace sq10;
  // a skew quadrilateral: P00 (0,0,0), P10 (6,0,0), P11 (6,4,2), P01 (0,4,1)
  const NurbsCurve bottom = Line(P00, P10), right = Line(P10, P11), top = Line(P01, P11), left = Line(P00, P01);
  const Mesh m = EdgeSurfaceMesh({bottom, right, top, left}, 10, 8);
  d8test::Check(m.raw().m_V.Count() == 80 && m.raw().m_F.Count() == 63, "SURFTAB1 = 10, SURFTAB2 = 8: a grid of 10 x 8 = 80 vertices and 9 x 7 = 63 quads");
  const auto bilinear = [](double u, double v) {
    return Point3d((1 - u) * (1 - v) * P00.x + u * (1 - v) * P10.x + (1 - u) * v * P01.x + u * v * P11.x,
                   (1 - u) * (1 - v) * P00.y + u * (1 - v) * P10.y + (1 - u) * v * P01.y + u * v * P11.y,
                   (1 - u) * (1 - v) * P00.z + u * (1 - v) * P10.z + (1 - u) * v * P01.z + u * v * P11.z);
  };
  d8test::Check(MaxGap(m, 10, 8, bilinear) < 1e-5, W("every vertex is the bilinear point of the corners (worst gap %.2e)", MaxGap(m, 10, 8, bilinear)));
  d8test::Check(Near((Vtx(m, 0) - P00).Length(), 0, 1e-5) && Near((Vtx(m, 9) - P10).Length(), 0, 1e-5) && Near((Vtx(m, 70) - P01).Length(), 0, 1e-5) && Near((Vtx(m, 79) - P11).Length(), 0, 1e-5), "the four corner vertices are the four edge corners");
  // normal of the first quad: tangent along the first curve crossed with the tangent along the side
  const Vector3d n = ON_CrossProduct(Vtx(m, 1) - Vtx(m, 0), Vtx(m, 10) - Vtx(m, 0));
  bool all_up = true;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const ON_MeshFace& q = m.raw().m_F[f];
    all_up = all_up && ON_CrossProduct(Vtx(m, q.vi[2]) - Vtx(m, q.vi[0]), Vtx(m, q.vi[3]) - Vtx(m, q.vi[1])).z > 0;
  }
  d8test::Check(n.z > 0 && all_up, "the quads are wound along first-direction x second-direction (normal +z here)");
  // another tabulation changes the grid
  const Mesh m2 = EdgeSurfaceMesh({bottom, right, top, left}, 3, 5);
  d8test::Check(m2.raw().m_V.Count() == 15 && m2.raw().m_F.Count() == 8 && MaxGap(m2, 3, 5, bilinear) < 1e-5, "SURFTAB1 = 3, SURFTAB2 = 5 gives 15 vertices and 8 quads on the same surface");
}

D8_EXTRA_TEST(Sq21MeshEdgeSurfaceOfCurvedEdgesMatchesTheCoonsFormulaInAnyOrder) {
  using namespace sq10;
  const NurbsCurve B = Quad(P00, Bm, P10), T = Quad(P01, Tm, P11), R = Quad(P10, Rm, P11), L = Line(P00, P01);
  // reversed copies of the same curves (same shape, opposite direction)
  const NurbsCurve Tr = Quad(P11, Tm, P01), Rr = Quad(P11, Rm, P10), Lr = Line(P01, P00);
  const Mesh a = EdgeSurfaceMesh({B, R, T, L}, 9, 7);
  d8test::Check(MaxGap(a, 9, 7, Coons) < 1e-5, W("curved edges in loop order: the Coons formula (worst gap %.2e)", MaxGap(a, 9, 7, Coons)));
  // boundary rows of the grid lie on the edge curves
  double on_bottom = 0, on_top = 0;
  for (int i = 0; i < 9; ++i) {
    on_bottom = std::max(on_bottom, (Vtx(a, i) - Bez(P00, Bm, P10, i / 8.0)).Length());
    on_top = std::max(on_top, (Vtx(a, 6 * 9 + i) - Bez(P01, Tm, P11, i / 8.0)).Length());
  }
  d8test::Check(on_bottom < 1e-5 && on_top < 1e-5, "the first and last grid rows lie on the bottom and top curves");
  // scrambled order and reversed directions of the other three curves
  const Mesh b = EdgeSurfaceMesh({B, Lr, Tr, Rr}, 9, 7);
  d8test::Check(MaxGap(b, 9, 7, Coons) < 1e-5, W("edges in another order and direction give the same surface (worst gap %.2e)", MaxGap(b, 9, 7, Coons)));
  const Mesh e = EdgeSurfaceMesh({B, R, L, T}, 9, 7);
  d8test::Check(MaxGap(e, 9, 7, Coons) < 1e-5, "the closing curve last in the selection (bottom, right, left, top): still the same surface");
  const Mesh c = EdgeSurfaceMesh({B, T, L, R}, 9, 7);
  d8test::Check(MaxGap(c, 9, 7, Coons) < 1e-5, "opposite edges next to each other in the selection: still the same surface");
  // the first curve picks the first mesh direction: starting with the left curve gives the transposed grid
  const Mesh d = EdgeSurfaceMesh({L, B, R, T}, 7, 9);
  d8test::Check(MaxGap(d, 7, 9, [](double u, double v) { return Coons(v, u); }) < 1e-5, "starting with the left curve the first direction runs along it: vertex (i, j) is the Coons point at (u, v) = (j/8, i/6)");
  const Vector3d nd = ON_CrossProduct(Vtx(d, 1) - Vtx(d, 0), Vtx(d, 7) - Vtx(d, 0));
  d8test::Check(nd.z < 0, "the transposed grid is wound the other way (normal -z)");
}

D8_EXTRA_TEST(Sq21MeshEdgeSurfaceRefusesOpenLoopsWrongCountsAndBadTabulations) {
  const NurbsCurve bottom = Line(P00, P10), right = Line(P10, P11), top = Line(P01, P11), left = Line(P00, P01);
  const std::vector<NurbsCurve> ok = {bottom, right, top, left};
  d8test::Check(!Refused(ok, 2, 2) && !Refused(ok, 2, 256) && !Refused(ok, 256, 2), "tabulations 2 x 2, 2 x 256 and 256 x 2 are accepted");
  d8test::Check(Refused(ok, 1, 8) && Refused(ok, 8, 1) && Refused(ok, 0, 0) && Refused(ok, 257, 8) && Refused(ok, 8, 257) && Refused(ok, -3, 8), "a tabulation below 2 or above 256 is refused");
  bool tol0 = false, tolneg = false, tolnan = false;
  try { (void)EdgeSurfaceMesh(ok, 4, 4, 0.0); } catch (const std::invalid_argument&) { tol0 = true; }
  try { (void)EdgeSurfaceMesh(ok, 4, 4, -1e-6); } catch (const std::invalid_argument&) { tolneg = true; }
  try { (void)EdgeSurfaceMesh(ok, 4, 4, std::nan("")); } catch (const std::invalid_argument&) { tolnan = true; }
  d8test::Check(tol0 && tolneg && tolnan, "a touching tolerance that is zero, negative or not a number is refused");
  d8test::Check(Refused({bottom, right, top}, 8, 8) && Refused({bottom, right, top, left, left}, 8, 8) && Refused({}, 8, 8), "three, five or no curves are refused");
  // the right edge ends 0.5 away from the corner of the top edge: an open loop
  d8test::Check(Refused({bottom, right, Line(Point3d(0, 4.5, 1), P11), left}, 8, 8), "a gap of 0.5 between two edges is refused");
  // touching: a side curve that starts 5e-7 from the end of the first curve touches it (tolerance 1e-6); one that starts 1e-4 away does not
  const NurbsCurve near_start = Line(Point3d(6, 5e-7, 0), P11), far_start = Line(Point3d(6, 1e-4, 0), P11);
  d8test::Check(!Refused({bottom, near_start, top, left}, 4, 4), "a side curve starting 5e-7 from the end of the first curve touches it");
  d8test::Check(Refused({bottom, far_start, top, left}, 4, 4), "a side curve starting 1e-4 away from it does not");
  // no curve at the end of the first one (both other sides start at P00): not a loop
  d8test::Check(Refused({bottom, Line(P00, Point3d(0, 0, 5)), top, left}, 8, 8), "no edge meets the end of the first curve: refused");
}
