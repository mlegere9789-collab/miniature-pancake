// SQ22 repair squad r1: extra assertions for D8-RHINO-MESH-0048 (create a mesh from points). The earlier test pins small point sets that sit near the origin.
// Here the same triangulation is demanded of a point set a hundred million units away from the origin. Oracle, derived before looking at the code: the
// Delaunay triangulation of points in general position (no three on a line, no four on a circle) is UNIQUE and is exactly the set of triples whose
// circumcircle holds no other point strictly inside; the triangles are counter-clockwise seen from +z. The reference is a brute force over all triples
// written here in exact integer arithmetic (the in-circle determinant of the textbook), on integer coordinates, so the offset costs nothing in the oracle.
// Translating every point by a vector does not change which triples are empty-circle triples, so the expected triangle set is the same at every offset.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Mesh;
using dino8::kernel::Point3d;

struct IP { std::int64_t x, y; };

using I128 = __int128;
std::int64_t Orient(const IP& a, const IP& b, const IP& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

// > 0 when d is strictly inside the circle through the counter-clockwise triangle abc (the classic 3 x 3 determinant relative to d), in 128-bit integers.
I128 InCircle(const IP& a, const IP& b, const IP& c, const IP& d) {
  const I128 adx = a.x - d.x, ady = a.y - d.y, bdx = b.x - d.x, bdy = b.y - d.y, cdx = c.x - d.x, cdy = c.y - d.y;
  const I128 ad = adx * adx + ady * ady, bd = bdx * bdx + bdy * bdy, cd = cdx * cdx + cdy * cdy;
  return adx * (bdy * cd - bd * cdy) - ady * (bdx * cd - bd * cdx) + ad * (bdx * cdy - bdy * cdx);
}

using Tri = std::array<int, 3>;

// All empty-circle triples of the points, each with its vertices rotated so the smallest index is first and in counter-clockwise order.
std::set<Tri> BruteForceDelaunay(const std::vector<IP>& p) {
  std::set<Tri> out;
  const int n = static_cast<int>(p.size());
  for (int i = 0; i < n; ++i)
    for (int j = i + 1; j < n; ++j)
      for (int k = j + 1; k < n; ++k) {
        const std::int64_t o = Orient(p[i], p[j], p[k]);
        if (o == 0) continue;
        const bool ccw = o > 0;
        bool empty = true;
        for (int m = 0; m < n && empty; ++m) {
          if (m == i || m == j || m == k) continue;
          const I128 ic = ccw ? InCircle(p[i], p[j], p[k], p[m]) : InCircle(p[i], p[k], p[j], p[m]);
          if (ic > 0) empty = false;
        }
        if (empty) out.insert(ccw ? Tri{i, j, k} : Tri{i, k, j});
      }
  return out;
}

Tri Canonical(Tri t) {
  while (t[0] > t[1] || t[0] > t[2]) std::rotate(t.begin(), t.begin() + 1, t.end());
  return t;
}

}  // namespace

D8_EXTRA_TEST(Sq22R1MeshFromPointsIsTheUniqueDelaunayTriangulationFarFromTheOrigin) {
  // Eleven points in general position (checked below: no four on a circle, no three on a line).
  const std::vector<IP> base = {{19, 8}, {11, 20}, {16, 0}, {14, 7}, {20, 1}, {5, 3}, {11, 15}, {7, 12}, {17, 3}, {18, 7}, {0, 6}};
  int cocircular = 0, collinear = 0;
  for (size_t i = 0; i < base.size(); ++i)
    for (size_t j = i + 1; j < base.size(); ++j)
      for (size_t k = j + 1; k < base.size(); ++k) {
        if (Orient(base[i], base[j], base[k]) == 0) { ++collinear; continue; }
        const bool ccw = Orient(base[i], base[j], base[k]) > 0;
        for (size_t m = k + 1; m < base.size(); ++m)
          if ((ccw ? InCircle(base[i], base[j], base[k], base[m]) : InCircle(base[i], base[k], base[j], base[m])) == 0) ++cocircular;
      }
  d8test::Check(cocircular == 0 && collinear == 0, "the reference point set has no four points on a circle and no three on a line (the triangulation is unique)");
  const std::set<Tri> expected = BruteForceDelaunay(base);
  d8test::Check(expected.size() >= 10, "the reference triangulation is not trivial");

  // The offsets: none, a hundred million up in y, a hundred million down in x with a huge y, and a mixed one (all integers, exact in a double).
  const IP offsets[] = {{0, 0}, {0, 100000000}, {-100000000, 3000000000LL}, {250000000, -700000000}};
  for (const IP& off : offsets) {
    std::vector<Point3d> pts;
    for (const IP& q : base) pts.push_back(Point3d(static_cast<double>(q.x + off.x), static_cast<double>(q.y + off.y), 0.0));
    const Mesh m = dino8::kernel::MeshFromPoints(pts);
    d8test::Check(m.VertexCount() == static_cast<int>(base.size()), "the vertices are the input points");
    std::set<Tri> got;
    bool ccw_all = true;
    for (int f = 0; f < m.FaceCount(); ++f) {
      const ON_MeshFace& face = m.raw().m_F[f];
      const Tri t = {face.vi[0], face.vi[1], face.vi[2]};
      ccw_all = ccw_all && Orient(base[t[0]], base[t[1]], base[t[2]]) > 0;  // counter-clockwise seen from +z, judged on the exact integers
      got.insert(Canonical(t));
    }
    d8test::Check(static_cast<int>(got.size()) == m.FaceCount(), "no triangle is listed twice");
    d8test::Check(got == expected, "the triangles are exactly the empty-circle triples of the points, also far from the origin");
    d8test::Check(ccw_all, "every triangle is counter-clockwise seen from +z, also far from the origin");
  }
}

