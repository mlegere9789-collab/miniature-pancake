// SQ21 outscape: the depth pass, model-unit conversion and the tone-curve choice. Header under test: dino8/kernel/outscape_sq21.h.
// Rows: D8-ENSCAPE-EXPORT-0005 (a depth image stores camera-space distance), D8-ENSCAPE-HOST-0007 (model units converted to metres for lights, sun, camera and
// assets), D8-ENSCAPE-EXPOSURE-0028 (choosing the tone curve changes only the tone curve).
// Oracles: plane-ray geometry worked in the comments, the international inch (1 in = 0.0254 m exactly, 1 ft = 12 in, 1 yd = 3 ft, 1 mile = 5280 ft), and
// the published tone curves (Reinhard 2002, the Narkowicz 2015 ACES fit, the Uchimura 2017 curve with its default constants) worked by hand.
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
constexpr double kInf = std::numeric_limits<double>::infinity();

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }
bool NearPt(const os::Pt3& a, const os::Pt3& b, double tol = 1e-12) { return Near(a.x, b.x, tol) && Near(a.y, b.y, tol) && Near(a.z, b.z, tol); }

}  // namespace

// ---- D8-ENSCAPE-EXPORT-0005 ------------------------------------------------------------------------------------------------
// Clauses (the camera-space distance of a point is how far it lies in front of the camera along the viewing direction): (1) a plane square to the view at 5 m reads
// 5 in every pixel, for a 16 x 9 image at 90 and at 60 degrees, and for a camera that is moved and turned (at (1, 2, 0.5) looking along (3, 4, 0)/5 with the plane through
// the point 5 m ahead and square to the view); the distance is not the distance along the pixel ray: that is 5 sqrt(1 + nx^2 tx^2 + ny^2 ty^2), larger in the corners.
// (2) a tilted plane y = 5 + x/2 seen from the origin along +y has, in the pixel with ndc (nx, ny) and half-angle tangent tx, the ray (nx tx, 1, ny ty) meeting it where
// t = 5 / (1 - nx tx / 2): the depth is that t (the ray has unit forward component); 8 x 4 pixels at 90 degrees checked against the formula, e.g. the pixel in column 7
// (nx = 0.875) reads 5 / (1 - 0.4375) = 8.8889 and column 0 (nx = -0.875) reads 5 / 1.4375 = 3.4783. (3) where the ray misses the plane the background shows as +infinity:
// the plane x = 3 (normal along x) is met only by rays with nx > 0, so in an 8 pixel wide image columns 4 to 7 read 3 / (nx tx) (e.g. 3 / 0.125 = 24 in column 4) and columns 0 to 3 are
// +infinity; a plane behind the camera is +infinity everywhere; a plane through the camera's own position is +infinity (t = 0 is not in front). (4) the image has width x height values
// in row-major order, the first row on top (a plane that tilts in y shows the difference between rows). (5) a size below 1, a field of view of 0, negative or 180 degrees or more gives nothing.
// The point depth: (p - position) . forward, for a point 5 m ahead and 2 m to the side it is still 5 (not 5.385).
D8_EXTRA_TEST(Sq21OutscapeDepthPassStoresTheCameraSpaceDistanceOfEachPixel) {
  const os::CameraPose cam = os::LookAtFrame({0, 0, 0}, {0, 10, 0}, 0.0);
  {
    const std::vector<double> d = os::DepthPassOfPlane(cam, kPiT / 2.0, 16, 9, {0, 5, 0}, {0, -1, 0});
    bool all = d.size() == 144;
    for (double v : d) all = all && Near(v, 5.0, 1e-12);
    Chk(all, "a plane square to the view at 5 m reads 5 in all 144 pixels (90 degrees)");
    const std::vector<double> d2 = os::DepthPassOfPlane(cam, kPiT / 3.0, 16, 9, {0, 5, 0}, {0, -1, 0});
    bool all2 = d2.size() == 144;
    for (double v : d2) all2 = all2 && Near(v, 5.0, 1e-12);
    Chk(all2, "and at 60 degrees");
    // the distance along the pixel ray is larger in the corner: pixel (15, 0) has nx = 15.5/8 - 1... = 0.9375, ny = 1 - 0.5/4.5 = 0.8889
    const double tx = std::tan(kPiT / 4.0), ty = tx * 9.0 / 16.0;
    const double nx = 2.0 * 15.5 / 16.0 - 1.0, ny = 1.0 - 2.0 * 0.5 / 9.0;
    const double along = 5.0 * std::sqrt(1.0 + nx * nx * tx * tx + ny * ny * ty * ty);
    Chk(along > 7.0 && Near(d[15], 5.0, 1e-12), "the corner pixel reads 5, not the ray length " + S(along));
  }
  {
    const os::CameraPose moved = os::LookAtFrame({1, 2, 0.5}, {4, 6, 0.5}, 0.0);  // 5 m ahead along (0.6, 0.8, 0)
    const std::vector<double> d = os::DepthPassOfPlane(moved, kPiT / 2.5, 12, 7, {1 + 3.0, 2 + 4.0, 0.5}, {-0.6, -0.8, 0});
    bool all = d.size() == 84;
    for (double v : d) all = all && Near(v, 5.0, 1e-12);
    Chk(all, "a moved and turned camera also reads 5 for the plane 5 m ahead");
  }
  {
    const double tx = 1.0, ty = 0.5;  // 90 degrees across, 8 x 4 pixels
    const std::vector<double> d = os::DepthPassOfPlane(cam, kPiT / 2.0, 8, 4, {0, 5, 0}, {-0.5, 1, 0});
    bool ok = d.size() == 32;
    for (int y = 0; y < 4 && ok; ++y)
      for (int x = 0; x < 8; ++x) {
        const double nx = 2.0 * (x + 0.5) / 8.0 - 1.0;
        ok = ok && Near(d[static_cast<size_t>(y) * 8 + x], 5.0 / (1.0 - 0.5 * nx * tx), 1e-12);
      }
    (void)ty;
    Chk(ok, "the tilted plane y = 5 + x / 2 reads 5 / (1 - nx / 2) in every pixel");
    Chk(Near(d[7], 8.88888888888889, 1e-9) && Near(d[0], 3.4782608695652173, 1e-9), "column 7 reads 8.8889 and column 0 reads 3.4783");
  }
  {
    const std::vector<double> d = os::DepthPassOfPlane(cam, kPiT / 2.0, 8, 4, {3, 0, 0}, {1, 0, 0});
    bool ok = d.size() == 32;
    for (int y = 0; y < 4 && ok; ++y)
      for (int x = 0; x < 8; ++x) {
        const double nx = 2.0 * (x + 0.5) / 8.0 - 1.0;
        const double v = d[static_cast<size_t>(y) * 8 + x];
        ok = ok && (nx > 0.0 ? Near(v, 3.0 / nx, 1e-9) : v == kInf);
      }
    Chk(ok, "the plane x = 3 is met only to the right of the middle, at 3 / nx, and elsewhere the background shows as infinity");
    Chk(Near(d[4], 24.0, 1e-9) && d[3] == kInf, "column 4 reads 24 and column 3 is infinity");
    // an odd width has a middle column that looks straight along the plane (nx = 0): infinity there, and the columns after it are still computed
    const std::vector<double> odd = os::DepthPassOfPlane(cam, kPiT / 2.0, 9, 3, {3, 0, 0}, {1, 0, 0});
    bool oddOk = odd.size() == 27;
    for (int y = 0; y < 3 && oddOk; ++y)
      for (int x = 0; x < 9; ++x) {
        const double nx = 2.0 * (x + 0.5) / 9.0 - 1.0, v = odd[static_cast<size_t>(y) * 9 + x];
        oddOk = oddOk && (x <= 4 ? v == kInf : Near(v, 3.0 / nx, 1e-9));
      }
    Chk(oddOk && Near(odd[5], 3.0 / (2.0 * 5.5 / 9.0 - 1.0), 1e-9) && Near(odd[26], 3.0 / (2.0 * 8.5 / 9.0 - 1.0), 1e-9), "the middle column of 9 looks along the plane and the columns to its right still read 3 / nx");
    // a plane close to the camera: 0.5 m and 0.01 m read as such (the distance is not limited to more than 1)
    const std::vector<double> close = os::DepthPassOfPlane(cam, kPiT / 2.0, 6, 4, {0, 0.5, 0}, {0, -1, 0}), closer = os::DepthPassOfPlane(cam, kPiT / 2.0, 6, 4, {0, 0.01, 0}, {0, -1, 0});
    bool closeOk = close.size() == 24 && closer.size() == 24;
    for (size_t i = 0; i < 24 && closeOk; ++i) closeOk = Near(close[i], 0.5, 1e-12) && Near(closer[i], 0.01, 1e-12);
    Chk(closeOk, "a plane 0.5 m and one 0.01 m in front of the camera read 0.5 and 0.01");
    const std::vector<double> behind = os::DepthPassOfPlane(cam, kPiT / 2.0, 8, 4, {0, -5, 0}, {0, 1, 0});
    bool allInf = behind.size() == 32;
    for (double v : behind) allInf = allInf && v == kInf;
    Chk(allInf, "a plane behind the camera is background everywhere");
    const std::vector<double> through = os::DepthPassOfPlane(cam, kPiT / 2.0, 8, 4, {0, 0, 0}, {0, 1, 0});
    bool allInf2 = through.size() == 32;
    for (double v : through) allInf2 = allInf2 && v == kInf;
    Chk(allInf2, "a plane through the camera is not in front of it");
  }
  {
    // rows run top to bottom: the plane y = 5 + z / 2 (normal (0, 1, -0.5)) is met by the ray (0, 1, ny ty) at t = 5 / (1 - ny ty / 2), larger for the top row (ny > 0)
    const double tx = 1.0, ty = tx * 4.0 / 8.0;
    const std::vector<double> d = os::DepthPassOfPlane(cam, kPiT / 2.0, 8, 4, {0, 5, 0}, {0, 1, -0.5});
    const double nyTop = 1.0 - 2.0 * 0.5 / 4.0, nyBottom = 1.0 - 2.0 * 3.5 / 4.0;
    Chk(d.size() == 32 && Near(d[0], 5.0 / (1.0 - 0.5 * nyTop * ty), 1e-12) && Near(d[3 * 8], 5.0 / (1.0 - 0.5 * nyBottom * ty), 1e-12) && d[0] > d[3 * 8], "the first row is the top of the image, and depth follows the rows");
  }
  Chk(os::DepthPassOfPlane(cam, kPiT / 2.0, 0, 4, {0, 5, 0}, {0, 1, 0}).empty() && os::DepthPassOfPlane(cam, kPiT / 2.0, 4, 0, {0, 5, 0}, {0, 1, 0}).empty(), "a size below 1 gives no image");
  Chk(os::DepthPassOfPlane(cam, 0.0, 4, 4, {0, 5, 0}, {0, 1, 0}).empty() && os::DepthPassOfPlane(cam, -1.0, 4, 4, {0, 5, 0}, {0, 1, 0}).empty() && os::DepthPassOfPlane(cam, kPiT, 4, 4, {0, 5, 0}, {0, 1, 0}).empty(), "a field of view of 0, below 0 or 180 degrees gives no image");
  Chk(Near(os::CameraSpaceDepth(cam, {2, 5, 0}), 5.0) && Near(os::CameraSpaceDepth(cam, {0, -3, 7}), -3.0) && Near(os::CameraSpaceDepth(cam, {0, 0, 0}), 0.0), "a point 5 ahead and 2 aside is at depth 5; behind the camera the depth is negative");
}

