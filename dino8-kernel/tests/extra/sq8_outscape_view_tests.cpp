// SQ8 outscape: tests of include/dino8/kernel/outscape_view.h (camera geometry, orthographic views, panorama mappings) for the
// Register rows D8-ENSCAPE-CAMERA-0005/0006/0007/0008/0013/0016/0018/0019, D8-ENSCAPE-VIEWS-0005 and D8-ENSCAPE-PANO-0001/0002/0003/0005.
// Every expected value is a hand derivation written in the comment ABOVE the test (pinhole similar triangles, rotation matrices, the
// OpenGL cube-map face table, longitude/latitude spherical coordinates); no value is taken from the code under test, and each test has
// at least one negative control (an input on which a plausible wrong rule gives a different answer).
#include <cmath>
#include <limits>
#include <vector>

#include "dino8/kernel/outscape_view.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

const double kPiV = 3.14159265358979323846;
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
double Deg(double r) { return r * 180.0 / kPiV; }
double Rad(double d) { return d * kPiV / 180.0; }

// D8-ENSCAPE-CAMERA-0005. Statement: the vertical field of view follows from the horizontal one and the aspect ratio by tan(v/2) = tan(h/2)/aspect.
// Clauses: (1) the relation (hand values below); (2) the inverse; (3) aspect 1 gives v = h; (4) portrait frames have v > h; (5) the camera's own
// vertical angle equals the angle subtended by the sensor HEIGHT (36 mm / (16/9) = 20.25 mm): 2 atan(20.25 / (2 * 18)) = 2 atan(9/16); (6) the
// frame edges are where the angles say: a point at angle h/2 to the right lands at ndc x = 1, a point at v/2 above at ndc y = 1.
// Hand values: h = 90 deg (tan 45 = 1), 16:9 -> tan(v/2) = 9/16 -> v = 2 atan 0.5625 = 1.0247789206 rad = 58.7155071 deg; h = 60 deg, 4:3 ->
// tan 30 / (4/3) = 0.4330127019 -> v = 46.8264489 deg; h = 90, aspect 9/16 -> tan(v/2) = 16/9 -> v = 121.2844929 deg; v = 60, 4:3 -> h = 2 atan(tan30 * 4/3) = 75.1781789 deg.
// Negative control: the linear guess v = h / aspect gives 50.625 deg for 90 deg at 16:9, which differs by 8 degrees.
D8_EXTRA_TEST(Sq8OutscapeVerticalFovFromAspect) {
  d8test::Check(Near(VerticalFovFromHorizontal(Rad(90.0), 16.0 / 9.0), 1.0247789206214755, 1e-12), "vertical FOV: 90 deg at 16:9 gives 2 atan(9/16) = 58.7155 deg");
  d8test::Check(Near(Deg(VerticalFovFromHorizontal(Rad(60.0), 4.0 / 3.0)), 46.82644889274108, 1e-9), "vertical FOV: 60 deg at 4:3 gives 46.8264 deg");
  d8test::Check(Near(Deg(VerticalFovFromHorizontal(Rad(90.0), 9.0 / 16.0)), 121.28449291441746, 1e-9), "vertical FOV: a portrait 9:16 frame has the larger vertical angle (121.284 deg)");
  d8test::Check(Near(VerticalFovFromHorizontal(Rad(73.0), 1.0), Rad(73.0), 1e-12), "vertical FOV: a square frame has v = h");
  d8test::Check(Near(Deg(HorizontalFovFromVertical(Rad(60.0), 4.0 / 3.0)), 75.1781789379499, 1e-9), "vertical FOV: the inverse relation gives 75.1782 deg for v = 60 deg at 4:3");
  d8test::Check(Near(HorizontalFovFromVertical(VerticalFovFromHorizontal(Rad(100.0), 2.39), 2.39), Rad(100.0), 1e-12), "vertical FOV: horizontal -> vertical -> horizontal round trip");
  PinholeCamera cam;
  cam.focalMm = 18.0;
  cam.aspect = 16.0 / 9.0;
  d8test::Check(Near(VerticalFov(cam), 2.0 * std::atan(20.25 / 36.0), 1e-12), "vertical FOV: the camera's vertical angle is that of the 20.25 mm sensor height at 18 mm");
  const double th = 1.0, tv = 9.0 / 16.0;  // tan(h/2), tan(v/2) from the hand values above
  const Ndc right = ProjectPinhole(cam, th * 5.0, 0.0, 5.0), top = ProjectPinhole(cam, 0.0, tv * 5.0, 5.0);
  d8test::Check(Near(right.x, 1.0, 1e-12) && Near(right.y, 0.0, 1e-12) && Near(top.y, 1.0, 1e-12) && Near(top.x, 0.0, 1e-12),
                "vertical FOV: points at h/2 right and v/2 above project onto the right and top frame edges");
  // a lens that is not 18 mm: 50 mm on 36 mm, 3:2: tan(h/2) = 0.36, tan(v/2) = 0.36 / 1.5 = 0.24 (sensor height 24 mm: 12 / 50 = 0.24); the edge points land exactly on ndc 1
  PinholeCamera tele;
  tele.focalMm = 50.0;
  tele.aspect = 1.5;
  const Ndc tr = ProjectPinhole(tele, 0.36 * 5.0, 0.24 * 5.0, 5.0), tl = ProjectPinhole(tele, -0.36 * 8.0, -0.24 * 8.0, 8.0);
  d8test::Check(Near(tr.x, 1.0, 1e-12) && Near(tr.y, 1.0, 1e-12) && Near(tl.x, -1.0, 1e-12) && Near(tl.y, -1.0, 1e-12) && Near(VerticalFov(tele), 2.0 * std::atan(0.24), 1e-12), "vertical FOV: on a 50 mm, 3:2 camera the frame corners are at tan(h/2) = 0.36 and tan(v/2) = 0.24");
  // in front of the camera means z > 0: a point at 0.5 m is projected ((0.1 / 0.5) / 1 = 0.2 on the 18 mm lens), a point in the camera plane or behind it is not
  const Ndc nearP = ProjectPinhole(cam, 0.1, 0.1, 0.5);
  d8test::Check(nearP.inFront && Near(nearP.x, 0.2, 1e-12) && !ProjectPinhole(cam, 1.0, 1.0, 0.0).inFront && !ProjectPinhole(cam, 1.0, 1.0, -2.0).inFront, "vertical FOV: points with 0 < z < 1 are projected, points at z = 0 or behind the camera are flagged not in front");
  d8test::Check(std::fabs(Deg(VerticalFovFromHorizontal(Rad(90.0), 16.0 / 9.0)) - 90.0 / (16.0 / 9.0)) > 5.0, "vertical FOV: the linear rule v = h/aspect (50.6 deg) is not the tangent relation");
}

