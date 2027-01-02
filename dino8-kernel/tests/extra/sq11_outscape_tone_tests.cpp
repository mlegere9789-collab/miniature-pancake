// SQ11 outscape: tone curve and normal image tests for the Register rows D8-ENSCAPE-EXPOSURE-0029 (filmic tone curve with a toe) and
// D8-ENSCAPE-EXPORT-0008 (normal image in camera or world space). Functions under test in dino8/kernel/outscape_tone.h: FilmicToneMap,
// NormalToCameraSpace, NormalComponentCode, NormalImagePixel. Oracles: the closed form of the three-piece curve with numbers worked by hand
// (python-free arithmetic on the formulas of Uchimura 2017), exact derivatives of the straight and exponential pieces, and simple scenes whose
// camera-space normals follow from the geometry (a wall facing the camera, a floor seen from a camera pitched down by 45 degrees, rotation
// invariance) with the 8-bit code (n + 1) / 2 * 255 rounded.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/outscape_tone.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

}  // namespace

// EXPOSURE-0029. With the defaults (white 1, contrast 1, linear start 0.22, linear length 0.4, toe 1.33, pedestal 0) the straight section runs
// from 0.22 to S0 = 0.22 + 0.78 * 0.4 = 0.532 and the shoulder is 1 - 0.468 exp(-(x - 0.532) / 0.468). Clauses: the output at zero is the
// pedestal (0, or 0.05 when lifted); the toe setting shapes the dark end: for dark inputs a toe above 1 crushes (0.05 gives 0.033206, below the 0.05
// of a straight line, 0.02 gives 0.00932), a toe below 1 lifts (0.05 gives 0.064978, 0.02 gives 0.032021), a toe of exactly 1 leaves the dark end
// straight (output equals input); mid-tones keep their contrast: from 0.22 to 0.532 the curve is exactly the line with slope 1 (the contrast
// setting, 1.2 gives slope 1.2 over its own section) whatever the toe or pedestal; the toe and pedestal do not move anything at or above the start
// of the straight section; highlights roll off toward the white point: 0.8 gives 0.736034, 1.0 gives 1 - 0.468 / e = 0.827832, 2.0 gives 0.979678,
// the output never reaches white and approaches it (50 gives 1 within 1e-9), the slope falls from 1 at S0 to 1 / e at 1.0 and keeps falling; the
// white point setting scales the limit (white 2 gives output below 2 and about 2 for 100); the curve rises with the input everywhere; negative inputs act as 0; parameters
// outside their ranges give NaN.
D8_EXTRA_TEST(Sq11OutscapeFilmicCurveHasAToeAStraightMiddleAndARolledOffShoulder) {
  os::FilmicCurve def;
  Chk(def.white == 1.0 && def.contrast == 1.0 && def.linearStart == 0.22 && def.linearLength == 0.4 && def.toe == 1.33 && def.pedestal == 0.0, "filmic: documented defaults");
  Chk(os::FilmicToneMap(0.0, def) == 0.0, "filmic: zero in, zero out");
  os::FilmicCurve lifted = def;
  lifted.pedestal = 0.05;
  Chk(Near(os::FilmicToneMap(0.0, lifted), 0.05, 1e-12), "filmic: the pedestal lifts black to 0.05");
  Chk(Near(os::FilmicToneMap(-3.0, def), 0.0, 1e-12) && Near(os::FilmicToneMap(-3.0, lifted), 0.05, 1e-12), "filmic: negative inputs act as zero");
  // the toe setting: hand-worked dark-end values
  os::FilmicCurve soft = def, hard = def, straight = def;
  soft.toe = 0.8;
  hard.toe = 2.0;
  straight.toe = 1.0;
  Chk(Near(os::FilmicToneMap(0.05, def), 0.033206, 1e-6) && os::FilmicToneMap(0.05, def) < 0.05, "filmic: toe 1.33 crushes 0.05 to 0.033206, below the straight line");
  Chk(Near(os::FilmicToneMap(0.02, def), 0.00932, 1e-6) && os::FilmicToneMap(0.02, def) < 0.02, "filmic: toe 1.33 crushes 0.02 to 0.00932");
  Chk(Near(os::FilmicToneMap(0.05, soft), 0.064978, 1e-6) && os::FilmicToneMap(0.05, soft) > 0.05, "filmic: toe 0.8 lifts 0.05 to 0.064978, above the straight line");
  Chk(Near(os::FilmicToneMap(0.02, soft), 0.032021, 1e-6) && os::FilmicToneMap(0.02, soft) > 0.02, "filmic: toe 0.8 lifts 0.02 to 0.032021");
  Chk(Near(os::FilmicToneMap(0.05, hard), 0.016444, 1e-6) && Near(os::FilmicToneMap(0.02, hard), 0.002242, 1e-6), "filmic: toe 2 crushes harder, 0.016444 and 0.002242");
  {
    const double h = 1e-5;
    auto slope = [&](double x, const os::FilmicCurve& c) { return (os::FilmicToneMap(x + h, c) - os::FilmicToneMap(x - h, c)) / (2 * h); };
    Chk(Near(slope(0.18, def), 1.06813, 2e-4), "filmic: the slope at middle grey 0.18 is 1.0681 with the default toe, close to 1");
    Chk(Near(slope(0.18, soft), 0.95552, 2e-4) && Near(slope(0.18, hard), 1.18824, 2e-4), "filmic: the slope at middle grey is 0.9555 for toe 0.8 and 1.1882 for toe 2");
    Chk(slope(0.18, def) > 0.9 && slope(0.18, def) < 1.15 && slope(0.3, def) > 0.9999999 && slope(0.3, def) < 1.0000001, "filmic: slope within 0.9 to 1.15 at middle grey and 1 across the middle");
  }
  Chk(Near(os::FilmicToneMap(0.1, def), 0.086988, 1e-6) && Near(os::FilmicToneMap(0.18, def), 0.178995, 1e-6), "filmic: 0.1 gives 0.086988 and middle grey 0.18 gives 0.178995");
  for (double x : {0.001, 0.02, 0.05, 0.1, 0.18, 0.219}) {
    Chk(Near(os::FilmicToneMap(x, straight), x, 1e-12), "filmic: toe 1 leaves the dark end straight at " + std::to_string(x));
    Chk(os::FilmicToneMap(x, def) < x && os::FilmicToneMap(x, soft) > x, "filmic: toe above 1 crushes and below 1 lifts at " + std::to_string(x));
  }
  Chk(Near(os::FilmicToneMap(0.05, lifted), 0.076632, 1e-6), "filmic: a 0.05 pedestal moves the dark end (0.05 gives 0.076632)");
  // straight middle
  for (double x : {0.22, 0.25, 0.3, 0.4, 0.5, 0.532}) {
    Chk(Near(os::FilmicToneMap(x, def), x, 1e-12), "filmic: the middle is exactly the line y = x at " + std::to_string(x));
    Chk(Near(os::FilmicToneMap(x, hard), x, 1e-12) && Near(os::FilmicToneMap(x, soft), x, 1e-12) && Near(os::FilmicToneMap(x, lifted), x, 1e-12),
        "filmic: toe and pedestal do not touch the middle at " + std::to_string(x));
  }
  for (double x : {0.25, 0.35, 0.45, 0.52}) {
    const double h = 1e-5;
    Chk(Near((os::FilmicToneMap(x + h, def) - os::FilmicToneMap(x - h, def)) / (2 * h), 1.0, 1e-7), "filmic: slope 1 in the middle at " + std::to_string(x));
  }
  os::FilmicCurve steep = def;
  steep.contrast = 1.2;
  // l0 = 0.78 * 0.4 / 1.2 = 0.26, S0 = 0.48, S1 = 0.22 + 1.2 * 0.26 = 0.532
  for (double x : {0.25, 0.3, 0.4, 0.47}) {
    Chk(Near(os::FilmicToneMap(x, steep), 0.22 + 1.2 * (x - 0.22), 1e-12), "filmic: contrast 1.2 gives slope 1.2 in its middle at " + std::to_string(x));
  }
  Chk(Near(os::FilmicToneMap(0.48, steep), 0.532, 1e-12), "filmic: the contrast 1.2 middle ends at S0 = 0.48 with value 0.532");
  // beyond S0 = 0.48 the shoulder 1 - 0.468 exp(-C2 (x - 0.48)) with C2 = 1.2 / 0.468 = 2.5641 takes over
  Chk(Near(os::FilmicToneMap(0.5, steep), 0.555395, 1e-6) && Near(os::FilmicToneMap(0.6, steep), 0.655954, 1e-6) && Near(os::FilmicToneMap(1.0, steep), 0.876637, 1e-6),
      "filmic: contrast 1.2 rolls off to 0.555395 at 0.5, 0.655954 at 0.6 and 0.876637 at 1.0");
  os::FilmicCurve shortMid = def;
  shortMid.linearLength = 0.2;  // S0 = 0.22 + 0.78 * 0.2 = 0.376
  Chk(Near(os::FilmicToneMap(0.3, shortMid), 0.3, 1e-12) && Near(os::FilmicToneMap(0.5, shortMid), 0.488457, 1e-6) && Near(os::FilmicToneMap(0.6, shortMid), 0.564203, 1e-6),
      "filmic: a linear length of 0.2 ends the straight part at 0.376 and gives 0.488457 at 0.5 and 0.564203 at 0.6");
  // shoulder
  Chk(Near(os::FilmicToneMap(0.8, def), 0.736034, 1e-6), "filmic: 0.8 rolls off to 0.736034");
  Chk(Near(os::FilmicToneMap(1.0, def), 1.0 - 0.468 / std::exp(1.0), 1e-9) && Near(os::FilmicToneMap(1.0, def), 0.827832, 1e-6), "filmic: 1.0 gives 1 - 0.468 / e = 0.827832");
  Chk(Near(os::FilmicToneMap(2.0, def), 0.979678, 1e-6), "filmic: 2.0 gives 0.979678");
  Chk(Near(os::FilmicToneMap(50.0, def), 1.0, 1e-9) && os::FilmicToneMap(50.0, def) <= 1.0, "filmic: very bright input approaches the white point 1");
  {
    const double h = 1e-5;
    double prevSlope = 1.0 + 1e-9;
    for (double x : {0.54, 0.6, 0.7, 0.85, 1.0, 1.5, 2.5}) {
      const double s = (os::FilmicToneMap(x + h, def) - os::FilmicToneMap(x - h, def)) / (2 * h);
      const double law = std::exp(-(x - 0.532) / 0.468);  // slope a exp(-C2 (x - S0) / P), C2 = 1 / 0.468
      Chk(Near(s, law, 1e-6), "filmic: the shoulder slope is exp(-(x - 0.532) / 0.468) at " + std::to_string(x));
      Chk(s < prevSlope, "filmic: the slope keeps falling toward the white point at " + std::to_string(x));
      prevSlope = s;
    }
    Chk(Near((os::FilmicToneMap(1.0 + h, def) - os::FilmicToneMap(1.0 - h, def)) / (2 * h), 1.0 / std::exp(1.0), 1e-6), "filmic: the slope at 1.0 is 1 / e");
  }
  Chk(Near(os::FilmicToneMap(0.532 - 1e-9, def), os::FilmicToneMap(0.532 + 1e-9, def), 1e-8), "filmic: the shoulder meets the middle without a jump");
  os::FilmicCurve bright = def;
  bright.white = 2.0;
  Chk(os::FilmicToneMap(4.0, bright) < 2.0 && Near(os::FilmicToneMap(100.0, bright), 2.0, 1e-9), "filmic: a white point of 2 is approached from below");
  // white 2: l0 = 0.78 * 2 ... = 1.78 * 0.4 = 0.712, S0 = S1 = 0.932, C2 = 2 / 1.068; 1.0 gives 2 - 1.068 exp(-C2 0.068 / 2) = 0.997880, 4.0 gives 1.939606
  Chk(Near(os::FilmicToneMap(1.0, bright), 0.997880, 1e-6) && Near(os::FilmicToneMap(4.0, bright), 1.939606, 1e-6), "filmic: white 2 gives 0.997880 at 1.0 and 1.939606 at 4.0");
  Chk(Near(os::FilmicToneMap(0.9, bright), 0.9, 1e-12), "filmic: white 2 keeps the straight middle up to 0.932");
  double prev = -1.0;
  for (double x = 0.0; x <= 6.0; x += 0.01) {
    const double v = os::FilmicToneMap(x, def), v2 = os::FilmicToneMap(x, soft), v3 = os::FilmicToneMap(x, hard);
    if (!(v > prev)) { Chk(false, "filmic: the curve rises at " + std::to_string(x)); break; }
    if (!(v2 > 0.0 || x == 0.0) || !(v3 >= 0.0)) { Chk(false, "filmic: positive for positive input"); break; }
    prev = v;
  }
  Chk(prev > 0.99, "filmic: the curve rose with the input over 0 to 6 and reached 0.99");
  prev = -1.0;
  bool ok = true;
  for (double x = 0.0; x <= 1.0; x += 0.002) {
    const double v = os::FilmicToneMap(x, soft);
    if (!(v > prev)) ok = false;
    prev = v;
  }
  Chk(ok, "filmic: the lifted toe also rises with the input");
  os::FilmicCurve bad = def;
  bad.linearStart = 1.0;
  Chk(std::isnan(os::FilmicToneMap(0.5, bad)), "filmic: a linear start at the white point gives NaN");
  bad = def; bad.linearStart = 0.0;
  Chk(std::isnan(os::FilmicToneMap(0.5, bad)), "filmic: a zero linear start gives NaN");
  bad = def; bad.contrast = 0.0;
  Chk(std::isnan(os::FilmicToneMap(0.5, bad)), "filmic: zero contrast gives NaN");
  bad = def; bad.linearLength = 1.0;
  Chk(std::isnan(os::FilmicToneMap(0.5, bad)), "filmic: a linear length of 1 gives NaN");
  bad = def; bad.linearLength = -0.1;
  Chk(std::isnan(os::FilmicToneMap(0.5, bad)), "filmic: a negative linear length gives NaN");
  bad = def; bad.toe = 0.0;
  Chk(std::isnan(os::FilmicToneMap(0.5, bad)), "filmic: a zero toe gives NaN");
  bad = def; bad.white = 0.0;
  Chk(std::isnan(os::FilmicToneMap(0.5, bad)), "filmic: a zero white point gives NaN");
  bad = def; bad.linearLength = 0.0;
  Chk(Near(os::FilmicToneMap(0.22, bad), 0.22, 1e-12) && os::FilmicToneMap(0.5, bad) < 0.5, "filmic: a zero linear length is valid and rolls off at once");
}

