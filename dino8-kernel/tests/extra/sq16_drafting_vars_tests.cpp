// SQ16 drafting: system variables with behaviour of their own: HPOBJWARNING, ARRAYTYPE, GFANG, TDUCREATE and SSMPOLLTIME (include/dino8/kernel/cad2d_sq16_vars.h,
// cad2d_sq16_dim.h, cad2d_sysvars.h). Every expected value is worked out on paper in the comment above its test (or by a separate reference computation in the test).
#include <cmath>
#include <string>

#include "dino8/kernel/cad2d_sq16_dim.h"
#include "dino8/kernel/cad2d_sq16_vars.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using namespace dino8::kernel::cad2d::sq16;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
const double kPi = 3.14159265358979323846;

// D8-AUTOCAD-CENSUS-0396: "Dino 8 provides the HPOBJWARNING system variable, which holds or controls: number of objects before hatch warning."
// A whole number from 1 to 2147483647, 10000 at the start (0, -5, 2147483648, 2.5 and text refused, the value kept). A hatch whose boundary has more objects than the value warns: with 10000, 10000
// objects do not warn and 10001 do; 0 and 1 do not. With the value 5: 5 does not warn, 6 does; with the value 1: 1 does not, 2 does; with 2147483647 nothing below 2147483648 warns, but 2147483648 objects do.
D8_EXTRA_TEST(Sq16HpobjWarningHatchBoundaryCount) {
  sv::Store s(false);
  d8test::Check(s.Num("HPOBJWARNING") == 10000, "HPOBJWARNING is 10000 at the start");
  d8test::Check(!HatchBoundaryWarns(s, 0) && !HatchBoundaryWarns(s, 1) && !HatchBoundaryWarns(s, 9999) && !HatchBoundaryWarns(s, 10000) && HatchBoundaryWarns(s, 10001) && HatchBoundaryWarns(s, 5000000),
                "10000: 10000 objects do not warn, 10001 do");
  d8test::Check(s.SetNumber("HPOBJWARNING", 5) == sv::Res::Ok && s.Num("HPOBJWARNING") == 5 && !HatchBoundaryWarns(s, 5) && HatchBoundaryWarns(s, 6) && !HatchBoundaryWarns(s, 4), "5: 5 do not warn, 6 do");
  d8test::Check(s.SetNumber("HPOBJWARNING", 1) == sv::Res::Ok && !HatchBoundaryWarns(s, 1) && HatchBoundaryWarns(s, 2) && !HatchBoundaryWarns(s, 0), "1: 1 does not warn, 2 does");
  d8test::Check(s.SetNumber("HPOBJWARNING", 2147483647.0) == sv::Res::Ok && !HatchBoundaryWarns(s, 2147483647LL) && HatchBoundaryWarns(s, 2147483648LL), "the largest value: 2147483648 objects warn");
  s.SetNumber("HPOBJWARNING", 20);
  d8test::Check(s.SetNumber("HPOBJWARNING", 0) == sv::Res::OutOfRange && s.SetNumber("HPOBJWARNING", -5) == sv::Res::OutOfRange && s.SetNumber("HPOBJWARNING", 2147483648.0) == sv::Res::OutOfRange &&
                    s.SetText("HPOBJWARNING", "2.5") == sv::Res::BadType && s.SetText("HPOBJWARNING", "many") == sv::Res::BadType && s.Num("HPOBJWARNING") == 20,
                "0, -5, 2147483648, 2.5 and text are refused and the value stays");
  d8test::Check(s.SetText("HPOBJWARNING", " 30 ") == sv::Res::Ok && s.Num("HPOBJWARNING") == 30 && HatchBoundaryWarns(s, 31) && !HatchBoundaryWarns(s, 30), "typed text with blanks is read: 30");
}

