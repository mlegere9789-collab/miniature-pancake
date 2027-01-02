// SQ18 r1: repair tests for three spot-light / material rows of include/dino8/kernel/outscape_shade.h:
// D8-ENSCAPE-LIGHT-0005 (the spot cone has no jump at either edge), D8-ENSCAPE-MATERIAL-0006 (a metal does not move with the specular control) and
// D8-ENSCAPE-MATERIAL-0010 (strength 0 removes the perturbation even for a texel that is degenerate once its tilt is removed). Every expected value is
// derived in the comment above its test.
#include <cmath>

#include "dino8/kernel/outscape_shade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

bool Near18s(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-ENSCAPE-LIGHT-0005. A spot with inner angle 20 degrees and outer angle 40 degrees (delta = 0.3490659 rad) has full strength inside the inner angle and none beyond the outer one, and no
// step at either edge: just past the inner edge (by 1e-9 rad) the strength has lost at most 3 (1e-9 / delta)^2 = 2.5e-17 of its full value (a smooth ramp leaves the edge with zero slope), so
// it is above 1 - 1e-12; just inside the outer edge it is at most 3 (1e-9 / delta)^2 = 2.5e-17, below 1e-12. A ramp that restarted at the inner edge with a different scale would lose a visible share
// at once. Negative control: a linear ramp loses 1e-9 / delta = 2.9e-9 of its value at once (so 1 - 2.9e-9 < 1 - 1e-12).
D8_EXTRA_TEST(Sq18R1SpotConeHasNoStepAtEitherEdge) {
  const double in = 20.0 * 3.14159265358979323846 / 180.0, out = 40.0 * 3.14159265358979323846 / 180.0, delta = out - in;
  d8test::Check(SpotConeFalloff(in + 1e-9, in, out) > 1.0 - 1e-12 && SpotConeFalloff(in + 1e-9, in, out) <= 1.0, "spot cone: no step just past the inner edge (value within 1e-12 of full strength)");
  d8test::Check(SpotConeFalloff(out - 1e-9, in, out) < 1e-12 && SpotConeFalloff(out - 1e-9, in, out) >= 0.0, "spot cone: no step just inside the outer edge (value below 1e-12)");
  d8test::Check(1.0 - 1e-9 / delta < 1.0 - 1e-12, "spot cone negative control: a linear ramp would step by 2.9e-9 at the inner edge");
}

// D8-ENSCAPE-MATERIAL-0006. The metallic amount blends from the dielectric reflectance 0.08 x specular to the base colour, and a full metal ignores the specular control. Base colour (0.3, 0.7, 0.9):
// metallic 1 gives the base colour exactly at specular 0, 0.2 and 0.9, in every channel; metallic 0.5 at specular 0.5 (dielectric 0.04) gives (0.5 x 0.04 + 0.5 x base) = (0.17, 0.37, 0.47);
// metallic 0.25 at specular 1 (dielectric 0.08) gives (0.75 x 0.08 + 0.25 x base) = (0.135, 0.235, 0.285). Negative control: the dielectric value 0.04 is not the metal's.
D8_EXTRA_TEST(Sq18R1MetalIgnoresTheSpecularControl) {
  const Rgb3 base{0.3, 0.7, 0.9};
  bool metal = true;
  for (double s : {0.0, 0.2, 0.9}) {
    const Rgb3 f = MaterialF0(base, 1.0, s);
    if (!Near18s(f.r, 0.3, 1e-15) || !Near18s(f.g, 0.7, 1e-15) || !Near18s(f.b, 0.9, 1e-15)) metal = false;
  }
  d8test::Check(metal, "specular: a full metal reflects its base colour in every channel whatever the specular control");
  const Rgb3 h = MaterialF0(base, 0.5, 0.5), q = MaterialF0(base, 0.25, 1.0);
  d8test::Check(Near18s(h.r, 0.17, 1e-12) && Near18s(h.g, 0.37, 1e-12) && Near18s(h.b, 0.47, 1e-12), "specular: half metallic at specular 0.5 gives (0.17, 0.37, 0.47)");
  d8test::Check(Near18s(q.r, 0.135, 1e-12) && Near18s(q.g, 0.235, 1e-12) && Near18s(q.b, 0.285, 1e-12), "specular: a quarter metallic at specular 1 gives (0.135, 0.235, 0.285)");
  d8test::Check(!Near18s(MaterialF0(base, 1.0, 0.5).r, 0.04, 0.1), "specular negative control: a metal is not the 4 percent dielectric");
}

// D8-ENSCAPE-MATERIAL-0010. Strength 0 removes the perturbation of any texel: the tilt (x, y) becomes (0, 0) whatever the texel. For a texel whose z is 0.5 (n.z = 2 x 0.5 - 1 = 0) that leaves the zero vector,
// which has no direction, and the shading normal falls back to the unperturbed normal (0, 0, 1). Hand values: texel (0.9, 0.1, 0.5) at strength 0 -> (0, 0, 1) exactly; the same texel at strength 1 is
// n = (0.8, -0.8, 0) -> (0.7071068, -0.7071068, 0) (a pure sideways tilt, unit length). Negative control: the sideways texel at strength 1 is not flat.
D8_EXTRA_TEST(Sq18R1ZeroStrengthRemovesAGrazingTilt) {
  const Vec3d z0 = TangentSpaceNormal({0.9, 0.1, 0.5}, 0.0), one = TangentSpaceNormal({0.9, 0.1, 0.5}, 1.0);
  d8test::Check(z0.x == 0.0 && z0.y == 0.0 && z0.z == 1.0, "normal strength: zero strength leaves the flat normal for a texel with z = 0.5");
  d8test::Check(Near18s(one.x, 0.7071067811865476, 1e-12) && Near18s(one.y, -0.7071067811865476, 1e-12) && Near18s(one.z, 0.0, 1e-12), "normal strength: the same texel at strength 1 tilts to (0.7071, -0.7071, 0)");
  d8test::Check(!Near18s(one.z, 1.0, 0.5), "normal strength negative control: the sideways texel at strength 1 is not flat");
}

}  // namespace
