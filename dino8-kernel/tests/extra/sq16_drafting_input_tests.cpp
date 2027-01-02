// SQ16 drafting: typed polar points, polar tracking (POLARANG), and the object-snap options OSOPTIONS and OSNAPNODELEGACY (include/dino8/kernel/cad2d_sq16_input.h,
// cad2d_sysvars.h). Every expected value is worked out on paper in the comment above its test from plain trigonometry or the rule of the variable; none is read back from the code
// under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq16_input.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using namespace dino8::kernel::cad2d::sq16;

const double kPi = 3.14159265358979323846;
bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }

bool Polar(const std::string& text, P2 last, const c2::DrawingUnits& u, double ex, double ey) {
  P2 o{-777, -777};
  return ParsePolarEntry(text, last, u, o) && Near(o.x, ex) && Near(o.y, ey);
}
bool PolarRefused(const std::string& text, const c2::DrawingUnits& u = c2::DrawingUnits()) {
  P2 o{-777, -777};
  return !ParsePolarEntry(text, {1, 1}, u, o) && Near(o.x, -777) && Near(o.y, -777);
}

// D8-AUTOCAD-CENSUS-1350: "Dino 8 provides the Polar coordinates drafting aid: typed distance<angle."
// A point typed as distance<angle is at that distance from the origin in the direction of the angle, counter-clockwise from the X axis; with a leading @ the base is the last point instead. By hand, with the
// default units (degrees, angle zero along X, counter-clockwise): 5<0 is (5,0); 5<90 is (0,5); 10<30 is (10 cos 30, 10 sin 30) = (8.660254037844386, 5); 10<180 is (-10,0); 10<270 and 10<-90 are (0,-10);
// 10<45 is (7.0710678118654755, 7.0710678118654755); 2.5<60 is (1.25, 2.1650635094610964); 0<77 is the base point (0,0); -5<0 is (-5,0) and -10<30 is (-8.660254037844386, -5) (a negative distance goes the
// opposite way). With @ and the last point (1,1): @5<90 is (1,6); with the last point (-3,2): @5<0 is (2,2); with (10,10): @3<180 is (7,10); without @ the last point does not matter: 5<0 is (5,0).
// Blanks round the parts are allowed: " @ 5 < 30 " with the last point (0,0) is (4.330127018922193, 2.5). The units of the drawing apply to the angle: in radians (AUNITS 3) 2<1.5707963267948966 is (0,2) and a
// suffix d picks degrees (3<90d is (0,3)); in grads (AUNITS 2) 4<100 is (0,4); with angle zero toward +Y (ANGBASE 90 degrees) 5<0 is (0,5) and 5<90 is (-5,0); clockwise (ANGDIR 1) 5<90 is (0,-5); both together
// 5<90 is (5,0). A bearing is an angle: 10<N45E is (7.0710678118654755, 7.0710678118654755). Refused, leaving the result alone: an empty text, 5, 5<, <30, @<30, @5, 5<30<10, x<30, 5<abc, 5 30, 5<30 deg,
// nan<30 and a distance of 1e999.
D8_EXTRA_TEST(Sq16PolarCoordinateEntry) {
  const c2::DrawingUnits def;
  const double h = 0.5 * std::sqrt(3.0), q = std::sqrt(0.5);
  d8test::Check(Polar("5<0", {1, 1}, def, 5, 0) && Polar("5<90", {1, 1}, def, 0, 5) && Polar("10<30", {1, 1}, def, 10 * h, 5) && Polar("10<180", {1, 1}, def, -10, 0) && Polar("10<270", {1, 1}, def, 0, -10) &&
                    Polar("10<-90", {1, 1}, def, 0, -10) && Polar("10<45", {1, 1}, def, 10 * q, 10 * q) && Polar("2.5<60", {1, 1}, def, 1.25, 2.5 * h) && Polar("0<77", {1, 1}, def, 0, 0),
                "absolute polar points: 5<0, 5<90, 10<30, 10<180, 10<270, 10<-90, 10<45, 2.5<60, 0<77");
  d8test::Check(Polar("-5<0", {1, 1}, def, -5, 0) && Polar("-10<30", {1, 1}, def, -10 * h, -5), "a negative distance goes the opposite way");
  d8test::Check(Polar("@5<90", {1, 1}, def, 1, 6) && Polar("@5<0", {-3, 2}, def, 2, 2) && Polar("@3<180", {10, 10}, def, 7, 10) && Polar("5<0", {-3, 2}, def, 5, 0), "relative to the last point with @, absolute without");
  d8test::Check(Polar(" @ 5 < 30 ", {0, 0}, def, 5 * h, 2.5) && Polar("  10<30  ", {0, 0}, def, 10 * h, 5), "blanks round the parts are allowed");
  c2::DrawingUnits rad;
  rad.aunits = 3;
  d8test::Check(Polar("2<1.5707963267948966", {0, 0}, rad, 0, 2) && Polar("3<90d", {0, 0}, rad, 0, 3) && Polar("4<0", {0, 0}, rad, 4, 0), "radians: 2<pi/2 is (0,2); the suffix d picks degrees");
  c2::DrawingUnits grad;
  grad.aunits = 2;
  d8test::Check(Polar("4<100", {0, 0}, grad, 0, 4) && Polar("4<200", {0, 0}, grad, -4, 0), "grads: 4<100 is (0,4)");
  c2::DrawingUnits north;
  north.angbase = kPi / 2;
  d8test::Check(Polar("5<0", {0, 0}, north, 0, 5) && Polar("5<90", {0, 0}, north, -5, 0), "angle zero toward +Y: 5<0 is (0,5), 5<90 is (-5,0)");
  c2::DrawingUnits cw;
  cw.angdir = 1;
  d8test::Check(Polar("5<90", {0, 0}, cw, 0, -5) && Polar("5<-90", {0, 0}, cw, 0, 5), "clockwise: 5<90 is (0,-5)");
  c2::DrawingUnits both;
  both.angbase = kPi / 2;
  both.angdir = 1;
  d8test::Check(Polar("5<90", {0, 0}, both, 5, 0) && Polar("5<0", {0, 0}, both, 0, 5), "angle zero north and clockwise: 5<90 is (5,0)");
  d8test::Check(Polar("10<N45E", {0, 0}, def, 10 * q, 10 * q) && Polar("10<n45w", {0, 0}, def, -10 * q, 10 * q), "a bearing is an angle");
  const char* bad[] = {"", "5", "5<", "<30", "@<30", "@5", "5<30<10", "x<30", "5<abc", "5 30", "5<30 deg", "nan<30", "1e999<30", "@", "<", "5<<30", "5,30"};
  for (const char* b : bad) d8test::Check(PolarRefused(b), (std::string("refused: '") + b + "'").c_str());
}