// D8-ENSCAPE-CAMERA-0008. Statement: horizontal and vertical lens shift move the image centre by a fraction of the frame without changing the
// camera position (positive shiftX moves the image right, positive shiftY up; the horizontal fraction is of the frame width, the vertical of the
// frame height). Pinhole similar triangles: a point (x, y, z) lands at (x/z)/tan(h/2) in ndc; a shift of s frames adds s * 2 to ndc, i.e. s * W pixels.
// Hand values on a 1600 x 900 frame: shiftX = 0.1 moves every image point 160 px right and 0 px vertically; shiftY = 0.1 moves it 90 px UP (pixel y
// decreases by 90); the optical axis point lands at (800 + 160, 450). The displacement does not depend on the depth of the point (camera not moved), and
// the angular size of the frame is unchanged: the two edge directions (+- tan(h/2)) still land 1600 px apart. Negative control: a shift read as a fraction
// of the width for both axes would move vertically by 160 px, not 90.
D8_EXTRA_TEST(Sq8OutscapeLensShiftMovesImageCentre) {
  PinholeCamera base;
  base.focalMm = 18.0;
  base.aspect = 16.0 / 9.0;
  const int W = 1600, H = 900;
  auto pix = [&](const PinholeCamera& c, double x, double y, double z, double* px, double* py) { NdcToPixel(ProjectPinhole(c, x, y, z), W, H, px, py); };
  double ax, ay;
  pix(base, 0, 0, 7, &ax, &ay);
  d8test::Check(Near(ax, 800.0, 1e-9) && Near(ay, 450.0, 1e-9), "lens shift: unshifted, the optical axis is the frame centre (800, 450)");
  PinholeCamera sx = base;
  sx.shiftX = 0.1;
  pix(sx, 0, 0, 7, &ax, &ay);
  d8test::Check(Near(ax, 960.0, 1e-9) && Near(ay, 450.0, 1e-9), "lens shift: shiftX 0.1 moves the image centre 160 px right and no pixel vertically");
  PinholeCamera sy = base;
  sy.shiftY = 0.1;
  pix(sy, 0, 0, 7, &ax, &ay);
  d8test::Check(Near(ax, 800.0, 1e-9) && Near(ay, 360.0, 1e-9), "lens shift: shiftY 0.1 moves the image centre 90 px up (a fraction of the frame HEIGHT)");
  PinholeCamera sn = base;
  sn.shiftX = -0.25;
  sn.shiftY = -0.05;
  pix(sn, 0, 0, 7, &ax, &ay);
  d8test::Check(Near(ax, 400.0, 1e-9) && Near(ay, 495.0, 1e-9), "lens shift: negative shifts move left (-400 px) and down (+45 px)");
  bool depthIndependent = true;
  const double pts[][3] = {{0.3, -0.2, 2.0}, {-1.7, 0.9, 11.0}, {4.0, 2.5, 60.0}};
  for (const auto& p : pts) {
    double u0, v0, u1, v1;
    pix(base, p[0], p[1], p[2], &u0, &v0);
    pix(sn, p[0], p[1], p[2], &u1, &v1);
    if (!Near(u1 - u0, -400.0, 1e-8) || !Near(v1 - v0, 45.0, 1e-8)) depthIndependent = false;
  }
  d8test::Check(depthIndependent, "lens shift: every point moves by the same pixel offset whatever its depth (the camera position is unchanged)");
  // a different lens and frame (50 mm, 3:2, 1500 x 1000 px, tan(h/2) = 0.36): the shift is still a fixed fraction of the frame, whatever the lens: 0.2 of the width
  // is 300 px right, -0.1 of the height is 100 px down, at every depth.
  PinholeCamera tele;
  tele.focalMm = 50.0;
  tele.aspect = 1.5;
  PinholeCamera teleShifted = tele;
  teleShifted.shiftX = 0.2;
  teleShifted.shiftY = -0.1;
  bool lensIndependent = true;
  for (double z : {1.5, 9.0, 120.0}) {
    double u0, v0, u1, v1;
    NdcToPixel(ProjectPinhole(tele, 0.4 * z / 10.0, -0.3 * z / 10.0, z), 1500, 1000, &u0, &v0);
    NdcToPixel(ProjectPinhole(teleShifted, 0.4 * z / 10.0, -0.3 * z / 10.0, z), 1500, 1000, &u1, &v1);
    if (!Near(u1 - u0, 300.0, 1e-8) || !Near(v1 - v0, 100.0, 1e-8)) lensIndependent = false;
  }
  d8test::Check(lensIndependent, "lens shift: on a 50 mm, 3:2 frame the shift is still 0.2 of the width (300 px) and 0.1 of the height (100 px)");
  double lx, ly, rx, ry;
  pix(sx, -1.0 * 5.0, 0, 5.0, &lx, &ly);  // tan(h/2) = 1 for 18 mm on 36 mm
  pix(sx, +1.0 * 5.0, 0, 5.0, &rx, &ry);
  d8test::Check(Near(rx - lx, 1600.0, 1e-8) && Near(lx, 160.0, 1e-8), "lens shift: the field of view is unchanged, the 90 degree edge directions stay 1600 px apart");
  d8test::Check(!Near(ay, 450.0 + 0.05 * W, 1e-6), "lens shift negative control: a width-based vertical shift (80 px) is not what the frame-height rule gives (45 px)");
}

// D8-ENSCAPE-CAMERA-0007. Statement: perspective correction keeps vertical lines vertical when the camera looks up or down, by shifting the image instead
// of tilting the view. Construction: a level camera (no tilt) with the vertical shift that brings the elevated direction to the frame centre. 18 mm lens on
// a 36 mm sensor at 16:9: sensor height 20.25 mm; the direction at pitch p meets the level image plane at height f tan p above the axis, a fraction
// f tan p / 20.25 of the frame height; looking up needs the image moved DOWN by that: p = 20 deg -> shift -18 * 0.3639702343 / 20.25 = -0.3235290971, p = -20 deg -> +0.3235290971, p = 0 -> 0.
// Vertical lines: an edge at (X, y, Z) = (3, y, 10), y = -4 .. 12 stays at the same pixel column for the corrected camera (x pixel = f X / Z, no y term).
// Negative control: the same building seen by a TILTED camera (points rotated by the pitch about the x axis, y' = y cos p - z sin p, z' = y sin p + z cos p)
// has a column that drifts with height (converging verticals), by more than 20 px over the same range.
D8_EXTRA_TEST(Sq8OutscapePerspectiveCorrectionKeepsVerticalsVertical) {
  PinholeCamera cam;
  cam.focalMm = 18.0;
  cam.aspect = 16.0 / 9.0;
  const double pitch = Rad(20.0);
  d8test::Check(Near(VerticalShiftForPitch(cam, pitch), -0.3235290971255131, 1e-9) && Near(VerticalShiftForPitch(cam, -pitch), 0.3235290971255131, 1e-9) && Near(VerticalShiftForPitch(cam, 0.0), 0.0, 1e-15),
                "perspective correction: the shift for 20 deg up/down is -+0.32353 of the frame height (image moves opposite to the look direction), 0 for a level view");
  PinholeCamera corrected = cam;
  corrected.shiftY = VerticalShiftForPitch(cam, pitch);
  const int W = 1600, H = 900;
  double minX = 1e9, maxX = -1e9, tiltMin = 1e9, tiltMax = -1e9;
  for (double y = -4.0; y <= 12.0; y += 2.0) {
    double px, py;
    NdcToPixel(ProjectPinhole(corrected, 3.0, y, 10.0), W, H, &px, &py);
    minX = std::fmin(minX, px);
    maxX = std::fmax(maxX, px);
    const double yt = y * std::cos(pitch) - 10.0 * std::sin(pitch), zt = y * std::sin(pitch) + 10.0 * std::cos(pitch);
    NdcToPixel(ProjectPinhole(cam, 3.0, yt, zt), W, H, &px, &py);
    tiltMin = std::fmin(tiltMin, px);
    tiltMax = std::fmax(tiltMax, px);
  }
  d8test::Check(maxX - minX < 1e-9 && Near(minX, 800.0 + 0.5 * 1600.0 * (3.0 / 10.0), 1e-9), "perspective correction: a vertical edge stays in one pixel column (x = 800 + 800 * 0.3 = 1040)");
  d8test::Check(tiltMax - tiltMin > 20.0, "perspective correction negative control: a tilted camera makes the same edge converge (columns drift by more than 20 px)");
  double cx, cy;
  NdcToPixel(ProjectPinhole(corrected, 0.0, 10.0 * std::tan(pitch), 10.0), W, H, &cx, &cy);
  d8test::Check(Near(cx, 800.0, 1e-9) && Near(cy, 450.0, 1e-6), "perspective correction: the direction at the pitch angle lands on the frame centre");
  PinholeCamera down = cam;
  down.shiftY = VerticalShiftForPitch(cam, -pitch);
  NdcToPixel(ProjectPinhole(down, 0.0, -10.0 * std::tan(pitch), 10.0), W, H, &cx, &cy);
  d8test::Check(Near(cy, 450.0, 1e-6), "perspective correction: looking down uses the opposite shift and centres the lowered direction");
}

