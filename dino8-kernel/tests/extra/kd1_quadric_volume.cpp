// KD1 defect 3: Brep::Volume() of the analytic quadrics to 1e-9 relative.
//
// Oracles (closed forms, written before running anything):
//   sphere of radius r:                       V = 4/3 pi r^3
//   torus, major radius R, minor radius r:    V = 2 pi^2 R r^2          (Pappus: the disc of area pi r^2 travels 2 pi R)
//   cylinder, radius r, height h:             V = pi r^2 h
//   cone frustum, radii r1, r2, height h:     V = pi h (r1^2 + r1 r2 + r2^2) / 3
// Before the fix Brep::Sphere(...).Volume() was 1.8e-6 relative off 4/3 pi r^3: each knot span of a rational face was integrated with one fixed
// 5 x 5 Gauss-Legendre pass, whose error on the rational (non-polynomial) integrand is of that size.
#include <cmath>
#include <cstdio>
#include <exception>
#include <string>

#include "dino8/kernel/brep.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Brep;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;
constexpr double kPi = 3.14159265358979323846;

void CheckVol(const char* name, const Brep& b, double want, double rel) {
  char msg[300];
  try {
    const double got = b.Volume();
    std::snprintf(msg, sizeof msg, "%s: Volume() = %.12g, closed form %.12g, relative error %.3e (limit %.0e)", name, got, want, (got - want) / want, rel);
    d8test::Check(std::fabs(got - want) <= rel * want, msg);
  } catch (const std::exception& e) {
    std::snprintf(msg, sizeof msg, "%s: Volume() threw %s", name, e.what());
    d8test::Check(false, msg);
  }
}
}  // namespace

D8_EXTRA_TEST(Kd1QuadricVolumesMatchTheClosedFormsTo1e9) {
  CheckVol("sphere r = 2", Brep::Sphere(Point3d(0, 0, 0), 2.0), 4.0 / 3.0 * kPi * 8.0, 1e-9);
  CheckVol("sphere r = 0.37 off the origin", Brep::Sphere(Point3d(3, -2, 5), 0.37), 4.0 / 3.0 * kPi * 0.37 * 0.37 * 0.37, 1e-9);
  CheckVol("torus R = 3, r = 1", Brep::Torus(Point3d(0, 0, 0), Vector3d(0, 0, 1), 3.0, 1.0), 2.0 * kPi * kPi * 3.0 * 1.0, 1e-9);
  CheckVol("torus R = 2.5, r = 0.75 tilted axis", Brep::Torus(Point3d(1, 1, 1), Vector3d(1, 2, 2), 2.5, 0.75), 2.0 * kPi * kPi * 2.5 * 0.75 * 0.75, 1e-9);
  CheckVol("cylinder r = 1.5, h = 4", Brep::CylinderWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 1.5, 4.0), kPi * 1.5 * 1.5 * 4.0, 1e-9);
  CheckVol("cone frustum r1 = 2, r2 = 0.5, h = 3", Brep::ConeWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 2.0, 0.5, 3.0), kPi * 3.0 * (4.0 + 1.0 + 0.25) / 3.0, 1e-9);
  CheckVol("cone r1 = 2, apex, h = 3", Brep::ConeWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 2.0, 0.0, 3.0), kPi * 4.0 * 3.0 / 3.0, 1e-9);
}