namespace {
// MeshFromPoints of the integer points (translated by `off`), compared with the brute-force Delaunay triangulation of the same points.
bool MatchesBruteForce(const std::vector<IP>& base, const IP& off) {
  std::vector<Point3d> pts;
  for (const IP& q : base) pts.push_back(Point3d(static_cast<double>(q.x + off.x), static_cast<double>(q.y + off.y), 0.0));
  Mesh m;
  try {
    m = dino8::kernel::MeshFromPoints(pts);
  } catch (const std::exception&) {
    return false;
  }
  if (m.VertexCount() != static_cast<int>(base.size())) return false;
  std::set<Tri> got;
  for (int f = 0; f < m.FaceCount(); ++f) {
    const ON_MeshFace& face = m.raw().m_F[f];
    const Tri t = {face.vi[0], face.vi[1], face.vi[2]};
    if (Orient(base[t[0]], base[t[1]], base[t[2]]) <= 0) return false;
    got.insert(Canonical(t));
  }
  return static_cast<int>(got.size()) == m.FaceCount() && got == BruteForceDelaunay(base);
}
}  // namespace

// The extent of the point set sets the scale of the working frame: a set 2e6 tall and 2 wide (or the transpose) must be triangulated by the empty-circle rule as well as a square one,
// whichever of its points comes first. The six points have no three on a line and no four on a circle (checked), so the answer is unique; each variant starts with another extreme point.
D8_EXTRA_TEST(Sq22R1MeshFromPointsOfAThinTallOrWideSetFollowsTheEmptyCircleRule) {
  const std::vector<IP> tall = {{0, 0}, {0, 2000000}, {1, 499048}, {1, 1242859}, {2, 1141332}, {2, 273517}};
  int collinear = 0, cocircular = 0;
  for (size_t i = 0; i < tall.size(); ++i)
    for (size_t j = i + 1; j < tall.size(); ++j)
      for (size_t k = j + 1; k < tall.size(); ++k) {
        if (Orient(tall[i], tall[j], tall[k]) == 0) { ++collinear; continue; }
        const bool ccw = Orient(tall[i], tall[j], tall[k]) > 0;
        for (size_t m = k + 1; m < tall.size(); ++m)
          if ((ccw ? InCircle(tall[i], tall[j], tall[k], tall[m]) : InCircle(tall[i], tall[k], tall[j], tall[m])) == 0) ++cocircular;
      }
  d8test::Check(collinear == 0 && cocircular == 0, "the thin set is in general position");
  const int perms[3][6] = {{0, 1, 2, 3, 4, 5}, {1, 0, 2, 3, 4, 5}, {5, 4, 3, 2, 1, 0}};  // first point: lowest, highest, then a middle one with the extremes last
  for (const auto& perm : perms) {
    std::vector<IP> tall_p, wide_p;
    for (int k = 0; k < 6; ++k) {
      tall_p.push_back(tall[static_cast<size_t>(perm[k])]);
      wide_p.push_back(IP{tall[static_cast<size_t>(perm[k])].y, tall[static_cast<size_t>(perm[k])].x});
    }
    d8test::Check(MatchesBruteForce(tall_p, IP{0, 0}), "a set 2e6 tall and 2 wide is triangulated by the empty-circle rule, whichever point comes first");
    d8test::Check(MatchesBruteForce(wide_p, IP{0, 0}), "a set 2e6 wide and 2 tall is triangulated by the empty-circle rule, whichever point comes first");
    d8test::Check(MatchesBruteForce(tall_p, IP{1000000, -1000000}) && MatchesBruteForce(wide_p, IP{-1000000, 1000000}), "the same far from the origin");
  }
}

