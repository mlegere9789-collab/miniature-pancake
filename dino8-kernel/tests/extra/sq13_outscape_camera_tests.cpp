// SQ13 outscape: camera model (dino8/kernel/outscape_camera_model.h, outscape_calc.h AngleOfView, outscape_view.h).
//
// Rows and their narrowed statements:
//  D8-BLENDER-CENSUS-1014 Camera Field of View: the angle of view across the sensor is 2 atan(sensor / (2 focal)); the
//    focal length for a chosen angle is sensor / (2 tan(angle / 2)); a point on the edge ray of that angle lands exactly on
//    the frame edge (ndc +-1) and a point just inside it lands inside; a longer lens gives a smaller angle.
//  D8-BLENDER-CENSUS-1015 Camera Sensor Fit: Horizontal lays the sensor size along the image width, Vertical along the
//    height, Auto along the longer side (the width when the frame is square); the other side covers the same length per
//    pixel; the angles follow from each side's sensor extent.
//  D8-BLENDER-CENSUS-1029 Camera Fisheye FOV: equidistant fisheye, ndc radius = angle from the axis / (FOV / 2), azimuth
//    kept, the circle edge at FOV / 2 (included), directions beyond it are outside, and the map inverts.
//  D8-BLENDER-CENSUS-1031 Camera Convergence Mode: parallel / off-axis / toe-in stereo eyes; the point at the convergence
//    distance has zero parallax for off-axis and toe-in, and not for parallel.
//  D8-BLENDER-CENSUS-1036 Camera Viewport Display Passepartout: outside the camera frame the view is darkened by the
//    opacity, inside (edges included) it is unchanged.
//  D8-BLENDER-CENSUS-1037 Camera Viewport Display Composition Guides: centre, centre diagonal, thirds and golden ratio line
//    positions.
//
// Oracles: independent geometry written in the test (a pinhole with explicit image-plane distances, millimetres per pixel,
// rotation of the eye frame), closed-form constants (the golden ratio (1 + sqrt 5) / 2) and angle tables computed by a
// separate Python script with math.atan (values in the comments).
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_camera_model.h"
#include "dino8/kernel/outscape_view.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;
double Deg(double d) { return d * kPi / 180.0; }
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const char* what) { d8test::Check(ok, what); }

}  // namespace

