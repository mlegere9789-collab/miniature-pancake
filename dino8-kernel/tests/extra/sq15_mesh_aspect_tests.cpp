// SQ15 mesh squad: the maximum aspect ratio of the starting grid cells of a tessellated surface (D8-RHINO-CENSUS-0045).
//
// Row statement as narrowed: "Maximum aspect ratio meshing option: the starting grid of a tessellated surface is subdivided, along the longer
// direction, until every cell's longer side is at most the setting times its shorter side (a cell exactly at the ratio is accepted); the default
// is 1.5, a setting below 1 is refused, and a surface whose cells already satisfy the ratio keeps its coarse grid."
//
// Oracle: a flat rectangle needs no curvature refinement, so the mesh is the starting grid and the grid is an analytic object. With nu columns
// of width W / nu and nv rows of height H / nv, a cell is acceptable when max(W/nu, H/nv) <= R * min(W/nu, H/nv). The subdivision only ever adds
// divisions, so starting from (nu0, nv0) the first direction whose cell is too long gets divided until its cell is <= R times the other
// direction's cell; for a rectangle that is nu = max(nu0, ceil(W / (R * H / nv0))) with exact binary fractions chosen so no tie is ambiguous.
// The grid is read back from the vertex coordinates (distinct positions along each side), not from any report of the code under test.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/surface.h"
#include "dino8/kernel/tessellation_refine.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point3d;
using dino8::kernel::RegionRefineOptions;
using dino8::kernel::RegionRefineReport;
using dino8::kernel::TessellateSurfaceRegionAdaptive;

const char* W(const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) {
  static char buf[8][300];
  static int slot = 0;
  slot = (slot + 1) % 8;
  std::snprintf(buf[slot], sizeof buf[slot], fmt, a, b, c, d);
  return buf[slot];
}

// Flat rectangle o + s * a + t * b, s and t in [0, 1] (degree 1 in both directions, 2 x 2 control points).
NurbsSurface Rectangle(Point3d o, Point3d a, Point3d b) {
  std::vector<Point3d> g;
  g.push_back(o);
  g.push_back(Point3d(o.x + b.x, o.y + b.y, o.z + b.z));
  g.push_back(Point3d(o.x + a.x, o.y + a.y, o.z + a.z));
  g.push_back(Point3d(o.x + a.x + b.x, o.y + a.y + b.y, o.z + a.z + b.z));
  return NurbsSurface::FromControlGrid(g, 2, 2, 1, 1);
}

// Grid read back from a mesh of a rectangle with sides of unit directions ex, ey: distinct coordinates along each side.
struct Grid {
  int nu = 0, nv = 0;
  double cell_u = 0, cell_v = 0;  // smallest and (for a regular grid) every spacing
  double max_ratio = 0;           // worst cell longer side / shorter side
};
Grid ReadGrid(const Mesh& m, const double ex[3], const double ey[3]) {
  std::set<long long> us, vs;
  std::vector<double> ul, vl;
  const ON_Mesh& raw = m.raw();
  for (int i = 0; i < raw.m_V.Count(); ++i) {
    const double s = raw.m_V[i].x * ex[0] + raw.m_V[i].y * ex[1] + raw.m_V[i].z * ex[2];
    const double t = raw.m_V[i].x * ey[0] + raw.m_V[i].y * ey[1] + raw.m_V[i].z * ey[2];
    if (us.insert(std::llround(s * 1e4)).second) ul.push_back(s);
    if (vs.insert(std::llround(t * 1e4)).second) vl.push_back(t);
  }
  std::sort(ul.begin(), ul.end());
  std::sort(vl.begin(), vl.end());
  Grid g;
  g.nu = static_cast<int>(ul.size()) - 1;
  g.nv = static_cast<int>(vl.size()) - 1;
  double wmax = 0, wmin = 1e300, hmax = 0, hmin = 1e300;
  for (size_t i = 0; i + 1 < ul.size(); ++i) {
    wmax = std::max(wmax, ul[i + 1] - ul[i]);
    wmin = std::min(wmin, ul[i + 1] - ul[i]);
  }
  for (size_t i = 0; i + 1 < vl.size(); ++i) {
    hmax = std::max(hmax, vl[i + 1] - vl[i]);
    hmin = std::min(hmin, vl[i + 1] - vl[i]);
  }
  g.cell_u = wmax;
  g.cell_v = hmax;
  g.max_ratio = std::max(std::max(wmax, hmax) / std::min(wmin, hmin), 1.0);
  return g;
}