// EXPORT-0008. Clauses: a normal is stored as the 8-bit codes floor((n + 1) / 2 * 255 + 0.5) of its unit components in red, green and blue: -1 gives 0,
// 0 gives 128, +1 gives 255, 0.7071 gives 218; the normal is normalised first (a normal of length 5 gives the same code); in world space the code does
// not depend on the camera: (1,0,0) is (255,128,128), (-1,0,0) is (0,128,128), (0,-1,0) is (128,0,128), (0,0,1) is (128,128,255); in camera space a wall facing the
// camera reads (128,128,255) (the camera axis) whichever way the camera looks (north, east, any yaw), a wall facing the right of the image reads
// (255,128,128), a floor seen from a level camera reads (128,255,128), from a camera pitched down 45 degrees the floor reads x 128, y and z
// cos(45 degrees) = 0.7071 each (218); rotating the camera and the scene together leaves the camera-space codes unchanged for every yaw; a
// zero or non-finite normal (no surface) gives (128,128,255); the codes decode to the unit normal within 1/255; the two modes differ for a rotated
// camera.
D8_EXTRA_TEST(Sq11OutscapeNormalImageStoresTheNormalInCameraOrWorldSpace) {
  Chk(os::NormalComponentCode(-1.0) == 0 && os::NormalComponentCode(0.0) == 128 && os::NormalComponentCode(1.0) == 255, "normal image: -1, 0, +1 code as 0, 128, 255");
  Chk(os::NormalComponentCode(std::sqrt(0.5)) == 218 && os::NormalComponentCode(-std::sqrt(0.5)) == 37, "normal image: +-0.7071 code as 218 and 37");
  Chk(os::NormalComponentCode(0.5) == 191 && os::NormalComponentCode(-0.5) == 64, "normal image: +-0.5 code as 191 and 64");
  Chk(os::NormalComponentCode(3.0) == 255 && os::NormalComponentCode(-3.0) == 0, "normal image: out of range components are limited");
  const os::CameraPose north = os::LookAtFrame({0, 0, 0}, {0, 10, 0}, 0.0);  // forward +y, right +x, up +z
  const os::CameraPose east = os::LookAtFrame({0, 0, 0}, {10, 0, 0}, 0.0);   // forward +x, right -y, up +z
  struct W { double x, y, z; int r, g, b; };
  const W world[] = {{1, 0, 0, 255, 128, 128}, {-1, 0, 0, 0, 128, 128}, {0, -1, 0, 128, 0, 128}, {0, 1, 0, 128, 255, 128}, {0, 0, 1, 128, 128, 255}, {0, 0, -1, 128, 128, 0},
                     {0, 0, 5, 128, 128, 255}, {-0.2, 0.0, 0.0, 0, 128, 128}};
  for (const W& w : world) {
    const os::NormalCode a = os::NormalImagePixel(north, {w.x, w.y, w.z}, os::NormalSpace::World);
    const os::NormalCode b = os::NormalImagePixel(east, {w.x, w.y, w.z}, os::NormalSpace::World);
    Chk(a.r == w.r && a.g == w.g && a.b == w.b, "normal image: world-space code of (" + std::to_string(w.x) + "," + std::to_string(w.y) + "," + std::to_string(w.z) + ")");
    Chk(a.r == b.r && a.g == b.g && a.b == b.b, "normal image: the world-space code does not depend on the camera");
  }
  const os::NormalCode d = os::NormalImagePixel(north, {1, 1, 0}, os::NormalSpace::World);
  Chk(d.r == 218 && d.g == 218 && d.b == 128, "normal image: the diagonal (1,1,0) is normalised to 0.7071, code 218");
  // camera space: north camera: right +x, up +z, toward the viewer -y
  struct C { double x, y, z; int r, g, b; };
  const C cam[] = {{0, -1, 0, 128, 128, 255},   // a wall facing the camera
                   {1, 0, 0, 255, 128, 128},    // a wall facing the right of the image
                   {-1, 0, 0, 0, 128, 128},     // facing the left
                   {0, 0, 1, 128, 255, 128},    // the floor seen level: up in the image
                   {0, 0, -1, 128, 0, 128},     // a ceiling's underside
                   {0, 1, 0, 128, 128, 0}};     // facing away from the camera
  for (const C& c : cam) {
    const os::NormalCode a = os::NormalImagePixel(north, {c.x, c.y, c.z}, os::NormalSpace::Camera);
    Chk(a.r == c.r && a.g == c.g && a.b == c.b, "normal image: camera-space code of (" + std::to_string(c.x) + "," + std::to_string(c.y) + "," + std::to_string(c.z) + ")");
  }
  const os::NormalCode wallEast = os::NormalImagePixel(east, {-1, 0, 0}, os::NormalSpace::Camera);
  Chk(wallEast.r == 128 && wallEast.g == 128 && wallEast.b == 255, "normal image: a wall facing a camera that looks east also reads the camera axis");
  const os::NormalCode wallEastRight = os::NormalImagePixel(east, {0, -1, 0}, os::NormalSpace::Camera);
  Chk(wallEastRight.r == 255 && wallEastRight.g == 128 && wallEastRight.b == 128, "normal image: for a camera looking east, a wall facing -y faces the image right (east camera's right is -y)... code (255,128,128)");
  // pitched down 45 degrees: from (0,0,10) toward (0,10,0); floor normal (0,0,1) reads (0, cos45, sin45)
  const os::CameraPose pitched = os::LookAtFrame({0, 0, 10}, {0, 10, 0}, 0.0);
  const os::NormalCode fl = os::NormalImagePixel(pitched, {0, 0, 1}, os::NormalSpace::Camera);
  Chk(fl.r == 128 && fl.g == 218 && fl.b == 218, "normal image: a floor seen from a camera pitched down 45 degrees reads (128, 218, 218)");
  const os::NormalCode wallP = os::NormalImagePixel(pitched, {0, -std::sqrt(0.5), std::sqrt(0.5)}, os::NormalSpace::Camera);
  Chk(wallP.r == 128 && wallP.g == 128 && wallP.b == 255, "normal image: a surface squarely facing the pitched camera reads (128, 128, 255)");
  // rotation invariance
  for (double yaw : {0.3, 1.0, 2.2, 3.9, 5.5}) {
    const os::Pt3 fwd{std::sin(yaw), std::cos(yaw), 0.0};
    const os::CameraPose cp = os::LookAtFrame({0, 0, 0}, fwd * 10.0, 0.0);
    const os::Pt3 n0{0.6, -0.64, 0.48};  // seen from the north camera
    const os::Pt3 nr{n0.x * std::cos(yaw) + n0.y * std::sin(yaw), -n0.x * std::sin(yaw) + n0.y * std::cos(yaw), n0.z};  // rotated clockwise by yaw
    const os::NormalCode a = os::NormalImagePixel(north, n0, os::NormalSpace::Camera);
    const os::NormalCode b = os::NormalImagePixel(cp, nr, os::NormalSpace::Camera);
    Chk(a.r == b.r && a.g == b.g && a.b == b.b, "normal image: turning camera and scene together leaves the camera-space code unchanged, yaw " + std::to_string(yaw));
    const os::NormalCode w1 = os::NormalImagePixel(cp, nr, os::NormalSpace::World);
    const os::NormalCode w2 = os::NormalImagePixel(cp, nr, os::NormalSpace::Camera);
    Chk(w1.r != w2.r || w1.g != w2.g || w1.b != w2.b, "normal image: the two modes differ for a turned camera, yaw " + std::to_string(yaw));
  }
  // a rolled camera swaps right and up
  const os::CameraPose rolled = os::LookAtFrame({0, 0, 0}, {0, 10, 0}, kPi / 2.0);
  const os::NormalCode rr = os::NormalImagePixel(rolled, {0, 0, 1}, os::NormalSpace::Camera);
  Chk(rr.g == 128 && (rr.r == 255 || rr.r == 0), "normal image: with the camera rolled a quarter turn the floor normal lies along the image x axis");
  // no surface
  const os::NormalCode z = os::NormalImagePixel(north, {0, 0, 0}, os::NormalSpace::World);
  Chk(z.r == 128 && z.g == 128 && z.b == 255, "normal image: no normal gives the flat colour (128,128,255)");
  const os::NormalCode nn = os::NormalImagePixel(north, {std::nan(""), 0, 1}, os::NormalSpace::Camera);
  Chk(nn.r == 128 && nn.g == 128 && nn.b == 255, "normal image: an unknown normal gives the flat colour too");
  const os::NormalCode inf = os::NormalImagePixel(north, {INFINITY, 0, 0}, os::NormalSpace::World);
  Chk(inf.r == 128 && inf.g == 128 && inf.b == 255, "normal image: an infinite normal gives the flat colour too");
  const os::NormalCode flat;
  Chk(flat.r == 128 && flat.g == 128 && flat.b == 255, "normal image: the default code is the flat colour (128,128,255) of a surface facing the viewer");
  // decode: within 1/255 of the unit normal
  const os::Pt3 samples[] = {{0.267, 0.534, 0.802}, {-0.6, 0.0, 0.8}, {0.0, -1.0, 0.0}, {0.577, -0.577, 0.577}};
  for (const os::Pt3& s : samples) {
    const double len = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
    const os::NormalCode c = os::NormalImagePixel(north, s, os::NormalSpace::World);
    const double dx = c.r / 255.0 * 2.0 - 1.0, dy = c.g / 255.0 * 2.0 - 1.0, dz = c.b / 255.0 * 2.0 - 1.0;
    Chk(Near(dx, s.x / len, 1.0 / 255.0) && Near(dy, s.y / len, 1.0 / 255.0) && Near(dz, s.z / len, 1.0 / 255.0), "normal image: the code decodes to the unit normal within 1/255");
  }
}