// Angle table, 36 mm sensor, python 2 * atan(18 / f): 18 mm 90 deg, 24 mm 73.73979529168804, 35 mm 54.43222311461495,
// 50 mm 39.597752709049864, 85 mm 23.913168486298265. 60 degrees needs 36 / (2 tan 30) = 31.176914536239792 mm.
D8_EXTRA_TEST(Sq13OutscapeFieldOfViewIsTwiceTheArcTangentOfHalfTheSensorOverFocal) {
  Chk(Near(os::AngleOfView(36.0, 18.0), kPi / 2, 1e-12), "36 mm sensor at 18 mm: 90 degrees");
  Chk(Near(os::AngleOfView(36.0, 24.0), Deg(73.73979529168804), 1e-12), "36 mm sensor at 24 mm: 73.7398 degrees");
  Chk(Near(os::AngleOfView(36.0, 35.0), Deg(54.43222311461495), 1e-12), "36 mm sensor at 35 mm: 54.4322 degrees");
  Chk(Near(os::AngleOfView(36.0, 50.0), Deg(39.597752709049864), 1e-12), "36 mm sensor at 50 mm: 39.5978 degrees");
  Chk(Near(os::AngleOfView(36.0, 85.0), Deg(23.913168486298265), 1e-12), "36 mm sensor at 85 mm: 23.9132 degrees");
  Chk(os::AngleOfView(36.0, 85.0) < os::AngleOfView(36.0, 50.0) && os::AngleOfView(36.0, 50.0) < os::AngleOfView(36.0, 24.0),
      "a longer lens gives a smaller angle");
  Chk(os::AngleOfView(36.0, 35.0) < os::AngleOfView(43.0, 35.0), "a larger sensor gives a larger angle at one focal length");
  Chk(Near(os::FocalForAngleOfView(36.0, Deg(60.0)), 31.176914536239792, 1e-9), "60 degrees on 36 mm needs 31.1769 mm");
  Chk(Near(os::FocalForAngleOfView(36.0, kPi / 2), 18.0, 1e-9), "90 degrees on 36 mm needs 18 mm");
  Chk(Near(os::AngleOfView(36.0, os::FocalForAngleOfView(36.0, Deg(47.0))), Deg(47.0), 1e-12), "angle -> focal -> angle round trip");
  // Edge ray: a point at angle fov / 2 off the axis, projected by the pinhole camera, lands on the frame edge.
  os::PinholeCamera cam;
  cam.focalMm = 35.0;
  cam.sensorWidthMm = 36.0;
  cam.aspect = 16.0 / 9.0;
  const double fov = os::AngleOfView(36.0, 35.0);
  const double half = std::tan(fov / 2.0);
  const os::Ndc edge = os::ProjectPinhole(cam, half, 0.0, 1.0);
  const os::Ndc inside = os::ProjectPinhole(cam, 0.9 * half, 0.0, 1.0);
  const os::Ndc outside = os::ProjectPinhole(cam, 1.1 * half, 0.0, 1.0);
  Chk(Near(edge.x, 1.0, 1e-12) && Near(inside.x, 0.9, 1e-12) && Near(outside.x, 1.1, 1e-12),
      "the edge ray of the field of view lands at ndc x = 1; 0.9 and 1.1 of it at 0.9 and 1.1");
  Chk(Near(os::HorizontalFov(cam), fov, 1e-12), "the camera's horizontal field of view is the same angle");
  // A lens shift of a fraction s of the frame width moves the whole image by 2 s in ndc: the centre lands at 0.2 and the edge ray at 1.2 for s = 0.1.
  os::PinholeCamera shifted = cam;
  shifted.shiftX = 0.1;
  Chk(Near(os::ProjectPinhole(shifted, 0.0, 0.0, 1.0).x, 0.2, 1e-12) && Near(os::ProjectPinhole(shifted, half, 0.0, 1.0).x, 1.2, 1e-12), "a lens shift of 0.1 of the width moves the image by 0.2 in ndc");
  // The vertical edge ray (tan(v / 2) = tan(h / 2) * 9 / 16) lands on the top frame edge; depth does not matter; a point behind
  // the camera (or in its plane) is not in front.
  const double vhalf = std::tan(os::VerticalFov(cam) / 2.0);
  Chk(Near(os::ProjectPinhole(cam, 0.0, vhalf, 1.0).y, 1.0, 1e-12) && Near(os::ProjectPinhole(cam, 0.0, -vhalf, 1.0).y, -1.0, 1e-12) && Near(os::ProjectPinhole(cam, 0.0, 2.0 * vhalf, 2.0).y, 1.0, 1e-12),
      "the vertical edge rays land at ndc y = +-1, at any depth");
  Chk(os::ProjectPinhole(cam, 0.1, 0.0, 1.0).inFront && !os::ProjectPinhole(cam, 0.1, 0.0, 0.0).inFront && !os::ProjectPinhole(cam, 0.1, 0.0, -1.0).inFront, "only points with positive depth are in front of the camera");
  // Vertical angle at 16:9: tan(v/2) = tan(h/2) * 9 / 16.
  Chk(Near(os::VerticalFov(cam), 2.0 * std::atan(std::tan(fov / 2.0) * 9.0 / 16.0), 1e-12), "vertical angle at 16:9 from the aspect ratio");
}

