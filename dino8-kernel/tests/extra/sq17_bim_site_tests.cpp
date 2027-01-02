// SQ17 bim: cut and fill between triangulated surfaces. Expected values are closed forms derived in the comments.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq17_bim_site.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

TinSurface Make(const std::vector<SurfPoint>& v, const std::vector<std::array<int, 3>>& t) {
  TinSurface s;
  s.verts = v;
  s.tris = t;
  return s;
}
TinSurface WithZ(TinSurface s, const std::vector<double>& z) {
  for (size_t i = 0; i < z.size(); ++i) s.verts[i].z = z[i];
  return s;
}

// Reference: midpoint rule on a fine barycentric subdivision of one triangle (independent of the closed form used by the code).
void Brute(const SurfPoint& a, const SurfPoint& b, const SurfPoint& c, double d0, double d1, double d2, double& fill, double& cut) {
  const int n = 600;
  const double area = std::fabs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) / 2.0, sub = area / (n * n);
  fill = cut = 0;
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < n - i; ++j) {
      // upward sub-triangle (i,j) has centroid at barycentric (u,v) = ((i + 1/3)/n, (j + 1/3)/n); downward ones (when j < n - i - 1) at (i + 2/3, j + 2/3)
      const double us[2] = {(i + 1.0 / 3.0) / n, (i + 2.0 / 3.0) / n}, vs[2] = {(j + 1.0 / 3.0) / n, (j + 2.0 / 3.0) / n};
      for (int k = 0; k < 2; ++k) {
        if (k == 1 && j >= n - i - 1) continue;
        const double d = d0 * (1 - us[k] - vs[k]) + d1 * us[k] + d2 * vs[k];
        (d > 0 ? fill : cut) += std::fabs(d) * sub;
      }
    }
}
}  // namespace