// ---- greyscale and display devices -------------------------------------------------------------------------------------------------------------
namespace {

struct M3 { double a[3][3]; };
M3 Inverse3(const M3& m) {
  const auto& a = m.a;
  const double d = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
  M3 r;
  r.a[0][0] = (a[1][1] * a[2][2] - a[1][2] * a[2][1]) / d;
  r.a[0][1] = (a[0][2] * a[2][1] - a[0][1] * a[2][2]) / d;
  r.a[0][2] = (a[0][1] * a[1][2] - a[0][2] * a[1][1]) / d;
  r.a[1][0] = (a[1][2] * a[2][0] - a[1][0] * a[2][2]) / d;
  r.a[1][1] = (a[0][0] * a[2][2] - a[0][2] * a[2][0]) / d;
  r.a[1][2] = (a[0][2] * a[1][0] - a[0][0] * a[1][2]) / d;
  r.a[2][0] = (a[1][0] * a[2][1] - a[1][1] * a[2][0]) / d;
  r.a[2][1] = (a[0][1] * a[2][0] - a[0][0] * a[2][1]) / d;
  r.a[2][2] = (a[0][0] * a[1][1] - a[0][1] * a[1][0]) / d;
  return r;
}
M3 Mul3(const M3& x, const M3& y) {
  M3 r;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) r.a[i][j] = x.a[i][0] * y.a[0][j] + x.a[i][1] * y.a[1][j] + x.a[i][2] * y.a[2][j];
  return r;
}
// linear RGB to XYZ for primaries (rx, ry), (gx, gy), (bx, by) and white (wx, wy): columns are the primaries at Y = 1 scaled so that RGB (1,1,1) is the white
M3 RgbToXyzOf(double rx, double ry, double gx, double gy, double bx, double by, double wx, double wy) {
  const double px[3] = {rx, gx, bx}, py[3] = {ry, gy, by};
  M3 cols;
  for (int j = 0; j < 3; ++j) {
    cols.a[0][j] = px[j] / py[j];
    cols.a[1][j] = 1.0;
    cols.a[2][j] = (1.0 - px[j] - py[j]) / py[j];
  }
  const double w[3] = {wx / wy, 1.0, (1.0 - wx - wy) / wy};
  const M3 ci = Inverse3(cols);
  double s[3];
  for (int i = 0; i < 3; ++i) s[i] = ci.a[i][0] * w[0] + ci.a[i][1] * w[1] + ci.a[i][2] * w[2];
  M3 m;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) m.a[i][j] = cols.a[i][j] * s[j];
  return m;
}
double SrgbDecode(double e) { return e <= 0.04045 ? e / 12.92 : std::pow((e + 0.055) / 1.055, 2.4); }
double SrgbEncode(double v) { return v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055; }

}  // namespace

