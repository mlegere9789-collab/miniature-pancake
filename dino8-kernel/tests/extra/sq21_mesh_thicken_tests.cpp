// SQ21 mesh squad: thickening a sheet into a solid, on the mesh (Mesh::Thicken) and on the B-rep (Brep::Thicken).
//
// Rows: D8-GH-CENSUS-0228 (give a mesh a thickness) and D8-AUTOCAD-SOLID3D-0023 (turn a surface into a solid of a given thickness).
//
// Oracles (all worked out here before the code was run, nothing is read back from the code under test):
//  * A flat n x n sheet of pitch p lies in the plane z = 0 and faces +z. Thickened by d > 0 it becomes the slab 0 <= z <= d: volume A d,
//    surface area 2 A + P d (A = sheet area, P = total boundary length), and the counts of a closed prism over the sheet: V' = 2 V,
//    F' = 2 F + B, E' = 2 E + B (B = number of boundary edges = boundary vertices), Euler characteristic 2 for a disc, 0 for an annulus.
//    n = 4, p = 0.5: A = 4, P = 8, V = 25, F = 16, E = 40, B = 16.  d = 0.3: volume 1.2, area 8 + 2.4 = 10.4, V' = 50, F' = 48, E' = 96.
//    The same sheet with its centre quad removed: A = 3.75, P = 8 + 2 = 10, V = 25, F = 15, E = 40, B = 20: volume 1.125, area 7.5 + 3 = 10.5,
//    V' = 50, F' = 50, E' = 100, Euler characteristic 0 (a ring).
//  * A flat 3 x 4 B-rep sheet (a rectangle, normal +z) thickened by t gives a box 3 x 4 x |t|: volume 12 |t|, on 0 <= z <= t for t > 0 and
//    t <= z <= 0 for t < 0.
//  * The wall of a right circular cylinder (radius r, height h, outward normal) thickened by t is the shell between radius r and r + t, so its
//    volume is pi h ((r + t)^2 - r^2): r = 2, h = 5, t = 0.5: pi 5 (6.25 - 4) = 11.25 pi = 35.34292;  t = -0.5: pi 5 (4 - 2.25) = 8.75 pi.
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include <opennurbs.h>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/surface.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::Mesh;
using dino8::kernel::NurbsCurve;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

// n x n quads of side p in z = 0 facing +z; `hole_i`, `hole_j` >= 0 leaves that quad out.
Mesh Sheet(int n, double p, int hole_i = -1, int hole_j = -1) {
  Mesh m;
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i) m.raw().m_V.Append(ON_3fPoint(float(i * p), float(j * p), 0.0f));
  const auto id = [n](int i, int j) { return j * (n + 1) + i; };
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i)
      if (i != hole_i || j != hole_j) sq10::AddQuad(m, id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1));
  return m;
}

using sq10::AddQuad;

bool Throws(const Mesh& m, double d) {
  try {
    (void)m.Thicken(d);
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

void ZRange(const Mesh& m, double* lo, double* hi) {
  *lo = 1e300;
  *hi = -1e300;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    *lo = std::min(*lo, double(m.raw().m_V[i].z));
    *hi = std::max(*hi, double(m.raw().m_V[i].z));
  }
}

Brep FlatBrep() {
  std::vector<Point3d> g;
  for (int i = 0; i < 2; ++i)
    for (int j = 0; j < 2; ++j) g.push_back(Point3d(3.0 * i, 4.0 * j, 0.0));
  return Brep::FromSurface(NurbsSurface::FromControlGrid(g, 2, 2, 1, 1));
}

Brep CylinderWall(double r, double h, double dir = 1.0) {
  const ON_Circle circle(ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(0, 0, 1)), r);
  ON_NurbsCurve nurbs;
  circle.GetNurbForm(nurbs);
  NurbsCurve c;
  c.raw() = nurbs;
  return Brep::Extrude(c, Vector3d(0, 0, dir * h), false);
}

