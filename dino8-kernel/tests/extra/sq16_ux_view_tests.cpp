// SQ16 ux squad: view changes that never touch model data (ux_sq16.h: RollView, DollyView, ToggleProjection, FrameAllBoxes), the screen calibration of
// zoom 1 to 1 and the black or white drawing colours by background brightness.
//
// Oracles, none taken from the code under test:
//  * roll: the Rodrigues rotation of the up vector about the direction from the target to the eye, worked out by hand for each camera (cross products written
//    out), plus the unit length and right angle of the result and the composition of two rolls;
//  * dolly: points on the line eye-target at distances worked out by hand (the 3-4-12-13 quadruple gives exact coordinates);
//  * projection: the visible half height d tan(fov / 2) with tan 45 = 1 and tan 30 = 1 / sqrt 3;
//  * frame all: the bounding sphere of the union of the boxes (radius half the diagonal), eye distance radius / sin(fov / 2) with sin 45 and sin 30 known;
//  * calibration: 25.4 mm to the inch, a diagonal of 1000 pixels on 10 inches is 100 pixels per inch, unit sizes from the definitions (inch 0.0254 m);
//  * ink: WCAG 2 contrast re-derived here; the black / white switch lies between #757575 (white ink) and #767676 (black ink), found by tabulating
//    both contrast ratios by hand.
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/ux_sq16.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;
using dino8::kernel::UnitSystem;

const double kNaN = std::numeric_limits<double>::quiet_NaN();
const double kInf = std::numeric_limits<double>::infinity();
const double kPi = 3.14159265358979323846;

bool NearV(const Vector3d& v, double x, double y, double z, double tol = 1e-12) { return std::fabs(v.x - x) <= tol && std::fabs(v.y - y) <= tol && std::fabs(v.z - z) <= tol; }
bool NearP(const Point3d& v, double x, double y, double z, double tol = 1e-12) { return std::fabs(v.x - x) <= tol && std::fabs(v.y - y) <= tol && std::fabs(v.z - z) <= tol; }
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

ViewCamera Cam(Point3d eye, Point3d target, Vector3d up, bool ortho = false, double fov = 50.0, double half = 1.0) {
  ViewCamera c;
  c.eye = eye;
  c.target = target;
  c.up = up;
  c.orthographic = ortho;
  c.fov_degrees = fov;
  c.ortho_half_height = half;
  return c;
}

double RefLin(int v) {
  const double c = v / 255.0;
  return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
double RefLum(Rgb c) { return 0.2126 * RefLin(c.r) + 0.7152 * RefLin(c.g) + 0.0722 * RefLin(c.b); }
double RefContrast(Rgb a, Rgb b) {
  const double x = RefLum(a), y = RefLum(b);
  return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

// The numbers of a camera that count, checked through any one of the view changes: an angle of view above 0 and below 180 degrees, an orthographic half height above
// 0 (any size), and every number finite (also the half height of a perspective camera, which is not otherwise used).
template <class Op>
bool CameraLimitsHold(Op op) {
  auto cam = [](bool ortho, double fov, double half) { return Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), ortho, fov, half); };
  bool ok = op(cam(false, 0.5, 1.0)).has_value() && op(cam(false, 179.5, 1.0)).has_value() && op(cam(true, 50.0, 0.5)).has_value() && op(cam(true, 50.0, 1e-9)).has_value();
  ok = ok && !op(cam(false, 0.0, 1.0)) && !op(cam(false, 180.0, 1.0)) && !op(cam(false, kNaN, 1.0)) && !op(cam(false, kInf, 1.0)) && !op(cam(false, -5.0, 1.0));
  ok = ok && !op(cam(true, 50.0, 0.0)) && !op(cam(true, 50.0, -1.0)) && !op(cam(true, 50.0, kNaN)) && !op(cam(false, 50.0, kNaN)) && !op(cam(false, 50.0, kInf));
  // Eye, target and up: one coordinate that is not finite is refused, whichever it is.
  for (int k = 0; k < 9; ++k) for (double bad : {kNaN, kInf, -kInf}) {
    double c[9] = {0, -10, 0, 0, 0, 0, 0, 0, 1};
    c[k] = bad;
    ViewCamera v = cam(false, 50.0, 1.0);
    v.eye = Point3d(c[0], c[1], c[2]);
    v.target = Point3d(c[3], c[4], c[5]);
    v.up = Vector3d(c[6], c[7], c[8]);
    ok = ok && !op(v);
  }
  // The up direction: a zero up vector is refused; a tiny up vector is valid when it is not along the view (only its direction counts: here 1e-9 across the view and
  // 1e-3 along it, which is a tilt of 1e-6 of its own length).
  Vector3d zero_up(0, 0, 0);
  ok = ok && !op(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), zero_up));
  ok = ok && op(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(1e-9, -1e-3, 0))).has_value();
  return ok;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-VIEW3D-0059: View Roll.
