// SQ27 mesh squad: Spin (ScrewPolyline of dino8/kernel/mesh_edit.h). Expected areas, volumes, counts and positions are closed forms of a polyline revolved about the z axis:
// every quad between two copies of a profile segment is a planar trapezoid with the exact area worked out below, the solid swept by a closed profile has the volume of a prism
// per step, and the vertices are the profile points turned by k angle / steps and lifted by k offset / steps.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_sq24.h"
#include "sq27_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq27::Euler;
using sq27::Near;
using sq27::P;

template <class F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}

int CountAt(const FaceMesh& m, double x, double y, double z, double tol) {
  int n = 0;
  for (const Point3d& p : m.vertices) {
    if (Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol)) n += 1;
  }
  return n;
}

// Exact area of the swept surface of the segment (a, za) -> (b, zb) (radii and heights in the half plane y = 0) turned by `theta` in `steps` equal steps: every step is a planar
// trapezoid with parallel sides 2 a sin(d/2) and 2 b sin(d/2) (d = theta / steps) whose midlines are sqrt((b - a)^2 cos^2(d/2) + (zb - za)^2) apart.
double SweptArea(double a, double za, double b, double zb, double theta, int steps) {
  const double d = theta / steps;
  const double mid = std::sqrt((b - a) * (b - a) * std::cos(d / 2) * std::cos(d / 2) + (zb - za) * (zb - za));
  return steps * (a + b) * std::sin(std::abs(d) / 2) * mid;
}

// Signed sum over the faces of (area vector . radial direction of the face centre): positive when the faces look away from the z axis.
double OutwardFlux(const FaceMesh& m) {
  double flux = 0.0;
  for (const auto& f : m.faces) {
    double cx = 0, cy = 0, nx = 0, ny = 0;
    for (size_t i = 0; i < f.size(); ++i) {
      const Point3d& p = m.vertices[static_cast<size_t>(f[i])];
      const Point3d& q = m.vertices[static_cast<size_t>(f[(i + 1) % f.size()])];
      cx += p.x;
      cy += p.y;
      nx += (p.y - q.y) * (p.z + q.z);
      ny += (p.z - q.z) * (p.x + q.x);
    }
    cx /= static_cast<double>(f.size());
    cy /= static_cast<double>(f.size());
    flux += 0.5 * (nx * cx + ny * cy);
  }
  return flux;
}
}  // namespace

