// SQ20 r3 test repair for the unit rows D8-REVIT-MANAGE-0005 (units per discipline), D8-ARCHICAD-ATTRIB-0032 (working units, input and separation from the other
// settings) and D8-ARCHICAD-PROPS-0042 (value to text in the calculation units, text to number) of include/dino8/kernel/bim8_units.h.
//
// Gaps the mutation gate found: the three old tests only showed positive numbers and never touched the negative-zero rule, rounding of negative numbers, slope formats,
// signs and zero suppression, nor the refusals' return values. One table of cases with hand-worked results (below) is applied through each row's own route (a discipline,
// the working units, the calculation units), so the whole text rule is asserted for each row.
//
// Oracle for the table (SI value -> text): the number is the SI value divided by the unit's size (inch 0.0254 m, foot 0.3048 m, gon pi/200 rad, US gallon 231 cubic inches),
// rounded half away from zero to a multiple of the rounding increment when one is set, written with the decimals; a result that shows as all zeros has no minus sign
// ("-0.00" reads "0.00"); the symbol follows the number (a space before letters, none before the degree sign or percent sign) and the currency sign comes first;
// "+" is written for a positive value that does not show as zero; zero suppression drops trailing zeros and a bare point ("100.00" is "100", never "1"); a slope is a
// percentage (x 100), degrees (atan x 180/pi), "1:N" with N = 1/slope, or "x:12" with x = 12 x slope; a level slope as a ratio reads "level".
//  Rounding 0.5 m: 7.25 -> 14.5 halves -> 15 halves = 7.50; 7.2 -> 14.4 -> 14 -> 7.00; 7.3 -> 14.6 -> 15 -> 7.50; the same with a minus sign (away from zero).
//  Rounding 5 mm: -1.234 m = -1234 mm -> -246.8 fives -> -247 -> -1235.
//  Slope 0.025 = 2.5 %; 1.0 = 45 degrees; 0.02 = 1:50; 1.0 = 1:1; 0.5 = 1:2; 0.25 = 3 in 12; 0 = 0.0 in 12.
// "Bare" is the text with the symbol switched off (the calculation units never show the symbol; a ratio and a rise per twelve keep their punctuation).
//
// Parse (working units, input): "2.5" under feet is 2.5 x 0.3048 = 0.762 m; "10 lmm" typed for a length is 0.01 m (a sheet unit is a length); "2 m" for a unitless number,
// "2.5 m extra", "inf", "nan" and "2.5 ex" are refused; "1e1" is 10 in the setting's unit; blanks around the number and the unit are ignored.
// StrToNum: "+5" is 5, "-0" is zero, "1e-2" is 0.01, "1E2" is 100, ".5" is 0.5, "5." is 5; "1e", "+-5", ".", "e5", "5\t", "1,5", "Infinity" and "1e400" (too large) are not numbers.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_units.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;
using Q = Quantity;

const double kPi20 = 3.14159265358979323846;

struct Row {
  Q q;
  const char* unit;
  int dec;
  double rounding;
  bool plus, suppress;
  double si;
  const char* want;
  const char* bare;
};