// Frame 1920 x 1080, sensor 36 mm, focal 18 mm: Horizontal: 90 degrees across, vertical extent 36 * 1080 / 1920 = 20.25 mm
// -> 58.71550708558255 deg. Vertical: 90 degrees tall, width extent 36 * 1920 / 1080 = 64 mm -> 121.28449291441746 deg.
// Auto picks the longer side: Horizontal on this frame, Vertical on 1080 x 1920 (tall).
D8_EXTRA_TEST(Sq13OutscapeSensorFitLaysTheSensorAlongTheChosenOrLongerSide) {
  using F = os::SensorFit;
  const os::SensorExtent h = os::SensorExtentForFit(36.0, 1920, 1080, F::Horizontal);
  Chk(Near(h.widthMm, 36.0) && Near(h.heightMm, 20.25) && h.fitsWidth, "Horizontal on 1920 x 1080: 36 x 20.25 mm");
  const os::SensorExtent v = os::SensorExtentForFit(36.0, 1920, 1080, F::Vertical);
  Chk(Near(v.heightMm, 36.0) && Near(v.widthMm, 64.0) && !v.fitsWidth, "Vertical on 1920 x 1080: 64 x 36 mm");
  const os::SensorExtent a1 = os::SensorExtentForFit(36.0, 1920, 1080, F::Auto);
  Chk(Near(a1.widthMm, 36.0) && Near(a1.heightMm, 20.25) && a1.fitsWidth, "Auto on a wide frame fits the width");
  const os::SensorExtent a2 = os::SensorExtentForFit(36.0, 1080, 1920, F::Auto);
  Chk(Near(a2.heightMm, 36.0) && Near(a2.widthMm, 20.25) && !a2.fitsWidth, "Auto on a tall frame fits the height");
  const os::SensorExtent a3 = os::SensorExtentForFit(36.0, 1000, 1000, F::Auto);
  Chk(Near(a3.widthMm, 36.0) && Near(a3.heightMm, 36.0) && a3.fitsWidth, "Auto on a square frame fits the width");
  const os::SensorExtent a4 = os::SensorExtentForFit(24.0, 1000, 1500, F::Auto);
  Chk(Near(a4.heightMm, 24.0) && Near(a4.widthMm, 16.0), "Auto on 1000 x 1500: the height gets 24 mm and the width 16 mm");
  const os::SensorExtent hv = os::SensorExtentForFit(36.0, 1080, 1920, F::Horizontal);
  Chk(Near(hv.widthMm, 36.0) && Near(hv.heightMm, 64.0), "Horizontal on a tall frame: 36 x 64 mm");
  const os::SensorExtent vh = os::SensorExtentForFit(36.0, 1080, 1920, F::Vertical);
  Chk(Near(vh.heightMm, 36.0) && Near(vh.widthMm, 20.25), "Vertical on a tall frame: 20.25 x 36 mm");
  const os::SensorExtent bad = os::SensorExtentForFit(36.0, 0, 1080, F::Auto);
  Chk(bad.widthMm == 0.0 && bad.heightMm == 0.0, "an empty frame has no sensor extent");

  const os::FovPair fh = os::FieldOfViewForFit(36.0, 18.0, 1920, 1080, F::Horizontal);
  Chk(Near(fh.horizontal, Deg(90.0), 1e-12) && Near(fh.vertical, Deg(58.71550708558255), 1e-12), "Horizontal fit, 18 mm: 90 x 58.7155 degrees");
  const os::FovPair fv = os::FieldOfViewForFit(36.0, 18.0, 1920, 1080, F::Vertical);
  Chk(Near(fv.vertical, Deg(90.0), 1e-12) && Near(fv.horizontal, Deg(121.28449291441746), 1e-12), "Vertical fit, 18 mm: 121.2845 x 90 degrees");
  const os::FovPair fa = os::FieldOfViewForFit(36.0, 18.0, 1080, 1920, F::Auto);
  Chk(Near(fa.vertical, Deg(90.0), 1e-12) && Near(fa.horizontal, Deg(58.71550708558255), 1e-12), "Auto on a tall frame, 18 mm: 58.7155 x 90 degrees");
  const os::FovPair sq = os::FieldOfViewForFit(36.0, 24.0, 1000, 1000, F::Auto);
  Chk(Near(sq.horizontal, Deg(73.73979529168804), 1e-12) && Near(sq.vertical, Deg(73.73979529168804), 1e-12), "square frame: both angles 73.7398 degrees");
  // Independent route: millimetres per pixel, then the angle of each half extent seen from the focal distance.
  for (F fit : {F::Auto, F::Horizontal, F::Vertical}) {
    const int w = 1600, hgt = 900;
    const bool alongW = fit == F::Horizontal || (fit == F::Auto && w >= hgt);
    const double pitch = 36.0 / (alongW ? w : hgt);
    const os::FovPair p = os::FieldOfViewForFit(36.0, 28.0, w, hgt, fit);
    Chk(Near(p.horizontal, 2.0 * std::atan(0.5 * w * pitch / 28.0), 1e-12) && Near(p.vertical, 2.0 * std::atan(0.5 * hgt * pitch / 28.0), 1e-12),
        "angles from the millimetres-per-pixel pitch and half extents");
  }
}