D8_EXTRA_TEST(Sq16UxViewRoll) {
  // Looking along +y from (0, -10, 0) with up +z: the direction from target to eye is b = (0, -1, 0) and b x up = (0,-1,0) x (0,0,1) = (-1, 0, 0).
  const ViewCamera base = Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1));
  const double s = std::sqrt(0.5);
  struct Case { double deg, x, z; } cases[] = {{0, 0, 1}, {90, -1, 0}, {180, 0, -1}, {270, 1, 0}, {-90, 1, 0}, {45, -s, s}, {-45, s, s}, {360, 0, 1}, {30, -0.5, std::sqrt(3.0) / 2}, {135, -s, -s}};
  bool all = true;
  for (const Case& c : cases) {
    const auto r = RollView(base, c.deg);
    all = all && r && NearV(r->up, c.x, 0, c.z);
  }
  d8test::Check(all, "up (0, 0, 1) rolls to (-sin, 0, cos) for 0, 90, 180, 270, -90, 45, -45, 360, 30 and 135 degrees");
  const auto r90 = RollView(base, 90);
  d8test::Check(r90 && NearP(r90->eye, 0, -10, 0, 0) && NearP(r90->target, 0, 0, 0, 0) && !r90->orthographic && r90->fov_degrees == 50.0, "a roll leaves eye, target, projection and field of view as they were");
  d8test::Check(base.up.z == 1.0 && base.up.x == 0.0 && base.eye.y == -10, "the camera given is not modified");

  // The up vector is read as a direction only, and only its part at right angles to the view counts.
  d8test::Check(NearV(RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 3)), 90)->up, -1, 0, 0), "an up vector of length 3 gives a unit result");
  d8test::Check(NearV(RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 1, 1)), 90)->up, -1, 0, 0), "an up vector tilted into the viewing direction is first made level: (0, 1, 1) counts as (0, 0, 1)");

  // Other viewing directions: looking down (eye above, up +y): b = (0,0,1), b x up = (0,0,1) x (0,1,0) = (-1, 0, 0). From the +x side with up +z: b = (1,0,0), b x up = (0,-1,0).
  d8test::Check(NearV(RollView(Cam(Point3d(0, 0, 10), Point3d(0, 0, 0), Vector3d(0, 1, 0)), 90)->up, -1, 0, 0), "looking down from +z with up +y, a quarter roll gives up -x");
  d8test::Check(NearV(RollView(Cam(Point3d(10, 0, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1)), 90)->up, 0, -1, 0), "looking from +x with up +z, a quarter roll gives up -y");
  d8test::Check(NearV(RollView(Cam(Point3d(10, 0, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1)), -90)->up, 0, 1, 0), "and the opposite roll gives +y");
  // The eye and target need not be at these places: only the direction counts. Looking from (3, 4, 12) at the origin (distance 13).
  const ViewCamera tilt = Cam(Point3d(3, 4, 12), Point3d(0, 0, 0), Vector3d(0, 0, 1));
  const auto t0 = RollView(tilt, 0);
  // Level up vector: (0,0,1) - b (b . up) with b = (3,4,12)/13: = (0,0,1) - (3,4,12) 12 / 169 = (-36, -48, 25) / 169; its length is 5 x 13 / 169 = 5/13 -> unit (-36, -48, 25) / 65.
  d8test::Check(t0 && NearV(t0->up, -36.0 / 65, -48.0 / 65, 25.0 / 65, 1e-12), "a roll of 0 levels the up vector of a tilted camera: (-36, -48, 25) / 65");
  const auto t180 = RollView(tilt, 180);
  d8test::Check(t180 && NearV(t180->up, 36.0 / 65, 48.0 / 65, -25.0 / 65, 1e-12), "a half turn gives the opposite vector");
  // The roll keeps the up vector at right angles to the view and of unit length, and the angle turned is the angle asked for (checked by the dot product with the level up vector).
  bool geom = true;
  const double b[3] = {3.0 / 13, 4.0 / 13, 12.0 / 13};
  const double u0[3] = {-36.0 / 65, -48.0 / 65, 25.0 / 65};
  for (int d = -170; d <= 170; d += 20) {
    const auto r = RollView(tilt, d);
    if (!r) { geom = false; continue; }
    const double len = std::sqrt(r->up.x * r->up.x + r->up.y * r->up.y + r->up.z * r->up.z);
    const double perp = r->up.x * b[0] + r->up.y * b[1] + r->up.z * b[2];
    const double dot0 = r->up.x * u0[0] + r->up.y * u0[1] + r->up.z * u0[2];
    geom = geom && Near(len, 1.0, 1e-12) && Near(perp, 0.0, 1e-12) && Near(dot0, std::cos(d * kPi / 180), 1e-12);
  }
  d8test::Check(geom, "for rolls of -170 to 170 degrees the up vector has unit length, is level, and makes the rolled angle with the level one");
  // Two quarter turns of 45 degrees are one of 90; a roll and its opposite cancel.
  const auto a = RollView(*RollView(tilt, 45), 45), c = RollView(tilt, 90);
  d8test::Check(a && c && NearV(a->up, c->up.x, c->up.y, c->up.z, 1e-12), "45 degrees twice equals 90 degrees");
  const auto back = RollView(*RollView(tilt, 77), -77);
  d8test::Check(back && NearV(back->up, t0->up.x, t0->up.y, t0->up.z, 1e-12), "77 degrees and back cancel");
  // An orthographic camera rolls the same way and keeps its half height.
  const auto o = RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50, 4.0), 90);
  d8test::Check(o && o->orthographic && o->ortho_half_height == 4.0 && NearV(o->up, -1, 0, 0), "an orthographic camera rolls the same and keeps its half height");

  // Cameras that are not valid, and angles that are not numbers.
  d8test::Check(!RollView(Cam(Point3d(1, 1, 1), Point3d(1, 1, 1), Vector3d(0, 0, 1)), 10), "eye on the target: refused");
  d8test::Check(!RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 0)), 10), "zero up vector: refused");
  d8test::Check(!RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 5, 0)), 10) && !RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, -2, 0)), 10), "an up vector along the view (either way): refused");
  // An up vector counts as along the view when its part at right angles to the view is smaller than 1e-9 of its length.
  d8test::Check(!RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, -1e6, 1e-4)), 10) && RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, -1e6, 1e-2)), 10).has_value(),
                "an up vector of length 1e6 whose level part is 1e-4 (below 1e-9 of its length) is along the view: refused; with a level part of 1e-2 it is accepted");
  d8test::Check(!RollView(base, kNaN) && !RollView(base, kInf) && !RollView(base, -kInf), "an angle that is not finite: refused");
  d8test::Check(!RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 0.0), 10) && !RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 180.0), 10) &&
                    !RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, kNaN), 10), "a field of view of 0, 180 or not a number: refused");
  d8test::Check(!RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50, 0.0), 10) && !RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50, -1.0), 10), "an orthographic camera with half height 0 or less: refused");
  d8test::Check(!RollView(Cam(Point3d(kNaN, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1)), 10) && !RollView(Cam(Point3d(0, -10, 0), Point3d(0, kInf, 0), Vector3d(0, 0, 1)), 10) && !RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, kNaN)), 10), "eye, target or up that is not finite: refused");
  // Limits of the numbers that count: any angle of view above 0 and below 180 degrees, any positive orthographic half height, and a half height that is a number.
  d8test::Check(RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 0.5), 10) && RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 179.5), 10) &&
                    RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50, 0.5), 10) && RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50, 1e-9), 10),
                "angles of view of 0.5 and 179.5 degrees and orthographic half heights of 0.5 and 1e-9 are valid");
  d8test::Check(!RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 50, kNaN), 10) && !RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 50, kInf), 10) &&
                    !RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, kInf), 10), "a half height or an angle of view that is not finite is refused even for a perspective camera");
  d8test::Check(CameraLimitsHold([](const ViewCamera& c) { return RollView(c, 10.0); }), "angle of view 0.5 to 179.5 and any positive half height are valid; 0, 180, nan, inf, a half height of 0 or less and any coordinate that is not finite are refused");
  // A perspective camera with half height 0 is fine: that number is not used.
  d8test::Check(RollView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 50, 0.0), 10).has_value(), "a perspective camera does not need an orthographic half height");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-VIEW3D-0010: Dolly View.
