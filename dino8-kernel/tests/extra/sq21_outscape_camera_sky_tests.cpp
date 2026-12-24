// SQ21 outscape: depth of field switch and focus at infinity, panorama field of view, the environment image (rotation, brightness, diffuse light) and the sun shadow of a pole.
// Header under test: dino8/kernel/outscape_sq21.h.
// Rows: D8-ENSCAPE-CAMERA-0009 (depth of field on and off), -0023 (focus at infinity gives the hyperfocal limit), -0020 (panorama ignores the field-of-view control),
// D8-ENSCAPE-SKY-0022 (an HDR environment image as sky: background and ambient light), -0023 (rotation and brightness of the environment image), -0025 (sun shadow of a pole, softness
// from the sun disc).
// Oracles: the thin-lens equation 1/f = 1/s + 1/v worked out in the test (image distances and the blur disc A |v - v_f| / v with A = f / N), the defining property of the
// depth-of-field limits (the blur at a limit equals the acceptable blur circle), cosine-weighted integrals over the sphere with closed forms for half-space images, and the
// geometry of the sun's limb rays.
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq21.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPiT = 3.14159265358979323846;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(std::fabs(a), std::fabs(b)); }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

// The blur disc of a thin lens worked from the lens equation: the sensor sits at v_f = f s_f / (s_f - f), an object at s is imaged at v = f s / (s - f), and the disc
// has the diameter A |v - v_f| / v with the aperture A = f / N. For a lens focused at infinity v_f = f.
double LensEquationBlur(double f, double N, double sFocus, double s) {
  const double vf = std::isinf(sFocus) ? f : f * sFocus / (sFocus - f);
  const double v = f * s / (s - f);
  return (f / N) * std::fabs(v - vf) / v;
}
os::DofSettings Lens(bool on, double f, double N, double focus) {
  os::DofSettings d;
  d.enabled = on;
  d.focal = f;
  d.fNumber = N;
  d.focusDistance = focus;
  return d;
}

}  // namespace