// Points that all coincide in (x, y) are refused with the reason named (the extent of the set is zero); two distinct columns are not coincident.
D8_EXTRA_TEST(Sq22R1MeshFromPointsNamesCoincidentPointsAsTheReason) {
  std::string what;
  try {
    dino8::kernel::MeshFromPoints({Point3d(1, 2, 3), Point3d(1, 2, 4), Point3d(1, 2, 5), Point3d(1, 2, 6)});
  } catch (const std::invalid_argument& e) {
    what = e.what();
  }
  d8test::Check(what.find("coincide") != std::string::npos, "four points over one (x, y) location are refused as coincident");
  std::string few;
  try {
    dino8::kernel::MeshFromPoints({Point3d(0, 0, 0), Point3d(1, 0, 0)});
  } catch (const std::invalid_argument& e) {
    few = e.what();
  }
  d8test::Check(few.find("three points") != std::string::npos, "two points are refused for want of three");
}

namespace {
// True when no three of the points are on a line and no four on a circle (so that the Delaunay triangulation is unique), judged on the exact integers.
bool InGeneralPosition(const std::vector<IP>& p) {
  const size_t n = p.size();
  for (size_t i = 0; i < n; ++i)
    for (size_t j = i + 1; j < n; ++j) {
      if (p[i].x == p[j].x && p[i].y == p[j].y) return false;
      for (size_t k = j + 1; k < n; ++k) {
        const std::int64_t o = Orient(p[i], p[j], p[k]);
        if (o == 0) return false;
        for (size_t m = k + 1; m < n; ++m)
          if ((o > 0 ? InCircle(p[i], p[j], p[k], p[m]) : InCircle(p[i], p[k], p[j], p[m])) == 0) return false;
      }
    }
  return true;
}
}  // namespace

// Thirty sets of ten integer points drawn from a 40 x 40 grid by a fixed linear congruential generator (Numerical Recipes constants), kept when they are in general position: the
// Delaunay triangulation of each is unique and is the set of empty-circle triples found by the brute force above. Every set is also tried translated far from the origin.
D8_EXTRA_TEST(Sq22R1MeshFromPointsMatchesTheEmptyCircleTriplesOnThirtyDrawnSets) {
  std::uint32_t state = 12345u;
  auto next = [&state]() {
    state = state * 1664525u + 1013904223u;
    return static_cast<std::int64_t>((state >> 8) % 41u);
  };
  int kept = 0, matched = 0, matched_far = 0, tries = 0;
  while (kept < 30 && tries < 5000) {
    ++tries;
    std::vector<IP> p;
    for (int i = 0; i < 10; ++i) {
      const std::int64_t x = next();
      const std::int64_t y = next();
      p.push_back(IP{x, y});
    }
    if (!InGeneralPosition(p)) continue;
    ++kept;
    if (MatchesBruteForce(p, IP{0, 0})) ++matched;
    if (MatchesBruteForce(p, IP{-300000000, 500000000})) ++matched_far;
  }
  d8test::Check(kept == 30, "thirty sets in general position were drawn");
  d8test::Check(matched == kept, "every drawn set is triangulated exactly by its empty-circle triples");
  d8test::Check(matched_far == kept, "every drawn set is triangulated exactly by its empty-circle triples when translated by (-3e8, 5e8)");
}

