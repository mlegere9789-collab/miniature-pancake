// SQ18 r3 test repair: mass properties of a solid whose volume is below one cubic unit, and of an inside-out one. The volume of a small closed mesh is positive and its
// moments are the textbook ones; only a negative volume (faces wound the wrong way round) is refused.
//
// Oracle: a cube of side 0.5 with its low corner at (1, 1, 1) has volume 0.125, centroid (1.25, 1.25, 1.25) and, at unit density, the moment about a centroidal axis
// m (a^2 + b^2) / 12 = 0.125 (0.25 + 0.25) / 12 = 0.0052083333; the products of inertia about the centroid vanish; the three principal moments are equal.
// The same cube with reversed faces has volume -0.125 and is refused.
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Mesh;

// Axis-aligned box of six outward-facing quads (vertex index = bit0 x + bit1 y + bit2 z); `reverse` winds every face the other way round.
Mesh QuadBox(double x0, double y0, double z0, double x1, double y1, double z1, bool reverse) {
  Mesh m;
  for (int k = 0; k < 8; ++k)
    m.raw().m_V.Append(ON_3fPoint(static_cast<float>((k & 1) ? x1 : x0), static_cast<float>((k & 2) ? y1 : y0), static_cast<float>((k & 4) ? z1 : z0)));
  const int q[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
  for (const auto& f : q) {
    ON_MeshFace face;
    for (int k = 0; k < 4; ++k) face.vi[k] = reverse ? f[3 - k] : f[k];
    m.raw().m_F.Append(face);
  }
  return m;
}
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq18R3MassPropertiesOfASolidSmallerThanOneUnit) {
  const Mesh cube = QuadBox(1, 1, 1, 1.5, 1.5, 1.5, false);
  const auto p = cube.VolumeMassProperties();
  d8test::Check(Near(p.volume, 0.125, 1e-9) && Near(cube.Volume(), 0.125, 1e-9), "cube of side 0.5: volume 0.125");
  d8test::Check(Near(p.centroid.x, 1.25, 1e-7) && Near(p.centroid.y, 1.25, 1e-7) && Near(p.centroid.z, 1.25, 1e-7), "centroid (1.25, 1.25, 1.25)");
  const double i = 0.125 * (0.25 + 0.25) / 12.0;
  d8test::Check(Near(p.ixx, i, 1e-9) && Near(p.iyy, i, 1e-9) && Near(p.izz, i, 1e-9) && Near(p.ixy, 0.0, 1e-9) && Near(p.ixz, 0.0, 1e-9) && Near(p.iyz, 0.0, 1e-9),
                "centroidal moments 0.0052083 about each axis, products of inertia zero");
  d8test::Check(Near(p.principal_moments[0], i, 1e-9) && Near(p.principal_moments[1], i, 1e-9) && Near(p.principal_moments[2], i, 1e-9), "three equal principal moments");
  d8test::Check(Near(p.radii_of_gyration[0], std::sqrt(i / 0.125), 1e-7), "radius of gyration sqrt(I / V) = sqrt(1/24)");
  const Mesh inside_out = QuadBox(1, 1, 1, 1.5, 1.5, 1.5, true);
  bool refused = false;
  try {
    inside_out.VolumeMassProperties();
  } catch (const std::invalid_argument&) {
    refused = true;
  }
  d8test::Check(refused, "the same cube wound the wrong way round (volume -0.125) is refused");
}
