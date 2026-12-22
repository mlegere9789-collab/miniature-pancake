// SQ25 repair squad r1: extra assertions for the interface rows whose gate survivors were real gaps (ux_sq23.h).
//   D8-REVIT-CENSUS-0772 (reset target), D8-BLENDER-VIEW3D-0064 (zoom view): a camera is valid only when every number is finite, whatever the
//     projection, and validity of the up direction does not depend on how long the up vector is (a direction has no length).
//   D8-AUTOCAD-CENSUS-0888 (incremental save percentage): the setting text is exactly one line; blank lines are refused; a whole number is a whole
//     number however many leading zeros it has.
//
// Oracle: hand-worked numbers. Camera: target (4, 2, 1), eye (10, 10, 5), so the eye is (6, 8, 4) from the target; zoom 2 halves that to (3, 4, 2),
// i.e. eye (7, 6, 3); a reset to the origin keeps the eye. Up (0, 0, s) for any s > 0 is the same direction as (0, 0, 1) and the view is slanted, so the
// camera is valid for every s; the eye straight above the target (4, 2, 9) puts the view exactly along that direction, whatever s is.
#include <cmath>
#include <limits>
#include <string>

#include "dino8/kernel/ux_sq23.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

bool Near(const Point3d& p, double x, double y, double z, double tol = 1e-9) { return std::fabs(p.x - x) <= tol && std::fabs(p.y - y) <= tol && std::fabs(p.z - z) <= tol; }

ViewCamera Persp() {
  ViewCamera v;
  v.eye = Point3d(10, 10, 5);
  v.target = Point3d(4, 2, 1);
  v.up = Vector3d(0, 0, 1);
  v.fov_degrees = 40.0;
  return v;
}

}  // namespace

D8_EXTRA_TEST(Sq25R1CameraValidityDoesNotDependOnTheLengthOfTheUpVector) {
  // A direction has no length: the same slanted view with up (0, 0, s) is valid for every s > 0 from 1e-12 to 1e12 and both operations work on it.
  for (double s : {1e-12, 1e-9, 1e-6, 1e-3, 1.0, 1e3, 1e6, 1e12}) {
    ViewCamera a = Persp();
    a.up = Vector3d(0, 0, s);
    const auto r = ResetViewTarget(a, Point3d(0, 0, 0));
    const auto z = ZoomView(a, 2.0);
    const std::string tag = "up length " + std::to_string(s);
    d8test::Check(r && Near(r->target, 0, 0, 0) && Near(r->eye, 10, 10, 5), ("reset target accepts the slanted view, " + tag).c_str());
    d8test::Check(z && Near(z->eye, 7, 6, 3) && Near(z->target, 4, 2, 1), ("zoom 2 accepts the slanted view and puts the eye at (7, 6, 3), " + tag).c_str());
    // The eye straight above the target: the view runs exactly along the up direction, so it is refused at every length of the vector.
    ViewCamera along = a;
    along.eye = Point3d(4, 2, 9);
    d8test::Check(!ZoomView(along, 2.0) && !ResetViewTarget(along, Point3d(4, 2, 1)), ("a view exactly along the up direction is refused, " + tag).c_str());
  }
}

D8_EXTRA_TEST(Sq25R1EveryNumberOfAPerspectiveCameraMustBeFinite) {
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  // The orthographic half height is a number of the camera whatever the projection: a perspective camera that carries a NaN or infinite one is not valid.
  ViewCamera h = Persp();
  h.ortho_half_height = nan;
  const bool nan_h = !ResetViewTarget(h, Point3d(0, 0, 0)) && !ZoomView(h, 2.0);
  h.ortho_half_height = inf;
  const bool inf_h = !ResetViewTarget(h, Point3d(0, 0, 0)) && !ZoomView(h, 2.0);
  h.ortho_half_height = -inf;
  const bool ninf_h = !ResetViewTarget(h, Point3d(0, 0, 0)) && !ZoomView(h, 2.0);
  d8test::Check(nan_h && inf_h && ninf_h, "a perspective camera with a NaN or infinite half height is refused by reset target and zoom");
  // The control: the same camera with a finite half height (even 0 or negative, it is unused for a perspective view) is accepted.
  ViewCamera ok = Persp();
  ok.ortho_half_height = 7.5;
  d8test::Check(ResetViewTarget(ok, Point3d(0, 0, 0)) && ZoomView(ok, 2.0), "the same camera with a finite half height is accepted");
  // Every other number: NaN or infinity in the eye, target, up or field of view is refused.
  int refused = 0, tried = 0;
  for (double bad : {nan, inf}) {
    for (int k = 0; k < 6; ++k) {
      ViewCamera v = Persp();
      switch (k) {
        case 0: v.eye.x = bad; break;
        case 1: v.eye.z = bad; break;
        case 2: v.target.y = bad; break;
        case 3: v.up.z = bad; break;
        case 4: v.up.x = bad; break;
        default: v.fov_degrees = bad; break;
      }
      ++tried;
      if (!ResetViewTarget(v, Point3d(0, 0, 0)) && !ZoomView(v, 2.0)) ++refused;
    }
  }
  d8test::Check(tried == 12 && refused == 12, "NaN or infinity in the eye, target, up direction or field of view is refused by both operations");
}

