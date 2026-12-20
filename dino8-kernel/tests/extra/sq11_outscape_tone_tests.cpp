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
  // decode: within 1/255 of the unit normal
  const os::Pt3 samples[] = {{0.267, 0.534, 0.802}, {-0.6, 0.0, 0.8}, {0.0, -1.0, 0.0}, {0.577, -0.577, 0.577}};
  for (const os::Pt3& s : samples) {
    const double len = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
    const os::NormalCode c = os::NormalImagePixel(north, s, os::NormalSpace::World);
    const double dx = c.r / 255.0 * 2.0 - 1.0, dy = c.g / 255.0 * 2.0 - 1.0, dz = c.b / 255.0 * 2.0 - 1.0;
    Chk(Near(dx, s.x / len, 1.0 / 255.0) && Near(dy, s.y / len, 1.0 / 255.0) && Near(dz, s.z / len, 1.0 / 255.0), "normal image: the code decodes to the unit normal within 1/255");
  }
}