// STYLES-0016. Clauses: the Y row of the Rec.709 / D65 matrix derived from the primaries (0.64,0.33), (0.30,0.60), (0.15,0.06) and the white (0.3127,0.3290) is
// 0.2126, 0.7152, 0.0722 (within 5e-5); the greyscale of a display colour is the same value in all three channels, equal to the encoded linear luminance: pure
// red gives 0.49844, pure green 0.86248 and pure blue 0.29789 (hand-worked from sRGB decoding and Y), white stays white and black black, a grey stays itself
// (0.1, 0.5, 0.8); for 40 test colours the linear luminance of the result equals the luminance of the input from the derived coefficients within 1e-4;
// the result is not the plain average (red would give 0.3333) nor the luma of the encoded values (red would give 0.2126).
D8_EXTRA_TEST(Sq11OutscapeGreyscaleIsTheRec709LuminanceOfTheImage) {
  const M3 toXyz = RgbToXyzOf(0.64, 0.33, 0.30, 0.60, 0.15, 0.06, 0.3127, 0.3290);
  Chk(Near(toXyz.a[1][0], 0.2126, 5e-5) && Near(toXyz.a[1][1], 0.7152, 5e-5) && Near(toXyz.a[1][2], 0.0722, 5e-5), "greyscale: the Y row of the Rec.709 matrix is 0.2126, 0.7152, 0.0722");
  const os::Rgb3 r = os::GreyscaleDisplay({1, 0, 0}), g = os::GreyscaleDisplay({0, 1, 0}), b = os::GreyscaleDisplay({0, 0, 1});
  Chk(r.r == r.g && r.g == r.b && Near(r.r, 0.49844, 2e-5), "greyscale: pure red gives grey 0.49844 in every channel");
  Chk(Near(SrgbDecode(r.r), 0.2126, 1e-9) && Near(SrgbDecode(g.g), 0.7152, 1e-9) && Near(SrgbDecode(b.b), 0.0722, 1e-9), "greyscale: pure red keeps the linear luminance 0.2126 (green 0.7152, blue 0.0722)");
  Chk(g.r == g.g && g.g == g.b && Near(g.g, 0.86248, 2e-5), "greyscale: pure green gives grey 0.86248");
  Chk(b.r == b.g && b.g == b.b && Near(b.b, 0.29789, 2e-5), "greyscale: pure blue gives grey 0.29789");
  const os::Rgb3 w = os::GreyscaleDisplay({1, 1, 1}), k = os::GreyscaleDisplay({0, 0, 0});
  Chk(Near(w.r, 1.0, 1e-9) && Near(w.g, 1.0, 1e-9) && Near(w.b, 1.0, 1e-9) && k.r == 0.0 && k.g == 0.0 && k.b == 0.0, "greyscale: white stays white and black stays black");
  for (double v : {0.1, 0.5, 0.8}) {
    const os::Rgb3 c = os::GreyscaleDisplay({v, v, v});
    Chk(Near(c.r, v, 1e-9) && Near(c.g, v, 1e-9) && Near(c.b, v, 1e-9), "greyscale: a grey of " + std::to_string(v) + " stays itself");
  }
  uint64_t seed = 9;
  auto u = [&]() { seed = seed * 6364136223846793005ull + 1442695040888963407ull; return static_cast<double>(seed >> 11) / 9007199254740992.0; };
  bool lum = true;
  for (int i = 0; i < 40; ++i) {
    const os::Rgb3 c{u(), u(), u()};
    const double yIn = toXyz.a[1][0] * SrgbDecode(c.r) + toXyz.a[1][1] * SrgbDecode(c.g) + toXyz.a[1][2] * SrgbDecode(c.b);
    const os::Rgb3 o = os::GreyscaleDisplay(c);
    const double yOut = toXyz.a[1][0] * SrgbDecode(o.r) + toXyz.a[1][1] * SrgbDecode(o.g) + toXyz.a[1][2] * SrgbDecode(o.b);
    if (!(Near(yIn, yOut, 1e-4) && o.r == o.g && o.g == o.b)) lum = false;
  }
  Chk(lum, "greyscale: the linear luminance of 40 colours is kept (within 1e-4, the gap between the rounded code coefficients and the derived ones)");
  Chk(!Near(r.r, 1.0 / 3.0, 0.05) && !Near(r.r, 0.2126, 0.05), "greyscale: negative control, not the plain average and not the luma of the encoded values");
}

