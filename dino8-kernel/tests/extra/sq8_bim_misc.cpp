// SQ8 bim: hour of the year, plot scale, typed properties, material intersection priority, composite skins and embodied-carbon assets of
// include/dino8/kernel/bim8_misc.h. Expected values are closed forms, a separate calendar computation written in this file (the public
// days-from-civil algorithm), or numbers worked out by hand in the comment above each test.
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_misc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// Days since 1970-01-01 of a civil date (public-domain proleptic Gregorian algorithm); the reference for the calendar tests.
long long DaysFromCivil(long long y, int m, int d) {
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const long long yoe = y - era * 400;
  const long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
void CivilFromDays(long long z, int& y, int& m, int& d) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const long long doe = z - era * 146097;
  const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long long yy = yoe + era * 400;
  const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long long mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = static_cast<int>(yy + (m <= 2));
}

// D8-GH-CENSUS-0191 (narrowed): convert month, day, hour and minute to the hour of the year, and back.
// Oracle: hour 0 is 1 January 00:00; the reference value of every date is (days since 1 January, from the civil-date algorithm above) x 24 + hour, in a
// non-leap year (2023, 8760 hours) and a leap year (2024, 8784 hours); minutes add m/60 (2 Jan 13:15 = 24 + 13.25 = 37.25; 1 Jan 00:30 = 0.5; 31 Dec
// 23:59 = 8759 + 59/60). 1 March 00:00 is 1416 (59 days) in a common year and 1440 (60 days) in a leap year. Refused: month 0 or 13, day 0 or past the end of
// the month (29 Feb of a common year, 30 Feb, 31 Apr), hour 24 or -1, minute 60 or -1. The inverse maps every hour of both years back to the
// reference calendar date and refuses a negative value and the year's hour count (8760 or 8784) or more.
D8_EXTRA_TEST(Sq8BimHourOfYear) {
  for (int pass = 0; pass < 2; ++pass) {
    const bool leap = pass == 1;
    const int year = leap ? 2024 : 2023;
    const long long jan1 = DaysFromCivil(year, 1, 1);
    int visited = 0, bad_fwd = 0, bad_inv = 0;
    for (int m = 1; m <= 12; ++m) {
      const int dim = static_cast<int>(DaysFromCivil(m == 12 ? year + 1 : year, m == 12 ? 1 : m + 1, 1) - DaysFromCivil(year, m, 1));
      for (int d = 1; d <= dim; ++d)
        for (int h = 0; h < 24; ++h) {
          double hoy = -1;
          const double ref = static_cast<double>((DaysFromCivil(year, m, d) - jan1) * 24 + h);
          if (!HourOfYear(m, d, h, 0, leap, hoy) || hoy != ref) ++bad_fwd;
          DateTimeParts p;
          int ry, rm, rd;
          CivilFromDays(jan1 + static_cast<long long>(ref) / 24, ry, rm, rd);
          if (!DateOfHourOfYear(ref, leap, p) || p.month != rm || p.day != rd || p.hour != h || p.minute != 0 || ry != year) ++bad_inv;
          ++visited;
        }
    }
    d8test::Check(visited == (leap ? 8784 : 8760) && bad_fwd == 0, leap ? "hour of year: every hour of a leap year matches the calendar reference (8784)" : "hour of year: every hour of a common year matches the calendar reference (8760)");
    d8test::Check(bad_inv == 0, leap ? "hour of year: the inverse of every hour of a leap year is the reference date" : "hour of year: the inverse of every hour of a common year is the reference date");
  }
  double h = -1;
  d8test::Check(HourOfYear(1, 1, 0, 0, false, h) && h == 0.0 && HourOfYear(1, 1, 1, 0, false, h) && h == 1.0, "hour of year: 1 Jan 00:00 is 0, 01:00 is 1");
  d8test::Check(HourOfYear(12, 31, 23, 0, false, h) && h == 8759.0 && HourOfYear(12, 31, 23, 0, true, h) && h == 8783.0, "hour of year: 31 Dec 23:00 is 8759 (common) and 8783 (leap)");
  d8test::Check(HourOfYear(1, 1, 0, 30, false, h) && h == 0.5 && HourOfYear(1, 2, 13, 15, false, h) && h == 37.25 && HourOfYear(12, 31, 23, 59, false, h) && Near(h, 8759.0 + 59.0 / 60.0, 1e-9), "hour of year: minutes are a fraction of an hour: 0.5, 37.25, 8759.9833");
  d8test::Check(HourOfYear(3, 1, 0, 0, false, h) && h == 1416.0 && HourOfYear(3, 1, 0, 0, true, h) && h == 1440.0, "hour of year: 1 March is hour 1416 in a common year and 1440 in a leap year");
  d8test::Check(HourOfYear(2, 29, 0, 0, true, h) && h == 1416.0 && HourOfYear(2, 28, 23, 59, false, h), "hour of year: 29 Feb exists in a leap year");
  d8test::Check(!HourOfYear(2, 29, 0, 0, false, h) && !HourOfYear(2, 30, 0, 0, true, h) && !HourOfYear(4, 31, 0, 0, false, h) && !HourOfYear(1, 32, 0, 0, false, h), "hour of year: 29 Feb (common), 30 Feb, 31 Apr and 32 Jan are refused");
  d8test::Check(!HourOfYear(0, 1, 0, 0, false, h) && !HourOfYear(13, 1, 0, 0, false, h) && !HourOfYear(1, 0, 0, 0, false, h), "hour of year: month 0, month 13 and day 0 are refused");
  d8test::Check(!HourOfYear(1, 1, 24, 0, false, h) && !HourOfYear(1, 1, -1, 0, false, h) && !HourOfYear(1, 1, 0, 60, false, h) && !HourOfYear(1, 1, 0, -1, false, h), "hour of year: hour 24, hour -1, minute 60 and minute -1 are refused");
  DateTimeParts p;
  d8test::Check(DateOfHourOfYear(37.25, false, p) && p.month == 1 && p.day == 2 && p.hour == 13 && p.minute == 15, "hour of year: 37.25 is 2 Jan 13:15");
  d8test::Check(DateOfHourOfYear(8759.0, false, p) && p.month == 12 && p.day == 31 && p.hour == 23 && DateOfHourOfYear(8783.0, true, p) && p.month == 12 && p.day == 31, "hour of year: the last hour of each year is 31 Dec 23:00");
  d8test::Check(!DateOfHourOfYear(-1.0, false, p) && !DateOfHourOfYear(8760.0, false, p) && DateOfHourOfYear(8760.0, true, p) && p.month == 12 && p.day == 31 && !DateOfHourOfYear(8784.0, true, p) && !DateOfHourOfYear(9000.0, false, p), "hour of year: negative and past-the-end hours are refused");
}

