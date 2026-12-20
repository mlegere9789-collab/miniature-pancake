// SQ8 bim: project / discipline / working units and unit-to-text conversion of include/dino8/kernel/bim8_units.h.
// Every expected string below was worked out by hand from the unit definitions (inch 0.0254 m, foot 0.3048 m, US gallon 231 cubic inches,
// pi/200 rad per gon) and from decimal rounding, before the code was run; none is the code's own output.
#include <cmath>
#include <string>

#include "dino8/kernel/bim8_units.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;
using Q = Quantity;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
Format F(const char* unit, int dec, double rounding = 0.0, bool symbol = true) {
  Format f;
  f.unit = unit;
  f.decimals = dec;
  f.rounding = rounding;
  f.symbol = symbol;
  return f;
}
const double kPi = 3.14159265358979323846;

// D8-REVIT-PARAM-0022: "Set project units for length, area, volume, angle, slope and currency with rounding and symbols."
// Clauses and oracle (1 m = 1/0.3048 ft = 3.2808399 ft; 2.5 m2 = 2.5/0.09290304 ft2 = 26.909776 ft2; 1 m3 = 264.172052 US gal =
// 35.3146667 ft3; pi/6 rad = 30 deg = 33.3333 gon = 0.5235988 rad; slope 0.02 = 2 % = atan(0.02) = 1.1457628 deg = 1:50; 0.25 = 3 in per 12 in):
//  1 length unit chosen, with decimals and symbol: 1 m in ft/3 = "3.281 ft"; 0.0254 m in mm/0 = "25 mm"; 1 m in in/3 = "39.370 in"
//  2 area unit: 2.5 m2 in ft2/4 = "26.9098 ft2"; 12500 m2 in ha/3 = "1.250 ha"
//  3 volume unit: 1 m3 in gal/2 = "264.17 gal"; in ft3/3 = "35.315 ft3"; 0.0047 m3 in L/0 = "5 L"
//  4 angle unit: pi/6 in deg/1 = "30.0" + degree sign; gon/2 = "33.33 gon"; rad/4 = "0.5236 rad"
//  5 slope unit: 0.02 percent/1 = "2.0%"; degrees/3 = "1.146" + degree sign; ratio/0 = "1:50"; 0.25 rise12/1 = "3.0:12"; a level slope as ratio = "level"
//  6 currency with its symbol in front: 1234.5 usd/2 = "$1234.50"; 1234.6 eur/0 = euro sign + "1235"
//  7 symbol switched off leaves the bare number: 1 m in ft/3 = "3.281"; the currency without its sign "1234.50"
//  8 rounding increment in the display unit, half away from zero: 0.375 m by 0.25 = "0.50 m", -0.375 = "-0.50 m", 0.37 = "0.25 m";
//    1.234 m in mm by 5 = "1235 mm" (246.8 -> 247), 1.2324 m = "1230 mm" (246.48 -> 246); a tiny negative shows "0.00 m", not "-0.00 m"
//  9 a format with a unit of another quantity, decimals outside 0..8 or a negative rounding is refused and the previous format stays
D8_EXTRA_TEST(Sq8BimProjectUnitsRoundingSymbols) {
  UnitSettings s;
  d8test::Check(s.Set(Q::Length, F("ft", 3)) && s.Show(Q::Length, 1.0) == "3.281 ft", "project units: 1 m in feet with 3 decimals reads 3.281 ft");
  d8test::Check(s.Set(Q::Length, F("mm", 0)) && s.Show(Q::Length, 0.0254) == "25 mm" && s.Show(Q::Length, 0.0256) == "26 mm", "project units: millimetres without decimals: 25.4 -> 25, 25.6 -> 26");
  d8test::Check(s.Set(Q::Length, F("in", 3)) && s.Show(Q::Length, 1.0) == "39.370 in", "project units: 1 m is 39.370 in");
  d8test::Check(s.Set(Q::Area, F("ft2", 4)) && s.Show(Q::Area, 2.5) == "26.9098 ft2", "project units: 2.5 m2 is 26.9098 ft2");
  d8test::Check(s.Set(Q::Area, F("ha", 3)) && s.Show(Q::Area, 12500.0) == "1.250 ha", "project units: 12500 m2 is 1.250 ha");
  d8test::Check(s.Set(Q::Volume, F("gal", 2)) && s.Show(Q::Volume, 1.0) == "264.17 gal", "project units: 1 m3 is 264.17 US gallons");
  d8test::Check(s.Set(Q::Volume, F("ft3", 3)) && s.Show(Q::Volume, 1.0) == "35.315 ft3", "project units: 1 m3 is 35.315 ft3");
  d8test::Check(s.Set(Q::Volume, F("L", 0)) && s.Show(Q::Volume, 0.0047) == "5 L", "project units: 0.0047 m3 is 5 L");
  const std::string deg = "\xC2\xB0";
  d8test::Check(s.Set(Q::Angle, F("deg", 1)) && s.Show(Q::Angle, kPi / 6.0) == "30.0" + deg, "project units: pi/6 rad is 30.0 degrees");
  d8test::Check(s.Set(Q::Angle, F("grad", 2)) && s.Show(Q::Angle, kPi / 6.0) == "33.33 gon", "project units: pi/6 rad is 33.33 gon");
  d8test::Check(s.Set(Q::Angle, F("rad", 4)) && s.Show(Q::Angle, kPi / 6.0) == "0.5236 rad", "project units: pi/6 rad is 0.5236 rad");
  d8test::Check(s.Set(Q::Slope, F("percent", 1)) && s.Show(Q::Slope, 0.02) == "2.0%", "project units: slope 0.02 is 2.0%");
  d8test::Check(s.Set(Q::Slope, F("degrees", 3)) && s.Show(Q::Slope, 0.02) == "1.146" + deg, "project units: slope 0.02 is 1.146 degrees");
  d8test::Check(s.Set(Q::Slope, F("ratio", 0)) && s.Show(Q::Slope, 0.02) == "1:50" && s.Show(Q::Slope, 0.0) == "level", "project units: slope 0.02 is 1:50, a level slope has no ratio");
  d8test::Check(s.Set(Q::Slope, F("rise12", 1)) && s.Show(Q::Slope, 0.25) == "3.0:12", "project units: slope 0.25 is 3.0:12");
  d8test::Check(s.Set(Q::Currency, F("usd", 2)) && s.Show(Q::Currency, 1234.5) == "$1234.50", "project units: currency symbol in front, 2 decimals");
  d8test::Check(s.Set(Q::Currency, F("eur", 0)) && s.Show(Q::Currency, 1234.6) == "\xE2\x82\xAC" "1235", "project units: euro sign, no decimals");
  // symbols off
  s.Set(Q::Length, F("ft", 3, 0.0, false));
  s.Set(Q::Currency, F("usd", 2, 0.0, false));
  d8test::Check(s.Show(Q::Length, 1.0) == "3.281" && s.Show(Q::Currency, 1234.5) == "1234.50", "project units: symbol off leaves the bare number");
  // rounding increments
  s.Set(Q::Length, F("m", 2, 0.25, false));
  d8test::Check(s.Show(Q::Length, 0.375) == "0.50" && s.Show(Q::Length, -0.375) == "-0.50" && s.Show(Q::Length, 0.37) == "0.25", "project units: rounding to 0.25 m, ties away from zero, 0.37 -> 0.25");
  s.Set(Q::Length, F("mm", 0, 5.0, false));
  d8test::Check(s.Show(Q::Length, 1.234) == "1235" && s.Show(Q::Length, 1.2324) == "1230", "project units: rounding to 5 mm: 1.234 m -> 1235, 1.2324 m -> 1230");
  s.Set(Q::Length, F("m", 2, 0.0, false));
  d8test::Check(s.Show(Q::Length, -0.0004) == "0.00" && s.Show(Q::Length, -0.006) == "-0.01", "project units: a tiny negative reads 0.00, not -0.00; -0.006 reads -0.01");
  // refusals
  UnitSettings r;
  r.Set(Q::Length, F("ft", 3));
  d8test::Check(!r.Set(Q::Length, F("m2", 2)) && !r.Set(Q::Length, F("ft", 9)) && !r.Set(Q::Length, F("ft", -1)) && !r.Set(Q::Length, F("ft", 2, -1.0)) && !r.Set(Q::Slope, F("m", 2)) && !r.Set(Q::Angle, F("percent", 2)) && !r.Set(Q::Currency, F("nosuch", 2)),
                "project units: a wrong unit, 9 or -1 decimals, a negative rounding or an unknown unit is refused");
  d8test::Check(!r.Set(Q::Length, F("ft", 2, std::nan(""))) && !r.Set(Q::Length, F("ft", 2, INFINITY)) && r.Get(Q::Length).decimals == 3, "project units: a rounding that is not a finite number is refused");
  d8test::Check(r.Get(Q::Length).unit == "ft" && r.Get(Q::Length).decimals == 3 && r.Show(Q::Length, 1.0) == "3.281 ft", "project units: a refused format leaves the previous one");
  d8test::Check(r.Set(Q::Length, F("m", 0)) && r.Set(Q::Length, F("m", 8)) && r.Show(Q::Length, 1.0) == "1.00000000 m", "project units: 0 and 8 decimals are accepted");
}