// ---- D8-ENSCAPE-CAMERA-0009 ------------------------------------------------------------------------------------------------
// Clauses (f = 50 mm): (1) with depth of field off the blur is exactly 0 at every object distance (100, 1000, 3000, 6000, 1e6 mm, infinity, an unknown distance, and a distance inside the focal length), whatever
// the aperture and the focus distance. (2) On, the object at the focus distance has no blur. (3) On with f/2 focused at 3000 mm, the object at 6000 mm has the blur disc
// worked from the lens equation: v_f = 50.847458, v = 50.420168, A = 25, c = 25 (0.427290) / 50.420168 = 0.2118644 mm; an object at 1500 mm has c = 25 |v - v_f| / v with v = 51.7241 (0.2842...);
// (4) the blur grows with the distance beyond the focus (4000, 8000, 16000, 1e9 mm) and tends to f^2 / (N (s_f - f)) = 0.4237288 mm; (5) the blur is inversely proportional to the f-number (f/4 gives
// half of f/2); (6) moving the focus moves the sharp plane: focused at 6000 the 6000 mm object is sharp and the 3000 mm one is not; (7) an object at or inside the focal length is NaN with depth of
// field on.
D8_EXTRA_TEST(Sq21OutscapeDepthOfFieldSwitchesOnWithApertureAndFocusAndOffGivesZeroBlur) {
  for (double s : {100.0, 1000.0, 3000.0, 6000.0, 1e6, kInf, kNaN, 20.0, 50.0})
    for (double N : {1.4, 2.0, 22.0})
      Chk(os::DofBlurDiameter(Lens(false, 50.0, N, 3000.0), s) == 0.0, "off: no blur at " + S(s) + " mm, f/" + S(N));
  Chk(os::DofBlurDiameter(Lens(false, 50.0, 2.0, 100.0), 6000.0) == 0.0, "off: no blur whatever the focus distance");
  Chk(Near(os::DofBlurDiameter(Lens(true, 50.0, 2.0, 3000.0), 3000.0), 0.0, 1e-15), "on: the focused object is sharp");
  const double far6000 = LensEquationBlur(50.0, 2.0, 3000.0, 6000.0), near1500 = LensEquationBlur(50.0, 2.0, 3000.0, 1500.0);
  Chk(Near(far6000, 0.2118644, 1e-7) && Near(near1500, 25.0 * std::fabs(50.0 * 1500.0 / 1450.0 - 50.0 * 3000.0 / 2950.0) / (50.0 * 1500.0 / 1450.0), 1e-12), "the oracle numbers: 0.2118644 mm at 6000 mm");
  Chk(Rel(os::DofBlurDiameter(Lens(true, 50.0, 2.0, 3000.0), 6000.0), far6000, 1e-12), "on: the object at 6000 mm has the lens-equation blur");
  Chk(Rel(os::DofBlurDiameter(Lens(true, 50.0, 2.0, 3000.0), 1500.0), near1500, 1e-12) && near1500 > 0.2, "on: the object at 1500 mm (nearer than the focus) is blurred too");
  double prev = 0.0;
  for (double s : {4000.0, 8000.0, 16000.0, 1e9}) {
    const double c = os::DofBlurDiameter(Lens(true, 50.0, 2.0, 3000.0), s);
    Chk(Rel(c, LensEquationBlur(50.0, 2.0, 3000.0, s), 1e-9) && c > prev, "the blur grows beyond the focus: " + S(c) + " at " + S(s));
    prev = c;
  }
  Chk(Rel(prev, 2500.0 / (2.0 * 2950.0), 1e-5), "and tends to f^2 / (N (s_f - f)) = 0.4237288");
  Chk(Rel(os::DofBlurDiameter(Lens(true, 50.0, 4.0, 3000.0), 6000.0), far6000 / 2.0, 1e-12), "f/4 blurs half as much as f/2");
  Chk(Near(os::DofBlurDiameter(Lens(true, 50.0, 2.0, 6000.0), 6000.0), 0.0, 1e-15) && os::DofBlurDiameter(Lens(true, 50.0, 2.0, 6000.0), 3000.0) > 0.1, "moving the focus to 6000 mm makes that plane sharp");
  {
    // (8) focused at infinity the sensor sits at f and the blur is f^2 / (N s) whatever the focus distance field says; off still gives 0 there
    os::DofSettings inf = Lens(true, 50.0, 2.0, 3000.0);
    inf.focusInfinity = true;
    Chk(Rel(os::DofBlurDiameter(inf, 6000.0), LensEquationBlur(50.0, 2.0, kInf, 6000.0), 1e-12) && Rel(os::DofBlurDiameter(inf, 6000.0), 2500.0 / (2.0 * 6000.0), 1e-12) && os::DofBlurDiameter(inf, 6000.0) > 0.2, "on, focused at infinity: the object at 6000 mm has the blur f^2 / (N s) = 0.2083333 mm");
    inf.enabled = false;
    Chk(os::DofBlurDiameter(inf, 6000.0) == 0.0, "off, focused at infinity: no blur");
  }
  Chk(std::isnan(os::DofBlurDiameter(Lens(true, 50.0, 2.0, 3000.0), 50.0)) && std::isnan(os::DofBlurDiameter(Lens(true, 50.0, 2.0, 3000.0), 20.0)), "an object at or inside the focal length has no image distance: NaN");
}