const std::vector<Row>& Table() {
  static const std::vector<Row> t = {
      {Q::Length, "m", 2, 0.0, false, false, -0.0004, "0.00 m", "0.00"},
      {Q::Length, "m", 2, 0.0, false, false, -1.5, "-1.50 m", "-1.50"},
      {Q::Length, "m", 2, 0.5, false, false, 7.25, "7.50 m", "7.50"},
      {Q::Length, "m", 2, 0.5, false, false, -7.25, "-7.50 m", "-7.50"},
      {Q::Length, "m", 2, 0.5, false, false, 7.2, "7.00 m", "7.00"},
      {Q::Length, "m", 2, 0.5, false, false, -7.2, "-7.00 m", "-7.00"},
      {Q::Length, "m", 2, 0.5, false, false, 7.3, "7.50 m", "7.50"},
      {Q::Length, "m", 2, 0.5, false, false, -7.3, "-7.50 m", "-7.50"},
      {Q::Length, "mm", 0, 5.0, false, false, -1.234, "-1235 mm", "-1235"},
      {Q::Slope, "percent", 2, 0.0, false, false, 0.025, "2.50%", "2.50"},
      {Q::Slope, "percent", 2, 0.0, false, false, -0.025, "-2.50%", "-2.50"},
      {Q::Slope, "percent", 2, 0.0, false, false, 0.0, "0.00%", "0.00"},
      {Q::Slope, "degrees", 2, 0.0, false, false, 1.0, "45.00\xC2\xB0", "45.00"},
      {Q::Slope, "degrees", 1, 0.0, false, false, -1.0, "-45.0\xC2\xB0", "-45.0"},
      {Q::Slope, "ratio", 0, 0.0, false, false, 0.02, "1:50", "1:50"},
      {Q::Slope, "ratio", 0, 0.0, false, false, 1.0, "1:1", "1:1"},
      {Q::Slope, "ratio", 0, 0.0, false, false, 0.5, "1:2", "1:2"},
      {Q::Slope, "ratio", 0, 0.0, false, false, 0.0, "level", "level"},
      {Q::Slope, "rise12", 1, 0.0, false, false, 0.25, "3.0:12", "3.0:12"},
      {Q::Slope, "rise12", 1, 0.0, false, false, 0.0, "0.0:12", "0.0:12"},
      {Q::Currency, "usd", 2, 0.0, false, false, 1234.5, "$1234.50", "1234.50"},
      {Q::Currency, "eur", 0, 0.0, false, false, 1234.6, "\xE2\x82\xAC" "1235", "1235"},
      {Q::Currency, "gbp", 1, 0.0, false, false, 7.0, "\xC2\xA3" "7.0", "7.0"},
      {Q::Length, "m", 2, 0.0, true, false, 3.0, "+3.00 m", "+3.00"},
      {Q::Length, "m", 2, 0.0, true, false, 0.0, "0.00 m", "0.00"},
      {Q::Length, "m", 2, 0.0, true, false, 0.001, "0.00 m", "0.00"},
      {Q::Length, "m", 2, 0.0, true, false, -3.0, "-3.00 m", "-3.00"},
      {Q::Currency, "usd", 2, 0.0, true, false, 5.0, "+$5.00", "+5.00"},
      {Q::Slope, "percent", 2, 0.0, true, false, 0.025, "+2.50%", "+2.50"},
      {Q::Slope, "ratio", 0, 0.0, true, false, 0.02, "+1:50", "+1:50"},
      {Q::Length, "m", 2, 0.0, false, true, 12.5, "12.5 m", "12.5"},
      {Q::Length, "m", 2, 0.0, false, true, 12.0, "12 m", "12"},
      {Q::Length, "m", 2, 0.0, false, true, 100.0, "100 m", "100"},
      {Q::Length, "m", 2, 0.0, false, true, 0.0, "0 m", "0"},
      {Q::Length, "m", 2, 0.0, false, true, 12.34, "12.34 m", "12.34"},
      {Q::Length, "m", 2, 0.0, true, true, 12.5, "+12.5 m", "+12.5"},
      {Q::Number, "none", 3, 0.0, false, false, 3.14159, "3.142", "3.142"},
      {Q::Number, "none", 3, 0.0, false, true, 2.0, "2", "2"},
      {Q::Angle, "deg", 2, 0.0, false, false, kPi20 / 2.0, "90.00\xC2\xB0", "90.00"},
      {Q::Angle, "rad", 2, 0.0, false, false, 1.5, "1.50 rad", "1.50"},
      {Q::Angle, "grad", 1, 0.0, false, false, kPi20 / 2.0, "100.0 gon", "100.0"},
      {Q::Area, "ft2", 2, 0.0, false, false, 1.0, "10.76 ft2", "10.76"},
      {Q::Volume, "gal", 2, 0.0, false, false, 0.003785411784, "1.00 gal", "1.00"},
      {Q::Layout, "lin", 2, 0.0, false, false, 0.0254, "1.00 in", "1.00"},
      {Q::Length, "km", 3, 0.0, false, false, 1500.0, "1.500 km", "1.500"},
      {Q::Length, "yd", 2, 0.0, false, false, 2.7432, "3.00 yd", "3.00"},
  };
  return t;
}

