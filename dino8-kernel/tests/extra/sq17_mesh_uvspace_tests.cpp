// SQ17 mesh squad: cylinder and cube UV projection and even spacing of an edge loop. Expected values are derived by hand in the comments of each
// test from the geometry (a viewer outside the solid for the cube, arc length along a polyline for the spacing), never from the code under test.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq17.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

bool UvIs(const Point2d& p, double u, double v, double tol = 1e-6) { return std::abs(p.x - u) < tol && std::abs(p.y - v) < tol; }

int AddVertex(Mesh& m, double x, double y, double z) {
  m.raw().m_V.Append(ON_3fPoint(float(x), float(y), float(z)));
  return m.raw().m_V.Count() - 1;
}

double UvArea(const std::vector<Point2d>& c) {
  double a = 0;
  for (size_t i = 0; i < c.size(); ++i) {
    const Point2d &p = c[i], &q = c[(i + 1) % c.size()];
    a += p.x * q.y - q.x * p.y;
  }
  return 0.5 * a;
}

}  // namespace

// Clause list for Cylinder Projection: (1) u = atan2(dy, dx) / (2 pi) + 0.5, so the +x, +y, -y directions give 0.5, 0.75, 0.25 and the -x direction 1; (2) v =
// dz / (2 pi radius) + 0.5 (the radius parameter, not the mesh radius, sets the scale; the centre shifts both); (3) a face across the seam at -x is unwrapped
// so its corners stay within half a turn of each other; a face on one side of the seam is not changed; (4) a corner on the axis takes the mean u of the other
// corners of its face, 0.5 when all corners are on the axis; (5) on a 64-sided cylinder of radius R the unwrapped UV area times (2 pi R)^2 equals the panel
// area to within the chord error pi/64 / sin(pi/64) = 1.0004, and a projection radius of 2R halves v and the area ratio; (6) every face has one UV per corner (3
// for a triangle, 4 for a quad); (7) a centre that is not finite and a radius that is zero, negative or not finite are refused.
// Hand values (radius 1/pi, so 2 pi radius = 2 and v = dz / 2 + 0.5): the square prism with corners (+-2, 0), (0, +-2) about the origin, z from 0 to 1:
// panel +x/+y: u = 0.5, 0.75; panel +y/-x: u = 0.75, 1.0; panel -x/-y: -x is 1.0, -y is 0.25, below 0.5 so 1.25; panel -y/+x: 0.25, 0.5.
D8_EXTRA_TEST(Sq17CylinderProjectionUnwrapsAboutTheAxis) {
  const double r = 1.0 / ON_PI;
  Mesh prism;
  const int ring[4][2] = {{2, 0}, {0, 2}, {-2, 0}, {0, -2}};
  for (int z = 0; z < 2; ++z)
    for (const auto& c : ring) AddVertex(prism, c[0], c[1], z);
  for (int i = 0; i < 4; ++i) AddQuad(prism, i, (i + 1) % 4, 4 + (i + 1) % 4, 4 + i);
  {
    const auto uv = CylinderProjectCornerUVs(prism, Point3d(0, 0, 0), r);
    d8test::Check(uv.size() == 4 && uv[0].size() == 4, "four panels with four corners each");
    d8test::Check(UvIs(uv[0][0], 0.5, 0.5) && UvIs(uv[0][1], 0.75, 0.5) && UvIs(uv[0][2], 0.75, 1.0) && UvIs(uv[0][3], 0.5, 1.0), "panel +x/+y: u 0.5 and 0.75, v 0.5 at z = 0 and 1.0 at z = 1");
    d8test::Check(UvIs(uv[1][0], 0.75, 0.5) && UvIs(uv[1][1], 1.0, 0.5) && UvIs(uv[1][2], 1.0, 1.0), "panel +y/-x: u 0.75 and 1.0 (the -x direction is 1, not 0)");
    d8test::Check(UvIs(uv[2][0], 1.0, 0.5) && UvIs(uv[2][1], 1.25, 0.5) && UvIs(uv[2][2], 1.25, 1.0) && UvIs(uv[2][3], 1.0, 1.0), "panel -x/-y crosses the seam: u 1.0 and 1.25 (0.25 + 1)");
    d8test::Check(UvIs(uv[3][0], 0.25, 0.5) && UvIs(uv[3][1], 0.5, 0.5), "panel -y/+x lies on one side of the seam: u 0.25 and 0.5 unchanged");
  }
  {
    // centre (1, 1, 1) shifts: the corner (2, 0, 0) is at d = (1, -1, -1): atan2(-1, 1) = -pi/4 -> u = 0.375; v = -1 / 2 + 0.5 = 0
    Mesh one;
    AddVertex(one, 2, 0, 0);
    AddVertex(one, 1, 3, 0);
    AddVertex(one, 1, 1, 5);
    AddTri(one, 0, 1, 2);
    const auto uv = CylinderProjectCornerUVs(one, Point3d(1, 1, 1), r);
    // second corner d = (0, 2, -1): u = 0.5 + 0.25 = 0.75, v = 0; third corner is on the axis (d = (0, 0, 4)): mean u of the others (0.375 + 0.75) / 2 = 0.5625, v = 4 / 2 + 0.5 = 2.5
    d8test::Check(uv.size() == 1 && uv[0].size() == 3 && UvIs(uv[0][0], 0.375, 0.0) && UvIs(uv[0][1], 0.75, 0.0) && UvIs(uv[0][2], 0.5625, 2.5), "centre (1,1,1): corner uv (0.375, 0), (0.75, 0); the corner on the axis takes the mean u 0.5625, v 2.5");
  }
  {
    // apex on the axis with base corners at +x and +y: u = 0.5, 0.75 -> apex 0.625; across the seam: base corners at -x (1.0) and -y (0.25 -> 1.25) -> apex 1.125
    Mesh cone;
    AddVertex(cone, 0, 0, 2);
    AddVertex(cone, 1, 0, 0);
    AddVertex(cone, 0, 1, 0);
    AddVertex(cone, -1, 0, 0);
    AddVertex(cone, 0, -1, 0);
    AddTri(cone, 0, 1, 2);
    AddTri(cone, 0, 3, 4);
    const auto uv = CylinderProjectCornerUVs(cone, Point3d(0, 0, 0), r);
    d8test::Check(uv.size() == 2 && uv[0].size() == 3 && uv[1].size() == 3, "the two cone triangles have three UVs each");
    d8test::Check(UvIs(uv[0][0], 0.625, 1.5) && UvIs(uv[0][1], 0.5, 0.5) && UvIs(uv[0][2], 0.75, 0.5), "apex on the axis between u 0.5 and 0.75 gets 0.625");
    d8test::Check(UvIs(uv[1][0], 1.125, 1.5) && UvIs(uv[1][1], 1.0, 0.5) && UvIs(uv[1][2], 1.25, 0.5), "apex across the seam gets the mean of the unwrapped 1.0 and 1.25: 1.125");
    Mesh axis;
    AddVertex(axis, 0, 0, 0);
    AddVertex(axis, 0, 0, 1);
    AddVertex(axis, 0, 0, 2);
    AddTri(axis, 0, 1, 2);
    const auto a = CylinderProjectCornerUVs(axis, Point3d(0, 0, 0), r);
    d8test::Check(a.size() == 1 && a[0].size() == 3, "a triangle on the axis has three UVs");
    d8test::Check(UvIs(a[0][0], 0.5, 0.5) && UvIs(a[0][1], 0.5, 1.0) && UvIs(a[0][2], 0.5, 1.5), "a face with all corners on the axis gets u = 0.5");
    // a corner at -x whose y is negative zero (the direction of -x seen from the other side): still u = 1.0, not 0
    Mesh nz;
    AddVertex(nz, -2, -0.0, 0);
    AddVertex(nz, -2, 1, 0);
    AddVertex(nz, -1, 1, 1);
    AddTri(nz, 0, 1, 2);
    const auto z = CylinderProjectCornerUVs(nz, Point3d(0, 0, 0), r);
    d8test::Check(UvIs(z[0][0], 1.0, 0.5) && UvIs(z[0][1], 0.5 + std::atan2(1.0, -2.0) / (2 * ON_PI), 0.5) && UvIs(z[0][2], 0.5 + std::atan2(1.0, -1.0) / (2 * ON_PI), 1.0), "a corner at -x with y = -0 gives u = 1.0 (like +0), and its neighbours stay at 0.926 and 0.875");
    // the same corner on the other side of the seam: its neighbours are at 0.125 and 0.0738, so the face is unwrapped to 1.0, 1.125, 1.0738
    Mesh nz2;
    AddVertex(nz2, -2, -0.0, 0);
    AddVertex(nz2, -1, -1, 0);
    AddVertex(nz2, -2, -1, 1);
    AddTri(nz2, 0, 1, 2);
    const auto z2 = CylinderProjectCornerUVs(nz2, Point3d(0, 0, 0), r);
    d8test::Check(UvIs(z2[0][0], 1.0, 0.5) && UvIs(z2[0][1], 1.125, 0.5) && UvIs(z2[0][2], 1.0 + 0.5 + std::atan2(-1.0, -2.0) / (2 * ON_PI), 1.0), "a -x corner with y = -0 and two corners below u = 0.5: the face unwraps to 1.0, 1.125, 1.0738");
    // the first corner is the one below 0.5 that must be raised: (-2,-1) is at u = 0.0738, the others at 1.0 and 0.875
    Mesh first;
    AddVertex(first, -2, -1, 0);
    AddVertex(first, -2, -0.0, 0);
    AddVertex(first, -1, 1, 0);
    AddTri(first, 0, 1, 2);
    const auto f0 = CylinderProjectCornerUVs(first, Point3d(0, 0, 0), r);
    d8test::Check(f0.size() == 1 && f0[0].size() == 3 && UvIs(f0[0][0], 1.0 + 0.5 + std::atan2(-1.0, -2.0) / (2 * ON_PI), 0.5) && UvIs(f0[0][1], 1.0, 0.5) && UvIs(f0[0][2], 0.875, 0.5), "the first corner is the one raised across the seam: 1.0738, 1.0, 0.875");
    // two corners on the axis and one off it: both take that corner's u (0.25 for the -y direction); and a +x corner closer than 1 to the axis is still at 0.5
    Mesh two;
    AddVertex(two, 0, 0, 0);
    AddVertex(two, 0, 0, 1);
    AddVertex(two, 0, -1, 0);
    AddTri(two, 0, 1, 2);
    const auto t2 = CylinderProjectCornerUVs(two, Point3d(0, 0, 0), r);
    d8test::Check(UvIs(t2[0][0], 0.25, 0.5) && UvIs(t2[0][1], 0.25, 1.0) && UvIs(t2[0][2], 0.25, 0.5), "two corners on the axis and one at -y: all three have u = 0.25");
    Mesh near;
    AddVertex(near, 0.5, 0, 0);
    AddVertex(near, 0, 0.5, 0);
    AddVertex(near, 0, 0, 1);
    AddTri(near, 0, 1, 2);
    const auto t3 = CylinderProjectCornerUVs(near, Point3d(0, 0, 0), r);
    d8test::Check(UvIs(t3[0][0], 0.5, 0.5) && UvIs(t3[0][1], 0.75, 0.5) && UvIs(t3[0][2], 0.625, 1.0), "corners at (0.5, 0, 0) and (0, 0.5, 0) are at u = 0.5 and 0.75 (distance from the axis does not matter), the axis corner takes 0.625");
    // a triangle spanning 0, 120 and 240 degrees: u = 0.5, 0.8333, 0.1667 -> 1.1667 after unwrapping
    Mesh tri;
    AddVertex(tri, 1, 0, 0);
    AddVertex(tri, -0.5, std::sqrt(3.0) / 2, 0);
    AddVertex(tri, -0.5, -std::sqrt(3.0) / 2, 0);
    AddTri(tri, 0, 1, 2);
    const auto t = CylinderProjectCornerUVs(tri, Point3d(0, 0, 0), r);
    d8test::Check(t.size() == 1 && t[0].size() == 3, "a triangle has three UVs");
    d8test::Check(UvIs(t[0][0], 0.5, 0.5) && UvIs(t[0][1], 0.5 + 1.0 / 3, 0.5) && UvIs(t[0][2], 0.5 + 2.0 / 3, 0.5), "corners at 0, 120, 240 degrees: u 0.5, 0.8333, 1.1667 (the corner at 240 degrees is raised by one turn)");
  }
  {
    // 64-sided cylinder of radius 3, height 2: panel area = chord * 2 with chord = 2 R sin(pi/64); UV area = (1/64) * (2 / (2 pi P)) for the projection radius P
    const int n = 64;
    const double R = 3.0, H = 2.0;
    Mesh cyl;
    for (int z = 0; z < 2; ++z)
      for (int i = 0; i < n; ++i) AddVertex(cyl, R * std::cos(2 * ON_PI * (i + 0.5) / n), R * std::sin(2 * ON_PI * (i + 0.5) / n), z * H);
    for (int i = 0; i < n; ++i) AddQuad(cyl, i, (i + 1) % n, n + (i + 1) % n, n + i);
    const double chord = 2 * R * std::sin(ON_PI / n), panel = chord * H;
    const auto uv = CylinderProjectCornerUVs(cyl, Point3d(0, 0, 0), R);
    bool all_ok = uv.size() == size_t(n), all_pos = true;
    double worst = 0;
    for (const auto& f : uv) {
      all_ok = all_ok && f.size() == 4;
      const double a = UvArea(f) * (2 * ON_PI * R) * (2 * ON_PI * R);
      worst = std::max(worst, std::abs(a / panel - (ON_PI / n) / std::sin(ON_PI / n)));
      all_pos = all_pos && a > 0;
    }
    d8test::Check(all_ok && all_pos && worst < 2e-4, W("64-sided cylinder: every panel's UV area x (2 pi R)^2 over its area is pi/64 / sin(pi/64) within 2e-4 (worst %.2e)", worst));
    const auto uv2 = CylinderProjectCornerUVs(cyl, Point3d(0, 0, 0), 2 * R);
    const double ratio = UvArea(uv2[10]) / UvArea(uv[10]);
    d8test::Check(std::abs(ratio - 0.5) < 1e-6, W("a projection radius of 2R halves the area (ratio %.6f)", ratio));
  }
  const Point3d bad(std::nan(""), 0, 0);
  d8test::Check(Throws([&] { CylinderProjectCornerUVs(prism, bad, 1.0); }) && Throws([&] { CylinderProjectCornerUVs(prism, Point3d(0, 0, 0), 0.0); }) && Throws([&] { CylinderProjectCornerUVs(prism, Point3d(0, 0, 0), -1.0); }) &&
                    Throws([&] { CylinderProjectCornerUVs(prism, Point3d(0, 0, 0), INFINITY); }),
                "a NaN centre and a radius of 0, -1 or infinity are refused");
}