// ---- D8-ENSCAPE-HOST-0007 --------------------------------------------------------------------------------------------------
// Clauses: the international units: 1 mm = 0.001 m, 1 cm = 0.01 m, 1 m = 1, 1 km = 1000 m, 1 in = 0.0254 m, 1 ft = 0.3048 m, 1 yd = 0.9144 m, 1 mile = 1609.344 m (exact), so
// 1 ft = 12 in, 1 yd = 3 ft, 1 mile = 5280 ft hold; converting to metres and back returns the value. A light in feet at (10, 20, 3) with radius 2 and 800 lm is at
// (3.048, 6.096, 0.9144) with radius 0.6096 and still 800 lm; the sun's model origin (5, 0, -2) ft is (1.524, 0, -0.6096) m and its direction (a unit vector) is untouched; the camera
// at (10, 0, 5.5) looking at (30, 40, 5.5) with focus distance 15, clip 0.5 to 3000 and 54 degrees field of view is, in metres, (3.048, 0, 1.6764), (9.144, 12.192, 1.6764), 4.572, 0.1524, 914.4 and
// still 54 degrees; an asset 6 ft tall at (3, 4, 0) ft is 1.8288 m tall at (0.9144, 1.2192, 0) m. In metres nothing changes; in millimetres 2500 mm is 2.5 m.
D8_EXTRA_TEST(Sq21OutscapeModelUnitsConvertToMetresForLightsSunCameraAndAssets) {
  struct Case { os::ModelUnit u; double m; const char* name; };
  const Case table[] = {{os::ModelUnit::Millimetre, 0.001, "mm"}, {os::ModelUnit::Centimetre, 0.01, "cm"}, {os::ModelUnit::Metre, 1.0, "m"}, {os::ModelUnit::Kilometre, 1000.0, "km"},
                        {os::ModelUnit::Inch, 0.0254, "in"}, {os::ModelUnit::Foot, 0.3048, "ft"}, {os::ModelUnit::Yard, 0.9144, "yd"}, {os::ModelUnit::Mile, 1609.344, "mile"}};
  for (const Case& c : table) {
    Chk(os::MetresPerUnit(c.u) == c.m, std::string("one ") + c.name + " is " + S(c.m) + " m");
    Chk(Near(os::LengthToMetres(7.5, c.u), 7.5 * c.m, 1e-12) && Near(os::LengthFromMetres(os::LengthToMetres(7.5, c.u), c.u), 7.5, 1e-12), std::string("7.5 ") + c.name + " converts to metres and back");
  }
  Chk(Near(os::MetresPerUnit(os::ModelUnit::Foot), 12.0 * os::MetresPerUnit(os::ModelUnit::Inch), 1e-15) && Near(os::MetresPerUnit(os::ModelUnit::Yard), 3.0 * os::MetresPerUnit(os::ModelUnit::Foot), 1e-15) &&
            Near(os::MetresPerUnit(os::ModelUnit::Mile), 5280.0 * os::MetresPerUnit(os::ModelUnit::Foot), 1e-12), "1 ft = 12 in, 1 yd = 3 ft, 1 mile = 5280 ft");
  Chk(Near(os::LengthToMetres(2500.0, os::ModelUnit::Millimetre), 2.5) && os::LengthToMetres(3.25, os::ModelUnit::Metre) == 3.25, "2500 mm is 2.5 m and metres stay as they are");
  Chk(NearPt(os::PointToMetres({10, 20, 3}, os::ModelUnit::Foot), {3.048, 6.096, 0.9144}), "a point converts component by component");
  {
    os::LightPlacement l;
    l.position = {10, 20, 3};
    l.radius = 2.0;
    l.lumens = 800.0;
    const os::LightPlacement m = os::ToMetres(l, os::ModelUnit::Foot);
    Chk(NearPt(m.position, {3.048, 6.096, 0.9144}) && Near(m.radius, 0.6096) && m.lumens == 800.0, "a light in feet: position and radius in metres, the lumens untouched");
  }
  {
    os::SunPlacement s;
    s.modelOrigin = {5, 0, -2};
    s.direction = {0.6, 0.0, 0.8};
    const os::SunPlacement m = os::ToMetres(s, os::ModelUnit::Foot);
    Chk(NearPt(m.modelOrigin, {1.524, 0.0, -0.6096}) && m.direction.x == 0.6 && m.direction.y == 0.0 && m.direction.z == 0.8, "the sun: its origin converts, its direction does not");
  }
  {
    os::CameraPlacement c;
    c.position = {10, 0, 5.5};
    c.target = {30, 40, 5.5};
    c.focusDistance = 15.0;
    c.clipNear = 0.5;
    c.clipFar = 3000.0;
    c.fovDeg = 54.0;
    const os::CameraPlacement m = os::ToMetres(c, os::ModelUnit::Foot);
    Chk(NearPt(m.position, {3.048, 0.0, 1.6764}) && NearPt(m.target, {9.144, 12.192, 1.6764}) && Near(m.focusDistance, 4.572) && Near(m.clipNear, 0.1524) && Near(m.clipFar, 914.4) && m.fovDeg == 54.0,
        "a camera in feet: positions, focus distance and clip range in metres, the field of view untouched");
  }
  {
    os::AssetPlacement a;
    a.position = {3, 4, 0};
    a.height = 6.0;
    const os::AssetPlacement m = os::ToMetres(a, os::ModelUnit::Foot);
    Chk(NearPt(m.position, {0.9144, 1.2192, 0.0}) && Near(m.height, 1.8288), "an asset 6 ft tall is 1.8288 m tall");
    const os::AssetPlacement same = os::ToMetres(a, os::ModelUnit::Metre);
    Chk(NearPt(same.position, a.position, 0.0) && same.height == 6.0, "metres stay as they are");
  }
}