D8_EXTRA_TEST(Sq16UxViewDolly) {
  const ViewCamera base = Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1));
  auto r = DollyView(base, 4);
  d8test::Check(r && NearP(r->eye, 0, -6, 0) && NearP(r->target, 0, 0, 0, 0) && NearV(r->up, 0, 0, 1, 0), "dolly 4 from distance 10 puts the eye at (0, -6, 0); target and up stay");
  r = DollyView(base, -5);
  d8test::Check(r && NearP(r->eye, 0, -15, 0), "dolly -5 moves the eye away to (0, -15, 0)");
  r = DollyView(base, 0);
  d8test::Check(r && NearP(r->eye, 0, -10, 0), "dolly 0 changes nothing");
  r = DollyView(base, 9.999);
  d8test::Check(r && NearP(r->eye, 0, -0.001, 0, 1e-9), "dolly 9.999 stops just in front of the target");
  d8test::Check(!DollyView(base, 10) && !DollyView(base, 10.5) && !DollyView(base, 1000), "dolly 10 or more would reach or pass the target: refused");
  d8test::Check(!DollyView(Cam(Point3d(1, 1, 1), Point3d(1, 1, 1), Vector3d(0, 0, 1)), -0.5) && !DollyView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 1, 0)), -1.0) && !DollyView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 0)), -1.0),
                "moving away from a camera whose eye is on the target, whose up is along the view or is zero is refused too");
  d8test::Check(!DollyView(base, kNaN) && !DollyView(base, kInf) && !DollyView(base, -kInf), "a distance that is not finite: refused");
  d8test::Check(base.eye.y == -10 && base.target.y == 0, "the camera given is not modified");

  // Along a slanted line: the eye at (3, 4, 12), target at the origin, distance 13 (the 3-4-12-13 quadruple); the eye moves along (3, 4, 12) / 13.
  const ViewCamera slant = Cam(Point3d(3, 4, 12), Point3d(0, 0, 0), Vector3d(0, 0, 1));
  r = DollyView(slant, 6.5);
  d8test::Check(r && NearP(r->eye, 1.5, 2, 6), "from (3, 4, 12) dolly 6.5 gives (1.5, 2, 6): half way to the target");
  r = DollyView(slant, -13);
  d8test::Check(r && NearP(r->eye, 6, 8, 24), "dolly -13 doubles the distance: (6, 8, 24)");
  // Not at the origin: the target (10, 20, 30), the eye 5 units away along (0, 0.6, 0.8).
  const ViewCamera off = Cam(Point3d(10, 23, 34), Point3d(10, 20, 30), Vector3d(0, 0, 1));
  r = DollyView(off, 2.5);
  d8test::Check(r && NearP(r->eye, 10, 21.5, 32) && NearP(r->target, 10, 20, 30, 0), "a target away from the origin: dolly 2.5 of 5 puts the eye at (10, 21.5, 32)");
  d8test::Check(r && r->fov_degrees == 50.0 && !r->orthographic && r->ortho_half_height == 1.0, "projection, field of view and the unused half height are kept");

  // Orthographic: the eye moves the same way, and the visible area scales by the new distance over the old.
  const ViewCamera ortho = Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50, 2.0);
  r = DollyView(ortho, 5);
  d8test::Check(r && r->orthographic && NearP(r->eye, 0, -5, 0) && Near(r->ortho_half_height, 1.0), "orthographic, dolly 5 of 10: eye at (0, -5, 0), half height 2 x 5 / 10 = 1");
  r = DollyView(ortho, -10);
  d8test::Check(r && NearP(r->eye, 0, -20, 0) && Near(r->ortho_half_height, 4.0), "orthographic, dolly -10: distance 20, half height 4");
  r = DollyView(ortho, 7.5);
  d8test::Check(r && Near(r->ortho_half_height, 0.5), "orthographic, dolly 7.5: half height 2 x 2.5 / 10 = 0.5");
  d8test::Check(!DollyView(ortho, 10), "orthographic, dolly 10: refused");

  d8test::Check(CameraLimitsHold([](const ViewCamera& c) { return DollyView(c, -1.0); }), "angle of view 0.5 to 179.5 and any positive half height are valid; 0, 180, nan, inf, a half height of 0 or less and any coordinate that is not finite are refused");
  // Invalid cameras.
  d8test::Check(!DollyView(Cam(Point3d(1, 1, 1), Point3d(1, 1, 1), Vector3d(0, 0, 1)), 0.5) && !DollyView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 0)), 1) && !DollyView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 1, 0)), 1), "eye on target, zero up, up along the view: refused");
  d8test::Check(!DollyView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 190), 1) && !DollyView(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50, 0.0), 1), "a field of view of 190 degrees, an orthographic half height of 0: refused");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-VIEW3D-0058: View Perspective/Orthographic.