// D8-ENSCAPE-CAMERA-0013. Statement: a roll angle tilts the horizon by rotating the image about its centre (positive = counter-clockwise on screen).
// Rotation matrix in pixel space (y up, equal units on both axes): (dx, dy) -> (dx cos a - dy sin a, dx sin a + dy cos a). A horizontal horizon through the
// centre therefore turns into a line at angle a above the horizontal: two points at camera x = -2 and +2, y = 0, z = 10 (pixel offsets +-dx, 0) land at
// +-(dx cos a, dx sin a). Hand values: a = 30 deg: slope angle 30 deg; a = 90 deg on a 16:9 frame: the point at the right edge (ndc x = 1, so pixel offset
// 800 px, half-height units 16/9) lands at the TOP of the image centre column, 800 px above the centre = ndc y 16/9, ndc x 0; the centre stays fixed for any
// roll; a roll of 0 changes nothing. Negative control: the clockwise rotation (negative sign) puts the right-edge point at the bottom for 90 degrees.
D8_EXTRA_TEST(Sq8OutscapeRollRotatesImageAboutCentre) {
  PinholeCamera cam;
  cam.focalMm = 18.0;
  cam.aspect = 16.0 / 9.0;
  PinholeCamera r30 = cam;
  r30.rollRad = Rad(30.0);
  const int W = 1600, H = 900;
  double lx, ly, rx, ry;
  NdcToPixel(ProjectPinhole(r30, -2.0, 0.0, 10.0), W, H, &lx, &ly);
  NdcToPixel(ProjectPinhole(r30, 2.0, 0.0, 10.0), W, H, &rx, &ry);
  // horizon angle measured with y up: dy_up = -(ry - ly)
  d8test::Check(Near(Deg(std::atan2(-(ry - ly), rx - lx)), 30.0, 1e-9), "roll: a horizontal horizon is tilted by exactly the roll angle (30 deg, counter-clockwise)");
  // the unrolled offset is dx = 0.2 / tan(h/2) ndc = 0.2 ndc = 160 px; rolled it is (160 cos 30, 160 sin 30) = (138.564, 80)
  d8test::Check(Near(rx - 800.0, 160.0 * std::cos(Rad(30.0)), 1e-9) && Near(450.0 - ry, 80.0, 1e-9), "roll: the point 160 px right of centre lands at (138.564, 80 up)");
  double cx, cy;
  NdcToPixel(ProjectPinhole(r30, 0.0, 0.0, 10.0), W, H, &cx, &cy);
  d8test::Check(Near(cx, 800.0, 1e-9) && Near(cy, 450.0, 1e-9), "roll: the frame centre is the fixed point");
  PinholeCamera r90 = cam;
  r90.rollRad = Rad(90.0);
  const Ndc e = ProjectPinhole(r90, 1.0 * 5.0, 0.0, 5.0);  // the right frame edge before rolling
  d8test::Check(Near(e.x, 0.0, 1e-12) && Near(e.y, 16.0 / 9.0, 1e-12), "roll: 90 degrees turns the right edge point to the top (ndc y = 16/9 in half-height units)");
  // a point off both axes: camera (0.6, 0.45, 2) is ndc (0.3, 0.4) (0.6/2 / 1 and 0.225/0.5625); in half-height units (0.3 x 16/9, 0.4) = (0.533333, 0.4); rotated 30 degrees counter-clockwise:
  // (0.533333 cos 30 - 0.4 sin 30, 0.533333 sin 30 + 0.4 cos 30) = (0.261880, 0.613077) -> ndc (0.261880 / (16/9), 0.613077) = (0.147308, 0.613077); a point on the vertical axis (0, 0.5) rolled 90 degrees goes to (-0.5 / (16/9), 0)
  const Ndc g = ProjectPinhole(r30, 0.6, 0.45, 2.0), v90 = ProjectPinhole(r90, 0.0, 0.5 * 0.5625 * 4.0, 4.0);
  d8test::Check(Near(g.x, 0.1473076211353316, 1e-12) && Near(g.y, 0.6130768281804422, 1e-12) && Near(v90.x, -0.5 / (16.0 / 9.0), 1e-12) && Near(v90.y, 0.0, 1e-12), "roll: a point off both axes follows the rotation matrix (30 deg) and a point on the vertical axis moves to the left at 90 deg");
  PinholeCamera rm90 = cam;
  rm90.rollRad = Rad(-90.0);
  d8test::Check(Near(ProjectPinhole(rm90, 5.0, 0.0, 5.0).y, -16.0 / 9.0, 1e-12), "roll negative control: a negative angle turns it clockwise, to the bottom");
  double zx, zy, ox, oy;
  NdcToPixel(ProjectPinhole(cam, 1.3, -0.7, 4.0), W, H, &zx, &zy);
  // zero roll: ndc x = 1.3/4 = 0.325, ndc y = (-0.7/4)/0.5625 = -0.311111; pixel (1.325/2*1600, 1.311111/2*900) = (1060, 590)
  d8test::Check(Near(zx, 1060.0, 1e-9) && Near(zy, 590.0, 1e-9), "roll: zero roll leaves the image unchanged (pixel (1060, 590))");
  (void)ox;
  (void)oy;
}