// ---- D8-ENSCAPE-CAMERA-0023 ------------------------------------------------------------------------------------------------
// Clauses (f = 50 mm, f/8, acceptable blur circle 0.03 mm): (1) focused at infinity the near limit of sharpness is f^2 / (N c) = 2500 / 0.24 = 10416.667 mm (the hyperfocal distance 10466.667 less the focal
// length) and the far limit is infinite; the focus distance field is ignored when infinity is selected (a value of 123 changes nothing). (2) The blur at the near limit equals the acceptable circle (lens
// equation with the sensor at f: c = (f/N) (v - f) / v) and halves at twice that distance. (3) Focusing at a large finite distance (1e12 mm) gives the same near limit within 1e-6 relative. (4) For the finite focus
// 5000 mm the limits are 3389.371 and 9527.439 mm (worked: s (H - f) / (H + s - 2 f) and s (H - f) / (H - s) with H = 10466.667) and the blur at each of them is the acceptable circle: objects between
// are sharper than it, objects beyond either side are blurrier; (5) focus at or beyond the hyperfocal distance has an infinite far limit. (6) With depth of field off, infinity focus still gives no blur.
D8_EXTRA_TEST(Sq21OutscapeFocusAtInfinityGivesTheHyperfocalLimit) {
  os::DofSettings inf = Lens(true, 50.0, 8.0, 123.0);
  inf.focusInfinity = true;
  const double coc = 0.03;
  const double nearInf = os::DofNearLimit(inf, coc);
  Chk(Near(nearInf, 2500.0 / 0.24, 1e-9) && Near(nearInf, 10416.6666667, 1e-6), "focused at infinity the near limit is f^2 / (N c) = 10416.667 mm");
  Chk(os::DofFarLimit(inf, coc) == kInf, "and the far limit is infinite");
  os::DofSettings other = inf;
  other.focusDistance = 4567.0;
  Chk(os::DofNearLimit(other, coc) == nearInf, "the focus distance is ignored when infinity is selected");
  Chk(Rel(os::DofBlurDiameter(inf, nearInf), coc, 1e-12) && Rel(LensEquationBlur(50.0, 8.0, kInf, nearInf), coc, 1e-12), "the blur at the near limit is the acceptable circle");
  Chk(Rel(os::DofBlurDiameter(inf, 2.0 * nearInf), coc / 2.0, 1e-12) && os::DofBlurDiameter(inf, nearInf / 2.0) > coc && os::DofBlurDiameter(inf, 1.5 * nearInf) < coc, "beyond it the blur falls below the circle, inside it exceeds it");
  Chk(Near(os::DofBlurDiameter(inf, 100000.0), 2500.0 / (8.0 * 100000.0), 1e-15), "at 100 m the blur is f^2 / (N s) = 3.125 micrometres");
  os::DofSettings huge = Lens(true, 50.0, 8.0, 1e12);
  Chk(Rel(os::DofNearLimit(huge, coc), nearInf, 1e-6), "a very large finite focus distance tends to the infinity result");
  const os::DofSettings fin = Lens(true, 50.0, 8.0, 5000.0);
  const double nearL = os::DofNearLimit(fin, coc), farL = os::DofFarLimit(fin, coc);
  Chk(Near(nearL, 3389.3709, 1e-3) && Near(farL, 9527.4390, 1e-3), "focus 5000 mm: limits 3389.371 and 9527.439 mm (got " + S(nearL) + " and " + S(farL) + ")");
  Chk(Rel(LensEquationBlur(50.0, 8.0, 5000.0, nearL), coc, 1e-9) && Rel(LensEquationBlur(50.0, 8.0, 5000.0, farL), coc, 1e-9), "the blur at both limits is the acceptable circle");
  Chk(LensEquationBlur(50.0, 8.0, 5000.0, 4000.0) < coc && LensEquationBlur(50.0, 8.0, 5000.0, 3000.0) > coc && LensEquationBlur(50.0, 8.0, 5000.0, 12000.0) > coc, "between the limits it is sharper, outside blurrier");
  Chk(os::DofFarLimit(Lens(true, 50.0, 8.0, 10466.67), coc) == kInf && os::DofFarLimit(Lens(true, 50.0, 8.0, 20000.0), coc) == kInf, "focus at or beyond the hyperfocal distance has an infinite far limit");
  os::DofSettings off = inf;
  off.enabled = false;
  Chk(os::DofBlurDiameter(off, 3000.0) == 0.0, "off still gives no blur with the focus at infinity");
  Chk(std::isnan(os::DofBlurDiameter(inf, 50.0)) && std::isnan(os::DofBlurDiameter(inf, 10.0)) && !std::isnan(os::DofBlurDiameter(inf, 50.5)), "at infinity focus an object at or inside the focal length still has no image distance: NaN");
}