// CENSUS-0756. Clauses: the display device chooses the encoding of the final colour. sRGB (IEC 61966-2-1): 0.18 gives 0.461356, 0.5 gives 0.735357, 0.0031308 gives
// 0.040450, 0 and 1 map to 0 and 1; Rec.709 (ITU-R BT.709): 0.18 gives 0.409008, 0.018 gives 0.081248, 0.017 gives 4.5 * 0.017 = 0.0765, 1 gives 1; gamma 2.2 gives
// 0.458656 at 0.18 and gamma 2.4 gives 0.489437; linear leaves values as they are; each device's encoding is inverted by its own decoding function written here (100
// values round-trip within 1e-9); values above 1 clip to 1 and below 0 to 0; Display P3 uses the sRGB transfer function on primaries converted by the matrix derived
// from the P3 primaries (0.68,0.32), (0.265,0.69), (0.15,0.06) with the D65 white: Rec.709 red, green, blue and white are checked against it (within 2e-6) and white stays (1,1,1);
// the devices give different values for the same colour (negative control).
D8_EXTRA_TEST(Sq11OutscapeDisplayDeviceChoosesTheOutputEncoding) {
  using D = os::DisplayDevice;
  Chk(Near(os::DisplayEncodeChannel(D::Srgb, 0.18), 0.461356, 2e-6) && Near(os::DisplayEncodeChannel(D::Srgb, 0.5), 0.735357, 2e-6), "display: sRGB gives 0.461356 at 0.18 and 0.735357 at 0.5");
  Chk(Near(os::DisplayEncodeChannel(D::Srgb, 0.0031308), 0.04045, 1e-6) && os::DisplayEncodeChannel(D::Srgb, 0.0) == 0.0 && Near(os::DisplayEncodeChannel(D::Srgb, 1.0), 1.0, 1e-12), "display: sRGB at the knee 0.0031308 is 0.04045, ends 0 and 1");
  Chk(Near(os::DisplayEncodeChannel(D::Srgb, 0.002), 12.92 * 0.002, 1e-12), "display: sRGB below the knee is 12.92 L");
  Chk(Near(os::DisplayEncodeChannel(D::Rec709, 0.18), 0.409008, 2e-6) && Near(os::DisplayEncodeChannel(D::Rec709, 0.018), 0.081248, 2e-6), "display: Rec.709 gives 0.409008 at 0.18 and 0.081248 at 0.018");
  Chk(Near(os::DisplayEncodeChannel(D::Rec709, 0.017), 0.0765, 1e-12) && Near(os::DisplayEncodeChannel(D::Rec709, 1.0), 1.0, 1e-12) && os::DisplayEncodeChannel(D::Rec709, 0.0) == 0.0, "display: Rec.709 is 4.5 L below 0.018 and 1 at 1");
  Chk(Near(os::DisplayEncodeChannel(D::Gamma22, 0.18), 0.458656, 2e-6) && Near(os::DisplayEncodeChannel(D::Gamma24, 0.18), 0.489437, 2e-6), "display: gamma 2.2 gives 0.458656 and gamma 2.4 gives 0.489437 at 0.18");
  Chk(os::DisplayEncodeChannel(D::Linear, 0.18) == 0.18 && os::DisplayEncodeChannel(D::Linear, 0.7) == 0.7, "display: linear leaves values as they are");
  const D devices[] = {D::Srgb, D::Rec709, D::Gamma22, D::Gamma24, D::Linear, D::DisplayP3};
  for (D d : devices) {
    Chk(os::DisplayEncodeChannel(d, 7.0) == 1.0 || Near(os::DisplayEncodeChannel(d, 7.0), 1.0, 1e-12), "display: a value above 1 clips to 1, device " + std::to_string(static_cast<int>(d)));
    Chk(os::DisplayEncodeChannel(d, -2.0) == 0.0, "display: a value below 0 clips to 0, device " + std::to_string(static_cast<int>(d)));
    bool trip = true;
    for (int i = 0; i <= 100; ++i) {
      const double v = i / 100.0;
      const double e = os::DisplayEncodeChannel(d, v);
      double back = 0.0;
      switch (d) {
        case D::Srgb:
        case D::DisplayP3: back = SrgbDecode(e); break;
        case D::Rec709: back = e < 4.5 * 0.018 ? e / 4.5 : std::pow((e + 0.099) / 1.099, 1.0 / 0.45); break;
        case D::Gamma22: back = std::pow(e, 2.2); break;
        case D::Gamma24: back = std::pow(e, 2.4); break;
        case D::Linear: back = e; break;
      }
      // Rec.709 has a 0.00025 step at the knee (the standard's two pieces do not quite meet), so the values 0.018 and 0.01x near it return approximately
      const double tol = d == D::Rec709 ? 6e-5 : 1e-9;
      if (!Near(back, v, tol)) trip = false;
    }
    Chk(trip, "display: the encoding is inverted by its own decoding function, device " + std::to_string(static_cast<int>(d)));
  }
  // Display P3: matrix from the primaries
  const M3 rec = RgbToXyzOf(0.64, 0.33, 0.30, 0.60, 0.15, 0.06, 0.3127, 0.3290);
  const M3 p3 = RgbToXyzOf(0.68, 0.32, 0.265, 0.69, 0.15, 0.06, 0.3127, 0.3290);
  const M3 conv = Mul3(Inverse3(p3), rec);
  const os::Rgb3 cols[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}, {0.5, 0.25, 0.1}};
  for (const os::Rgb3& c : cols) {
    const double lr = conv.a[0][0] * c.r + conv.a[0][1] * c.g + conv.a[0][2] * c.b;
    const double lg = conv.a[1][0] * c.r + conv.a[1][1] * c.g + conv.a[1][2] * c.b;
    const double lb = conv.a[2][0] * c.r + conv.a[2][1] * c.g + conv.a[2][2] * c.b;
    const os::Rgb3 o = os::DisplayEncode(D::DisplayP3, c);
    const double er = SrgbEncode(std::min(std::max(lr, 0.0), 1.0)), eg = SrgbEncode(std::min(std::max(lg, 0.0), 1.0)), eb = SrgbEncode(std::min(std::max(lb, 0.0), 1.0));
    Chk(Near(o.r, er, 2e-6) && Near(o.g, eg, 2e-6) && Near(o.b, eb, 2e-6), "display: Display P3 of (" + std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + ") follows the matrix derived from the P3 primaries");
  }
  const os::Rgb3 pw = os::DisplayEncode(D::DisplayP3, {1, 1, 1});
  Chk(Near(pw.r, 1.0, 1e-6) && Near(pw.g, 1.0, 1e-6) && Near(pw.b, 1.0, 1e-6), "display: white stays (1,1,1) on Display P3");
  const os::Rgb3 pr = os::DisplayEncode(D::DisplayP3, {1, 0, 0}), sr = os::DisplayEncode(D::Srgb, {1, 0, 0});
  Chk(pr.r < sr.r && pr.g > sr.g, "display: Rec.709 red is less saturated on a P3 display than on sRGB (smaller red, some green)");
  const os::Rgb3 mid{0.18, 0.18, 0.18};
  const os::Rgb3 a = os::DisplayEncode(D::Srgb, mid), b = os::DisplayEncode(D::Rec709, mid), c = os::DisplayEncode(D::Gamma22, mid), d = os::DisplayEncode(D::Gamma24, mid);
  Chk(std::fabs(a.r - b.r) > 0.04 && std::fabs(a.r - c.r) > 0.002 && std::fabs(a.r - d.r) > 0.02 && std::fabs(c.r - d.r) > 0.02, "display: the devices give different values for the same grey");
  const os::Rgb3 rgb = os::DisplayEncode(D::Gamma22, {0.1, 0.5, 1.0});
  Chk(Near(rgb.r, std::pow(0.1, 1.0 / 2.2), 1e-12) && Near(rgb.g, std::pow(0.5, 1.0 / 2.2), 1e-12) && Near(rgb.b, 1.0, 1e-12), "display: each channel is encoded on its own");
}