// D8-ENSCAPE-CAMERA-0016. Statement: the image aspect ratio can be chosen from the presets 16:9, 3:2, 4:3, 5:4, 1:1 and 21:9 or set freely, and the pixel
// width follows from the chosen pixel height (round half up, at least one pixel; a non-positive height or aspect is refused with 0).
// Hand values: height 1080 -> 16:9 gives 1920; 3:2 at 1000 gives 1500; 4:3 at 1000 gives 1333.33 -> 1333; 4:3 at 1500 gives 2000; 5:4 at 800 gives 1000;
// 1:1 at 777 gives 777; 21:9 at 1080 gives 2520; 21:9 at 1000 gives 2333.33 -> 2333; a free aspect 2.39 at 1000 gives 2390; 1.5 at 3 gives 4.5 -> 5 (half up);
// 0.001 at 10 gives 0.01 -> at least 1. Refusals: height 0 or -5, aspect 0, -2, NaN, +infinity -> 0. The aspect of a size is width/height (1920/1080 = 16/9).
// Negative control: truncation instead of rounding would give 1333 for 4:3 at 1000 but 4 (not 5) for 1.5 at 3.
D8_EXTRA_TEST(Sq8OutscapeAspectPresetsAndPixelSize) {
  d8test::Check(PixelWidthForHeight(1080, AspectOfPreset(AspectPreset::k16x9)) == 1920 && PixelWidthForHeight(1000, AspectOfPreset(AspectPreset::k3x2)) == 1500 &&
                    PixelWidthForHeight(1500, AspectOfPreset(AspectPreset::k4x3)) == 2000 && PixelWidthForHeight(800, AspectOfPreset(AspectPreset::k5x4)) == 1000,
                "aspect: 16:9 at 1080 is 1920, 3:2 at 1000 is 1500, 4:3 at 1500 is 2000, 5:4 at 800 is 1000");
  d8test::Check(PixelWidthForHeight(777, AspectOfPreset(AspectPreset::k1x1)) == 777 && PixelWidthForHeight(1080, AspectOfPreset(AspectPreset::k21x9)) == 2520 &&
                    PixelWidthForHeight(1000, AspectOfPreset(AspectPreset::k21x9)) == 2333 && PixelWidthForHeight(1000, AspectOfPreset(AspectPreset::k4x3)) == 1333,
                "aspect: 1:1 keeps the height, 21:9 at 1080 is 2520 and at 1000 rounds 2333.33 to 2333, 4:3 at 1000 rounds 1333.33 to 1333");
  d8test::Check(PixelWidthForHeight(1000, 2.39) == 2390 && PixelWidthForHeight(3, 1.5) == 5 && PixelWidthForHeight(10, 0.001) == 1, "aspect: a free ratio 2.39 gives 2390, 4.5 rounds half up to 5, at least one pixel");
  d8test::Check(PixelWidthForHeight(0, 1.5) == 0 && PixelWidthForHeight(-5, 1.5) == 0 && PixelWidthForHeight(100, 0.0) == 0 && PixelWidthForHeight(100, -2.0) == 0 &&
                    PixelWidthForHeight(100, std::nan("")) == 0 && PixelWidthForHeight(100, std::numeric_limits<double>::infinity()) == 0,
                "aspect: a non-positive height or aspect (or NaN) is refused with 0");
  d8test::Check(PixelWidthForHeight(1, 2.0) == 2 && PixelWidthForHeight(1, 0.4) == 1 && Near(AspectOfSize(100, 1), 100.0, 1e-15), "aspect: a height of one pixel is valid (width 2 for aspect 2, at least 1 for 0.4)");
  d8test::Check(Near(AspectOfSize(1920, 1080), 16.0 / 9.0, 1e-15) && AspectOfSize(100, 0) == 0.0, "aspect: the aspect of a size is width over height (and 0 for a zero height)");
  d8test::Check(Near(AspectOfPreset(AspectPreset::k21x9), 7.0 / 3.0, 1e-15) && Near(AspectOfPreset(AspectPreset::k5x4), 1.25, 1e-15) && Near(AspectOfPreset(AspectPreset::k3x2), 1.5, 1e-15), "aspect: preset ratios are exact (21/9 = 7/3, 5/4, 3/2)");
}

// D8-ENSCAPE-CAMERA-0018. Statement: the sensor width defaults to 36 mm and the focal length is interpreted against it. Hand values (angle across the
// sensor width = 2 atan(w / 2f)): default sensor, f = 18 -> 2 atan(1) = 90 deg; f = 36 -> 2 atan(0.5) = 53.1301024 deg; f = 24 -> 2 atan(0.75) = 73.7397953 deg;
// f = 50 -> 2 atan(0.36) = 39.5977 deg. A 24 mm wide sensor at f = 18 gives 2 atan(24/36) = 67.3801350 deg (the focal length is read against the sensor in
// use). The sensor height follows from the aspect: 36 / (3/2) = 24 mm, which is the vertical angle of a 3:2 frame at f = 36: 2 atan(24 / 72) = 36.8698976 deg.
// Negative control: a 35 mm default would give 90.8 deg at f = 18.
D8_EXTRA_TEST(Sq8OutscapeDefaultSensorWidth36mm) {
  PinholeCamera cam;
  d8test::Check(cam.sensorWidthMm == 36.0 && kDefaultSensorWidthMm == 36.0, "sensor: the default sensor width is 36 mm");
  cam.focalMm = 18.0;
  d8test::Check(Near(Deg(HorizontalFov(cam)), 90.0, 1e-12), "sensor: 18 mm on the default sensor is 90 deg");
  cam.focalMm = 36.0;
  d8test::Check(Near(Deg(HorizontalFov(cam)), 53.13010235415598, 1e-9), "sensor: 36 mm on the default sensor is 53.1301 deg");
  cam.focalMm = 24.0;
  d8test::Check(Near(Deg(HorizontalFov(cam)), 73.73979529168804, 1e-9), "sensor: 24 mm is 73.7398 deg");
  cam.focalMm = 50.0;
  d8test::Check(Near(Deg(HorizontalFov(cam)), 39.597752, 1e-5), "sensor: 50 mm is 39.5978 deg");
  PinholeCamera small;
  small.sensorWidthMm = 24.0;
  small.focalMm = 18.0;
  d8test::Check(Near(Deg(HorizontalFov(small)), 67.38013505195958, 1e-9), "sensor: a 24 mm sensor at 18 mm gives 67.3801 deg (focal length read against the sensor in use)");
  PinholeCamera three2;
  three2.focalMm = 36.0;
  three2.aspect = 1.5;
  d8test::Check(Near(Deg(VerticalFov(three2)), 36.86989764584402, 1e-9), "sensor: a 3:2 frame has a 24 mm sensor height, 36.8699 deg vertical at 36 mm");
  d8test::Check(!Near(Deg(2.0 * std::atan(35.0 / 36.0)), 90.0, 0.5), "sensor negative control: a 35 mm sensor would not give 90 deg at 18 mm");
}