// ---- D8-ENSCAPE-CAMERA-0020 ------------------------------------------------------------------------------------------------
// Clauses: (1) a panorama is always 360 x 180 degrees: control values 10, 90, 179, 0, -5, 400 and unknown, and aspect ratios 1, 16/9, 0 and unknown, all give exactly (360, 180), so changing the control
// changes nothing. (2) A perspective camera uses the control as its horizontal angle and the aspect for the vertical angle: 90 degrees at 16:9 gives 2 atan(9/16) = 58.7155 degrees, at 1:1 gives 90, 60 degrees at 1:1
// gives 60, and 90 degrees at 2:1 gives 2 atan(1/2) = 53.1301; (3) the control must lie strictly between 0 and 180 degrees and the aspect must be a positive number: otherwise NaN x NaN.
D8_EXTRA_TEST(Sq21OutscapePanoramaFieldOfViewIsTheFullSphereAndIgnoresTheControl) {
  for (double control : {10.0, 90.0, 179.0, 0.0, -5.0, 400.0, kNaN, kInf})
    for (double aspect : {1.0, 16.0 / 9.0, 0.0, kNaN, -3.0}) {
      const os::FieldOfView f = os::EffectiveFieldOfView(os::ProjectionMode::Panorama, control, aspect);
      Chk(f.horizontalDeg == 360.0 && f.verticalDeg == 180.0, "a panorama is 360 x 180 with the control " + S(control) + " and aspect " + S(aspect));
    }
  const os::FieldOfView a = os::EffectiveFieldOfView(os::ProjectionMode::Perspective, 90.0, 16.0 / 9.0);
  Chk(a.horizontalDeg == 90.0 && Near(a.verticalDeg, 58.7155, 1e-4) && Near(a.verticalDeg, 2.0 * std::atan(9.0 / 16.0) * 180.0 / kPiT, 1e-12), "perspective 90 degrees at 16:9 is 58.7155 degrees high");
  Chk(Near(os::EffectiveFieldOfView(os::ProjectionMode::Perspective, 90.0, 1.0).verticalDeg, 90.0, 1e-12) && Near(os::EffectiveFieldOfView(os::ProjectionMode::Perspective, 60.0, 1.0).verticalDeg, 60.0, 1e-12), "square: the same vertical angle");
  Chk(Near(os::EffectiveFieldOfView(os::ProjectionMode::Perspective, 90.0, 2.0).verticalDeg, 53.13010235, 1e-6), "2:1 at 90 degrees is 53.1301 degrees high");
  Chk(os::EffectiveFieldOfView(os::ProjectionMode::Perspective, 60.0, 1.0).horizontalDeg == 60.0, "the perspective control is the horizontal angle");
  for (double bad : {0.0, -5.0, 180.0, 200.0, kNaN}) {
    const os::FieldOfView f = os::EffectiveFieldOfView(os::ProjectionMode::Perspective, bad, 1.0);
    Chk(std::isnan(f.horizontalDeg) && std::isnan(f.verticalDeg), "a perspective control of " + S(bad) + " is refused");
  }
  for (double badAspect : {0.0, -1.0, kNaN, kInf}) Chk(std::isnan(os::EffectiveFieldOfView(os::ProjectionMode::Perspective, 90.0, badAspect).verticalDeg), "an aspect of " + S(badAspect) + " is refused");
}