Format Of(const Row& r, bool symbol = true) {
  Format f;
  f.unit = r.unit;
  f.decimals = r.dec;
  f.rounding = r.rounding;
  f.symbol = symbol;
  f.show_plus = r.plus;
  f.suppress_zeros = r.suppress;
  return f;
}

std::string Describe(const Row& r) { return std::string(r.unit) + " " + std::to_string(r.si) + (r.plus ? " plus" : "") + (r.suppress ? " suppressed" : ""); }

}  // namespace

D8_EXTRA_TEST(Sq20R3DisciplineUnitsWriteEveryQuantityTheSameWay) {
  int i = 0;
  for (const Row& r : Table()) {
    DisciplineUnits d;
    const std::string disc = "Discipline" + std::to_string(i++);
    const bool set = d.Set(disc, r.q, Of(r));
    const std::string got = d.Show(disc, r.q, r.si);
    d8test::Check(set && got == r.want, ("discipline units: " + Describe(r) + " reads '" + r.want + "' (got '" + got + "')").c_str());
  }
  DisciplineUnits d;
  {
    Format mm;
    mm.unit = "mm";
    mm.decimals = 0;
    d8test::Check(d.Set("A", Q::Length, mm) && d.Show("A", Q::Length, 2.5) == "2500 mm" && d.Show("B", Q::Length, 2.5) == "2.50 m", "discipline units: setting one discipline leaves another on the default (2.50 m)");
  }
  d8test::Check(!d.Set("", Q::Length, Of(Table()[0])) && d.Show("", Q::Length, 2.5) == "2.50 m", "discipline units: an empty discipline name is refused and shows the default");
  Format bad;
  bad.unit = "m";
  bad.decimals = 9;
  d8test::Check(!d.Set("C", Q::Length, bad) && d.Show("C", Q::Length, 2.5) == "2.50 m", "discipline units: 9 decimals is refused and the discipline shows the default");
  bad.decimals = 8;
  bad.rounding = -0.5;
  d8test::Check(!d.Set("C", Q::Length, bad), "discipline units: a negative rounding is refused");
  bad.rounding = 0.0;
  d8test::Check(d.Set("C", Q::Length, bad) && d.Show("C", Q::Length, 2.5) == "2.50000000 m", "discipline units: 8 decimals and no rounding are accepted");
  Format wrong;
  wrong.unit = "ft";
  d8test::Check(!d.Set("C", Q::Area, wrong) && !d.Set("C", Q::Slope, wrong), "discipline units: a length unit is refused for an area and for a slope");
}

