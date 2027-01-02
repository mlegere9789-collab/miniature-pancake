// SQ15 mesh squad: converting a solid or a closed polyline to a mesh under the mesh tessellation setting (D8-AUTOCAD-SOLID3D-0053, narrowed to solids by the
// chord tolerance and planar closed polylines).
//
// Oracles: the sphere of radius r about the origin has the exact distance function |x| - r, the cylinder of radius r about the z axis has sqrt(x^2 + y^2) - r;
// every point of a mesh face is measured against them on a barycentric sample lattice written in this file. A mesh whose surface stays within e of the sphere
// encloses the ball of radius r - e, and is enclosed by the ball of radius r (vertices are on the sphere), so its volume is between 4/3 pi (r - e)^3 and
// 4/3 pi r^3 and its area between 4 pi (r - e)^2 and 4 pi r^2. A box is planar and meshes exactly (volume 24, area 52 for 4 x 3 x 2). The polygon L with corners
// (0,0) (4,0) (4,1) (1,1) (1,3) (0,3) has area 4 x 1 + 1 x 2 = 6 and is meshed by n - 2 = 4 triangles that use only its six corners.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

template <typename F>
bool ThrowsWith(F&& f, const char* what) {
  try {
    f();
  } catch (const std::invalid_argument& e) {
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

// Largest value of dist(x) over a barycentric lattice of every triangle of every face (a quad is split along its first diagonal).
template <typename F>
double WorstOver(const Mesh& m, F dist, bool (*skip)(const Point3d&, const Point3d&, const Point3d&) = nullptr) {
  double worst = 0;
  const int k = 10;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const std::vector<int> r = Ring(m, f);
    for (size_t t = 1; t + 1 < r.size(); ++t) {
      const Point3d a = Vtx(m, r[0]), b = Vtx(m, r[t]), c = Vtx(m, r[t + 1]);
      if (skip && skip(a, b, c)) continue;
      for (int i = 0; i <= k; ++i)
        for (int j = 0; i + j <= k; ++j) {
          const double wa = double(i) / k, wb = double(j) / k, wc = 1.0 - wa - wb;
          const Point3d x(wa * a.x + wb * b.x + wc * c.x, wa * a.y + wb * b.y + wc * c.y, wa * a.z + wb * b.z + wc * c.z);
          worst = std::max(worst, dist(x));
        }
    }
  }
  return worst;
}

bool IsCap(const Point3d& a, const Point3d& b, const Point3d& c) {
  const double h = 4.0;
  return (std::abs(a.z) < 1e-9 && std::abs(b.z) < 1e-9 && std::abs(c.z) < 1e-9) || (std::abs(a.z - h) < 1e-9 && std::abs(b.z - h) < 1e-9 && std::abs(c.z - h) < 1e-9);
}

}  // namespace

