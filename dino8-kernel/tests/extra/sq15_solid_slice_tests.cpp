// SQ15 mesh squad: slicing a solid with a plane or a planar sheet (D8-AUTOCAD-SOLID3D-0151, narrowed to the two closed halves of a solid cut by a plane or by a sheet).
//
// Oracles (hand derived, with no use of the code under test):
//  * box 4 x 3 x 2 cut by the plane z = 0.5: halves 4 x 3 x 1.5 = 18 above and 4 x 3 x 0.5 = 6 below, each again a box of 6 faces, 8 vertices;
//  * the same box cut by the plane through its centre (2, 1.5, 1) with normal (1, 1, 1): the box is centrally symmetric about that point, so each half has
//    volume 12;
//  * the corner plane x + y + z = 1 cuts off the tetrahedron of vertices (0,0,0), (1,0,0), (0,1,0), (0,0,1): volume 1/6, 4 faces, 4 vertices, and what stays is 24 - 1/6;
//  * a plane that does not meet the solid leaves one empty half and the whole solid in the other;
//  * a flat sheet at z = 0.5 larger than the box (as a cutter) gives the same two halves as the plane;
//  * a cylinder of radius 1.5 and height 4 cut by the plane z = 1 splits into pi r^2 x 3 and pi r^2 x 1.
// Volumes are summed from the faces' own polygons (divergence theorem, written here); closedness is ON_Brep::IsSolid() and IsValid().
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/boolean_general.h"
#include "dino8/kernel/brep.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

const char* W(const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) {
  static char buf[8][300];
  static int slot = 0;
  slot = (slot + 1) % 8;
  std::snprintf(buf[slot], sizeof buf[slot], fmt, a, b, c, d);
  return buf[slot];
}

double PolyVolume(const Brep& b) {
  double v = 0;
  for (const auto& f : b.PlanarFaces()) {
    for (size_t i = 1; i + 1 < f.loop.size(); ++i) {
      const Point3d &p = f.loop[0], &q = f.loop[i], &r = f.loop[i + 1];
      v += (p.x * (q.y * r.z - q.z * r.y) - p.y * (q.x * r.z - q.z * r.x) + p.z * (q.x * r.y - q.y * r.x)) / 6.0;
    }
  }
  return v;
}

bool Closed(const Brep& b) { return b.raw().IsValid() && b.raw().IsSolid(); }

// Every vertex on the requested side of {p : n . p = off}.
bool OnSide(const Brep& b, Vector3d n, double off, bool plus, double tol) {
  n.Unitize();
  for (int i = 0; i < b.raw().m_V.Count(); ++i) {
    const double d = n * Vector3d(b.raw().m_V[i].point) - off;
    if (plus ? d < -tol : d > tol) return false;
  }
  return true;
}

template <typename F>
bool ThrowsWith(F&& f, const char* what) {
  try {
    f();
  } catch (const std::exception& e) {
    return std::string(e.what()).find(what) != std::string::npos;
  }
  return false;
}

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

constexpr double kPi = 3.14159265358979323846;

}  // namespace

