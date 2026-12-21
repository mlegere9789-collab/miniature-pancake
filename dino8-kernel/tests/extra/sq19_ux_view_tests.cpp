// SQ19 ux squad: view changes that move only the camera: pan, pan by direction, orbit and centre on a point (ux_sq19.h).
//
// Oracles, none taken from the code under test: every expected eye, target and up is worked out by hand in the comment of its case, from the right-handed
// rotation matrices about the coordinate axes (x' = x cos - y sin ... ), the camera axes of a camera looking along +y (right +x, up +z) and along -x (right +y,
// up +z), and the visible height of the plane through the target (orthographic: twice the half height; perspective with a 90 degree field: twice the distance).
#include <cmath>
#include <limits>
#include <optional>
#include <string>

#include "dino8/kernel/ux_sq19.h"
#include "test_registry.h"

namespace {

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;
using namespace dino8::kernel::ux;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(const Point3d& p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
bool NearV(const Vector3d& p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

const double kNaN = std::numeric_limits<double>::quiet_NaN();
const double kInf = std::numeric_limits<double>::infinity();

// Eye (0, -10, 0) looking at the origin, up +z: looking along +y, so the picture's right is +x and its up is +z.
ViewCamera Ortho() {
  ViewCamera c;
  c.eye = Point3d(0, -10, 0);
  c.target = Point3d(0, 0, 0);
  c.up = Vector3d(0, 0, 1);
  c.orthographic = true;
  c.ortho_half_height = 2.0;
  return c;
}

ViewCamera Persp90() {
  ViewCamera c = Ortho();
  c.orthographic = false;
  c.fov_degrees = 90.0;   // tan(45 degrees) = 1: half the visible height on the target plane equals the distance, 10
  return c;
}

// Eye (10, 0, 0) looking at the origin: looking along -x, so the picture's right is forward x up = (-1,0,0) x (0,0,1) = (0, 1, 0).
ViewCamera LookingAlongMinusX() {
  ViewCamera c = Ortho();
  c.eye = Point3d(10, 0, 0);
  return c;
}

// Eye (0, -10, 0) looking along +y with the up direction +x (a camera rolled a quarter turn): right = forward x up = (0,1,0) x (1,0,0) = (0, 0, -1) and the
// picture's up = right x forward = (0,0,-1) x (0,1,0) = (1, 0, 0).
ViewCamera Rolled() {
  ViewCamera c = Ortho();
  c.up = Vector3d(1, 0, 0);
  return c;
}

// Eye (0, 0, -10) looking along +z with up +y: right = (0,0,1) x (0,1,0) = (-1, 0, 0) and the picture's up = (-1,0,0) x (0,0,1) = (0, 1, 0).
ViewCamera FromBelow() {
  ViewCamera c = Ortho();
  c.eye = Point3d(0, 0, -10);
  c.up = Vector3d(0, 1, 0);
  return c;
}

bool Same(const ViewCamera& a, const ViewCamera& b) {
  return a.eye == b.eye && a.target == b.target && a.up == b.up && a.orthographic == b.orthographic && a.fov_degrees == b.fov_degrees && a.ortho_half_height == b.ortho_half_height;
}

// Every field other than eye, target and up (and those only when `keep_up`) is as in the input.
bool ProjectionKept(const ViewCamera& in, const ViewCamera& out) { return in.orthographic == out.orthographic && in.fov_degrees == out.fov_degrees && in.ortho_half_height == out.ortho_half_height; }

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-VIEW3D-0020: Pan View.
D8_EXTRA_TEST(Sq19UxPanViewFollowsThePointer) {
  const ViewCamera o = Ortho();
  const ViewCamera before = o;
  // Orthographic, half height 2, viewport 400 px high: 4 / 400 = 0.01 world units per pixel.
  // Drag right 100 px: the picture follows, so eye and target move -100 x 0.01 = -1 along the right axis (+x).
  auto r = PanView(o, 100, 0, 400);
  Chk(r && NearP(r->eye, -1, -10, 0) && NearP(r->target, -1, 0, 0), "a drag of 100 px to the right moves eye and target by -1 along x");
  // Drag up 50 px (dy positive up): the picture goes up, the camera goes down: -50 x 0.01 = -0.5 along up (+z).
  r = PanView(o, 0, 50, 400);
  Chk(r && NearP(r->eye, 0, -10, -0.5) && NearP(r->target, 0, 0, -0.5), "a drag of 50 px up moves them by -0.5 along z");
  // Drag left 200 and down 100: +2 along x and +1 along z.
  r = PanView(o, -200, -100, 400);
  Chk(r && NearP(r->eye, 2, -10, 1) && NearP(r->target, 2, 0, 1), "a drag of 200 px left and 100 px down moves them by (+2, 0, +1)");
  // The scale follows the viewport height: the same drag in a viewport 200 px high is twice as long (4 / 200 = 0.02 per pixel).
  r = PanView(o, 100, 0, 200);
  Chk(r && NearP(r->target, -2, 0, 0), "in a viewport 200 px high the same drag moves -2");
  // The scale follows the half height: half height 1 gives 2 / 400 = 0.005 per pixel.
  ViewCamera narrow = o;
  narrow.ortho_half_height = 1.0;
  r = PanView(narrow, 100, 0, 400);
  Chk(r && NearP(r->target, -0.5, 0, 0) && r->ortho_half_height == 1.0, "half height 1: the 100 px drag moves -0.5");
  // Perspective with a 90 degree field at distance 10: visible height 20, 20 / 200 = 0.1 per pixel; 10 px right moves -1. At distance 20 it is twice as much.
  r = PanView(Persp90(), 10, 0, 200);
  Chk(r && NearP(r->eye, -1, -10, 0) && NearP(r->target, -1, 0, 0), "perspective, 90 degrees, distance 10: 10 px at 0.1 per pixel moves -1");
  ViewCamera far = Persp90();
  far.eye = Point3d(0, -20, 0);
  r = PanView(far, 10, 0, 200);
  Chk(r && NearP(r->target, -2, 0, 0), "at distance 20 the same drag moves -2");
  // The axes come from the camera: looking along -x the right axis is +y, so a drag right moves them -1 along y.
  r = PanView(LookingAlongMinusX(), 100, 0, 400);
  Chk(r && NearP(r->eye, 10, -1, 0) && NearP(r->target, 0, -1, 0), "looking along -x a drag to the right moves them by -1 along y");
  // An up direction that is not at right angles to the view gives the same pan as the exact one: up (0, 1, 1) is up +z once the view part is removed.
  ViewCamera tilted = o;
  tilted.up = Vector3d(0, 1, 1);
  r = PanView(tilted, 100, 50, 400);
  Chk(r && NearP(r->eye, -1, -10, -0.5) && NearP(r->target, -1, 0, -0.5), "an up direction (0, 1, 1) gives the same pan as +z: (-1, 0, -0.5)");
  Chk(r && r->up == Vector3d(0, 1, 1) && ProjectionKept(o, *r), "the up direction and the projection are kept as they were");
  // A camera rolled a quarter turn (up +x, right -z): a drag of 100 px right and 50 px up moves -1 x right - 0.5 x up = (0, 0, +1) + (-0.5, 0, 0).
  r = PanView(Rolled(), 100, 50, 400);
  Chk(r && NearP(r->eye, -0.5, -10, 1) && NearP(r->target, -0.5, 0, 1), "a camera with up +x: the drag (100, 50) moves them by (-0.5, 0, +1)");
  // A camera looking up along +z (right -x, up +y): the drag (100, 50) moves them -1 x right - 0.5 x up = (+1, 0, 0) + (0, -0.5, 0).
  r = PanView(FromBelow(), 100, 50, 400);
  Chk(r && NearP(r->eye, 1, -0.5, -10) && NearP(r->target, 1, -0.5, 0), "a camera looking along +z with up +y: the drag (100, 50) moves them by (+1, -0.5, 0)");
  // No drag: the same camera. The input is never changed.
  r = PanView(o, 0, 0, 400);
  Chk(r && Same(*r, o), "no drag: the same camera");
  Chk(Same(o, before), "the input camera is as it was after all of these");
  // Refusals.
  Chk(!PanView(o, 1, 1, 0) && !PanView(o, 1, 1, -5) && !PanView(o, 1, 1, kNaN) && !PanView(o, 1, 1, kInf), "a viewport height of 0, below 0, NaN or infinite is refused");
  Chk(!PanView(o, kNaN, 1, 400) && !PanView(o, 1, kNaN, 400) && !PanView(o, kInf, 1, 400) && !PanView(o, 1, -kInf, 400), "a drag that is NaN or infinite is refused");
  ViewCamera bad = o;
  bad.target = bad.eye;
  Chk(!PanView(bad, 1, 1, 400), "eye on the target is refused");
  bad = o;
  bad.up = Vector3d(0, 1, 0);
  Chk(!PanView(bad, 1, 1, 400), "an up direction along the view is refused");
  bad = o;
  bad.up = Vector3d(0, 0, 0);
  Chk(!PanView(bad, 1, 1, 400), "a zero up direction is refused");
  // The up direction may be close to the view direction, down to 1e-9 of the relative cross product: (1e-7, 1, 0) is accepted (cross 1e-6 > 1e-8), (1e-11, 1, 0)
  // is refused (cross 1e-10 < 1e-8).
  bad = o;
  bad.up = Vector3d(1e-7, 1, 0);
  Chk(PanView(bad, 1, 1, 400).has_value(), "an up direction 1e-7 off the view direction is still valid");
  bad.up = Vector3d(1e-11, 1, 0);
  Chk(!PanView(bad, 1, 1, 400), "an up direction 1e-11 off the view direction is refused");
  bad = o;
  bad.ortho_half_height = 0.0;
  Chk(!PanView(bad, 1, 1, 400), "an orthographic half height of 0 is refused");
  bad = Persp90();
  bad.fov_degrees = 0.0;
  Chk(!PanView(bad, 1, 1, 400), "a field of view of 0 is refused");
  bad.fov_degrees = 180.0;
  Chk(!PanView(bad, 1, 1, 400), "a field of view of 180 is refused");
  bad = o;
  bad.eye = Point3d(kNaN, -10, 0);
  Chk(!PanView(bad, 1, 1, 400), "a NaN in the eye is refused");
}

// D8-BLENDER-VIEW3D-0057: Pan View Direction.
D8_EXTRA_TEST(Sq19UxPanViewDirectionStepsTheView) {
  const ViewCamera o = Ortho();
  // Orthographic half height 2: visible height 4; a step of 0.1 of it is 0.4.
  auto r = PanViewDirection(o, PanDirection::Right, 0.1);
  Chk(r && NearP(r->eye, 0.4, -10, 0) && NearP(r->target, 0.4, 0, 0), "Right by 0.1 of the visible height: +0.4 along x");
  r = PanViewDirection(o, PanDirection::Left, 0.1);
  Chk(r && NearP(r->eye, -0.4, -10, 0) && NearP(r->target, -0.4, 0, 0), "Left: -0.4 along x");
  r = PanViewDirection(o, PanDirection::Up, 0.1);
  Chk(r && NearP(r->eye, 0, -10, 0.4) && NearP(r->target, 0, 0, 0.4), "Up: +0.4 along z");
  r = PanViewDirection(o, PanDirection::Down, 0.1);
  Chk(r && NearP(r->eye, 0, -10, -0.4) && NearP(r->target, 0, 0, -0.4), "Down: -0.4 along z");
  // The step is a fraction of the visible height: 0.5 gives 2, 1 gives a whole picture height, 4.
  r = PanViewDirection(o, PanDirection::Right, 0.5);
  Chk(r && NearP(r->target, 2, 0, 0), "a fraction of 0.5 gives 2");
  r = PanViewDirection(o, PanDirection::Up, 1.0);
  Chk(r && NearP(r->target, 0, 0, 4), "a fraction of 1 gives the whole visible height, 4");
  // Perspective, 90 degrees, distance 10: visible height 20, a quarter is 5.
  r = PanViewDirection(Persp90(), PanDirection::Right, 0.25);
  Chk(r && NearP(r->eye, 5, -10, 0) && NearP(r->target, 5, 0, 0), "perspective at distance 10, fraction 0.25: 5 along x");
  // The directions are those of the picture: looking along -x, Right is +y and Up is still +z.
  r = PanViewDirection(LookingAlongMinusX(), PanDirection::Right, 0.1);
  Chk(r && NearP(r->eye, 10, 0.4, 0) && NearP(r->target, 0, 0.4, 0), "looking along -x, Right moves +0.4 along y");
  r = PanViewDirection(LookingAlongMinusX(), PanDirection::Up, 0.1);
  Chk(r && NearP(r->eye, 10, 0, 0.4) && NearP(r->target, 0, 0, 0.4), "looking along -x, Up moves +0.4 along z");
  // The rolled camera (right -z, up +x): Right by 0.1 moves 0.4 along -z, Up moves 0.4 along +x.
  r = PanViewDirection(Rolled(), PanDirection::Right, 0.1);
  Chk(r && NearP(r->eye, 0, -10, -0.4) && NearP(r->target, 0, 0, -0.4), "a camera with up +x: Right moves 0.4 along -z");
  r = PanViewDirection(Rolled(), PanDirection::Up, 0.1);
  Chk(r && NearP(r->eye, 0.4, -10, 0) && NearP(r->target, 0.4, 0, 0), "and Up moves 0.4 along +x");
  r = PanViewDirection(Rolled(), PanDirection::Down, 0.1);
  Chk(r && NearP(r->eye, -0.4, -10, 0), "and Down moves 0.4 along -x");
  r = PanViewDirection(FromBelow(), PanDirection::Up, 0.1);
  Chk(r && NearP(r->eye, 0, 0.4, -10) && NearP(r->target, 0, 0.4, 0), "a camera looking along +z with up +y: Up moves 0.4 along +y");
  r = PanViewDirection(FromBelow(), PanDirection::Right, 0.1);
  Chk(r && NearP(r->eye, -0.4, 0, -10), "and Right moves 0.4 along -x");
  // A step of 0 changes nothing; opposite steps cancel.
  r = PanViewDirection(o, PanDirection::Left, 0.0);
  Chk(r && Same(*r, o), "a fraction of 0: the same camera");
  const auto there = PanViewDirection(o, PanDirection::Right, 0.3);
  const auto back = there ? PanViewDirection(*there, PanDirection::Left, 0.3) : std::nullopt;
  Chk(back && NearP(back->eye, 0, -10, 0) && NearP(back->target, 0, 0, 0), "right then left by the same step is back at the start");
  Chk(there && ProjectionKept(o, *there) && there->up == o.up, "up and projection are kept");
  // Refusals.
  Chk(!PanViewDirection(o, PanDirection::Right, -0.1) && !PanViewDirection(o, PanDirection::Right, kNaN) && !PanViewDirection(o, PanDirection::Right, kInf), "a fraction below 0, NaN or infinite is refused");
  ViewCamera bad = o;
  bad.up = Vector3d(0, -2, 0);
  Chk(!PanViewDirection(bad, PanDirection::Up, 0.1), "an up direction along the view is refused");
  bad = Persp90();
  bad.fov_degrees = 200.0;
  Chk(!PanViewDirection(bad, PanDirection::Up, 0.1), "a field of view above 180 is refused");
}

// D8-BLENDER-VIEW3D-0056: View Orbit.
D8_EXTRA_TEST(Sq19UxViewOrbitTurnsTheEyeAboutTheTarget) {
  const ViewCamera o = Ortho();
  const ViewCamera before = o;
  // Yaw: R_z(theta) applied to the eye offset (0, -10, 0): x' = -y sin = 10 sin(theta), y' = y cos = -10 cos(theta). 90: (10, 0, 0); 180: (0, 10, 0); -90: (-10, 0, 0).
  auto r = OrbitView(o, 90, 0);
  Chk(r && NearP(r->eye, 10, 0, 0) && NearP(r->target, 0, 0, 0) && NearV(Vector3d(r->up), 0, 0, 1), "yaw 90: the eye moves to (10, 0, 0) (the right of the picture), the up stays +z");
  r = OrbitView(o, 180, 0);
  Chk(r && NearP(r->eye, 0, 10, 0), "yaw 180: (0, 10, 0)");
  r = OrbitView(o, -90, 0);
  Chk(r && NearP(r->eye, -10, 0, 0), "yaw -90: (-10, 0, 0)");
  r = OrbitView(o, 30, 0);
  Chk(r && NearP(r->eye, 5.0, -8.660254037844386, 0), "yaw 30: (10 sin 30, -10 cos 30, 0) = (5, -8.6603, 0)");
  r = OrbitView(o, 360, 0);
  Chk(r && NearP(r->eye, 0, -10, 0, 1e-9), "yaw 360: back at the start");
  // Pitch about the right axis, positive raises the eye: 90 gives (0, 0, 10) with up (0, 1, 0) (looking down, the picture's up is the old forward).
  r = OrbitView(o, 0, 90);
  Chk(r && NearP(r->eye, 0, 0, 10) && NearV(Vector3d(r->up), 0, 1, 0), "pitch 90: the eye is above (0, 0, 10), the up direction is +y");
  r = OrbitView(o, 0, -90);
  Chk(r && NearP(r->eye, 0, 0, -10) && NearV(Vector3d(r->up), 0, -1, 0), "pitch -90: the eye is below (0, 0, -10), the up direction is -y");
  r = OrbitView(o, 0, 180);
  Chk(r && NearP(r->eye, 0, 10, 0) && NearV(Vector3d(r->up), 0, 0, -1), "pitch 180: over the top to (0, 10, 0), upside down (up -z)");
  // Pitch 30: eye (0, -10 cos 30, 10 sin 30) = (0, -8.6603, 5), up (0, sin 30, cos 30) = (0, 0.5, 0.8660).
  r = OrbitView(o, 0, 30);
  Chk(r && NearP(r->eye, 0, -8.660254037844386, 5.0) && NearV(Vector3d(r->up), 0, 0.5, 0.8660254037844386), "pitch 30: eye (0, -8.6603, 5), up (0, 0.5, 0.8660)");
  // Yaw 30 then pitch 30: the pitch axis is the turned right axis (cos 30, sin 30, 0): eye (4.3301, -7.5, 5), up (-0.25, 0.4330, 0.8660).
  r = OrbitView(o, 30, 30);
  Chk(r && NearP(r->eye, 4.330127018922193, -7.5, 5.0) && NearV(Vector3d(r->up), -0.25, 0.4330127018922193, 0.8660254037844386), "yaw 30 then pitch 30: eye (4.3301, -7.5, 5), up (-0.25, 0.4330, 0.8660)");
  // Yaw 90 then pitch 90: eye (0, 0, 10), up (-1, 0, 0): looking down having come from +x, the picture's up points away from where the eye came from.
  r = OrbitView(o, 90, 90);
  Chk(r && NearP(r->eye, 0, 0, 10) && NearV(Vector3d(r->up), -1, 0, 0), "yaw 90 then pitch 90: eye (0, 0, 10), up (-1, 0, 0)");
  // The distance, the target and the projection stay; the up direction is a unit vector.
  r = OrbitView(o, 37.5, -12.25);
  Chk(r && Near(Point3d(r->eye).DistanceTo(r->target), 10.0) && NearP(r->target, 0, 0, 0) && Near(r->up.Length(), 1.0) && ProjectionKept(o, *r), "any turn keeps the distance 10, the target, a unit up vector and the projection");
  // From another side: looking along -x (right is +y), yaw 90 moves the eye towards the right: (10, 0, 0) -> (0, 10, 0).
  r = OrbitView(LookingAlongMinusX(), 90, 0);
  Chk(r && NearP(r->eye, 0, 10, 0), "looking along -x, yaw 90 moves the eye to (0, 10, 0), the right of that picture");
  // The rolled camera (up +x, right -z): yaw 90 turns about +x: the eye offset (0, -10, 0) goes to (0, 0, -10), the right of that picture; pitch is checked below.
  r = OrbitView(Rolled(), 90, 0);
  Chk(r && NearP(r->eye, 0, 0, -10) && NearV(Vector3d(r->up), 1, 0, 0), "a camera with up +x: yaw 90 moves the eye to (0, 0, -10), the up stays +x");
  // Pitch 90 about the right axis (0,0,-1) with the sense that raises the eye along the picture's up (+x): the eye offset (0, -10, 0) goes to (10, 0, 0) and the up
  // direction to (0, 1, 0).
  r = OrbitView(Rolled(), 0, 90);
  Chk(r && NearP(r->eye, 10, 0, 0) && NearV(Vector3d(r->up), 0, 1, 0), "a camera with up +x: pitch 90 raises the eye to (10, 0, 0) and turns the up direction to +y");
  // A camera round a target that is not the origin turns about the target: eye (6, 2, 3) about (5, 2, 3) yawing 90: offset (1, 0, 0) -> (0, 1, 0).
  ViewCamera off = o;
  off.eye = Point3d(6, 2, 3);
  off.target = Point3d(5, 2, 3);
  // looking along -x here, so the right axis is +y and the up +z; R_z(90)(1, 0, 0) = (0, 1, 0).
  r = OrbitView(off, 90, 0);
  Chk(r && NearP(r->eye, 5, 3, 3) && NearP(r->target, 5, 2, 3), "about a target at (5, 2, 3) the eye turns to (5, 3, 3)");
  r = OrbitView(off, 0, 0);
  Chk(r && NearP(r->eye, 6, 2, 3) && NearP(r->target, 5, 2, 3), "no turn about a target at (5, 2, 3): the eye stays at (6, 2, 3)");
  r = OrbitView(off, 0, 90);
  Chk(r && NearP(r->eye, 5, 2, 4) && NearP(r->target, 5, 2, 3), "pitch 90 about a target at (5, 2, 3): the eye rises to (5, 2, 4)");
  // A given up that is not at right angles to the view is replaced by the camera's own up: (0, 1, 1) is +z.
  ViewCamera tilted = o;
  tilted.up = Vector3d(0, 1, 1);
  r = OrbitView(tilted, 90, 0);
  Chk(r && NearP(r->eye, 10, 0, 0) && NearV(Vector3d(r->up), 0, 0, 1), "an up direction (0, 1, 1) turns about the true up (+z): the same eye as +z, up (0, 0, 1)");
  // An inclined camera, eye (0, -6, 8) looking at the origin with up +z: forward (0, 0.6, -0.8), right (1, 0, 0), the picture's up (0, 0.8, 0.6); the eye offset is at
  // right angles to that up. Yaw 90 turns the offset about the up: up x offset = (0, 0.8, 0.6) x (0, -6, 8) = (10, 0, 0): eye (10, 0, 0), the up stays and the right
  // turns to up x right = (0, 0.6, -0.8). Pitch 90 on the original raises the eye about -right: (-1, 0, 0) x (0, -6, 8) = (0, 8, 6): eye (0, 8, 6) and the up becomes
  // (-1, 0, 0) x (0, 0.8, 0.6) = (0, 0.6, -0.8). Both: raise the eye (10, 0, 0) about -(0, 0.6, -0.8): (0, -0.6, 0.8) x (10, 0, 0) = (0, 8, 6), up (-1, 0, 0).
  ViewCamera inclined = o;
  inclined.eye = Point3d(0, -6, 8);
  r = OrbitView(inclined, 90, 0);
  Chk(r && NearP(r->eye, 10, 0, 0) && NearV(Vector3d(r->up), 0, 0.8, 0.6), "an inclined camera: yaw 90 gives eye (10, 0, 0) and keeps the up (0, 0.8, 0.6)");
  r = OrbitView(inclined, 0, 90);
  Chk(r && NearP(r->eye, 0, 8, 6) && NearV(Vector3d(r->up), 0, 0.6, -0.8), "an inclined camera: pitch 90 gives eye (0, 8, 6) and up (0, 0.6, -0.8)");
  r = OrbitView(inclined, 90, 90);
  Chk(r && NearP(r->eye, 0, 8, 6) && NearV(Vector3d(r->up), -1, 0, 0), "an inclined camera: yaw 90 then pitch 90 gives eye (0, 8, 6) and up (-1, 0, 0)");
  // What makes a camera valid: perspective needs a field of view above 0 and below 180 (the half height is not looked at), orthographic needs a half height above 0
  // (the field of view is not looked at); the up direction may be 1e-7 but not 1e-11 off the view direction (relative cross product above 1e-9).
  ViewCamera odd = o;
  odd.fov_degrees = 0.0;
  Chk(OrbitView(odd, 10, 10).has_value(), "an orthographic camera with a field of view of 0 is valid");
  odd = Persp90();
  odd.ortho_half_height = 0.0;
  Chk(OrbitView(odd, 10, 10).has_value(), "a perspective camera with a half height of 0 is valid");
  odd.fov_degrees = 179.0;
  Chk(OrbitView(odd, 10, 10).has_value(), "a field of view of 179 degrees is valid");
  odd.fov_degrees = 180.0;
  Chk(!OrbitView(odd, 10, 10), "a field of view of 180 degrees is refused");
  odd.fov_degrees = 0.5;
  Chk(OrbitView(odd, 10, 10).has_value(), "a field of view of 0.5 degrees is valid");
  odd.fov_degrees = 0.0;
  Chk(!OrbitView(odd, 10, 10), "a field of view of 0 degrees is refused");
  odd.fov_degrees = kNaN;
  Chk(!OrbitView(odd, 10, 10), "a field of view that is not a number is refused");
  odd = o;
  odd.ortho_half_height = 0.5;
  Chk(OrbitView(odd, 10, 10).has_value(), "an orthographic half height of 0.5 is valid");
  odd.ortho_half_height = 0.0;
  Chk(!OrbitView(odd, 10, 10), "an orthographic half height of 0 is refused");
  odd.ortho_half_height = kNaN;
  Chk(!OrbitView(odd, 10, 10), "an orthographic half height that is not a number is refused");
  odd.ortho_half_height = -1.0;
  Chk(!OrbitView(odd, 10, 10), "a negative orthographic half height is refused");
  odd = o;
  odd.up = Vector3d(1e-7, 1, 0);
  Chk(OrbitView(odd, 10, 10).has_value(), "an up direction 1e-7 off the view direction is valid");
  odd.up = Vector3d(1e-11, 1, 0);
  Chk(!OrbitView(odd, 10, 10), "an up direction 1e-11 off the view direction is refused");
  odd = o;
  odd.target = Point3d(0, kNaN, 0);
  Chk(!OrbitView(odd, 10, 10), "a target that is not a number is refused");
  odd = o;
  odd.up = Vector3d(0, 0, kInf);
  Chk(!OrbitView(odd, 10, 10), "an infinite up direction is refused");
  odd = o;
  odd.up = Vector3d(0, 0, 0);
  Chk(!OrbitView(odd, 10, 10), "a zero up direction is refused");
  // Zero turn: same eye, target and projection; the input is as it was.
  r = OrbitView(o, 0, 0);
  Chk(r && NearP(r->eye, 0, -10, 0) && NearP(r->target, 0, 0, 0) && NearV(Vector3d(r->up), 0, 0, 1), "no turn: the same view");
  Chk(Same(o, before), "the input camera is as it was");
  // Perspective cameras turn the same way and keep their field of view.
  r = OrbitView(Persp90(), 90, 0);
  Chk(r && NearP(r->eye, 10, 0, 0) && r->fov_degrees == 90.0 && !r->orthographic, "a perspective camera: the same eye, the field of view kept");
  // Refusals.
  Chk(!OrbitView(o, kNaN, 0) && !OrbitView(o, 0, kNaN) && !OrbitView(o, kInf, 0) && !OrbitView(o, 0, -kInf), "a NaN or infinite angle is refused");
  ViewCamera bad = o;
  bad.eye = bad.target;
  Chk(!OrbitView(bad, 10, 10), "eye on the target is refused");
  bad = o;
  bad.up = Vector3d(0, 3, 0);
  Chk(!OrbitView(bad, 10, 10), "an up direction along the view is refused");
}

// D8-BLENDER-VIEW3D-0050: Center View to Cursor.
D8_EXTRA_TEST(Sq19UxCentreViewOnTheCursor) {
  ViewCamera o = Ortho();
  o.eye = Point3d(0, -10, 0);
  o.target = Point3d(1, 2, 3);
  const ViewCamera before = o;
  // Centre on (5, 6, 7): the move is (4, 4, 4): eye (4, -6, 4), target (5, 6, 7).
  auto r = CenterViewOn(o, Point3d(5, 6, 7));
  Chk(r && NearP(r->eye, 4, -6, 4) && NearP(r->target, 5, 6, 7), "the target moves to (5, 6, 7) and the eye by the same vector (4, 4, 4) to (4, -6, 4)");
  Chk(r && r->up == o.up && ProjectionKept(o, *r), "the up direction and the projection are kept");
  Chk(r && Near(Point3d(r->eye).DistanceTo(r->target), Point3d(o.eye).DistanceTo(o.target)), "the distance from eye to target is kept");
  // The viewing offset target - eye is kept: (1, 2, 3) - (0, -10, 0) = (1, 12, 3), and for the result (5, 6, 7) - (4, -6, 4) = (1, 12, 3).
  Chk(r && Near(r->target.x - r->eye.x, 1.0) && Near(r->target.y - r->eye.y, 12.0) && Near(r->target.z - r->eye.z, 3.0), "the viewing offset (1, 12, 3) is kept");
  // Already centred: no change. Negative coordinates.
  r = CenterViewOn(o, Point3d(1, 2, 3));
  Chk(r && Same(*r, o), "a point at the target: the same camera");
  r = CenterViewOn(o, Point3d(-1, -2, -3));
  Chk(r && NearP(r->target, -1, -2, -3) && NearP(r->eye, -2, -14, -6), "to (-1, -2, -3): the move (-2, -4, -6) puts the eye at (-2, -14, -6)");
  // A perspective camera too.
  ViewCamera p = Persp90();
  r = CenterViewOn(p, Point3d(0, 0, 4));
  Chk(r && NearP(r->eye, 0, -10, 4) && NearP(r->target, 0, 0, 4) && r->fov_degrees == 90.0 && !r->orthographic, "a perspective camera: up 4 along z, the field of view kept");
  Chk(Same(o, before), "the input camera is as it was");
  // Refusals.
  Chk(!CenterViewOn(o, Point3d(kNaN, 0, 0)) && !CenterViewOn(o, Point3d(0, kInf, 0)) && !CenterViewOn(o, Point3d(0, 0, -kInf)), "a point that is not finite is refused");
  ViewCamera bad = o;
  bad.target = bad.eye;
  Chk(!CenterViewOn(bad, Point3d(0, 0, 0)), "eye on the target is refused");
  bad = o;
  bad.up = Vector3d(kNaN, 0, 1);
  Chk(!CenterViewOn(bad, Point3d(0, 0, 0)), "a NaN up direction is refused");
}
