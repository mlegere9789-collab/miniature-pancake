// SQ22 r4 repair tests for include/dino8/kernel/bim8_units.h (rows D8-REVIT-MANAGE-0005 display units per discipline, D8-ARCHICAD-ATTRIB-0032 working units kept
// separate, D8-ARCHICAD-PROPS-0042 calculation-unit text and text to number). Every expected value is derived by hand in the comment above its test from the unit definitions
// (foot 0.3048 m, US gallon 231 cubic inches of 0.0254 m) and from decimal rounding; none is copied from the code under test.
#include <cmath>
#include <limits>
#include <string>

#include "dino8/kernel/bim8_units.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

constexpr double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
Format F(const char* unit, int decimals, double rounding = 0.0, bool symbol = true) {
  Format f;
  f.unit = unit;
  f.decimals = decimals;
  f.rounding = rounding;
  f.symbol = symbol;
  return f;
}

}  // namespace

// D8-REVIT-MANAGE-0005. Hand values. A discipline that was never set shows with the defaults (metres, 2 decimals): 1.5 m is "1.50 m", a slope 0.02 is 2 percent "2.00%". Structural set to
// millimetres with 0 decimals shows 1.2346 m as 1234.6 mm = "1235 mm" while HVAC keeps the default "1.23 m". Setting a discipline with an empty name, a unit of another quantity, 9
// decimals, a negative or NaN rounding is refused. Slope: ratio 1:N shows 0.02 as "1:50" and a level slope (0) as "level", 1 as "1:1"; rise per 12 as 0.25 x 12 = "3.0:12"; percent 0.0333 is
// "3.3%"; degrees: atan(0.5) = 26.565 degrees "26.57" followed by the degree sign. A value that rounds to zero has no sign (-0.004 m is "0.00 m") but -0.006 is "-0.01 m"; the plus sign
// shows on 0.006 ("+0.01 m") but not on 0.004. Trailing zeros: 12.50 m is "12.5 m" and 12.00 m "12 m"; 100 m at no decimals stays "100 m". Angles: a right angle is "90.00" degrees, 1.57 rad,
// 100.00 gon; 1 m2 is 1 / 0.09290304 = 10.76 ft2; one US gallon in cubic metres, 231 x 0.0254^3 = 0.003785411784, is 1.00 gal; currency symbols come first: $12.50, euro 12.50, pound 12.50.
D8_EXTRA_TEST(Sq22R4BimDisciplineUnitsSlopesSignsAndCurrency) {
  DisciplineUnits d;
  d8test::Check(d.Show("Unset", Quantity::Length, 1.5) == "1.50 m" && d.Show("Unset", Quantity::Slope, 0.02) == "2.00%", "a discipline that was never set shows the defaults");
  d8test::Check(!d.Set("", Quantity::Length, F("mm", 0)) && !d.Set("HVAC", Quantity::Length, F("m2", 2)) && !d.Set("HVAC", Quantity::Length, F("m", 9)) && !d.Set("HVAC", Quantity::Length, F("m", -1)) &&
                    !d.Set("HVAC", Quantity::Length, F("m", 2, -1.0)) && !d.Set("HVAC", Quantity::Length, F("m", 2, std::numeric_limits<double>::quiet_NaN())) &&
                    !d.Set("HVAC", Quantity::Length, F("m", 2, std::numeric_limits<double>::infinity())) && !d.Set("HVAC", Quantity::Slope, F("m", 2)),
                "an empty discipline, a unit of another quantity, decimals outside 0..8 and a bad rounding are refused");
  d8test::Check(d.Set("Structural", Quantity::Length, F("mm", 0)) && d.Set("HVAC", Quantity::Length, F("m", 2)) && d.Set("Edge", Quantity::Length, F("m", 8)) && d.Set("Edge", Quantity::Length, F("m", 0)),
                "valid formats are accepted, decimals 0 and 8 included");
  d8test::Check(d.Show("Structural", Quantity::Length, 1.2346) == "1235 mm" && d.Show("HVAC", Quantity::Length, 1.2346) == "1.23 m", "two disciplines show the same value in their own formats");
  Format ratio = F("ratio", 0), r12 = F("rise12", 1), pct = F("percent", 1), deg = F("degrees", 2);
  d8test::Check(FormatValue(Quantity::Slope, 0.02, ratio) == "1:50" && FormatValue(Quantity::Slope, 0.0, ratio) == "level" && FormatValue(Quantity::Slope, 1.0, ratio) == "1:1", "slope as ratio: 1:50, level, 1:1");
  d8test::Check(FormatValue(Quantity::Slope, 0.25, r12) == "3.0:12" && FormatValue(Quantity::Slope, 0.0333, pct) == "3.3%" && FormatValue(Quantity::Slope, 0.5, deg) == "26.57\xC2\xB0", "slope as rise per twelve, percent and degrees");
  d8test::Check(FormatValue(Quantity::Slope, 0.1, F("m", 2)).empty() && FormatValue(Quantity::Length, 0.1, deg).empty(), "a unit of another quantity shows nothing");
  Format len = F("m", 2);
  d8test::Check(FormatValue(Quantity::Length, -0.004, len) == "0.00 m" && FormatValue(Quantity::Length, -0.001, len) == "0.00 m" && FormatValue(Quantity::Length, -0.006, len) == "-0.01 m" && FormatValue(Quantity::Length, 0.0, len) == "0.00 m",
                "a value that rounds to zero has no sign, -0.006 keeps its sign");
  len.show_plus = true;
  d8test::Check(FormatValue(Quantity::Length, 0.006, len) == "+0.01 m" && FormatValue(Quantity::Length, 0.004, len) == "0.00 m" && FormatValue(Quantity::Length, -0.006, len) == "-0.01 m", "the plus sign shows on a positive value that does not round to zero");
  Format sz = F("m", 2);
  sz.suppress_zeros = true;
  d8test::Check(FormatValue(Quantity::Length, 12.5, sz) == "12.5 m" && FormatValue(Quantity::Length, 12.0, sz) == "12 m" && FormatValue(Quantity::Length, 0.1, sz) == "0.1 m", "trailing zeros and a bare point are dropped");
  sz.decimals = 0;
  d8test::Check(FormatValue(Quantity::Length, 100.0, sz) == "100 m" && FormatValue(Quantity::Length, 3.0, sz) == "3 m", "whole numbers keep their zeros");
  d8test::Check(FormatValue(Quantity::Angle, kPi / 2, F("deg", 2)) == "90.00\xC2\xB0" && FormatValue(Quantity::Angle, kPi / 2, F("rad", 2)) == "1.57 rad" && FormatValue(Quantity::Angle, kPi / 2, F("grad", 2)) == "100.00 gon",
                "a right angle in degrees, radians and gradians");
  d8test::Check(FormatValue(Quantity::Area, 1.0, F("ft2", 2)) == "10.76 ft2" && FormatValue(Quantity::Volume, 231.0 * 0.0254 * 0.0254 * 0.0254, F("gal", 2)) == "1.00 gal", "square feet and US gallons");
  d8test::Check(FormatValue(Quantity::Currency, 12.5, F("usd", 2)) == "$12.50" && FormatValue(Quantity::Currency, 12.5, F("eur", 2)) == "\xE2\x82\xAC" "12.50" && FormatValue(Quantity::Currency, 12.5, F("gbp", 2)) == "\xC2\xA3" "12.50" &&
                    FormatValue(Quantity::Currency, 12.5, F("usd", 2, 0.0, false)) == "12.50",
                "currency symbols come first and can be hidden");
  Format cur = F("usd", 2);
  cur.show_plus = true;
  d8test::Check(FormatValue(Quantity::Currency, 12.5, cur) == "+$12.50" && FormatValue(Quantity::Length, 3.5, F("m", 1, 0.0, false)) == "3.5", "a plus goes before the currency symbol; a hidden symbol leaves the bare number");
}