// Equidistant fisheye. FOV 180 degrees: the axis is the centre, 45 degrees off axis is half way (0.5), 90 degrees is the
// circle edge (1). FOV 220 degrees: the edge is at 110 degrees; straight behind the camera (180 degrees) is 1.636.. > 1.
D8_EXTRA_TEST(Sq13OutscapeFisheyeRadiusIsProportionalToTheAngleFromTheAxis) {
  const double f180 = kPi;
  os::FisheyePoint p = os::FisheyeProject(f180, 0.0, 0.0, 1.0);
  Chk(p.inside && Near(p.x, 0.0) && Near(p.y, 0.0), "the view axis is the image centre");
  p = os::FisheyeProject(f180, 1.0, 0.0, 1.0);
  Chk(p.inside && Near(p.x, 0.5, 1e-12) && Near(p.y, 0.0), "45 degrees off axis (180 degree lens): half way to the edge");
  p = os::FisheyeProject(f180, 1.0, 0.0, 0.0);
  Chk(p.inside && Near(p.x, 1.0, 1e-12) && Near(p.y, 0.0), "90 degrees off axis on a 180 degree lens: exactly the circle edge, inside");
  p = os::FisheyeProject(f180, 0.0, -1.0, 1.0);
  Chk(p.inside && Near(p.x, 0.0) && Near(p.y, -0.5, 1e-12), "the azimuth is kept: straight down gives negative y");
  p = os::FisheyeProject(f180, 1.0, 1.0, 0.0);
  Chk(p.inside && Near(p.x, std::sqrt(0.5), 1e-12) && Near(p.y, std::sqrt(0.5), 1e-12), "90 degrees at azimuth 45: the edge point (0.7071, 0.7071)");
  p = os::FisheyeProject(f180, 0.0, 0.0, -1.0);
  Chk(!p.inside, "the direction straight behind a 180 degree lens is outside the circle");
  const double f220 = Deg(220.0);
  p = os::FisheyeProject(f220, 0.0, std::sin(Deg(55.0)), std::cos(Deg(55.0)));
  Chk(p.inside && Near(p.y, 0.5, 1e-12), "220 degree lens: 55 degrees off axis is half way");
  p = os::FisheyeProject(f220, 0.0, 0.0, -1.0);
  Chk(!p.inside && Near(p.x, 0.0) && Near(p.y, 0.0), "220 degree lens: straight behind (180 degrees > 110) is outside");
  p = os::FisheyeProject(f220, std::sin(Deg(100.0)), 0.0, std::cos(Deg(100.0)));
  Chk(p.inside && Near(p.x, 100.0 / 110.0, 1e-12), "220 degree lens: 100 degrees off axis is at 100 / 110");
  p = os::FisheyeProject(f220, std::sin(Deg(120.0)), 0.0, std::cos(Deg(120.0)));
  Chk(!p.inside, "220 degree lens: 120 degrees off axis is outside the circle");
  p = os::FisheyeProject(f220, 0.0, 0.0, 0.0);
  Chk(!p.inside, "the zero vector has no direction");
  // Larger lens FOV pulls the same direction toward the centre.
  const double r90 = os::FisheyeProject(Deg(180.0), std::sin(Deg(60.0)), 0.0, std::cos(Deg(60.0))).x;
  const double r120 = os::FisheyeProject(Deg(240.0), std::sin(Deg(60.0)), 0.0, std::cos(Deg(60.0))).x;
  Chk(Near(r90, 60.0 / 90.0, 1e-12) && Near(r120, 60.0 / 120.0, 1e-12), "60 degrees off axis: 2/3 on a 180 degree lens, 1/2 on a 240 degree lens");
  // Inverse: from the image circle back to a unit direction.
  os::Dir3 d;
  Chk(os::FisheyeDirection(f180, 0.0, 0.0, &d) && Near(d.x, 0) && Near(d.y, 0) && Near(d.z, 1), "the centre looks along the axis");
  Chk(os::FisheyeDirection(f180, 1.0, 0.0, &d) && Near(d.x, 1.0, 1e-12) && Near(d.y, 0, 1e-12) && Near(d.z, 0.0, 1e-12), "the right edge of a 180 degree lens looks along +x");
  Chk(os::FisheyeDirection(f180, 0.0, 0.5, &d) && Near(d.y, std::sin(Deg(45.0)), 1e-12) && Near(d.z, std::cos(Deg(45.0)), 1e-12), "half way up looks 45 degrees up");
  Chk(!os::FisheyeDirection(f180, 0.8, 0.8, &d), "outside the image circle there is no direction");
  Chk(!os::FisheyeDirection(f180, 1.0001, 0.0, &d), "just beyond the circle edge there is no direction");
  for (double nx : {-0.9, -0.3, 0.0, 0.45, 0.7}) {
    for (double ny : {-0.6, 0.0, 0.5}) {
      if (nx * nx + ny * ny > 1.0) continue;
      os::Dir3 q;
      os::FisheyeDirection(f220, nx, ny, &q);
      const os::FisheyePoint back = os::FisheyeProject(f220, q.x, q.y, q.z);
      Chk(Near(std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z), 1.0, 1e-12) && Near(back.x, nx, 1e-12) && Near(back.y, ny, 1e-12),
          "inverse gives a unit direction and projecting it returns the ndc point");
    }
  }
}

