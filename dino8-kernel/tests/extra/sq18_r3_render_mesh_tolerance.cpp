// SQ18 r3 test repair: ExtractRenderMesh (geom_ops.cpp) takes a chord tolerance that must be positive and finite: 0, a negative value, NaN and infinity are refused with
// std::invalid_argument and a small positive one gives a closed mesh with faces. (Oracle: the argument contract in the function's own header comment and the definition of a
// chord tolerance, a length, which is positive.)
#include <cmath>
#include <limits>
#include <stdexcept>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq18R3ExtractRenderMeshRefusesAChordToleranceThatIsNotPositive) {
  using dino8::kernel::Brep;
  using dino8::kernel::ExtractRenderMesh;
  using dino8::kernel::Point3d;
  const Brep sphere = Brep::SphereWelded(Point3d(0, 0, 0), 2.0);
  auto refused = [&](double tol) {
    try {
      ExtractRenderMesh(sphere, tol);
    } catch (const std::invalid_argument&) {
      return true;
    }
    return false;
  };
  d8test::Check(refused(0.0) && refused(-0.1) && refused(-1e-300) && refused(std::numeric_limits<double>::quiet_NaN()) && refused(std::numeric_limits<double>::infinity()),
                "chord tolerance 0, negative, NaN and infinity are refused");
  const auto m = ExtractRenderMesh(sphere, 0.1);
  d8test::Check(m.FaceCount() > 0 && m.IsClosedManifold(), "a positive chord tolerance gives a closed mesh");
}