// D8-AUTOCAD-CENSUS-0206: "Dino 8 provides the ARRAYTYPE system variable, which holds or controls: default array type for the quick array."
// 0, 1 or 2, 0 at the start: the quick array makes a rectangular array for 0, a path array for 1 and a polar array for 2 (three different kinds); 3, -1, 0.5 and text are refused and the value kept. The
// kind chosen is the kind of the array the array code makes: with ARRAYTYPE 0, a rectangular array of 2 rows and 3 columns spaced 4 and 5 along the X axis has the six items (0,0) (5,0) (10,0) (0,4)
// (5,4) (10,4); with 2, a polar array of 4 items over 360 degrees of the point (3,0) about the origin has the items (3,0) (0,3) (-3,0) (0,-3); with 1, a path array of 3 items along the segment (0,0)-(8,0)
// has the items (0,0) (4,0) (8,0).
D8_EXTRA_TEST(Sq16ArrayTypeQuickArrayKind) {
  using Kind = c2::sq14::ArrayObject::Kind;
  sv::Store s(false);
  Kind k = Kind::Polar;
  d8test::Check(s.Num("ARRAYTYPE") == 0 && DefaultArrayKind(s, k) && k == Kind::Rect, "ARRAYTYPE is 0 at the start: rectangular");
  const std::vector<c2::sq14::Obj> src{{{0, 0}, {1, 0}}};
  c2::sq14::ArrayObject r = c2::sq14::ArrayObject::MakeRect(s, src, {0, 0}, 2, 3, 4, 5, 0);
  d8test::Check(k == c2::sq14::ArrayObject::Rect && r.items().size() == 6 && Near(r.items()[1].pos.x, 5) && Near(r.items()[3].pos.y, 4) && Near(r.items()[5].pos.x, 10) && Near(r.items()[5].pos.y, 4),
                "kind 0 makes the rectangular array of six items");
  d8test::Check(s.SetNumber("ARRAYTYPE", 1) == sv::Res::Ok && DefaultArrayKind(s, k) && k == Kind::Path, "1: path");
  c2::sq14::PathCurve seg;
  seg.pts = {{0, 0}, {8, 0}};
  c2::sq14::ArrayObject p = c2::sq14::ArrayObject::MakePath(s, src, {0, 0}, seg, 3, false);
  d8test::Check(p.items().size() == 3 && Near(p.items()[1].pos.x, 4) && Near(p.items()[2].pos.x, 8) && Near(p.items()[2].pos.y, 0), "kind 1 makes the path array: (0,0) (4,0) (8,0)");
  d8test::Check(s.SetNumber("ARRAYTYPE", 2) == sv::Res::Ok && DefaultArrayKind(s, k) && k == Kind::Polar, "2: polar");
  c2::sq14::ArrayObject o = c2::sq14::ArrayObject::MakePolar(s, src, {3, 0}, {0, 0}, 4, 360, true);
  d8test::Check(o.items().size() == 4 && Near(o.items()[1].pos.x, 0) && Near(o.items()[1].pos.y, 3) && Near(o.items()[2].pos.x, -3) && Near(o.items()[3].pos.y, -3), "kind 2 makes the polar array: (3,0) (0,3) (-3,0) (0,-3)");
  d8test::Check(s.SetNumber("ARRAYTYPE", 3) == sv::Res::OutOfRange && s.SetNumber("ARRAYTYPE", -1) == sv::Res::OutOfRange && s.SetText("ARRAYTYPE", "0.5") == sv::Res::BadType && s.SetText("ARRAYTYPE", "polar") == sv::Res::BadType &&
                    s.Num("ARRAYTYPE") == 2 && DefaultArrayKind(s, k) && k == Kind::Polar,
                "3, -1, 0.5 and text are refused and the value stays");
  s.SetNumber("ARRAYTYPE", 0);
  d8test::Check(DefaultArrayKind(s, k) && k == Kind::Rect, "back to 0: rectangular");
}