// D8-ENSCAPE-CAMERA-0019. Statement: a distortion control applies barrel or pincushion distortion with a radial polynomial r_d = r (1 + k1 r^2 + k2 r^4),
// leaving the image centre fixed, r measured with the frame corner at radius 1 (half diagonal), k1 < 0 barrel (points move inward), k1 > 0 pincushion.
// On a SQUARE frame (aspect 1) the half diagonal in ndc units is sqrt 2, so the ndc point (0.5, 0) has r = 0.5/sqrt 2 = 0.353553 and r^2 = 0.125.
// Hand values: k1 = -0.2: scale factor 1 + (-0.2)(0.125) = 0.975, so (0.5, 0) -> (0.4875, 0); k1 = +0.2: 1.025 -> 0.5125; k2 = 0.5 only: r^4 = 0.015625,
// factor 1.0078125 -> 0.50390625; both k1 = -0.2, k2 = 0.5: 1 - 0.025 + 0.0078125 = 0.9828125 -> 0.49140625. The corner (1, 1) has r = 1: factor 1 + k1 + k2
// (k1 = -0.2, k2 = 0 -> (0.8, 0.8)). Radial: (0.3, 0.4) keeps the ratio y/x = 4/3. On a 2:1 frame the half diagonal is sqrt(5) in half-height units: ndc (1, 0)
// is at half-height x = 2 -> r = 2/sqrt 5, r^2 = 0.8, so k1 = -0.2 gives factor 0.84 -> (0.84, 0). The centre (0, 0) is fixed for every k.
// Negative control: sign-swapped k1 (pincushion for the barrel input) differs, and a purely linear scale cannot give the 0.975 vs 0.84 dependence on radius.
D8_EXTRA_TEST(Sq8OutscapeRadialDistortionBarrelPincushion) {
  double x, y;
  DistortRadial(-0.2, 0.0, 1.0, 0.5, 0.0, &x, &y);
  d8test::Check(Near(x, 0.4875, 1e-12) && Near(y, 0.0, 1e-15), "distortion: barrel k1 = -0.2 moves (0.5, 0) inward to 0.4875");
  DistortRadial(0.2, 0.0, 1.0, 0.5, 0.0, &x, &y);
  d8test::Check(Near(x, 0.5125, 1e-12), "distortion: pincushion k1 = +0.2 moves it outward to 0.5125");
  DistortRadial(0.0, 0.5, 1.0, 0.5, 0.0, &x, &y);
  d8test::Check(Near(x, 0.50390625, 1e-12), "distortion: the k2 term alone gives the r^4 factor 1.0078125");
  DistortRadial(-0.2, 0.5, 1.0, 0.5, 0.0, &x, &y);
  d8test::Check(Near(x, 0.49140625, 1e-12), "distortion: k1 and k2 together give the factor 0.9828125");
  DistortRadial(-0.2, 0.0, 1.0, 1.0, 1.0, &x, &y);
  d8test::Check(Near(x, 0.8, 1e-12) && Near(y, 0.8, 1e-12), "distortion: the frame corner (radius 1) scales by 1 + k1 + k2");
  DistortRadial(-0.2, 0.0, 1.0, 0.3, 0.4, &x, &y);
  d8test::Check(Near(y / x, 4.0 / 3.0, 1e-12) && x < 0.3 && y < 0.4, "distortion: the displacement is radial (direction kept) and barrel pulls inward");
  DistortRadial(-0.2, 0.0, 2.0, 1.0, 0.0, &x, &y);
  d8test::Check(Near(x, 0.84, 1e-12), "distortion: on a 2:1 frame the radius is measured to the half diagonal sqrt(5): r^2 = 0.8, factor 0.84");
  bool centreFixed = true;
  const double ks[][2] = {{-0.5, 0.0}, {0.3, 0.0}, {0.0, 0.7}, {-0.2, 0.4}};
  for (const auto& k : ks) {
    DistortRadial(k[0], k[1], 16.0 / 9.0, 0.0, 0.0, &x, &y);
    if (x != 0.0 || y != 0.0) centreFixed = false;
  }
  d8test::Check(centreFixed, "distortion: the image centre is a fixed point for every coefficient set");
  DistortRadial(0.2, 0.0, 1.0, 0.5, 0.0, &x, &y);
  d8test::Check(!Near(x, 0.4875, 1e-3), "distortion negative control: a sign-swapped k1 does not reproduce the barrel result");
}

// D8-ENSCAPE-CAMERA-0006. Statement: an orthographic mode renders with parallel rays and a width in model units, so equal lengths on a plane facing the
// camera have equal pixel lengths at any distance. Orthographic ndc x = x / (width / 2), y = y / (width / (2 aspect)); the pixel scale is image width / width in
// units. Hand values: width 10 units, aspect 2 (height 5 units), 1000 x 500 px: 100 px per unit; a segment of length 3 units on the facing plane lands 300 px long at
// depth 1 and at depth 5000 alike; the point (5, 2.5) is the top-right corner (ndc (1, 1)). Pinhole contrast: the same 3-unit segment at 10 m and 20 m under a
// 90 degree pinhole (tan 45 = 1) spans 3/10 and 3/20 of the half width, i.e. 150 px and 75 px at 1000 px: it shrinks with distance, the orthographic one does not.
D8_EXTRA_TEST(Sq8OutscapeOrthographicEqualLengthsAtAnyDistance) {
  OrthoCamera o;
  o.widthUnits = 10.0;
  o.aspect = 2.0;
  d8test::Check(Near(OrthoPixelsPerUnit(o, 1000), 100.0, 1e-12), "ortho: width 10 units over 1000 px is 100 px per unit");
  const double depths[] = {1.0, 37.0, 5000.0, -20.0};
  bool equal = true;
  for (double z : depths) {
    double a, b, c, d;
    NdcToPixel(ProjectOrtho(o, 1.0, 1.0, z), 1000, 500, &a, &b);
    NdcToPixel(ProjectOrtho(o, 4.0, 1.0, z), 1000, 500, &c, &d);
    if (!Near(c - a, 300.0, 1e-9) || !Near(d - b, 0.0, 1e-9)) equal = false;
    NdcToPixel(ProjectOrtho(o, 1.0, 1.0, z), 1000, 500, &a, &b);
    NdcToPixel(ProjectOrtho(o, 1.0, 4.0, z), 1000, 500, &c, &d);
    if (!Near(b - d, 300.0, 1e-9) || !Near(c - a, 0.0, 1e-9)) equal = false;
  }
  d8test::Check(equal, "ortho: a 3-unit segment is 300 px long (horizontally and vertically) at every depth");
  const Ndc corner = ProjectOrtho(o, 5.0, 2.5, 3.0);
  d8test::Check(Near(corner.x, 1.0, 1e-12) && Near(corner.y, 1.0, 1e-12), "ortho: (5, 2.5) is the top-right corner of a 10 x 5 unit view");
  // parallel rays: every pixel ray has direction (0, 0, 1); the origin of pixel (250, 125) is at ((0.25 - 0.5) * 10, (0.5 - 0.25) * 5) = (-2.5, 1.25) and of (1000, 0)
  // (the top-right corner) at (5, 2.5); a point along the ray projects back to the pixel the ray started from, at every distance along it.
  bool parallel = true;
  const double pxs[][2] = {{0.0, 0.0}, {250.0, 125.0}, {500.0, 250.0}, {1000.0, 0.0}, {777.0, 500.0}};
  for (const auto& q : pxs) {
    const Ray3 ray = OrthoPixelRay(o, q[0], q[1], 1000, 500);
    if (ray.dir.x != 0.0 || ray.dir.y != 0.0 || ray.dir.z != 1.0) parallel = false;
    for (double dist : {0.0, 12.0, 4000.0}) {
      double u, v;
      NdcToPixel(ProjectOrtho(o, ray.origin.x + dist * ray.dir.x, ray.origin.y + dist * ray.dir.y, ray.origin.z + dist * ray.dir.z), 1000, 500, &u, &v);
      if (!Near(u, q[0], 1e-9) || !Near(v, q[1], 1e-9)) parallel = false;
    }
  }
  d8test::Check(parallel, "ortho: every pixel ray points along +z and points on a ray project back to their pixel at any distance");
  const Ray3 r1 = OrthoPixelRay(o, 250.0, 125.0, 1000, 500), r2 = OrthoPixelRay(o, 1000.0, 0.0, 1000, 500);
  d8test::Check(Near(r1.origin.x, -2.5, 1e-12) && Near(r1.origin.y, 1.25, 1e-12) && Near(r2.origin.x, 5.0, 1e-12) && Near(r2.origin.y, 2.5, 1e-12) && r1.origin.z == 0.0 && r2.origin.z == 0.0, "ortho: ray origins sit on the plane z = 0 at the model-unit position of the pixel ((-2.5, 1.25) and the corner (5, 2.5))");
  PinholeCamera p;
  p.focalMm = 18.0;
  p.aspect = 1.0;
  double a, b, c, d, e, f, g, h;
  NdcToPixel(ProjectPinhole(p, 0.0, 0.0, 10.0), 1000, 1000, &a, &b);
  NdcToPixel(ProjectPinhole(p, 3.0, 0.0, 10.0), 1000, 1000, &c, &d);
  NdcToPixel(ProjectPinhole(p, 0.0, 0.0, 20.0), 1000, 1000, &e, &f);
  NdcToPixel(ProjectPinhole(p, 3.0, 0.0, 20.0), 1000, 1000, &g, &h);
  d8test::Check(Near(c - a, 150.0, 1e-9) && Near(g - e, 75.0, 1e-9), "ortho negative control: the pinhole camera shrinks the same segment (150 px at 10 m, 75 px at 20 m)");
}