// Points closer than 1e-12 of the extent of the set are one point; points a thousand times further apart are two. The quadrilateral (0,0) (4,0) (3,3) (0,2) has the area 9 and, with a
// fifth point on its first side 1e-10 from the corner (a distance of 2.5e-11 of the extent 4, so a separate point), is cut into 2 n - 2 - b = 2 * 5 - 2 - 5 = 3 triangles (b = 5 boundary
// points including the one on the side); the same corner repeated 1e-13 away is not a separate point.
D8_EXTRA_TEST(Sq22R1MeshFromPointsMergesPointsWithinATrillionthOfTheExtentAndOnlyThose) {
  const std::vector<Point3d> quad = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(3, 3, 0), Point3d(0, 2, 0)};
  const Mesh base = dino8::kernel::MeshFromPoints(quad);
  d8test::Check(base.VertexCount() == 4 && base.FaceCount() == 2, "the quadrilateral alone is 4 vertices and 2 triangles");
  std::vector<Point3d> twin = quad;
  twin.push_back(Point3d(1e-13, 1e-13, 5));
  const Mesh merged = dino8::kernel::MeshFromPoints(twin);
  d8test::Check(merged.VertexCount() == 4 && merged.FaceCount() == 2, "a point 1e-13 from a corner (under 1e-12 of the extent 4) is the same point");
  std::vector<Point3d> near = quad;
  near.push_back(Point3d(1e-10, 0, 0));
  const Mesh split = dino8::kernel::MeshFromPoints(near);
  double area = 0.0;
  for (int f = 0; f < split.FaceCount(); ++f) {
    const ON_MeshFace& face = split.raw().m_F[f];
    const ON_3fPoint a = split.raw().m_V[face.vi[0]], b = split.raw().m_V[face.vi[1]], c = split.raw().m_V[face.vi[2]];
    area += 0.5 * (static_cast<double>(b.x - a.x) * static_cast<double>(c.y - a.y) - static_cast<double>(b.y - a.y) * static_cast<double>(c.x - a.x));
  }
  d8test::Check(split.VertexCount() == 5 && split.FaceCount() == 3 && std::fabs(area - 9.0) < 1e-6, "a point 1e-10 from a corner (2.5e-11 of the extent) is a separate vertex: 5 vertices, 3 triangles, area 9");
}

namespace {
// As MatchesBruteForce, but the translation is the integer `off` plus the fractions (fx, fy), which a double a hundred million away can no longer hold exactly: every coordinate is
// rounded to the nearest multiple of about 1.5e-8. The set has integer spacing of about 1, so the rounding (1e-8) is far below the margin of every empty-circle test (the integer
// in-circle determinants of a set in general position are at least 1 in size) and the unique reference triangulation of the integers is still the right answer.
bool MatchesBruteForceFrac(const std::vector<IP>& base, const IP& off, double fx, double fy) {
  std::vector<Point3d> pts;
  for (const IP& q : base) pts.push_back(Point3d(static_cast<double>(q.x + off.x) + fx, static_cast<double>(q.y + off.y) + fy, 0.0));
  Mesh m;
  try {
    m = dino8::kernel::MeshFromPoints(pts);
  } catch (const std::exception&) {
    return false;
  }
  if (m.VertexCount() != static_cast<int>(base.size())) return false;
  std::set<Tri> got;
  for (int f = 0; f < m.FaceCount(); ++f) {
    const ON_MeshFace& face = m.raw().m_F[f];
    const Tri t = {face.vi[0], face.vi[1], face.vi[2]};
    if (Orient(base[t[0]], base[t[1]], base[t[2]]) <= 0) return false;
    got.insert(Canonical(t));
  }
  return static_cast<int>(got.size()) == m.FaceCount() && got == BruteForceDelaunay(base);
}
}  // namespace

D8_EXTRA_TEST(Sq22R1MeshFromPointsOfARoundedFarClusterIsStillNotReportedAsGappy) {
  const std::vector<IP> base = {{19, 8}, {11, 20}, {16, 0}, {14, 7}, {20, 1}, {5, 3}, {11, 15}, {7, 12}, {17, 3}, {18, 7}, {0, 6}};
  d8test::Check(InGeneralPosition(base), "the reference set is in general position");
  int ok = 0, all = 0;
  const double fracs[][2] = {{0.3, 0.7}, {0.1, 0.2}, {0.37, 0.9}, {0.5, 0.25}};
  const IP offs[] = {{100000000, 100000000}, {-100000000, 300000000}, {-50000000, 20000000}, {1000000000, -1000000000}};
  for (const IP& off : offs)
    for (const auto& fr : fracs) {
      ++all;
      if (MatchesBruteForceFrac(base, off, fr[0], fr[1])) ++ok;
    }
  d8test::Check(ok == all, "a cluster 1e8 to 1e9 away whose coordinates are rounded doubles is triangulated by its empty-circle triples and not reported as leaving a gap");
}
