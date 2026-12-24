// SQ23 interop squad: G-code toolpaths turned into robot motions (gcode_toolpath.h).
//
// Row D8-GH-KUKAPRC-9212: import CNC-style G-code toolpaths and convert them into robot motions with tool orientation; arc radii within 0.01 mm, feed rates
// mapped within 1 %.
// -> Sq23InteropGcodeLinesFeedsUnits, Sq23InteropGcodeArcCentreOffsets, Sq23InteropGcodeArcRadiusForm, Sq23InteropGcodeOrientationAndRefusals
//
// ORACLE. G-code semantics are the RS-274 / ISO 6983 word-address rules; the numbers below are derived by hand in the comments:
//  - a feed F in mm per minute is F / 60 mm per second; inch input multiplies lengths and feeds by 25.4;
//  - an arc by centre offsets has its centre at start + (I, J); its radius is the distance from the centre to the start; G3 turns counter-clockwise, so a
//    quarter circle from (r, 0) to (0, r) about the origin has sweep +pi/2 and its halfway point at 45 degrees, (r cos 45, r sin 45); G2 turns clockwise
//    (sweep negative); equal start and end make a full circle +-2 pi; for G18 the plane is ZX (a = Z, b = X) and for G19 YZ (a = Y, b = Z);
//  - an arc by R: the centre lies on the perpendicular bisector of the chord at distance sqrt(R^2 - (chord/2)^2); for the chord from (0,0) to (6,0) and
//    R = 5 that is (3, +-4), above the chord for the short counter-clockwise arc;
//  - the orientation of the tool is Rz(C) Ry(B) Rx(A) applied to the frame (x, -y, -z); the tool's pointing axis is the rotated (0, 0, -1), worked by hand for
//    A = 90 (tool points +Y), B = 90 (-X), C = 90 after A = 90 (-X).
//
// Clauses: g1 lines, rapid vs cutting, modal feed, feed to mm/s, rapid speed option, speed limit and the clamped flag, source line numbers, units G20/G21,
//   G90/G91, partial axes keep the others, comments / N / M / S / T / blank / block delete / lower case / percent; g2 arcs by offsets in the three planes, both
//   directions, helix, full circle, the 0.01 mm tolerance on both sides, offsets missing -> 0; g3 arcs by R (both signs, both directions, semicircle, shortfall
//   within and beyond the tolerance); g4 orientation (default, A, B, C, combined, modal, orthonormal for arbitrary angles); g5 refusals with the line number:
//   no feed, F <= 0, unsupported G, unknown letter, no motion mode, bad number, open comment, offsets with R, arc without offsets or R, R with equal end,
//   normal-axis offset, end off circle; the motions are left alone on failure.
// ============================================================================================================================================
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/gcode_toolpath.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

const double kPi = 3.14159265358979323846;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearV(const std::array<double, 3>& a, double x, double y, double z, double tol = 1e-9) { return Near(a[0], x, tol) && Near(a[1], y, tol) && Near(a[2], z, tol); }

std::vector<RobotMotion> Run(const std::string& prog, bool* ok = nullptr, std::string* err = nullptr, GcodeOptions o = {}) {
  std::vector<RobotMotion> m;
  const bool r = GcodeToMotions(prog, o, m, err);
  if (ok) *ok = r;
  return m;
}

bool Fails(const std::string& prog, const std::string& line_prefix, GcodeOptions o = {}, const char* keyword = nullptr) {
  std::vector<RobotMotion> m(2);  // sentinel: must stay as it is
  std::string err;
  const bool r = GcodeToMotions(prog, o, m, &err);
  return !r && m.size() == 2 && err.compare(0, line_prefix.size(), line_prefix) == 0 && (!keyword || err.find(keyword) != std::string::npos);
}

// Independent rotations of a vector about the axes (right-handed, angles in degrees).
std::array<double, 3> RotX(const std::array<double, 3>& v, double deg) {
  const double c = std::cos(deg * kPi / 180), s = std::sin(deg * kPi / 180);
  return {v[0], c * v[1] - s * v[2], s * v[1] + c * v[2]};
}
std::array<double, 3> RotY(const std::array<double, 3>& v, double deg) {
  const double c = std::cos(deg * kPi / 180), s = std::sin(deg * kPi / 180);
  return {c * v[0] + s * v[2], v[1], -s * v[0] + c * v[2]};
}
std::array<double, 3> RotZ(const std::array<double, 3>& v, double deg) {
  const double c = std::cos(deg * kPi / 180), s = std::sin(deg * kPi / 180);
  return {c * v[0] - s * v[1], s * v[0] + c * v[1], v[2]};
}

}  // namespace

