// SQ21 mesh squad: wall-like solids traced along a path (D8-AUTOCAD-SOLID3D-0008, MakePolysolidMesh) and the wedge solid
// (D8-AUTOCAD-SOLID3D-0005, MakeWedgeMesh), both in mesh_sq21.h.
//
// Polysolid oracle (derived here): the plan of a mitred strip of width w along a path of length L is the region between the offset curves at the
// signed distances s0 and s1 = s0 + w to the left of the direction of travel. The offset curve at distance s of a path with turn angles theta_i
// (left turns positive) has length L - 2 s T, T = sum tan(theta_i / 2) over the corners (a left turn shortens the left offset). The strip area is
// the integral of that length over s: A = L w - T (s1^2 - s0^2): centred (s0 = -w/2) A = L w, left justified (s0 = 0) A = L w - T w^2, right justified
// (s1 = 0) A = L w + T w^2. The solid has volume A |h|. Checks by hand on the rectilinear L path (0,0) -> (10,0) -> (10,6) with w = 2: the left strip is the
// union of the bars y in [0,2], x in [0,10] and x in [8,10], y in [0,6]: 20 + 12 - 4 = 28 (formula 32 - 4 = 28); the right strip is the bar y in [-2,0],
// x in [0,12] plus the bar x in [10,12], y in [0,6]: 24 + 12 = 36 (formula 32 + 4); centred 32.
// The surface area of a straight wall of length L, width w, height h is 2 L w + 2 L h + 2 w h.
//
// Wedge oracle: base l x w, tall end h at the smaller x, sloping to zero at the larger x: volume l w h / 2, centroid (l/3, w/2, h/3) from the tall
// corner, total area l w + w h + l h + w sqrt(l^2 + h^2) (base, tall end, two right triangles of area l h / 2, slope).
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using P = Point3d;

