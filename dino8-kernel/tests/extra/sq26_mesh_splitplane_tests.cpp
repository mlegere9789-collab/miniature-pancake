// SQ26 mesh squad: dividing a closed mesh with a plane cutter (SplitByPlane of dino8/kernel/boolean.h). Expected volumes and areas are closed forms of the boxes,
// the tetrahedron and the cube section worked out in the comments.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/mesh.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq10::AddTri;
using sq10::Near;

double Dot(const ON_3fPoint& p, double nx, double ny, double nz) { return double(p.x) * nx + double(p.y) * ny + double(p.z) * nz; }

// range of dot(p, n) over the vertices of the mesh
void Range(const Mesh& m, double nx, double ny, double nz, double* lo, double* hi) {
  *lo = 1e300;
  *hi = -1e300;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    const double d = Dot(m.raw().m_V[i], nx, ny, nz);
    *lo = std::min(*lo, d);
    *hi = std::max(*hi, d);
  }
}

// number of vertices whose distance from the plane dot(p, n) = offset (n a unit vector) is below 1e-4
int OnPlane(const Mesh& m, double nx, double ny, double nz, double offset) {
  int c = 0;
  for (int i = 0; i < m.raw().m_V.Count(); ++i)
    if (std::fabs(Dot(m.raw().m_V[i], nx, ny, nz) - offset) < 1e-4) ++c;
  return c;
}
}  // namespace