// Clause list: (1) a plane across a box gives two closed solids of the closed-form volumes 18 (side the normal points to, first) and 6, 6 faces and 8 vertices
// each, each on its own side; (2) reversing the normal (and offset) swaps the halves; (3) the plane through the centre with an oblique normal halves the volume
// (12 and 12) with both halves closed and on their sides; (4) a corner plane cuts off the tetrahedron of volume 1/6 with 4 faces and 4 vertices, the rest is 24 - 1/6; (5) a
// plane that misses the solid leaves one empty half and the whole solid (volume 24); (6) a planar sheet larger than the box as the cutter gives the two halves
// 18 and 6 (the positive side first when the sheet's normal points up); (7) a cylinder cut across by z = 1 gives pi r^2 x 3 and pi r^2 x 1 (1e-3 relative) with both
// halves closed; (8) a normal of any length is unitized (0, 0, 2 with offset 0.5 is z = 0.5) and a box away from the origin is cut by the plane x = 11 into 18 and 6, and two parallel cuts give three slabs 6, 12, 6; (9) a zero plane normal, a non-positive tolerance and an empty solid are refused.
D8_EXTRA_TEST(Sq15SliceCutsASolidIntoTwoClosedHalvesOnEitherSide) {
  const Brep box = Brep::BoxWelded(0, 0, 0, 4, 3, 2);
  d8test::Check(std::abs(PolyVolume(box) - 24.0) < 1e-12 && Closed(box), "fixture: the 4 x 3 x 2 box has volume 24 and is a closed solid");
  {
    const auto h = dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, 1), 0.5);
    d8test::Check(Closed(h.first) && Closed(h.second), "plane z = 0.5: both halves are valid closed solids");
    d8test::Check(std::abs(PolyVolume(h.first) - 18.0) < 1e-9 && std::abs(PolyVolume(h.second) - 6.0) < 1e-9, W("plane z = 0.5: volumes 18 (above) and 6 (below) (got %.6f and %.6f)", PolyVolume(h.first), PolyVolume(h.second)));
    d8test::Check(h.first.FaceCount() == 6 && h.second.FaceCount() == 6 && h.first.raw().m_V.Count() == 8 && h.second.raw().m_V.Count() == 8, "plane z = 0.5: each half is a box again (6 faces, 8 vertices)");
    d8test::Check(OnSide(h.first, Vector3d(0, 0, 1), 0.5, true, 1e-9) && OnSide(h.second, Vector3d(0, 0, 1), 0.5, false, 1e-9), "plane z = 0.5: the first half lies above the plane, the second below");
    const auto r = dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, -1), -0.5);
    d8test::Check(std::abs(PolyVolume(r.first) - 6.0) < 1e-9 && std::abs(PolyVolume(r.second) - 18.0) < 1e-9, "reversed normal and offset: the halves swap (6 first, then 18)");
  }
  {
    const Vector3d n(1, 1, 1);
    const double off = (n * Vector3d(2, 1.5, 1)) / n.Length();
    const auto h = dino8::kernel::SplitBrepByPlane(box, n, off);
    d8test::Check(Closed(h.first) && Closed(h.second) && std::abs(PolyVolume(h.first) - 12.0) < 1e-6 && std::abs(PolyVolume(h.second) - 12.0) < 1e-6,
                  W("oblique plane through the centre: two closed halves of volume 12 (got %.6f and %.6f)", PolyVolume(h.first), PolyVolume(h.second)));
    d8test::Check(OnSide(h.first, n, off, true, 1e-6) && OnSide(h.second, n, off, false, 1e-6), "oblique plane through the centre: each half on its own side");
  }
  {
    const Vector3d n(1, 1, 1);
    const double off = 1.0 / std::sqrt(3.0);
    const auto h = dino8::kernel::SplitBrepByPlane(box, n, off);
    d8test::Check(std::abs(PolyVolume(h.second) - 1.0 / 6.0) < 1e-9 && std::abs(PolyVolume(h.first) - (24.0 - 1.0 / 6.0)) < 1e-9, W("corner plane x + y + z = 1: tetrahedron 1/6 and the rest 24 - 1/6 (got %.9f)", PolyVolume(h.second)));
    d8test::Check(h.second.FaceCount() == 4 && h.second.raw().m_V.Count() == 4 && Closed(h.second) && Closed(h.first), "corner plane: the cut-off piece is a closed tetrahedron (4 faces, 4 vertices)");
  }
  {
    const auto h = dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, 1), 5.0);
    d8test::Check(h.first.FaceCount() == 0 && std::abs(PolyVolume(h.second) - 24.0) < 1e-9, "plane z = 5 misses the box: the half above is empty, the half below is the whole solid");
    const auto g = dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, 1), -3.0);
    d8test::Check(g.second.FaceCount() == 0 && std::abs(PolyVolume(g.first) - 24.0) < 1e-9, "plane z = -3 misses the box: the half below is empty, the half above is the whole solid");
  }
  {
    // a normal of any length gives the same plane (the offset is a distance along the unit normal): (0, 0, 2) with offset 0.5 is z = 0.5.
    const auto h = dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, 2), 0.5);
    d8test::Check(std::abs(PolyVolume(h.first) - 18.0) < 1e-9 && std::abs(PolyVolume(h.second) - 6.0) < 1e-9, "a normal (0, 0, 2) with offset 0.5 is the plane z = 0.5: 18 and 6");
    // a box away from the origin: [10, 14] x [20, 23] x [30, 32] cut by x = 11 gives 3 x 3 x 2 = 18 above and 1 x 3 x 2 = 6 below.
    const Brep far = Brep::BoxWelded(10, 20, 30, 14, 23, 32);
    const auto g = dino8::kernel::SplitBrepByPlane(far, Vector3d(1, 0, 0), 11.0);
    d8test::Check(std::abs(PolyVolume(g.first) - 18.0) < 1e-9 && std::abs(PolyVolume(g.second) - 6.0) < 1e-9 && Closed(g.first) && Closed(g.second), "box [10,14] x [20,23] x [30,32] cut by x = 11: 18 on the +x side and 6 on the other");
    // a long solid: the cutting tool has to engulf all of it, however far it reaches from the plane: [0, 100] x [0, 1] x [0, 1] cut by z = 0.5 gives two halves of 50, and cut by x = 90 gives
    // 90 and 10 (the plane is far from the origin and from one end).
    const Brep rod = Brep::BoxWelded(0, 0, 0, 100, 1, 1);
    const auto r1 = dino8::kernel::SplitBrepByPlane(rod, Vector3d(0, 0, 1), 0.5);
    const auto r2 = dino8::kernel::SplitBrepByPlane(rod, Vector3d(1, 0, 0), 90.0);
    d8test::Check(std::abs(PolyVolume(r1.first) - 50.0) < 1e-9 && std::abs(PolyVolume(r1.second) - 50.0) < 1e-9 && std::abs(PolyVolume(r2.first) - 10.0) < 1e-9 && std::abs(PolyVolume(r2.second) - 90.0) < 1e-9 && Closed(r1.first) && Closed(r2.second),
                  "a rod [0,100] x [0,1] x [0,1]: z = 0.5 gives 50 and 50, x = 90 gives 10 (the +x side) and 90 (the tool must reach the far end)");
    // the same along y and z: [0, 1] x [0, 100] x [0, 1] cut by y = 20 and [0, 1] x [0, 1] x [0, 100] cut by z = 10.
    const Brep rod_y = Brep::BoxWelded(0, 0, 0, 1, 100, 1), rod_z = Brep::BoxWelded(0, 0, 0, 1, 1, 100);
    const auto r3 = dino8::kernel::SplitBrepByPlane(rod_y, Vector3d(0, 1, 0), 20.0);
    const auto r4 = dino8::kernel::SplitBrepByPlane(rod_z, Vector3d(0, 0, 1), 10.0);
    d8test::Check(std::abs(PolyVolume(r3.first) - 80.0) < 1e-9 && std::abs(PolyVolume(r3.second) - 20.0) < 1e-9 && std::abs(PolyVolume(r4.first) - 90.0) < 1e-9 && std::abs(PolyVolume(r4.second) - 10.0) < 1e-9,
                  "rods along y and z: y = 20 gives 80 and 20, z = 10 gives 90 and 10");
    // the planar route and the general route agree on the same cut of a box (the general engine is reached through a cylinder only; here the two halves of a box by two parallel planes add up).
    const auto top = dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, 1), 1.5);
    const auto bottom = dino8::kernel::SplitBrepByPlane(top.second, Vector3d(0, 0, 1), 0.5);
    d8test::Check(std::abs(PolyVolume(top.first) - 6.0) < 1e-9 && std::abs(PolyVolume(bottom.first) - 12.0) < 1e-9 && std::abs(PolyVolume(bottom.second) - 6.0) < 1e-9,
                  "two parallel cuts z = 1.5 then z = 0.5 give the slabs 6 (top), 12 (middle) and 6 (bottom)");
  }
  {
    // the exact planar entry point itself (SplitByPlane): a normal of any length is a direction, the offset a distance along it; a zero normal and an empty solid are refused.
    const auto h = dino8::kernel::SplitByPlane(box, Vector3d(0, 0, 2), 0.5);
    d8test::Check(Closed(h.first) && Closed(h.second) && std::abs(PolyVolume(h.first) - 18.0) < 1e-9 && std::abs(PolyVolume(h.second) - 6.0) < 1e-9, "SplitByPlane with the normal (0, 0, 2) and offset 0.5: the plane z = 0.5, halves 18 and 6");
    const auto g = dino8::kernel::SplitByPlane(box, Vector3d(0, 0, -3), -1.5);
    d8test::Check(std::abs(PolyVolume(g.first) - 18.0) < 1e-9 && std::abs(PolyVolume(g.second) - 6.0) < 1e-9, "SplitByPlane with the normal (0, 0, -3) and offset -1.5: the plane z = 1.5, the first half is the one below it (the side the normal points to): 18, then 6");
    d8test::Check(ThrowsWith([&] { dino8::kernel::SplitByPlane(box, Vector3d(0, 0, 0), 0.0); }, "nonzero") && ThrowsWith([&] { dino8::kernel::SplitByPlane(Brep(), Vector3d(0, 0, 1), 0.5); }, "no faces"), "SplitByPlane refuses a zero normal and an empty solid, naming the reason");
  }
  {
    // sheet z = 0.5 over [-1, 5] x [-1, 4]; control grid index u * 2 + v, normal Su x Sv = +z.
    std::vector<Point3d> g = {Point3d(-1, -1, 0.5), Point3d(-1, 4, 0.5), Point3d(5, -1, 0.5), Point3d(5, 4, 0.5)};
    const Brep sheet = Brep::FromSurface(NurbsSurface::FromControlGrid(g, 2, 2, 1, 1));
    const auto h = dino8::kernel::SplitBySheet(box, sheet);
    d8test::Check(Closed(h.first) && Closed(h.second) && std::abs(PolyVolume(h.first) - 18.0) < 1e-6 && std::abs(PolyVolume(h.second) - 6.0) < 1e-6,
                  W("sheet z = 0.5 as the cutter: closed halves of 18 (positive side) and 6 (got %.6f and %.6f)", PolyVolume(h.first), PolyVolume(h.second)));
  }
  {
    const double r = 1.5, hgt = 4.0;
    const Brep cyl = Brep::CylinderWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), r, hgt);
    const auto h = dino8::kernel::SplitBrepByPlane(cyl, Vector3d(0, 0, 1), 1.0);
    const double vu = h.first.VolumeOfSealedSolid(), vl = h.second.VolumeOfSealedSolid();
    d8test::Check(std::abs(vu - kPi * r * r * 3.0) < 1e-3 * kPi * r * r * 3.0 && std::abs(vl - kPi * r * r * 1.0) < 1e-3 * kPi * r * r, W("cylinder cut by z = 1: pi r^2 x 3 = %.5f above (got %.5f) and pi r^2 below", kPi * r * r * 3.0, vu));
    d8test::Check(Closed(h.first) && Closed(h.second), "cylinder cut by z = 1: both halves are valid closed solids");
  }
  {
    d8test::Check(Throws([&] { dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, 0), 0.0); }) && Throws([&] { dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, 1), 0.5, 0.0); }) &&
                      Throws([&] { dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 0, 1), 0.5, -1.0); }) && Throws([&] { dino8::kernel::SplitBrepByPlane(Brep(), Vector3d(0, 0, 1), 0.5); }),
                  "a zero normal, a non-positive tolerance and an empty solid are refused");
  }
}
