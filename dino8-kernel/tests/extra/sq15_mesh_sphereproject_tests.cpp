// SQ15 mesh squad: Sphere Projection of UVs (D8-BLENDER-UV-0052, narrowed to the closed-form longitude and latitude map). Oracle: u = atan2(dy, dx) / 2 pi + 0.5 and v = atan2(dz,
// hypot(dx, dy)) / pi + 0.5 about the centre: +x (0.5, 0.5), +y (0.75, 0.5), -y (0.25, 0.5), -x (1, 0.5), +z (., 1), -z (., 0), (1, 1, sqrt 2) / 2 (0.625, 0.75). For the UV sphere of the
// kernel with S segments and R rings (vertex of ring k, segment i at longitude 2 pi i / S from +x, polar angle pi k / R) the vertex (k, i) has v = 1 - k / R and u = i / S + 0.5, minus 1
// when i / S > 0.5, i.e. u in (0, 1] with the -x meridian (i = S / 2) at exactly 1; the faces that straddle the -x meridian get 1 added to the u of the corners with u < 0.5.
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit_sq13b.h"
#include "dino8/kernel/mesh_sq15b.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

bool Uv(const Point2d& p, double u, double v, double tol = 1e-9) { return std::abs(p.x - u) < tol && std::abs(p.y - v) < tol; }

}  // namespace