D8_EXTRA_TEST(Sq16UxViewToggleProjection) {
  // Perspective with a 90 degree field of view: tan 45 = 1, so the visible half height at distance 10 is 10.
  ViewCamera p = Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 90.0, 123.0);
  auto o = ToggleProjection(p);
  d8test::Check(o && o->orthographic && Near(o->ortho_half_height, 10.0) && NearP(o->eye, 0, -10, 0, 0) && NearP(o->target, 0, 0, 0, 0), "perspective at distance 10 with a 90 degree field of view becomes orthographic with half height 10, same eye and target");
  d8test::Check(o && NearV(o->up, 0, 0, 1, 0) && o->fov_degrees == 90.0, "up direction and field of view are kept");
  // 60 degrees: tan 30 = 1 / sqrt 3, half height 10 / sqrt 3.
  p.fov_degrees = 60.0;
  o = ToggleProjection(p);
  d8test::Check(o && Near(o->ortho_half_height, 10.0 / std::sqrt(3.0), 1e-12), "with 60 degrees the half height is 10 / sqrt 3 = 5.7735");
  // Slanted view: distance 13 at 90 degrees.
  o = ToggleProjection(Cam(Point3d(3, 4, 12), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 90.0));
  d8test::Check(o && Near(o->ortho_half_height, 13.0) && NearP(o->eye, 3, 4, 12, 0), "from (3, 4, 12) the distance is 13, so the half height is 13");

  // Orthographic back to perspective: the eye goes to the distance half height / tan(fov / 2) along the same direction.
  ViewCamera q = Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 90.0, 2.0);
  auto per = ToggleProjection(q);
  d8test::Check(per && !per->orthographic && NearP(per->eye, 0, -2, 0) && NearP(per->target, 0, 0, 0, 0), "orthographic half height 2 at 90 degrees becomes perspective with the eye at distance 2: (0, -2, 0)");
  q.fov_degrees = 60.0;
  per = ToggleProjection(q);
  d8test::Check(per && NearP(per->eye, 0, -2.0 * std::sqrt(3.0), 0), "at 60 degrees the distance is 2 sqrt 3 = 3.4641");
  per = ToggleProjection(Cam(Point3d(3, 4, 12), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 90.0, 6.5));
  d8test::Check(per && NearP(per->eye, 1.5, 2, 6), "orthographic half height 6.5 at 90 degrees: eye at distance 6.5 along (3, 4, 12) / 13 = (1.5, 2, 6)");
  per = ToggleProjection(Cam(Point3d(10, 23, 34), Point3d(10, 20, 30), Vector3d(0, 0, 1), true, 90.0, 10.0));
  d8test::Check(per && NearP(per->eye, 10, 26, 38), "a target away from the origin: distance 10 along (0, 0.6, 0.8) gives (10, 26, 38)");

  // Round trip: perspective, orthographic, perspective gives the starting camera back.
  const ViewCamera start = Cam(Point3d(3, 4, 12), Point3d(1, 1, 1), Vector3d(0, 0, 1), false, 37.5);
  const auto there = ToggleProjection(start);
  const auto again = there ? ToggleProjection(*there) : std::nullopt;
  d8test::Check(again && !again->orthographic && NearP(again->eye, 3, 4, 12, 1e-12) && NearP(again->target, 1, 1, 1, 0) && again->fov_degrees == 37.5, "perspective to orthographic and back returns the original eye, target and field of view");
  d8test::Check(there && Near(there->ortho_half_height, std::sqrt(4.0 + 9.0 + 121.0) * std::tan(0.5 * 37.5 * kPi / 180), 1e-12), "the intermediate half height is distance x tan(fov / 2) = sqrt 134 tan 18.75 degrees");
  // The input is not modified.
  d8test::Check(!start.orthographic && start.ortho_half_height == 1.0, "the camera given is not modified");
  d8test::Check(CameraLimitsHold([](const ViewCamera& c) { return ToggleProjection(c); }), "angle of view 0.5 to 179.5 and any positive half height are valid; 0, 180, nan, inf, a half height of 0 or less and any coordinate that is not finite are refused");
  // Refusals.
  d8test::Check(!ToggleProjection(Cam(Point3d(0, 0, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1))) && !ToggleProjection(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 0.0)) &&
                    !ToggleProjection(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 180.0)) && !ToggleProjection(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50.0, 0.0)) &&
                    !ToggleProjection(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 1, 0))), "eye on target, field of view 0 or 180, orthographic half height 0, up along the view: refused");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-VIEW3D-0046: Frame All.