// D8-REVIT-MANAGE-0005: "Set display units and formats per discipline for length, area, volume, angle, slope and others."
// The same SI value shows differently per discipline: 2.5 m is "2500 mm" (Structural), "2.500 m" (HVAC), 2.5/0.3048 = 8.2021 -> "8.20 ft"
// (Architecture). 1.5 m2 = 15000 cm2. 0.0123 m3 = 12.3 L -> "12 L". pi/2 rad = 100.0 gon = 90 deg. 0.01 = 1.0 %; 0.0125 = 1:80.
// Others: currency euro 10.5 -> euro sign "10.50"; unitless number 3 decimals 2 -> "2.000". One discipline's format never changes another's;
// an unset discipline (or an unset quantity of a set one) shows the defaults (m, 2 decimals -> "2.50 m"); a refused format or an empty
// discipline name changes nothing.
D8_EXTRA_TEST(Sq8BimDisciplineUnits) {
  DisciplineUnits d;
  const std::string deg = "\xC2\xB0";
  d8test::Check(d.Set("Structural", Q::Length, F("mm", 0)) && d.Set("HVAC", Q::Length, F("m", 3)) && d.Set("Architecture", Q::Length, F("ft", 2)), "discipline units: three disciplines take three length units");
  d8test::Check(d.Show("Structural", Q::Length, 2.5) == "2500 mm" && d.Show("HVAC", Q::Length, 2.5) == "2.500 m" && d.Show("Architecture", Q::Length, 2.5) == "8.20 ft", "discipline units: 2.5 m shows 2500 mm / 2.500 m / 8.20 ft");
  d8test::Check(d.Set("Structural", Q::Area, F("cm2", 0)) && d.Set("HVAC", Q::Area, F("m2", 1)) && d.Show("Structural", Q::Area, 1.5) == "15000 cm2" && d.Show("HVAC", Q::Area, 1.5) == "1.5 m2", "discipline units: area per discipline");
  d8test::Check(d.Set("Piping", Q::Volume, F("L", 0)) && d.Set("HVAC", Q::Volume, F("m3", 3)) && d.Show("Piping", Q::Volume, 0.0123) == "12 L" && d.Show("HVAC", Q::Volume, 0.0123) == "0.012 m3", "discipline units: volume per discipline");
  d8test::Check(d.Set("Electrical", Q::Angle, F("grad", 1)) && d.Set("Structural", Q::Angle, F("deg", 0)) && d.Show("Electrical", Q::Angle, kPi / 2.0) == "100.0 gon" && d.Show("Structural", Q::Angle, kPi / 2.0) == "90" + deg, "discipline units: angle per discipline");
  d8test::Check(d.Set("Piping", Q::Slope, F("percent", 1)) && d.Set("HVAC", Q::Slope, F("ratio", 0)) && d.Show("Piping", Q::Slope, 0.01) == "1.0%" && d.Show("HVAC", Q::Slope, 0.0125) == "1:80", "discipline units: slope per discipline");
  d8test::Check(d.Set("Structural", Q::Currency, F("eur", 2)) && d.Set("HVAC", Q::Number, F("none", 3)) && d.Show("Structural", Q::Currency, 10.5) == "\xE2\x82\xAC" "10.50" && d.Show("HVAC", Q::Number, 2.0) == "2.000", "discipline units: currency and unitless numbers per discipline");
  // independence
  d8test::Check(d.Show("Structural", Q::Length, 2.5) == "2500 mm" && d.Show("Architecture", Q::Length, 2.5) == "8.20 ft", "discipline units: setting HVAC length left the others alone");
  d.Set("HVAC", Q::Length, F("cm", 1));
  d8test::Check(d.Show("HVAC", Q::Length, 2.5) == "250.0 cm" && d.Show("Structural", Q::Length, 2.5) == "2500 mm" && d.Show("Architecture", Q::Length, 2.5) == "8.20 ft", "discipline units: changing HVAC to cm changes only HVAC");
  // defaults and refusals
  d8test::Check(d.Show("Lighting", Q::Length, 2.5) == "2.50 m" && d.Show("Piping", Q::Length, 2.5) == "2.50 m", "discipline units: an unset discipline or quantity shows the default metres");
  d8test::Check(d.Show("Lighting", Q::Area, 3.0) == "3.00 m2" && d.Show("Lighting", Q::Volume, 0.5) == "0.50 m3" && d.Show("Lighting", Q::Angle, kPi / 2.0) == "90.00" + deg && d.Show("Lighting", Q::Slope, 0.02) == "2.00%" && d.Show("Lighting", Q::Currency, 5.0) == "$5.00" && d.Show("Lighting", Q::Number, 2.0) == "2.00" && d.Show("Lighting", Q::Layout, 0.0254) == "25 mm", "discipline units: the defaults of an unset discipline are metres, m2, m3, degrees, percent, dollars, 2 decimals and millimetres on sheets");
  d8test::Check(!d.Set("Structural", Q::Length, F("m2", 2)) && !d.Set("", Q::Length, F("m", 2)) && !d.Set("Structural", Q::Length, F("m", 12)) && d.Show("Structural", Q::Length, 2.5) == "2500 mm", "discipline units: refused formats and an empty discipline change nothing");
}