D8_EXTRA_TEST(Sq20R3WorkingUnitsWriteReadAndStaySeparateFromTheOthers) {
  for (const Row& r : Table()) {
    ProjectUnits p;
    d8test::Check(p.working.Set(r.q, Of(r)), ("working units: " + Describe(r) + " is accepted").c_str());
    const std::string got = p.working.Show(r.q, r.si);
    d8test::Check(got == r.want, ("working units: " + Describe(r) + " reads '" + r.want + "' (got '" + got + "')").c_str());
    d8test::Check(p.dimension.Get(r.q).unit == DefaultFormat(r.q).unit && p.calculation.Get(r.q).unit == DefaultFormat(r.q).unit && p.dimension.Get(r.q).decimals == DefaultFormat(r.q).decimals &&
                      p.calculation.Get(r.q).decimals == DefaultFormat(r.q).decimals,
                  ("working units: setting " + Describe(r) + " leaves the dimension and calculation units as they were").c_str());
  }
  UnitSettings w;
  Format f;
  f.unit = "ft";
  f.decimals = 3;
  d8test::Check(w.Set(Q::Length, f) && w.Get(Q::Length).unit == "ft", "working units: a valid format is accepted and read back");
  Format bad = f;
  bad.unit = "m2";
  d8test::Check(!w.Set(Q::Length, bad) && w.Get(Q::Length).unit == "ft", "working units: the area unit m2 is refused for a length and the format stays");
  bad = f;
  bad.decimals = -1;
  d8test::Check(!w.Set(Q::Length, bad) && w.Get(Q::Length).decimals == 3, "working units: -1 decimals is refused");
  bad = f;
  bad.decimals = 9;
  d8test::Check(!w.Set(Q::Length, bad) && w.Get(Q::Length).decimals == 3, "working units: 9 decimals is refused");
  bad = f;
  bad.rounding = -0.1;
  d8test::Check(!w.Set(Q::Length, bad) && w.Get(Q::Length).rounding == 0.0, "working units: a negative rounding is refused");
  bad.rounding = 0.0;
  bad.decimals = 0;
  d8test::Check(w.Set(Q::Length, bad) && w.Get(Q::Length).decimals == 0, "working units: 0 decimals is accepted");
  // input
  UnitSettings s;
  s.Set(Q::Length, f);
  double v = 0;
  d8test::Check(s.Parse(Q::Length, "2.5", v) && std::fabs(v - 0.762) < 1e-12, "working units: input 2.5 under feet is 0.762 m");
  d8test::Check(s.Parse(Q::Length, "10 lmm", v) && std::fabs(v - 0.01) < 1e-15, "working units: a sheet unit typed for a length is a length: 10 lmm is 0.01 m");
  d8test::Check(s.Parse(Q::Length, "  1e1  ", v) && std::fabs(v - 3.048) < 1e-12 && s.Parse(Q::Length, " 7 cm ", v) && std::fabs(v - 0.07) < 1e-15, "working units: 1e1 feet is 3.048 m; blanks around number and unit are ignored");
  d8test::Check(!s.Parse(Q::Length, "2.5 m extra", v) && !s.Parse(Q::Length, "inf", v) && !s.Parse(Q::Length, "nan", v) && !s.Parse(Q::Length, "2.5 ex", v) && !s.Parse(Q::Length, "ft", v),
                "working units: trailing words, inf, nan, an x anywhere and a unit with no number are refused");
  d8test::Check(!s.Parse(Q::Number, "2 m", v) && s.Parse(Q::Number, "2", v) && v == 2.0 && !s.Parse(Q::Area, "2 m", v) && s.Parse(Q::Area, "2 m2", v) && v == 2.0, "working units: a length is not a unitless number or an area; 2 m2 is an area");
  d8test::Check(s.Parse(Q::Volume, "1 gal", v) && std::fabs(v - 0.003785411784) < 1e-12 && s.Parse(Q::Angle, "180 deg", v) && std::fabs(v - kPi20) < 1e-12 && s.Parse(Q::Angle, "2 rad", v) && v == 2.0,
                "working units: 1 gal is 0.003785411784 m3, 180 deg is pi, 2 rad is 2");
  d8test::Check(!s.Parse(Q::Slope, "2", v) && !s.Parse(Q::Currency, "2", v) && !s.Parse(Q::Layout, "2 m2", v), "working units: slope and currency are not read and an area is not a sheet length");
}

D8_EXTRA_TEST(Sq20R3CalculationUnitTextAndTextToNumber) {
  for (const Row& r : Table()) {
    UnitSettings calc;
    calc.Set(r.q, Of(r, true));
    const std::string got = StrCalcUnit(calc, r.q, r.si);
    d8test::Check(got == r.bare, ("calculation text: " + Describe(r) + " reads '" + r.bare + "' without the symbol (got '" + got + "')").c_str());
  }
  struct Num {
    const char* text;
    bool ok;
    double value;
  };
  const Num nums[] = {{"+5", true, 5.0},     {"-0", true, 0.0},      {"1e-2", true, 0.01}, {"1E2", true, 100.0}, {".5", true, 0.5},    {"5.", true, 5.0},     {" 7 ", true, 7.0},
                      {"1e", false, 0.0},    {"+-5", false, 0.0},    {".", false, 0.0},    {"e5", false, 0.0},   {"5\t", false, 0.0},  {"1,5", false, 0.0},   {"Infinity", false, 0.0},
                      {"1e400", false, 0.0}, {"5 5", false, 0.0},    {"0x1", false, 0.0}};
  for (const Num& n : nums) {
    double v = 123.0;
    const bool ok = StrToNum(n.text, v);
    d8test::Check(ok == n.ok && (!n.ok || v == n.value), (std::string("text to number: '") + n.text + (n.ok ? "' is a number" : "' is not a number")).c_str());
    if (!n.ok) d8test::Check(v == 123.0, (std::string("text to number: a refused '") + n.text + "' leaves the result alone").c_str());
  }
}