namespace {
// Reference eye projection written for the test: world point (X, Z) on the horizontal plane through the eyes, eye at x = e
// looking along (sin yaw, cos yaw), sensor width s mm, focal f mm; ndc x = (xc / zc) / (s / 2f) + 2 shift.
double EyeNdcX(double e, double yaw, double shift, double f, double s, double X, double Z) {
  const double rel = X - e;
  const double xc = rel * std::cos(yaw) - Z * std::sin(yaw);
  const double zc = rel * std::sin(yaw) + Z * std::cos(yaw);
  return (xc / zc) / (s / (2.0 * f)) + 2.0 * shift;
}
}  // namespace

// Rig: interocular 0.064, focal 35 mm, sensor 36 mm (tan(h/2) = 0.5142857), convergence distance 2. Off-axis shift of
// the right eye 0.032 * 35 / (2 * 36) = 0.0155556; toe-in yaw atan(0.032 / 2) = 0.0159986 (python).
D8_EXTRA_TEST(Sq13OutscapeStereoConvergenceModesPlaceZeroParallaxAtTheConvergenceDistance) {
  using M = os::ConvergenceMode;
  const double ipd = 0.064, D = 2.0, f = 35.0, s = 36.0, th = s / (2.0 * f);
  const os::StereoEye pl = os::StereoEyeFor(M::Parallel, false, ipd, D, f, s), pr = os::StereoEyeFor(M::Parallel, true, ipd, D, f, s);
  Chk(Near(pl.x, -0.032) && Near(pr.x, 0.032), "the eyes sit half the interocular distance to either side");
  Chk(pl.yawRad == 0.0 && pr.yawRad == 0.0 && pl.shiftX == 0.0 && pr.shiftX == 0.0, "parallel: no turn and no shift");
  const os::StereoEye ol = os::StereoEyeFor(M::OffAxis, false, ipd, D, f, s), orr = os::StereoEyeFor(M::OffAxis, true, ipd, D, f, s);
  Chk(Near(orr.shiftX, 0.015555555555555557, 1e-15) && Near(ol.shiftX, -0.015555555555555557, 1e-15), "off-axis: shift of 0.0155556 of the frame width, opposite for the two eyes");
  Chk(ol.yawRad == 0.0 && orr.yawRad == 0.0 && Near(orr.x, 0.032) && Near(ol.x, -0.032), "off-axis: eyes look straight ahead");
  const os::StereoEye tl = os::StereoEyeFor(M::ToeIn, false, ipd, D, f, s), tr = os::StereoEyeFor(M::ToeIn, true, ipd, D, f, s);
  Chk(Near(tl.yawRad, 0.015998634876343527, 1e-15) && Near(tr.yawRad, -0.015998634876343527, 1e-15), "toe-in: each eye turns toward the centre line by atan(0.032 / 2)");
  Chk(tl.shiftX == 0.0 && tr.shiftX == 0.0, "toe-in: no shift");

  auto parallax = [&](const os::StereoEye& l, const os::StereoEye& r, double Z) {
    return EyeNdcX(r.x, r.yawRad, r.shiftX, f, s, 0.0, Z) - EyeNdcX(l.x, l.yawRad, l.shiftX, f, s, 0.0, Z);
  };
  // Parallel: disparity -ipd / (Z th), never zero at a finite depth.
  Chk(Near(parallax(pl, pr, 2.0), -ipd / (2.0 * th), 1e-12) && Near(parallax(pl, pr, 8.0), -ipd / (8.0 * th), 1e-12), "parallel: disparity -ipd / (Z tan(h/2))");
  Chk(std::fabs(parallax(pl, pr, 2.0)) > 0.06, "parallel: the point at the convergence distance is not at zero parallax");
  // Off-axis: disparity (ipd / th)(1/D - 1/Z): zero at D, negative nearer, positive farther.
  for (double Z : {0.5, 1.0, 2.0, 4.0, 50.0})
    Chk(Near(parallax(ol, orr, Z), (ipd / th) * (1.0 / D - 1.0 / Z), 1e-12), "off-axis: disparity (ipd / tan(h/2)) (1/D - 1/Z)");
  Chk(Near(parallax(ol, orr, D), 0.0, 1e-13), "off-axis: zero parallax at the convergence distance");
  Chk(parallax(ol, orr, 1.0) < 0.0 && parallax(ol, orr, 4.0) > 0.0, "off-axis: nearer than D is crossed (negative), farther is uncrossed (positive)");
  Chk(Near(EyeNdcX(orr.x, 0, orr.shiftX, f, s, 0.0, D), 0.0, 1e-13) && Near(EyeNdcX(ol.x, 0, ol.shiftX, f, s, 0.0, D), 0.0, 1e-13), "off-axis: the point at D is at the image centre of each eye");
  // Toe-in: the point at D is at the centre of both images; nearer is crossed, farther uncrossed.
  Chk(Near(EyeNdcX(tr.x, tr.yawRad, 0, f, s, 0.0, D), 0.0, 1e-13) && Near(EyeNdcX(tl.x, tl.yawRad, 0, f, s, 0.0, D), 0.0, 1e-13), "toe-in: the point at D is at the image centre of each eye");
  Chk(Near(parallax(tl, tr, D), 0.0, 1e-13) && parallax(tl, tr, 1.0) < 0.0 && parallax(tl, tr, 6.0) > 0.0, "toe-in: zero parallax at D, crossed nearer, uncrossed farther");
  // A different convergence distance moves the plane of zero parallax (negative control).
  const os::StereoEye o4l = os::StereoEyeFor(M::OffAxis, false, ipd, 4.0, f, s), o4r = os::StereoEyeFor(M::OffAxis, true, ipd, 4.0, f, s);
  Chk(Near(parallax(o4l, o4r, 4.0), 0.0, 1e-13) && std::fabs(parallax(o4l, o4r, 2.0)) > 0.03, "convergence 4: zero parallax at 4, not at 2");
  Chk(Near(o4r.shiftX, 0.032 * 35.0 / (4.0 * 36.0), 1e-15), "off-axis shift halves when the convergence distance doubles");
  // Mirror symmetry of the rig.
  Chk(Near(tl.yawRad, -tr.yawRad) && Near(ol.shiftX, -orr.shiftX), "the two eyes are mirror images");
}

