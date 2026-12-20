// SQ11 drafting: angle input, dragging and rotating (include/dino8/kernel/cad2d_sq11_geom.h), rotating the coordinate system about an axis, and the LWEIGHT command
// line (include/dino8/kernel/cad2d_sq11_plot.h). Expected values come from unit conversions (360 degrees = 400 grads = 2 pi radians), compass geometry, the right-hand
// rule and the published list of standard lineweights, worked out in the comment above each test.
#include <cmath>
#include <limits>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_geom.h"
#include "dino8/kernel/cad2d_sq11_plot.h"
#include "sq9_drafting_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq11;
using sq9::Near;

const double kPiV = 3.14159265358979323846;
double Deg(double d) { return d * kPiV / 180.0; }
bool Typed(const std::string& s, const DrawingUnits& u, double want_rad) {
  double got = 0;
  return ParseAngleInput(s, u, got) && Near(got, want_rad, 1e-12);
}
bool NearV(V3 a, V3 b, double tol = 1e-12) { return Near(a.x, b.x, tol) && Near(a.y, b.y, tol) && Near(a.z, b.z, tol); }

// D8-AUTOCAD-SPLIT-0042 (remainder of ROTATE: "Untested: radians/grads/bearings, dragging, base-angle direction setting"):
// 360 degrees = 400 grads = 2 pi radians. With the default units (degrees, base direction east, counter-clockwise):
//   "45" "45d" = 45 degrees; "-30" = -30; "100g" = 90 degrees; "1.5r" = 1.5 radians; "45d30'" = 45.5; "45d30'15\"" = 45 + 30/60 + 15/3600 = 45.504166667; "-45d30'" = -45.5.
//   A plain number follows AUNITS: with grads (2) "100" is 90 degrees, with radians (3) "1.5" is 1.5 radians; a suffix always wins ("90d" is 90 degrees under radians).
//   Bearings: N a E is 90 - a, N a W is 90 + a, S a W is 270 - a, S a E is 270 + a degrees counter-clockwise from east: N45dE 45, N30dW 120, S30dW 240, S45dE 315,
//   N90dE 0, N45d30'E 44.5, N45E (no d) 45, any case, spaces ignored.
//   Base direction and sense: the angle is added to ANGBASE counter-clockwise (ANGDIR 0) or subtracted (1): ANGBASE 90 degrees: "30" = 120 (ccw), 60 (cw); "0" = 90 either way;
//   "90" cw = 0. A bearing is turned into its angle from east first and then treated the same way: N30dW is 120, so with ANGBASE 90 counter-clockwise 210, clockwise 90 - 120 = -30.
//   Refused: "", "abc", "45x", "45dd", "N91dE", "N45d", "N45dX", "45dE", "N-5dE", "45d30", "45d30'x", "S", "NE", "1.5rr", "45d 30' 15\" x".
//   Round trip with the displayed form: formatting an angle with the same units and typing the text back gives the same direction (decimal, DMS, grads, radians, bearing; with
//   ANGBASE 90 degrees clockwise too).
// Dragging: the direction of the cursor from the base point: (1,1) -> (2,2) 45 degrees; (0,0) -> (-1,0) 180; (0,0) -> (0,-3) -90; a cursor on the base 0. The prompt shows it in the
//   drawing's units: default "45" for the first; with ANGBASE 90 ccw a cursor to the east shows 270; with ANGBASE 90 clockwise a cursor to the north shows "0" and to the east "90".
// Rotating: (2,0) about (1,0) by 90 degrees is (1,1) whether typed "90", "100g" or "1.5707963267948966r"; {(1,0),(0,1)} by 90 about the origin is {(0,1),(-1,0)}; with copy the original
//   comes first; ANGBASE 90 clockwise "30" turns (1,0) about the origin to (cos 60, sin 60) = (0.5, 0.8660254037844386). A reference rotation is new - reference: 30 -> 90 is 60, 45 -> -45 is -90.
D8_EXTRA_TEST(Sq11DraftingAngleInputAndRotate) {
  DrawingUnits u;
  d8test::Check(Typed("45", u, Deg(45)) && Typed("45d", u, Deg(45)) && Typed("-30", u, Deg(-30)) && Typed("0", u, 0.0), "degrees");
  d8test::Check(Typed("100g", u, Deg(90)) && Typed("400g", u, Deg(360)) && Typed("-50G", u, Deg(-45)), "grads");
  d8test::Check(Typed("1.5r", u, 1.5) && Typed("1.5R", u, 1.5) && Typed("3.141592653589793r", u, kPiV), "radians");
  d8test::Check(Typed("-45d30'15\"", u, Deg(-(45 + 30.0 / 60 + 15.0 / 3600))) && Typed("-0d0'30\"", u, Deg(-30.0 / 3600)) && Typed("-12d30'", u, Deg(-12.5)) && Typed("-0d30'", u, Deg(-0.5)), "negative degrees minutes seconds: all three parts carry the sign");
  d8test::Check(Typed("45d30'", u, Deg(45.5)) && Typed("45d30'15\"", u, Deg(45 + 30.0 / 60 + 15.0 / 3600)) && Typed("-45d30'", u, Deg(-45.5)) && Typed("0d30'", u, Deg(0.5)) && Typed("12d0'30.5\"", u, Deg(12 + 30.5 / 3600)), "degrees minutes seconds");
  DrawingUnits g = u;
  g.aunits = 2;
  d8test::Check(Typed("100", g, Deg(90)) && Typed("45d", g, Deg(45)) && Typed("1r", g, 1.0), "plain number in grads, suffix wins");
  DrawingUnits r = u;
  r.aunits = 3;
  d8test::Check(Typed("1.5", r, 1.5) && Typed("90d", r, Deg(90)) && Typed("100g", r, Deg(90)), "plain number in radians, suffix wins");
  DrawingUnits sv_u = u;
  sv_u.aunits = 4;
  d8test::Check(Typed("45", sv_u, Deg(45)), "plain number with surveyor units is degrees");
  d8test::Check(Typed("N45dE", u, Deg(45)) && Typed("N30dW", u, Deg(120)) && Typed("S30dW", u, Deg(240)) && Typed("S45dE", u, Deg(315)) && Typed("N90dE", u, 0.0), "bearings");
  d8test::Check(Typed("N45d30'E", u, Deg(44.5)) && Typed("n45de", u, Deg(45)) && Typed("N 45 d E", u, Deg(45)) && Typed("N45E", u, Deg(45)) && Typed("S0dE", u, Deg(270)) && Typed("S90dW", u, Deg(180)), "bearing forms");
  DrawingUnits b = u;
  b.angbase = Deg(90);
  d8test::Check(Typed("30", b, Deg(120)) && Typed("0", b, Deg(90)), "ANGBASE 90 counter-clockwise");
  b.angdir = 1;
  d8test::Check(Typed("30", b, Deg(60)) && Typed("0", b, Deg(90)) && Typed("90", b, 0.0) && Typed("100g", b, 0.0), "ANGBASE 90 clockwise");
  d8test::Check(Typed("N30dW", b, Deg(-30)) && Typed("S30dW", b, Deg(90 - 240)), "a bearing under ANGBASE 90 clockwise");
  b.angdir = 0;
  d8test::Check(Typed("N30dW", b, Deg(210)), "a bearing under ANGBASE 90 counter-clockwise");
  b.angdir = 1;
  const char* bad[] = {"", "abc", "45x", "45dd", "N91dE", "N45d", "N45dX", "45dE", "N-5dE", "45d30", "45d30'x", "S", "NE", "1.5rr", "45d 30' 15\" x", "d", "N45d30'15E", " "};
  for (const char* t : bad) {
    double v = 123;
    d8test::Check(!ParseAngleInput(t, u, v) && v == 123, (std::string("refused: '") + t + "'").c_str());
  }
  // the displayed form types back to the same direction
  const double dirs[] = {Deg(10), Deg(45.5), Deg(100), Deg(180), Deg(222.25), Deg(300)};
  for (int unit = 0; unit < 5; ++unit) {
    for (int dir = 0; dir < 2; ++dir) {
      DrawingUnits f = u;
      f.aunits = unit;
      f.auprec = 6;
      if (dir == 1) { f.angbase = Deg(90); f.angdir = 1; }
      for (double a : dirs) {
        if (unit == 4) {  // exact axes are written as one letter, which is not a bearing entry
          const double q = std::fmod(std::fabs(a - f.angbase), kPiV / 2);
          if (q < 1e-9 || q > kPiV / 2 - 1e-9) continue;
        }
        double back = 0;
        const std::string text = FormatAngle(a, f);
        double diff = ParseAngleInput(text, f, back) ? std::fmod(back - a, 2 * kPiV) : 99.0;
        if (diff > kPiV) diff -= 2 * kPiV;
        if (diff < -kPiV) diff += 2 * kPiV;
        d8test::Check(std::fabs(diff) < 1e-6, ("round trip of '" + text + "' (units " + std::to_string(unit) + ", direction " + std::to_string(dir) + ")").c_str());
      }
    }
  }
  d8test::Check(Near(DragAngle({1, 1}, {2, 2}), Deg(45)) && Near(DragAngle({0, 0}, {-1, 0}), kPiV) && Near(DragAngle({0, 0}, {0, -3}), -kPiV / 2) && DragAngle({2, 3}, {2, 3}) == 0.0, "dragged direction");
  DrawingUnits p = u;
  p.auprec = 0;
  d8test::Check(FormatAngle(DragAngle({1, 1}, {2, 2}), p) == "45", "the prompt shows 45 for a drag to the north-east");
  p.angbase = Deg(90);
  d8test::Check(FormatAngle(DragAngle({0, 0}, {5, 0}), p) == "270", "ANGBASE 90 counter-clockwise: east shows 270");
  p.angdir = 1;
  d8test::Check(FormatAngle(DragAngle({0, 0}, {0, 5}), p) == "0" && FormatAngle(DragAngle({0, 0}, {5, 0}), p) == "90", "ANGBASE 90 clockwise: north shows 0, east 90");
  std::vector<std::vector<P2>> out = RotatePoints({{2, 0}}, {1, 0}, Deg(90), false);
  d8test::Check(out.size() == 1 && out[0].size() == 1 && Near(out[0][0].x, 1) && Near(out[0][0].y, 1), "(2,0) about (1,0) by 90 degrees");
  double a = 0;
  for (const char* t : {"90", "100g", "1.5707963267948966r"}) {
    ParseAngleInput(t, u, a);
    out = RotatePoints({{2, 0}}, {1, 0}, a, false);
    d8test::Check(Near(out[0][0].x, 1, 1e-12) && Near(out[0][0].y, 1, 1e-12), (std::string("typed ") + t + " turns (2,0) to (1,1)").c_str());
  }
  // (3,4) about (1,2) by 60 degrees (typed "60"): the offset (2,2) has length 2 sqrt 2 and direction 45, after the turn direction 105: 2 sqrt 2 (cos 105, sin 105) = (-0.7320508075688772, 2.732050807568877),
  // so the point goes to (0.2679491924311228, 4.732050807568877); the same turn typed in grads "66.66666666666667g" gives the same point.
  ParseAngleInput("60", u, a);
  out = RotatePoints({{3, 4}}, {1, 2}, a, false);
  d8test::Check(Near(out[0][0].x, 0.2679491924311228, 1e-12) && Near(out[0][0].y, 4.732050807568877, 1e-12), "(3,4) about (1,2) by 60 degrees");
  out = RotatePoints({{1, 0}, {0, 1}}, {0, 0}, Deg(90), false);
  d8test::Check(out.size() == 1 && out[0].size() == 2 && Near(out[0][0].x, 0) && Near(out[0][0].y, 1) && Near(out[0][1].x, -1) && Near(out[0][1].y, 0), "two points by 90 about the origin");
  out = RotatePoints({{1, 0}, {0, 1}}, {0, 0}, Deg(90), true);
  d8test::Check(out.size() == 2 && Near(out[0][0].x, 1) && Near(out[0][0].y, 0) && Near(out[0][1].x, 0) && Near(out[0][1].y, 1) && Near(out[1][0].x, 0) && Near(out[1][1].x, -1), "with copy the original is kept");
  ParseAngleInput("30", b, a);
  out = RotatePoints({{1, 0}}, {0, 0}, a, false);
  d8test::Check(Near(out[0][0].x, 0.5, 1e-12) && Near(out[0][0].y, 0.8660254037844386, 1e-12), "ANGBASE 90 clockwise, typed 30: a turn of 60 degrees");
  out = RotatePoints({{1, 0}}, {0, 0}, -Deg(90), false);
  d8test::Check(Near(out[0][0].x, 0, 1e-12) && Near(out[0][0].y, -1, 1e-12), "a negative angle turns clockwise");
  d8test::Check(Near(ReferenceRotation(30, 90), 60) && Near(ReferenceRotation(45, -45), -90) && Near(ReferenceRotation(10, 10), 0), "reference rotation");
}