// Clause list for a plane cutter: (1) the first result is the part on the side the normal points to, the second the part on the other side; (2) both parts are closed
// manifolds with outward faces whose volumes add up to the volume of the mesh; (3) the cut is capped by a flat face in the plane, so each part's area is its share of the
// original surface plus the section area; (4) the plane is {p : p . n = offset} for a unit normal; reversing the normal and the offset swaps the two parts; (5) an oblique plane
// works the same; (6) a plane that does not reach the mesh gives the whole mesh and an empty part; (7) a mesh that is not closed is refused with std::runtime_error;
// (8) a non-unit normal is normalised and the offset then runs along the unit normal.
// Fixtures: the cube [0,10]^3 (volume 1000, area 600) and the tetrahedron (0,0,0), (6,0,0), (0,6,0), (0,0,6) (volume 36). Plane x = 3: the part x >= 3 is the box 7 x 10 x 10
// (volume 700, area 2 (70 + 70 + 100) = 480), the part x <= 3 the box 3 x 10 x 10 (volume 300, area 2 (30 + 30 + 100) = 320). The plane x + y + z = 15 through the centre is the
// regular hexagon of side 10/sqrt2 (area 3 sqrt3 / 2 x 50 = 129.9038): each half has volume 500 and area 300 + 129.9038 (each half holds three of the six faces). The plane
// x = 2 cuts off from the tetrahedron the similar tetrahedron of edge 4 (ratio 2/3): volume 36 (2/3)^3 = 32/3 on the side x >= 2; the rest is 36 - 32/3 = 76/3.
D8_EXTRA_TEST(Sq26MeshSplitByAPlaneGivesTheTwoClosedPartsWithTheCapInThePlane) {
  const Mesh cube = sq10::QuadBox(0, 0, 0, 10, 10, 10);
  d8test::Check(cube.IsClosedManifold() && Near(cube.Volume(), 1000.0, 1e-6) && Near(cube.Area(), 600.0, 1e-6), "the cube fixture is closed with volume 1000 and area 600");
  {
    const std::pair<Mesh, Mesh> p = SplitByPlane(cube, Vector3d(1, 0, 0), 3.0);
    d8test::Check(p.first.IsClosedManifold() && p.second.IsClosedManifold(), "plane x = 3: both parts are closed manifolds");
    d8test::Check(Near(p.first.Volume(), 700.0, 1e-3) && Near(p.second.Volume(), 300.0, 1e-3), "plane x = 3: the part on the normal's side has volume 700, the other 300");
    d8test::Check(Near(p.first.Area(), 480.0, 1e-3) && Near(p.second.Area(), 320.0, 1e-3), "plane x = 3: areas 480 and 320 (the cap included)");
    double lo, hi;
    Range(p.first, 1, 0, 0, &lo, &hi);
    d8test::Check(Near(lo, 3.0, 1e-5) && Near(hi, 10.0, 1e-5), "plane x = 3: the first part spans x from 3 to 10");
    Range(p.second, 1, 0, 0, &lo, &hi);
    d8test::Check(Near(lo, 0.0, 1e-5) && Near(hi, 3.0, 1e-5), "plane x = 3: the second part spans x from 0 to 3");
    d8test::Check(OnPlane(p.first, 1, 0, 0, 3.0) >= 4 && OnPlane(p.second, 1, 0, 0, 3.0) >= 4, "plane x = 3: each part has at least the four corners of the cap in the plane");
    d8test::Check(Near(p.first.Volume() + p.second.Volume(), cube.Volume(), 1e-3), "the two volumes add up to the cube's volume");
  }
  {
    // reversed normal and offset: the same plane, the parts swap
    const std::pair<Mesh, Mesh> p = SplitByPlane(cube, Vector3d(-1, 0, 0), -3.0);
    d8test::Check(Near(p.first.Volume(), 300.0, 1e-3) && Near(p.second.Volume(), 700.0, 1e-3), "normal (-1,0,0), offset -3: the same plane x = 3, the 300 part comes first");
    double lo, hi;
    Range(p.first, 1, 0, 0, &lo, &hi);
    d8test::Check(Near(lo, 0.0, 1e-5) && Near(hi, 3.0, 1e-5), "normal (-1,0,0), offset -3: the first part is the one with x from 0 to 3");
  }
  {
    // y and z planes
    const std::pair<Mesh, Mesh> py = SplitByPlane(cube, Vector3d(0, 1, 0), 4.0);
    const std::pair<Mesh, Mesh> pz = SplitByPlane(cube, Vector3d(0, 0, 1), 9.0);
    d8test::Check(Near(py.first.Volume(), 600.0, 1e-3) && Near(py.second.Volume(), 400.0, 1e-3), "plane y = 4: volumes 600 and 400");
    d8test::Check(Near(pz.first.Volume(), 100.0, 1e-3) && Near(pz.second.Volume(), 900.0, 1e-3) && Near(pz.first.Area(), 2 * (100 + 10 + 10), 1e-3), "plane z = 9: volumes 100 and 900, the thin part has area 240");
  }
  {
    // oblique plane through the centre
    const double s = 1.0 / std::sqrt(3.0);
    const std::pair<Mesh, Mesh> p = SplitByPlane(cube, Vector3d(s, s, s), 15.0 * s);
    const double section = 1.5 * std::sqrt(3.0) * 50.0;  // regular hexagon of side 10 / sqrt 2: 3 sqrt3 / 2 x 50
    d8test::Check(p.first.IsClosedManifold() && p.second.IsClosedManifold(), "plane x + y + z = 15: both halves are closed manifolds");
    d8test::Check(Near(p.first.Volume(), 500.0, 1e-2) && Near(p.second.Volume(), 500.0, 1e-2), "plane x + y + z = 15: each half has volume 500");
    d8test::Check(Near(p.first.Area(), 300.0 + section, 1e-2) && Near(p.second.Area(), 300.0 + section, 1e-2) && Near(section, 129.9038, 1e-3), "plane x + y + z = 15: each half has area 300 + 129.9038");
    double lo, hi;
    Range(p.first, s, s, s, &lo, &hi);
    d8test::Check(Near(lo, 15.0 * s, 1e-4) && Near(hi, 30.0 * s, 1e-4), "plane x + y + z = 15: the first half lies on the normal's side");
    d8test::Check(OnPlane(p.first, s, s, s, 15.0 * s) >= 6, "plane x + y + z = 15: the hexagon's six corners lie in the plane");
  }
  {
    // tetrahedron (outward faces): (0,0,0), (6,0,0), (0,6,0), (0,0,6)
    Mesh t;
    t.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    t.raw().m_V.Append(ON_3fPoint(6, 0, 0));
    t.raw().m_V.Append(ON_3fPoint(0, 6, 0));
    t.raw().m_V.Append(ON_3fPoint(0, 0, 6));
    AddTri(t, 0, 2, 1);
    AddTri(t, 0, 1, 3);
    AddTri(t, 0, 3, 2);
    AddTri(t, 1, 2, 3);
    d8test::Check(t.IsClosedManifold() && Near(t.Volume(), 36.0, 1e-6), "tetrahedron fixture: closed, volume 36");
    const std::pair<Mesh, Mesh> p = SplitByPlane(t, Vector3d(1, 0, 0), 2.0);
    d8test::Check(Near(p.first.Volume(), 32.0 / 3.0, 1e-3) && Near(p.second.Volume(), 76.0 / 3.0, 1e-3), "tetrahedron cut at x = 2: the tip x >= 2 has volume 32/3, the rest 76/3");
    d8test::Check(p.first.IsClosedManifold() && p.second.IsClosedManifold(), "tetrahedron cut at x = 2: both parts are closed manifolds");
    // the tip is a similar tetrahedron of edge 4: area 4 x (sqrt3 / 4) x 16 for the equilateral slanted face... its three right-angled faces are 8 each and the slanted face sqrt3/4 (4 sqrt2)^2 = 8 sqrt3
    d8test::Check(Near(p.first.Area(), 3 * 8.0 + 8.0 * std::sqrt(3.0), 1e-3), "tetrahedron cut at x = 2: the tip (edge 4) has area 3 x 8 + 8 sqrt3");
  }
  {
    // planes that miss the cube or only touch it
    const std::pair<Mesh, Mesh> above = SplitByPlane(cube, Vector3d(1, 0, 0), 12.0);
    d8test::Check(Near(above.second.Volume(), 1000.0, 1e-3) && above.first.raw().m_F.Count() == 0, "plane x = 12 misses the cube: the whole cube is on the far side and the other part is empty");
    const std::pair<Mesh, Mesh> below = SplitByPlane(cube, Vector3d(1, 0, 0), -2.0);
    d8test::Check(Near(below.first.Volume(), 1000.0, 1e-3) && below.second.raw().m_F.Count() == 0, "plane x = -2: the whole cube is on the normal's side and the other part is empty");
  }
  {
    // a non-unit normal is normalised: the plane is p . (n / |n|) = offset
    const std::pair<Mesh, Mesh> p = SplitByPlane(cube, Vector3d(2, 0, 0), 3.0);
    d8test::Check(Near(p.first.Volume(), 700.0, 1e-3) && Near(p.second.Volume(), 300.0, 1e-3), "normal (2,0,0), offset 3: normalised to (1,0,0), plane x = 3");
  }
  {
    // an open mesh (cube without its top face) is refused
    Mesh open = sq10::QuadBox(0, 0, 0, 10, 10, 10);
    open.raw().m_F.Remove(5);
    bool threw = false;
    try {
      SplitByPlane(open, Vector3d(1, 0, 0), 3.0);
    } catch (const std::runtime_error&) {
      threw = true;
    }
    d8test::Check(threw && !open.IsClosedManifold(), "an open mesh (cube without its top face) is refused with std::runtime_error");
  }
}