// Frame [2,5] x [1,3] of an 8 x 6 image, value 0.8, opacity 0.25: outside 0.6.
D8_EXTRA_TEST(Sq13OutscapePassepartoutDarkensOnlyOutsideTheCameraFrame) {
  auto v = [](double value, double op, int x, int y) { return os::PassepartoutValue(value, op, x, y, 2, 1, 5, 3); };
  Chk(Near(v(0.8, 0.25, 3, 2), 0.8), "inside the frame: unchanged");
  Chk(Near(v(0.8, 0.25, 2, 1), 0.8) && Near(v(0.8, 0.25, 5, 3), 0.8) && Near(v(0.8, 0.25, 2, 3), 0.8) && Near(v(0.8, 0.25, 5, 1), 0.8), "the four frame corners are inside");
  Chk(Near(v(0.8, 0.25, 1, 2), 0.6) && Near(v(0.8, 0.25, 6, 2), 0.6) && Near(v(0.8, 0.25, 3, 0), 0.6) && Near(v(0.8, 0.25, 3, 4), 0.6), "one pixel outside on each side: 0.8 * 0.75 = 0.6");
  Chk(Near(v(0.8, 0.25, 0, 0), 0.6) && Near(v(0.8, 0.25, 7, 5), 0.6), "far corners of the image are outside");
  Chk(Near(v(0.8, 0.0, 0, 0), 0.8), "opacity 0 leaves the view alone");
  Chk(Near(v(0.8, 1.0, 0, 0), 0.0) && Near(v(0.8, 1.0, 3, 2), 0.8), "opacity 1 blacks out the outside only");
  Chk(Near(v(0.8, 1.7, 0, 0), 0.0) && Near(v(0.8, -0.5, 0, 0), 0.8), "opacity is clamped to 0..1");
  Chk(Near(v(2.0, 0.5, 6, 0), 1.0), "scene-linear values above 1 scale the same way");
}