// D8-AUTOCAD-PLOT-0051: "Dino 8 must let users plot at a chosen standard scale, a custom paper-to-drawing units ratio, or Fit to Paper,
// interpreting drawing units according to the unit system."
// Oracle by hand (paper in millimetres, 1 in = 25.4 mm, 1 ft = 304.8 mm):
//  1 custom "1 mm = 10 units": 1000-unit line -> 100 mm; "1 in = 50 units": 25.4/50 = 0.508 mm per unit, a 100-unit line is 50.8 mm
//  2 a custom scale with a zero or negative amount or count, or an unknown paper unit, is refused (0)
//  3 standard 1:50: a 10 m wall in a metre drawing (10 units) = 10 x 1000 / 50 = 200 mm; the same wall in a millimetre drawing (10000 units), in a
//    centimetre drawing (1000 units) and in feet (32.8084 ft) also 200 mm; 1:1 in an inch drawing: 1 unit = 25.4 mm; 2:1 doubles; 1:100 halves 1:50
//  4 architectural 1/4" = 1'-0": 12 ft is 3 in = 76.2 mm whether the drawing is in feet (12 units) or inches (144 units); 1/8" = 1'-0" gives 38.1; 1" = 1'-0" gives 304.8
//  5 an unknown unit system gives 0; an unknown scale name is not found
//  6 Fit to Paper: extent 200 x 100 on a 400 x 300 mm printable area -> min(400/200, 300/100) = 2 mm per unit (the width fills the sheet); extent 100 x 300 on
//    400 x 300 -> min(4, 1) = 1; portrait paper 300 x 400 for 200 x 100 -> 1.5; a zero extent or zero printable area gives 0
D8_EXTRA_TEST(Sq8BimPlotScale) {
  d8test::Check(Near(CustomScaleMmPerUnit(1, "mm", 10) * 1000.0, 100.0, 1e-12) && Near(CustomScaleMmPerUnit(1, "in", 50), 0.508, 1e-12) && Near(CustomScaleMmPerUnit(1, "in", 50) * 100.0, 50.8, 1e-9), "plot scale: 1 mm = 10 units makes 1000 units 100 mm; 1 in = 50 units is 0.508 mm per unit");
  d8test::Check(CustomScaleMmPerUnit(0, "mm", 10) == 0.0 && CustomScaleMmPerUnit(-1, "mm", 10) == 0.0 && CustomScaleMmPerUnit(1, "mm", 0) == 0.0 && CustomScaleMmPerUnit(1, "mm", -5) == 0.0 && CustomScaleMmPerUnit(1, "ft", 10) == 0.0, "plot scale: a zero or negative amount or count and a paper unit other than mm or in are refused");
  const auto s50 = StandardScale("1:50");
  d8test::Check(s50 && Near(PaperLengthStandard(10.0, "m", *s50), 200.0, 1e-9) && Near(PaperLengthStandard(10000.0, "mm", *s50), 200.0, 1e-9) && Near(PaperLengthStandard(1000.0, "cm", *s50), 200.0, 1e-9) && Near(PaperLengthStandard(10000.0 / 304.8, "ft", *s50), 200.0, 1e-9), "plot scale: 1:50 plots a 10 m wall at 200 mm in m, mm, cm and ft drawings");
  d8test::Check(!s50 || !Near(PaperLengthStandard(10.0, "mm", *s50), PaperLengthStandard(10.0, "m", *s50), 1.0), "plot scale: ten units are 0.2 mm in a millimetre drawing and 200 mm in a metre drawing");
  const auto s11 = StandardScale("1:1"), s21 = StandardScale("2:1"), s100 = StandardScale("1:100");
  d8test::Check(s11 && s21 && s100 && Near(PaperLengthStandard(1.0, "in", *s11), 25.4, 1e-12) && Near(PaperLengthStandard(10.0, "mm", *s21), 20.0, 1e-12) && Near(PaperLengthStandard(10.0, "m", *s100), 100.0, 1e-9), "plot scale: 1:1 in inches is 25.4 mm per unit, 2:1 doubles, 1:100 halves 1:50");
  {
    // every metric scale name "a:b" has paper a and real b; the inch scales 1", 1/2", 1/4", 1/8" = 1'-0" are 1/12, 1/24, 1/48, 1/96
    const char* names[] = {"1:1", "1:2", "1:5", "1:10", "1:20", "1:50", "1:100", "1:200", "1:500", "2:1", "10:1"};
    bool all = true;
    for (const char* nm : names) {
      const auto sc = StandardScale(nm);
      const std::string t = nm;
      const double a = std::atof(t.substr(0, t.find(':')).c_str()), b = std::atof(t.substr(t.find(':') + 1).c_str());
      all = all && sc && Near(sc->paper_mm / sc->real_mm, a / b, 1e-12);
    }
    d8test::Check(all, "plot scale: every metric scale name a:b has the ratio a / b");
    const auto i1 = StandardScale("1\" = 1'-0\""), i2 = StandardScale("1/2\" = 1'-0\""), i4 = StandardScale("1/4\" = 1'-0\""), i8 = StandardScale("1/8\" = 1'-0\"");
    d8test::Check(i1 && i2 && i4 && i8 && Near(i1->paper_mm / i1->real_mm, 1.0 / 12.0, 1e-12) && Near(i2->paper_mm / i2->real_mm, 1.0 / 24.0, 1e-12) && Near(i4->paper_mm / i4->real_mm, 1.0 / 48.0, 1e-12) && Near(i8->paper_mm / i8->real_mm, 1.0 / 96.0, 1e-12), "plot scale: the inch-per-foot scales are 1/12, 1/24, 1/48 and 1/96");
  }
  const auto q4 = StandardScale("1/4\" = 1'-0\""), q8 = StandardScale("1/8\" = 1'-0\""), q1 = StandardScale("1\" = 1'-0\"");
  d8test::Check(q4 && Near(PaperLengthStandard(12.0, "ft", *q4), 76.2, 1e-9) && Near(PaperLengthStandard(144.0, "in", *q4), 76.2, 1e-9), "plot scale: 1/4 in = 1 ft plots 12 ft at 76.2 mm in feet and in inches");
  d8test::Check(q8 && q1 && Near(PaperLengthStandard(12.0, "ft", *q8), 38.1, 1e-9) && Near(PaperLengthStandard(12.0, "ft", *q1), 304.8, 1e-9), "plot scale: 1/8 in = 1 ft gives 38.1 mm, 1 in = 1 ft gives 304.8 mm for 12 ft");
  d8test::Check(s50 && PaperLengthStandard(10.0, "furlong", *s50) == 0.0 && !StandardScale("1:7") && !StandardScale("1:50 ") && !StandardScale(""), "plot scale: an unknown unit system gives 0; an unknown scale name is not found");
  d8test::Check(Near(FitToPaperMmPerUnit(200, 100, 400, 300), 2.0, 1e-12) && Near(FitToPaperMmPerUnit(100, 300, 400, 300), 1.0, 1e-12) && Near(FitToPaperMmPerUnit(200, 100, 300, 400), 1.5, 1e-12), "plot scale: fit to paper uses the tighter side: 2, 1 and 1.5 mm per unit");
  d8test::Check(FitToPaperMmPerUnit(0, 100, 400, 300) == 0.0 && FitToPaperMmPerUnit(200, 0, 400, 300) == 0.0 && FitToPaperMmPerUnit(200, 100, 0, 300) == 0.0 && FitToPaperMmPerUnit(200, 100, 400, -1) == 0.0, "plot scale: fit to paper refuses an extent or paper without size");
  const double sc = FitToPaperMmPerUnit(200, 100, 400, 300);
  d8test::Check(200 * sc <= 400 + 1e-9 && 100 * sc <= 300 + 1e-9 && (Near(200 * sc, 400, 1e-9) || Near(100 * sc, 300, 1e-9)), "plot scale: the fitted extent is inside the printable area and touches one side");
}