// D8-AUTOCAD-CENSUS-0367: "Dino 8 provides the GFANG system variable, which holds or controls: gradient angle."
// An angle in degrees, 0 to 360 (0 at the start; -1, 360.5 and text refused, the value kept). A linear gradient over a box runs in direction GFANG counter-clockwise from the X axis; its parameter is 0 at the
// furthest-back edge or corner and 1 at the furthest-forward one, linear in between, and held at 0 or 1 outside the box. By hand over the box (0,0)-(4,2): at 0 degrees the parameter is x/4: (0,1) 0, (4,1) 1,
// (1,0) 0.25, (1,2) 0.25, (2,1) 0.5, (8,1) 1 and (-4,1) 0. At 90 degrees it is y/2: (0,0) 0, (4,2) 1, (1,1) 0.5, (3,0.5) 0.25. At 180 degrees it is 1 - x/4: (0,0) 1, (1,1) 0.75, (4,0) 0.
// At 45 degrees the box spans (4+2) cos 45 = 4.2426 along the direction: (0,0) is 0, (4,2) is 1, (4,0) is 0.5 + (2-1) cos 45 / 4.2426 = 2/3 and (0,2) is 1/3. At 360 degrees it equals 0 degrees. A box with no area
// has the middle value 0.5.
D8_EXTRA_TEST(Sq16GfAngGradientDirection) {
  sv::Store s(false);
  d8test::Check(s.Num("GFANG") == 0, "GFANG is 0 at the start");
  const P2 lo{0, 0}, hi{4, 2};
  auto t = [&](double x, double y) { return GradientParameter(s, {x, y}, lo, hi); };
  d8test::Check(Near(t(0, 1), 0) && Near(t(4, 1), 1) && Near(t(1, 0), 0.25) && Near(t(1, 2), 0.25) && Near(t(2, 1), 0.5) && Near(t(8, 1), 1) && Near(t(-4, 1), 0), "0 degrees: x / 4, held outside the box");
  d8test::Check(s.SetNumber("GFANG", 90) == sv::Res::Ok && Near(t(0, 0), 0) && Near(t(4, 2), 1) && Near(t(1, 1), 0.5) && Near(t(3, 0.5), 0.25) && Near(t(2, 5), 1), "90 degrees: y / 2");
  d8test::Check(s.SetNumber("GFANG", 180) == sv::Res::Ok && Near(t(0, 0), 1) && Near(t(1, 1), 0.75) && Near(t(4, 0), 0) && Near(t(2, 1), 0.5), "180 degrees: 1 - x / 4");
  d8test::Check(s.SetNumber("GFANG", 45) == sv::Res::Ok && Near(t(0, 0), 0) && Near(t(4, 2), 1) && Near(t(4, 0), 2.0 / 3.0) && Near(t(0, 2), 1.0 / 3.0) && Near(t(2, 1), 0.5), "45 degrees: 0, 1, 2/3, 1/3, 0.5");
  d8test::Check(s.SetNumber("GFANG", 270) == sv::Res::Ok && Near(t(0, 2), 0) && Near(t(0, 0), 1) && Near(t(3, 1.5), 0.25), "270 degrees: 1 - y / 2");
  d8test::Check(s.SetNumber("GFANG", 360) == sv::Res::Ok && s.Num("GFANG") == 360 && Near(t(1, 0), 0.25) && Near(t(4, 1), 1), "360 is accepted and equals 0 degrees");
  d8test::Check(Near(GradientParameter(s, {1, 1}, {1, 1}, {1, 1}), 0.5), "a box with no area: 0.5");
  s.SetNumber("GFANG", 30);
  d8test::Check(s.SetNumber("GFANG", -1) == sv::Res::OutOfRange && s.SetNumber("GFANG", 360.5) == sv::Res::OutOfRange && s.SetText("GFANG", "steep") == sv::Res::BadType && s.Num("GFANG") == 30,
                "-1, 360.5 and text are refused and the value stays");
  // 30 degrees over (0,0)-(4,2): span 4 cos 30 + 2 sin 30 = 3.4641 + 1 = 4.4641; (4,2): 0.5 + ((2 cos 30 + 1 sin 30)) / 4.4641 = 0.5 + 2.2321/4.4641 = 1.
  d8test::Check(Near(t(4, 2), 1) && Near(t(0, 0), 0) && Near(t(4, 0), 0.5 + (2 * std::cos(kPi / 6) - std::sin(kPi / 6)) / (4 * std::cos(kPi / 6) + 2 * std::sin(kPi / 6))), "30 degrees: ends 0 and 1, and the corner (4,0)");
  d8test::Check(s.SetText("GFANG", " 12.5 ") == sv::Res::Ok && s.Num("GFANG") == 12.5, "typed text with blanks is read");
}