// Clause list for Spin (row D8-BLENDER-MESH-0152): a profile polyline is copied steps x iterations + 1 times, copy k turned by k angle / steps about the axis and lifted by k offset /
// steps, consecutive copies joined by quads. (1) A line parallel to the axis (radius 2, z from 0 to 3) turned by 180 degrees in 8 steps gives 18 vertices at radius 2 on the 9
// angles k 22.5 degrees at z = 0 and 3, 8 quads, area 8 x 4 sin(11.25 degrees) x 3 (the exact trapezoids), all faces looking away from the axis (outward flux > 0, and < 0 when the profile is walked downward); (2) a full
// turn closes onto itself: 12 steps give 24 vertices (the first ring is the last), 12 quads, V - E + F = 0 (a tube), area 12 x 4 sin(15 degrees) x 3; (3) a slanted line (radius 1 at
// z = 0 to radius 3 at z = 2) turned by 90 degrees in 4 steps has the exact area of its trapezoids, and a line that starts on the axis (radius 0 at z = 3 to radius 2 at z = 0) over a
// full turn in 12 steps gives the cone's polygonal area 12 x sin(15 degrees) x 2 sqrt(4 cos^2(15 degrees) + 9); (4) both sweeps converge to Pappus: for 360 steps the cylinder tube
// has the area 2 pi r h within 1e-4 relative; (5) a screw offset of 2 over a full turn in 8 steps moves copy k up by k/4: the vertex at angle k 45 degrees of the profile point
// (1, 0, 0) is at z = k/4 (9 copies, the ring is not closed because the offset is not 0); (6) a closed square profile (1,0),(2,0),(2,1),(1,1) walked counter-clockwise in the (radius, axis)
// plane, closed with `close_profile`, turned 360 degrees in 12 steps gives 48 vertices, 48 quads, V - E + F = 0 (a ring torus) and the outward solid of volume area x s sin(2 pi/s) x
// centroid radius = 1 x 12 sin(30 degrees) x 1.5 = 9 (a sign flip would give -9), while the profile walked the other way gives -9; (7) two iterations of 90 degrees in 3 steps continue
// from where the first stopped: 7 copies, the last at 180 degrees; a negative angle turns the other way (the vertex of copy 1 at -45 degrees for 4 steps of -180); (8) the screw offset runs along the axis whatever it is (about the x axis, about (0,0,-1)) and a full turn of -360 degrees also closes; (9) fewer than two
// profile points, steps or iterations below 1, a zero axis, and a NaN angle or offset are refused.
D8_EXTRA_TEST(Sq27SpinSweepsAProfileWithTheExactTrapezoidAreas) {
  const Point3d o(0, 0, 0);
  const Vector3d zaxis(0, 0, 1);
  const double pi = sq27::kPi;
  {
    const FaceMesh m = FaceMeshFromMesh(ScrewPolyline({P(2, 0, 0), P(2, 0, 3)}, o, zaxis, pi, 8));
    d8test::Check(m.vertices.size() == 18 && m.faces.size() == 8, "half turn of a line in 8 steps: 9 copies of 2 vertices, 8 quads");
    bool at_angles = true;
    for (int k = 0; k <= 8; ++k) {
      const double a = k * pi / 8;
      if (CountAt(m, 2 * std::cos(a), 2 * std::sin(a), 0, 1e-5) != 1 || CountAt(m, 2 * std::cos(a), 2 * std::sin(a), 3, 1e-5) != 1) at_angles = false;
    }
    d8test::Check(at_angles, "every copy k is the profile turned by k 22.5 degrees (one vertex at each angle, at z = 0 and z = 3)");
    d8test::Check(Near(sq27::TotalAreaOf(m), SweptArea(2, 0, 2, 3, pi, 8), 1e-5) && Near(SweptArea(2, 0, 2, 3, pi, 8), 8 * 4 * std::sin(pi / 16) * 3, 1e-12), "area is 8 x 4 sin(11.25 degrees) x 3");
    d8test::Check(OutwardFlux(m) > 0.0, "a profile walked upward at radius 2 gives faces that look away from the axis");
    const FaceMesh rev = FaceMeshFromMesh(ScrewPolyline({P(2, 0, 3), P(2, 0, 0)}, o, zaxis, pi, 8));
    d8test::Check(OutwardFlux(rev) < 0.0, "the profile walked downward gives faces that look towards the axis");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(ScrewPolyline({P(2, 0, 0), P(2, 0, 3)}, o, zaxis, 2 * pi, 12));
    d8test::Check(m.vertices.size() == 24 && m.faces.size() == 12 && sq27::EdgeSet(m).size() == 36 && Euler(m) == 0, "full turn in 12 steps: the last ring is the first (24 vertices), 12 quads, 36 edges, V - E + F = 0");
    d8test::Check(Near(sq27::TotalAreaOf(m), 12 * 4 * std::sin(pi / 12) * 3, 1e-5), "full-turn tube area 12 x 4 sin(15 degrees) x 3");
    const FaceMesh fine = FaceMeshFromMesh(ScrewPolyline({P(2, 0, 0), P(2, 0, 3)}, o, zaxis, 2 * pi, 360));
    d8test::Check(Near(sq27::TotalAreaOf(fine), 2 * pi * 2 * 3, 1e-4 * 2 * pi * 2 * 3), "360 steps: the tube area is Pappus' 2 pi r h within 1e-4");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(ScrewPolyline({P(1, 0, 0), P(3, 0, 2)}, o, zaxis, pi / 2, 4));
    d8test::Check(Near(sq27::TotalAreaOf(m), SweptArea(1, 0, 3, 2, pi / 2, 4), 1e-5) && m.faces.size() == 4 && m.vertices.size() == 10, "slanted line: 4 quads with the exact trapezoid area, 10 vertices");
    const FaceMesh cone = FaceMeshFromMesh(ScrewPolyline({P(0, 0, 3), P(2, 0, 0)}, o, zaxis, 2 * pi, 12));
    const double want = 12 * std::sin(pi / 12) * 2 * std::sqrt(4 * std::cos(pi / 12) * std::cos(pi / 12) + 9);
    d8test::Check(Near(sq27::TotalAreaOf(cone), want, 1e-5) && Near(SweptArea(0, 3, 2, 0, 2 * pi, 12), want, 1e-12), "line from the axis: the cone's polygonal area 12 sin(15 degrees) 2 sqrt(4 cos^2(15 degrees) + 9)");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(ScrewPolyline({P(1, 0, 0), P(2, 0, 0)}, o, zaxis, 2 * pi, 8, 2.0));
    d8test::Check(m.vertices.size() == 18 && m.faces.size() == 8, "screw: a full turn with an offset does not close: 9 copies of 2 vertices");
    bool ok = true;
    for (int k = 0; k <= 8; ++k) {
      const double a = k * pi / 4;
      if (CountAt(m, std::cos(a), std::sin(a), k / 4.0, 1e-5) != 1 || CountAt(m, 2 * std::cos(a), 2 * std::sin(a), k / 4.0, 1e-5) != 1) ok = false;
    }
    d8test::Check(ok, "screw: copy k is turned k 45 degrees and lifted by k/4");
  }
  {
    const std::vector<Point3d> sq = {P(1, 0, 0), P(2, 0, 0), P(2, 0, 1), P(1, 0, 1)};
    const FaceMesh m = FaceMeshFromMesh(ScrewPolyline(sq, o, zaxis, 2 * pi, 12, 0.0, 1, true));
    d8test::Check(m.vertices.size() == 48 && m.faces.size() == 48 && Euler(m) == 0 && sq27::ClosedAndConsistent(m), "closed square profile, full turn in 12 steps: 48 vertices, 48 quads, a closed ring torus");
    d8test::Check(Near(sq27::SignedVolume(m), 9.0, 1e-4), "volume area x s sin(2 pi / s) x centroid radius = 1 x 12 x 0.5 x 1.5 = 9, outward");
    const std::vector<Point3d> rev(sq.rbegin(), sq.rend());
    const FaceMesh r = FaceMeshFromMesh(ScrewPolyline(rev, o, zaxis, 2 * pi, 12, 0.0, 1, true));
    d8test::Check(Near(sq27::SignedVolume(r), -9.0, 1e-4), "the profile walked the other way gives volume -9 (faces turned inward)");
    const FaceMesh open = FaceMeshFromMesh(ScrewPolyline(sq, o, zaxis, 2 * pi, 12));
    d8test::Check(open.faces.size() == 36, "without close_profile the last side is missing: 3 segments x 12 steps = 36 quads");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(ScrewPolyline({P(1, 0, 0), P(1, 0, 1)}, o, zaxis, pi / 2, 3, 0.0, 2));
    d8test::Check(m.vertices.size() == 14 && m.faces.size() == 6, "two iterations of 3 steps: 7 copies of 2 vertices, 6 quads");
    d8test::Check(CountAt(m, -1, 0, 0, 1e-5) == 1 && CountAt(m, std::cos(pi / 3), std::sin(pi / 3), 1, 1e-5) == 1, "iteration 2 continues from 90 degrees: the last copy is at 180 degrees, copy 2 at 60 degrees");
    const FaceMesh n = FaceMeshFromMesh(ScrewPolyline({P(1, 0, 0), P(1, 0, 1)}, o, zaxis, -pi, 4));
    d8test::Check(CountAt(n, std::cos(-pi / 4), std::sin(-pi / 4), 0, 1e-5) == 1 && CountAt(n, std::cos(-pi / 4), std::sin(-pi / 4), 1, 1e-5) == 1, "a negative angle turns clockwise: copy 1 is at -45 degrees");
    const FaceMesh other = FaceMeshFromMesh(ScrewPolyline({P(1, 0, 0), P(1, 0, 1)}, P(0, 0, 0), Vector3d(0, 0, -1), pi / 2, 2));
    d8test::Check(CountAt(other, std::cos(-pi / 4), std::sin(-pi / 4), 0, 1e-5) == 1 && CountAt(other, 0, -1, 0, 1e-5) == 1, "the axis (0,0,-1) turns the other way: copy 1 is at -45 degrees, copy 2 at (0,-1)");
    const FaceMesh shifted = FaceMeshFromMesh(ScrewPolyline({P(3, 1, 0), P(3, 1, 1)}, P(2, 1, 0), zaxis, pi, 2));
    d8test::Check(CountAt(shifted, 2, 2, 0, 1e-5) == 1 && CountAt(shifted, 1, 1, 1, 1e-5) == 1, "an axis through (2,1,0): the point (3,1,0) is at (2,2,0) after 90 degrees and (1,1,1) after 180 degrees");
  }
  {
    // the screw offset runs along the axis, whatever the axis: about the x axis the profile point (0,1,0) turned by k 90 degrees and lifted by k along +x; about the axis (0,0,-1) a
    // positive offset moves the copies down
    const FaceMesh x = FaceMeshFromMesh(ScrewPolyline({P(0, 1, 0), P(0, 2, 0)}, o, Vector3d(1, 0, 0), pi, 2, 2.0));
    d8test::Check(x.vertices.size() == 6 && CountAt(x, 0, 1, 0, 1e-5) == 1 && CountAt(x, 1, 0, 1, 1e-5) == 1 && CountAt(x, 2, -1, 0, 1e-5) == 1 && CountAt(x, 1, 0, 2, 1e-5) == 1, "about the x axis: copy 1 is the profile turned 90 degrees and lifted by 1 along +x, copy 2 turned 180 degrees and lifted by 2");
    const FaceMesh down = FaceMeshFromMesh(ScrewPolyline({P(1, 0, 0), P(2, 0, 0)}, o, Vector3d(0, 0, -1), pi / 2, 2, 2.0));
    d8test::Check(CountAt(down, 0, -1, -2, 1e-5) == 1 && CountAt(down, std::cos(-pi / 4), std::sin(-pi / 4), -1, 1e-5) == 1, "about the axis (0,0,-1) a positive offset lifts along the axis: the last copy is at z = -2");
    const FaceMesh back = FaceMeshFromMesh(ScrewPolyline({P(2, 0, 0), P(2, 0, 3)}, o, zaxis, -2 * pi, 12));
    d8test::Check(back.vertices.size() == 24 && back.faces.size() == 12 && Euler(back) == 0, "a full turn the other way (-360 degrees) closes onto itself too: 24 vertices");
  }
  {
    const std::vector<Point3d> one = {P(1, 0, 0)};
    const std::vector<Point3d> two = {P(1, 0, 0), P(1, 0, 1)};
    d8test::Check(Throws([&] { ScrewPolyline(one, o, zaxis, pi, 4); }) && Throws([&] { ScrewPolyline(two, o, zaxis, pi, 0); }) && Throws([&] { ScrewPolyline(two, o, zaxis, pi, 4, 0.0, 0); }) && Throws([&] { ScrewPolyline(two, o, Vector3d(0, 0, 0), pi, 4); }) &&
                      Throws([&] { ScrewPolyline(two, o, zaxis, std::nan(""), 4); }) && Throws([&] { ScrewPolyline(two, o, zaxis, pi, 4, std::nan("")); }),
                  "fewer than two profile points, 0 steps, 0 iterations, a zero axis, a NaN angle and a NaN offset are refused");
  }
}