// Clause list: (1) a sphere of radius 2 meshed at chord tolerances 0.2, 0.05 and 0.01 is closed and consistent, every mesh point is within the tolerance of the sphere and
// no point is outside it, volume and area lie in the bounds derived above, and the face count grows as the tolerance shrinks (each strictly more than the previous);
// (2) the same for the side wall of a cylinder of radius 1.5 and height 4 at tolerance 0.02 (the flat caps are exact), with volume pi r^2 h within the lower bound
// pi (r - e)^2 h; (3) a planar solid (the 4 x 3 x 2 box) meshes to exactly its volume 24 and area 52 at any tolerance, closed and consistent; (4) a tolerance that is
// zero, negative, NaN or infinite is refused; (5) the mesh is a separate copy (moving a mesh vertex leaves the Brep volume alone is not claimed here); (6) a closed
// polyline (planar L shape, closing corner optional) becomes 4 triangles using only its 6 corners, total area 6, all facing +z for the counter-clockwise outline and -z
// for the reversed one; (7) a corner lifted 0.1 off the plane, fewer than 3 distinct corners, collinear corners and a bow-tie outline are refused; (8) triangle and square outlines give 1 and 2 faces, and the L outline in the plane x = 0 and in a slanted plane faces along the right-hand normal with area 6.
D8_EXTRA_TEST(Sq15SolidToMeshFollowsTheChordToleranceAndPlanarOutlinesExactly) {
  const double r = 2.0;
  const Brep sphere = Brep::SphereWelded(Point3d(0, 0, 0), r);
  int prev_faces = 0;
  for (const double tol : {0.2, 0.05, 0.01}) {
    const Mesh m = ExtractRenderMesh(sphere, tol);
    const double dev_in = WorstOver(m, [&](const Point3d& x) { return r - (x - Point3d::Origin).Length(); });
    const double dev_out = WorstOver(m, [&](const Point3d& x) { return (x - Point3d::Origin).Length() - r; });
    d8test::Check(ClosedAndConsistent(m), W("sphere at chord tolerance %.2f: the mesh is closed with a consistent winding", tol));
    d8test::Check(dev_in <= tol + 1e-6 && dev_out <= 1e-5, W("sphere at chord tolerance %.2f: deepest sag %.5f (must be <= tolerance), outside excess %.7f", tol, dev_in, dev_out));
    const double v = SignedVolume(m), a = TotalArea(m);
    const double vb = 4.0 / 3.0 * kPi * r * r * r, vl = 4.0 / 3.0 * kPi * (r - tol) * (r - tol) * (r - tol);
    d8test::Check(v <= vb + 1e-6 && v >= vl && a <= 4.0 * kPi * r * r + 1e-6 && a >= 4.0 * kPi * (r - tol) * (r - tol), W("sphere at %.2f: volume %.4f between the ball of r - tol and the ball of r", tol, v));
    d8test::Check(m.raw().m_F.Count() > prev_faces, W("sphere at %.2f: more faces than the coarser tolerance (%.0f faces)", tol, m.raw().m_F.Count()));
    prev_faces = m.raw().m_F.Count();
  }
  {
    const double rc = 1.5, tol = 0.02;
    const Brep cyl = Brep::CylinderWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), rc, 4.0);
    const Mesh m = ExtractRenderMesh(cyl, tol);
    const double in = WorstOver(m, [&](const Point3d& x) { return rc - std::sqrt(x.x * x.x + x.y * x.y); }, IsCap);
    const double out = WorstOver(m, [&](const Point3d& x) { return std::sqrt(x.x * x.x + x.y * x.y) - rc; }, nullptr);
    const double v = SignedVolume(m);
    d8test::Check(ClosedAndConsistent(m) && in <= tol + 1e-6 && out <= 1e-5, W("cylinder wall at 0.02: closed, deepest sag %.5f <= tolerance, nothing outside (%.7f)", in, out));
    d8test::Check(v <= kPi * rc * rc * 4.0 + 1e-6 && v >= kPi * (rc - tol) * (rc - tol) * 4.0, W("cylinder at 0.02: volume %.4f between pi (r - tol)^2 h and pi r^2 h", v));
  }
  {
    const Brep box = Brep::BoxWelded(0, 0, 0, 4, 3, 2);
    for (const double tol : {1.0, 0.001}) {
      const Mesh m = ExtractRenderMesh(box, tol);
      d8test::Check(ClosedAndConsistent(m) && Near(SignedVolume(m), 24.0, 1e-4) && Near(TotalArea(m), 52.0, 1e-4), W("box at chord tolerance %.3f: closed, volume 24 and area 52 exactly", tol));
    }
  }
  d8test::Check(ThrowsWith([&] { ExtractRenderMesh(sphere, 0.0); }, "positive and finite") && ThrowsWith([&] { ExtractRenderMesh(sphere, -0.1); }, "positive and finite") &&
                    ThrowsWith([&] { ExtractRenderMesh(sphere, std::nan("")); }, "positive and finite") && ThrowsWith([&] { ExtractRenderMesh(sphere, INFINITY); }, "positive and finite"),
                "a chord tolerance of 0, negative, NaN or infinite is refused with the reason 'positive and finite'");
  {
    const std::vector<Point3d> ell = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 1, 0), Point3d(1, 1, 0), Point3d(1, 3, 0), Point3d(0, 3, 0)};
    const Mesh m = MeshFromClosedPolyline(ell);
    bool up = true, corners_only = m.raw().m_V.Count() == 6;
    for (int f = 0; f < m.raw().m_F.Count(); ++f) {
      const std::vector<int> rr = Ring(m, f);
      const Vector3d n = ON_CrossProduct(Vtx(m, rr[1]) - Vtx(m, rr[0]), Vtx(m, rr[2]) - Vtx(m, rr[0]));
      up = up && n.z > 0 && std::abs(n.x) < 1e-9 && std::abs(n.y) < 1e-9;
    }
    for (int i = 0; i < m.raw().m_V.Count(); ++i) {
      bool is_corner = false;
      for (const Point3d& c : ell) is_corner = is_corner || Vtx(m, i).DistanceTo(c) < 1e-6;
      corners_only = corners_only && is_corner;
    }
    d8test::Check(m.raw().m_F.Count() == 4 && Near(TotalArea(m), 6.0, 1e-6) && up && corners_only, W("L outline: 4 triangles on the 6 corners, area 6, all facing +z (got %.0f faces, area %.6f)", m.raw().m_F.Count(), TotalArea(m)));
    std::vector<Point3d> rev(ell.rbegin(), ell.rend());
    rev.push_back(rev.front());
    const Mesh d = MeshFromClosedPolyline(rev);
    bool down = d.raw().m_F.Count() == 4;
    for (int f = 0; f < d.raw().m_F.Count(); ++f) {
      const std::vector<int> rr = Ring(d, f);
      down = down && ON_CrossProduct(Vtx(d, rr[1]) - Vtx(d, rr[0]), Vtx(d, rr[2]) - Vtx(d, rr[0])).z < 0;
    }
    d8test::Check(down && Near(TotalArea(d), 6.0, 1e-6), "reversed L outline with the first corner repeated at the end: 4 triangles facing -z, area 6");
    std::vector<Point3d> lifted = ell;
    lifted[2].z = 0.1;
    d8test::Check(Throws([&] { MeshFromClosedPolyline(lifted); }), "an L outline with one corner 0.1 off the plane is refused at the default tolerance");
    d8test::Check(!Throws([&] { MeshFromClosedPolyline(lifted, 0.2); }), "the same outline is accepted when the planarity tolerance is 0.2");
    // three corners are one triangle, four corners of a square two triangles, whatever the plane: the L outline mapped into the plane x = 0 as (0, x, y) faces +x, and mapped into the plane
    // with the unit normal (1, 1, 1) / sqrt 3 by p = x e1 + y e2 (e1 = (1, -1, 0) / sqrt 2, e2 = (1, 1, -2) / sqrt 6, e1 x e2 = (-1, -1, -1) / sqrt 3 ... checked below) keeps its area 6.
    const Mesh tri = MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(0, 3, 0)});
    const Mesh quad = MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 2, 0), Point3d(0, 2, 0)});
    d8test::Check(tri.raw().m_F.Count() == 1 && Near(TotalArea(tri), 3.0, 1e-9) && quad.raw().m_F.Count() == 2 && Near(TotalArea(quad), 4.0, 1e-9), "a triangle outline is 1 face of area 3, a square outline 2 triangles of total area 4");
    std::vector<Point3d> wall;
    for (const Point3d& p : ell) wall.push_back(Point3d(0, p.x, p.y));
    const Mesh mw = MeshFromClosedPolyline(wall);
    bool facing_x = mw.raw().m_F.Count() == 4;
    for (int f = 0; f < mw.raw().m_F.Count(); ++f) {
      const std::vector<int> rr = Ring(mw, f);
      const Vector3d n = ON_CrossProduct(Vtx(mw, rr[1]) - Vtx(mw, rr[0]), Vtx(mw, rr[2]) - Vtx(mw, rr[0]));
      facing_x = facing_x && n.x > 0 && std::abs(n.y) < 1e-9 && std::abs(n.z) < 1e-9;
    }
    d8test::Check(facing_x && Near(TotalArea(mw), 6.0, 1e-6), "the L outline in the plane x = 0 (corners (0, x, y)): 4 triangles facing +x, area 6");
    const Vector3d e1 = Vector3d(1, -1, 0) / std::sqrt(2.0), e2 = Vector3d(1, 1, -2) / std::sqrt(6.0);
    const Vector3d en = ON_CrossProduct(e1, e2);
    std::vector<Point3d> slant;
    for (const Point3d& p : ell) slant.push_back(Point3d::Origin + e1 * p.x + e2 * p.y);
    const Mesh ms = MeshFromClosedPolyline(slant);
    bool along = ms.raw().m_F.Count() == 4;
    for (int f = 0; f < ms.raw().m_F.Count(); ++f) {
      const std::vector<int> rr = Ring(ms, f);
      Vector3d n = ON_CrossProduct(Vtx(ms, rr[1]) - Vtx(ms, rr[0]), Vtx(ms, rr[2]) - Vtx(ms, rr[0]));
      n.Unitize();
      along = along && (n - en).Length() < 1e-5;
    }
    d8test::Check(along && Near(TotalArea(ms), 6.0, 1e-5), "the L outline in a plane with the normal e1 x e2 (a slanted plane): 4 triangles facing e1 x e2, area 6");
    d8test::Check(Throws([&] { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0), Point3d(3, 0, 0)}); }), "four collinear corners (no area) are refused");
    d8test::Check(ThrowsWith([&] { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, std::nan(""), 0), Point3d(1, 1, 0)}); }, "not finite") && ThrowsWith([&] { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, 0, INFINITY), Point3d(1, 1, 0)}); }, "not finite") &&
                      ThrowsWith([&] { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(std::nan(""), 0, 0), Point3d(1, 1, 0)}); }, "not finite"),
                  "a corner with a NaN or infinite coordinate (x, y or z) is refused as not finite");
    // a plane away from the origin: the L moved to (3, -2, 5) + (x, y, 0) is still planar (the flatness is measured against the polygon's own centre, not the origin), 4 triangles, area 6.
    std::vector<Point3d> off;
    for (const Point3d& p : ell) off.push_back(Point3d(p.x + 3.0, p.y - 2.0, p.z + 5.0));
    const Mesh mo = MeshFromClosedPolyline(off);
    d8test::Check(mo.raw().m_F.Count() == 4 && Near(TotalArea(mo), 6.0, 1e-6), "the L outline moved to z = 5 (a plane away from the origin) is accepted: 4 triangles, area 6");
    d8test::Check(Throws([&] { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, 0, 0)}); }) && Throws([&] { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, 1, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)}); }),
                  "fewer than 3 corners and a bow-tie outline are refused");
  }
}