// D8-ARCHICAD-ATTRIB-0032. The working, dimension and calculation settings are three independent objects (the defaults of each: length m 2, area m2 2, volume m3 2, angle deg 2, slope percent 2, currency usd 2,
// number none 2, layout lmm 0). Hand values: working length set to feet with 3 decimals shows 1 m as 1 / 0.3048 = 3.2808 -> "3.281 ft" while dimension and calculation still show "1.00 m"; dimension set to
// millimetres shows "1000 mm". Input: a plain number is read in the unit of that setting: "10" is 10 ft = 3.048 m in the working setting, 10 mm = 0.01 m in the dimension setting, 10 m in the calculation
// setting; a typed unit wins: "3 ft" = 0.9144 m anywhere; blanks around the text are ignored (" 2.5   ft " is 0.762); a unit of another quantity ("2 m2" for a length), an unknown unit, a hexadecimal number,
// an empty text, a slope or a currency are refused; a layout setting reads "25" as 25 mm = 0.025 m and accepts a model unit ("2 m" is 2); a length setting accepts the layout unit "40 lmm" = 0.04;
// "1e400" and "nan" are not finite and are refused.
D8_EXTRA_TEST(Sq22R4BimWorkingUnitsAreSeparateAndReadInput) {
  ProjectUnits p;
  const Quantity all[] = {Quantity::Length, Quantity::Area, Quantity::Volume, Quantity::Angle, Quantity::Slope, Quantity::Currency, Quantity::Number, Quantity::Layout};
  const char* units[] = {"m", "m2", "m3", "deg", "percent", "usd", "none", "lmm"};
  const int decs[] = {2, 2, 2, 2, 2, 2, 2, 0};
  bool defaults = true;
  for (int i = 0; i < 8; ++i)
    for (const UnitSettings* s : {&p.working, &p.dimension, &p.calculation}) defaults = defaults && s->Get(all[i]).unit == units[i] && s->Get(all[i]).decimals == decs[i] && DefaultFormat(all[i]).unit == units[i];
  d8test::Check(defaults && UnitSettings::All().size() == 8, "the defaults of every quantity in all three settings");
  d8test::Check(p.working.Set(Quantity::Length, F("ft", 3)) && p.dimension.Set(Quantity::Length, F("mm", 0)), "working and dimension length are set");
  d8test::Check(p.working.Show(Quantity::Length, 1.0) == "3.281 ft" && p.dimension.Show(Quantity::Length, 1.0) == "1000 mm" && p.calculation.Show(Quantity::Length, 1.0) == "1.00 m", "the three settings show the same length differently");
  double si = -1;
  d8test::Check(p.working.Parse(Quantity::Length, "10", si) && Near(si, 3.048) && p.dimension.Parse(Quantity::Length, "10", si) && Near(si, 0.01) && p.calculation.Parse(Quantity::Length, "10", si) && Near(si, 10.0),
                "a plain number is read in the unit of its own setting");
  d8test::Check(p.working.Parse(Quantity::Length, "3 ft", si) && Near(si, 0.9144) && p.calculation.Parse(Quantity::Length, "3 ft", si) && Near(si, 0.9144) && p.dimension.Parse(Quantity::Length, "120cm", si) && Near(si, 1.2) &&
                    p.calculation.Parse(Quantity::Length, " 2.5   ft ", si) && Near(si, 0.762),
                "a typed unit wins; blanks around are ignored");
  si = 77;
  d8test::Check(!p.calculation.Parse(Quantity::Length, "2 m2", si) && !p.calculation.Parse(Quantity::Area, "2 m", si) && !p.calculation.Parse(Quantity::Length, "2 parsec", si) && !p.calculation.Parse(Quantity::Length, "0x10", si) &&
                    !p.calculation.Parse(Quantity::Length, "1X", si) && !p.calculation.Parse(Quantity::Length, "", si) && !p.calculation.Parse(Quantity::Length, "abc", si) && !p.calculation.Parse(Quantity::Slope, "1", si) &&
                    !p.calculation.Parse(Quantity::Currency, "3", si) && !p.calculation.Parse(Quantity::Length, "1e400", si) && !p.calculation.Parse(Quantity::Length, "nan", si) && Near(si, 77),
                "another quantity's unit, an unknown unit, hexadecimal, empty and non-numeric text, slope, currency and non-finite numbers are refused and leave the output alone");
  d8test::Check(p.calculation.Parse(Quantity::Layout, "25", si) && Near(si, 0.025) && p.calculation.Parse(Quantity::Layout, "2 m", si) && Near(si, 2.0) && p.calculation.Parse(Quantity::Length, "40 lmm", si) && Near(si, 0.04) &&
                    p.calculation.Parse(Quantity::Number, "3.5", si) && Near(si, 3.5) && p.calculation.Parse(Quantity::Area, "2 ha", si) && Near(si, 20000.0) && p.calculation.Parse(Quantity::Angle, "180 deg", si) && Near(si, kPi),
                "layout, number, area and angle input");
  const Format before = p.calculation.Get(Quantity::Length);
  d8test::Check(!p.calculation.Set(Quantity::Length, F("m2", 2)) && !p.calculation.Set(Quantity::Length, F("m", 9)) && !p.calculation.Set(Quantity::Length, F("m", 2, -0.5)) && p.calculation.Get(Quantity::Length).unit == before.unit &&
                    p.calculation.Get(Quantity::Length).decimals == before.decimals,
                "a refused format changes nothing");
}