bool BrepThrows(const Brep& b, double t) {
  try {
    (void)Brep::Thicken(b, t, false);
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

}  // namespace

D8_EXTRA_TEST(Sq21MeshThickenGivesAnOpenSheetAThicknessAndClosesIt) {
  using namespace sq10;
  const Mesh disc = Sheet(4, 0.5);
  d8test::Check(Near(TotalArea(disc), 4.0, 1e-9) && !disc.IsClosedManifold(), "fixture: a 2 x 2 sheet of area 4, open");
  const Mesh up = disc.Thicken(0.3);
  const Counts c = CountsOf(up);
  d8test::Check(up.IsClosedManifold() && ClosedAndConsistent(up), "thicken: the result is a closed consistently wound surface");
  d8test::Check(c.v == 50 && c.f == 48 && c.e == 96 && c.Euler() == 2, "thicken: a disc becomes a prism with 50 vertices, 48 faces, 96 edges, Euler characteristic 2");
  d8test::Check(Near(SignedVolume(up), 1.2, 1e-5), W("thicken: volume = area x thickness = 1.2 (got %.6f)", SignedVolume(up)));
  d8test::Check(Near(TotalArea(up), 10.4, 1e-5), W("thicken: surface area = 2 A + P d = 10.4 (got %.6f)", TotalArea(up)));
  double lo, hi;
  ZRange(up, &lo, &hi);
  d8test::Check(Near(lo, 0.0, 1e-6) && Near(hi, 0.3, 1e-6), "thicken: a positive distance builds on the side the sheet faces, 0 <= z <= 0.3");

  const Mesh down = disc.Thicken(-0.3);
  ZRange(down, &lo, &hi);
  d8test::Check(down.IsClosedManifold() && Near(lo, -0.3, 1e-6) && Near(hi, 0.0, 1e-6), "thicken: a negative distance builds on the other side, -0.3 <= z <= 0");
  d8test::Check(Near(SignedVolume(down), 1.2, 1e-5) && Near(TotalArea(down), 10.4, 1e-5), "thicken: the negative side is wound outward too, volume +1.2, area 10.4");
  d8test::Check(Near(SignedVolume(disc.Thicken(0.6)), 2.4, 1e-5) && std::abs(SignedVolume(disc.Thicken(0.6)) - SignedVolume(up)) > 1.0, "thicken: twice the distance gives twice the volume (negative control: not the same solid)");
}

D8_EXTRA_TEST(Sq21MeshThickenWallsEveryBoundaryLoopOfASheetWithAHole) {
  using namespace sq10;
  const Mesh ring = Sheet(4, 0.5, 1, 1);
  d8test::Check(Near(TotalArea(ring), 3.75, 1e-9) && NakedLoopCount(ring) == 2, "fixture: the sheet with its centre quad removed has area 3.75 and two boundary loops");
  const Mesh solid = ring.Thicken(0.3);
  const Counts c = CountsOf(solid);
  d8test::Check(solid.IsClosedManifold() && ClosedAndConsistent(solid), "thicken: a sheet with a hole becomes a closed consistently wound surface");
  d8test::Check(c.v == 50 && c.f == 50 && c.e == 100 && c.Euler() == 0, "thicken: 50 vertices, 50 faces, 100 edges, Euler characteristic 0 (a ring: both loops walled)");
  d8test::Check(Near(SignedVolume(solid), 1.125, 1e-5), W("thicken: ring volume 3.75 x 0.3 = 1.125 (got %.6f)", SignedVolume(solid)));
  d8test::Check(Near(TotalArea(solid), 10.5, 1e-5), W("thicken: ring surface area 7.5 + 10 x 0.3 = 10.5 (got %.6f)", TotalArea(solid)));
}

D8_EXTRA_TEST(Sq21MeshThickenRefusesZeroNonFiniteAndClosedInput) {
  using namespace sq10;
  const Mesh disc = Sheet(2, 1.0);
  d8test::Check(Throws(disc, 0.0), "thicken: a zero distance is refused");
  d8test::Check(Throws(disc, std::nan("")) && Throws(disc, INFINITY) && Throws(disc, -INFINITY), "thicken: NaN and infinite distances are refused");
  d8test::Check(Throws(QuadBox(0, 0, 0, 1, 1, 1), 0.2), "thicken: an already closed mesh (a box) is refused");
  d8test::Check(!Throws(disc, 0.25) && !Throws(disc, -0.25), "thicken: a finite non-zero distance of either sign on the open sheet is accepted");
  // two squares that meet only at one corner: the boundary touches itself at a vertex and cannot be walled
  Mesh bow;
  for (const double x : {0.0, 1.0, 2.0})
    for (const double y : {0.0, 1.0, 2.0}) bow.raw().m_V.Append(ON_3fPoint(float(x), float(y), 0.0f));
  AddQuad(bow, 0, 1, 4, 3);  // the square [0,1] x [0,1]
  AddQuad(bow, 4, 5, 8, 7);  // the square [1,2] x [1,2]: they share the vertex 4 only
  d8test::Check(Throws(bow, 0.2), "thicken: a sheet whose boundary touches itself at one vertex is refused");
}

D8_EXTRA_TEST(Sq21BrepThickenTurnsASurfaceIntoASolidOfTheGivenThickness) {
  // flat 3 x 4 sheet
  for (const double t : {2.0, -2.0, 0.5}) {
    const Brep solid = Brep::Thicken(FlatBrep(), t, false);
    const ON_BoundingBox bb = solid.raw().BoundingBox();
    d8test::Check(solid.raw().m_F.Count() == 6, "brep thicken: the flat sheet gives two caps and four walls (6 faces)");
    d8test::Check(std::abs(solid.Volume() - 12.0 * std::abs(t)) < 1e-6, ("brep thicken: flat 3 x 4 sheet, volume 12 |t| for t = " + std::to_string(t)).c_str());
    const double zlo = t > 0 ? 0.0 : t, zhi = t > 0 ? t : 0.0;
    d8test::Check(std::abs(bb.m_min.z - zlo) < 1e-9 && std::abs(bb.m_max.z - zhi) < 1e-9 && std::abs(bb.m_max.x - 3.0) < 1e-9 && std::abs(bb.m_max.y - 4.0) < 1e-9,
                  ("brep thicken: the sign of t chooses the side of the surface normal, t = " + std::to_string(t)).c_str());
  }
  // cylinder wall, r = 2, h = 5
  const double pi = 3.14159265358979323846;
  const Brep out = Brep::Thicken(CylinderWall(2.0, 5.0), 0.5, false);
  d8test::Check(out.raw().m_F.Count() == 4, "brep thicken: a closed cylinder wall gets two caps and two ring walls (4 faces)");
  d8test::Check(std::abs(out.Volume() - 11.25 * pi) < 1e-6 * 11.25 * pi, "brep thicken: cylinder wall outwards by 0.5, volume pi h ((r + t)^2 - r^2) = 11.25 pi");
  const Brep in = Brep::Thicken(CylinderWall(2.0, 5.0), -0.5, false);
  d8test::Check(std::abs(in.Volume() - 8.75 * pi) < 1e-6 * 8.75 * pi, "brep thicken: cylinder wall inwards by 0.5, volume pi h (r^2 - (r - |t|)^2) = 8.75 pi");
  d8test::Check(std::abs(out.Volume() - in.Volume()) > 1.0, "brep thicken: outward and inward shells differ (negative control)");
  // the same wall built the other way up (extruded downward, so its surface normal points at the axis): the sign of t follows the normal
  const Brep wall_in = CylinderWall(2.0, 5.0, -1.0);
  d8test::Check(std::abs(Brep::Thicken(wall_in, 0.5, false).Volume() - 8.75 * pi) < 1e-6 * 8.75 * pi && std::abs(Brep::Thicken(wall_in, -0.5, false).Volume() - 11.25 * pi) < 1e-6 * 11.25 * pi,
                "brep thicken: on a wall whose normal points at the axis t = +0.5 gives the shell towards the axis (8.75 pi) and t = -0.5 the shell away from it (11.25 pi)");
  // refusals
  d8test::Check(BrepThrows(FlatBrep(), 0.0) && BrepThrows(FlatBrep(), std::nan("")) && BrepThrows(FlatBrep(), INFINITY), "brep thicken: zero, NaN and infinite thickness are refused");
  d8test::Check(BrepThrows(Brep::Box(0, 0, 0, 1, 1, 1), 0.2), "brep thicken: a multi-face solid is not a sheet and is refused");
}