// ---- D8-ENSCAPE-SKY-0023 --------------------------------------------------------------------------------------------------
// Clauses (a 64 x 32 image, grey 0.2 everywhere and one marker pixel (10, 12) of (5, 0, 0)): (1) with no rotation the direction of the marker pixel's centre shows the marker and the pixel two columns away does not.
// (2) Rotating by 90 degrees counter-clockwise (seen from above) moves the marker a quarter turn of the panorama, 64 / 4 = 16 columns: the world direction of pixel (26, 12) shows the marker, and so does the
// direction of (10, 12) turned by 90 degrees about the vertical axis, while the unturned direction (10, 12) now shows grey; -90 degrees puts it at column 58 (10 - 16 + 64), 180 degrees at 42, 360 degrees back at
// 10; the row never changes. (3) The brightness scales the radiance linearly: 2 gives (10, 0, 0) and (0.4, 0.4, 0.4) for the marker and the background, 0.5 halves, 0 and negative or unknown give black. (4) An
// empty image gives black.
D8_EXTRA_TEST(Sq21OutscapeEnvironmentImageRotatesAboutTheVerticalAxisAndScalesInBrightness) {
  os::EnvironmentImage img;
  img.width = 64;
  img.height = 32;
  img.pixels.assign(64 * 32, os::Rgb3{0.2, 0.2, 0.2});
  img.pixels[12 * 64 + 10] = {5.0, 0.0, 0.0};
  auto at = [&](double yaw, double bright, int col, int row) { os::EnvironmentSettings s; s.yawDeg = yaw; s.brightness = bright; return os::EnvironmentRadiance(img, s, os::EnvironmentPixelDirection(col, row, 64, 32)); };
  auto isMarker = [](const os::Rgb3& c) { return c.r == 5.0 && c.g == 0.0 && c.b == 0.0; };
  auto isGrey = [](const os::Rgb3& c) { return c.r == 0.2 && c.g == 0.2 && c.b == 0.2; };
  Chk(isMarker(at(0, 1, 10, 12)) && isGrey(at(0, 1, 12, 12)) && isGrey(at(0, 1, 8, 12)) && isGrey(at(0, 1, 10, 11)) && isGrey(at(0, 1, 10, 13)), "no rotation: the marker is at its own pixel only");
  Chk(isMarker(at(90, 1, 26, 12)) && isGrey(at(90, 1, 10, 12)) && isGrey(at(90, 1, 25, 12)) && isGrey(at(90, 1, 27, 12)), "90 degrees: the marker moved 16 columns, a quarter turn");
  const os::Pt3 d0 = os::EnvironmentPixelDirection(10, 12, 64, 32);
  os::EnvironmentSettings s90;
  s90.yawDeg = 90.0;
  Chk(isMarker(os::EnvironmentRadiance(img, s90, {-d0.y, d0.x, d0.z})) && isGrey(os::EnvironmentRadiance(img, s90, d0)), "the marker's direction turned by 90 degrees about z shows the marker");
  Chk(isMarker(at(-90, 1, 58, 12)) && isGrey(at(-90, 1, 26, 12)), "-90 degrees: column 58");
  Chk(isMarker(at(180, 1, 42, 12)) && isMarker(at(360, 1, 10, 12)) && isMarker(at(-360, 1, 10, 12)), "180 degrees: column 42; 360 degrees: back at 10");
  for (int row : {11, 13}) Chk(isGrey(at(90, 1, 26, row)), "the row does not change under rotation");
  const os::Rgb3 m2 = at(0, 2.0, 10, 12), g2 = at(0, 2.0, 12, 12), m05 = at(0, 0.5, 10, 12);
  Chk(m2.r == 10.0 && m2.g == 0.0 && Near(g2.r, 0.4) && Near(g2.g, 0.4) && Near(m05.r, 2.5) && Near(at(0, 0.5, 12, 12).b, 0.1), "brightness 2 and 0.5 scale the radiance");
  Chk(at(0, 0.0, 10, 12).r == 0.0 && at(0, -3.0, 10, 12).r == 0.0 && at(0, kNaN, 10, 12).r == 0.0 && at(0, kInf, 10, 12).r == 0.0, "brightness 0, negative, unknown or infinite gives black");
  Chk(os::EnvironmentRadiance(os::EnvironmentImage{}, os::EnvironmentSettings{}, {1, 0, 0}).r == 0.0 && os::EnvironmentRadiance(img, os::EnvironmentSettings{}, {0, 0, 0}).r == 0.0, "an empty image or a zero direction gives black");
  {
    // the edges of the panorama: straight up reads the top row (pixel 32 of row 0), straight down the bottom row (the row index 32 is clamped to 31), longitude 180 degrees the last column (index 64 clamped to 63);
    // a one row image answers every direction with its row
    os::EnvironmentImage e = img;
    e.pixels[0 * 64 + 32] = {1.0, 2.0, 3.0};
    e.pixels[31 * 64 + 32] = {4.0, 5.0, 6.0};
    e.pixels[16 * 64 + 63] = {7.0, 8.0, 9.0};
    const os::EnvironmentSettings none;
    const os::Rgb3 up = os::EnvironmentRadiance(e, none, {0, 0, 1}), down = os::EnvironmentRadiance(e, none, {0, 0, -3}), back = os::EnvironmentRadiance(e, none, {-2, 0, 0});
    Chk(up.r == 1.0 && up.g == 2.0 && up.b == 3.0 && down.r == 4.0 && down.g == 5.0 && down.b == 6.0 && back.r == 7.0 && back.g == 8.0 && back.b == 9.0, "straight up, straight down and longitude 180 read the edge pixels");
    os::EnvironmentImage one;
    one.width = 64;
    one.height = 1;
    for (int i = 0; i < 64; ++i) one.pixels.push_back({1.0 * i, 0.0, 0.0});
    const os::Rgb3 a = os::EnvironmentRadiance(one, none, os::EnvironmentPixelDirection(10, 0, 64, 1)), b = os::EnvironmentRadiance(one, none, {0, 0, 1}), c = os::EnvironmentRadiance(one, none, {0.3, -0.4, -0.9});
    Chk(a.r == 10.0 && b.r == 32.0 && c.r == 22.0, "a one row image answers every direction with its row: longitude -53.13 degrees (the 3-4-5 triangle) is column floor((0.5 - 53.13 / 360) 64) = 22");
  }
  // the rotation and the pixel direction agree for every pixel of a row at a quarter turn
  bool all = true;
  for (int col = 0; col < 64; ++col) {
    const os::Rgb3 got = at(90, 1, (col + 16) % 64, 12);
    all = all && (col == 10 ? isMarker(got) : isGrey(got));
  }
  Chk(all, "every column moves 16 places under a 90 degree turn");
}