// Clause list for Cube Projection: (1) each face is projected along the axis of the largest component of its normal; (2) seen from outside, u goes right and v up:
// +x (y, z), -x (-y, z), +y (-x, z), -y (x, z), +z (x, y), -z (-x, y), each as (coordinate - centre) / size + 0.5; so for an outward-wound solid every face gets
// a positive (counter-clockwise) UV area, equal to (face area / size^2); (3) a tie between axes goes to the lowest axis (x before y before z); (4) a zero normal
// counts as +z; (5) triangles and quads; (6) the centre and the size shift and scale the result; (7) a centre that is not finite and a size that is not
// finite and positive are refused.
// Hand values for the box [-1, 1]^3, size 2: the +x face corners (1, y, z) give (y/2 + 0.5, z/2 + 0.5).
D8_EXTRA_TEST(Sq17CubeProjectionUsesTheDominantAxisSeenFromOutside) {
  const Mesh box = QuadBox(-1, -1, -1, 1, 1, 1);  // vertex id = x + 2 y + 4 z, faces: -z, -y, +y, -x, +x, +z (all outward)
  const auto uv = CubeProjectCornerUVs(box, Point3d(0, 0, 0), 2.0);
  d8test::Check(uv.size() == 6, "six faces");
  bool positive = true;
  for (const auto& f : uv) positive = positive && std::abs(UvArea(f) - 1.0) < 1e-9;
  bool four = true;
  for (const auto& f : uv) four = four && f.size() == 4;
  d8test::Check(positive && four, "every outward face gets four UVs forming a counter-clockwise quad of area 1 (a 2 x 2 face over size 2)");
  // face 0 = (0,2,3,1) is -z: corners (-1,-1,-1), (-1,1,-1), (1,1,-1), (1,-1,-1) -> (-x, y)/2 + 0.5 = (1, 0), (1, 1), (0, 1), (0, 0)
  d8test::Check(UvIs(uv[0][0], 1, 0) && UvIs(uv[0][1], 1, 1) && UvIs(uv[0][2], 0, 1) && UvIs(uv[0][3], 0, 0), "-z face: (-x, y): corners (1,0), (1,1), (0,1), (0,0)");
  // face 1 = (0,1,5,4) is -y: corners (-1,-1,-1), (1,-1,-1), (1,-1,1), (-1,-1,1) -> (x, z) -> (0,0), (1,0), (1,1), (0,1)
  d8test::Check(UvIs(uv[1][0], 0, 0) && UvIs(uv[1][1], 1, 0) && UvIs(uv[1][2], 1, 1) && UvIs(uv[1][3], 0, 1), "-y face: (x, z): corners (0,0), (1,0), (1,1), (0,1)");
  // face 2 = (2,6,7,3) is +y: corners (-1,1,-1), (-1,1,1), (1,1,1), (1,1,-1) -> (-x, z) -> (1,0), (1,1), (0,1), (0,0)
  d8test::Check(UvIs(uv[2][0], 1, 0) && UvIs(uv[2][1], 1, 1) && UvIs(uv[2][2], 0, 1) && UvIs(uv[2][3], 0, 0), "+y face: (-x, z): corners (1,0), (1,1), (0,1), (0,0)");
  // face 3 = (0,4,6,2) is -x: corners (-1,-1,-1), (-1,-1,1), (-1,1,1), (-1,1,-1) -> (-y, z) -> (1,0), (1,1), (0,1), (0,0)
  d8test::Check(UvIs(uv[3][0], 1, 0) && UvIs(uv[3][1], 1, 1) && UvIs(uv[3][2], 0, 1) && UvIs(uv[3][3], 0, 0), "-x face: (-y, z): corners (1,0), (1,1), (0,1), (0,0)");
  // face 4 = (1,3,7,5) is +x: corners (1,-1,-1), (1,1,-1), (1,1,1), (1,-1,1) -> (y, z) -> (0,0), (1,0), (1,1), (0,1)
  d8test::Check(UvIs(uv[4][0], 0, 0) && UvIs(uv[4][1], 1, 0) && UvIs(uv[4][2], 1, 1) && UvIs(uv[4][3], 0, 1), "+x face: (y, z): corners (0,0), (1,0), (1,1), (0,1)");
  // face 5 = (4,5,7,6) is +z: corners (-1,-1,1), (1,-1,1), (1,1,1), (-1,1,1) -> (x, y) -> (0,0), (1,0), (1,1), (0,1)
  d8test::Check(UvIs(uv[5][0], 0, 0) && UvIs(uv[5][1], 1, 0) && UvIs(uv[5][2], 1, 1) && UvIs(uv[5][3], 0, 1), "+z face: (x, y): corners (0,0), (1,0), (1,1), (0,1)");
  {
    // centre (1, 2, 3), size 4: the +x face of the box [-1,1]^3 has corners (1, y, z) -> ((y - 2) / 4 + 0.5, (z - 3) / 4 + 0.5): (y,z) = (-1,-1) -> (-0.25, -0.5)
    const auto s = CubeProjectCornerUVs(box, Point3d(1, 2, 3), 4.0);
    d8test::Check(UvIs(s[4][0], -0.25, -0.5) && UvIs(s[4][2], 0.25, 0.0) && std::abs(UvArea(s[4]) - 0.25) < 1e-9, "centre (1,2,3) size 4: +x face corner (-1,-1) -> (-0.25,-0.5), corner (1,1) -> (0.25, 0), area 4/16");
  }
  bool a_size_ok = true;
  {
    // ties go to the lowest axis, a zero normal to +z; one triangle per case, wound counter-clockwise seen along the stated normal
    const auto first = [&](const Mesh& m) {
      const auto r = CubeProjectCornerUVs(m, Point3d(0, 0, 0), 1.0)[0];
      a_size_ok = a_size_ok && r.size() == 3;
      return r;
    };
    Mesh xy;  // normal (1, 1, 0): x and y tie -> x: u = y, v = z
    AddVertex(xy, 1, 0, 0);
    AddVertex(xy, 0, 1, 0);
    AddVertex(xy, 1, 0, 1);
    AddTri(xy, 0, 1, 2);
    const auto a = first(xy);
    d8test::Check(UvIs(a[0], 0.5, 0.5) && UvIs(a[1], 1.5, 0.5) && UvIs(a[2], 0.5, 1.5), "normal (1,1,0): tie of x and y goes to x, uv = (y, z)");
    Mesh yz;  // normal (0, 1, 1): y and z tie -> y: u = -x, v = z. corners (0,1,0), (0,0,1), (1,1,0)?  cross((0,-1,1),(1,0,0)) = (0,1,1)
    AddVertex(yz, 0, 1, 0);
    AddVertex(yz, 0, 0, 1);
    AddVertex(yz, 1, 1, 0);
    AddTri(yz, 0, 1, 2);
    const auto b = first(yz);
    d8test::Check(UvIs(b[0], 0.5, 0.5) && UvIs(b[1], 0.5, 1.5) && UvIs(b[2], -0.5, 0.5), "normal (0,1,1): tie of y and z goes to y, uv = (-x, z)");
    Mesh all;  // normal (1,1,1): corners (1,0,0), (0,1,0), (0,0,1): cross((-1,1,0),(-1,0,1)) = (1,1,1)
    AddVertex(all, 1, 0, 0);
    AddVertex(all, 0, 1, 0);
    AddVertex(all, 0, 0, 1);
    AddTri(all, 0, 1, 2);
    const auto c = first(all);
    d8test::Check(UvIs(c[0], 0.5, 0.5) && UvIs(c[1], 1.5, 0.5) && UvIs(c[2], 0.5, 1.5), "normal (1,1,1): a three-way tie goes to x, uv = (y, z)");
    Mesh neg;  // normal (-1, -1, 0): tie -> x, negative side: u = -y
    AddVertex(neg, 1, 0, 0);
    AddVertex(neg, 1, 0, 1);
    AddVertex(neg, 0, 1, 0);
    AddTri(neg, 0, 1, 2);
    const auto d = first(neg);
    d8test::Check(UvIs(d[0], 0.5, 0.5) && UvIs(d[1], 0.5, 1.5) && UvIs(d[2], -0.5, 0.5), "normal (-1,-1,0): tie goes to x, on the negative side u = -y");
    Mesh line;  // zero normal: three collinear points -> +z: uv = (x, y)
    AddVertex(line, 0, 0, 0);
    AddVertex(line, 1, 2, 0);
    AddVertex(line, 2, 4, 0);
    AddTri(line, 0, 1, 2);
    const auto e = first(line);
    d8test::Check(UvIs(e[0], 0.5, 0.5) && UvIs(e[1], 1.5, 2.5) && UvIs(e[2], 2.5, 4.5), "a zero normal counts as +z: uv = (x, y)");
    Mesh slope;  // normal (0.1, 0.2, 5): clear +z winner even though x and y are non-zero
    AddVertex(slope, 0, 0, 0);
    AddVertex(slope, 10, 0, 1);
    AddVertex(slope, 0, 10, 2);
    AddTri(slope, 0, 1, 2);  // cross((10,0,1),(0,10,2)) = (-10, -20, 100)
    const auto f = first(slope);
    d8test::Check(UvIs(f[1], 10.5, 0.5) && UvIs(f[2], 0.5, 10.5), "normal (-10,-20,100): +z wins, uv = (x, y)");
    Mesh down;  // normal (0,0,-1): -z: u = -x
    AddVertex(down, 0, 0, 0);
    AddVertex(down, 0, 1, 0);
    AddVertex(down, 1, 0, 0);
    AddTri(down, 0, 1, 2);
    const auto g = first(down);
    d8test::Check(UvIs(g[1], 0.5, 1.5) && UvIs(g[2], -0.5, 0.5), "normal (0,0,-1): u = -x, v = y");
    Mesh majory;  // normal (0, -5, 1): -y wins: u = x
    AddVertex(majory, 0, 0, 0);
    AddVertex(majory, 1, 0, 0);
    AddVertex(majory, 0, 1, 5);
    AddTri(majory, 0, 1, 2);  // cross((1,0,0),(0,1,5)) = (0*5-0*1, 0*0-1*5, 1) = (0,-5,1)
    const auto h = first(majory);
    d8test::Check(UvIs(h[1], 1.5, 0.5) && UvIs(h[2], 0.5, 5.5), "normal (0,-5,1): -y wins, uv = (x, z)");
  }
  d8test::Check(a_size_ok, "each triangle of the tie cases has three UVs");
  d8test::Check(Throws([&] { CubeProjectCornerUVs(box, Point3d(0, std::nan(""), 0), 1.0); }) && Throws([&] { CubeProjectCornerUVs(box, Point3d(0, 0, 0), 0.0); }) && Throws([&] { CubeProjectCornerUVs(box, Point3d(0, 0, 0), -2.0); }) &&
                    Throws([&] { CubeProjectCornerUVs(box, Point3d(0, 0, 0), INFINITY); }),
                "a NaN centre and a size of 0, -2 or infinity are refused");
}