D8_EXTRA_TEST(Sq25R1ZoomViewRefusesAFieldOfViewOutsideZeroToOneEightyDegrees) {
  // A perspective field of view is an angle strictly between 0 and 180 degrees: 0, 180, negative angles and beyond are refused by zoom (the view is not valid);
  // just inside either end (0.001 and 179.999 degrees) it is fine and the eye still goes to (7, 6, 3) for factor 2 on the eye (10, 10, 5), target (4, 2, 1).
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  int refused = 0, tried = 0;
  for (double fov : {0.0, -0.0, -1e-9, -10.0, 180.0, 180.0001, 181.0, 360.0, -180.0, nan, inf, -inf}) {
    ViewCamera v = Persp();
    v.fov_degrees = fov;
    ++tried;
    if (!ZoomView(v, 2.0) && !ZoomView(v, 1.0) && !ResetViewTarget(v, Point3d(0, 0, 0))) ++refused;
  }
  d8test::Check(tried == 12 && refused == 12, "a field of view of 0, 180 or more, below 0 or not finite is refused by zoom and by reset target");
  for (double fov : {0.001, 1.0, 89.999, 90.0, 179.0, 179.999}) {
    ViewCamera v = Persp();
    v.fov_degrees = fov;
    const auto z = ZoomView(v, 2.0);
    d8test::Check(z && Near(z->eye, 7, 6, 3) && z->fov_degrees == fov, (std::string("a field of view of ") + std::to_string(fov) + " degrees is valid, the eye goes to (7, 6, 3)").c_str());
  }
}

D8_EXTRA_TEST(Sq25R1IncrementalSaveTextIsOneLineAndReadsLeadingZeros) {
  IncrementalSavePolicy r;
  r.SetPercent(33);
  // "a final line break is allowed, blank lines are not": any further line break is refused, wherever the digits are, and the value stays 33.
  const char* bad[] = {"incremental_save_percent=5\n\n", "incremental_save_percent=\n5", "incremental_save_percent=5\n \n", "\nincremental_save_percent=5", "incremental_save_percent=\n5\n",
                       "incremental_save_percent=\n\n5", "incremental_save_percent=5\r\n\r\n", "incremental_save_percent=\n"};
  bool all_refused = true;
  for (const char* b : bad) {
    if (IncrementalSavePolicy::FromText(b, r) || r.Percent() != 33) { all_refused = false; d8test::Check(false, (std::string("must be refused: ") + b).c_str()); }
  }
  d8test::Check(all_refused, "text with a blank line or a line break inside is refused and leaves the value");
  // One line with its final break is fine (control for the loop above), also with blanks.
  d8test::Check(IncrementalSavePolicy::FromText("incremental_save_percent=5\n", r) && r.Percent() == 5, "one line and its final line break is read");
  // Leading zeros keep the whole number (007 is 7, 050 is 50, 100 spelled 0100 is 100): nine digits are fine and the value is what the digits say.
  d8test::Check(IncrementalSavePolicy::FromText("incremental_save_percent=007", r) && r.Percent() == 7 && IncrementalSavePolicy::FromText("incremental_save_percent=050\n", r) && r.Percent() == 50 && IncrementalSavePolicy::FromText("incremental_save_percent=0100", r) && r.Percent() == 100, "leading zeros are read: 007 is 7, 050 is 50, 0100 is 100");
  d8test::Check(IncrementalSavePolicy::FromText("incremental_save_percent=000000050", r) && r.Percent() == 50 && IncrementalSavePolicy::FromText("incremental_save_percent=00000007\n", r) && r.Percent() == 7 && IncrementalSavePolicy::FromText("incremental_save_percent=000000100", r) && r.Percent() == 100, "eight and nine digits with leading zeros are read as the number they spell");
  // Out of range stays refused however it is spelled.
  r.SetPercent(33);
  d8test::Check(!IncrementalSavePolicy::FromText("incremental_save_percent=000000101", r) && !IncrementalSavePolicy::FromText("incremental_save_percent=0101", r) && r.Percent() == 33, "101 with leading zeros is still refused");
}