// D8-AUTOCAD-CENSUS-0485: "Dino 8 provides the POLARANG system variable, which holds or controls: polar angle increment."
// A number of degrees above 0 and up to 360, 90 at the start (0, -45, 361 and text refused, the value kept). Polar tracking about a base point snaps a cursor to the nearest multiple of the increment
// (counter-clockwise from the X axis) when the cursor direction is within the tolerance (here 5 degrees) of it; the snapped point is at the cursor's distance on that direction. By hand with 90:
// base (0,0), cursor (10,0.5) (2.862 degrees) -> distance sqrt(100.25) = 10.012492 on 0 degrees: (10.012492,0); cursor (0.5,10) -> (0,10.012492) at 90; cursor (10,0.85) is 4.86 degrees -> snapped, (10,0.9) is
// 5.14 -> not; cursor (10,-0.5) is 357.14 -> the multiple 360, reported as 0: (10.012492,0); cursor (-10,0.1) is 179.43 -> 180: (-10.0005,0); cursor (7,7) is 45 degrees: nothing at 90 (negative control). With 45:
// cursor (10,9) is 41.99 degrees -> 45 at distance sqrt(181) = 13.453624: (9.513139,9.513139); with 30: cursor (10,5.2) is 27.47 -> 30 within tolerance 3 (not within 2); with 22.5 a cursor at 20 degrees
// -> 22.5; with a base (5,5) and cursor (15,5.3): distance sqrt(100.09) = 10.004499 -> (15.004499,5); a cursor on the base has no direction.
D8_EXTRA_TEST(Sq16PolarangPolarTracking) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("POLARANG") == 90 && m.Num("POLARANG") == 90, "POLARANG is 90 at the start, imperial and metric");
  auto track = [&](const sv::Store& st, P2 base, P2 cur, double tol, double ex, double ey, double ea) {
    P2 p{-777, -777};
    double ang = -777;
    return PolarTrack(st, base, cur, tol, p, ang) && Near(p.x, ex, 1e-6) && Near(p.y, ey, 1e-6) && Near(ang, ea, 1e-9);
  };
  auto none = [&](const sv::Store& st, P2 base, P2 cur, double tol) {
    P2 p{-777, -777};
    double ang = -777;
    return !PolarTrack(st, base, cur, tol, p, ang) && Near(p.x, -777) && Near(p.y, -777) && Near(ang, -777);
  };
  const double d1 = std::sqrt(100.25);
  d8test::Check(track(s, {0, 0}, {10, 0.5}, 5, d1, 0, 0) && track(s, {0, 0}, {0.5, 10}, 5, 0, d1, 90) && track(s, {0, 0}, {10, 0.85}, 5, std::sqrt(100 + 0.7225), 0, 0) && none(s, {0, 0}, {10, 0.9}, 5),
                "90: close to the X or Y axis it snaps onto it, 4.86 degrees yes, 5.14 no");
  d8test::Check(track(s, {0, 0}, {10, -0.5}, 5, d1, 0, 0) && track(s, {0, 0}, {-10, 0.1}, 5, -std::sqrt(100.01), 0, 180) && track(s, {0, 0}, {0.2, -10}, 5, 0, -std::sqrt(100.04), 270), "across the ends of the circle and at 180 and 270 degrees");
  d8test::Check(track(s, {0, 0}, {5, 0}, 0, 5, 0, 0) && track(s, {0, 0}, {0, 5}, 0, 0, 5, 90) && none(s, {0, 0}, {5, 0.1}, 0), "a cursor exactly on a direction is tracked even with tolerance 0, a hair off it is not");
  d8test::Check(none(s, {0, 0}, {7, 7}, 5) && none(s, {0, 0}, {-7, 7}, 5) && none(s, {0, 0}, {0, 0}, 5), "45 degrees is no multiple of 90; a cursor on the base has no direction");
  d8test::Check(s.SetNumber("POLARANG", 45) == sv::Res::Ok && s.Num("POLARANG") == 45, "45 is accepted");
  const double d2 = std::sqrt(181.0), q = std::sqrt(0.5);
  d8test::Check(track(s, {0, 0}, {10, 9}, 5, d2 * q, d2 * q, 45) && track(s, {0, 0}, {-7, 7.2}, 5, -std::sqrt(100.84) * q, std::sqrt(100.84) * q, 135) && track(s, {0, 0}, {7, 7}, 1, 7, 7, 45),
                "45: the diagonals are tracked too");
  d8test::Check(s.SetNumber("POLARANG", 30) == sv::Res::Ok && track(s, {0, 0}, {10, 5.2}, 3, std::sqrt(127.04) * std::cos(30 * kPi / 180), std::sqrt(127.04) * std::sin(30 * kPi / 180), 30) && none(s, {0, 0}, {10, 5.2}, 2),
                "30: a cursor 2.53 degrees from 30 is tracked with tolerance 3 and not with 2");
  d8test::Check(s.SetNumber("POLARANG", 22.5) == sv::Res::Ok && track(s, {0, 0}, {10, 3.6397}, 3, std::sqrt(100 + 3.6397 * 3.6397) * std::cos(22.5 * kPi / 180), std::sqrt(100 + 3.6397 * 3.6397) * std::sin(22.5 * kPi / 180), 22.5),
                "22.5: a cursor at 20 degrees goes to 22.5");
  d8test::Check(s.SetNumber("POLARANG", 90) == sv::Res::Ok && track(s, {5, 5}, {15, 5.3}, 5, 5 + std::sqrt(100.09), 5, 0), "a base that is not the origin: (15,5.3) from (5,5) goes to (15.004499,5)");
  d8test::Check(s.SetNumber("POLARANG", 360) == sv::Res::Ok && track(s, {0, 0}, {10, 1}, 10, std::sqrt(101.0), 0, 0) && none(s, {0, 0}, {0, 10}, 5), "360: only the X axis direction");
  s.SetNumber("POLARANG", 15);
  d8test::Check(s.SetNumber("POLARANG", 0) == sv::Res::OutOfRange && s.SetNumber("POLARANG", -45) == sv::Res::OutOfRange && s.SetNumber("POLARANG", 361) == sv::Res::OutOfRange && s.SetText("POLARANG", "right") == sv::Res::BadType &&
                    s.Num("POLARANG") == 15,
                "0, -45, 361 and text are refused and the value stays");
  d8test::Check(s.SetText("POLARANG", " 0.5 ") == sv::Res::Ok && s.Num("POLARANG") == 0.5, "0.5 is accepted");
}