D8_EXTRA_TEST(Sq23InteropGcodeLinesFeedsUnits) {
  using d8test::Check;
  bool ok = false;
  std::string err;
  // g1. Line numbers count every line of the text (comments and blanks too).
  const std::string a =
      "(milling sample) G21 G90 G17\n"   // line 1: modal state only
      "\n"                                // line 2
      "N10 G0 X0 Y0 Z5\n"                 // line 3: rapid to (0,0,5)
      "G1 Z-1 F300\n"                     // line 4: 300 mm/min = 5 mm/s
      "G1 X50 F600 ; feed changes\n"      // line 5: 600 mm/min = 10 mm/s
      "Y20\n"                             // line 6: modal G1, feed kept, X and Z kept
      "M3 S1000 T1\n"                     // line 7: ignored words
      "%\n"                               // line 8
      "G0 Z10\n";                         // line 9
  std::vector<RobotMotion> m = Run(a, &ok, &err);
  Check(ok && m.size() == 5, "gcode lines: five moving blocks");
  if (ok && m.size() == 5) {
    Check(m[0].rapid && m[0].kind == RobotMotion::Kind::Linear && NearV(m[0].end, 0, 0, 5) && Near(m[0].speed_mm_s, 250) && m[0].line == 3, "gcode lines: G0 is a rapid at the rapid speed, line 3");
    Check(!m[1].rapid && NearV(m[1].end, 0, 0, -1) && Near(m[1].speed_mm_s, 5.0, 1e-12) && m[1].line == 4, "gcode lines: G1 Z-1 F300 moves at 5 mm/s, line 4");
    Check(NearV(m[2].end, 50, 0, -1) && Near(m[2].speed_mm_s, 10.0, 1e-12) && m[2].line == 5, "gcode lines: F600 is 10 mm/s and the other axes keep their values");
    Check(!m[3].rapid && NearV(m[3].end, 50, 20, -1) && Near(m[3].speed_mm_s, 10.0, 1e-12) && m[3].line == 6, "gcode lines: a block with only Y repeats G1 with the same feed");
    Check(m[4].rapid && NearV(m[4].end, 50, 20, 10) && m[4].line == 9, "gcode lines: G0 after the cutting moves is a rapid again, line 9");
    Check(!m[0].clamped && !m[1].clamped, "gcode lines: nothing is clamped without a limit");
  }
  // Rapid speed option and speed limit (clamp).
  GcodeOptions fast;
  fast.rapid_speed_mm_s = 400;
  fast.max_speed_mm_s = 8;
  m = Run("G0 X1\nG1 X2 F300\nG1 X3 F600\n", &ok, &err, fast);
  Check(ok && m.size() == 3 && Near(m[0].speed_mm_s, 8) && m[0].clamped && Near(m[1].speed_mm_s, 5) && !m[1].clamped && Near(m[2].speed_mm_s, 8) && m[2].clamped,
        "gcode lines: a limit of 8 mm/s lowers the 400 mm/s rapid and the 10 mm/s feed, not the 5 mm/s one");
  // A feed exactly at the limit is not clamped; one step above is.
  GcodeOptions at10;
  at10.max_speed_mm_s = 10;
  m = Run("G1 X1 F600\nG1 X2 F601\n", &ok, &err, at10);
  Check(ok && m.size() == 2 && Near(m[0].speed_mm_s, 10) && !m[0].clamped && Near(m[1].speed_mm_s, 10) && m[1].clamped, "gcode lines: a feed equal to the limit is not clamped, one above it is");
  GcodeOptions fast2;
  fast2.rapid_speed_mm_s = 400;
  m = Run("G0 X1\n", &ok, &err, fast2);
  Check(ok && m.size() == 1 && Near(m[0].speed_mm_s, 400) && !m[0].clamped, "gcode lines: the rapid speed option is used as given");
  // Units: inch input. 1 in = 25.4 mm; F10 in/min = 254 mm/min = 4.2333.. mm/s.
  m = Run("G20 G1 X1 Y2 Z-0.5 F10\nG21\nG1 X2\n", &ok, &err);
  Check(ok && m.size() == 2 && NearV(m[0].end, 25.4, 50.8, -12.7, 1e-9) && Near(m[0].speed_mm_s, 254.0 / 60.0, 1e-12), "gcode lines: G20 multiplies lengths and the feed by 25.4");
  Check(ok && m.size() == 2 && NearV(m[1].end, 2, 50.8, -12.7) && Near(m[1].speed_mm_s, 254.0 / 60.0, 1e-12), "gcode lines: G21 switches back to millimetres; the stored feed stays 254 mm/min");
  // Incremental distance.
  m = Run("G90 G0 X10 Y10\nG91 G1 X5 Y-5 F60\nX5\nG90 X0\n", &ok, &err);
  Check(ok && m.size() == 4 && NearV(m[1].end, 15, 5, 0) && NearV(m[2].end, 20, 5, 0) && NearV(m[3].end, 0, 5, 0) && Near(m[1].speed_mm_s, 1.0), "gcode lines: G91 adds to the position, G90 gives absolute values again");
  // Words: comments in the middle of a block, lower case, block delete, a number without leading digit, plus sign.
  m = Run("g1 x(skip this)5 y+.5 f60\n/G1 X7\n", &ok, &err);
  Check(ok && m.size() == 2 && NearV(m[0].end, 5, 0.5, 0) && NearV(m[1].end, 7, 0.5, 0), "gcode lines: lower case, a comment inside a block, +.5 and block delete are read");
  m = Run("G1 X(a ; b)6 Y2 F60 ; trailing Z9\n", &ok, &err);
  Check(ok && m.size() == 1 && NearV(m[0].end, 6, 2, 0), "gcode lines: a semicolon inside parentheses does not end the block, one outside does");
  Check(Run("", &ok).empty() && ok && Run("(only a comment)\n; another\n\n", &ok).empty() && ok, "gcode lines: no moving block gives no motion");
  Check(Run("G1 X1 F60\r\nX2\r\n", &ok).size() == 2 && ok, "gcode lines: CR LF line ends");
  // Control: a different feed gives a different speed (the 1 % mapping is exact, not approximate).
  m = Run("G1 X1 F301\n", &ok);
  Check(ok && m.size() == 1 && !Near(m[0].speed_mm_s, 5.0, 1e-3) && Near(m[0].speed_mm_s, 301.0 / 60.0, 1e-12), "gcode lines: control: F301 is 5.0167 mm/s, not 5");
  // Feed within 1 % for a table of feeds.
  bool all = true;
  for (int f : {1, 7, 60, 123, 999, 12000}) {
    m = Run("G1 X1 F" + std::to_string(f) + "\n", &ok);
    if (!(ok && m.size() == 1 && std::fabs(m[0].speed_mm_s - f / 60.0) <= 0.01 * f / 60.0)) all = false;
  }
  Check(all, "gcode lines: feeds from 1 to 12000 mm/min map to feed / 60 mm/s within 1 %");
}