// ---- D8-ENSCAPE-SKY-0022 --------------------------------------------------------------------------------------------------
// Clauses (128 x 64 images, radiance read from the image, diffuse patch of albedo 1 unless stated): (1) the background is the image: a direction shows the radiance of its pixel (uniform 1 gives (1, 1, 1) in
// every direction tried). (2) A uniform image of radiance 1 lights a diffuse white patch to 1 whatever its normal (up, down, horizontal, oblique) within 0.2 percent; albedo 0.5 gives 0.5, brightness 2 gives 2.
// (3) An image lit in the upper hemisphere only (rows above the middle, radiance 1): a patch facing up gives 1, a vertical wall gives 1/2, a patch facing down gives exactly 0 (closed forms: the cosine-weighted
// integral over the lit hemisphere is pi, over its half is pi / 2). (4) An image lit only for longitudes in (0, 180) degrees, i.e. the half space y > 0: a patch facing +y gives 1, facing +x gives 1/2, facing -y
// gives 0; rotating the image by 90 degrees makes -x the lit side (-x gives 1, +y gives 1/2). (5) Colours stay separate: a red-only image lights a patch red. (6) Linear in radiance: the radiance 3 gives 3.
D8_EXTRA_TEST(Sq21OutscapeEnvironmentImageLightsDiffusePatchesFromAllAround) {
  auto make = [](auto fn) {
    os::EnvironmentImage img;
    img.width = 128;
    img.height = 64;
    img.pixels.resize(128 * 64);
    for (int y = 0; y < 64; ++y)
      for (int x = 0; x < 128; ++x) img.pixels[y * 128 + x] = fn(x, y);
    return img;
  };
  const os::EnvironmentImage uniform = make([](int, int) { return os::Rgb3{1.0, 1.0, 1.0}; });
  const os::EnvironmentSettings none;
  for (const os::Pt3& d : {os::Pt3{1, 0, 0}, os::Pt3{0, 0, 1}, os::Pt3{-0.3, 0.4, -0.5}, os::Pt3{0, -2, 0}}) {
    const os::Rgb3 c = os::EnvironmentRadiance(uniform, none, d);
    Chk(c.r == 1.0 && c.g == 1.0 && c.b == 1.0, "the background of a uniform image is 1 in direction (" + S(d.x) + ", " + S(d.y) + ", " + S(d.z) + ")");
  }
  const os::Pt3 normals[] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {0, -1, 0}, {0.6, 0.0, 0.8}, {0.36, -0.48, 0.8}};
  for (const os::Pt3& n : normals) {
    const os::Rgb3 c = os::EnvironmentDiffuseRadiance(uniform, none, n, 1.0);
    Chk(Near(c.r, 1.0, 2e-3) && Near(c.g, 1.0, 2e-3) && Near(c.b, 1.0, 2e-3), "a white patch under uniform radiance 1 reads 1 for normal (" + S(n.x) + ", " + S(n.y) + ", " + S(n.z) + ") (got " + S(c.r) + ")");
  }
  os::EnvironmentSettings bright;
  bright.brightness = 2.0;
  Chk(Near(os::EnvironmentDiffuseRadiance(uniform, bright, {0, 0, 1}, 1.0).g, 2.0, 4e-3) && Near(os::EnvironmentDiffuseRadiance(uniform, none, {0, 0, 1}, 0.5).g, 0.5, 1e-3), "brightness 2 gives 2, albedo 0.5 gives 0.5");
  const os::EnvironmentImage tripled = make([](int, int) { return os::Rgb3{3.0, 3.0, 3.0}; });
  Chk(Near(os::EnvironmentDiffuseRadiance(tripled, none, {1, 0, 0}, 1.0).b, 3.0, 6e-3), "radiance 3 gives 3");
  const os::EnvironmentImage upper = make([](int, int y) { return y < 32 ? os::Rgb3{1.0, 1.0, 1.0} : os::Rgb3{0.0, 0.0, 0.0}; });
  Chk(Near(os::EnvironmentDiffuseRadiance(upper, none, {0, 0, 1}, 1.0).r, 1.0, 2e-3) && Near(os::EnvironmentDiffuseRadiance(upper, none, {1, 0, 0}, 1.0).r, 0.5, 2e-3) && Near(os::EnvironmentDiffuseRadiance(upper, none, {0, 1, 0}, 1.0).r, 0.5, 2e-3), "upper hemisphere only: up 1, a vertical wall 1/2");
  Chk(os::EnvironmentDiffuseRadiance(upper, none, {0, 0, -1}, 1.0).r == 0.0, "upper hemisphere only: a patch facing down gets nothing");
  const os::EnvironmentImage half = make([](int x, int) { return x >= 64 ? os::Rgb3{1.0, 1.0, 1.0} : os::Rgb3{0.0, 0.0, 0.0}; });  // longitude in (0, 180): y > 0
  Chk(Near(os::EnvironmentDiffuseRadiance(half, none, {0, 1, 0}, 1.0).r, 1.0, 2e-3) && Near(os::EnvironmentDiffuseRadiance(half, none, {1, 0, 0}, 1.0).r, 0.5, 2e-3) && Near(os::EnvironmentDiffuseRadiance(half, none, {-1, 0, 0}, 1.0).r, 0.5, 2e-3) && Near(os::EnvironmentDiffuseRadiance(half, none, {0, -1, 0}, 1.0).r, 0.0, 1e-9), "the +y half of the sky: facing +y 1, sideways 1/2, away 0");
  os::EnvironmentSettings turned;
  turned.yawDeg = 90.0;
  Chk(Near(os::EnvironmentDiffuseRadiance(half, turned, {-1, 0, 0}, 1.0).r, 1.0, 2e-3) && Near(os::EnvironmentDiffuseRadiance(half, turned, {0, 1, 0}, 1.0).r, 0.5, 2e-3) && Near(os::EnvironmentDiffuseRadiance(half, turned, {1, 0, 0}, 1.0).r, 0.0, 1e-9), "turned by 90 degrees the lit half is x < 0");
  const os::EnvironmentImage red = make([](int, int) { return os::Rgb3{1.0, 0.0, 0.0}; });
  const os::Rgb3 rc = os::EnvironmentDiffuseRadiance(red, none, {0, 0, 1}, 1.0);
  Chk(Near(rc.r, 1.0, 2e-3) && rc.g == 0.0 && rc.b == 0.0, "a red sky lights red");
  Chk(os::EnvironmentDiffuseRadiance(os::EnvironmentImage{}, none, {0, 0, 1}, 1.0).r == 0.0, "an empty image gives no light");
}