// D8-ARCHICAD-PROPS-0042. StrCalcUnit gives the number of a value in the calculation unit, with the calculation decimals and rounding and no symbol; StrToNum reads a whole decimal number.
// Hand values. Default calculation length (m, 2 decimals): 1.5 is "1.50"; set to millimetres with 1 decimal: 1.2345 m = 1234.5 mm "1234.5"; millimetres with rounding 5 and 0 decimals: 12.3 mm / 5 = 2.46 rounds to 2
// -> 10, so 0.0123 is "10" and -0.0123 is "-10"; 13.8 / 5 = 2.76 -> 3 -> 15, so 0.0138 is "15" and -0.0138 "-15"; a value that rounds to zero has no sign (-1e-7 m is "0.00"); slope percent 0.02 is "2.00"; currency 1.5
// is "1.50" with no dollar sign; an angle of pi is "180.00"; a ratio slope keeps its "1:" ("1:50" for 0.02 at 0 decimals). StrToNum: "12" 12; " 12 " 12; "-3.5e2" -350; "+7" 7; "1E3" 1000; ".5" 0.5; "5." 5; and
// not numbers: "1e" (an exponent without digits), "12abc", "0x1F", "inf", "nan", "", blanks only, "1 2", "--1", "1e999" (not finite), "+", ".".
D8_EXTRA_TEST(Sq22R4BimStrCalcUnitRoundingAndStrToNumEdges) {
  UnitSettings calc;
  d8test::Check(StrCalcUnit(calc, Quantity::Length, 1.5) == "1.50" && StrCalcUnit(calc, Quantity::Slope, 0.02) == "2.00" && StrCalcUnit(calc, Quantity::Currency, 1.5) == "1.50" &&
                    StrCalcUnit(calc, Quantity::Angle, kPi) == "180.00" && StrCalcUnit(calc, Quantity::Length, -1e-7) == "0.00",
                "calculation text without symbols: length, slope, currency, angle, a value that rounds to zero");
  calc.Set(Quantity::Length, F("mm", 1));
  d8test::Check(StrCalcUnit(calc, Quantity::Length, 1.2345) == "1234.5", "millimetres with 1 decimal");
  calc.Set(Quantity::Length, F("mm", 0, 5.0));
  d8test::Check(StrCalcUnit(calc, Quantity::Length, 0.0123) == "10" && StrCalcUnit(calc, Quantity::Length, -0.0123) == "-10" && StrCalcUnit(calc, Quantity::Length, 0.0138) == "15" && StrCalcUnit(calc, Quantity::Length, -0.0138) == "-15",
                "rounding increment 5 mm rounds half away from zero in both directions");
  calc.Set(Quantity::Length, F("m", 2, 0.5));
  d8test::Check(StrCalcUnit(calc, Quantity::Length, 1.26) == "1.50" && StrCalcUnit(calc, Quantity::Length, 1.24) == "1.00" && StrCalcUnit(calc, Quantity::Length, -1.26) == "-1.50", "rounding increment of 0.5 m");
  calc.Set(Quantity::Slope, F("ratio", 0));
  d8test::Check(StrCalcUnit(calc, Quantity::Slope, 0.02) == "1:50" && StrCalcUnit(calc, Quantity::Slope, 0.0) == "level", "a ratio slope keeps its 1: and a level one reads level");
  struct Case { const char* text; bool ok; double value; };
  const Case cases[] = {{"12", true, 12}, {" 12 ", true, 12}, {"-3.5e2", true, -350}, {"+7", true, 7}, {"1E3", true, 1000}, {".5", true, 0.5}, {"5.", true, 5}, {"1e", false, 0}, {"12abc", false, 0}, {"0x1F", false, 0},
                        {"inf", false, 0}, {"nan", false, 0}, {"", false, 0}, {"   ", false, 0}, {"1 2", false, 0}, {"--1", false, 0}, {"1e999", false, 0}, {"+", false, 0}, {".", false, 0}};
  bool ok = true;
  for (const Case& c : cases) {
    double v = 12345.0;
    const bool r = StrToNum(c.text, v);
    ok = ok && r == c.ok && (c.ok ? Near(v, c.value) : Near(v, 12345.0));
  }
  d8test::Check(ok, "StrToNum accepts whole decimal numbers and refuses everything else, leaving the output alone");
}