// D8-ARCHICAD-ATTRIB-0032: "Define working units for length, area, volume, angle, layout and unitless numbers used in dialogs and input,
// kept separate from dimension units and calculation units."
// Working units: length ft/3, area ft2/2, volume ft3/2, angle grad/1, layout in/2, unitless/3. 1 m = 3.281 ft; 1 m2 = 10.76 ft2 (1/0.09290304 =
// 10.7639); 1 m3 = 35.31 ft3; pi/2 rad = 100.0 gon; 0.0254 m on a sheet = 1.00 in; 3.14159 unitless = 3.142.
// Dimension units (mm/0, m2/1, ...) and calculation units (cm/1, ...) are separate settings: changing the working unit changes neither, and
// the three show one SI length as "3.281 ft", "1000 mm", "100.0 cm". Input in working units: "2.5" under feet = 2.5 x 0.3048 = 0.762 m; "120cm" =
// 1.2 m; "5 in" = 0.127 m; "3 m2" for a length and "abc" are refused; "3 ft" for a layout length (sheet) = 0.9144 m; "100" for an angle in gon
// = pi/2. Switching the project from metres to feet changes display only: the SI value is the same and show -> parse returns it within 2e-9 m
// at 8 decimals.
D8_EXTRA_TEST(Sq8BimWorkingUnitsSeparate) {
  ProjectUnits p;
  p.working.Set(Q::Length, F("ft", 3));
  p.working.Set(Q::Area, F("ft2", 2));
  p.working.Set(Q::Volume, F("ft3", 2));
  p.working.Set(Q::Angle, F("grad", 1));
  p.working.Set(Q::Layout, F("lin", 2));
  p.working.Set(Q::Number, F("none", 3));
  p.dimension.Set(Q::Length, F("mm", 0));
  p.calculation.Set(Q::Length, F("cm", 1));
  d8test::Check(p.working.Show(Q::Length, 1.0) == "3.281 ft" && p.working.Show(Q::Area, 1.0) == "10.76 ft2" && p.working.Show(Q::Volume, 1.0) == "35.31 ft3", "working units: 1 m, 1 m2, 1 m3 show as 3.281 ft, 10.76 ft2, 35.31 ft3");
  d8test::Check(p.working.Show(Q::Angle, kPi / 2.0) == "100.0 gon" && p.working.Show(Q::Layout, 0.0254) == "1.00 in" && p.working.Show(Q::Number, 3.14159) == "3.142", "working units: angle in gon, layout in inches, unitless numbers with 3 decimals");
  d8test::Check(p.dimension.Show(Q::Length, 1.0) == "1000 mm" && p.calculation.Show(Q::Length, 1.0) == "100.0 cm", "working units: dimension and calculation units are their own settings");
  p.working.Set(Q::Length, F("yd", 2));
  d8test::Check(p.working.Show(Q::Length, 0.9144) == "1.00 yd" && p.dimension.Show(Q::Length, 1.0) == "1000 mm" && p.calculation.Show(Q::Length, 1.0) == "100.0 cm", "working units: changing the working length leaves dimension and calculation units alone");
  p.dimension.Set(Q::Length, F("in", 1));
  d8test::Check(p.dimension.Show(Q::Length, 0.0254) == "1.0 in" && p.working.Show(Q::Length, 0.9144) == "1.00 yd" && p.calculation.Show(Q::Length, 1.0) == "100.0 cm", "working units: changing the dimension unit leaves working and calculation units alone");
  p.calculation.Set(Q::Length, F("m", 3));
  d8test::Check(p.calculation.Show(Q::Length, 1.0) == "1.000 m" && p.working.Show(Q::Length, 0.9144) == "1.00 yd" && p.dimension.Show(Q::Length, 0.0254) == "1.0 in", "working units: changing the calculation unit leaves the other two alone");
  // input in working units
  p.working.Set(Q::Length, F("ft", 3));
  double v = 0;
  d8test::Check(p.working.Parse(Q::Length, "2.5", v) && Near(v, 0.762, 1e-12), "working units: input 2.5 under feet is 0.762 m");
  d8test::Check(p.working.Parse(Q::Length, "120cm", v) && Near(v, 1.2, 1e-12) && p.working.Parse(Q::Length, " 5 in ", v) && Near(v, 0.127, 1e-12), "working units: input with its own unit: 120cm = 1.2 m, 5 in = 0.127 m");
  d8test::Check(!p.working.Parse(Q::Length, "3 m2", v) && !p.working.Parse(Q::Length, "abc", v) && !p.working.Parse(Q::Length, "", v) && !p.working.Parse(Q::Length, "3 parsecs", v) && !p.working.Parse(Q::Length, "0x10", v), "working units: an area unit, text, nothing, an unknown unit or hex is not a length");
  d8test::Check(p.working.Parse(Q::Layout, "3 ft", v) && Near(v, 0.9144, 1e-12) && p.working.Parse(Q::Layout, "2", v) && Near(v, 0.0508, 1e-12), "working units: a sheet length takes model units, a bare number its layout unit (inches): 2 -> 0.0508 m");
  d8test::Check(!p.working.Parse(Q::Slope, "2", v) && !p.working.Parse(Q::Currency, "5", v), "working units: slope and currency are not typed in working units");
  d8test::Check(p.working.Parse(Q::Angle, "100", v) && Near(v, kPi / 2.0, 1e-12) && p.working.Parse(Q::Angle, "90 deg", v) && Near(v, kPi / 2.0, 1e-12) && !p.working.Parse(Q::Angle, "90 m", v), "working units: angle input 100 gon = pi/2, 90 deg = pi/2");
  d8test::Check(p.working.Parse(Q::Area, "10.7639", v) && Near(v, 10.7639 * 0.09290304, 1e-12) && p.working.Parse(Q::Number, "3.5", v) && Near(v, 3.5, 1e-15), "working units: area input in ft2 and unitless input");
  // metres to feet: the model does not move
  UnitSettings w;
  w.Set(Q::Length, F("m", 8));
  const double model = 12.345678;
  w.Set(Q::Length, F("ft", 8));
  double back = 0;
  d8test::Check(w.Parse(Q::Length, w.Show(Q::Length, model), back) && Near(back, model, 2e-9), "working units: metres to feet to metres returns the same length within 2e-9");
  d8test::Check(w.Show(Q::Length, model) == "40.50419291 ft", "working units: 12.345678 m is 40.50419291 ft (12.345678/0.3048)");
}