// Clause list for Space Edge Loops Evenly: (1) an open chain keeps its end vertices and puts vertex i at arc length i / (n - 1) of the total along the polyline
// through the vertices (x = 0, 1, 3, 6 gives 0, 2, 4, 6; a bent chain is followed round its corner); (2) a closed loop keeps vertex 0 and puts vertex i at i / n of the
// perimeter, the closing segment included; (3) the factor blends from the old position (0) to the even one (1): 0.5 is half way, 0 changes nothing; (4) the loop
// is given in loop order, whatever the vertex numbers; (5) vertices outside the loop and all faces are unchanged; (6) a loop of fewer than 3 vertices or of zero
// length is unchanged; an already even chain stays; (7) a repeated index, an index out of range and a factor outside [0, 1] are refused.
// Hand values: bent chain (0,0), (1,0), (1,3), (4,3): lengths 1, 3, 3, total 7, targets 0, 7/3, 14/3, 7 -> vertex 1 at (1, 4/3), vertex 2 at (1 + 2/3, 3).
// Closed loop (0,0), (1,0), (4,0), (4,2), (0,2): perimeter 4 + 2 + 4 + 2 = 12, spacing 2.4: (2.4, 0), (4, 0.8), (2.8, 2), (0.4, 2).
D8_EXTRA_TEST(Sq17SpaceEdgeLoopEvenlyFollowsArcLength) {
  const auto at = [](const Mesh& m, int v) { return Point3d(m.raw().m_V[v]); };
  const auto near = [&](const Mesh& m, int v, double x, double y, double z) { return std::abs(at(m, v).x - x) <= 1e-5 && std::abs(at(m, v).y - y) <= 1e-5 && std::abs(at(m, v).z - z) <= 1e-5; };
  // vertex ids deliberately not in loop order: loop = {7, 2, 5, 0}
  Mesh m;
  for (int i = 0; i < 9; ++i) AddVertex(m, 100 + i, 0, 5);  // fillers 0..8, then move the chain vertices into place
  m.raw().m_V[7] = ON_3fPoint(0, 0, 0);
  m.raw().m_V[2] = ON_3fPoint(1, 0, 0);
  m.raw().m_V[5] = ON_3fPoint(3, 0, 0);
  m.raw().m_V[0] = ON_3fPoint(6, 0, 0);
  AddQuad(m, 7, 2, 1, 3);
  AddTri(m, 5, 0, 8);
  const std::vector<int> loop = {7, 2, 5, 0};
  {
    const Mesh r = SpaceEdgeLoopEvenly(m, loop, false);
    d8test::Check(near(r, 7, 0, 0, 0) && near(r, 2, 2, 0, 0) && near(r, 5, 4, 0, 0) && near(r, 0, 6, 0, 0), "chain x = 0, 1, 3, 6 becomes 0, 2, 4, 6 and the ends stay");
    bool others = r.raw().m_V.Count() == 9, faces = r.raw().m_F.Count() == 2;
    for (int v : {1, 3, 4, 6, 8}) others = others && near(r, v, 100 + v, 0, 5);
    for (int f = 0; f < 2; ++f)
      for (int k = 0; k < 4; ++k) faces = faces && r.raw().m_F[f].vi[k] == m.raw().m_F[f].vi[k];
    d8test::Check(others && faces, "vertices outside the loop and the faces are unchanged");
    d8test::Check(near(m, 2, 1, 0, 0) && near(m, 5, 3, 0, 0), "the input mesh is not modified");
    const Mesh h = SpaceEdgeLoopEvenly(m, loop, false, 0.5);
    d8test::Check(near(h, 2, 1.5, 0, 0) && near(h, 5, 3.5, 0, 0) && near(h, 0, 6, 0, 0), "factor 0.5 moves half way: 1 -> 1.5 and 3 -> 3.5");
    const Mesh z = SpaceEdgeLoopEvenly(m, loop, false, 0.0);
    d8test::Check(near(z, 2, 1, 0, 0) && near(z, 5, 3, 0, 0), "factor 0 changes nothing");
    const Mesh again = SpaceEdgeLoopEvenly(r, loop, false);
    d8test::Check(near(again, 2, 2, 0, 0) && near(again, 5, 4, 0, 0), "an already even chain stays");
    const Mesh rev = SpaceEdgeLoopEvenly(m, {0, 5, 2, 7}, false);
    d8test::Check(near(rev, 5, 4, 0, 0) && near(rev, 2, 2, 0, 0), "the reversed chain gives the same positions");
  }
  {
    // a long first segment: (0,0), (5,0), (5,1), (5,2): total 7, spacing 7/3, so both interior targets (7/3 and 14/3) lie in the first segment, on the x axis
    Mesh L;
    AddVertex(L, 0, 0, 0);
    AddVertex(L, 5, 0, 0);
    AddVertex(L, 5, 1, 0);
    AddVertex(L, 5, 2, 0);
    const Mesh r = SpaceEdgeLoopEvenly(L, {0, 1, 2, 3}, false);
    d8test::Check(near(r, 0, 0, 0, 0) && near(r, 1, 7.0 / 3, 0, 0) && near(r, 2, 14.0 / 3, 0, 0) && near(r, 3, 5, 2, 0), "chain (0,0), (5,0), (5,1), (5,2): the interior vertices go to (7/3, 0) and (14/3, 0), inside the long first segment");
  }
  {
    Mesh b;
    AddVertex(b, 0, 0, 0);
    AddVertex(b, 1, 0, 0);
    AddVertex(b, 1, 3, 0);
    AddVertex(b, 4, 3, 0);
    const Mesh r = SpaceEdgeLoopEvenly(b, {0, 1, 2, 3}, false);
    d8test::Check(near(r, 1, 1, 4.0 / 3, 0) && near(r, 2, 1 + 2.0 / 3, 3, 0) && near(r, 0, 0, 0, 0) && near(r, 3, 4, 3, 0), "bent chain: vertex 1 at (1, 4/3), vertex 2 at (5/3, 3) following the corner");
  }
  {
    Mesh c;
    AddVertex(c, 0, 0, 0);
    AddVertex(c, 1, 0, 0);
    AddVertex(c, 4, 0, 0);
    AddVertex(c, 4, 2, 0);
    AddVertex(c, 0, 2, 0);
    const Mesh r = SpaceEdgeLoopEvenly(c, {0, 1, 2, 3, 4}, true);
    d8test::Check(near(r, 0, 0, 0, 0) && near(r, 1, 2.4, 0, 0) && near(r, 2, 4, 0.8, 0) && near(r, 3, 2.8, 2, 0) && near(r, 4, 0.4, 2, 0), "closed loop of perimeter 12: vertices at arc 2.4 steps (2.4,0), (4,0.8), (2.8,2), (0.4,2)");
    const Mesh o = SpaceEdgeLoopEvenly(c, {0, 1, 2, 3, 4}, false);
    // the same five points read as an open chain: length 4 + 2 + 4 = 10, spacing 2.5: (2.5, 0), (4, 1), (2.5, 2) and the end (0, 2) stays
    d8test::Check(near(o, 0, 0, 0, 0) && near(o, 1, 2.5, 0, 0) && near(o, 2, 4, 1, 0) && near(o, 3, 2.5, 2, 0) && near(o, 4, 0, 2, 0), "the same five points as an open chain (no closing segment): (2.5,0), (4,1), (2.5,2), ends fixed");
    Mesh tri;
    AddVertex(tri, 0, 0, 0);
    AddVertex(tri, 2, 0, 0);
    AddVertex(tri, 1, std::sqrt(3.0), 0);
    const Mesh t = SpaceEdgeLoopEvenly(tri, {0, 1, 2}, true);
    d8test::Check(near(t, 1, 2, 0, 0) && near(t, 2, 1, std::sqrt(3.0), 0), "an equilateral triangle is already even and stays");
    Mesh sk;
    AddVertex(sk, 0, 0, 0);
    AddVertex(sk, 1, 0, 0);
    AddVertex(sk, 3, 0, 0);
    const Mesh s = SpaceEdgeLoopEvenly(sk, {0, 1, 2}, false);
    d8test::Check(near(s, 1, 1.5, 0, 0), "three vertices: the middle one goes to the middle of the arc (1.5)");
    const Mesh two = SpaceEdgeLoopEvenly(sk, {0, 1}, false);
    const Mesh one = SpaceEdgeLoopEvenly(sk, {2}, true);
    d8test::Check(near(two, 1, 1, 0, 0) && near(one, 2, 3, 0, 0), "fewer than 3 vertices: unchanged");
    Mesh same;
    for (int i = 0; i < 4; ++i) AddVertex(same, 2, 2, 2);
    const Mesh z = SpaceEdgeLoopEvenly(same, {0, 1, 2, 3}, false);
    d8test::Check(near(z, 1, 2, 2, 2) && near(z, 3, 2, 2, 2), "a loop of zero length is unchanged");
    d8test::Check(Throws([&] { SpaceEdgeLoopEvenly(sk, {0, 1, 1}, false); }) && Throws([&] { SpaceEdgeLoopEvenly(sk, {0, 1, 3}, false); }) && Throws([&] { SpaceEdgeLoopEvenly(sk, {0, -1, 2}, false); }) &&
                      Throws([&] { SpaceEdgeLoopEvenly(sk, {0, 1, 2}, false, -0.1); }) && Throws([&] { SpaceEdgeLoopEvenly(sk, {0, 1, 2}, false, 1.1); }) && Throws([&] { SpaceEdgeLoopEvenly(sk, {0, 1, 2}, false, std::nan("")); }),
                  "a repeated index, indices 3 and -1, and factors -0.1, 1.1 and NaN are refused");
    d8test::Check(!Throws([&] { SpaceEdgeLoopEvenly(sk, {0, 1, 2}, false, 1.0); }) && !Throws([&] { SpaceEdgeLoopEvenly(sk, {0, 1, 2}, false, 0.0); }), "factors 0 and 1 are accepted");
  }
}