// D8-REVIT-SPLIT-8107 (narrowed to surfaces that share one triangulation): cut and fill volumes between an existing and a proposed triangulated surface.
// Clauses: (1) per triangle the volumes are the integrals of the positive (fill) and negative (cut) parts of the linear height difference d; (2) net = fill - cut;
// (3) the positive and negative parts are both found where d changes sign inside a triangle (a plane through zero); (4) swapping the surfaces swaps cut and fill; (5)
// winding does not matter; (6) only the difference counts, not the absolute heights; (7) refusals for surfaces that do not share their triangulation or have none.
// Triangle (0,0)(4,0)(0,3), area 6. d (1,1,1): fill 6. d (2,-1,-1): positive part is a corner triangle with edge fractions 2/3, 2/3: 6 x 4/9 x 2/3 = 16/9 = 1.7778
// (integral of d over the triangle is 6 x 0/3 = 0, so the cut is 16/9 too). d (3,-1,0): fill 6 x (3/4)(1) x 3/3 = 4.5, the integral of d is 4, so the cut is 0.5.
// Square (0,0)(2,0)(2,2)(0,2) split along the diagonal 0-2: d = x - 1 (v: -1, 1, 1, -1) gives fill = cut = integral over x in 1..2 of (x-1) dy dx = 1 (the linear function is
// reproduced exactly by the triangulation); d (1,-1,1,-1) gives per triangle fill 5/6 and cut 1/6: fill 5/3, cut 1/3, net 4/3. A uniform raise of 0.5 over the 4 m2 square: fill 2.
D8_EXTRA_TEST(Sq17CutAndFillTrianglesShareATriangulation) {
  const std::vector<SurfPoint> tri = {{0, 0, 0}, {4, 0, 0}, {0, 3, 0}};
  const TinSurface t0 = Make(tri, {{0, 1, 2}});
  TinCutFill r = CutAndFillTin(t0, WithZ(t0, {1, 1, 1}));
  d8test::Check(r.ok && Near(r.fill, 6.0) && Near(r.cut, 0.0) && Near(r.net, 6.0), "cut and fill: a uniform raise of 1 over a 6 m2 triangle fills 6 m3");
  r = CutAndFillTin(t0, WithZ(t0, {-1, -1, -1}));
  d8test::Check(r.ok && Near(r.fill, 0.0) && Near(r.cut, 6.0) && Near(r.net, -6.0), "cut and fill: a uniform lowering by 1 cuts 6 m3, the net is -6");
  r = CutAndFillTin(t0, WithZ(t0, {2, -1, -1}));
  d8test::Check(r.ok && Near(r.fill, 16.0 / 9.0) && Near(r.cut, 16.0 / 9.0) && Near(r.net, 0.0), "cut and fill: d = (2,-1,-1) fills and cuts 16/9 m3 each (net 0)");
  r = CutAndFillTin(t0, WithZ(t0, {-2, 1, 1}));
  d8test::Check(r.ok && Near(r.fill, 16.0 / 9.0) && Near(r.cut, 16.0 / 9.0), "cut and fill: d = (-2,1,1) has the mirror image result");
  r = CutAndFillTin(t0, WithZ(t0, {3, -1, 0}));
  d8test::Check(r.ok && Near(r.fill, 4.5) && Near(r.cut, 0.5) && Near(r.net, 4.0), "cut and fill: d = (3,-1,0) fills 4.5 m3 and cuts 0.5 m3 (net 4)");
  r = CutAndFillTin(t0, WithZ(t0, {0, 0, 0}));
  d8test::Check(r.ok && r.fill == 0.0 && r.cut == 0.0 && r.net == 0.0, "cut and fill: identical surfaces move nothing");
  // the single positive vertex may be any of the three
  r = CutAndFillTin(t0, WithZ(t0, {-1, -1, 2}));
  d8test::Check(r.ok && Near(r.fill, 16.0 / 9.0) && Near(r.cut, 16.0 / 9.0), "cut and fill: d = (-1,-1,2) fills and cuts 16/9 m3 each");
  r = CutAndFillTin(t0, WithZ(t0, {-1, 0, 3}));
  d8test::Check(r.ok && Near(r.fill, 4.5) && Near(r.cut, 0.5), "cut and fill: d = (-1,0,3) fills 4.5 m3 and cuts 0.5 m3 like (3,-1,0)");
  r = CutAndFillTin(t0, WithZ(t0, {0, 3, -1}));
  d8test::Check(r.ok && Near(r.fill, 4.5) && Near(r.cut, 0.5), "cut and fill: d = (0,3,-1) fills 4.5 m3 and cuts 0.5 m3 too");
  // swapping existing and proposed swaps cut and fill
  const TinSurface hi = WithZ(t0, {3, -1, 0});
  r = CutAndFillTin(hi, t0);
  d8test::Check(r.ok && Near(r.fill, 0.5) && Near(r.cut, 4.5) && Near(r.net, -4.0), "cut and fill: swapping the two surfaces swaps cut and fill");
  // only the difference counts
  r = CutAndFillTin(WithZ(t0, {10, 10, 10}), WithZ(t0, {13, 9, 10}));
  d8test::Check(r.ok && Near(r.fill, 4.5) && Near(r.cut, 0.5), "cut and fill: absolute heights do not matter, only the difference");
  // winding
  const TinSurface rev = Make(tri, {{0, 2, 1}});
  r = CutAndFillTin(rev, WithZ(rev, {3, -1, 0}));
  d8test::Check(r.ok && Near(r.fill, 4.5) && Near(r.cut, 0.5), "cut and fill: the winding of a triangle does not matter");
  // numeric cross-check of the closed form on awkward triangles and differences
  const SurfPoint P[3] = {{0.5, 0.2, 0}, {3.7, 1.1, 0}, {1.9, 2.8, 0}};
  const double D[4][3] = {{1.3, -0.4, 0.7}, {-0.9, 0.2, 1.6}, {0.3, -2.1, -0.6}, {2.0, 1.5, -0.1}};
  bool brute = true;
  for (const auto& d : D) {
    const TinSurface a = Make({P[0], P[1], P[2]}, {{0, 1, 2}});
    const TinCutFill q = CutAndFillTin(a, WithZ(a, {d[0], d[1], d[2]}));
    double f, c;
    Brute(P[0], P[1], P[2], d[0], d[1], d[2], f, c);
    brute = brute && q.ok && std::fabs(q.fill - f) < 2e-3 && std::fabs(q.cut - c) < 2e-3;
  }
  d8test::Check(brute, "cut and fill: four sign patterns on an irregular triangle agree with a 600 x 600 subdivision to 0.002 m3");
  // square split along a diagonal
  const std::vector<SurfPoint> sq = {{0, 0, 0}, {2, 0, 0}, {2, 2, 0}, {0, 2, 0}};
  const TinSurface s0 = Make(sq, {{0, 1, 2}, {0, 2, 3}});
  r = CutAndFillTin(s0, WithZ(s0, {-1, 1, 1, -1}));
  d8test::Check(r.ok && Near(r.fill, 1.0) && Near(r.cut, 1.0) && Near(r.net, 0.0), "cut and fill: the plane d = x - 1 over a 2 m square fills 1 m3 and cuts 1 m3");
  r = CutAndFillTin(s0, WithZ(s0, {1, -1, 1, -1}));
  d8test::Check(r.ok && Near(r.fill, 5.0 / 3.0) && Near(r.cut, 1.0 / 3.0) && Near(r.net, 4.0 / 3.0), "cut and fill: d = (1,-1,1,-1) gives fill 5/3, cut 1/3, net 4/3");
  r = CutAndFillTin(s0, WithZ(s0, {0.5, 0.5, 0.5, 0.5}));
  d8test::Check(r.ok && Near(r.fill, 2.0) && r.cut == 0.0, "cut and fill: a uniform raise of 0.5 over 4 m2 fills 2 m3");
  // refusals
  TinSurface moved = WithZ(s0, {0, 0, 0, 0});
  moved.verts[1].x = 2.5;
  d8test::Check(!CutAndFillTin(s0, moved).ok && !CutAndFillTin(s0, moved).error.empty(), "cut and fill: a plan position that differs is refused");
  TinSurface movedY = WithZ(s0, {0, 0, 0, 0});
  movedY.verts[2].y = 2.5;
  d8test::Check(!CutAndFillTin(s0, movedY).ok, "cut and fill: a plan position that differs only in y is refused");
  TinSurface movedLast = WithZ(s0, {0, 0, 0, 0});
  movedLast.verts[3].x = -0.5;
  d8test::Check(!CutAndFillTin(s0, movedLast).ok, "cut and fill: the last vertex is compared as well");
  TinSurface other = Make(sq, {{0, 1, 3}, {1, 2, 3}});
  d8test::Check(!CutAndFillTin(s0, other).ok, "cut and fill: a different triangulation is refused");
  TinSurface fewer = Make({sq[0], sq[1], sq[2]}, {{0, 1, 2}, {0, 2, 3}});
  d8test::Check(!CutAndFillTin(s0, fewer).ok, "cut and fill: a different vertex count is refused");
  const TinSurface badIdx = Make(sq, {{0, 1, 4}});
  d8test::Check(!CutAndFillTin(badIdx, badIdx).ok && !CutAndFillTin(Make(sq, {{0, 1, -1}}), Make(sq, {{0, 1, -1}})).ok, "cut and fill: a triangle that refers to a missing vertex is refused");
  const TinSurface none = Make(sq, {});
  d8test::Check(!CutAndFillTin(none, none).ok, "cut and fill: a surface without triangles is refused");
}