// D8-ARCHICAD-PROPS-0002: "Define typed properties as string, number, integer, length, area, volume, angle, true/false, option set or tags
// list, with a description, so entered values must match the type."
// Oracle by hand: under project units length ft (2.5 ft = 0.762 m, 120 cm = 1.2 m), area m2, angle deg (90 deg = pi/2):
//  string takes any text; number takes decimals ("3.5", "-2") not "abc", "3,5" or ""; integer takes "42", "-7", "+3", " 42 " not "3.5", "3.0", "", "4 2", "abc";
//  length "2.5" = 0.762 m and "120cm" = 1.2 m, not "3 m2" or "abc"; area "2" = 2 m2, "2 ft2" = 0.18580608, not "2 m"; angle "90 deg" = pi/2,
//  true/false "true", "FALSE", " True " not "yes", "1", ""; option set {Red, Green}: "Red" only (not "red", "Blue", "Red,Green", ""); tags list {a, b, c}: "a" and
//  "c, a" (trimmed, order kept) are accepted, "a,,b", "a,z", "", " " not. A stored length of 0.762 m reads "2.500 ft" and, after the project length unit changes to
//  millimetres, "762 mm". The catalogue keeps the description and refuses an empty name, a duplicate name, an option set or tags list without options and
//  duplicate or empty options.
D8_EXTRA_TEST(Sq8BimTypedProperties) {
  UnitSettings u;
  Format ft; ft.unit = "ft"; ft.decimals = 3;
  u.Set(Quantity::Length, ft);
  Format m2; m2.unit = "m2"; m2.decimals = 2;
  u.Set(Quantity::Area, m2);
  auto def = [](const char* n, PropType t, std::vector<std::string> o = {}) { PropDef d; d.name = n; d.type = t; d.options = o; return d; };
  PropValue v;
  const PropDef s = def("s", PropType::String), n = def("n", PropType::Number), i = def("i", PropType::Integer), l = def("l", PropType::Length), a = def("a", PropType::Area),
                vo = def("v", PropType::Volume), an = def("an", PropType::Angle), b = def("b", PropType::Bool), os = def("os", PropType::OptionSet, {"Red", "Green"}), tg = def("tg", PropType::TagsList, {"a", "b", "c"});
  d8test::Check(EnterValue(s, "anything at all", u, v) && v.text == "anything at all" && EnterValue(s, "", u, v), "typed property: a string takes any text");
  d8test::Check(EnterValue(n, "3.5", u, v) && v.number == 3.5 && EnterValue(n, "-2", u, v) && v.number == -2.0 && !EnterValue(n, "abc", u, v) && !EnterValue(n, "3,5", u, v) && !EnterValue(n, "", u, v), "typed property: a number takes 3.5 and -2 but not abc, 3,5 or nothing");
  d8test::Check(EnterValue(i, "42", u, v) && v.number == 42.0 && EnterValue(i, "-7", u, v) && v.number == -7.0 && EnterValue(i, "+3", u, v) && v.number == 3.0 && EnterValue(i, " 42 ", u, v) && v.number == 42.0, "typed property: an integer takes 42, -7, +3 and 42 with blanks");
  d8test::Check(!EnterValue(i, "3.5", u, v) && !EnterValue(i, "3.0", u, v) && !EnterValue(i, "", u, v) && !EnterValue(i, "4 2", u, v) && !EnterValue(i, "abc", u, v) && !EnterValue(i, "-", u, v), "typed property: an integer refuses 3.5, 3.0, nothing, '4 2', abc and a lone sign");
  d8test::Check(EnterValue(l, "2.5", u, v) && Near(v.number, 0.762, 1e-12) && EnterValue(l, "120cm", u, v) && Near(v.number, 1.2, 1e-12) && !EnterValue(l, "3 m2", u, v) && !EnterValue(l, "abc", u, v), "typed property: a length takes 2.5 ft = 0.762 m and 120cm = 1.2 m, not an area");
  d8test::Check(EnterValue(a, "2", u, v) && Near(v.number, 2.0, 1e-12) && EnterValue(a, "2 ft2", u, v) && Near(v.number, 0.18580608, 1e-12) && !EnterValue(a, "2 m", u, v), "typed property: an area takes 2 m2 and 2 ft2 = 0.18580608 m2, not a length");
  d8test::Check(EnterValue(vo, "2 L", u, v) && Near(v.number, 0.002, 1e-12) && !EnterValue(vo, "2 m2", u, v) && EnterValue(an, "90 deg", u, v) && Near(v.number, 3.14159265358979323846 / 2.0, 1e-12) && !EnterValue(an, "90 m", u, v), "typed property: a volume takes 2 L = 0.002 m3 and an angle takes 90 deg = pi/2");
  d8test::Check(EnterValue(b, "true", u, v) && v.number == 1.0 && EnterValue(b, "FALSE", u, v) && v.number == 0.0 && EnterValue(b, " True ", u, v) && v.number == 1.0 && !EnterValue(b, "yes", u, v) && !EnterValue(b, "1", u, v) && !EnterValue(b, "", u, v), "typed property: true/false takes true, FALSE and ' True ' but not yes, 1 or nothing");
  d8test::Check(EnterValue(os, "Red", u, v) && v.text == "Red" && !EnterValue(os, "red", u, v) && !EnterValue(os, "Blue", u, v) && !EnterValue(os, "Red,Green", u, v) && !EnterValue(os, "", u, v), "typed property: an option set takes exactly one of its options");
  d8test::Check(EnterValue(tg, "a", u, v) && v.tags.size() == 1 && EnterValue(tg, "c, a", u, v) && v.tags.size() == 2 && v.tags[0] == "c" && v.tags[1] == "a" && !EnterValue(tg, "a,,b", u, v) && !EnterValue(tg, "a,z", u, v) && !EnterValue(tg, "", u, v) && !EnterValue(tg, " ", u, v), "typed property: a tags list takes options in the order entered, not empty or unknown tags");
  // a refused entry leaves the previous value
  PropValue keep;
  EnterValue(n, "7", u, keep);
  PropValue after = keep;
  d8test::Check(!EnterValue(n, "oops", u, after) && after.number == 7.0, "typed property: a refused entry does not touch the value");
  // unit follow-up
  PropValue len;
  EnterValue(l, "2.5", u, len);
  d8test::Check(ShowValue(len, u) == "2.500 ft", "typed property: a stored length of 0.762 m reads 2.500 ft");
  Format mm; mm.unit = "mm"; mm.decimals = 0;
  u.Set(Quantity::Length, mm);
  d8test::Check(ShowValue(len, u) == "762 mm" && Near(len.number, 0.762, 1e-12), "typed property: after the unit changes to millimetres the same value reads 762 mm");
  PropValue tags;
  EnterValue(tg, "c,a", u, tags);
  PropValue bv, ov, iv;
  EnterValue(b, "true", u, bv); EnterValue(os, "Green", u, ov); EnterValue(i, "-7", u, iv);
  d8test::Check(ShowValue(tags, u) == "c, a" && ShowValue(bv, u) == "true" && ShowValue(ov, u) == "Green" && ShowValue(iv, u) == "-7", "typed property: tags, true/false, option and integer values read back");
  // catalogue
  PropertyCatalog cat;
  PropDef withdesc = def("Fire rating", PropType::OptionSet, {"30", "60", "90"});
  withdesc.description = "Minutes of fire resistance";
  d8test::Check(cat.Define(withdesc) && cat.Find("Fire rating") && cat.Find("Fire rating")->description == "Minutes of fire resistance" && cat.Find("Fire rating")->type == PropType::OptionSet && cat.Find("Fire rating")->options.size() == 3, "typed property: a definition keeps its type, description and options");
  d8test::Check(!cat.Define(withdesc) && !cat.Define(def("", PropType::String)) && !cat.Define(def("o", PropType::OptionSet)) && !cat.Define(def("t", PropType::TagsList)) && !cat.Define(def("d", PropType::OptionSet, {"x", "x"})) && !cat.Define(def("e", PropType::TagsList, {"x", ""})) && cat.Size() == 1, "typed property: a duplicate or empty name, missing options, duplicate or empty options are refused");
  d8test::Check(cat.Define(def("Width", PropType::Length)) && cat.Define(def("Flag", PropType::Bool)) && cat.Size() == 3 && !cat.Find("Nope"), "typed property: other definitions are added; an unknown name is not found");
}