D8_EXTRA_TEST(Sq23InteropGcodeArcCentreOffsets) {
  using d8test::Check;
  bool ok = false;
  std::string err;
  const double c45 = 50.0 * std::cos(kPi / 4);  // 35.35533905932738
  // g2: G3 quarter circle, centre (0,0), radius 50, from (50,0) to (0,50): sweep +pi/2, halfway at 45 degrees.
  std::vector<RobotMotion> m = Run("G0 X50 Y0 Z0\nG3 X0 Y50 I-50 J0 F600\n", &ok, &err);
  Check(ok && m.size() == 2 && m[1].kind == RobotMotion::Kind::Arc, "gcode arc: G3 with offsets is an arc");
  if (ok && m.size() == 2) {
    const RobotMotion& a = m[1];
    Check(NearV(a.end, 0, 50, 0) && NearV(a.center, 0, 0, 0) && Near(a.radius, 50) && Near(a.sweep, kPi / 2), "gcode arc: G3 from (50,0) to (0,50) about the origin: centre, radius 50, sweep +pi/2");
    Check(NearV(a.via, c45, c45, 0), "gcode arc: the halfway point is at 45 degrees");
    Check(Near(a.speed_mm_s, 10) && !a.rapid, "gcode arc: the feed applies to the arc");
  }
  // G2 clockwise quarter from (0,50) to (50,0): centre (0,0): I0 J-50: sweep -pi/2, halfway at 45 degrees too.
  m = Run("G0 X0 Y50\nG2 X50 Y0 I0 J-50 F600\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, -kPi / 2) && NearV(m[1].via, c45, c45, 0) && NearV(m[1].center, 0, 0, 0), "gcode arc: G2 from (0,50) to (50,0): sweep -pi/2");
  // The long way round: G2 from (50,0) to (0,50) clockwise: sweep -3pi/2 and the halfway point at angle 0 - 3pi/4 = -135 degrees.
  m = Run("G0 X50 Y0\nG2 X0 Y50 I-50 J0 F600\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, -1.5 * kPi) && NearV(m[1].via, -c45, -c45, 0), "gcode arc: G2 from (50,0) to (0,50) goes three quarters round, halfway at -135 degrees");
  m = Run("G0 X0 Y50\nG3 X50 Y0 I0 J-50 F600\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, 1.5 * kPi) && NearV(m[1].via, -c45, -c45, 0), "gcode arc: G3 from (0,50) to (50,0) goes three quarters round, halfway at 225 degrees");
  // Full circles: end omitted or equal to the start.
  m = Run("G0 X10 Y0\nG3 I-10 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, 2 * kPi) && NearV(m[1].end, 10, 0, 0) && NearV(m[1].via, -10, 0, 0, 1e-9) && Near(m[1].radius, 10), "gcode arc: G3 with offsets only is a full circle, halfway at (-10,0)");
  m = Run("G0 X10 Y0\nG2 X10 Y0 I-10 J0 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, -2 * kPi) && NearV(m[1].via, -10, 0, 0), "gcode arc: G2 to the same point is a full clockwise circle");
  // Offset not at the origin and a centre that is not on an axis: centre (3,4) radius 5; start (3,-1) end (8,4): G3 quarter ccw: sweep +pi/2; via at angle -45: (3+5cos(-45), 4+5 sin(-45)).
  m = Run("G0 X3 Y-1\nG3 X8 Y4 I0 J5 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && NearV(m[1].center, 3, 4, 0) && Near(m[1].radius, 5) && Near(m[1].sweep, kPi / 2) && NearV(m[1].via, 3 + 5 * std::cos(-kPi / 4), 4 + 5 * std::sin(-kPi / 4), 0), "gcode arc: a centre away from the origin");
  // End point on the same ray from the centre but slightly outside the circle (within the tolerance): a full turn, not an empty arc.
  m = Run("G0 X10 Y0\nG3 X10.005 Y0 I-10 F60\nG0 X10 Y0\nG2 X10.005 Y0 I-10 F60\n", &ok, &err);
  Check(ok && m.size() == 4 && Near(m[1].sweep, 2 * kPi) && Near(m[3].sweep, -2 * kPi) && NearV(m[1].via, -10, 0, 0, 1e-9), "gcode arc: an end 0.005 mm beyond the start on the same ray is a full turn (+-2 pi)");
  // A missing offset is 0.
  m = Run("G0 X5 Y0\nG3 X0 Y5 I-5 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && NearV(m[1].center, 0, 0, 0) && Near(m[1].sweep, kPi / 2), "gcode arc: a missing J is 0");
  // Helix: Z goes from 0 to 8 while turning a quarter: halfway Z = 4.
  m = Run("G0 X10 Y0 Z0\nG3 X0 Y10 Z8 I-10 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].via[2], 4) && Near(m[1].end[2], 8) && Near(m[1].center[2], 0), "gcode arc: the third axis moves linearly, halfway value 4");
  // G18 plane ZX: start (X=0, Z=10), end (X=10, Z=0), centre at the origin: offsets K-10 (Z) and I0 (X). G3: from Z axis towards X axis = +pi/2, halfway X=Z=7.071.
  const double c7 = 10 * std::cos(kPi / 4);
  m = Run("G18\nG0 X0 Y3 Z10\nG3 X10 Z0 K-10 I0 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, kPi / 2) && NearV(m[1].via, c7, 3, c7) && NearV(m[1].center, 0, 3, 0) && NearV(m[1].end, 10, 3, 0), "gcode arc: G18 G3 turns from Z towards X (+pi/2)");
  m = Run("G18\nG0 X0 Y3 Z10\nG2 X10 Z0 K-10 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, -1.5 * kPi) && NearV(m[1].via, -c7, 3, -c7), "gcode arc: G18 G2 goes the other way (-3pi/2), halfway at X = Z = -7.071");
  // G19 plane YZ: from (Y=10, Z=0) to (Y=0, Z=10), centre origin: offsets J-10, K0. G3 turns from Y towards Z: +pi/2, halfway Y=Z=7.071.
  m = Run("G19\nG0 X2 Y10 Z0\nG3 Y0 Z10 J-10 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, kPi / 2) && NearV(m[1].via, 2, c7, c7) && NearV(m[1].center, 2, 0, 0), "gcode arc: G19 G3 turns from Y towards Z (+pi/2)");
  m = Run("G19\nG0 X2 Y10 Z0\nG2 Y0 Z10 J-10 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].sweep, -1.5 * kPi) && NearV(m[1].via, 2, -c7, -c7), "gcode arc: G19 G2 goes the other way");
  // Plane back to G17 with G17: offsets I J again.
  m = Run("G18 G17\nG0 X5 Y0\nG3 X0 Y5 I-5 J0 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && NearV(m[1].center, 0, 0, 0), "gcode arc: G17 restores the XY plane");
  // Inch arcs: radius 1 in = 25.4 mm.
  m = Run("G20 G0 X1 Y0\nG3 X0 Y1 I-1 J0 F6\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].radius, 25.4) && Near(m[1].speed_mm_s, 6 * 25.4 / 60.0, 1e-12) && NearV(m[1].end, 0, 25.4, 0), "gcode arc: inch offsets and feed are converted");
  // The 0.01 mm tolerance: end radius 10.0099 is accepted, 10.0101 is refused, and the radius reported is the start radius 10. Also on the inside.
  m = Run("G0 X10 Y0\nG3 X0 Y10.0099 I-10 J0 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && Near(m[1].radius, 10) && NearV(m[1].center, 0, 0, 0), "gcode arc: an end point 0.0099 mm off the circle is accepted, radius = start radius");
  Check(Fails("G0 X10 Y0\nG3 X0 Y10.0101 I-10 J0 F60\n", "line 2:"), "gcode arc: an end point 0.0101 mm off the circle is refused at line 2");
  Check(Fails("G0 X10 Y0\nG3 X0 Y9.9899 I-10 J0 F60\n", "line 2:"), "gcode arc: an end point 0.0101 mm inside the circle is refused");
  m = Run("G0 X10 Y0\nG3 X0 Y9.9901 I-10 J0 F60\n", &ok, &err);
  Check(ok && m.size() == 2, "gcode arc: 0.0099 mm inside is accepted");
  GcodeOptions tight;
  tight.radius_tolerance_mm = 0.001;
  Check(Fails("G0 X10 Y0\nG3 X0 Y10.0099 I-10 J0 F60\n", "line 2:", tight), "gcode arc: the tolerance is an option (0.001 refuses 0.0099)");
}

D8_EXTRA_TEST(Sq23InteropGcodeArcRadiusForm) {
  using d8test::Check;
  bool ok = false;
  std::string err;
  // g3: the chord from (0,0) to (6,0), R = 5: centre (3, +-4). G3 (ccw) with R > 0: short arc, centre above the chord: centre (3,4), sweep = 2 asin(3/5) = 1.2870 rad.
  const double short_sweep = 2 * std::asin(0.6);
  std::vector<RobotMotion> m = Run("G3 X6 Y0 R5 F60\n", &ok, &err);
  Check(ok && m.size() == 1 && NearV(m[0].center, 3, 4, 0) && Near(m[0].radius, 5) && Near(m[0].sweep, short_sweep, 1e-9), "gcode R: G3 R5 over the chord (0,0)-(6,0): centre (3,4), short arc");
  // via: the arc's halfway point lies on the circle at distance 5 from the centre, on the chord's side away from the centre: (3, 4 - 5) = (3,-1).
  if (ok && m.size() == 1) Check(NearV(m[0].via, 3, -1, 0), "gcode R: the halfway point of the short ccw arc is (3,-1)");
  // G3 with R < 0: the long arc with the centre below the chord: (3,-4), sweep 2 pi - short; halfway (3, -4 - 5) = (3,-9).
  m = Run("G3 X6 Y0 R-5 F60\n", &ok, &err);
  Check(ok && m.size() == 1 && NearV(m[0].center, 3, -4, 0) && Near(m[0].sweep, 2 * kPi - short_sweep, 1e-9) && NearV(m[0].via, 3, -9, 0), "gcode R: G3 R-5: the long arc, centre (3,-4), halfway (3,-9)");
  // G2 (cw) R > 0: short arc with the centre below: (3,-4), sweep -short, halfway (3, -4 + 5) = (3,1).
  m = Run("G2 X6 Y0 R5 F60\n", &ok, &err);
  Check(ok && m.size() == 1 && NearV(m[0].center, 3, -4, 0) && Near(m[0].sweep, -short_sweep, 1e-9) && NearV(m[0].via, 3, 1, 0), "gcode R: G2 R5: short clockwise arc, centre (3,-4), halfway (3,1)");
  // G2 R < 0: long arc, centre above (3,4), sweep -(2 pi - short), halfway (3, 9).
  m = Run("G2 X6 Y0 R-5 F60\n", &ok, &err);
  Check(ok && m.size() == 1 && NearV(m[0].center, 3, 4, 0) && Near(m[0].sweep, -(2 * kPi - short_sweep), 1e-9) && NearV(m[0].via, 3, 9, 0), "gcode R: G2 R-5: long clockwise arc, centre (3,4), halfway (3,9)");
  // Semicircle: chord (0,0)-(10,0), R = 5: centre (5,0). G2: halfway (5,5); G3: halfway (5,-5).
  m = Run("G2 X10 Y0 R5 F60\nG3 X0 Y0 R5\n", &ok, &err);
  Check(ok && m.size() == 2 && NearV(m[0].center, 5, 0, 0) && Near(m[0].sweep, -kPi) && NearV(m[0].via, 5, 5, 0), "gcode R: a semicircle G2: halfway (5,5)");
  Check(ok && m.size() == 2 && NearV(m[1].center, 5, 0, 0) && Near(m[1].sweep, kPi) && NearV(m[1].via, 5, 5, 0), "gcode R: the semicircle back with G3 is halfway at (5,5) again");
  // Quarter circle by R from (50,0) to (0,50) (G3, R50): centre (0,0).
  m = Run("G0 X50 Y0\nG3 X0 Y50 R50 F60\n", &ok, &err);
  Check(ok && m.size() == 2 && NearV(m[1].center, 0, 0, 0, 1e-9) && Near(m[1].sweep, kPi / 2, 1e-12) && Near(m[1].radius, 50), "gcode R: G3 R50 from (50,0) to (0,50) is the quarter circle about the origin");
  // Radius shortfall, R = 5 (diameter 10): half the chord may exceed R by at most the 0.01 tolerance (then the centre is put on the chord); more is refused.
  m = Run("G3 X10.005 Y0 R5 F60\n", &ok, &err);
  Check(ok && m.size() == 1 && NearV(m[0].center, 5.0025, 0, 0, 1e-9), "gcode R: a chord 0.005 mm longer than 2R (half chord 0.0025 over R) is accepted and gets its centre on the chord");
  Check(Fails("G3 X10.04 Y0 R5 F60\n", "line 1:"), "gcode R: a chord 0.04 mm longer than 2R (half chord 0.02 over R) is refused");
  Check(Fails("G3 X10.04 Y0 R-5 F60\n", "line 1:"), "gcode R: also for a negative R");
  // Refusals specific to the arc forms.
  Check(Fails("G0 X5 Y5\nG3 X5 Y5 R5 F60\n", "line 2:"), "gcode R: an arc by R whose end equals its start is refused");
  Check(Fails("G3 X5 Y0 I-1 R5 F60\n", "line 1:", {}, "not both"), "gcode R: offsets together with R are refused, saying so");
  Check(Fails("G3 X5 Y0 F60\n", "line 1:", {}, "needs centre offsets or R"), "gcode R: an arc without offsets or R is refused, saying so");
  Check(Fails("G17\nG3 X5 Y0 I-1 K1 F60\n", "line 2:"), "gcode R: a non-zero offset along the plane normal (K in G17) is refused");
  Check(Fails("G18\nG3 X5 Z0 I-1 J1 F60\n", "line 2:"), "gcode R: a non-zero J in G18 is refused");
  Check(Fails("G19\nG3 Y5 Z0 I1 J-1 F60\n", "line 2:"), "gcode R: a non-zero I in G19 is refused");
  Check(Fails("G3 X5 Y0 I0 J0 F60\n", "line 1:"), "gcode R: offsets that put the centre on the start point (radius 0) are refused");
  // Control: the same chord with a reachable R succeeds (the refusals above come from the named fault).
  m = Run("G3 X5 Y0 R5 F60\n", &ok, &err);
  Check(ok && m.size() == 1, "gcode R: control: R5 over the chord of length 5 works");
}

D8_EXTRA_TEST(Sq23InteropGcodeOrientationAndRefusals) {
  using d8test::Check;
  bool ok = false;
  std::string err;
  auto mat = [](const std::array<double, 9>& r, std::initializer_list<double> e) {
    size_t i = 0;
    for (double v : e)
      if (!Near(r[i++], v, 1e-12)) return false;
    return true;
  };
  // g4: default: columns x=(1,0,0), y=(0,-1,0), z=(0,0,-1): row-major {1,0,0, 0,-1,0, 0,0,-1}.
  std::vector<RobotMotion> m = Run("G0 X1\n", &ok, &err);
  Check(ok && m.size() == 1 && mat(m[0].orientation, {1, 0, 0, 0, -1, 0, 0, 0, -1}), "gcode orientation: default, the tool points down (-Z)");
  m = Run("G0 X1 A90\n", &ok, &err);
  Check(ok && m.size() == 1 && mat(m[0].orientation, {1, 0, 0, 0, 0, 1, 0, -1, 0}), "gcode orientation: A90 tilts the tool to point along +Y");
  m = Run("G0 X1 B90\n", &ok, &err);
  Check(ok && m.size() == 1 && mat(m[0].orientation, {0, 0, -1, 0, -1, 0, -1, 0, 0}), "gcode orientation: B90 tilts the tool to point along -X");
  m = Run("G0 X1 C90\n", &ok, &err);
  Check(ok && m.size() == 1 && mat(m[0].orientation, {0, 1, 0, 1, 0, 0, 0, 0, -1}), "gcode orientation: C90 turns the tool about its pointing axis");
  m = Run("G0 X1 A90 C90\n", &ok, &err);
  Check(ok && m.size() == 1 && mat(m[0].orientation, {0, 0, -1, 1, 0, 0, 0, -1, 0}), "gcode orientation: A90 then C90 about the fixed Z (Rz Ry Rx order) points the tool along -X");
  // Motion mode is modal: a block with only axis words repeats the last mode, rapid, line or arc.
  m = Run("G0 X1\nY2\nG1 X5 Y0 F60\nG3 X0 Y5 I-5 J0 F60\nX-5 Y0 I0 J-5\n", &ok, &err);
  Check(ok && m.size() == 5 && m[1].rapid && NearV(m[1].end, 1, 2, 0) && !m[2].rapid && m[2].kind == RobotMotion::Kind::Linear, "gcode orientation: a bare Y2 after G0 is another rapid");
  Check(ok && m.size() == 5 && m[3].kind == RobotMotion::Kind::Arc && m[4].kind == RobotMotion::Kind::Arc && Near(m[4].sweep, kPi / 2) && NearV(m[4].center, 0, 0, 0), "gcode orientation: a bare X-5 Y0 I0 J-5 after G3 is another counter-clockwise arc");
  // Modal: the rotary values stay for later blocks, also arcs; a rotary-only block moves nothing.
  m = Run("A90\nG0 X1\nG1 X2 F60\nG3 X2 Y1 I0 J0.5\nA0\nG0 X0\n", &ok, &err);
  Check(ok && m.size() == 4 && mat(m[0].orientation, {1, 0, 0, 0, 0, 1, 0, -1, 0}) && mat(m[1].orientation, {1, 0, 0, 0, 0, 1, 0, -1, 0}) && mat(m[2].orientation, {1, 0, 0, 0, 0, 1, 0, -1, 0}) &&
                           mat(m[3].orientation, {1, 0, 0, 0, -1, 0, 0, 0, -1}),
        "gcode orientation: A is modal, a rotary-only block moves nothing, A0 restores the default");
  // Arbitrary angles: independent rotation of the pointing axis and of the x axis; the matrix is orthonormal with determinant +1.
  const double angs[4][3] = {{30, -20, 75}, {-45, 60, 10}, {12.5, 0, -170}, {0, 89, 5}};
  bool all = true;
  for (const auto& g : angs) {
    char buf[160];
    std::snprintf(buf, sizeof buf, "G0 X1 A%g B%g C%g\n", g[0], g[1], g[2]);
    m = Run(buf, &ok, &err);
    if (!ok || m.size() != 1) { all = false; continue; }
    const auto& R = m[0].orientation;
    const auto rot = [&](std::array<double, 3> v) { return RotZ(RotY(RotX(v, g[0]), g[1]), g[2]); };
    const auto zz = rot({0, 0, -1}), xx = rot({1, 0, 0}), yy = rot({0, -1, 0});
    for (int i = 0; i < 3; ++i) {
      if (!Near(R[static_cast<size_t>(i * 3 + 2)], zz[static_cast<size_t>(i)], 1e-12)) all = false;
      if (!Near(R[static_cast<size_t>(i * 3 + 0)], xx[static_cast<size_t>(i)], 1e-12)) all = false;
      if (!Near(R[static_cast<size_t>(i * 3 + 1)], yy[static_cast<size_t>(i)], 1e-12)) all = false;
    }
    const double det = R[0] * (R[4] * R[8] - R[5] * R[7]) - R[1] * (R[3] * R[8] - R[5] * R[6]) + R[2] * (R[3] * R[7] - R[4] * R[6]);
    if (!Near(det, 1.0, 1e-12)) all = false;
  }
  Check(all, "gcode orientation: for four arbitrary angle sets the columns equal the independently rotated axes and the determinant is +1");
  // g5: refusals with the line number; the motions argument is left alone.
  Check(Fails("G1 X1\n", "line 1:"), "gcode refuse: a cutting move before any feed is refused at line 1");
  Check(Fails("G21\nG0 X1\nG1 X2\n", "line 3:"), "gcode refuse: a G0 is fine without a feed, the G1 at line 3 is refused");
  Check(Fails("G1 X1 F0\n", "line 1:", {}, "must be positive") && Fails("G1 X1 F-5\n", "line 1:", {}, "must be positive") && Fails("F0\n", "line 1:", {}, "must be positive"), "gcode refuse: a zero or negative feed is refused as soon as it is read, even without a move");
  Check(Fails("G0 X1\nG41 X2\n", "line 2:"), "gcode refuse: G41 (cutter compensation) is not supported");
  Check(Fails("G0 X1\n\nG4 P1\n", "line 3:") && Fails("G1.5 X1 F1\n", "line 1:"), "gcode refuse: G4 and G1.5 are not supported");
  Check(Fails("G0 X1 Q5\n", "line 1:") && Fails("G0 X1 H5\n", "line 1:"), "gcode refuse: an unknown letter is refused");
  Check(Fails("X5\n", "line 1:"), "gcode refuse: axis words without any motion mode are refused");
  Check(Fails("G0 X\n", "line 1:") && Fails("G0 X-\n", "line 1:") && Fails("G0 X.\n", "line 1:"), "gcode refuse: a letter without a number is refused");
  Check(Fails("G0 X1 (never closed\n", "line 1:"), "gcode refuse: an unclosed comment is refused");
  Check(Fails("G0 X1 $\n", "line 1:"), "gcode refuse: a stray character is refused");
  Check(Fails("G0 X1.2.3\n", "line 1:"), "gcode refuse: a malformed number is refused");
  // Control: the same text without the fault works; M, S, T, N are read and ignored.
  m = Run("N5 G0 X1 M3 S500 T2\nG1 X2 F60 M8\n", &ok, &err);
  Check(ok && m.size() == 2 && err.empty(), "gcode refuse: control: M, S, T and N words are ignored");
  // A failing program leaves the earlier result alone but reports; a succeeding one replaces it.
  std::vector<RobotMotion> keep(3);
  GcodeOptions o;
  Check(GcodeToMotions("G0 X1\n", o, keep) && keep.size() == 1, "gcode refuse: a successful run replaces the motions");
}