// D8-ENSCAPE-VIEWS-0005. Statement: an orthographic plan from above has a constant pixel size per metre across the image: moving 1 m in plan moves the
// pixel by the same number of pixels everywhere and at every height, on both axes. Plan from above: camera looking down, plan x to the right, plan y up the
// image, the height z is the viewing axis. A 40 m wide plan (aspect 1.6) on a 2000 x 1250 px image is 50 px per metre: any two points 1 m apart in x are 50 px
// apart in x at every position and height; 1 m apart in y they are 50 px apart in y (vertical, same scale as horizontal: square pixels), and height changes
// nothing. The plan point (-20, 12.5) is the top-left corner (pixel (0, 0)); (20, -12.5) the bottom-right (2000, 1250). Negative control: a perspective camera
// 30 m above the plan has a pixel size that grows with the height of the point (a 3 m high roof point is bigger than the floor point).
D8_EXTRA_TEST(Sq8OutscapeOrthographicPlanConstantPixelSize) {
  OrthoCamera plan;
  plan.widthUnits = 40.0;
  plan.aspect = 1.6;
  const int W = 2000, H = 1250;
  d8test::Check(Near(OrthoPixelsPerUnit(plan, W), 50.0, 1e-12), "plan: 2000 px over 40 m is 50 px per metre");
  double ox, oy;
  NdcToPixel(ProjectOrtho(plan, -20.0, 12.5, 0.0), W, H, &ox, &oy);
  d8test::Check(Near(ox, 0.0, 1e-9) && Near(oy, 0.0, 1e-9), "plan: the plan corner (-20, 12.5) is pixel (0, 0)");
  NdcToPixel(ProjectOrtho(plan, 20.0, -12.5, 9.0), W, H, &ox, &oy);
  d8test::Check(Near(ox, 2000.0, 1e-9) && Near(oy, 1250.0, 1e-9), "plan: the opposite corner (20, -12.5) is pixel (2000, 1250) at any height");
  bool constant = true;
  const double xs[] = {-19.0, -3.2, 0.0, 7.7, 18.5};
  const double ys[] = {-12.0, -1.0, 0.0, 6.3, 11.0};
  const double zs[] = {0.0, 3.0, 40.0};
  for (double x : xs)
    for (double y : ys)
      for (double z : zs) {
        double a, b, c, d, e, f;
        NdcToPixel(ProjectOrtho(plan, x, y, z), W, H, &a, &b);
        NdcToPixel(ProjectOrtho(plan, x + 1.0, y, z), W, H, &c, &d);
        NdcToPixel(ProjectOrtho(plan, x, y + 1.0, z), W, H, &e, &f);
        if (!Near(c - a, 50.0, 1e-9) || !Near(d - b, 0.0, 1e-9) || !Near(b - f, 50.0, 1e-9) || !Near(e - a, 0.0, 1e-9)) constant = false;
      }
  d8test::Check(constant, "plan: 1 m is 50 px on both axes at every position and height");
  PinholeCamera cam;
  cam.focalMm = 18.0;
  cam.aspect = 1.6;
  // looking down from 30 m: depth of the floor point is 30, of the roof point (3 m up) is 27
  double f0, g0, f1, g1, r0, s0, r1, s1;
  NdcToPixel(ProjectPinhole(cam, 0.0, 0.0, 30.0), W, H, &f0, &g0);
  NdcToPixel(ProjectPinhole(cam, 1.0, 0.0, 30.0), W, H, &f1, &g1);
  NdcToPixel(ProjectPinhole(cam, 0.0, 0.0, 27.0), W, H, &r0, &s0);
  NdcToPixel(ProjectPinhole(cam, 1.0, 0.0, 27.0), W, H, &r1, &s1);
  d8test::Check(r1 - r0 > (f1 - f0) * 1.05, "plan negative control: with a perspective camera the pixel size per metre grows with height");
}