const double kX[3] = {1, 0, 0}, kY[3] = {0, 1, 0};

Mesh Tessellate(const NurbsSurface& s, double ratio, int min_div, RegionRefineReport* rep = nullptr) {
  RegionRefineOptions o;
  o.chord_tolerance = 1.0;
  o.max_aspect_ratio = ratio;
  o.min_divisions = min_div;
  return TessellateSurfaceRegionAdaptive(s, o, rep);
}

}  // namespace

// Clause list: (1) a wide cell is divided along its long side until longer / shorter <= R (nu = 5 for 10 x 1 at R = 2 from one division, 7 at
// 1.5); (2) a cell exactly at the ratio is accepted (10 x 1 at R = 2.5 is 4 columns of exactly 2.5, not 5); (3) the tall case divides the other
// direction; (4) a surface already within the ratio keeps its coarse grid (4 x 3 at R = 1.5 stays one cell = 2 triangles); (5) R = 1 forces
// square cells; (6) a starting division count other than 1 is kept and the long direction still reaches the ratio (10 x 1, 2 starting
// divisions, R = 2: 10 columns of 1 and 2 rows of 0.5); (7) the lengths are 3D lengths (a tilted rectangle gives the same grid as an axis aligned
// one); (8) the default setting is 1.5 (default options on 10 x 1: 27 columns, 4 rows); (9) a setting below 1 or not finite is refused.
D8_EXTRA_TEST(Sq15MeshMaxAspectRatioSubdividesTheLongSide) {
  const Point3d O(0, 0, 0);
  // (1) 10 x 1, one starting division each: columns = ceil(10 / R) (the rows stay at 1).
  {
    RegionRefineReport rep;
    const Mesh m = Tessellate(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), 2.0, 1, &rep);
    const Grid g = ReadGrid(m, kX, kY);
    d8test::Check(g.nu == 5 && g.nv == 1, W("10 x 1 at R = 2: 5 columns of width 2 and one row (got %.0f x %.0f)", g.nu, g.nv));
    d8test::Check(m.FaceCount() == 10 && rep.base_triangle_count == 10, W("10 x 1 at R = 2: 5 cells = 10 triangles (got %.0f faces, base %.0f)", m.FaceCount(), rep.base_triangle_count));
    d8test::Check(g.max_ratio <= 2.0 + 1e-6 && std::abs(g.cell_u - 2.0) < 1e-5, W("10 x 1 at R = 2: cell ratio %.4f <= 2", g.max_ratio));
  }
  {
    const Mesh m = Tessellate(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), 1.5, 1);
    const Grid g = ReadGrid(m, kX, kY);
    d8test::Check(g.nu == 7 && g.nv == 1 && m.FaceCount() == 14, W("10 x 1 at R = 1.5: ceil(10 / 1.5) = 7 columns (got %.0f x %.0f)", g.nu, g.nv));
    d8test::Check(g.max_ratio <= 1.5 + 1e-6 && std::abs(g.cell_u - 10.0 / 7.0) < 1e-5, W("10 x 1 at R = 1.5: width 10 / 7 (got %.5f)", g.cell_u));
  }
  // (2) inclusive boundary: four columns of exactly 2.5 against a row of 1 is exactly ratio 2.5.
  {
    const Mesh m = Tessellate(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), 2.5, 1);
    const Grid g = ReadGrid(m, kX, kY);
    d8test::Check(g.nu == 4 && g.nv == 1 && m.FaceCount() == 8, W("10 x 1 at R = 2.5: exactly 4 columns, the cell at the ratio is accepted (got %.0f x %.0f)", g.nu, g.nv));
  }
  // (3) tall rectangle: the rows are divided, not the columns.
  {
    const Mesh m = Tessellate(Rectangle(O, Point3d(1, 0, 0), Point3d(0, 10, 0)), 2.0, 1);
    const Grid g = ReadGrid(m, kX, kY);
    d8test::Check(g.nu == 1 && g.nv == 5 && m.FaceCount() == 10, W("1 x 10 at R = 2: 5 rows, one column (got %.0f x %.0f)", g.nu, g.nv));
  }
  // (4) already within the ratio: nothing is added whatever the setting (the grid is the single coarse cell).
  {
    RegionRefineReport rep;
    const Mesh m = Tessellate(Rectangle(O, Point3d(4, 0, 0), Point3d(0, 3, 0)), 1.5, 1, &rep);
    const Grid g = ReadGrid(m, kX, kY);
    d8test::Check(g.nu == 1 && g.nv == 1 && m.FaceCount() == 2 && rep.base_triangle_count == 2, "4 x 3 at R = 1.5: ratio 4/3 already fine, one cell of 2 triangles");
    const Mesh loose = Tessellate(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), 10.0, 1);
    d8test::Check(loose.FaceCount() == 2, "10 x 1 at R = 10: the cell sits exactly at the ratio, one cell of 2 triangles");
  }
  // (5) R = 1: square cells.
  {
    const Mesh m = Tessellate(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), 1.0, 1);
    const Grid g = ReadGrid(m, kX, kY);
    d8test::Check(g.nu == 10 && g.nv == 1 && std::abs(g.cell_u - 1.0) < 1e-5, W("10 x 1 at R = 1: ten unit squares (got %.0f x %.0f)", g.nu, g.nv));
  }
  // (6) two starting divisions each: the rows keep their 0.5, the columns need width <= R * 0.5 = 1.
  {
    const Mesh m = Tessellate(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), 2.0, 2);
    const Grid g = ReadGrid(m, kX, kY);
    d8test::Check(g.nu == 10 && g.nv == 2 && m.FaceCount() == 40, W("10 x 1, 2 starting divisions, R = 2: 10 x 2 cells = 40 triangles (got %.0f x %.0f)", g.nu, g.nv));
  }
  // (7) 3D lengths: the same rectangle tilted (side of length 10 along (0.6, 0, 0.8), side of length 1 along y) gives the same grid.
  {
    const double ex[3] = {0.6, 0.0, 0.8};
    const Mesh m = Tessellate(Rectangle(O, Point3d(6, 0, 8), Point3d(0, 1, 0)), 2.0, 1);
    const Grid g = ReadGrid(m, ex, kY);
    d8test::Check(g.nu == 5 && g.nv == 1 && m.FaceCount() == 10, W("tilted 10 x 1 at R = 2: 5 columns (got %.0f x %.0f)", g.nu, g.nv));
  }
  // (8) default: 1.5 with the default 4 starting divisions: rows of 0.25, columns need width <= 0.375, ceil(10 / 0.375) = 27.
  {
    const RegionRefineOptions def;
    d8test::Check(def.max_aspect_ratio == 1.5, "the default maximum aspect ratio is 1.5");
    RegionRefineOptions o;
    o.chord_tolerance = 1.0;
    const Mesh m = TessellateSurfaceRegionAdaptive(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), o);
    const Grid g = ReadGrid(m, kX, kY);
    d8test::Check(g.nu == 27 && g.nv == 4, W("default options on 10 x 1: 27 columns and 4 rows (got %.0f x %.0f)", g.nu, g.nv));
  }
  // (9) refused values.
  {
    int refused = 0;
    const double bad[4] = {0.999, 0.0, -2.0, std::nan("")};
    for (const double r : bad) {
      try {
        Tessellate(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), r, 1);
      } catch (const std::invalid_argument&) {
        ++refused;
      }
    }
    d8test::Check(refused == 4, W("a setting below 1, zero, negative or NaN is refused (%.0f of 4)", refused));
    bool exact_one_ok = true;
    try {
      Tessellate(Rectangle(O, Point3d(10, 0, 0), Point3d(0, 1, 0)), 1.0, 1);
    } catch (const std::invalid_argument&) {
      exact_one_ok = false;
    }
    d8test::Check(exact_one_ok, "exactly 1 is accepted");
  }
}
