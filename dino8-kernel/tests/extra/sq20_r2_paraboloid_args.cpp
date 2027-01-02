// SQ20 repair squad r2: extra assertions for D8-RHINO-SURF-0058 (parabolic surface or capped solid from focus and direction). Oracle: a paraboloid y = x^2 / (4 f) cut at depth h
// has the rim radius R = sqrt(4 f h), and the capped solid has the volume (1/2) pi R^2 h (Archimedes) whatever the axis direction is, the axis being any non-zero vector (its length
// does not matter). Arguments that do not describe a paraboloid are refused with std::invalid_argument: a zero direction, a direction with a NaN or infinite component, a focal
// length or depth that is zero, negative, NaN or infinite. The axis along +x, -x and a tilted (0.8, 0.6, 0) takes the other branch of the choice of the in-plane direction
// and must still give the same volume.
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/geom_ops.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Brep;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

template <class Fn>
bool Refused(Fn&& fn) {
  try {
    fn();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// the message of the refusal ("" when the call is not refused)
template <class Fn>
std::string RefusalMessage(Fn&& fn) {
  try {
    fn();
  } catch (const std::invalid_argument& e) {
    return e.what();
  }
  return "";
}
bool Names(const std::string& message, const char* what) { return message.find(what) != std::string::npos; }
}  // namespace

D8_EXTRA_TEST(Sq20R2ParaboloidRefusesBadArgumentsAndKeepsTheVolumeForEveryAxis) {
  using dino8::kernel::MakeParaboloid;
  const double inf = std::numeric_limits<double>::infinity(), nan = std::numeric_limits<double>::quiet_NaN();
  const Point3d focus(1, 2, 3);
  const Vector3d z(0, 0, 1);
  d8test::Check(Refused([&] { MakeParaboloid(focus, Vector3d(0, 0, 0), 1.0, 1.0, true); }), "a zero direction is refused");
  d8test::Check(Refused([&] { MakeParaboloid(focus, Vector3d(nan, 0, 1), 1.0, 1.0, true); }) && Refused([&] { MakeParaboloid(focus, Vector3d(inf, 0, 1), 1.0, 1.0, true); }), "a direction with a NaN or infinite component is refused");
  d8test::Check(Refused([&] { MakeParaboloid(focus, z, 0.0, 1.0, true); }) && Refused([&] { MakeParaboloid(focus, z, -1.0, 1.0, true); }) && Refused([&] { MakeParaboloid(focus, z, nan, 1.0, true); }) && Refused([&] { MakeParaboloid(focus, z, inf, 1.0, true); }), "a focal length of 0, below 0, NaN or infinite is refused");
  d8test::Check(Refused([&] { MakeParaboloid(focus, z, 1.0, 0.0, true); }) && Refused([&] { MakeParaboloid(focus, z, 1.0, -1.0, true); }) && Refused([&] { MakeParaboloid(focus, z, 1.0, nan, true); }) && Refused([&] { MakeParaboloid(focus, z, 1.0, inf, true); }), "a depth of 0, below 0, NaN or infinite is refused");
  // the reason names what is wrong: "the direction must be a non-zero vector" for a zero or non-finite axis, the focal length and depth for a size that is not a positive finite number
  d8test::Check(Names(RefusalMessage([&] { MakeParaboloid(focus, Vector3d(0, 0, 0), 1.0, 1.0, true); }), "a non-zero vector") && Names(RefusalMessage([&] { MakeParaboloid(focus, Vector3d(nan, 0, 1), 1.0, 1.0, true); }), "a non-zero vector") &&
                    Names(RefusalMessage([&] { MakeParaboloid(focus, Vector3d(inf, 0, 1), 1.0, 1.0, true); }), "a non-zero vector"), "a zero, NaN or infinite axis is refused with the message that the direction must be a non-zero vector (not only the later complaint of the revolve about its axis)");
  const char* sizes = "focal length and depth";
  d8test::Check(Names(RefusalMessage([&] { MakeParaboloid(focus, z, 0.0, 1.0, true); }), sizes) && Names(RefusalMessage([&] { MakeParaboloid(focus, z, -1.0, 1.0, true); }), sizes) && Names(RefusalMessage([&] { MakeParaboloid(focus, z, nan, 1.0, true); }), sizes) &&
                    Names(RefusalMessage([&] { MakeParaboloid(focus, z, inf, 1.0, true); }), sizes), "a focal length of 0, below 0, NaN or infinite is refused with a message that names the focal length and depth");
  d8test::Check(Names(RefusalMessage([&] { MakeParaboloid(focus, z, 1.0, 0.0, true); }), sizes) && Names(RefusalMessage([&] { MakeParaboloid(focus, z, 1.0, -1.0, true); }), sizes) && Names(RefusalMessage([&] { MakeParaboloid(focus, z, 1.0, nan, true); }), sizes) &&
                    Names(RefusalMessage([&] { MakeParaboloid(focus, z, 1.0, inf, true); }), sizes), "a depth of 0, below 0, NaN or infinite is refused with a message that names the focal length and depth");
  d8test::Check(Refused([&] { MakeParaboloid(focus, z, 1.0, 1.0, false); }) == false, "valid arguments are accepted");
  const double f = 0.75, h = 3.0, R = std::sqrt(4.0 * f * h), want = 0.5 * 3.14159265358979323846 * R * R * h;
  const Vector3d axes[] = {Vector3d(1, 0, 0), Vector3d(-1, 0, 0), Vector3d(0.8, 0.6, 0), Vector3d(0, 5, 0), Vector3d(0, 0, -2), Vector3d(0.3, -0.4, 0.5)};
  for (const Vector3d& a : axes) {
    const Brep solid = MakeParaboloid(focus, a, f, h, true);
    d8test::Check(solid.raw().IsValid() && solid.raw().IsSolid() && std::fabs(solid.Volume() - want) < 1e-6 * want, "capped paraboloid volume (1/2) pi R^2 h for an axis in each coordinate direction and a tilted one");
  }
}