// ---- D8-ENSCAPE-EXPOSURE-0028 ----------------------------------------------------------------------------------------------
// Clauses: the stack runs exposure scale, white balance, saturation, then the tone curve. (1) The curves, worked by hand: Reinhard x/(1+x) gives 0.5 at 1, 0.8 at 4, 0.1/1.1 = 0.090909 at 0.1;
// the Narkowicz ACES fit x(2.51x + 0.03)/(x(2.43x + 0.59) + 0.14) gives 2.54/3.16 = 0.803797 at 1; the Uchimura curve with its defaults (white 1, contrast 1, linear start 0.22, length 0.4, toe 1.33,
// pedestal 0: S0 = 0.532, the shoulder 1 - 0.468 exp(-(x - 0.532)/0.468)) is the straight line 0.3 at 0.3, 0.532 at 0.532, 1 - 0.468/e = 0.827832 at 1 and 0.0987545 at 0.11 (toe weight 1/2:
// (0.22 (0.5)^1.33 + 0.11) / 2). (2) The three curves differ at 1 (0.5, 0.8278, 0.8038 - pairwise apart by more than 0.02) and agree at 0. (3) Exposure 2, 4000 K, tint 0.3, saturation 0.7 on the scene colour
// (0.5, 0.25, 0.1): switching among the three curves leaves the exposed, white-balanced and saturated stages equal bit for bit and only the tone-mapped stage changes; WithToneCurve changes
// the curve field and keeps the other four settings. (4) For the neutral stack (exposure 3, reference 6500 K, no tint, saturation 1) the exposed stage is 3 x the scene, balanced and saturated equal it,
// and the tone-mapped result is the curve of 3 x the scene: Reinhard (0.5, 0.25, 0.1) x 3 = (0.6, 0.428571, 0.230769). (5) A grey ramp stays grey for every curve at neutral settings. (6) The curve is applied
// last: the result is curve(saturated), not curve(exposed). (7) With saturation 0 the three channels of the saturated stage are equal (the luminance), so the tone-mapped channels are equal too.
D8_EXTRA_TEST(Sq21OutscapeTheToneCurveChoiceChangesOnlyTheToneCurve) {
  Chk(Near(os::ApplyToneChoice(os::ToneChoice::Reinhard, 1.0), 0.5) && Near(os::ApplyToneChoice(os::ToneChoice::Reinhard, 4.0), 0.8) && Near(os::ApplyToneChoice(os::ToneChoice::Reinhard, 0.1), 0.1 / 1.1), "Reinhard x / (1 + x)");
  Chk(Near(os::ApplyToneChoice(os::ToneChoice::Aces, 1.0), 2.54 / 3.16, 1e-12) && Near(os::ApplyToneChoice(os::ToneChoice::Aces, 0.0), 0.0), "the ACES fit gives 2.54 / 3.16 at 1");
  const double filmic1 = 1.0 - 0.468 * std::exp(-1.0);
  Chk(Near(os::ApplyToneChoice(os::ToneChoice::Filmic, 0.3), 0.3, 1e-12) && Near(os::ApplyToneChoice(os::ToneChoice::Filmic, 0.4), 0.4, 1e-12) && Near(os::ApplyToneChoice(os::ToneChoice::Filmic, 0.532), 0.532, 1e-12),
      "the filmic curve is the straight line between 0.22 and 0.532");
  Chk(Near(os::ApplyToneChoice(os::ToneChoice::Filmic, 1.0), filmic1, 1e-12) && Near(filmic1, 0.827832, 1e-6), "the filmic shoulder gives 1 - 0.468 / e = 0.827832 at 1");
  const double toe = (0.22 * std::pow(0.5, 1.33) + 0.11) / 2.0;
  Chk(Near(os::ApplyToneChoice(os::ToneChoice::Filmic, 0.11), toe, 1e-12) && Near(toe, 0.0987545, 1e-6), "the filmic toe at 0.11 blends the toe and the line half and half: 0.0987545");
  const double r1 = os::ApplyToneChoice(os::ToneChoice::Reinhard, 1.0), f1 = os::ApplyToneChoice(os::ToneChoice::Filmic, 1.0), a1 = os::ApplyToneChoice(os::ToneChoice::Aces, 1.0);
  Chk(std::fabs(r1 - f1) > 0.02 && std::fabs(r1 - a1) > 0.02 && std::fabs(f1 - a1) > 0.02, "the three curves are different at 1");
  for (os::ToneChoice c : {os::ToneChoice::Reinhard, os::ToneChoice::Filmic, os::ToneChoice::Aces}) Chk(Near(os::ApplyToneChoice(c, 0.0), 0.0, 1e-12), "every curve maps 0 to 0");

  os::GradeSettings base;
  base.exposureScale = 2.0;
  base.kelvin = 4000.0;
  base.tint = 0.3;
  base.saturation = 0.7;
  const os::Rgb3 scene{0.5, 0.25, 0.1};
  const os::GradeStages ref = os::RunGrade(os::WithToneCurve(base, os::ToneChoice::Reinhard), scene);
  const os::ToneChoice all[3] = {os::ToneChoice::Reinhard, os::ToneChoice::Filmic, os::ToneChoice::Aces};
  for (int i = 0; i < 3; ++i) {
    const os::GradeSettings s = os::WithToneCurve(base, all[i]);
    Chk(s.curve == all[i] && s.exposureScale == 2.0 && s.kelvin == 4000.0 && s.tint == 0.3 && s.saturation == 0.7, "choosing a curve keeps exposure, white balance and saturation settings");
    const os::GradeStages g = os::RunGrade(s, scene);
    Chk(g.exposed.r == ref.exposed.r && g.exposed.g == ref.exposed.g && g.exposed.b == ref.exposed.b, "the exposed stage is the same for every curve");
    Chk(g.balanced.r == ref.balanced.r && g.balanced.g == ref.balanced.g && g.balanced.b == ref.balanced.b, "the white-balanced stage is the same for every curve");
    Chk(g.saturated.r == ref.saturated.r && g.saturated.g == ref.saturated.g && g.saturated.b == ref.saturated.b, "the saturated stage is the same for every curve");
    Chk(Near(g.toneMapped.r, os::ApplyToneChoice(all[i], g.saturated.r), 0.0) && Near(g.toneMapped.g, os::ApplyToneChoice(all[i], g.saturated.g), 0.0) && Near(g.toneMapped.b, os::ApplyToneChoice(all[i], g.saturated.b), 0.0),
        "the tone-mapped stage is the chosen curve of the saturated stage");
  }
  const os::GradeStages gr = os::RunGrade(os::WithToneCurve(base, os::ToneChoice::Reinhard), scene);
  const os::GradeStages gf = os::RunGrade(os::WithToneCurve(base, os::ToneChoice::Filmic), scene);
  const os::GradeStages ga = os::RunGrade(os::WithToneCurve(base, os::ToneChoice::Aces), scene);
  Chk(Near(gr.exposed.r, 1.0) && Near(gr.exposed.g, 0.5) && Near(gr.exposed.b, 0.2), "exposure 2 doubles the scene colour");
  Chk(gr.toneMapped.r != gf.toneMapped.r && gf.toneMapped.r != ga.toneMapped.r && gr.toneMapped.r != ga.toneMapped.r, "the choice does change the tone-mapped result");
  // saturation stage by hand: Y = 0.2126 R + 0.7152 G + 0.0722 B of the balanced colour, c' = Y + 0.7 (c - Y)
  const double y = 0.2126 * gr.balanced.r + 0.7152 * gr.balanced.g + 0.0722 * gr.balanced.b;
  Chk(Near(gr.saturated.r, y + 0.7 * (gr.balanced.r - y), 1e-12) && Near(gr.saturated.g, y + 0.7 * (gr.balanced.g - y), 1e-12) && Near(gr.saturated.b, y + 0.7 * (gr.balanced.b - y), 1e-12), "saturation 0.7 pulls each channel 30 percent toward the luminance");
  Chk(gr.balanced.r != gr.exposed.r || gr.balanced.b != gr.exposed.b, "4000 K changes the colour balance");

  os::GradeSettings neutral;
  neutral.exposureScale = 3.0;
  const os::GradeStages n = os::RunGrade(neutral, scene);
  Chk(Near(n.exposed.r, 1.5) && Near(n.exposed.g, 0.75) && Near(n.exposed.b, 0.3), "neutral: the exposed stage is 3 x the scene");
  Chk(Near(n.balanced.r, 1.5, 1e-9) && Near(n.balanced.g, 0.75, 1e-9) && Near(n.balanced.b, 0.3, 1e-9) && Near(n.saturated.r, n.balanced.r, 1e-12), "neutral: white balance and saturation leave the colour alone");
  Chk(Near(n.toneMapped.r, 0.6, 1e-9) && Near(n.toneMapped.g, 0.75 / 1.75, 1e-9) && Near(n.toneMapped.b, 0.3 / 1.3, 1e-9), "neutral Reinhard: (0.6, 0.428571, 0.230769)");
  const os::GradeStages na = os::RunGrade(os::WithToneCurve(neutral, os::ToneChoice::Aces), scene);
  Chk(Near(na.toneMapped.r, os::ApplyToneChoice(os::ToneChoice::Aces, 1.5), 0.0), "the same exposure with the ACES fit gives the curve of 1.5");
  // a grey ramp stays grey
  for (os::ToneChoice c : all)
    for (double g : {0.02, 0.1, 0.18, 0.5, 1.0, 3.0}) {
      const os::GradeStages r = os::RunGrade(os::WithToneCurve(os::GradeSettings{}, c), {g, g, g});
      Chk(Near(r.toneMapped.r, r.toneMapped.g, 1e-6) && Near(r.toneMapped.g, r.toneMapped.b, 1e-6), "a grey stays grey at neutral settings (" + S(g) + ")");
    }
  // the curve comes last
  Chk(!Near(gr.toneMapped.r, os::ApplyToneChoice(os::ToneChoice::Reinhard, gr.exposed.r), 1e-6), "the curve acts on the saturated stage, not on the exposed one");
  os::GradeSettings zero = os::WithToneCurve(base, os::ToneChoice::Aces);
  zero.saturation = 0.0;
  const os::GradeStages z = os::RunGrade(zero, scene);
  Chk(Near(z.saturated.r, z.saturated.g, 1e-12) && Near(z.saturated.g, z.saturated.b, 1e-12) && Near(z.toneMapped.r, z.toneMapped.b, 1e-12), "saturation 0 gives equal channels before and after the curve");
}