// D8-ARCHICAD-ATTRIB-0012: "Give each building material an intersection priority from 0 to 999, adjustable by slider or list order, that
// decides which material prevails where elements intersect."
// Oracle by hand: priorities 0 and 999 are valid, -1 and 1000 are not (also when set later); the list runs from the highest priority down. Two crossing walls with
// priorities 10 and 5: the 10 prevails; swapping them (slider) makes the other prevail. Equal priorities: nobody prevails (""), and the list keeps its order.
// List order: A 900, B 500, C 100; moving C to the top gives C, A, B carrying 900, 500, 100 (C 900, A 500, B 100); then moving A to the bottom gives C, B, A
// with 900, 500, 100 (B 500, A 100). An unknown material, an empty or duplicate name, or a position outside the list is refused.
D8_EXTRA_TEST(Sq8BimMaterialIntersectionPriority) {
  MaterialPriorities m;
  d8test::Check(m.Add("Lo", 0) && m.Add("Hi", 999) && !m.Add("Neg", -1) && !m.Add("Big", 1000) && !m.Add("", 5) && !m.Add("Hi", 5) && m.List().size() == 2, "intersection priority: 0 and 999 are accepted; -1, 1000, an empty and a duplicate name are refused");
  d8test::Check(m.List()[0].name == "Hi" && m.List()[1].name == "Lo" && m.Priority("Hi") == 999 && m.Priority("Lo") == 0, "intersection priority: the list runs from the highest priority down");
  d8test::Check(!m.SetPriority("Lo", -1) && !m.SetPriority("Lo", 1000) && !m.SetPriority("Nobody", 5) && m.Priority("Lo") == 0 && m.SetPriority("Lo", 999) && m.Priority("Lo") == 999, "intersection priority: the slider refuses -1, 1000 and unknown materials, and takes 999");
  MaterialPriorities w;
  w.Add("Concrete", 10);
  w.Add("Brick", 5);
  d8test::Check(w.Prevailing("Concrete", "Brick") == "Concrete" && w.Prevailing("Brick", "Concrete") == "Concrete", "intersection priority: the material with priority 10 prevails over 5, whichever is asked first");
  w.SetPriority("Concrete", 5);
  w.SetPriority("Brick", 10);
  d8test::Check(w.Prevailing("Concrete", "Brick") == "Brick" && w.List()[0].name == "Brick", "intersection priority: swapping the priorities swaps the winner and the list order");
  w.SetPriority("Concrete", 10);
  d8test::Check(w.Prevailing("Concrete", "Brick").empty() && w.Prevailing("Concrete", "Ghost").empty() && w.List()[0].name == "Brick" && w.List()[1].name == "Concrete", "intersection priority: equal priorities give no winner and keep the list order; an unknown material gives none");
  MaterialPriorities o;
  o.Add("A", 900); o.Add("B", 500); o.Add("C", 100);
  d8test::Check(o.MoveTo("C", 0) && o.List()[0].name == "C" && o.List()[1].name == "A" && o.List()[2].name == "B" && o.Priority("C") == 900 && o.Priority("A") == 500 && o.Priority("B") == 100, "intersection priority: moving C to the top gives C 900, A 500, B 100");
  d8test::Check(o.MoveTo("A", 2) && o.List()[0].name == "C" && o.List()[1].name == "B" && o.List()[2].name == "A" && o.Priority("B") == 500 && o.Priority("A") == 100 && o.Priority("C") == 900, "intersection priority: moving A to the bottom gives C 900, B 500, A 100");
  d8test::Check(o.Prevailing("C", "A") == "C" && o.Prevailing("A", "B") == "B", "intersection priority: after reordering the list, the higher slot prevails");
  d8test::Check(!o.MoveTo("A", 3) && !o.MoveTo("A", -1) && !o.MoveTo("Ghost", 0) && o.List()[2].name == "A" && o.MoveTo("A", 2) && o.List()[2].name == "A", "intersection priority: a position outside the list or an unknown material is refused; moving to the same place changes nothing");
}