// D8-ARCHICAD-PROPS-0042: "Convert unit-typed values to text in the project's calculation units and text to numbers inside expressions,
// so descriptive strings can combine measured values with unit tags."
// 0.025 m with calculation unit mm/0 -> "25" (no symbol, even when the format shows symbols); with cm/1 -> "2.5"; 2.5 m2 in ft2/2 -> "26.91";
// 0.0237 m in mm/0 -> "24" (23.7); a calculation rounding of 5 mm turns 0.0237 into "25". The text is independent of the working and
// dimension units. Text to number: "25" -> 25, " -3.5 " -> -3.5, "1e2" -> 100; "12abc", "", "1 2", "0x10", "inf", "nan", "--3" are not numbers.
// A descriptive string "Slab 25 mm" is built from the text and the tag; multiplying the number of "25" by 1 cm (0.01 m) gives 0.25 m.
D8_EXTRA_TEST(Sq8BimStrCalcUnitStrToNum) {
  ProjectUnits p;
  p.calculation.Set(Q::Length, F("mm", 0));
  p.working.Set(Q::Length, F("ft", 3));
  p.dimension.Set(Q::Length, F("in", 1));
  d8test::Check(StrCalcUnit(p.calculation, Q::Length, 0.025) == "25", "strcalcunit: 25 mm in calculation millimetres is the text 25");
  d8test::Check(StrCalcUnit(p.calculation, Q::Length, 0.0237) == "24" && StrCalcUnit(p.calculation, Q::Length, 0.0231) == "23", "strcalcunit: 23.7 -> 24 and 23.1 -> 23");
  p.calculation.Set(Q::Length, F("cm", 1));
  d8test::Check(StrCalcUnit(p.calculation, Q::Length, 0.025) == "2.5", "strcalcunit: the same length in calculation centimetres is 2.5");
  p.calculation.Set(Q::Area, F("ft2", 2));
  d8test::Check(StrCalcUnit(p.calculation, Q::Area, 2.5) == "26.91", "strcalcunit: 2.5 m2 in calculation ft2 is 26.91");
  p.calculation.Set(Q::Length, F("mm", 0, 5.0, true));
  d8test::Check(StrCalcUnit(p.calculation, Q::Length, 0.0237) == "25" && StrCalcUnit(p.calculation, Q::Length, 0.025) == "25", "strcalcunit: the calculation rounding of 5 mm turns 23.7 into 25");
  d8test::Check(p.working.Show(Q::Length, 0.025) == "0.082 ft" && p.dimension.Show(Q::Length, 0.0254) == "1.0 in" && StrCalcUnit(p.calculation, Q::Length, 0.025) == "25", "strcalcunit: working and dimension units do not enter the calculation text");
  const std::string label = "Slab " + StrCalcUnit(p.calculation, Q::Length, 0.025) + " mm";
  d8test::Check(label == "Slab 25 mm", "strcalcunit: a descriptive string combines the text and a unit tag");
  double n = 0;
  d8test::Check(StrToNum("25", n) && n == 25.0 && StrToNum(" -3.5 ", n) && n == -3.5 && StrToNum("1e2", n) && n == 100.0 && StrToNum("0.25", n) && n == 0.25, "strtonum: 25, -3.5, 1e2 and 0.25 are numbers");
  d8test::Check(StrToNum("25", n) && Near(n * 0.01, 0.25, 1e-15), "strtonum: the number of '25' times 1 cm is 0.25 m");
  d8test::Check(!StrToNum("12abc", n) && !StrToNum("", n) && !StrToNum("1 2", n) && !StrToNum("0x10", n) && !StrToNum("inf", n) && !StrToNum("nan", n) && !StrToNum("--3", n) && !StrToNum("   ", n), "strtonum: 12abc, empty, '1 2', hex, inf, nan, --3 and blanks are not numbers");
}

}  // namespace