D8_EXTRA_TEST(Sq16UxViewFrameAll) {
  const Box3 cube{-1, -1, -1, 1, 1, 1};   // diagonal 2 sqrt 3, radius sqrt 3
  ViewCamera p = Cam(Point3d(0, -10, 0), Point3d(5, 5, 5), Vector3d(0, 0, 1), false, 90.0);
  auto r = FrameAllBoxes(p, {cube});
  // The viewing direction (target to eye) before: (-5, -15, -5) normalised; the eye goes to distance sqrt 3 / sin 45 = sqrt 6 from the new target (the origin) along it.
  const double n = std::sqrt(25.0 + 225.0 + 25.0);
  const double d = std::sqrt(6.0);
  d8test::Check(r && NearP(r->target, 0, 0, 0, 1e-12) && NearP(r->eye, d * -5 / n, d * -15 / n, d * -5 / n, 1e-12), "a cube of side 2 at the origin, 90 degrees: target (0, 0, 0), eye at distance sqrt 6 along the old viewing direction");
  d8test::Check(r && !r->orthographic && r->fov_degrees == 90.0 && NearV(r->up, 0, 0, 1, 0), "projection, field of view and up are kept");
  p.fov_degrees = 60.0;
  r = FrameAllBoxes(p, {cube});
  d8test::Check(r && NearP(r->eye, 2 * std::sqrt(3.0) * -5 / n, 2 * std::sqrt(3.0) * -15 / n, 2 * std::sqrt(3.0) * -5 / n, 1e-12), "at 60 degrees the distance is sqrt 3 / sin 30 = 2 sqrt 3");

  // The union of several boxes: the cube at (10..12) and the cube at (-2..0): union (-2..12), centre 5, diagonal 14 sqrt 3, radius 7 sqrt 3.
  const ViewCamera f = Cam(Point3d(0, -10, 5), Point3d(0, 0, 5), Vector3d(0, 0, 1), false, 90.0);
  r = FrameAllBoxes(f, {Box3{10, 10, 10, 12, 12, 12}, Box3{-2, -2, -2, 0, 0, 0}});
  d8test::Check(r && NearP(r->target, 5, 5, 5, 1e-12) && NearP(r->eye, 5, 5 - 7 * std::sqrt(3.0) * std::sqrt(2.0), 5, 1e-9), "two boxes: the target is the centre (5, 5, 5) of the union and the eye is 7 sqrt 6 away along -y");
  // Order of the boxes does not matter.
  const auto r2 = FrameAllBoxes(f, {Box3{-2, -2, -2, 0, 0, 0}, Box3{10, 10, 10, 12, 12, 12}});
  d8test::Check(r && r2 && NearP(r2->eye, r->eye.x, r->eye.y, r->eye.z, 1e-12) && NearP(r2->target, r->target.x, r->target.y, r->target.z, 1e-12), "the order of the boxes does not matter");
  // Flat and thin boxes: (0,0,0)-(2,0,0) and (0,0,0)-(0,4,0): union x 0..2, y 0..4, z 0..0; centre (1, 2, 0), diagonal sqrt 20, radius sqrt 5.
  r = FrameAllBoxes(Cam(Point3d(1, -10, 0), Point3d(1, 2, 0), Vector3d(0, 0, 1), false, 90.0), {Box3{0, 0, 0, 2, 0, 0}, Box3{0, 0, 0, 0, 4, 0}});
  d8test::Check(r && NearP(r->target, 1, 2, 0, 1e-12) && NearP(r->eye, 1, 2 - std::sqrt(10.0), 0, 1e-12), "flat boxes: centre (1, 2, 0), eye sqrt 5 / sin 45 = sqrt 10 away along -y");

  // Orthographic: the distance is kept and the half height is the radius.
  ViewCamera o = Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50.0, 0.5);
  r = FrameAllBoxes(o, {Box3{10, 10, 10, 12, 12, 12}, Box3{-2, -2, -2, 0, 0, 0}});
  d8test::Check(r && r->orthographic && NearP(r->target, 5, 5, 5, 1e-12) && NearP(r->eye, 5, -5, 5, 1e-12) && Near(r->ortho_half_height, 7 * std::sqrt(3.0), 1e-12), "orthographic: target (5, 5, 5), eye still 10 away: (5, -5, 5), half height 7 sqrt 3");

  // A small model: the unit cube (0..1) has radius sqrt 3 / 2 = 0.866, below 1, and is framed all the same: centre (0.5, 0.5, 0.5), perspective eye sqrt 3 / 2 / sin 45 = sqrt 6 / 2 = 1.2247 away along -y, orthographic half height 0.866.
  r = FrameAllBoxes(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 90.0), {Box3{0, 0, 0, 1, 1, 1}});
  d8test::Check(r && NearP(r->target, 0.5, 0.5, 0.5, 1e-12) && NearP(r->eye, 0.5, 0.5 - std::sqrt(6.0) / 2.0, 0.5, 1e-12), "a unit cube is framed: eye sqrt 6 / 2 from its centre");
  r = FrameAllBoxes(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), true, 50.0, 5.0), {Box3{0, 0, 0, 1, 1, 1}});
  d8test::Check(r && NearP(r->eye, 0.5, -9.5, 0.5, 1e-12) && Near(r->ortho_half_height, std::sqrt(3.0) / 2.0, 1e-12), "orthographic: half height sqrt 3 / 2 = 0.866 for a unit cube, eye still 10 away");

  // The boxes are only read.
  std::vector<Box3> boxes{Box3{10, 10, 10, 12, 12, 12}, Box3{-2, -2, -2, 0, 0, 0}};
  FrameAllBoxes(f, boxes);
  d8test::Check(boxes.size() == 2 && boxes[0].min_x == 10 && boxes[0].max_z == 12 && boxes[1].min_y == -2 && boxes[1].max_x == 0, "the boxes (the model) are not changed");
  d8test::Check(f.target.x == 0 && f.eye.y == -10, "the camera given is not modified");

  d8test::Check(CameraLimitsHold([&cube](const ViewCamera& c) { return FrameAllBoxes(c, {cube}); }), "angle of view 0.5 to 179.5 and any positive half height are valid; 0, 180, nan, inf, a half height of 0 or less and any coordinate that is not finite are refused");
  // Refusals.
  d8test::Check(!FrameAllBoxes(f, {}), "no boxes: refused");
  d8test::Check(!FrameAllBoxes(f, {Box3{1, 1, 1, 1, 1, 1}}) && !FrameAllBoxes(f, {Box3{1, 1, 1, 1, 1, 1}, Box3{1, 1, 1, 1, 1, 1}}), "boxes that are a single point: refused");
  d8test::Check(!FrameAllBoxes(f, {Box3{2, 0, 0, 1, 1, 1}}) && !FrameAllBoxes(f, {cube, Box3{0, 2, 0, 1, 1, 1}}) && !FrameAllBoxes(f, {cube, Box3{0, 0, 2, 1, 1, 1}}), "a box with a minimum above its maximum (x, y or z, also after a good one): refused");
  bool nonfinite = true;
  for (int field = 0; field < 6; ++field) for (double bad : {kNaN, kInf, -kInf}) {
    double v[6] = {0, 0, 0, 1, 1, 1};
    v[field] = bad;
    nonfinite = nonfinite && !FrameAllBoxes(f, {Box3{v[0], v[1], v[2], v[3], v[4], v[5]}}) && !FrameAllBoxes(f, {cube, Box3{v[0], v[1], v[2], v[3], v[4], v[5]}});
  }
  d8test::Check(nonfinite, "a box with a NaN, +inf or -inf in any one of its six numbers (alone or after a good box): refused");
  d8test::Check(!FrameAllBoxes(Cam(Point3d(0, 0, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1)), {cube}) && !FrameAllBoxes(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), false, 0.0), {cube}) &&
                    !FrameAllBoxes(Cam(Point3d(0, -10, 0), Point3d(0, 0, 0), Vector3d(0, 1, 0)), {cube}), "an invalid camera (eye on target, field of view 0, up along the view): refused");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-VIEW-0058: calibrating the screen so that zoom 1 to 1 shows true size.
