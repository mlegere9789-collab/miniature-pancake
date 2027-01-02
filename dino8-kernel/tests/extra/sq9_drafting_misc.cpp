// SQ9 drafting squad: text symbol codes, Julian dates, isometric planes, snap on a rotated grid, LIN files and the colour command (kernel header
// cad2d_draft_extra.h and cad2d_sysvars.h). Expected values come from published standards (Unicode charts, UTF-8 layout, Meeus' Julian-day examples,
// isometric drawing geometry) or from arithmetic written above each test; none is read back from the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_draft_extra.h"
#include "sq9_drafting_support.h"

namespace {

using namespace sq9;
namespace dx = dino8::kernel::cad2d::dx;

// D8-AUTOCAD-TEXT-0019 (narrowed): %%d, %%p and %%c (letter in either case) give degree U+00B0, plus-minus U+00B1 and diameter U+2300; a backslash U+ followed by four hex digits gives that
// code point; the symbol menu names map to code points of the Unicode charts (degrees 00B0, plus/minus 00B1, diameter 2300, almost equal 2248, angle 2220, centerline 2104, delta 0394,
// electrical phase 0278, identity 2261, not equal 2260, ohm 2126, omega 03A9, property line 214A, subscript 2 2082, squared 00B2, cubed 00B3). Output is UTF-8. UTF-8 layout: 1 byte up to
// 7F; 2 bytes 110xxxxx 10xxxxxx up to 7FF; 3 bytes 1110xxxx 10xxxxxx 10xxxxxx up to FFFF; 4 bytes beyond. By hand: U+00B0 = 000 1011 0000 -> C2 B0; U+2300 = 0010 0011 0000 0000 ->
// E2 8C 80; U+2248 -> E2 89 88; U+2220 -> E2 88 A0; U+0394 -> CE 94; U+10000 -> F0 90 80 80; U+1F600 -> F0 9F 98 80.
D8_EXTRA_TEST(Sq9DraftingTextSymbolCodes) {
  auto u8 = [](unsigned cp) { std::string s; dx::AppendUtf8(s, cp); return s; };
  d8test::Check(u8(0x41) == "A" && u8(0x7F) == "\x7F" && u8(0x80) == "\xC2\x80" && u8(0x7FF) == "\xDF\xBF" && u8(0x800) == "\xE0\xA0\x80" && u8(0xFFFF) == "\xEF\xBF\xBF" &&
                    u8(0x10000) == "\xF0\x90\x80\x80" && u8(0x1F600) == "\xF0\x9F\x98\x80",
                "UTF-8 encoding at the boundaries 7F, 80, 7FF, 800, FFFF, 10000 and U+1F600");
  d8test::Check(u8(0x20000) == "\xF0\xA0\x80\x80" && u8(0x3FFFF) == "\xF0\xBF\xBF\xBF" && u8(0x40000) == "\xF1\x80\x80\x80" && u8(0x10FFFF) == "\xF4\x8F\xBF\xBF",
                "UTF-8 four-byte lead bytes: U+20000 is F0 A0 80 80, U+3FFFF is F0 BF BF BF, U+40000 is F1 80 80 80, U+10FFFF is F4 8F BF BF");
  d8test::Check(u8(0xB0) == "\xC2\xB0" && u8(0x2300) == "\xE2\x8C\x80" && u8(0x2248) == "\xE2\x89\x88" && u8(0x2220) == "\xE2\x88\xA0" && u8(0x394) == "\xCE\x94" && u8(0x2126) == "\xE2\x84\xA6",
                "UTF-8 bytes of degree, diameter, almost equal, angle, delta and ohm");
  d8test::Check(dx::ExpandTextCodes("%%d") == "\xC2\xB0" && dx::ExpandTextCodes("%%D") == "\xC2\xB0" && dx::ExpandTextCodes("45%%d") == "45\xC2\xB0", "%%d is the degree sign, in either case");
  d8test::Check(dx::ExpandTextCodes("%%p0.5") == "\xC2\xB1" "0.5" && dx::ExpandTextCodes("%%P") == "\xC2\xB1", "%%p is the plus-minus sign");
  d8test::Check(dx::ExpandTextCodes("%%c25") == "\xE2\x8C\x80" "25" && dx::ExpandTextCodes("%%C25") == "\xE2\x8C\x80" "25", "%%c is the diameter sign");
  d8test::Check(dx::ExpandTextCodes("%%d%%d") == "\xC2\xB0\xC2\xB0" && dx::ExpandTextCodes("a%%pb%%cc") == "a\xC2\xB1" "b\xE2\x8C\x80" "c", "several codes in one string");
  d8test::Check(dx::ExpandTextCodes("\\U+00B0") == "\xC2\xB0" && dx::ExpandTextCodes("\\U+2248") == "\xE2\x89\x88" && dx::ExpandTextCodes("\\U+2220x") == "\xE2\x88\xA0" "x" && dx::ExpandTextCodes("\\U+00b0") == "\xC2\xB0",
                "\\U+ with four hex digits (either case) gives that code point");
  d8test::Check(dx::ExpandTextCodes("\\U+00B0A") == "\xC2\xB0" "A" && dx::ExpandTextCodes("a\\U+0394b") == "a\xCE\x94" "b", "only four hex digits are taken; text before and after stays");
  d8test::Check(dx::ExpandTextCodes("\\U+00B") == "\\U+00B" && dx::ExpandTextCodes("\\U+00G0") == "\\U+00G0" && dx::ExpandTextCodes("\\u+00B0") == "\\u+00B0" && dx::ExpandTextCodes("\\U-00B0") == "\\U-00B0",
                "three hex digits, a non-hex digit, a lower-case u and a minus sign are not escapes: kept as written");
  d8test::Check(dx::ExpandTextCodes("%xd") == "%xd" && dx::ExpandTextCodes("%pd") == "%pd" && dx::ExpandTextCodes("x%dp") == "x%dp" && dx::ExpandTextCodes("%c%%d") == "%c\xC2\xB0" && dx::ExpandTextCodes("%d%") == "%d%",
                "one percent sign is not a control code, even when a code letter follows or comes two places later");
  d8test::Check(dx::ExpandTextCodes("%%") == "%%" && dx::ExpandTextCodes("%%x") == "%%x" && dx::ExpandTextCodes("100%") == "100%" && dx::ExpandTextCodes("%d") == "%d" && dx::ExpandTextCodes("") == "" &&
                    dx::ExpandTextCodes("plain text") == "plain text",
                "other text, an unknown code letter, a single % and the empty string are kept");
  d8test::Check(dx::ExpandTextCodes("%%d") == dx::ExpandTextCodes("\\U+00B0") && dx::ExpandTextCodes("%%p") == dx::ExpandTextCodes("\\U+00B1") && dx::ExpandTextCodes("%%c") == dx::ExpandTextCodes("\\U+2300"),
                "the control codes and the Unicode escapes give the same symbols");
  struct S { const char* name; unsigned cp; };
  const S menu[] = {{"Degrees", 0xB0}, {"Plus/Minus", 0xB1}, {"Diameter", 0x2300}, {"Almost Equal", 0x2248}, {"Angle", 0x2220}, {"Centerline", 0x2104}, {"Delta", 0x394}, {"Electrical Phase", 0x278},
                    {"Identity", 0x2261}, {"Not Equal", 0x2260}, {"Ohm", 0x2126}, {"Omega", 0x3A9}, {"Property Line", 0x214A}, {"Subscript 2", 0x2082}, {"Squared", 0xB2}, {"Cubed", 0xB3}};
  for (const S& m : menu) d8test::Check(dx::SymbolCodePoint(m.name) == m.cp, (std::string("symbol '") + m.name + "' is U+" + std::to_string(m.cp)).c_str());
  d8test::Check(dx::SymbolCodePoint("ohm") == 0x2126 && dx::SymbolCodePoint("OMEGA") == 0x3A9 && dx::SymbolCodePoint("nothing") == 0 && dx::SymbolCodePoint("") == 0, "names ignore case; an unknown name is 0");
  d8test::Check(dx::SymbolCodePoint("Ohm") != dx::SymbolCodePoint("Omega") && dx::SymbolCodePoint("Squared") != dx::SymbolCodePoint("Cubed"), "ohm and omega, squared and cubed are different symbols");
}

// D8-AUTOCAD-EXPRESS-0033 (narrowed): calendar <-> Julian date on the Gregorian calendar and the weekday of a Julian day. Published values (Meeus, Astronomical Algorithms, chapter 7, and the
// modified-Julian epoch): 2000-01-01 12:00 = 2451545.0; 1999-01-01 0h = 2451179.5; 1987-01-27 0h = 2446822.5; 1987-06-19 12h = 2446966.0; 1988-01-27 0h = 2447187.5; 1988-06-19 12h = 2447332.0;
// 1900-01-01 0h = 2415020.5; 1600-01-01 0h = 2305447.5; 1600-12-31 0h = 2305812.5; 1957-10-04 19:26:24 (day 4.81) = 2436116.31; 1970-01-01 0h = 2440587.5; 1858-11-17 0h = 2400000.5.
// Weekdays (0 Sunday): 2000-01-01 Saturday (6), 1970-01-01 Thursday (4), 1957-10-04 Friday (5), 2024-02-29 Thursday (4), 1900-03-01 Thursday (4), 2000-02-29 Tuesday (2), 1969-07-20 Sunday (0).
// Leap years: 2000 has 29 February (the step from 28 February to 1 March is 2 days), 1900 and 2100 do not (1 day).
D8_EXTRA_TEST(Sq9DraftingJulianDates) {
  struct J { int y, mo, d, h, mi, s; double jd; };
  const J t[] = {{2000, 1, 1, 12, 0, 0, 2451545.0}, {1999, 1, 1, 0, 0, 0, 2451179.5}, {1987, 1, 27, 0, 0, 0, 2446822.5}, {1987, 6, 19, 12, 0, 0, 2446966.0}, {1988, 1, 27, 0, 0, 0, 2447187.5},
                 {1988, 6, 19, 12, 0, 0, 2447332.0}, {1900, 1, 1, 0, 0, 0, 2415020.5}, {1600, 1, 1, 0, 0, 0, 2305447.5}, {1600, 12, 31, 0, 0, 0, 2305812.5}, {1957, 10, 4, 19, 26, 24, 2436116.31},
                 {1970, 1, 1, 0, 0, 0, 2440587.5}, {1858, 11, 17, 0, 0, 0, 2400000.5}};
  for (const J& r : t) {
    const std::string w = std::to_string(r.y) + "-" + std::to_string(r.mo) + "-" + std::to_string(r.d) + " " + std::to_string(r.h) + ":" + std::to_string(r.mi) + ":" + std::to_string(r.s);
    d8test::Check(Near(dx::CalendarToJulian(r.y, r.mo, r.d, r.h, r.mi, r.s), r.jd, 1e-7), (w + " is Julian day " + std::to_string(r.jd)).c_str());
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    double s = 0;
    dx::JulianToCalendar(r.jd, y, mo, d, h, mi, s);
    d8test::Check(y == r.y && mo == r.mo && d == r.d && h == r.h && mi == r.mi && Near(s, r.s, 2e-3), (std::to_string(r.jd) + " is " + w).c_str());
  }
  d8test::Check(Near(dx::CalendarToJulian(2000, 1, 1, 12, 0, 30.5) - dx::CalendarToJulian(2000, 1, 1, 12, 0, 0), 30.5 / 86400.0, 1e-9) &&
                    Near(dx::CalendarToJulian(2000, 1, 1, 13, 30, 0) - dx::CalendarToJulian(2000, 1, 1, 12, 0, 0), 1.5 / 24.0, 1e-9),
                "30.5 seconds and 1 h 30 min are 30.5/86400 and 1.5/24 of a day");
  {  // years before 1: the 400-year Gregorian cycle is 146097 days and 0001-01-01 is 1721425.5 (the proleptic calendar; the year before 1 is 0, a leap year)
    d8test::Check(Near(dx::CalendarToJulian(1, 1, 1, 0, 0, 0), 1721425.5, 1e-9) && Near(dx::CalendarToJulian(0, 1, 1, 0, 0, 0), 1721059.5, 1e-9) && Near(dx::CalendarToJulian(-400, 1, 1, 0, 0, 0), 1574962.5, 1e-9) &&
                      Near(dx::CalendarToJulian(-800, 1, 1, 0, 0, 0), 1428865.5, 1e-9) && Near(dx::CalendarToJulian(401, 1, 1, 0, 0, 0), 1721425.5 + 146097, 1e-9),
                  "0001-01-01 is 1721425.5, 0000-01-01 is 1721059.5 and one 400-year cycle (146097 days) earlier or later gives -400, -800 and 401");
    d8test::Check(Near(dx::CalendarToJulian(-400, 3, 1, 0, 0, 0), 1574962.5 + 60, 1e-9) && Near(dx::CalendarToJulian(-800, 3, 1, 0, 0, 0), 1428865.5 + 60, 1e-9) && Near(dx::CalendarToJulian(-401, 3, 1, 0, 0, 0), 1574962.5 - 365 + 59, 1e-9),
                  "from March of year -400 (a leap year, 31 + 29 days after 1 January) and -800 the date is 60 days after its 1 January; -401 is not a leap year (365 days, March is 59 days in)");
    int y, mo, d, h, mi;
    double s;
    dx::JulianToCalendar(1574962.5 + 60, y, mo, d, h, mi, s);
    d8test::Check(y == -400 && mo == 3 && d == 1 && h == 0, "Julian day 1575022.5 is -400-03-01");
    dx::JulianToCalendar(1574962.5, y, mo, d, h, mi, s);
    d8test::Check(y == -400 && mo == 1 && d == 1 && h == 0 && mi == 0 && s == 0, "Julian day 1574962.5 is -400-01-01 00:00:00");
    dx::JulianToCalendar(1428865.5 + 59, y, mo, d, h, mi, s);
    d8test::Check(y == -800 && mo == 2 && d == 29 && h == 0, "-800 is a leap year: 59 days after its 1 January is 29 February");
  }
  d8test::Check(Near(dx::CalendarToJulian(2000, 3, 1, 0, 0, 0) - dx::CalendarToJulian(2000, 2, 28, 0, 0, 0), 2, 1e-9) && Near(dx::CalendarToJulian(1900, 3, 1, 0, 0, 0) - dx::CalendarToJulian(1900, 2, 28, 0, 0, 0), 1, 1e-9) &&
                    Near(dx::CalendarToJulian(2100, 3, 1, 0, 0, 0) - dx::CalendarToJulian(2100, 2, 28, 0, 0, 0), 1, 1e-9) && Near(dx::CalendarToJulian(2024, 3, 1, 0, 0, 0) - dx::CalendarToJulian(2024, 2, 28, 0, 0, 0), 2, 1e-9),
                "28 February to 1 March: 2 days in 2000 and 2024, 1 day in 1900 and 2100");
  d8test::Check(Near(dx::CalendarToJulian(2001, 1, 1, 0, 0, 0) - dx::CalendarToJulian(2000, 1, 1, 0, 0, 0), 366, 1e-9) && Near(dx::CalendarToJulian(2002, 1, 1, 0, 0, 0) - dx::CalendarToJulian(2001, 1, 1, 0, 0, 0), 365, 1e-9) &&
                    Near(dx::CalendarToJulian(2000, 1, 1, 0, 0, 0) - dx::CalendarToJulian(1999, 12, 31, 0, 0, 0), 1, 1e-9) && Near(dx::CalendarToJulian(2000, 3, 1, 0, 0, 0) - dx::CalendarToJulian(2000, 1, 1, 0, 0, 0), 60, 1e-9),
                "lengths of the years 2000 (366), 2001 (365), one day across New Year, 60 days from 1 January to 1 March 2000");
  {  // the round trip over a long sweep
    bool ok = true;
    for (double jd = 2400000.5; jd < 2500000.0; jd += 137.6180339) {
      int y, mo, d, h, mi;
      double s;
      dx::JulianToCalendar(jd, y, mo, d, h, mi, s);
      ok = ok && mo >= 1 && mo <= 12 && d >= 1 && d <= 31 && h >= 0 && h < 24 && mi >= 0 && mi < 60 && s >= 0 && s < 60 + 1e-9 && Near(dx::CalendarToJulian(y, mo, d, h, mi, s), jd, 2e-8);
    }
    d8test::Check(ok, "calendar -> Julian recovers every Julian day of a sweep from 1858 to 2132 (within 2e-8 day)");
  }
  struct W { int y, mo, d, wd; };
  const W wk[] = {{2000, 1, 1, 6}, {1970, 1, 1, 4}, {1957, 10, 4, 5}, {2024, 2, 29, 4}, {1900, 3, 1, 4}, {2000, 2, 29, 2}, {1969, 7, 20, 0}};
  for (const W& w : wk)
    d8test::Check(dx::JulianWeekday(dx::CalendarToJulian(w.y, w.mo, w.d, 0, 0, 0)) == w.wd && dx::JulianWeekday(dx::CalendarToJulian(w.y, w.mo, w.d, 23, 59, 59)) == w.wd,
                  ("weekday of " + std::to_string(w.y) + "-" + std::to_string(w.mo) + "-" + std::to_string(w.d) + " is " + std::to_string(w.wd)).c_str());
  d8test::Check(dx::JulianWeekday(2451544.5) == 6 && dx::JulianWeekday(2451545.4999) == 6 && dx::JulianWeekday(2451545.5) == 0 && dx::JulianWeekday(2451546.5) == 1 && dx::JulianWeekday(2451550.5) == 5,
                "weekday changes at midnight (Julian day .5): Saturday until 2451545.5, then Sunday, Monday; 2451550.5 is Friday");
  d8test::Check(dx::JulianWeekday(2305447.5) == 6 && dx::JulianWeekday(2400000.5) == 3, "1600-01-01 was a Saturday (6) and 1858-11-17 a Wednesday (3)");
  {  // seconds of the day carry into the next date
    int y, mo, d, h, mi;
    double s;
    dx::JulianToCalendar(2451545.5 - 1e-9, y, mo, d, h, mi, s);  // 0.0000864 s before midnight rounds to the millisecond
    d8test::Check(y == 2000 && mo == 1 && d == 2 && h == 0 && mi == 0 && s == 0, "a time within half a millisecond of midnight is shown as 00:00:00 of the next day");
    dx::JulianToCalendar(2451545.5 + 0.25, y, mo, d, h, mi, s);
    d8test::Check(y == 2000 && mo == 1 && d == 2 && h == 6 && mi == 0 && Near(s, 0, 1e-3), "2451545.75 is 2000-01-02 06:00:00");
  }
}

// D8-AUTOCAD-SNAP-0040 (narrowed): the 2D isometric planes cycle Left -> Top -> Right -> Left with Ctrl+E or F5. In isometric drawing the axes are at 30, 90 and 150 degrees; the Top plane
// holds 30 and 150, the Left plane 90 and 150, the Right plane 30 and 90; the cursor, snap, grid and polar angles follow the two axes of the plane (both senses), otherwise 0 and 90. A circle in a
// plane projects to an ellipse whose major axis is perpendicular to the projected normal of that plane: the normal of the Top plane is the vertical (90 degrees), so 0; of the Right plane the
// 150 degree axis, so 60; of the Left plane the 30 degree axis, so 120. Orthogonal cursor: the offset is projected onto the nearer axis. Paper, Right plane, offset (10,2): along 30 degrees
// 10 cos 30 + 2 sin 30 = 5 sqrt3 + 1 = 9.660254, point ((15 + sqrt3)/2, (5 sqrt3 + 1)/2) = (8.366025, 4.830127); Left plane, offset (-5,1): along 150 degrees
// 5 cos 30 + sin 30 = (5 sqrt3 + 1)/2, point (-(15 + sqrt3)/4, (5 sqrt3 + 1)/4) = (-4.183013, 2.415064); Top plane, offset (0,10): equally near both axes, the first (30 degrees) is taken: (5 cos 30, 5 sin 30).
D8_EXTRA_TEST(Sq9DraftingIsometricPlanes) {
  using P = dx::IsoPlane;
  d8test::Check(dx::NextIsoPlane(P::Left) == P::Top && dx::NextIsoPlane(P::Top) == P::Right && dx::NextIsoPlane(P::Right) == P::Left, "planes cycle Left -> Top -> Right -> Left");
  d8test::Check(dx::NextIsoPlane(dx::NextIsoPlane(dx::NextIsoPlane(P::Top))) == P::Top, "three steps return to the start");
  d8test::Check(dx::IsIsoPlaneKey("Ctrl+E") && dx::IsIsoPlaneKey("ctrl+e") && dx::IsIsoPlaneKey("F5") && dx::IsIsoPlaneKey("f5") && !dx::IsIsoPlaneKey("F4") && !dx::IsIsoPlaneKey("F6") && !dx::IsIsoPlaneKey("Ctrl+R") &&
                    !dx::IsIsoPlaneKey("E") && !dx::IsIsoPlaneKey(""),
                "Ctrl+E and F5 cycle the plane; F4, F6, Ctrl+R, E and nothing do not");
  struct Ax { P p; double a1, a2; };
  const Ax axes[] = {{P::Top, 30, 150}, {P::Left, 90, 150}, {P::Right, 30, 90}};
  for (const Ax& a : axes) {
    double x = -1, y = -1;
    dx::CursorAxesDeg(true, a.p, x, y);
    d8test::Check(x == a.a1 && y == a.a2, ("isometric plane axes " + std::to_string(a.a1) + " and " + std::to_string(a.a2)).c_str());
    dx::CursorAxesDeg(false, a.p, x, y);
    d8test::Check(x == 0 && y == 90, "without isometric snap the axes are 0 and 90 whatever the plane");
  }
  {
    const std::vector<double> top = {30, 150, 210, 330}, left = {90, 150, 270, 330}, right = {30, 90, 210, 270}, rect = {0, 90, 180, 270};
    d8test::Check(dx::PolarAnglesDeg(true, P::Top) == top && dx::PolarAnglesDeg(true, P::Left) == left && dx::PolarAnglesDeg(true, P::Right) == right && dx::PolarAnglesDeg(false, P::Right) == rect,
                  "polar angles: Top 30, 150, 210, 330; Left 90, 150, 270, 330; Right 30, 90, 210, 270; no isometric snap 0, 90, 180, 270");
  }
  d8test::Check(dx::IsocircleMajorAxisDeg(P::Top) == 0 && dx::IsocircleMajorAxisDeg(P::Right) == 60 && dx::IsocircleMajorAxisDeg(P::Left) == 120, "isocircle major axes: Top 0, Right 60, Left 120 degrees");
  const double s3 = std::sqrt(3.0);
  double ox = 0, oy = 0;
  dx::IsoConstrain(true, P::Right, 0, 0, 10, 2, ox, oy);
  d8test::Check(Near(ox, (15 + s3) / 2, 1e-12) && Near(oy, (5 * s3 + 1) / 2, 1e-12), "Right plane, offset (10,2): along the 30 degree axis to (8.366025, 4.830127)");
  dx::IsoConstrain(true, P::Right, 0, 0, 1, 10, ox, oy);
  d8test::Check(Near(ox, 0, 1e-12) && Near(oy, 10, 1e-12), "Right plane, offset (1,10): along the vertical axis to (0,10)");
  dx::IsoConstrain(true, P::Right, 0, 0, -10, -2, ox, oy);
  d8test::Check(Near(ox, -(15 + s3) / 2, 1e-12) && Near(oy, -(5 * s3 + 1) / 2, 1e-12), "Right plane, offset (-10,-2): the opposite sense of the same axis");
  dx::IsoConstrain(true, P::Left, 0, 0, -5, 1, ox, oy);
  d8test::Check(Near(ox, -(15 + s3) / 4, 1e-12) && Near(oy, (5 * s3 + 1) / 4, 1e-12), "Left plane, offset (-5,1): along the 150 degree axis to (-4.183013, 2.415064)");
  dx::IsoConstrain(true, P::Left, 0, 0, 0.5, 8, ox, oy);
  d8test::Check(Near(ox, 0, 1e-12) && Near(oy, 8, 1e-12), "Left plane, offset (0.5,8): nearer the vertical axis (8 against 3.567 along 150 degrees), so (0,8)");
  dx::IsoConstrain(true, P::Top, 0, 0, 0, 10, ox, oy);
  d8test::Check(Near(ox, 5 * s3 / 2, 1e-12) && Near(oy, 2.5, 1e-12), "Top plane, offset (0,10): a tie between 30 and 150 degrees goes to the first axis: (4.330127, 2.5)");
  dx::IsoConstrain(true, P::Top, 1, 2, 11, 2, ox, oy);
  d8test::Check(Near(ox, 1 + 10 * (s3 / 2) * (s3 / 2), 1e-12) && Near(oy, 2 + 10 * (s3 / 2) * 0.5, 1e-12), "Top plane from base (1,2), offset (10,0): along 30 degrees (offset 10 cos 30 = 8.660254) to (8.5, 6.330127)");
  dx::IsoConstrain(false, P::Right, 0, 0, 3, 1, ox, oy);
  d8test::Check(Near(ox, 3, 1e-12) && Near(oy, 0, 1e-12), "no isometric snap: ortho keeps the horizontal part: (3,0)");
  dx::IsoConstrain(false, P::Left, 1, 1, 2, 4, ox, oy);
  d8test::Check(Near(ox, 1, 1e-12) && Near(oy, 4, 1e-12), "no isometric snap, base (1,1), offset (1,3): vertical part: (1,4)");
}

// D8-AUTOCAD-CENSUS-0983 (narrowed): the snap angle rotates the snap lattice (and with it the grid) about the base point; nodes are base + i x sx x u + j x sy x v with u = (cos a, sin a),
// v = (-sin a, cos a); the cursor goes to the nearest node. Paper: angle 30, spacing 1, base 0: cursor (2.1,1.3): along u 2.1 cos 30 + 1.3 sin 30 = 2.4687 -> 2, along v -1.05 + 1.1258 = 0.0758 -> 0, so
// the node 2u = (sqrt3, 1) = (1.7320508, 1); angle 90: cursor (0.3,2.4): along u 2.4 -> 2, along v -0.3 -> 0: node (0,2); angle 0, spacing (2, 0.5): cursor (3.1,0.8): 1.55 -> 2 and 1.6 -> 2: node (4, 1);
// angle 45, cursor (1,0): along u 0.7071 -> 1, along v -0.7071 -> -1: node u - v = (sqrt2, 0). A spacing that is zero or negative has no lattice.
D8_EXTRA_TEST(Sq9DraftingSnapRotationAngle) {
  double ox = 99, oy = 99;
  d8test::Check(dx::SnapToRotatedGrid(2.1, 1.3, 0, 0, 1, 1, 30, ox, oy) && Near(ox, std::sqrt(3.0), 1e-12) && Near(oy, 1.0, 1e-12), "angle 30: cursor (2.1,1.3) snaps to (sqrt3, 1)");
  d8test::Check(dx::SnapToRotatedGrid(0.3, 2.4, 0, 0, 1, 1, 90, ox, oy) && Near(ox, 0, 1e-12) && Near(oy, 2, 1e-12), "angle 90: cursor (0.3,2.4) snaps to (0,2)");
  d8test::Check(dx::SnapToRotatedGrid(3.1, 0.8, 0, 0, 2, 0.5, 0, ox, oy) && Near(ox, 4, 1e-12) && Near(oy, 1, 1e-12), "angle 0, spacing 2 x 0.5: cursor (3.1,0.8) snaps to (4,1)");
  d8test::Check(dx::SnapToRotatedGrid(1, 0, 0, 0, 1, 1, 45, ox, oy) && Near(ox, std::sqrt(2.0), 1e-12) && Near(oy, 0, 1e-12), "angle 45: cursor (1,0) snaps to (sqrt2, 0)");
  d8test::Check(dx::SnapToRotatedGrid(1, 0, 0, 0, 1, 1, 0, ox, oy) && Near(ox, 1, 1e-12) && Near(oy, 0, 1e-12), "angle 0 and a point on a node: unchanged");
  d8test::Check(dx::SnapToRotatedGrid(-2.1, -1.3, 0, 0, 1, 1, 30, ox, oy) && Near(ox, -std::sqrt(3.0), 1e-12) && Near(oy, -1.0, 1e-12), "angle 30: the opposite quadrant gives the opposite node");
  d8test::Check(dx::SnapToRotatedGrid(0, 3.4, 0, 0, 1, 1, -90, ox, oy) && Near(ox, 0, 1e-12) && Near(oy, 3, 1e-12), "angle -90: u = (0,-1), v = (1,0): cursor (0,3.4) is -3.4 along u -> -3 and 0 along v: node -3u = (0,3)");
  d8test::Check(dx::SnapToRotatedGrid(3.1, 3.3, 1, 2, 1, 1, 30, ox, oy) && Near(ox, 1 + std::sqrt(3.0), 1e-12) && Near(oy, 3.0, 1e-12), "angle 30 about base (1,2): cursor (3.1,3.3) is 2.1,1.3 from the base and snaps to base + 2u = (1 + sqrt3, 3)");
  d8test::Check(dx::SnapToRotatedGrid(1.3, 1.1, 0, 0, 0.5, 2, 90, ox, oy) && Near(ox, 2, 1e-12) && Near(oy, 1, 1e-12),
                "angle 90, spacing 0.5 along u and 2 along v: cursor (1.3,1.1) is 2.2 -> 2 steps of 0.5 along u = (0,1) and -0.65 -> -1 step of 2 along v = (-1,0): node (2,1)");
  ox = 7;
  oy = 8;
  d8test::Check(!dx::SnapToRotatedGrid(1, 1, 0, 0, 0, 1, 30, ox, oy) && !dx::SnapToRotatedGrid(1, 1, 0, 0, 1, -1, 30, ox, oy) && !dx::SnapToRotatedGrid(1, 1, 0, 0, 1, 0, 30, ox, oy) && ox == 7 && oy == 8,
                "a zero or negative spacing on either axis gives no snap point and leaves the output alone");
}

// D8-AUTOCAD-CENSUS-0985 (narrowed): the snap base point (here its Y part) is the origin of the snap lattice: with base y 0.25 and spacing 1 along an unrotated lattice the nodes are at y = 0.25 + j.
// Paper: base (0, 0.25), cursor (3.4, 2.7): along x 3.4 -> 3; along y 2.45 -> 2: node (3, 2.25); with base y 0 the same cursor gives (3, 3). Rotated 90 degrees about base (1,2): cursor (1.3, 4.4): offset
// (0.3, 2.4), along u = (0,1) 2.4 -> 2, along v = (-1,0) -0.3 -> 0: node (1,4). Base (0.5, 0.25) spacing (2,2): cursor (4.4, 3.1): offset (3.9, 2.85): 1.95 -> 2, 1.425 -> 1: node (0.5 + 4, 0.25 + 2) = (4.5, 2.25).
D8_EXTRA_TEST(Sq9DraftingSnapYBase) {
  double ox = 0, oy = 0;
  d8test::Check(dx::SnapToRotatedGrid(3.4, 2.7, 0, 0.25, 1, 1, 0, ox, oy) && Near(ox, 3, 1e-12) && Near(oy, 2.25, 1e-12), "base y 0.25: cursor (3.4,2.7) snaps to (3, 2.25)");
  d8test::Check(dx::SnapToRotatedGrid(3.4, 2.7, 0, 0, 1, 1, 0, ox, oy) && Near(ox, 3, 1e-12) && Near(oy, 3, 1e-12), "base y 0: the same cursor snaps to (3, 3)");
  d8test::Check(dx::SnapToRotatedGrid(3.4, 2.7, 0, -0.25, 1, 1, 0, ox, oy) && Near(ox, 3, 1e-12) && Near(oy, 2.75, 1e-12), "base y -0.25: nodes at y = -0.25 + j: (3, 2.75)");
  d8test::Check(dx::SnapToRotatedGrid(1.3, 4.4, 1, 2, 1, 1, 90, ox, oy) && Near(ox, 1, 1e-12) && Near(oy, 4, 1e-12), "rotated 90 degrees about base (1,2): cursor (1.3,4.4) snaps to (1,4)");
  d8test::Check(dx::SnapToRotatedGrid(4.4, 3.1, 0.5, 0.25, 2, 2, 0, ox, oy) && Near(ox, 4.5, 1e-12) && Near(oy, 2.25, 1e-12), "base (0.5, 0.25), spacing 2: cursor (4.4,3.1) snaps to (4.5, 2.25)");
  d8test::Check(dx::SnapToRotatedGrid(1.3, 2.2, 0, 0.25, 1, 1, 30, ox, oy) && Near(ox, 2 * (std::sqrt(3.0) / 2) - 0.5, 1e-12) && Near(oy, 0.25 + 2 * 0.5 + std::sqrt(3.0) / 2, 1e-12),
                "base y 0.25, angle 30: cursor (1.3,2.2) is 2.10 along u and 1.04 along v from the base and snaps to base + 2u + v = (sqrt3 - 0.5, 1.25 + sqrt3/2)");
  d8test::Check(dx::SnapToRotatedGrid(0.5, 0.25, 0.5, 0.25, 2, 3, 17, ox, oy) && Near(ox, 0.5, 1e-12) && Near(oy, 0.25, 1e-12), "the base point itself is a node whatever the spacing and angle");
  d8test::Check(dx::SnapToRotatedGrid(4.4, 3.1, 0.5, 0.25, 2, 0.5, 0, ox, oy) && Near(ox, 4.5, 1e-12) && Near(oy, 3.25, 1e-12), "base (0.5, 0.25), spacing 2 x 0.5: cursor (4.4,3.1) snaps to (4.5, 3.25)");
  d8test::Check(dx::SnapToRotatedGrid(2.1, 1.55, 0, 0.25, 1, 1, 30, ox, oy) && Near(ox, std::sqrt(3.0), 1e-12) && Near(oy, 1.25, 1e-12), "base y 0.25, angle 30: cursor (2.1,1.55) is 2.1,1.3 from the base and snaps to base + 2u = (sqrt3, 1.25)");
  ox = 7;
  oy = 8;
  d8test::Check(!dx::SnapToRotatedGrid(1, 1, 0, 0.25, 1, 0, 0, ox, oy) && !dx::SnapToRotatedGrid(1, 1, 0, 0.25, 0, 1, 0, ox, oy) && !dx::SnapToRotatedGrid(1, 1, 0, 0.25, -1, 1, 0, ox, oy) && !dx::SnapToRotatedGrid(1, 1, 0, 0.25, 1, -1, 0, ox, oy) && ox == 7 && oy == 8,
                "no snap point for a zero or negative spacing, outputs untouched");
  d8test::Check(dx::SnapToRotatedGrid(10, 10.2, 0, 0.25, 0.5, 0.5, 0, ox, oy) && Near(ox, 10, 1e-12) && Near(oy, 10.25, 1e-12), "spacing 0.5 with base y 0.25: nodes at 0.25, 0.75, ...: cursor y 10.2 snaps to 10.25");
}

// D8-AUTOCAD-LAYER-0054 (narrowed): a LIN file holds definitions: a line "*NAME,description" and a pattern line "A,e1,e2,..." (alignment A) where a positive length is a dash, a negative length a space and
// 0 a dot; lines beginning with ';' are comments; a definition with no pattern line, with a pattern that is not alignment A, or with a non-number is not loaded; names are looked up without regard
// to case. Paper: A,.5,-.25,.5,-.25,0,-.25 has two dashes of 0.5, three spaces of 0.25 and one dot, one repeat is 0.5 + 0.25 + 0.5 + 0.25 + 0 + 0.25 = 1.75; A,1.25,-.25,0,-.25 repeats every 1.75.
D8_EXTRA_TEST(Sq9DraftingLinFileDefinitions) {
  const std::string text =
      "; user linetypes\n"
      "*BORDER,Border __ __ . __ __ .\n"
      "A,.5,-.25,.5,-.25,0,-.25\n"
      "\n"
      "*DASHDOT, Dash dot, with comma\n"
      "  A,1.25,-.25,0,-.25  \n"
      "; a definition without a pattern follows\n"
      "*BAD,no pattern\n"
      "*WRONG,other alignment\n"
      "B,1,-1\n"
      "*NUM,bad number\n"
      "A,1,x\n"
      "*LAST\n"
      "A,2,-1\n"
      "A,9,-9\n"
      "stray text outside any definition\n"
      "*CMT,comment between name and pattern\n"
      "; a note\n"
      "A,4,-2\n"
      "*TRAILING,missing value\n"
      "A,1,\n"
      "A,3,-3\n";
  const std::vector<dx::Linetype> l = dx::ParseLin(text);
  d8test::Check(l.size() == 4, "four of the nine definitions load, stray lines between definitions are ignored");
  if (l.size() != 4) return;
  const std::vector<double> border = {0.5, -0.25, 0.5, -0.25, 0, -0.25}, dashdot = {1.25, -0.25, 0, -0.25}, last = {2, -1};
  d8test::Check(l[0].name == "BORDER" && l[0].description == "Border __ __ . __ __ ." && l[0].pattern == border, "BORDER: name, description and the six pattern lengths");
  d8test::Check(l[1].name == "DASHDOT" && l[1].description == "Dash dot, with comma" && l[1].pattern == dashdot, "DASHDOT: the description is everything after the first comma; blanks around the pattern line are fine");
  d8test::Check(l[2].name == "LAST" && l[2].description.empty() && l[2].pattern == last, "LAST: no description");
  d8test::Check(l[3].name == "CMT" && l[3].description == "comment between name and pattern" && l[3].pattern == std::vector<double>({4, -2}), "CMT: a comment line between the name line and the pattern line is skipped");
  d8test::Check(Near(dx::LinPatternLength(l[0].pattern), 1.75, 1e-12) && Near(dx::LinPatternLength(l[1].pattern), 1.75, 1e-12) && Near(dx::LinPatternLength(l[2].pattern), 3, 1e-12),
                "one repeat is 1.75, 1.75 and 3 long");
  d8test::Check(Near(dx::LinPatternLength(l[3].pattern), 6, 1e-12) && Near(dx::LinPatternLength({0, -0.5}), 0.5, 1e-12) && dx::LinPatternLength({}) == 0, "CMT repeats every 6; a dot and a space of 0.5 repeat every 0.5; no lengths give 0");
  int dashes = 0, spaces = 0, dots = 0;
  for (double e : l[0].pattern) { if (e > 0) ++dashes; else if (e < 0) ++spaces; else ++dots; }
  d8test::Check(dashes == 2 && spaces == 3 && dots == 1, "BORDER has 2 dashes, 3 spaces and 1 dot");
  d8test::Check(dx::FindLinetype(l, "border") == &l[0] && dx::FindLinetype(l, "DashDot") == &l[1] && dx::FindLinetype(l, "last") == &l[2], "names are found without regard to case");
  d8test::Check(dx::FindLinetype(l, "BAD") == nullptr && dx::FindLinetype(l, "WRONG") == nullptr && dx::FindLinetype(l, "NUM") == nullptr && dx::FindLinetype(l, "TRAILING") == nullptr && dx::FindLinetype(l, "") == nullptr,
                "BAD (no pattern), WRONG (alignment B), NUM (a letter), TRAILING (an empty value) and the empty name are not loaded");
  {
    const std::vector<dx::Linetype> t = dx::ParseLin("  *  PADDED NAME , \t padded text  \t \n \t A,1 , -0.5 \t \n");
    d8test::Check(t.size() == 1 && t[0].name == "PADDED NAME" && t[0].description == "padded text" && t[0].pattern == std::vector<double>({1, -0.5}),
                  "blanks and tabs around the name, the description and the pattern values are removed (inner blanks of a name stay)");
  }
  d8test::Check(dx::ParseLin("").empty() && dx::ParseLin("; only a comment\n").empty() && dx::ParseLin("*X,d\n").empty() && dx::ParseLin("A,1,-1\n").empty(), "empty text, a comment, a name without a pattern, a pattern without a name: nothing loads");
  const std::vector<dx::Linetype> one = dx::ParseLin("*one,d\r\na,3,-1.5\r\n");
  d8test::Check(one.size() == 1 && one[0].name == "one" && one[0].pattern == std::vector<double>({3, -1.5}), "Windows line ends and a lower-case 'a' alignment letter are read");
  const std::vector<dx::Linetype> dot = dx::ParseLin("*DOT,dots\nA,0,-0.5\n");
  d8test::Check(dot.size() == 1 && dot[0].pattern == std::vector<double>({0, -0.5}), "a pattern may start with a dot (0)");
  d8test::Check(dx::ParseLin("*A,x\nA,1,-1\n; c\n*B,y\n; c2\nA,2,-2\n").size() == 2, "comments between definitions and inside one do not matter");
}

// D8-AUTOCAD-LAYER-0047 (narrowed): the linetype command lists the linetypes of a chosen LIN file (in file order), creates a new simple linetype in a LIN file: "*NAME,description" (description up to
// 47 characters) and the A-type pattern line, appended after what is there (a name already in the file is refused), and sets one of the loaded linetypes as current (BYLAYER, BYBLOCK and CONTINUOUS
// always). Paper: name DASHX, description "Dash X", pattern 0.5,-0.25 writes "*DASHX,Dash X" and "A,0.5,-0.25".
D8_EXTRA_TEST(Sq9DraftingLinetypeCommand) {
  d8test::Check(dx::FormatLinDefinition("DASHX", "Dash X", {0.5, -0.25}) == "*DASHX,Dash X\nA,0.5,-0.25\n", "DASHX: '*DASHX,Dash X' and 'A,0.5,-0.25'");
  d8test::Check(dx::FormatLinDefinition("DOTS", "", {0, -0.5}) == "*DOTS,\nA,0,-0.5\n" && dx::FormatLinDefinition("N", "d", {1.25, -0.125, 0, -0.125}) == "*N,d\nA,1.25,-0.125,0,-0.125\n",
                "an empty description and a pattern with a dot are written as given");
  const std::string d47(47, 'x'), d48(48, 'x');
  d8test::Check(!dx::FormatLinDefinition("N", d47, {1, -1}).empty() && dx::FormatLinDefinition("N", d48, {1, -1}).empty(), "a description of 47 characters is accepted, 48 refused");
  d8test::Check(dx::FormatLinDefinition("", "d", {1, -1}).empty() && dx::FormatLinDefinition("A,B", "d", {1, -1}).empty() && dx::FormatLinDefinition("A\nB", "d", {1, -1}).empty() &&
                    dx::FormatLinDefinition("N", "d\ne", {1, -1}).empty() && dx::FormatLinDefinition("N", "d", {}).empty(),
                "an empty name, a name with a comma or a line break, a description with a line break and an empty pattern are refused");
  {  // what is written can be loaded again
    const std::vector<double> p = {0.75, -0.125, 0, -0.125, 2, -0.5};
    const std::vector<dx::Linetype> back = dx::ParseLin(dx::FormatLinDefinition("RT", "round trip", p));
    d8test::Check(back.size() == 1 && back[0].name == "RT" && back[0].description == "round trip" && back[0].pattern == p, "a written definition loads back with the same name, description and pattern");
  }
  std::string file = "; library\n*A,first\nA,1,-1\n";
  d8test::Check(dx::AppendLinetype(file, "DASHX", "Dash X", {0.5, -0.25}) && file == "; library\n*A,first\nA,1,-1\n*DASHX,Dash X\nA,0.5,-0.25\n", "appended after the existing definitions");
  const std::string before = file;
  d8test::Check(!dx::AppendLinetype(file, "dashx", "again", {1, -1}) && file == before, "a name that is already in the file (any case) is refused and the file is unchanged");
  d8test::Check(!dx::AppendLinetype(file, "NEW", d48, {1, -1}) && !dx::AppendLinetype(file, "NEW", "d", {}) && file == before, "a refused definition leaves the file unchanged");
  std::string no_newline = "*A,first\nA,1,-1";
  d8test::Check(dx::AppendLinetype(no_newline, "B", "second", {2, -1}) && no_newline == "*A,first\nA,1,-1\n*B,second\nA,2,-1\n", "a file without a final line end gets one before the new definition");
  std::string empty;
  d8test::Check(dx::AppendLinetype(empty, "ONLY", "", {1, -1}) && empty == "*ONLY,\nA,1,-1\n", "an empty file takes the definition");
  const std::vector<dx::Linetype> list = dx::ParseLin(file);
  d8test::Check(list.size() == 2 && list[0].name == "A" && list[1].name == "DASHX", "listing the file gives A then DASHX, in file order");
  sv::Store s(false);
  d8test::Check(s.Str("CELTYPE") == "BYLAYER" && dx::SetCurrentLinetype(s, list, "dashx") && s.Str("CELTYPE") == "DASHX", "set current: 'dashx' is loaded, CELTYPE becomes DASHX");
  d8test::Check(!dx::SetCurrentLinetype(s, list, "HIDDEN") && s.Str("CELTYPE") == "DASHX", "a linetype that is not loaded is refused and CELTYPE stays DASHX");
  d8test::Check(dx::SetCurrentLinetype(s, list, "ByBlock") && s.Str("CELTYPE") == "BYBLOCK" && dx::SetCurrentLinetype(s, {}, "continuous") && s.Str("CELTYPE") == "CONTINUOUS" && dx::SetCurrentLinetype(s, {}, "bylayer") && s.Str("CELTYPE") == "BYLAYER",
                "BYBLOCK, CONTINUOUS and BYLAYER can always be set, in any case");
  d8test::Check(!dx::SetCurrentLinetype(s, {}, "") && s.Str("CELTYPE") == "BYLAYER", "an empty name is refused");
}

// D8-AUTOCAD-LAYER-0029 (narrowed): the command-line colour command sets CECOLOR from an index 1 to 255, one of the colour names red yellow green cyan blue magenta white (1 to 7), BYLAYER, BYBLOCK
// or true colour red,green,blue (each 0 to 255); the next new object has that colour. A value that is none of these is refused and the colour stays. Colour books are not covered here.
D8_EXTRA_TEST(Sq9DraftingColorCommandLine) {
  sv::Store s(false);
  d8test::Check(sv::NewObject(s).color == "BYLAYER", "the colour of a new object is BYLAYER at first");
  struct C { const char* in; const char* color; };
  const C ok[] = {{"1", "1"}, {"red", "1"}, {"3", "3"}, {"Green", "3"}, {"7", "7"}, {"white", "7"}, {"255", "255"}, {"12,34,56", "12,34,56"}, {" 10, 200 ,30 ", "10,200,30"}, {"010,5,00", "10,5,0"}, {"0,0,0", "0,0,0"}, {"255,255,255", "255,255,255"},
                  {" 7 ", "7"}, {"007", "7"}, {"0255", "255"}, {"BYBLOCK", "BYBLOCK"}, {"bylayer", "BYLAYER"}, {"yellow", "2"}, {"cyan", "4"}, {"BLUE", "5"}, {"magenta", "6"}};
  for (const C& c : ok) {
    d8test::Check(s.SetText("CECOLOR", c.in) == sv::Res::Ok && sv::NewObject(s).color == c.color, (std::string("-COLOR ") + c.in + ": new objects get '" + c.color + "'").c_str());
  }
  s.SetText("CECOLOR", "12,34,56");
  for (const char* bad : {"0", "256", "300", "-3", "1.5", "red,green", "12,34", "12,34,56,78", "12,34,300", "12,34,256", "256,0,0", "12,-1,5", "purple", "", "by layer"}) {
    d8test::Check(s.SetText("CECOLOR", bad) != sv::Res::Ok && sv::NewObject(s).color == "12,34,56", (std::string("-COLOR '") + bad + "' is refused and the colour stays 12,34,56").c_str());
  }
}

}  // namespace