// D8-ARCHICAD-ATTRIB-0014: "Define composites as ordered skins, up to 48, each with a building material, thickness, optional skin-end lines and a core,
// finish or other type, separated by lines with their own line type and pen."
// Oracle by hand: skins 0.04, 0.10, 0.20 m total 0.34 m; the 49th skin is refused and 48 are accepted; a composite of n skins has n + 1 lines (above each skin
// and below the last), each with its own type and pen (default solid pen 1); skin types core / finish / other (default other); skin-end lines are off by default
// and set per skin; order is kept; inserting at 1 puts the new skin second; removing keeps order and the line count n + 1 (0 skins: no lines). Refused: empty
// material, thickness 0 or negative, insert position beyond the end, line type empty, pen below 1, an index outside the lists.
D8_EXTRA_TEST(Sq8BimCompositeSkins) {
  Composite c;
  Skin s1; s1.material = "Plaster"; s1.thickness = 0.04; s1.type = SkinType::Finish;
  Skin s2; s2.material = "Brick"; s2.thickness = 0.10; s2.type = SkinType::Core;
  Skin s3; s3.material = "Insulation"; s3.thickness = 0.20;
  d8test::Check(c.AddSkin(s1) && c.AddSkin(s2) && c.AddSkin(s3) && c.Skins().size() == 3 && Near(c.TotalThickness(), 0.34, 1e-12), "composite: skins of 0.04, 0.10 and 0.20 m total 0.34 m");
  d8test::Check(c.Skins()[0].material == "Plaster" && c.Skins()[1].material == "Brick" && c.Skins()[2].material == "Insulation" && c.Skins()[0].type == SkinType::Finish && c.Skins()[1].type == SkinType::Core && c.Skins()[2].type == SkinType::Other, "composite: skins keep their order, materials and types (default other)");
  d8test::Check(c.Lines().size() == 4 && c.Lines()[0].line_type == "solid" && c.Lines()[0].pen == 1, "composite: three skins have four lines, solid pen 1 by default");
  d8test::Check(c.SetLine(0, {"dashed", 5}) && c.SetLine(3, {"dotted", 7}) && c.Lines()[0].line_type == "dashed" && c.Lines()[0].pen == 5 && c.Lines()[3].line_type == "dotted" && c.Lines()[3].pen == 7 && c.Lines()[1].line_type == "solid" && c.Lines()[2].pen == 1, "composite: each line has its own type and pen");
  d8test::Check(!c.SetLine(4, {"dashed", 5}) && !c.SetLine(-1, {"dashed", 5}) && !c.SetLine(1, {"", 5}) && !c.SetLine(1, {"dashed", 0}) && c.Lines()[1].line_type == "solid", "composite: a line outside the list, without a type or with pen 0 is refused");
  d8test::Check(!c.Skins()[0].end_lines && c.SetEndLines(1, true) && c.Skins()[1].end_lines && !c.Skins()[0].end_lines && !c.Skins()[2].end_lines && c.SetEndLines(1, false) && !c.Skins()[1].end_lines && !c.SetEndLines(3, true), "composite: skin-end lines are off by default and set per skin");
  d8test::Check(c.SetSkinType(2, SkinType::Finish) && c.Skins()[2].type == SkinType::Finish && !c.SetSkinType(3, SkinType::Core) && c.Skins()[1].type == SkinType::Core, "composite: the skin type can be changed per skin");
  Skin x; x.material = "Air gap"; x.thickness = 0.05;
  d8test::Check(c.AddSkin(x, 1) && c.Skins()[1].material == "Air gap" && c.Skins()[2].material == "Brick" && c.Skins().size() == 4 && c.Lines().size() == 5 && Near(c.TotalThickness(), 0.39, 1e-12), "composite: inserting at position 1 makes the new skin second and adds a line");
  d8test::Check(c.Lines()[0].line_type == "dashed" && c.Lines()[4].line_type == "dotted", "composite: the top and bottom lines stay where they were");
  d8test::Check(c.RemoveSkin(1) && c.Skins().size() == 3 && c.Lines().size() == 4 && c.Skins()[1].material == "Brick" && c.Lines()[0].line_type == "dashed" && c.Lines()[3].line_type == "dotted" && !c.RemoveSkin(3) && !c.RemoveSkin(-1) && c.Skins().size() == 3, "composite: removing a skin keeps the order and n + 1 lines");
  Skin bad = s1;
  bad.material = "";
  Skin zero = s1; zero.thickness = 0.0;
  Skin neg = s1; neg.thickness = -0.1;
  d8test::Check(!c.AddSkin(bad) && !c.AddSkin(zero) && !c.AddSkin(neg) && !c.AddSkin(s1, 4) && !c.AddSkin(s1, 99) && c.Skins().size() == 3, "composite: an empty material, thickness 0 or negative, or a position beyond the end is refused");
  Composite many;
  Skin t; t.material = "Layer"; t.thickness = 0.01;
  int accepted = 0;
  for (int k = 0; k < 48; ++k) accepted += many.AddSkin(t) ? 1 : 0;
  d8test::Check(accepted == 48 && many.Skins().size() == 48 && many.Lines().size() == 49 && Near(many.TotalThickness(), 0.48, 1e-9), "composite: 48 skins are accepted with 49 lines");
  d8test::Check(!many.AddSkin(t) && !many.AddSkin(t, 0) && many.Skins().size() == 48 && many.Lines().size() == 49, "composite: the 49th skin is refused");
  Composite one;
  one.AddSkin(s1);
  d8test::Check(one.Lines().size() == 2 && one.RemoveSkin(0) && one.Skins().empty() && one.Lines().empty() && one.TotalThickness() == 0.0, "composite: one skin has two lines; removing it leaves none");
}