D8_EXTRA_TEST(Sq16UxScreenCalibrationOneToOne) {
  // A line drawn 300 pixels long that measures 79.375 mm (3.125 in) on a ruler: 96 pixels per inch.
  auto c = ScreenCalibration::FromMeasurement(300, 79.375);
  d8test::Check(c && Near(c->PixelsPerInch(), 96.0, 1e-9) && Near(c->MillimetresPerPixel(), 25.4 / 96.0, 1e-12), "300 px measuring 79.375 mm is 96 pixels per inch");
  c = ScreenCalibration::FromMeasurement(1000, 200);
  d8test::Check(c && Near(c->PixelsPerInch(), 127.0, 1e-9) && Near(c->MillimetresPerPixel(), 0.2, 1e-12), "1000 px measuring 200 mm is 127 pixels per inch (0.2 mm per pixel)");
  c = ScreenCalibration::FromMeasurement(254, 25.4);
  d8test::Check(c && Near(c->PixelsPerInch(), 254.0, 1e-9), "254 px measuring 25.4 mm is 254 pixels per inch");
  // From the pixel size and the diagonal of the screen: 800 x 600 is a 1000 pixel diagonal; on 10 inches that is 100 pixels per inch.
  c = ScreenCalibration::FromDiagonal(800, 600, 10.0);
  d8test::Check(c && Near(c->PixelsPerInch(), 100.0, 1e-9), "800 x 600 pixels on a 10 inch diagonal is 100 pixels per inch");
  c = ScreenCalibration::FromDiagonal(1600, 1200, 40.0);
  d8test::Check(c && Near(c->PixelsPerInch(), 50.0, 1e-9), "1600 x 1200 pixels on a 40 inch diagonal is 50 pixels per inch");
  c = ScreenCalibration::FromDiagonal(1, 1, 2.0);
  d8test::Check(c && Near(c->PixelsPerInch(), std::sqrt(2.0) / 2.0, 1e-12), "a screen of 1 x 1 pixel on a 2 inch diagonal is allowed: sqrt 2 / 2 pixels per inch");
  d8test::Check(!ScreenCalibration::FromDiagonal(1, 0, 2.0) && !ScreenCalibration::FromDiagonal(0, 1, 2.0), "a side of 0 pixels is refused even when the other side is 1");
  d8test::Check(!ScreenCalibration::FromMeasurement(0, 10) && !ScreenCalibration::FromMeasurement(10, 0) && !ScreenCalibration::FromMeasurement(-1, 10) && !ScreenCalibration::FromMeasurement(10, -1) &&
                    !ScreenCalibration::FromMeasurement(kNaN, 10) && !ScreenCalibration::FromMeasurement(10, kInf) && !ScreenCalibration::FromMeasurement(kInf, 10), "a length of 0 or less, or one that is not finite: refused");
  d8test::Check(!ScreenCalibration::FromDiagonal(0, 600, 10) && !ScreenCalibration::FromDiagonal(800, 0, 10) && !ScreenCalibration::FromDiagonal(-800, 600, 10) && !ScreenCalibration::FromDiagonal(800, 600, 0) &&
                    !ScreenCalibration::FromDiagonal(800, 600, -10) && !ScreenCalibration::FromDiagonal(800, 600, kNaN) && !ScreenCalibration::FromDiagonal(800, 600, kInf), "a pixel size or diagonal of 0 or less, or not finite: refused");

  // Zoom 1 to 1: at 100 pixels per inch a pixel is 0.254 mm, so a viewport 1000 pixels wide is 254 mm, 25.4 cm, 0.254 m, 10 in wide.
  c = ScreenCalibration::FromDiagonal(800, 600, 10.0);
  const struct { UnitSystem u; double width; } cases[] = {{UnitSystem::Millimeters, 254.0}, {UnitSystem::Centimeters, 25.4}, {UnitSystem::Meters, 0.254}, {UnitSystem::Kilometers, 0.000254}, {UnitSystem::Inches, 10.0},
                                                          {UnitSystem::Feet, 10.0 / 12.0}, {UnitSystem::Yards, 10.0 / 36.0}, {UnitSystem::Microns, 254000.0}, {UnitSystem::Miles, 10.0 / 63360.0}};
  bool all = true;
  for (const auto& k : cases) {
    const auto w = c->ModelWidthAtOneToOne(k.u, 1000);
    all = all && w && Near(*w, k.width, 1e-12 * std::fmax(1.0, k.width));
  }
  d8test::Check(all, "a 1000 pixel viewport at 100 pixels per inch shows 254 mm, 25.4 cm, 0.254 m, 0.000254 km, 10 in, 10/12 ft, 10/36 yd, 254000 um and 10/63360 mi");
  const auto half = c->ModelWidthAtOneToOne(UnitSystem::Millimeters, 500);
  d8test::Check(half && Near(*half, 127.0, 1e-9), "half the viewport shows half the width: 127 mm");
  const auto zero = c->ModelWidthAtOneToOne(UnitSystem::Inches, 0);
  d8test::Check(zero && *zero == 0.0, "a viewport 0 pixels wide shows 0");
  d8test::Check(!c->ModelWidthAtOneToOne(UnitSystem::None, 1000) && !c->ModelWidthAtOneToOne(UnitSystem::Inches, -1) && !c->ModelWidthAtOneToOne(UnitSystem::Inches, kNaN) && !c->ModelWidthAtOneToOne(UnitSystem::Inches, kInf),
                "a unit with no length, a negative or non-finite width: refused");
  // Another screen: 127 pixels per inch (0.2 mm per pixel): 1000 pixels are 200 mm.
  c = ScreenCalibration::FromMeasurement(1000, 200);
  const auto w2 = c->ModelWidthAtOneToOne(UnitSystem::Millimeters, 1000);
  d8test::Check(w2 && Near(*w2, 200.0, 1e-9), "at 127 pixels per inch 1000 pixels show 200 mm");
  // The same model length measured on the glass is the same for every unit: 1 inch of model is 25.4 mm of model.
  const auto wi = c->ModelWidthAtOneToOne(UnitSystem::Inches, 635), wm = c->ModelWidthAtOneToOne(UnitSystem::Millimeters, 635);
  d8test::Check(wi && wm && Near(*wi, 5.0, 1e-9) && Near(*wm, 127.0, 1e-9) && Near(*wm / *wi, 25.4, 1e-9), "635 pixels at 127 pixels per inch are 5 in = 127 mm");

  // Saved and read back.
  ScreenCalibration s = *ScreenCalibration::FromDiagonal(6, 8, 0.125);   // a 10 pixel diagonal on 0.125 in: exactly 80 pixels per inch
  ScreenCalibration back = *ScreenCalibration::FromDiagonal(800, 600, 10.0);
  d8test::Check(s.PixelsPerInch() == 80.0 && s.ToText() == "screen_pixels_per_inch=80\n" && ScreenCalibration::FromText(s.ToText(), back) && back.PixelsPerInch() == 80.0, "the calibration is saved as screen_pixels_per_inch=80 and reads back");
  const ScreenCalibration odd = *ScreenCalibration::FromMeasurement(1000, 179.8);
  ScreenCalibration odd_back = s;
  d8test::Check(ScreenCalibration::FromText(odd.ToText(), odd_back) && odd_back.PixelsPerInch() == odd.PixelsPerInch(), "a value that is not round reads back exactly");
  ScreenCalibration keep = *ScreenCalibration::FromDiagonal(800, 600, 10.0);
  d8test::Check(!ScreenCalibration::FromText("screen_pixels_per_inch=0\n", keep) && !ScreenCalibration::FromText("screen_pixels_per_inch=-96\n", keep) && !ScreenCalibration::FromText("screen_pixels_per_inch=abc\n", keep) &&
                    !ScreenCalibration::FromText("", keep) && !ScreenCalibration::FromText("screen_pixels_per_inch=nan\n", keep) && !ScreenCalibration::FromText("screen_pixels_per_inch=0x60\n", keep) && !ScreenCalibration::FromText("screen_pixels_per_inch=inf\n", keep) && !ScreenCalibration::FromText("screen_pixels_per_inch=\n", keep) && !ScreenCalibration::FromText("screen_pixels_per_inch=96\nscreen_pixels_per_inch=97\n", keep) && keep.PixelsPerInch() == 100.0,
                "0, a negative number, text, nan, no line or a repeated line is refused and the target keeps 100");
  d8test::Check(ScreenCalibration::FromText("other=3\nnote only\nscreen_pixels_per_inch=96\nlater=4\n", keep) && keep.PixelsPerInch() == 96.0, "lines of other keys and a line without = around the key are ignored");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-VIEW-0140: black or white crosshair and dynamic-draw colours by the brightness of the background.
D8_EXTRA_TEST(Sq16UxDisplayInkByBackground) {
  const Rgb black{0, 0, 0}, white{255, 255, 255};
  d8test::Check(InkForBackground(white) == Ink::Black && InkForBackground(black) == Ink::White, "a white background gets black ink, a black one gets white ink");
  d8test::Check(InkRgb(Ink::Black) == black && InkRgb(Ink::White) == white, "the ink colours are black (0, 0, 0) and white (255, 255, 255)");
  // The switch between the greys: tabulating contrast to white and to black by hand: #757575 (117) 4.61 on white vs 4.56 on black, so white ink; #767676 (118) 4.54 vs 4.62, so black ink.
  d8test::Check(InkForBackground(Rgb{117, 117, 117}) == Ink::White && InkForBackground(Rgb{118, 118, 118}) == Ink::Black, "grey 117 (#757575) gets white ink and grey 118 (#767676) gets black ink");
  bool grey_ok = true;
  for (int v = 0; v < 256; ++v) {
    const Rgb g{static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(v)};
    grey_ok = grey_ok && (InkForBackground(g) == Ink::White) == (v <= 117);
  }
  d8test::Check(grey_ok, "over all 256 greys white ink is chosen exactly up to 117");
  // Pure colours: red (0.2126) and green (0.7152) and yellow are bright enough for black ink, blue (0.0722) is dark.
  d8test::Check(InkForBackground(Rgb{255, 0, 0}) == Ink::Black && InkForBackground(Rgb{0, 255, 0}) == Ink::Black && InkForBackground(Rgb{255, 255, 0}) == Ink::Black && InkForBackground(Rgb{0, 255, 255}) == Ink::Black, "red, green, yellow and cyan backgrounds get black ink");
  d8test::Check(InkForBackground(Rgb{0, 0, 255}) == Ink::White && InkForBackground(Rgb{128, 0, 0}) == Ink::White && InkForBackground(Rgb{0, 0, 128}) == Ink::White && InkForBackground(Rgb{255, 0, 255}) == Ink::Black, "blue, dark red and navy backgrounds get white ink, magenta (luminance 0.285) gets black");
  // A spread of 6 x 6 x 6 colours against the re-derived contrast.
  bool spread = true;
  int white_ink = 0, black_ink = 0;
  for (int r = 0; r < 256; r += 51) for (int g = 0; g < 256; g += 51) for (int b = 0; b < 256; b += 51) {
    const Rgb bg{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b)};
    const bool white_wins = RefContrast(bg, white) > RefContrast(bg, black);
    spread = spread && (InkForBackground(bg) == Ink::White) == white_wins;
    (white_wins ? white_ink : black_ink)++;
  }
  d8test::Check(spread && white_ink > 20 && black_ink > 20, "over 216 colours the ink is the one with the higher contrast ratio (both inks occur)");
  // A finer spread (every 7th level of each channel, 37 x 37 x 37 colours) including many that lie close to the switch between the inks.
  bool fine = true;
  int close_calls = 0;
  for (int r = 0; r < 256; r += 7) for (int g = 0; g < 256; g += 7) for (int b = 0; b < 256; b += 7) {
    const Rgb bg{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b)};
    const double cw = RefContrast(bg, white), cb = RefContrast(bg, black);
    if (std::fabs(cw - cb) < 0.002 * cb) ++close_calls;
    fine = fine && (InkForBackground(bg) == Ink::White) == (cw > cb);
  }
  d8test::Check(fine && close_calls >= 5, "over 50653 colours, at least 5 of them within 0.2 percent of the switch, the ink is always the higher-contrast one");

  // The two elements follow the switch.
  const ElementColours configured{Rgb{10, 20, 30}, Rgb{40, 50, 60}};
  ElementColours e = DisplayColoursFor(true, white, configured);
  d8test::Check(e.crosshair == black && e.dynamic_draw == black, "switch on, white background: crosshair and dynamic draw are black");
  e = DisplayColoursFor(true, Rgb{20, 20, 20}, configured);
  d8test::Check(e.crosshair == white && e.dynamic_draw == white, "switch on, dark background: both are white");
  e = DisplayColoursFor(false, white, configured);
  d8test::Check(e.crosshair == configured.crosshair && e.dynamic_draw == configured.dynamic_draw, "switch off: the configured colours, whatever the background");
  e = DisplayColoursFor(false, black, configured);
  d8test::Check(e.crosshair == Rgb{10, 20, 30} && e.dynamic_draw == Rgb{40, 50, 60}, "switch off on a black background: the same configured colours");
  d8test::Check(configured.crosshair == Rgb{10, 20, 30} && configured.dynamic_draw == Rgb{40, 50, 60}, "the configured colours are not modified");
}