// D8-AUTOCAD-CENSUS-0558: "Dino 8 provides the TDUCREATE system variable, which holds or controls: universal time of creation."
// The creation time of the drawing in universal time as a Julian date; the user cannot set it. The application records it from the clock: the Unix epoch (1970-01-01 00:00 UT) is Julian date 2440587.5, a day
// is 86400 seconds. Anchors worked out separately in the test from the calendar date with integer formulas: the day number of a civil date by the Fliegel-Van Flandern formula and the days since the epoch
// by the days-from-civil count; the Julian date is the day number - 0.5 + seconds of the day / 86400. 2000-01-01 12:00:00 is 2451545.0, 2000-01-01 00:00:00 is 2451544.5, 2001-09-09 01:46:40 is 2452161.574074...,
// 2024-02-29 18:00:00 is 2460370.25, 1969-12-31 12:00:00 (before the epoch) is 2440587.0. SetNumber and SetText are refused as read-only, the drawing text does not hold it, and a drawing text that names
// it does not change it.
D8_EXTRA_TEST(Sq16TduCreateUniversalCreationTime) {
  // Separate reference: day number of the Gregorian date (Fliegel-Van Flandern) and days since the Unix epoch (Hinnant's days-from-civil).
  auto jdn = [](long y, long m, long d) {
    return d - 32075 + 1461 * (y + 4800 + (m - 14) / 12) / 4 + 367 * (m - 2 - (m - 14) / 12 * 12) / 12 - 3 * ((y + 4900 + (m - 14) / 12) / 100) / 4;
  };
  auto days_from_civil = [](long y, long m, long d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const long yoe = y - era * 400;
    const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
  };
  struct At { long y, m, d, hh, mm, ss; };
  const At dates[] = {{2000, 1, 1, 12, 0, 0}, {2000, 1, 1, 0, 0, 0}, {2001, 9, 9, 1, 46, 40}, {2024, 2, 29, 18, 0, 0}, {1969, 12, 31, 12, 0, 0}, {1970, 1, 1, 0, 0, 0}, {2026, 12, 21, 7, 21, 42}};
  for (const At& a : dates) {
    sv::Store s(false);
    const double unix_s = static_cast<double>(days_from_civil(a.y, a.m, a.d)) * 86400.0 + static_cast<double>(a.hh * 3600 + a.mm * 60 + a.ss);
    const double want = static_cast<double>(jdn(a.y, a.m, a.d)) - 0.5 + static_cast<double>(a.hh * 3600 + a.mm * 60 + a.ss) / 86400.0;
    d8test::Check(RecordCreationUniversal(s, unix_s) && Near(s.Num("TDUCREATE"), want, 1e-9),
                  (std::string("TDUCREATE for ") + std::to_string(a.y) + "-" + std::to_string(a.m) + "-" + std::to_string(a.d) + " " + std::to_string(a.hh) + ":" + std::to_string(a.mm) + ":" + std::to_string(a.ss) + " is " + std::to_string(want)).c_str());
  }
  sv::Store s(false);
  d8test::Check(s.Num("TDUCREATE") == 0, "no creation time recorded yet: 0");
  d8test::Check(RecordCreationUniversal(s, 946728000.0) && Near(s.Num("TDUCREATE"), 2451545.0, 1e-12), "2000-01-01 12:00 UT is Julian date 2451545.0");
  d8test::Check(RecordCreationUniversal(s, 0) && Near(s.Num("TDUCREATE"), 2440587.5, 1e-12) && RecordCreationUniversal(s, 86400) && Near(s.Num("TDUCREATE"), 2440588.5, 1e-12), "the epoch is 2440587.5 and a day later 2440588.5");
  d8test::Check(RecordCreationUniversal(s, 1.5 * 86400) && Near(s.Num("TDUCREATE"), 2440589.0, 1e-12) && RecordCreationUniversal(s, -43200) && Near(s.Num("TDUCREATE"), 2440587.0, 1e-12), "a day and a half later 2440589.0; twelve hours before 2440587.0");
  const double keep = s.Num("TDUCREATE");
  d8test::Check(s.SetNumber("TDUCREATE", 5) == sv::Res::ReadOnly && s.SetText("TDUCREATE", "2451545.0") == sv::Res::ReadOnly && s.Num("TDUCREATE") == keep, "the user cannot set it");
  d8test::Check(s.SaveDrawing().find("TDUCREATE") == std::string::npos, "the drawing text does not hold it");
  d8test::Check(s.LoadDrawing("TDUCREATE=7\n") == 0 && s.Num("TDUCREATE") == keep, "a drawing text that names it does not change it");
}