// D8-AUTOCAD-CENSUS-0471 (narrowed to hatches): "Dino 8 provides the OSOPTIONS system variable, which holds or controls: object snap ignores hatch." Bit 1 of OSOPTIONS makes the object snaps ignore hatch objects. A whole number 0 to 7, 1 at the
// start in both unit systems; -1, 8 and 2.5 refused, the value kept. Scene: a segment (0,0)-(10,0) and a hatch boundary segment (0,5)-(10,5). A pick at (5,5.1), aperture 0.5, with MID: bit 1 set (1, 3, 5, 7) finds
// nothing; bit 1 clear (0, 2, 4, 6) finds the hatch's middle (5,5). END at (0.1,5), aperture 0.5: (0,5) with bit 1 clear, nothing with it set. The segment is always found: MID at (5,0.1) is (5,0) for every value.
D8_EXTRA_TEST(Sq16OsoptionsHatchSnap) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("OSOPTIONS") == 1 && m.Num("OSOPTIONS") == 1, "OSOPTIONS is 1 at the start");
  c2::sq14::SnapScene sc;
  sc.segs = {{{0, 0}, {10, 0}}};
  SnapExtras ex;
  ex.hatch_segs = {{{0, 5}, {10, 5}}};
  auto find = [&](const char* kw, P2 pick, P2& out) { return OverrideSnapWithOptions(s, kw, sc, ex, pick, {0, 0}, 0.5, out); };
  for (int v = 0; v <= 7; ++v) {
    d8test::Check(s.SetNumber("OSOPTIONS", v) == sv::Res::Ok && s.Num("OSOPTIONS") == v, (std::string("OSOPTIONS ") + std::to_string(v) + " accepted").c_str());
    P2 p{-777, -777};
    const bool hatch_ignored = (v & 1) != 0;
    const bool mid = find("MID", {5, 5.1}, p);
    d8test::Check(hatch_ignored ? (!mid && Near(p.x, -777)) : (mid && Near(p.x, 5) && Near(p.y, 5)), (std::string("OSOPTIONS ") + std::to_string(v) + ": the hatch middle is " + (hatch_ignored ? "ignored" : "found")).c_str());
    P2 e{-777, -777};
    const bool end = find("END", {0.1, 5}, e);
    d8test::Check(hatch_ignored ? !end : (end && Near(e.x, 0) && Near(e.y, 5)), (std::string("OSOPTIONS ") + std::to_string(v) + ": the hatch end is " + (hatch_ignored ? "ignored" : "found")).c_str());
    P2 g{-777, -777};
    d8test::Check(find("MID", {5, 0.1}, g) && Near(g.x, 5) && Near(g.y, 0), (std::string("OSOPTIONS ") + std::to_string(v) + ": the plain segment is always found").c_str());
  }
  s.SetNumber("OSOPTIONS", 4);
  d8test::Check(s.SetNumber("OSOPTIONS", -1) == sv::Res::OutOfRange && s.SetNumber("OSOPTIONS", 8) == sv::Res::OutOfRange && s.SetText("OSOPTIONS", "2.5") == sv::Res::BadType && s.Num("OSOPTIONS") == 4, "-1, 8 and 2.5 are refused and the value stays");
}