// ---- D8-ENSCAPE-SKY-0025 --------------------------------------------------------------------------------------------------
// Clauses: (1) a pole of height h at elevation E casts a shadow of length h / tan E: 2 m at 30 degrees is 3.4641 m, at 45 degrees 2 m, at 10 degrees 11.3426 m; at 90 degrees the shadow is a point at the foot. (2) The
// shadow points away from the sun: with the sun due east (azimuth 90) the tip is to the west (-x), sun south (180) puts it north (+y), sun north (0) south (-y), sun west (270) east (+x); the tip lies on the ground
// plane of the base (z equal). (3) A base away from the origin shifts the tip by the same offset. (4) The edge softness comes from the sun disc: the tips of the two limb rays are h (cot(E - d/2) - cot(E + d/2)) apart
// with d = 0.533 degrees: 0.0744262 m at 30 degrees for h = 2 (about h d / sin^2 E = 0.074421), 0.6174468 m at 10 degrees, 0.0186053 m at 90 degrees; the penumbra grows in proportion to the pole height and
// vanishes for a sun of no size. (5) A sun on or below the horizon (or its upper limb at it) casts no usable shadow: not valid, as does a negative height.
D8_EXTRA_TEST(Sq21OutscapeSunShadowOfAPoleHasLengthHeightOverTanElevationAndASoftEdge) {
  const double d = 0.533;
  const double dr = d * kPiT / 180.0;
  auto cot = [](double deg) { return 1.0 / std::tan(deg * kPiT / 180.0); };
  struct Case { double h, az, el, len; };
  const Case cases[] = {{2.0, 90.0, 30.0, 3.4641016151377544}, {2.0, 90.0, 45.0, 2.0}, {2.0, 90.0, 10.0, 11.342563639235419}, {1.0, 180.0, 30.0, 1.7320508075688772}, {5.0, 0.0, 60.0, 2.886751345948129}};
  for (const Case& c : cases) {
    const os::PoleShadow p = os::SunShadowOfPole({0, 0, 0}, c.h, c.az, c.el, d);
    Chk(p.valid && Near(p.length, c.len, 1e-9) && Near(p.length, c.h / std::tan(c.el * kPiT / 180.0), 1e-9), "pole " + S(c.h) + " m, azimuth " + S(c.az) + ", elevation " + S(c.el) + ": length " + S(c.len) + " (got " + S(p.length) + ")");
    Chk(Near(p.tip.z, 0.0, 1e-12), "the tip lies on the ground");
  }
  const os::PoleShadow east = os::SunShadowOfPole({0, 0, 0}, 2.0, 90.0, 30.0, d), south = os::SunShadowOfPole({0, 0, 0}, 2.0, 180.0, 30.0, d);
  const os::PoleShadow north = os::SunShadowOfPole({0, 0, 0}, 2.0, 0.0, 30.0, d), west = os::SunShadowOfPole({0, 0, 0}, 2.0, 270.0, 30.0, d);
  Chk(Near(east.tip.x, -3.4641016, 1e-6) && Near(east.tip.y, 0.0, 1e-9), "sun in the east: the shadow falls to the west");
  Chk(Near(south.tip.y, 3.4641016, 1e-6) && Near(south.tip.x, 0.0, 1e-9), "sun in the south: the shadow falls to the north");
  Chk(Near(north.tip.y, -3.4641016, 1e-6) && Near(north.tip.x, 0.0, 1e-9), "sun in the north: the shadow falls to the south");
  Chk(Near(west.tip.x, 3.4641016, 1e-6) && Near(west.tip.y, 0.0, 1e-9), "sun in the west: the shadow falls to the east");
  const os::PoleShadow off = os::SunShadowOfPole({5, 7, 3}, 2.0, 90.0, 30.0, d);
  Chk(Near(off.tip.x, 5.0 - 3.4641016, 1e-6) && Near(off.tip.y, 7.0, 1e-9) && Near(off.tip.z, 3.0, 1e-12) && Near(off.length, 3.4641016, 1e-6), "a base at (5, 7, 3) shifts the shadow with it and keeps the ground at z = 3");
  const os::PoleShadow zenith = os::SunShadowOfPole({0, 0, 0}, 2.0, 90.0, 90.0, d);
  Chk(zenith.valid && Near(zenith.length, 0.0, 1e-9), "the sun at the zenith: the shadow is a point");
  struct Pen { double h, el, w; };
  const Pen pens[] = {{2.0, 30.0, 0.07442620661495436}, {2.0, 10.0, 0.6174468150729968}, {2.0, 90.0, 0.0186053439996016}, {4.0, 30.0, 0.14885241322990872}};
  for (const Pen& q : pens) {
    const os::PoleShadow p = os::SunShadowOfPole({0, 0, 0}, q.h, 123.0, q.el, d);
    Chk(Near(p.penumbra, q.h * (cot(q.el - d / 2.0) - cot(q.el + d / 2.0)), 1e-9) && Near(p.penumbra, q.w, 1e-9), "pole " + S(q.h) + " m at " + S(q.el) + " degrees: penumbra " + S(q.w) + " (got " + S(p.penumbra) + ")");
  }
  const os::PoleShadow p30 = os::SunShadowOfPole({0, 0, 0}, 2.0, 40.0, 30.0, d);
  Chk(Rel(p30.penumbra, 2.0 * dr / (0.5 * 0.5), 1e-3), "about h d / sin^2 E for a small sun disc");
  Chk(Rel(os::SunShadowOfPole({0, 0, 0}, 4.0, 40.0, 30.0, d).penumbra, 2.0 * p30.penumbra, 1e-12), "the penumbra grows in proportion to the height");
  Chk(os::SunShadowOfPole({0, 0, 0}, 2.0, 40.0, 30.0, 0.0).penumbra == 0.0 && os::SunShadowOfPole({0, 0, 0}, 2.0, 40.0, 30.0, 0.0).valid, "a sun of no size has a hard edge");
  Chk(os::SunShadowOfPole({0, 0, 0}, 2.0, 40.0, 30.0, 2.0).penumbra > p30.penumbra * 3.5, "a bigger sun disc (2 degrees) has a wider penumbra");
  Chk(!os::SunShadowOfPole({0, 0, 0}, 2.0, 40.0, 0.0, d).valid && !os::SunShadowOfPole({0, 0, 0}, 2.0, 40.0, -5.0, d).valid && !os::SunShadowOfPole({0, 0, 0}, 2.0, 40.0, 0.2, d).valid, "a sun at or below the horizon (or with its upper limb there) casts no usable shadow");
  Chk(!os::SunShadowOfPole({0, 0, 0}, -1.0, 40.0, 30.0, d).valid && os::SunShadowOfPole({0, 0, 0}, 0.0, 40.0, 30.0, d).valid && Near(os::SunShadowOfPole({0, 0, 0}, 0.0, 40.0, 30.0, d).penumbra, 0.0, 1e-12), "a negative height is refused, a pole of no height has no shadow");
  Chk(!os::SunShadowOfPole({0, 0, 0}, 2.0, 40.0, 95.0, d).valid, "an elevation beyond the zenith is refused");
}