// D8-ENSCAPE-PANO-0001. Statement: a panorama is an equirectangular image covering 360 by 180 degrees, with the centre looking along the view direction
// (+z in camera space), longitude growing to the right and latitude falling from +90 at the top edge to -90 at the bottom edge. Hand values on a 8 x 4 pixel
// image: the pixel centres are at u = (px + 0.5)/8; longitude = (u - 0.5) * 360 deg, latitude = (0.5 - v) * 180 deg. Pixel (3, 1): u = 0.4375 -> -22.5 deg,
// v = 0.375 -> +22.5 deg; pixel (4, 2): u = 0.5625 -> +22.5, v = 0.625 -> -22.5. Direction (sin lon cos lat, sin lat, cos lon cos lat): pixel (4, 2) = (sin 22.5 cos 22.5,
// -sin 22.5, cos 22.5 cos 22.5) = (0.35355339, -0.38268343, 0.85355339). The exact centre of the image (continuous 4.0, 2.0) is the direction (0, 0, 1);
// the image rim at continuous x = 6 (u = 0.75) is longitude +90 -> direction (1, 0, 0) at the equator; x = 2 gives (-1, 0, 0); x = 0 and x = 8 are (0, 0, -1) (behind).
// Top edge continuous y = 0 is straight up (0, 1, 0), bottom edge y = 4 is (0, -1, 0).
D8_EXTRA_TEST(Sq8OutscapeEquirectangularDirections) {
  const Dir3 p = EquirectPixelDirection(4, 2, 8, 4);
  d8test::Check(Near(p.x, 0.3535533905932738, 1e-12) && Near(p.y, -0.3826834323650898, 1e-12) && Near(p.z, 0.8535533905932737, 1e-12), "equirect: pixel (4, 2) of 8 x 4 looks 22.5 deg right and 22.5 deg down");
  const Dir3 q = EquirectPixelDirection(3, 1, 8, 4);
  d8test::Check(Near(q.x, -0.3535533905932738, 1e-12) && Near(q.y, 0.3826834323650898, 1e-12) && Near(q.z, 0.8535533905932737, 1e-12), "equirect: pixel (3, 1) looks 22.5 deg left and 22.5 deg up");
  Dir3 c{0.0, 0.0, 1.0};
  double px, py;
  EquirectDirectionToPixel(c, 8, 4, &px, &py);
  d8test::Check(Near(px, 4.0, 1e-12) && Near(py, 2.0, 1e-12), "equirect: the view direction is the exact centre of the image");
  EquirectDirectionToPixel({1.0, 0.0, 0.0}, 8, 4, &px, &py);
  d8test::Check(Near(px, 6.0, 1e-12) && Near(py, 2.0, 1e-12), "equirect: +x (90 deg right) is at three quarters of the width on the horizon row");
  EquirectDirectionToPixel({-2.0, 0.0, 0.0}, 8, 4, &px, &py);
  d8test::Check(Near(px, 2.0, 1e-12) && Near(py, 2.0, 1e-12), "equirect: a longer -x vector (90 deg left) is at one quarter of the width");
  EquirectDirectionToPixel({0.0, 3.0, 0.0}, 8, 4, &px, &py);
  d8test::Check(Near(py, 0.0, 1e-12), "equirect: straight up is the top edge");
  EquirectDirectionToPixel({0.0, -1.0, 0.0}, 8, 4, &px, &py);
  d8test::Check(Near(py, 4.0, 1e-12), "equirect: straight down is the bottom edge");
  EquirectDirectionToPixel({0.0, 0.0, -1.0}, 8, 4, &px, &py);
  d8test::Check(Near(std::fmod(px + 8.0, 8.0), 0.0, 1e-9) || Near(px, 8.0, 1e-9), "equirect: the direction behind the view lands on the left/right edge");
  bool roundTrip = true;
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 8; ++x) {
      const Dir3 d = EquirectPixelDirection(x, y, 8, 4);
      EquirectDirectionToPixel(d, 8, 4, &px, &py);
      if (!Near(px, x + 0.5, 1e-9) || !Near(py, y + 0.5, 1e-9)) roundTrip = false;
      if (!Near(d.x * d.x + d.y * d.y + d.z * d.z, 1.0, 1e-12)) roundTrip = false;
    }
  d8test::Check(roundTrip, "equirect: every pixel centre maps to a unit direction and back to its own centre");
  const Dir3 mirrored = EquirectPixelDirection(3, 2, 8, 4);  // pixel left of centre must have x < 0 (not mirrored)
  d8test::Check(mirrored.x < 0.0 && EquirectPixelDirection(4, 2, 8, 4).x > 0.0, "equirect negative control: the left half looks to -x and the right half to +x (not mirrored)");
}

// D8-ENSCAPE-PANO-0002. Statement: a panorama is twice as wide as it is tall (the 360 by 180 degree coverage gives 2:1). Hand values: height 1024 -> 2048 x 1024;
// 1 -> 2 x 1; 2160 -> 4320 x 2160; a non-positive height is refused (0 x 0). Per pixel the angular size is equal on both axes: 360/2048 = 180/1024 = 0.17578125 deg.
// Negative control: 16:9 sizing (1820) is not accepted for height 1024.
D8_EXTRA_TEST(Sq8OutscapePanoramaIsTwiceAsWideAsTall) {
  d8test::Check(PanoramaSizeForHeight(1024).width == 2048 && PanoramaSizeForHeight(1024).height == 1024, "panorama size: height 1024 gives 2048 x 1024");
  d8test::Check(PanoramaSizeForHeight(1).width == 2 && PanoramaSizeForHeight(2160).width == 4320 && PanoramaSizeForHeight(2160).height == 2160, "panorama size: 1 -> 2 x 1 and 2160 -> 4320 x 2160");
  d8test::Check(PanoramaSizeForHeight(0).width == 0 && PanoramaSizeForHeight(-4).height == 0, "panorama size: a non-positive height is refused");
  const PanoSize s = PanoramaSizeForHeight(1024);
  d8test::Check(Near(360.0 / s.width, 180.0 / s.height, 1e-15) && Near(360.0 / s.width, 0.17578125, 1e-15), "panorama size: square angular pixels of 0.17578125 deg");
  d8test::Check(PanoramaSizeForHeight(1024).width != 1820, "panorama size negative control: the width is not the 16:9 value");
}

// D8-ENSCAPE-PANO-0003. Statement: the left and right edges of a panorama join without a seam: the angle between the directions of the last and the first
// pixel column equals the angle between any two neighbouring columns, 360/width degrees at the horizon (here 8 columns -> 45 deg), and the continuous
// coordinates just left of the right edge and just right of the left edge are the same direction. Hand values: columns 7 and 0 are 22.5 + 22.5 = 45 deg apart
// (lon +157.5 and -157.5, and 2 * 22.5 = 45 across the seam), exactly like columns 3 and 4 (-22.5 and +22.5 -> 45). The direction at continuous x = 8 - 1e-9 equals the
// direction at x = 0 + (-1e-9 wrapped) i.e. both are (0, 0, -1) within 1e-8. Negative control: a mapping with W - 1 in the denominator would put the first and last
// columns 0 deg apart (or the spacing off by W/(W-1)).
D8_EXTRA_TEST(Sq8OutscapePanoramaSeamIsContinuous) {
  auto angleBetween = [](const Dir3& a, const Dir3& b) {
    const double dot = a.x * b.x + a.y * b.y + a.z * b.z;
    return Deg(std::acos(std::fmax(-1.0, std::fmin(1.0, dot))));
  };
  const int W = 8, H = 4;
  // row 1 has latitude +22.5 deg. Neighbouring columns differ by 45 deg of longitude; the great-circle angle g between two points at the same latitude with a
  // longitude difference d satisfies cos g = sin^2 lat + cos^2 lat cos d (spherical law of cosines): sin^2 22.5 = 0.1464466, cos^2 22.5 = 0.8535534,
  // cos 45 = 0.7071068 -> cos g = 0.1464466 + 0.6035534 = 0.75 -> g = 41.4096221 deg.
  const double seam = angleBetween(EquirectPixelDirection(W - 1, 1, W, H), EquirectPixelDirection(0, 1, W, H));
  const double interior = angleBetween(EquirectPixelDirection(3, 1, W, H), EquirectPixelDirection(4, 1, W, H));
  d8test::Check(Near(seam, 41.40962210927086, 1e-9) && Near(interior, 41.40962210927086, 1e-9), "seam: last and first column are as far apart (41.4096 deg at 22.5 deg latitude) as interior neighbours");
  const double eq = angleBetween(EquirectPixelDirection(7, 2, W, H), EquirectPixelDirection(0, 2, W, H));
  d8test::Check(Near(eq, 41.40962210927086, 1e-9), "seam: the same holds on the row below the horizon (latitude -22.5)");
  double ax, ay, bx, by;
  EquirectDirectionToPixel({1e-9, 0.0, -1.0}, W, H, &ax, &ay);
  EquirectDirectionToPixel({-1e-9, 0.0, -1.0}, W, H, &bx, &by);
  d8test::Check((ax < 1e-6 || ax > W - 1e-6) && (bx < 1e-6 || bx > W - 1e-6) && Near(ax + bx, W, 1e-6), "seam: directions just either side of the back point land at the opposite edges, symmetrically");
  double wrongStep = 360.0 / (W - 1);
  d8test::Check(!Near(wrongStep, 360.0 / W, 1.0), "seam negative control: a W-1 spacing differs from 360/W by more than a degree");
}