// D8-AUTOCAD-CENSUS-0547: "Dino 8 provides the SSMPOLLTIME system variable, which holds or controls: time between status updates of sheet set."
// A whole number of seconds from 1 to 600, 60 at the start (0, 601, -1, 1.5 and text refused, the value kept). The sheet-set status is refreshed when at least that many seconds have passed since the last
// refresh: with 60, 59 seconds do not, 60 and 61 do; with 1, 0.5 does not and 1 does; with 600, 599 does not and 600 does; 0 seconds never refreshes.
D8_EXTRA_TEST(Sq16SsmPollTimeStatusInterval) {
  sv::Store s(false);
  d8test::Check(s.Num("SSMPOLLTIME") == 60, "SSMPOLLTIME is 60 at the start");
  d8test::Check(!SheetSetPollDue(s, 0) && !SheetSetPollDue(s, 59) && !SheetSetPollDue(s, 59.9) && SheetSetPollDue(s, 60) && SheetSetPollDue(s, 61) && SheetSetPollDue(s, 3600), "60: 59 seconds no, 60 and 61 yes");
  d8test::Check(s.SetNumber("SSMPOLLTIME", 1) == sv::Res::Ok && !SheetSetPollDue(s, 0.5) && SheetSetPollDue(s, 1) && !SheetSetPollDue(s, 0), "1: 0.5 no, 1 yes");
  d8test::Check(s.SetNumber("SSMPOLLTIME", 600) == sv::Res::Ok && !SheetSetPollDue(s, 599) && SheetSetPollDue(s, 600), "600: 599 no, 600 yes");
  s.SetNumber("SSMPOLLTIME", 30);
  d8test::Check(s.SetNumber("SSMPOLLTIME", 0) == sv::Res::OutOfRange && s.SetNumber("SSMPOLLTIME", 601) == sv::Res::OutOfRange && s.SetNumber("SSMPOLLTIME", -1) == sv::Res::OutOfRange &&
                    s.SetText("SSMPOLLTIME", "1.5") == sv::Res::BadType && s.SetText("SSMPOLLTIME", "often") == sv::Res::BadType && s.Num("SSMPOLLTIME") == 30 && !SheetSetPollDue(s, 29) && SheetSetPollDue(s, 30),
                "0, 601, -1, 1.5 and text are refused and the value stays");
}

}  // namespace
