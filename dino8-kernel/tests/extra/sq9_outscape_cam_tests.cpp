// SQ9 outscape: camera path tests for the Register row D8-RHINO-REQ-0027 (camera path tools with auto-banking, look-at and
// separate transform tracks). The functions under test are LookAtFrame, AutoBankRoll and CameraRig in
// dino8/kernel/outscape_anim.h. Every expected value is worked out here from the geometry of the reference curves (closed
// form second derivatives and the coordinated-turn law tan(bank) = a / g of a vehicle on a curve) with the vector algebra
// written out locally; nothing is read back from the functions under test.
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;
constexpr double kG = 9.80665;  // standard gravity, m/s^2

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool NearV(const os::Pt3& v, double x, double y, double z, double tol) {
  return Near(v.x, x, tol) && Near(v.y, y, tol) && Near(v.z, z, tol);
}
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
double Deg(double rad) { return rad * 180.0 / kPi; }

}  // namespace

// Look-at frame. Clauses: forward points from the camera to the target; right is horizontal (forward x +z); up = right x
// forward leans toward +z; positive roll tips the right side down by exactly the roll angle; looking straight up or down
// has no horizon so right falls back to +x; a target at the camera position gives a zero forward vector.
D8_EXTRA_TEST(Sq9OutscapeLookAtFrameHorizonAndRoll) {
  // Worked by hand. Camera at the origin looking along +y: forward (0,1,0); right = f x z = (1*1-0*0, 0*0-0*1, 0) = (1,0,0);
  // up = r x f = (0*0-0*1, 0*0-1*0, 1*1-0*0) = (0,0,1).
  {
    const os::CameraPose p = os::LookAtFrame({0, 0, 0}, {0, 10, 0}, 0.0);
    Chk(NearV(p.forward, 0, 1, 0, 1e-12), "look +y: forward is (0,1,0)");
    Chk(NearV(p.right, 1, 0, 0, 1e-12), "look +y: right is (1,0,0)");
    Chk(NearV(p.up, 0, 0, 1, 1e-12), "look +y: up is (0,0,1)");
    Chk(NearV(p.position, 0, 0, 0, 0.0), "the pose keeps the camera position");
  }
  // Camera (1,2,3), target (4,6,3): offset (3,4,0), length 5, forward (0.6,0.8,0); right = f x z = (0.8, -0.6, 0);
  // up = r x f = (0, 0, 0.8*0.8 - (-0.6)*0.6) = (0,0,1).
  {
    const os::CameraPose p = os::LookAtFrame({1, 2, 3}, {4, 6, 3}, 0.0);
    Chk(NearV(p.forward, 0.6, 0.8, 0.0, 1e-12), "3-4-5 offset: forward is (0.6,0.8,0)");
    Chk(NearV(p.right, 0.8, -0.6, 0.0, 1e-12), "3-4-5 offset: right is (0.8,-0.6,0)");
    Chk(NearV(p.up, 0, 0, 1, 1e-12), "3-4-5 offset: the horizon stays level, up is (0,0,1)");
  }
  // Looking up at 45 degrees along +y/+z: f = (0, s, s) with s = sqrt(1/2); f x z = (s, 0, 0) -> right (1,0,0);
  // up = r x f = (0*s - 0*s, 0*0 - 1*s, 1*s - 0) = (0, -s, s): perpendicular to f (-s*s + s*s = 0) and leaning to +z.
  {
    const double s = std::sqrt(0.5);
    const os::CameraPose p = os::LookAtFrame({0, 0, 0}, {0, 7, 7}, 0.0);
    Chk(NearV(p.forward, 0, s, s, 1e-12), "pitched up 45 degrees: forward (0,s,s)");
    Chk(NearV(p.right, 1, 0, 0, 1e-12), "pitched up 45 degrees: right stays horizontal (1,0,0)");
    Chk(NearV(p.up, 0, -s, s, 1e-12), "pitched up 45 degrees: up (0,-s,s)");
  }
  // Roll of +30 degrees about the forward axis +y: the up vector leans to the right, up = (sin 30, 0, cos 30) = (0.5, 0, sqrt(3)/2);
  // right turns the other way: right = (cos 30, 0, -sin 30) = (sqrt(3)/2, 0, -0.5), so the right side is lower (z < 0).
  {
    const os::CameraPose p = os::LookAtFrame({0, 0, 0}, {0, 10, 0}, 30.0 * kPi / 180.0);
    Chk(NearV(p.up, 0.5, 0.0, std::sqrt(3.0) / 2.0, 1e-12), "roll +30: up leans toward the right (0.5, 0, 0.866)");
    Chk(NearV(p.right, std::sqrt(3.0) / 2.0, 0.0, -0.5, 1e-12), "roll +30: right side drops (0.866, 0, -0.5)");
    Chk(NearV(p.forward, 0, 1, 0, 1e-12), "roll does not move the forward axis");
    const os::CameraPose n = os::LookAtFrame({0, 0, 0}, {0, 10, 0}, -30.0 * kPi / 180.0);
    Chk(NearV(n.up, -0.5, 0.0, std::sqrt(3.0) / 2.0, 1e-12), "roll -30: up leans to the left (-0.5, 0, 0.866), the opposite sign");
    const os::CameraPose q = os::LookAtFrame({0, 0, 0}, {0, 10, 0}, kPi / 2.0);
    Chk(NearV(q.up, 1, 0, 0, 1e-12) && NearV(q.right, 0, 0, -1, 1e-12), "roll +90: up is (1,0,0) and right points straight down");
  }
  // Straight up: forward (0,0,1) is parallel to +z so there is no horizon; right falls back to +x and up = x x z = (0*1-0*0, 0*0-1*1, 0) = (0,-1,0).
  {
    const os::CameraPose p = os::LookAtFrame({0, 0, 0}, {0, 0, 5}, 0.0);
    Chk(NearV(p.forward, 0, 0, 1, 1e-12) && NearV(p.right, 1, 0, 0, 1e-12) && NearV(p.up, 0, -1, 0, 1e-12),
        "straight up: forward +z, right falls back to +x, up (0,-1,0)");
    // Straight down: f = (0,0,-1); up = x x (-z) = (0*(-1)-0*0, 0*0-1*(-1), 0) = (0, 1, 0).
    const os::CameraPose d = os::LookAtFrame({0, 0, 0}, {0, 0, -5}, 0.0);
    Chk(NearV(d.forward, 0, 0, -1, 1e-12) && NearV(d.right, 1, 0, 0, 1e-12) && NearV(d.up, 0, 1, 0, 1e-12),
        "straight down: forward -z, right +x, up (0,1,0)");
  }
  // Almost straight up: target (1e-3, 0, 10): f ~ (1e-4, 0, 1); f x z = (fy, -fx, 0) = (0, -1e-4, 0) -> right (0,-1,0): the horizon
  // still exists, so the fallback must NOT be used.
  {
    const os::CameraPose p = os::LookAtFrame({0, 0, 0}, {1e-3, 0, 10}, 0.0);
    Chk(NearV(p.right, 0, -1, 0, 1e-9), "almost vertical: right is (0,-1,0) and not the vertical fallback");
  }
  // Coincident camera and target: no direction.
  {
    const os::CameraPose p = os::LookAtFrame({2, 2, 2}, {2, 2, 2}, 0.7);
    Chk(NearV(p.forward, 0, 0, 0, 0.0), "target at the camera: forward is the zero vector");
    Chk(NearV(p.right, 1, 0, 0, 0.0) && NearV(p.up, 0, 0, 1, 0.0) && NearV(p.position, 2, 2, 2, 0.0), "target at the camera: the frame is the level frame of a camera looking along +y, right (1,0,0), up (0,0,1), and the position is kept (the roll is not applied)");
  }
  // Orthonormal frame for an arbitrary look direction with roll: unit lengths, mutually perpendicular, right-handed (r x f = u).
  {
    const os::CameraPose p = os::LookAtFrame({-3, 4, 1}, {5, -2, 6}, 0.7);
    auto dot = [](const os::Pt3& a, const os::Pt3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    Chk(Near(dot(p.forward, p.forward), 1, 1e-12) && Near(dot(p.right, p.right), 1, 1e-12) && Near(dot(p.up, p.up), 1, 1e-12),
        "rolled arbitrary view: three unit vectors");
    Chk(Near(dot(p.forward, p.right), 0, 1e-12) && Near(dot(p.forward, p.up), 0, 1e-12) && Near(dot(p.right, p.up), 0, 1e-12),
        "rolled arbitrary view: mutually perpendicular");
    // forward points to the target: (8,-6,5)/sqrt(125)
    Chk(NearV(p.forward, 8 / std::sqrt(125.0), -6 / std::sqrt(125.0), 5 / std::sqrt(125.0), 1e-12), "arbitrary view: forward is the unit offset to the target");
    // right x forward = up (right-handed): (r y f z - r z f y, r z f x - r x f z, r x f y - r y f x)
    const os::Pt3 r = p.right, f = p.forward;
    const os::Pt3 c{r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x};
    Chk(NearV(c, p.up.x, p.up.y, p.up.z, 1e-12), "right x forward = up");
  }
}

// Reference curves with a closed-form sideways acceleration. The camera travels at constant speed s (units per second, metres)
// and the coordinated-turn law gives the bank: tan(bank) = a_side / g, a_side = s^2 * kappa with kappa the horizontal curvature
// (positive for a left turn, counter-clockwise seen from above). Right turns bank positive, left turns negative, so
// bank = -atan(s^2 kappa_left / g). Curvatures (derived by hand):
//   circle radius R:              kappa = 1/R
//   helix (r cos, r sin, c th):   kappa_h of the curvature vector = r / (r^2 + c^2), pointing to the axis (horizontal)
//   ellipse (a cos, b sin):       kappa = a b / (a^2 sin^2 + b^2 cos^2)^(3/2)
//   graph y = f(x), travel +x:    kappa = f'' / (1 + f'^2)^(3/2)
//   path inside a vertical plane or a straight line: no sideways acceleration, kappa_h = 0.
namespace {
struct RefCurve {
  std::string name;
  std::function<os::Pt3(double)> path;
  std::function<double(double)> kappaLeft;  // closed-form signed horizontal curvature at parameter u (left positive)
  double speed;
  std::vector<double> params;
};
}  // namespace

D8_EXTRA_TEST(Sq9OutscapeAutoBankFollowsTheCoordinatedTurnLawOnTwentyCurves) {
  std::vector<RefCurve> curves;
  auto addCircle = [&](double R, bool ccw, double s) {
    RefCurve c;
    c.name = std::string(ccw ? "ccw" : "cw") + " circle R=" + std::to_string(static_cast<int>(R));
    const double sg = ccw ? 1.0 : -1.0;
    c.path = [R, sg](double th) { return os::Pt3{R * std::cos(th), sg * R * std::sin(th), 0.0}; };
    c.kappaLeft = [R, sg](double) { return sg / R; };
    c.speed = s;
    c.params = {0.0, 0.9, 2.2, 4.0};
    curves.push_back(c);
  };
  // Speeds are chosen so that every reference bank stays below the 60 degree default limit (clamping has its own checks below).
  addCircle(8, false, 10);
  addCircle(15, false, 12);
  addCircle(30, false, 12);
  addCircle(60, false, 20);
  addCircle(120, false, 30);
  addCircle(10, true, 10);
  addCircle(40, true, 20);
  auto addHelix = [&](double r, double c, bool ccw, double s) {
    RefCurve h;
    h.name = std::string(ccw ? "ccw" : "cw") + " helix r=" + std::to_string(static_cast<int>(r));
    const double sg = ccw ? 1.0 : -1.0;
    h.path = [r, c, sg](double th) { return os::Pt3{r * std::cos(th), sg * r * std::sin(th), c * th}; };
    h.kappaLeft = [r, c, sg](double) { return sg * r / (r * r + c * c); };
    h.speed = s;
    h.params = {0.3, 1.7, 3.5, 5.9};
    curves.push_back(h);
  };
  addHelix(10, 2, true, 12);
  addHelix(30, 5, true, 20);
  addHelix(20, 1, false, 15);
  addHelix(10, 10, true, 12);  // a 45 degree climb: the curvature vector stays horizontal, the unit tangent is not
  auto addEllipse = [&](double a, double b, double s) {
    RefCurve e;
    e.name = "ellipse " + std::to_string(static_cast<int>(a)) + "x" + std::to_string(static_cast<int>(b));
    e.path = [a, b](double th) { return os::Pt3{a * std::cos(th), b * std::sin(th), 0.0}; };
    e.kappaLeft = [a, b](double th) {
      const double d = a * a * std::sin(th) * std::sin(th) + b * b * std::cos(th) * std::cos(th);
      return a * b / (d * std::sqrt(d));
    };
    e.speed = s;
    e.params = {0.0, 0.7, 1.5707963267948966, 2.6};
    curves.push_back(e);
  };
  addEllipse(30, 10, 5);
  addEllipse(10, 30, 5);
  addEllipse(40, 25, 12);
  auto addSine = [&](double A, double k, double s) {
    RefCurve w;
    w.name = "sine A=" + std::to_string(A);
    w.path = [A, k](double x) { return os::Pt3{x, A * std::sin(k * x), 0.0}; };
    w.kappaLeft = [A, k](double x) {
      const double d1 = A * k * std::cos(k * x), d2 = -A * k * k * std::sin(k * x);
      return d2 / std::pow(1.0 + d1 * d1, 1.5);
    };
    w.speed = s;
    w.params = {0.4, 1.3, 2.9, 4.4};
    curves.push_back(w);
  };
  addSine(3, 0.2, 8);
  addSine(10, 0.1, 8);
  addSine(1, 2.0, 1.5);
  {
    RefCurve loop;
    loop.name = "vertical loop";
    loop.path = [](double th) { return os::Pt3{40.0 * std::cos(th), 0.0, 40.0 * std::sin(th)}; };
    loop.kappaLeft = [](double) { return 0.0; };
    loop.speed = 25;
    loop.params = {0.5, 1.0, 2.0, 3.5};
    curves.push_back(loop);
    RefCurve par;
    par.name = "parabola in the x-z plane";
    par.path = [](double x) { return os::Pt3{x, 3.0, 0.02 * x * x}; };
    par.kappaLeft = [](double) { return 0.0; };
    par.speed = 30;
    par.params = {-5.0, 0.0, 4.0, 11.0};
    curves.push_back(par);
    RefCurve line;
    line.name = "straight line";
    line.path = [](double t) { return os::Pt3{1.0 + 2.0 * t, -3.0 + 1.0 * t, 5.0 - 0.5 * t}; };
    line.kappaLeft = [](double) { return 0.0; };
    line.speed = 30;
    line.params = {0.0, 1.0, 7.0, 20.0};
    curves.push_back(line);
  }
  Chk(curves.size() == 20, "twenty reference curves");
  double worstDeg = 0.0;
  int rightTurns = 0, leftTurns = 0, straight = 0;
  for (const RefCurve& c : curves) {
    for (double u : c.params) {
      const double want = -std::atan(c.speed * c.speed * c.kappaLeft(u) / kG);
      const double got = os::AutoBankRoll(c.path, u, c.speed);
      const double errDeg = std::fabs(Deg(got - want));
      worstDeg = std::max(worstDeg, errDeg);
      if (errDeg > 1.0) {
        char buf[200];
        std::snprintf(buf, sizeof buf, "%s at u=%.2f: bank %.3f deg, closed form %.3f deg", c.name.c_str(), u, Deg(got), Deg(want));
        Chk(false, buf);
      }
      if (want > 0.01) ++rightTurns;
      else if (want < -0.01) ++leftTurns;
      else ++straight;
    }
  }
  Chk(worstDeg <= 1.0, "all 20 curves x 4 points: auto-bank within 1 degree of the closed form (worst " + std::to_string(worstDeg) + ")");
  // The reference set exercises both signs and the zero case (so a sign error or an always-zero bank cannot pass).
  Chk(rightTurns >= 20 && leftTurns >= 20 && straight >= 12, "the reference points include right turns, left turns and zero-bank points");
  // Hand-worked single values (independent of the table above): circle R = 50, s = 15: s^2/(R g) = 225 / 490.3325 = 0.458867;
  // atan(0.458867) = 0.43001 rad = 24.64 degrees.
  {
    auto cw = [](double th) { return os::Pt3{50.0 * std::cos(th), -50.0 * std::sin(th), 0.0}; };
    auto ccw = [](double th) { return os::Pt3{50.0 * std::cos(th), 50.0 * std::sin(th), 0.0}; };
    const double a = Deg(os::AutoBankRoll(cw, 1.0, 15.0));
    const double b = Deg(os::AutoBankRoll(ccw, 1.0, 15.0));
    Chk(Near(a, 24.64, 0.05), "right turn R=50 at 15 m/s banks +24.64 degrees");
    Chk(Near(b, -24.64, 0.05), "left turn R=50 at 15 m/s banks -24.64 degrees");
    // The result does not depend on how the path is parametrised: the same circle with a parameter speed of 0.5 instead of 50 gives the same bank.
    auto slow = [](double u) { return os::Pt3{50.0 * std::cos(0.01 * u), -50.0 * std::sin(0.01 * u), 0.0}; };
    Chk(Near(Deg(os::AutoBankRoll(slow, 100.0, 15.0)), 24.64, 0.05), "a slowly parametrised circle (parameter speed 0.5) banks the same 24.64 degrees");
    // Speed enters squared: at 7.5 m/s the ratio is 56.25 / 490.3325 = 0.114717 -> 6.544 degrees.
    Chk(Near(Deg(os::AutoBankRoll(cw, 1.0, 7.5)), 6.544, 0.02), "half the speed: tan(bank) is a quarter, 6.544 degrees");
    // Zero speed: no sideways acceleration at all.
    Chk(Near(os::AutoBankRoll(cw, 1.0, 0.0), 0.0, 1e-12), "standing still banks 0");
    // Strength scales the lateral acceleration before the arctangent: strength 0.5 -> atan(0.2294335) = 12.92 degrees; 0 -> level.
    Chk(Near(Deg(os::AutoBankRoll(cw, 1.0, 15.0, 1e-4, 0.5)), 12.92, 0.02), "strength 0.5 halves the lateral acceleration, 12.92 degrees");
    Chk(Near(os::AutoBankRoll(cw, 1.0, 15.0, 1e-4, 0.0), 0.0, 1e-12), "strength 0 never banks");
    // Default limit is 60 degrees; a tight fast turn would ask for atan(900 / (8 g)) = 85.0 degrees.
    auto tight = [](double th) { return os::Pt3{8.0 * std::cos(th), -8.0 * std::sin(th), 0.0}; };
    Chk(Near(Deg(os::AutoBankRoll(tight, 0.5, 30.0)), 60.0, 1e-9), "the default bank limit is 60 degrees");
    Chk(Near(Deg(os::AutoBankRoll(tight, 0.5, 30.0, 1e-4, 1.0, 45.0 * kPi / 180.0)), 45.0, 1e-9), "an explicit 45 degree limit clamps to 45");
    auto tightLeft = [](double th) { return os::Pt3{8.0 * std::cos(th), 8.0 * std::sin(th), 0.0}; };
    Chk(Near(Deg(os::AutoBankRoll(tightLeft, 0.5, 30.0, 1e-4, 1.0, 45.0 * kPi / 180.0)), -45.0, 1e-9), "the limit applies to left turns as -45");
    // A lower gravity banks harder: g = 1.62 (lunar) gives atan(225 / (50 * 1.62)) = atan(2.7778) = 70.2 degrees, then limited to 60.
    Chk(Near(Deg(os::AutoBankRoll(cw, 1.0, 15.0, 1e-4, 1.0, 1.5, 1.62)), 70.2, 0.05), "gravity is a parameter: 1.62 gives 70.2 degrees when the limit allows it");
  }
}

// Separate transform tracks and the rig. Clauses: position, target and roll are independent channels; editing one leaves the
// others' values unchanged; the pose uses look-at on position and target plus the roll; automatic banking adds to the manual
// roll and is off by default; the banked pose is within 1 degree of the closed form on a keyed circular path.
D8_EXTRA_TEST(Sq9OutscapeCameraRigKeepsTracksSeparateAndBanksOnAKeyedPath) {
  namespace o = dino8::kernel::outscape;
  o::CameraRig rig;
  // Position keys: (0,0,2) at t=0 and (10,0,2) at t=10 (linear): at t=4 the position is (4,0,2). The target (0,20,5) stays fixed, 3 higher than the camera.
  o::InsertKey(rig.position[0], 0, 0);  o::InsertKey(rig.position[0], 10, 10);
  o::InsertKey(rig.position[1], 0, 0);  o::InsertKey(rig.position[1], 10, 0);
  o::InsertKey(rig.position[2], 0, 2);  o::InsertKey(rig.position[2], 10, 2);
  o::InsertKey(rig.target[0], 0, 0);    o::InsertKey(rig.target[0], 10, 0);
  o::InsertKey(rig.target[1], 0, 20);   o::InsertKey(rig.target[1], 10, 20);
  o::InsertKey(rig.target[2], 0, 5);    o::InsertKey(rig.target[2], 10, 5);
  o::InsertKey(rig.roll, 0, 0.0);       o::InsertKey(rig.roll, 10, 1.0);
  // At t=4: position (4,0,2); target (0,20,5); roll 0.4. forward = (-4,20,3)/sqrt(16+400+9) = (-4,20,3)/sqrt(425).
  const o::CameraPose a = o::RigPose(rig, 4.0);
  const double n = std::sqrt(425.0), nh = std::sqrt(416.0);
  Chk(NearV(a.position, 4, 0, 2, 1e-12), "rig at t=4: position is the linear interpolation (4,0,2)");
  Chk(NearV(a.forward, -4 / n, 20 / n, 3 / n, 1e-12), "rig at t=4: looks at the interpolated target (forward (-4,20,3)/sqrt(425))");
  Chk(Near(o::RigRoll(rig, 4.0), 0.4, 1e-12), "rig roll at t=4 is the roll track value 0.4");
  // Level frame: right r = (fy, -fx, 0)/|(fy, fx)| = (20, 4, 0)/sqrt(416) (the climb of the view does not tilt the horizon); up u0 = r x f has
  // components (ry fz - rz fy, rz fx - rx fz, rx fy - ry fx) = (12, -60, 416)/(sqrt(416) sqrt(425)). A roll of 0.4 gives right' = r cos 0.4 - u0 sin 0.4.
  {
    const double c = std::cos(0.4), s = std::sin(0.4), d = nh * n;
    Chk(NearV(a.right, 20 / nh * c - 12 / d * s, 4 / nh * c + 60 / d * s, -416 / d * s, 1e-12), "rig pose applies the roll to the right vector");
    Chk(NearV(a.up, 12 / d * c + 20 / nh * s, -60 / d * c + 4 / nh * s, 416 / d * c, 1e-12), "rig pose applies the roll to the up vector");
  }
  // Separate tracks: moving a target key changes the look direction but not the position or the roll.
  o::CameraRig edited = rig;
  o::InsertKey(edited.target[1], 10, 40);
  const o::CameraPose b = o::RigPose(edited, 4.0);
  Chk(NearV(b.position, 4, 0, 2, 0.0) && Near(o::RigRoll(edited, 4.0), 0.4, 0.0), "editing a target key leaves the position and roll tracks alone");
  // target y at t=4: 20 + (40-20)*0.4 = 28 -> forward (-4,28,3)/sqrt(16+784+9)
  Chk(NearV(b.forward, -4 / std::sqrt(809.0), 28 / std::sqrt(809.0), 3 / std::sqrt(809.0), 1e-12), "the edited target key changes the look direction (target y 28 at t=4)");
  // Editing the roll track changes only the roll.
  o::CameraRig rolled = rig;
  o::InsertKey(rolled.roll, 10, 3.0);
  const o::CameraPose c = o::RigPose(rolled, 4.0);
  Chk(NearV(c.position, 4, 0, 2, 0.0) && NearV(c.forward, a.forward.x, a.forward.y, a.forward.z, 0.0), "editing a roll key leaves position and look direction alone");
  Chk(Near(o::RigRoll(rolled, 4.0), 1.2, 1e-12), "roll at t=4 with end key 3.0 is 1.2");
  // Editing a position key moves the camera and the look direction (target fixed) but not the roll track.
  o::CameraRig moved = rig;
  o::InsertKey(moved.position[0], 10, 20);
  Chk(NearV(o::RigPose(moved, 4.0).position, 8, 0, 2, 1e-12) && Near(o::RigRoll(moved, 4.0), 0.4, 1e-12), "editing a position key moves the camera (x 8 at t=4) and not the roll");

  // Auto-banking is off by default: the straight path above has no bank either way, but the flag must not change a rig that did not ask for it.
  Chk(!rig.autoBank, "auto-banking is off by default");

  // A keyed circular path: right turn (clockwise seen from above), R = 50, one revolution in 24 s, keys every 0.5 s (48 per
  // turn) with smooth interpolation. Travel speed for banking 15 m/s: closed form roll = atan(225 / (50 g)) = 24.64 degrees.
  o::CameraRig orbit;
  const double R = 50.0, period = 24.0;
  for (int i = 0; i <= 48; ++i) {
    const double t = 0.5 * i, th = 2.0 * kPi * t / period;
    o::InsertKey(orbit.position[0], t, R * std::cos(th), o::KeyInterp::Smooth);
    o::InsertKey(orbit.position[1], t, -R * std::sin(th), o::KeyInterp::Smooth);
    o::InsertKey(orbit.position[2], t, 2.0, o::KeyInterp::Smooth);
    o::InsertKey(orbit.target[0], t, 0.0);
    o::InsertKey(orbit.target[1], t, 0.0);
    o::InsertKey(orbit.target[2], t, 4.0);
  }
  orbit.bankSpeed = 15.0;
  const double want = std::atan(225.0 / (R * kG));
  double worst = 0.0;
  for (double t : {3.3, 7.77, 12.1, 17.45, 21.9}) {
    // off by default: no bank
    Chk(Near(o::RigRoll(orbit, t), 0.0, 0.0), "rig with auto-bank off reports only the manual roll (0)");
    orbit.autoBank = true;
    worst = std::max(worst, std::fabs(Deg(o::RigRoll(orbit, t) - want)));
    orbit.autoBank = false;
  }
  Chk(worst <= 1.0, "keyed orbit: auto-bank within 1 degree of the closed form (worst " + std::to_string(worst) + " degrees)");
  // Strength is passed through: 0.5 gives atan(0.5 * 225 / (50 g)) = 12.93 degrees (closed form).
  orbit.autoBank = true;
  orbit.bankStrength = 0.5;
  Chk(Near(Deg(o::RigRoll(orbit, 12.1)), Deg(std::atan(0.5 * 225.0 / (R * kG))), 1.0), "rig auto-bank strength 0.5 gives 12.9 degrees");
  orbit.bankStrength = 1.0;
  // The limit is passed through: a 10 degree limit holds the bank at 10 degrees.
  orbit.maxBankRad = 10.0 * kPi / 180.0;
  Chk(Near(Deg(o::RigRoll(orbit, 12.1)), 10.0, 1e-9), "rig auto-bank limit 10 degrees holds the bank at 10 degrees");
  orbit.maxBankRad = 1.0471975511965976;
  // The automatic bank is added to the manual roll.
  orbit.autoBank = true;
  o::InsertKey(orbit.roll, 0, 0.1);
  o::InsertKey(orbit.roll, 24, 0.1);
  Chk(Near(Deg(o::RigRoll(orbit, 12.1) - 0.1 - want), 0.0, 1.0), "manual roll 0.1 rad adds to the automatic bank");
  // Stricter than the row: the pose frame itself leans by that roll: up . right_level = sin(roll).
  const o::CameraPose pose = o::RigPose(orbit, 12.1);
  Chk(pose.right.z < 0.0, "a right turn tips the right side down (right.z < 0)");
}