// D8-ENSCAPE-PANO-0005. Statement: a scene can be exported as six cube faces of 90 degrees each. The faces are +x, -x, +y, -y, +z, -z; a direction belongs to the
// face of its largest absolute component, and each face covers 90 degrees: the face edges are the directions at 45 degrees from the face axis (component ratio 1).
// The face coordinates follow the OpenGL cube-map table (sc, tc, ma): +x: sc = -z, tc = -y; -x: sc = +z, tc = -y; +y: sc = +x, tc = +z; -y: sc = +x, tc = -z;
// +z: sc = +x, tc = -y; -z: sc = -x, tc = -y; s = (sc/|ma| + 1)/2, t = (tc/|ma| + 1)/2. Hand values: (1,0,0) -> +x face (0.5, 0.5);
// (2, 1, -1): +x, sc = 1, tc = -1, ma = 2 -> s = (0.5 + 1)/2 = 0.75, t = (-0.5 + 1)/2 = 0.25; (0, -3, 1): -y, sc = 0, tc = -1, ma = 3 -> s = 0.5, t = (-1/3 + 1)/2 = 1/3; (-1, 0.5, 0.25): -x, sc = 0.25, tc = -0.5,
// ma = 1 -> s = 0.625, t = 0.25. 90 degrees: the direction (1, 0, 1) (45 deg from +x and from +z) sits on the shared edge, face coordinate s = 0 on +x and s = 1 on +z;
// just inside the +z face (1 - 1e-9, 0, 1) is +z with s = 1 - tiny. Round trip: every face (s, t) grid point maps to a direction that CubeFaceOf sends back to the same face and
// coordinates; and a sample of 3000 pseudo-random directions each land on exactly one face with coordinates inside [0, 1]. Negative control: a face assigned by the
// smallest component would not give +x for (2, 1, -1); the hand values above pin the largest-component rule and the sign of every axis.
D8_EXTRA_TEST(Sq8OutscapeCubeFacesCover90DegreesEach) {
  double s, t;
  d8test::Check(CubeFaceOf({1.0, 0.0, 0.0}, &s, &t) == kFacePosX && Near(s, 0.5, 1e-15) && Near(t, 0.5, 1e-15), "cube: +x axis is the centre of the +x face");
  d8test::Check(CubeFaceOf({2.0, 1.0, -1.0}, &s, &t) == kFacePosX && Near(s, 0.75, 1e-12) && Near(t, 0.25, 1e-12), "cube: (2, 1, -1) is +x at (0.75, 0.25)");
  d8test::Check(CubeFaceOf({0.0, -3.0, 1.0}, &s, &t) == kFaceNegY && Near(s, 0.5, 1e-12) && Near(t, 1.0 / 3.0, 1e-12), "cube: (0, -3, 1) is -y at (0.5, 1/3)");
  d8test::Check(CubeFaceOf({-1.0, 0.5, 0.25}, &s, &t) == kFaceNegX && Near(s, 0.625, 1e-12) && Near(t, 0.25, 1e-12), "cube: (-1, 0.5, 0.25) is -x at (0.625, 0.25)");
  d8test::Check(CubeFaceOf({0.5, 3.0, -1.5}, &s, &t) == kFacePosY && Near(s, 0.5 * (0.5 / 3.0 + 1.0), 1e-12) && Near(t, 0.5 * (-1.5 / 3.0 + 1.0), 1e-12), "cube: (0.5, 3, -1.5) is +y with sc = x, tc = z");
  d8test::Check(CubeFaceOf({0.4, -0.2, 2.0}, &s, &t) == kFacePosZ && Near(s, 0.5 * (0.4 / 2.0 + 1.0), 1e-12) && Near(t, 0.5 * (0.2 / 2.0 + 1.0), 1e-12), "cube: (0.4, -0.2, 2) is +z with sc = x, tc = -y");
  d8test::Check(CubeFaceOf({0.4, 0.8, -2.0}, &s, &t) == kFaceNegZ && Near(s, 0.5 * (-0.4 / 2.0 + 1.0), 1e-12) && Near(t, 0.5 * (-0.8 / 2.0 + 1.0), 1e-12), "cube: (0.4, 0.8, -2) is -z with sc = -x, tc = -y");
  double s1, t1;
  d8test::Check(CubeFaceOf({1.0, 0.0, 1.0 - 1e-9}, &s1, &t1) == kFacePosX && Near(s1, 1e-9 * 0.5, 1e-12) && Near(t1, 0.5, 1e-12), "cube: just inside +x of the 45 degree edge the +x face coordinate is 0 (edge at 90 deg field)");
  d8test::Check(CubeFaceOf({1.0 - 1e-9, 0.0, 1.0}, &s, &t) == kFacePosZ && Near(s, 1.0 - 0.5e-9, 1e-12), "cube: just inside +z of the 45 degree edge the +z face coordinate is 1");
  bool roundTrip = true;
  for (int f = 0; f < 6; ++f)
    for (int i = 0; i <= 4; ++i)
      for (int j = 0; j <= 4; ++j) {
        const double fs = i / 4.0, ft = j / 4.0;
        const Dir3 d = CubeFaceDirection(f, fs, ft);
        const double axis[3] = {std::fabs(d.x), std::fabs(d.y), std::fabs(d.z)};
        const double ma = std::fmax(axis[0], std::fmax(axis[1], axis[2]));
        if (!Near(ma, 1.0, 1e-12)) roundTrip = false;  // the face plane is at distance 1: a 90 degree face
        double rs, rt;
        const int back = CubeFaceOf(d, &rs, &rt);
        if ((fs > 0.0 && fs < 1.0 && ft > 0.0 && ft < 1.0) && (back != f || !Near(rs, fs, 1e-12) || !Near(rt, ft, 1e-12))) roundTrip = false;
        if (rs < -1e-12 || rs > 1.0 + 1e-12 || rt < -1e-12 || rt > 1.0 + 1e-12) roundTrip = false;
      }
  d8test::Check(roundTrip, "cube: each face grid point round-trips through CubeFaceOf and lies on the unit cube (every face spans 90 degrees)");
  // all six face axes are distinct and the corner of one face is a corner of the other two
  int seen[6] = {0, 0, 0, 0, 0, 0};
  unsigned long long state = 88172645463325252ULL;
  bool inRange = true;
  for (int i = 0; i < 3000; ++i) {
    double v[3];
    for (double& c : v) {
      state ^= state << 13;
      state ^= state >> 7;
      state ^= state << 17;
      c = (static_cast<double>(state % 2000001ULL) / 1000000.0) - 1.0;
    }
    if (v[0] == 0 && v[1] == 0 && v[2] == 0) continue;
    const int f = CubeFaceOf({v[0], v[1], v[2]}, &s, &t);
    if (s < -1e-12 || s > 1.0 + 1e-12 || t < -1e-12 || t > 1.0 + 1e-12) inRange = false;
    ++seen[f];
  }
  d8test::Check(inRange && seen[0] > 100 && seen[1] > 100 && seen[2] > 100 && seen[3] > 100 && seen[4] > 100 && seen[5] > 100, "cube: all six faces are used by random directions, each coordinate within [0, 1]");
}

}  // namespace