namespace {
bool HasLine(const std::vector<os::GuideLine>& g, double x0, double y0, double x1, double y1) {
  for (const os::GuideLine& l : g)
    if (Near(l.x0, x0, 1e-12) && Near(l.y0, y0, 1e-12) && Near(l.x1, x1, 1e-12) && Near(l.y1, y1, 1e-12)) return true;
  return false;
}
}  // namespace

D8_EXTRA_TEST(Sq13OutscapeCompositionGuidesSitAtCentreThirdsAndGoldenRatio) {
  using K = os::GuideKind;
  const auto c = os::CompositionGuide(K::Center);
  Chk(c.size() == 2 && HasLine(c, 0, -1, 0, 1) && HasLine(c, -1, 0, 1, 0), "centre: one vertical and one horizontal line through the middle");
  const auto d = os::CompositionGuide(K::CenterDiagonal);
  Chk(d.size() == 2 && HasLine(d, -1, -1, 1, 1) && HasLine(d, -1, 1, 1, -1), "centre diagonal: the two corner-to-corner lines");
  const double t = 1.0 / 3.0;
  const auto th = os::CompositionGuide(K::Thirds);
  Chk(th.size() == 4 && HasLine(th, -t, -1, -t, 1) && HasLine(th, t, -1, t, 1) && HasLine(th, -1, -t, 1, -t) && HasLine(th, -1, t, 1, t),
      "thirds: lines at 1/3 and 2/3 of the width and of the height (ndc +-1/3)");
  // Golden section: the larger part is 1 / phi = (sqrt 5 - 1) / 2 = 0.6180339887 of the side, i.e. ndc 2 * 0.618034 - 1.
  const double inv = (std::sqrt(5.0) - 1.0) / 2.0, g = 2.0 * inv - 1.0;  // 0.2360679775
  const auto gr = os::CompositionGuide(K::GoldenRatio);
  Chk(gr.size() == 4 && HasLine(gr, -g, -1, -g, 1) && HasLine(gr, g, -1, g, 1) && HasLine(gr, -1, -g, 1, -g) && HasLine(gr, -1, g, 1, g),
      "golden ratio: lines at 0.381966 and 0.618034 of each side (ndc +-0.236068)");
  Chk(!HasLine(gr, -t, -1, -t, 1) && !HasLine(th, -g, -1, -g, 1), "thirds and golden ratio are different guides");
}