bool Refused(const std::vector<P>& path, double h, double w, bool closed = false) {
  try {
    (void)MakePolysolidMesh(path, h, w, PolysolidJustify::Center, closed);
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

}  // namespace

D8_EXTRA_TEST(Sq21MeshPolysolidStraightWallHasTheBoxVolumeAndArea) {
  using namespace sq10;
  const Mesh wall = MakePolysolidMesh({P(0, 0, 1), P(10, 0, 1)}, 3.0, 2.0, PolysolidJustify::Center);
  d8test::Check(ClosedAndConsistent(wall) && CountsOf(wall).Euler() == 2, "a straight wall is a closed consistently wound solid, Euler characteristic 2");
  d8test::Check(Near(SignedVolume(wall), 60.0, 1e-4), W("10 x 2 x 3 wall: volume 60 (got %.5f)", SignedVolume(wall)));
  d8test::Check(Near(TotalArea(wall), 112.0, 1e-4), W("surface area 2 L w + 2 L h + 2 w h = 112 (got %.5f)", TotalArea(wall)));
  double ylo = 1e9, yhi = -1e9, zlo = 1e9, zhi = -1e9;
  for (int i = 0; i < wall.raw().m_V.Count(); ++i) {
    ylo = std::min(ylo, double(wall.raw().m_V[i].y));
    yhi = std::max(yhi, double(wall.raw().m_V[i].y));
    zlo = std::min(zlo, double(wall.raw().m_V[i].z));
    zhi = std::max(zhi, double(wall.raw().m_V[i].z));
  }
  d8test::Check(Near(ylo, -1.0, 1e-6) && Near(yhi, 1.0, 1e-6) && Near(zlo, 1.0, 1e-6) && Near(zhi, 4.0, 1e-6), "centred: y in [-1, 1], and the wall stands on the path level z = 1 up to z = 4");
  const Mesh left = MakePolysolidMesh({P(0, 0, 0), P(10, 0, 0)}, 3.0, 2.0, PolysolidJustify::Left);
  const Mesh right = MakePolysolidMesh({P(0, 0, 0), P(10, 0, 0)}, 3.0, 2.0, PolysolidJustify::Right);
  double ly0 = 1e9, ly1 = -1e9, ry0 = 1e9, ry1 = -1e9;
  for (int i = 0; i < left.raw().m_V.Count(); ++i) {
    ly0 = std::min(ly0, double(left.raw().m_V[i].y));
    ly1 = std::max(ly1, double(left.raw().m_V[i].y));
  }
  for (int i = 0; i < right.raw().m_V.Count(); ++i) {
    ry0 = std::min(ry0, double(right.raw().m_V[i].y));
    ry1 = std::max(ry1, double(right.raw().m_V[i].y));
  }
  d8test::Check(Near(ly0, 0.0, 1e-6) && Near(ly1, 2.0, 1e-6) && Near(ry0, -2.0, 1e-6) && Near(ry1, 0.0, 1e-6), "left justified: the wall lies at y in [0, 2] (left of travel along +x); right justified: y in [-2, 0]");
  const Mesh down = MakePolysolidMesh({P(0, 0, 0), P(10, 0, 0)}, -3.0, 2.0, PolysolidJustify::Center);
  d8test::Check(ClosedAndConsistent(down) && Near(SignedVolume(down), 60.0, 1e-4), "a negative height extrudes downward and the solid still faces outward");
}

D8_EXTRA_TEST(Sq21MeshPolysolidMitresTheCornersWithTheJustificationAreaFormula) {
  using namespace sq10;
  const std::vector<P> ell = {P(0, 0, 0), P(10, 0, 0), P(10, 6, 0)};
  const double h = 3.0;
  const Mesh c = MakePolysolidMesh(ell, h, 2.0, PolysolidJustify::Center);
  const Mesh l = MakePolysolidMesh(ell, h, 2.0, PolysolidJustify::Left);
  const Mesh r = MakePolysolidMesh(ell, h, 2.0, PolysolidJustify::Right);
  d8test::Check(ClosedAndConsistent(c) && ClosedAndConsistent(l) && ClosedAndConsistent(r), "the three justifications give closed consistently wound solids");
  d8test::Check(Near(SignedVolume(c), 96.0, 1e-4), W("centred L path: area L w = 32, volume 96 (got %.5f)", SignedVolume(c)));
  d8test::Check(Near(SignedVolume(l), 84.0, 1e-4), W("left justified: area 28, volume 84 (got %.5f)", SignedVolume(l)));
  d8test::Check(Near(SignedVolume(r), 108.0, 1e-4), W("right justified: area 36, volume 108 (got %.5f)", SignedVolume(r)));
  // the mirror image (a right turn) swaps the two sides
  const std::vector<P> mirrored = {P(0, 0, 0), P(10, 0, 0), P(10, -6, 0)};
  d8test::Check(Near(SignedVolume(MakePolysolidMesh(mirrored, h, 2.0, PolysolidJustify::Left)), 108.0, 1e-4) && Near(SignedVolume(MakePolysolidMesh(mirrored, h, 2.0, PolysolidJustify::Right)), 84.0, 1e-4), "a right turn swaps them: left 108, right 84");
  // a 45 degree corner: path (0,0) -> (8,0) -> (8 + 5 cos 45, 5 sin 45), w = 1: T = tan(22.5 deg) = sqrt 2 - 1; L = 13
  const double k = std::sqrt(0.5);
  const std::vector<P> bend = {P(0, 0, 0), P(8, 0, 0), P(8 + 5 * k, 5 * k, 0)};
  const double T = std::sqrt(2.0) - 1.0;
  d8test::Check(Near(SignedVolume(MakePolysolidMesh(bend, 2.0, 1.0, PolysolidJustify::Center)), 2.0 * 13.0, 1e-3), "a 45 degree bend, centred: area L w = 13, volume 26");
  d8test::Check(Near(SignedVolume(MakePolysolidMesh(bend, 2.0, 1.0, PolysolidJustify::Left)), 2.0 * (13.0 - T), 1e-3), "a 45 degree bend, left: area L w - T w^2");
  d8test::Check(Near(SignedVolume(MakePolysolidMesh(bend, 2.0, 1.0, PolysolidJustify::Right)), 2.0 * (13.0 + T), 1e-3), "a 45 degree bend, right: area L w + T w^2");
}

D8_EXTRA_TEST(Sq21MeshPolysolidClosedPathMakesARing) {
  using namespace sq10;
  const std::vector<P> rect = {P(0, 0, 0), P(8, 0, 0), P(8, 4, 0), P(0, 4, 0)};  // counter-clockwise, perimeter 24
  const Mesh c = MakePolysolidMesh(rect, 2.0, 1.0, PolysolidJustify::Center, true);
  const Mesh in = MakePolysolidMesh(rect, 2.0, 1.0, PolysolidJustify::Left, true);
  const Mesh out = MakePolysolidMesh(rect, 2.0, 1.0, PolysolidJustify::Right, true);
  d8test::Check(ClosedAndConsistent(c) && CountsOf(c).Euler() == 0 && NakedLoopCount(c) == 0, "a closed path gives a ring: closed, Euler characteristic 0, no end faces");
  d8test::Check(Near(SignedVolume(c), 48.0, 1e-4), W("centred ring: area L w = 24, volume 48 (got %.5f)", SignedVolume(c)));
  d8test::Check(Near(SignedVolume(in), 2.0 * (32.0 - 12.0), 1e-4), W("left of a counter-clockwise rectangle is inside: area 8 x 4 - 6 x 2 = 20, volume 40 (got %.5f)", SignedVolume(in)));
  d8test::Check(Near(SignedVolume(out), 2.0 * (10.0 * 6.0 - 32.0), 1e-4), W("right of it is outside: area 10 x 6 - 8 x 4 = 28, volume 56 (got %.5f)", SignedVolume(out)));
}

D8_EXTRA_TEST(Sq21MeshPolysolidRefusesBadPathsAndSizes) {
  const std::vector<P> two = {P(0, 0, 0), P(5, 0, 0)};
  d8test::Check(!Refused(two, 1, 1) && Refused({P(0, 0, 0)}, 1, 1) && Refused({}, 1, 1), "a path needs two points");
  d8test::Check(Refused(two, 1, 1, true) && !Refused({P(0, 0, 0), P(5, 0, 0), P(5, 5, 0)}, 1, 1, true), "a closed path needs three points");
  d8test::Check(Refused(two, 0, 1) && Refused(two, std::nan(""), 1) && Refused(two, 1, 0) && Refused(two, 1, -1) && Refused(two, 1, INFINITY), "a zero or non-finite height and a non-positive or non-finite width are refused");
  d8test::Check(Refused({P(0, 0, 0), P(0, 0, 0), P(5, 0, 0)}, 1, 1), "a repeated point is refused");
  d8test::Check(Refused({P(0, 0, 0), P(5, 0, 0), P(0, 0, 0)}, 1, 1), "a path that turns back on itself by 180 degrees is refused");
  d8test::Check(Refused({P(0, 0, 0), P(5, 0, 1)}, 1, 1), "a path that is not horizontal is refused");
  d8test::Check(!Refused({P(0, 0, 0), P(5, 0, 0), P(5, 5, 0)}, 1, 1) && Refused({P(0, 0, 0), P(std::nan(""), 0, 0)}, 1, 1), "a corner is accepted, a NaN point is refused");
  d8test::Check(Refused({P(0, 0, 0), P(INFINITY, 0, 0)}, 1, 1) && Refused({P(0, 0, 0), P(5, INFINITY, 0)}, 1, 1) && Refused({P(0, -INFINITY, 0), P(5, 0, 0)}, 1, 1) && Refused({P(0, 0, 0), P(5, 0, INFINITY)}, 1, 1) && Refused({P(0, 0, 0), P(5, 0, 0), P(5, 5, 0)}, INFINITY, 1), "an infinite coordinate in any place, or an infinite height, is refused");
}

D8_EXTRA_TEST(Sq21MeshWedgeHasTheClosedFormVolumeCentroidAndSlopeTowardPositiveX) {
  using namespace sq10;
  const double l = 6.0, w = 4.0, h = 3.0;
  const Mesh m = MakeWedgeMesh(P(1, 2, 5), P(1 + l, 2 + w, 5), h);
  const Counts c = CountsOf(m);
  d8test::Check(ClosedAndConsistent(m) && c.v == 6 && c.f == 5 && c.e == 9 && c.Euler() == 2, "wedge: closed, 6 vertices, 5 faces, 9 edges, Euler characteristic 2");
  d8test::Check(Near(SignedVolume(m), l * w * h / 2.0, 1e-4), W("wedge volume l w h / 2 = 36 (got %.5f)", SignedVolume(m)));
  d8test::Check(Near(TotalArea(m), l * w + w * h + l * h + w * std::sqrt(l * l + h * h), 1e-4), "wedge area l w + w h + l h + w sqrt(l^2 + h^2)");
  // the vertices at the larger x have no height, those at the smaller x have the full height
  int tall = 0, low = 0;
  bool slopes = true;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    const P p = Vtx(m, i);
    if (Near(p.x, 1.0, 1e-6)) {
      if (Near(p.z, 8.0, 1e-6)) ++tall;
      else slopes = slopes && Near(p.z, 5.0, 1e-6);
    } else {
      slopes = slopes && Near(p.x, 7.0, 1e-6) && Near(p.z, 5.0, 1e-6);
      ++low;
    }
  }
  d8test::Check(tall == 2 && low == 2 && slopes, "wedge: two vertices at the full height on the x = 1 end, the x = 7 edge on the base level (slope tapers toward +x)");
  // centroid by the signed tetrahedron sum
  double cx = 0, cy = 0, cz = 0, vol = 0;
  for (int i = 0; i < m.raw().m_F.Count(); ++i) {
    const std::vector<int> r = Ring(m, i);
    const Vector3d a = Vtx(m, r[0]) - P::Origin;
    for (size_t k = 1; k + 1 < r.size(); ++k) {
      const Vector3d b = Vtx(m, r[k]) - P::Origin, d = Vtx(m, r[k + 1]) - P::Origin;
      const double tv = (a * ON_CrossProduct(b, d)) / 6.0;
      vol += tv;
      cx += tv * (a.x + b.x + d.x) / 4.0;
      cy += tv * (a.y + b.y + d.y) / 4.0;
      cz += tv * (a.z + b.z + d.z) / 4.0;
    }
  }
  d8test::Check(Near(cx / vol, 1.0 + l / 3.0, 1e-4) && Near(cy / vol, 2.0 + w / 2.0, 1e-4) && Near(cz / vol, 5.0 + h / 3.0, 1e-4), "wedge centroid: l/3 from the tall end, w/2, h/3 above the base");
  // the corners in either order give the same wedge; a negative height hangs down
  const Mesh swapped = MakeWedgeMesh(P(1 + l, 2 + w, 5), P(1, 2, 5), h);
  d8test::Check(Near(SignedVolume(swapped), l * w * h / 2.0, 1e-4) && Near(Vtx(swapped, 4).x, 1.0, 1e-6), "the opposite corners may be given in either order");
  const Mesh hang = MakeWedgeMesh(P(1, 2, 5), P(1 + l, 2 + w, 5), -h);
  d8test::Check(ClosedAndConsistent(hang) && Near(SignedVolume(hang), l * w * h / 2.0, 1e-4) && Near(Vtx(hang, 4).z, 2.0, 1e-6), "a negative height hangs the wedge down from the base level");
  // from the centre of the base
  P a, b;
  WedgeCornersFromCenter(P(4, 4, 0), 6.0, 4.0, &a, &b);
  d8test::Check(Near(a.x, 1.0, 1e-9) && Near(a.y, 2.0, 1e-9) && Near(b.x, 7.0, 1e-9) && Near(b.y, 6.0, 1e-9) && Near(b.z, 0.0, 1e-9), "from the base centre (4, 4): corners (1, 2) and (7, 6)");
  auto centre_refused = [](double l, double w) {
    P ca, cb;
    try { WedgeCornersFromCenter(P(0, 0, 0), l, w, &ca, &cb); } catch (const std::invalid_argument&) { return true; }
    return false;
  };
  d8test::Check(centre_refused(0.0, 1.0) && centre_refused(1.0, 0.0) && centre_refused(-1.0, 1.0) && centre_refused(1.0, -1.0) && centre_refused(std::nan(""), 1.0) && !centre_refused(1.0, 1.0), "from the centre: a zero, negative or NaN length or width is refused");
  // refusals
  bool r1 = false, r2 = false, r3 = false, r4 = false;
  try { (void)MakeWedgeMesh(P(0, 0, 0), P(1, 1, 0), 0.0); } catch (const std::invalid_argument&) { r1 = true; }
  try { (void)MakeWedgeMesh(P(0, 0, 0), P(0, 1, 0), 1.0); } catch (const std::invalid_argument&) { r2 = true; }
  try { (void)MakeWedgeMesh(P(0, 0, 0), P(1, 0, 0), 1.0); } catch (const std::invalid_argument&) { r3 = true; }
  try { (void)MakeWedgeMesh(P(0, 0, 0), P(1, 1, 0), std::nan("")); } catch (const std::invalid_argument&) { r4 = true; }
  d8test::Check(r1 && r2 && r3 && r4, "a zero or NaN height, a zero length and a zero width are refused");
  auto wedge_refused = [](const P& a, const P& b, double h) {
    try { (void)MakeWedgeMesh(a, b, h); } catch (const std::invalid_argument&) { return true; }
    return false;
  };
  d8test::Check(wedge_refused(P(0, 0, 0), P(INFINITY, 1, 0), 1.0) && wedge_refused(P(0, 0, 0), P(1, INFINITY, 0), 1.0) && wedge_refused(P(0, 0, 0), P(1, 1, INFINITY), 1.0) && wedge_refused(P(-INFINITY, 0, 0), P(1, 1, 0), 1.0) &&
                    wedge_refused(P(0, INFINITY, 0), P(1, 1, 0), 1.0) && wedge_refused(P(0, 0, INFINITY), P(1, 1, 0), 1.0) && wedge_refused(P(0, 0, 0), P(1, 1, 0), INFINITY) && !wedge_refused(P(0, 0, 0), P(1, 1, 0), 1.0),
                "an infinite corner coordinate in any of the six places or an infinite height is refused");
  P ca, cb;
  bool centre_inf = false;
  try { WedgeCornersFromCenter(P(0, INFINITY, 0), 1.0, 1.0, &ca, &cb); } catch (const std::invalid_argument&) { centre_inf = true; }
  bool len_inf = false;
  try { WedgeCornersFromCenter(P(0, 0, 0), INFINITY, 1.0, &ca, &cb); } catch (const std::invalid_argument&) { len_inf = true; }
  d8test::Check(centre_inf && len_inf, "from the centre: an infinite centre coordinate or length is refused");
}