// Clause list: (1) the axis points map to the values above (+x (0.5, 0.5), +y, -y, -x at u = 1, +z and -z at v = 1 and 0 with the mean u of the other corner); (2) the centre moves the origin of the
// angles; (3) on a UV sphere of 8 segments and 4 rings every corner has u, v of the closed form (u or u + 1 when unwrapped); (4) exactly the 4 faces on the +y side of the -x meridian (one per quad
// band and one polar triangle per pole) are unwrapped and no face spans more than 0.5 in u; (5) a pole corner takes the mean u of the other corners of its face (0.5625 and 1.0625; 0.625 for a pole between two corners, 0.75 for two poles and one corner), and a face whose first corner is the one to unwrap (-170 degrees -> 1.027778 beside +170 degrees 0.972222) is unwrapped corner by corner; (6) a
// non-finite centre is refused.
D8_EXTRA_TEST(Sq15SphereProjectionFollowsLongitudeAndLatitude) {
  {
    Mesh m;
    const double p[7][3] = {{1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {1, 1, 1.4142135623730951}};
    for (const auto& q : p) m.raw().m_V.Append(ON_3fPoint(float(q[0]), float(q[1]), float(q[2])));
    AddTri(m, 0, 1, 2);  // +x, +y, -y: u 0.5, 0.75, 0.25 -> spans 0.5 (not more): no unwrap
    AddTri(m, 3, 3, 3);
    AddTri(m, 4, 0, 5);
    m.raw().m_V.Append(ON_3fPoint(-1.0f, -0.0f, 0.0f));  // 7: -x with a negative zero y, which must also be on the seam (u = 1, not 0)
    AddTri(m, 7, 7, 7);
    const auto uv = SphereProjectCornerUVs(m, Point3d(0, 0, 0));
    d8test::Check(uv.size() == 4 && Uv(uv[0][0], 0.5, 0.5) && Uv(uv[0][1], 0.75, 0.5) && Uv(uv[0][2], 0.25, 0.5), "+x (0.5, 0.5), +y (0.75, 0.5), -y (0.25, 0.5)");
    d8test::Check(Uv(uv[1][0], 1.0, 0.5) && Uv(uv[3][0], 1.0, 0.5), "-x is (1, 0.5): u is 1 on the seam meridian, never 0, also for a y of negative zero");
    d8test::Check(Uv(uv[2][0], 0.5, 1.0) && Uv(uv[2][1], 0.5, 0.5) && Uv(uv[2][2], 0.5, 0.0), "+z is v = 1, -z is v = 0, both with the mean u (0.5) of the one other corner");
  }
  {
    Mesh m;
    m.raw().m_V.Append(ON_3fPoint(1, 1, 1.41421356f));
    m.raw().m_V.Append(ON_3fPoint(1, -1, 0));
    m.raw().m_V.Append(ON_3fPoint(-1, -1, 0));
    AddTri(m, 0, 1, 2);
    const auto uv = SphereProjectCornerUVs(m, Point3d(0, 0, 0));
    // (1, 1, sqrt 2): longitude 45 degrees, latitude 45 degrees -> (0.625, 0.75); (1, -1, 0): -45 -> 0.375; (-1, -1, 0): -135 -> 0.125; spread 0.5: no unwrap needed (0.625 - 0.125 = 0.5)
    d8test::Check(Uv(uv[0][0], 0.625, 0.75, 1e-6) && Uv(uv[0][1], 0.375, 0.5, 1e-6) && Uv(uv[0][2], 0.125, 0.5, 1e-6), "(1, 1, sqrt 2) is (0.625, 0.75), (1, -1, 0) is (0.375, 0.5), (-1, -1, 0) is (0.125, 0.5)");
    // centre (1, 1, 0.5): (1, -1, 0) is (0, -2, -0.5) from it: longitude -90 degrees (u = 0.25), latitude atan2(-0.5, 2) (v = 0.5 + atan2(-0.5, 2) / pi).
    const auto moved = SphereProjectCornerUVs(m, Point3d(1, 1, 0.5));
    d8test::Check(Uv(moved[0][1], 0.25, 0.5 + std::atan2(-0.5, 2.0) / kPi, 1e-6), "a centre at (1, 1, 0.5) moves the origin of both angles: (1, -1, 0) is u = 0.25, v = 0.5 + atan2(-0.5, 2) / pi");
  }
  {
    const int S = 8, R = 4;
    const Mesh sphere = MakeUvSphereMesh(S, R, 1.0);
    const auto uv = SphereProjectCornerUVs(sphere, Point3d(0, 0, 0));
    bool corners_ok = uv.size() == static_cast<size_t>(sphere.raw().m_F.Count());
    int unwrapped = 0, wide = 0;
    for (int f = 0; corners_ok && f < sphere.raw().m_F.Count(); ++f) {
      const std::vector<int> ring = Ring(sphere, f);
      corners_ok = corners_ok && uv[static_cast<size_t>(f)].size() == ring.size();
      double lo = 9, hi = -9;
      bool is_unwrapped = false;
      for (size_t c = 0; corners_ok && c < ring.size(); ++c) {
        const int id = ring[c];
        const bool pole = id == 0 || id == sphere.raw().m_V.Count() - 1;
        const Point2d got = uv[static_cast<size_t>(f)][c];
        if (pole) {
          corners_ok = corners_ok && std::abs(got.y - (id == 0 ? 1.0 : 0.0)) < 1e-6;
          continue;
        }
        const int k = (id - 1) / S + 1, i = (id - 1) % S;
        const double v = 1.0 - double(k) / R;
        double u = double(i) / S + 0.5;
        if (double(i) / S > 0.5) u -= 1.0;
        // an unwrapped corner has u + 1
        const bool plus = std::abs(got.x - (u + 1.0)) < 1e-6;
        const bool plain = std::abs(got.x - u) < 1e-6;
        corners_ok = corners_ok && (plus || plain) && std::abs(got.y - v) < 1e-6;
        if (plus) is_unwrapped = true;
        lo = std::min(lo, got.x);
        hi = std::max(hi, got.x);
      }
      if (is_unwrapped) ++unwrapped;
      if (hi - lo > 0.5 + 1e-9) ++wide;
    }
    d8test::Check(corners_ok, "UV sphere 8 x 4: every non-pole corner has u = i / 8 + 0.5 (mod 1, with -x at 1) or that plus 1 when unwrapped, and v = 1 - k / 4; pole corners v = 1 or 0");
    // The -x meridian is i = 4 (u = 1); the faces between meridians i = 3 and 4 and between 4 and 5 are not split (the corner at i = 4 has u = 1, its neighbours 0.875 and 0.125 -> 1.125 when it
    // sits with 0.875 in a face (u spread 0.875 - 0.125 ...). The faces between i = 4 and i = 5 hold u = 1 and 0.125: spread 0.875 > 0.5 -> 0.125 becomes 1.125. Per ring band of quads one face
    // is unwrapped, and one polar triangle per pole: bands 2 quads rings between rings 1-2, 2-3 (R - 2 = 2 bands) plus the two polar fans = 4.
    d8test::Check(unwrapped == 4 && wide == 0, W("exactly the 4 faces next to the -x meridian on its +y side (2 quad bands and 2 polar triangles) are unwrapped and no face spans more than half the sheet (unwrapped %.0f, wide %.0f)", unwrapped, wide));
  }
  {
    // the polar triangles: the north fan faces are the first 8 faces (pole, ring 1 segment i, ring 1 segment i + 1); the pole corner takes the mean u of the other two (after unwrapping),
    // e.g. 0.5625 for the first (0.5 and 0.625) and 1.0625 for the one at -x (1 and 1.125); the south fan is the last 8 faces with the pole as first corner.
    const Mesh sphere = MakeUvSphereMesh(8, 4, 1.0);
    const auto uv = SphereProjectCornerUVs(sphere, Point3d(0, 0, 0));
    bool means = true;
    for (int i = 0; i < 8; ++i) {
      const auto& n = uv[static_cast<size_t>(i)];
      const auto& so = uv[uv.size() - 8 + static_cast<size_t>(i)];
      means = means && std::abs(n[0].x - 0.5 * (n[1].x + n[2].x)) < 1e-6 && std::abs(so[0].x - 0.5 * (so[1].x + so[2].x)) < 1e-6;
    }
    d8test::Check(means && std::abs(uv[0][0].x - 0.5625) < 1e-6 && std::abs(uv[4][0].x - 1.0625) < 1e-6, "polar triangles: the pole corner has the mean u of the other two (0.5625 for the first, 1.0625 at the seam)");
  }
  {
    // A face whose FIRST corner is the one to unwrap, with a corner just below the seam: A at longitude -170 degrees (u = 0.027778 -> 1.027778), B at +170 (u = 0.972222, stays), C on the seam
    // at latitude 10 degrees (u = 1, v = 0.555556); spread 0.972 - 0.028 > 0.5 so the corners below 0.5 get 1 added and B (0.97) does not.
    const double c10 = std::cos(10.0 * kPi / 180.0), s10 = std::sin(10.0 * kPi / 180.0);
    Mesh m;
    m.raw().m_V.Append(ON_3fPoint(float(-c10), float(-s10), 0.0f));
    m.raw().m_V.Append(ON_3fPoint(float(-c10), float(s10), 0.0f));
    m.raw().m_V.Append(ON_3fPoint(float(-c10), 0.0f, float(s10)));
    AddTri(m, 0, 1, 2);
    const auto uv = SphereProjectCornerUVs(m, Point3d(0, 0, 0));
    d8test::Check(Uv(uv[0][0], 1.0 + (-170.0 / 360.0 + 0.5), 0.5, 1e-6), "the seam face's first corner (-170 degrees) is unwrapped to 1.027778");
    d8test::Check(Uv(uv[0][1], 170.0 / 360.0 + 0.5, 0.5, 1e-6) && Uv(uv[0][2], 1.0, 0.5 + 10.0 / 180.0, 1e-6), "its other corners stay: +170 degrees 0.972222 (above 0.5, not unwrapped), the seam corner (1, 0.555556)");
    // poles that are not the last corner: [(1, 0, 0.5), +z, (0, 1, 0.5)] gives the pole the mean of 0.5 and 0.75: 0.625; [+z, +y, -z] gives both poles the u of +y (0.75), v 1 and 0.
    Mesh p2;
    p2.raw().m_V.Append(ON_3fPoint(1, 0, 0.5f));
    p2.raw().m_V.Append(ON_3fPoint(0, 0, 1));
    p2.raw().m_V.Append(ON_3fPoint(0, 1, 0.5f));
    AddTri(p2, 0, 1, 2);
    const auto u2 = SphereProjectCornerUVs(p2, Point3d(0, 0, 0));
    const double lat = 0.5 + std::atan2(0.5, 1.0) / kPi;
    d8test::Check(Uv(u2[0][0], 0.5, lat, 1e-6) && Uv(u2[0][1], 0.625, 1.0, 1e-6) && Uv(u2[0][2], 0.75, lat, 1e-6), "a pole between two ring corners takes their mean u (0.625); v follows the latitude");
    Mesh p3;
    p3.raw().m_V.Append(ON_3fPoint(0, 0, 1));
    p3.raw().m_V.Append(ON_3fPoint(0, 1, 0));
    p3.raw().m_V.Append(ON_3fPoint(0, 0, -1));
    AddTri(p3, 0, 1, 2);
    const auto u3 = SphereProjectCornerUVs(p3, Point3d(0, 0, 0));
    d8test::Check(Uv(u3[0][0], 0.75, 1.0) && Uv(u3[0][1], 0.75, 0.5) && Uv(u3[0][2], 0.75, 0.0), "two poles and one ring corner (+y, u = 0.75): both poles take u = 0.75");
  }
  {
    bool refused = false;
    try {
      SphereProjectCornerUVs(Mesh(), Point3d(std::nan(""), 0, 0));
    } catch (const std::invalid_argument&) {
      refused = true;
    }
    d8test::Check(refused, "a non-finite centre is refused");
  }
}