// D8-AUTOCAD-CENSUS-0582: "Dino 8 provides the UCSAXISANG system variable, which holds or controls: default angle for rotating UCS about an axis."
// UCSAXISANG starts at 90 (degrees; any real is accepted). Rotating the world UCS about its X axis by that default: y becomes (0,0,1), z becomes (0,-1,0); about Y: z -> (1,0,0), x -> (0,0,-1);
// about Z: x -> (0,1,0), y -> (-1,0,0) (the right-hand rule). Turning about Z and then about the new X: x (0,1,0), y (0,0,1), z (1,0,0) (a valid right-handed frame). With UCSAXISANG 45 about Z:
// x = (cos 45, sin 45, 0), y = (-sin 45, cos 45, 0). An explicit angle replaces the default: -90 about X gives y = (0,0,-1), z = (0,1,0). An axis other than X, Y, Z (any case for these) refuses and
// leaves the system as it was. The origin never moves.
D8_EXTRA_TEST(Sq11DraftingUcsAxisAngle) {
  sq9::ExpectDefault("UCSAXISANG", 90, 90);
  sv::Store s(false);
  const double nan = std::nan("");
  Ucs u;
  u.origin = {5, 6, 7};
  d8test::Check(RotateUcs(s, u, 'X', nan) && NearV(u.x, {1, 0, 0}) && NearV(u.y, {0, 0, 1}) && NearV(u.z, {0, -1, 0}) && NearV(u.origin, {5, 6, 7}), "about X by the default 90");
  u = Ucs();
  d8test::Check(RotateUcs(s, u, 'y', nan) && NearV(u.z, {1, 0, 0}) && NearV(u.x, {0, 0, -1}) && NearV(u.y, {0, 1, 0}), "about Y by the default 90");
  u = Ucs();
  d8test::Check(RotateUcs(s, u, 'Z', nan) && NearV(u.x, {0, 1, 0}) && NearV(u.y, {-1, 0, 0}) && NearV(u.z, {0, 0, 1}), "about Z by the default 90");
  d8test::Check(RotateUcs(s, u, 'X', nan) && NearV(u.x, {0, 1, 0}) && NearV(u.y, {0, 0, 1}) && NearV(u.z, {1, 0, 0}) && UcsValid(u), "Z then the new X");
  d8test::Check(s.SetNumber("UCSAXISANG", 45) == sv::Res::Ok, "UCSAXISANG 45");
  u = Ucs();
  d8test::Check(RotateUcs(s, u, 'Z', nan) && NearV(u.x, {std::cos(Deg(45)), std::sin(Deg(45)), 0}) && NearV(u.y, {-std::sin(Deg(45)), std::cos(Deg(45)), 0}), "about Z by 45");
  u = Ucs();
  d8test::Check(RotateUcs(s, u, 'X', -90) && NearV(u.y, {0, 0, -1}) && NearV(u.z, {0, 1, 0}), "an explicit -90 replaces the default");
  const Ucs keep = u;
  d8test::Check(!RotateUcs(s, u, 'W', 90) && NearV(u.x, keep.x) && NearV(u.y, keep.y) && NearV(u.z, keep.z), "axis W refused");
  d8test::Check(!RotateUcs(s, u, 'X', std::numeric_limits<double>::infinity()) && NearV(u.x, keep.x) && NearV(u.y, keep.y) && NearV(u.z, keep.z), "an infinite angle is refused and the system stays");
  d8test::Check(s.SetNumber("UCSAXISANG", 720) == sv::Res::Ok && Near(s.Num("UCSAXISANG"), 720), "any real is accepted");
}