// D8-REVIT-PARAM-0021: "A material can reference an embodied-carbon asset holding a carbon coefficient, its unit basis (per length, area, volume, mass or
// item) and data-provider details for sustainability analysis."
// Oracle by hand (kg CO2e): concrete 300 per m3 x 2.5 m3 = 750; timber 25 per m2 x 10 m2 = 250; cable 2.2 per m x 7 m = 15.4; door 12 per item x 3 = 36; steel 1.55
// per kg: 100 kg = 155, and from 0.01 m3 at 7850 kg/m3 (78.5 kg) = 121.675; a given mass (100 kg) wins over volume x density; two materials sharing one asset
// move together when its coefficient is edited (300 -> 280: 2.5 m3 -> 700); a negative coefficient (stored carbon) -100 per m3 x 2 = -200. A material
// without a link has no figure, and linking to a missing asset or from a missing material is refused and leaves the link. Unlinking (empty id) removes it. The asset
// returns its coefficient, basis and provider details unchanged. A non-finite coefficient, empty or duplicate id is refused.
D8_EXTRA_TEST(Sq8BimCarbonAssetOnMaterial) {
  CarbonLibrary lib;
  auto asset = [](const char* id, double coef, CarbonBasis b) { CarbonAsset a; a.id = id; a.coefficient = coef; a.basis = b; return a; };
  CarbonAsset conc = asset("EPD-CONC", 300.0, CarbonBasis::PerVolume);
  conc.provider.name = "Example Institute";
  conc.provider.dataset = "Ready-mix C30";
  conc.provider.version = "2024.2";
  conc.provider.region = "EU";
  conc.provider.year = 2024;
  d8test::Check(lib.AddAsset(conc) && lib.AddAsset(asset("EPD-TIM", 25.0, CarbonBasis::PerArea)) && lib.AddAsset(asset("EPD-CAB", 2.2, CarbonBasis::PerLength)) && lib.AddAsset(asset("EPD-DOOR", 12.0, CarbonBasis::PerItem)) && lib.AddAsset(asset("EPD-STEEL", 1.55, CarbonBasis::PerMass)) && lib.AddAsset(asset("EPD-NEG", -100.0, CarbonBasis::PerVolume)), "carbon asset: assets of all five bases are added");
  CarbonMaterial c; c.name = "Concrete"; CarbonMaterial t; t.name = "Timber"; CarbonMaterial cb; cb.name = "Cable"; CarbonMaterial d; d.name = "Door"; CarbonMaterial st; st.name = "Steel"; st.density = 7850.0; CarbonMaterial ng; ng.name = "Bio"; CarbonMaterial c2; c2.name = "Concrete B";
  d8test::Check(lib.AddMaterial(c) && lib.AddMaterial(t) && lib.AddMaterial(cb) && lib.AddMaterial(d) && lib.AddMaterial(st) && lib.AddMaterial(ng) && lib.AddMaterial(c2) && !lib.AddMaterial(c), "carbon asset: materials are added, a duplicate name is refused");
  double kg = 0;
  Quantities q;
  q.volume = 2.5; q.area = 10; q.length = 7; q.items = 3; q.mass = 0;
  d8test::Check(!lib.EmbodiedCarbon("Concrete", q, kg), "carbon asset: a material without a link has no carbon figure");
  d8test::Check(lib.Link("Concrete", "EPD-CONC") && lib.Link("Timber", "EPD-TIM") && lib.Link("Cable", "EPD-CAB") && lib.Link("Door", "EPD-DOOR") && lib.Link("Steel", "EPD-STEEL") && lib.Link("Bio", "EPD-NEG") && lib.Link("Concrete B", "EPD-CONC"), "carbon asset: materials link to assets");
  d8test::Check(lib.EmbodiedCarbon("Concrete", q, kg) && Near(kg, 750.0, 1e-9), "carbon asset: 300 per m3 x 2.5 m3 is 750 kg CO2e");
  d8test::Check(lib.EmbodiedCarbon("Timber", q, kg) && Near(kg, 250.0, 1e-9) && lib.EmbodiedCarbon("Cable", q, kg) && Near(kg, 15.4, 1e-9) && lib.EmbodiedCarbon("Door", q, kg) && Near(kg, 36.0, 1e-9), "carbon asset: per area 250, per length 15.4, per item 36");
  Quantities sq; sq.mass = 100.0; sq.volume = 0.01;
  d8test::Check(lib.EmbodiedCarbon("Steel", sq, kg) && Near(kg, 155.0, 1e-9), "carbon asset: per mass with a given mass of 100 kg is 155");
  sq.mass = 0.0;
  d8test::Check(lib.EmbodiedCarbon("Steel", sq, kg) && Near(kg, 121.675, 1e-9), "carbon asset: per mass from 0.01 m3 at 7850 kg/m3 is 121.675");
  Quantities nq; nq.volume = 2.0;
  d8test::Check(lib.EmbodiedCarbon("Bio", nq, kg) && Near(kg, -200.0, 1e-9), "carbon asset: a negative coefficient stores carbon: -200");
  const CarbonAsset* a = lib.AssetOf("Concrete");
  d8test::Check(a && a->id == "EPD-CONC" && a->coefficient == 300.0 && a->basis == CarbonBasis::PerVolume && a->provider.name == "Example Institute" && a->provider.dataset == "Ready-mix C30" && a->provider.version == "2024.2" && a->provider.region == "EU" && a->provider.year == 2024, "carbon asset: coefficient, basis and provider details come back unchanged");
  d8test::Check(lib.SetCoefficient("EPD-CONC", 280.0) && lib.EmbodiedCarbon("Concrete", q, kg) && Near(kg, 700.0, 1e-9) && lib.EmbodiedCarbon("Concrete B", q, kg) && Near(kg, 700.0, 1e-9) && lib.EmbodiedCarbon("Timber", q, kg) && Near(kg, 250.0, 1e-9), "carbon asset: editing the shared asset moves both materials (700) and no other");
  d8test::Check(!lib.Link("Concrete", "EPD-NOPE") && !lib.Link("Nobody", "EPD-CONC") && lib.AssetOf("Concrete") && lib.AssetOf("Concrete")->id == "EPD-CONC", "carbon asset: a link to a missing asset or from a missing material is refused and changes nothing");
  d8test::Check(lib.Link("Concrete", "") && !lib.AssetOf("Concrete") && !lib.EmbodiedCarbon("Concrete", q, kg) && lib.EmbodiedCarbon("Concrete B", q, kg), "carbon asset: an empty id unlinks only that material");
  d8test::Check(!lib.AddAsset(asset("EPD-CONC", 1.0, CarbonBasis::PerItem)) && !lib.AddAsset(asset("", 1.0, CarbonBasis::PerItem)) && !lib.AddAsset(asset("EPD-X", std::nan(""), CarbonBasis::PerItem)) && !lib.SetCoefficient("EPD-NOPE", 1.0) && !lib.SetCoefficient("EPD-CONC", std::nan("")) && lib.AssetOf("Concrete B")->coefficient == 280.0, "carbon asset: a duplicate or empty id, a non-finite coefficient and a missing asset are refused");
}

}  // namespace