// D8-AUTOCAD-CENSUS-0470: "Dino 8 provides the OSNAPNODELEGACY system variable, which holds or controls: whether node snap applies to multiline text."
// 0 or 1, 0 at the start (2, -1 and 0.5 refused). The node snap finds the insertion point of multiline text only when it is 1. Scene: a point object (1,1) and multiline text at (4,4) and (8,2). With 0: NOD at
// (4,4.1), aperture 0.5 finds nothing; NOD at (1,1.1) finds (1,1); with 1: NOD at (4,4.1) finds (4,4), at (8.1,2) finds (8,2), at (1,1.1) still (1,1). Other modes are not affected: END with 1 at (4,4.1) finds nothing (no segments).
D8_EXTRA_TEST(Sq16OsnapNodeLegacyMultilineText) {
  sv::Store s(false);
  d8test::Check(s.Num("OSNAPNODELEGACY") == 0, "OSNAPNODELEGACY is 0 at the start");
  c2::sq14::SnapScene sc;
  sc.nodes = {{1, 1}};
  SnapExtras ex;
  ex.mtext_points = {{4, 4}, {8, 2}};
  auto find = [&](const char* kw, P2 pick, double x, double y) {
    P2 o{-777, -777};
    return OverrideSnapWithOptions(s, kw, sc, ex, pick, {0, 0}, 0.5, o) && Near(o.x, x) && Near(o.y, y);
  };
  auto miss = [&](const char* kw, P2 pick) {
    P2 o{-777, -777};
    return !OverrideSnapWithOptions(s, kw, sc, ex, pick, {0, 0}, 0.5, o) && Near(o.x, -777);
  };
  d8test::Check(miss("NOD", {4, 4.1}) && miss("NOD", {8.1, 2}) && find("NOD", {1, 1.1}, 1, 1), "0: the node snap finds the point object and not the multiline text");
  d8test::Check(s.SetNumber("OSNAPNODELEGACY", 1) == sv::Res::Ok && find("NOD", {4, 4.1}, 4, 4) && find("NOD", {8.1, 2}, 8, 2) && find("NOD", {1, 1.1}, 1, 1), "1: the node snap finds the multiline text too");
  d8test::Check(miss("END", {4, 4.1}) && miss("NOD", {6, 3}), "other modes and empty places find nothing");
  s.SetNumber("OSNAPNODELEGACY", 0);
  d8test::Check(s.SetNumber("OSNAPNODELEGACY", 2) == sv::Res::OutOfRange && s.SetNumber("OSNAPNODELEGACY", -1) == sv::Res::OutOfRange && s.SetText("OSNAPNODELEGACY", "0.5") == sv::Res::BadType && s.Num("OSNAPNODELEGACY") == 0,
                "2, -1 and 0.5 are refused and the value stays");
}

}  // namespace
