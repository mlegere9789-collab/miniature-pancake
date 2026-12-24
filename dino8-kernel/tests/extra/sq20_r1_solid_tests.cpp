// SQ20 repair squad r1: added assertions for the solid slicing row put on QC hold by the mutation gate (D8-AUTOCAD-SOLID3D-0151, dino8-kernel/src/boolean.cpp).
// Volumes are summed from the faces' own polygons by the divergence theorem written here; the expectations are box volumes worked out by hand.
#include <cmath>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/brep.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Brep;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

double Volume20(const Brep& b) {
  double v = 0;
  for (const auto& f : b.PlanarFaces()) {
    for (size_t i = 1; i + 1 < f.loop.size(); ++i) {
      const Point3d &p = f.loop[0], &q = f.loop[i], &r = f.loop[i + 1];
      v += (p.x * (q.y * r.z - q.z * r.y) - p.y * (q.x * r.z - q.z * r.x) + p.z * (q.x * r.y - q.y * r.x)) / 6.0;
    }
  }
  return v;
}
}  // namespace

// D8-AUTOCAD-SOLID3D-0151 (welded box rods; the plain Brep::Box rod is reported separately as a defect): a long rod cut by a plane gives two closed halves of the exact volumes whichever end of the rod is far from the plane. The rod
// x in [0,2], y in [-100,1], z in [0,2] (volume 2 x 101 x 2 = 404) is cut by the plane z = 1 (normal (0,0,1), offset 1): the halves are 2 x 101 x 1 = 202 each; its
// mirror image y in [-1,100] likewise; a rod along x with its far end at the lowest x, x in [-100,1], y in [0,2], z in [0,2], cut by y = 1, gives 202 and 202; and a rod
// along z, z in [-100,1], cut by x = 1, gives 202 and 202. The far end lies about 100 away from the point of the plane nearest the origin, so a cutting tool that only
// reaches a few units sideways leaves part of the rod uncut and the volumes differ.
D8_EXTRA_TEST(Sq20R1SliceOfALongRodWithItsFarEndAtTheLowestCoordinate) {
  struct Case { double b[6]; Vector3d n; double off; };
  const Case cases[] = {
      {{0, -100, 0, 2, 1, 2}, Vector3d(0, 0, 1), 1.0},
      {{0, -1, 0, 2, 100, 2}, Vector3d(0, 0, 1), 1.0},
      {{-100, 0, 0, 1, 2, 2}, Vector3d(0, 1, 0), 1.0},
      {{0, 0, -100, 2, 2, 1}, Vector3d(1, 0, 0), 1.0},
  };
  for (const Case& c : cases) {
    const Brep rod = Brep::BoxWelded(c.b[0], c.b[1], c.b[2], c.b[3], c.b[4], c.b[5]);
    const auto h = dino8::kernel::SplitByPlane(rod, c.n, c.off);
    const double v1 = Volume20(h.first), v2 = Volume20(h.second);
    d8test::Check(std::abs(v1 - 202.0) < 1e-6 && std::abs(v2 - 202.0) < 1e-6, "a long rod cut at its middle plane gives two halves of volume 202 each");
  }
}

// D8-AUTOCAD-SOLID3D-0151 defect regression: a plain Brep::Box (six untrimmed faces, no vertices or edges, so openNURBS reports no usable bounding box for it) must be
// split like the welded box. The rod x in [0,2], y in [-20,1], z in [0,2] has volume 2 x 21 x 2 = 84; the plane z = 1 leaves 2 x 21 x 1 = 42 on each side (the cutting tool
// used to be sized from a degenerate box and clipped the rod at y = -14.47, giving 30.94 and 53.06); a rod 2 x 101 x 2 gives 202 and 202, and the plane y = -9.5 through the
// 2 x 21 x 2 rod gives 2 x 10.5 x 2 = 42 (below, y < -9.5) and 2 x 10.5 x 2 = 42 (above).
D8_EXTRA_TEST(Sq20R1SliceOfALongPlainBoxRodReachesItsFarEnd) {
  struct Case { double b[6]; Vector3d n; double off; double half; };
  const Case cases[] = {
      {{0, -20, 0, 2, 1, 2}, Vector3d(0, 0, 1), 1.0, 42.0},
      {{0, -100, 0, 2, 1, 2}, Vector3d(0, 0, 1), 1.0, 202.0},
      {{0, -20, 0, 2, 1, 2}, Vector3d(0, 1, 0), -9.5, 42.0},
      {{-100, 0, 0, 1, 2, 2}, Vector3d(0, 1, 0), 1.0, 202.0},
  };
  for (const Case& c : cases) {
    const Brep rod = Brep::Box(c.b[0], c.b[1], c.b[2], c.b[3], c.b[4], c.b[5]);
    const auto h = dino8::kernel::SplitByPlane(rod, c.n, c.off);
    d8test::Check(std::abs(Volume20(h.first) - c.half) < 1e-6 && std::abs(Volume20(h.second) - c.half) < 1e-6, "a long rod made by Brep::Box cut at its middle plane gives two equal halves");
  }
}