// D8-AUTOCAD-LAYER-0050: "The program must provide a command-line lineweight command that sets the current default lineweight (nearest valid value, with BYLAYER,
// BYBLOCK and DEFAULT), lists valid values, and controls lineweight units and display."
// The 24 standard weights in hundredths of a millimetre: 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211.
// The current lineweight (CELWEIGHT) starts at -1. BYBLOCK -2, BYLAYER -1, DEFAULT -3, each also cut to three letters in any case; "BY" and "DEFAULTS" are not words of the command.
// A width in millimetres (LWUNITS 1) x 100 gives hundredths and the nearest standard weight: 0.27 -> 27 -> 25 (distance 2 against 3); 0.28 -> 30; 0.2749 -> 25; 0.2751 -> 30; 0.01 -> 0; 0.03 -> 5
// (distance 2 against 3); 1.1 -> 106 (distance 4 against 10); 1.9 -> 200 (10 against 32); 2.11 -> 211; 0 -> 0. Refused (CELWEIGHT unchanged): 2.12, -0.1, abc, an empty entry, two numbers.
// In inches (UNITS IN, LWUNITS 0): x 25.4 x 100: 0.01 in = 25.4 -> 25; 0.02 -> 50.8 -> 50; 0.004 -> 10.16 -> 9; 0.083 -> 210.82 -> 211; 0.09 in = 228.6 is above 2.11 mm: refused.
// "?" lists the 24 weights smallest first in the current units: millimetres "0.00 mm", "0.05 mm", ..., "1.00 mm" (index 17), ..., "2.11 mm"; inches value/25.4 with three decimals: "0.000\"", "0.002\"" (0.05/25.4 =
// 0.00197), "0.010\"" (0.25/25.4), "0.083\"" (2.11/25.4 = 0.08307). UNITS MM and UNITS IN set LWUNITS to 1 and 0 (UNITS FOO is refused); DISPLAY ON and OFF set LWDISPLAY (DISPLAY MAYBE refused).
D8_EXTRA_TEST(Sq11DraftingLweightCommand) {
  sv::Store s(false);
  LineweightSettings lw;
  d8test::Check(Near(s.Num("CELWEIGHT"), -1) && lw.lwunits == 1 && !lw.lwdisplay, "start: CELWEIGHT -1, millimetres, display off");
  auto set = [&](const char* text) { return LweightCommand(s, lw, text).ok; };
  d8test::Check(set("BYBLOCK") && Near(s.Num("CELWEIGHT"), -2), "BYBLOCK");
  d8test::Check(set("BYLAYER") && Near(s.Num("CELWEIGHT"), -1), "BYLAYER");
  d8test::Check(set("DEFAULT") && Near(s.Num("CELWEIGHT"), -3), "DEFAULT");
  d8test::Check(set("byb") && Near(s.Num("CELWEIGHT"), -2) && set("BYL") && Near(s.Num("CELWEIGHT"), -1) && set("def") && Near(s.Num("CELWEIGHT"), -3), "cut to three letters, any case");
  d8test::Check(!set("BY") && !set("DEFAULTS") && !set("BYLAYERS") && Near(s.Num("CELWEIGHT"), -3), "BY, DEFAULTS and BYLAYERS are refused");
  struct Case { const char* in; int want; };
  const Case mm[] = {{"0.27", 25}, {"0.28", 30}, {"0.2749", 25}, {"0.2751", 30}, {"0.01", 0}, {"0.03", 5}, {"1.1", 106}, {"1.9", 200}, {"2.11", 211}, {"0", 0}, {"0.25", 25}, {"0.5", 50}, {"1.58", 158}, {"0.53", 53}};
  for (const Case& c : mm) d8test::Check(set(c.in) && Near(s.Num("CELWEIGHT"), c.want), (std::string("millimetres ") + c.in + " -> " + std::to_string(c.want)).c_str());
  d8test::Check(set("0.25") && Near(s.Num("CELWEIGHT"), 25), "back to 25");
  for (const char* b : {"2.12", "-0.1", "abc", "", "0.25 0.3", "3"}) d8test::Check(!set(b) && Near(s.Num("CELWEIGHT"), 25), (std::string("refused, value kept: '") + b + "'").c_str());
  d8test::Check(set("UNITS IN") && lw.lwunits == 0 && set("units mm") && lw.lwunits == 1 && set("UNITS IN") && lw.lwunits == 0, "UNITS IN and MM");
  d8test::Check(!set("UNITS FOO") && lw.lwunits == 0 && !set("UNITS") && !set("UNITS IN MM"), "UNITS FOO refused");
  const Case in[] = {{"0.01", 25}, {"0.02", 50}, {"0.004", 9}, {"0.083", 211}};
  for (const Case& c : in) d8test::Check(set(c.in) && Near(s.Num("CELWEIGHT"), c.want), (std::string("inches ") + c.in + " -> " + std::to_string(c.want)).c_str());
  d8test::Check(!set("0.09") && Near(s.Num("CELWEIGHT"), 211), "0.09 in is above 2.11 mm: refused");
  const int standard[24] = {0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211};
  LweightResult l = LweightCommand(s, lw, "?");
  d8test::Check(l.ok && l.list.size() == 24 && l.list[0] == "0.000\"" && l.list[1] == "0.002\"" && l.list[7] == "0.010\"" && l.list[23] == "0.083\"", "the list in inches");
  bool all_in = l.list.size() == 24;
  for (size_t i = 0; all_in && i < 24; ++i) {
    char b[48];
    std::snprintf(b, sizeof b, "%.3f\"", standard[i] / 100.0 / 25.4);
    all_in = l.list[i] == b;
  }
  d8test::Check(all_in, "every inch entry is weight / 25.4");
  d8test::Check(set("UNITS MM"), "millimetres again");
  l = LweightCommand(s, lw, "?");
  bool all_mm = l.ok && l.list.size() == 24;
  for (size_t i = 0; all_mm && i < 24; ++i) {
    char b[48];
    std::snprintf(b, sizeof b, "%.2f mm", standard[i] / 100.0);
    all_mm = l.list[i] == b;
  }
  d8test::Check(all_mm && l.list[0] == "0.00 mm" && l.list[1] == "0.05 mm" && l.list[17] == "1.00 mm" && l.list[23] == "2.11 mm", "the list in millimetres, smallest first");
  d8test::Check(Near(s.Num("CELWEIGHT"), 211), "listing does not change the current weight");
  d8test::Check(set("DISPLAY ON") && lw.lwdisplay && set("display off") && !lw.lwdisplay && !set("DISPLAY MAYBE") && !lw.lwdisplay && !set("DISPLAY") && !lw.lwdisplay, "display on, off, refused");
  d8test::Check(!LweightCommand(s, lw, "? ?").ok && LweightCommand(s, lw, "").list.empty(), "extra words and empty entry");
  // Spaces before, between and after the words do not matter.
  d8test::Check(set("  BYLAYER  ") && Near(s.Num("CELWEIGHT"), -1) && set(" 0.25 ") && Near(s.Num("CELWEIGHT"), 25) && set("UNITS    IN  ") && lw.lwunits == 0 && set("  display   on ") && lw.lwdisplay &&
                    set("\tUNITS\tMM\t") && lw.lwunits == 1,
                "blanks and tabs around and between the words");
}

}  // namespace
