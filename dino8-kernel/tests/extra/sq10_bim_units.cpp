// Tests of the per-quantity number formats of include/dino8/kernel/bim8_units.h (Register row D8-REVIT-PARAM-0031): unit, rounding increment (also a
// custom one), unit symbol, zero suppression and the plus sign. Expected texts are worked out by hand from the exact length definitions (1 in = 0.0254 m,
// 1 ft = 0.3048 m, 1 yd = 0.9144 m) and from rounding to the nearest multiple of the increment with halves away from zero.
#include <string>

#include "dino8/kernel/bim8_units.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

Format Fm(const char* unit, int decimals, double rounding = 0.0, bool symbol = true, bool suppress = false, bool plus = false) {
  Format f;
  f.unit = unit;
  f.decimals = decimals;
  f.rounding = rounding;
  f.symbol = symbol;
  f.suppress_zeros = suppress;
  f.show_plus = plus;
  return f;
}
std::string Len(double si, const Format& f) { return FormatValue(Quantity::Length, si, f); }

// D8-REVIT-PARAM-0031: every quantity has its own format: a unit of that quantity, a number of decimals, a rounding increment (also a custom value in
// the display unit), the unit symbol on or off, zero suppression (12.50 -> 12.5, 12.00 -> 12) and the plus sign for positive values; a format that is
// not valid for its quantity is refused and the previous one stays.
// 2.54 m is 100.00 in, 254.00 cm, 8.333 ft (2.54 / 0.3048 = 8.33333), 2.78 yd, 2540 mm, 0.0025 km. Rounding: 1.226 m to 0.05 is 24.52 -> 25 steps = 1.25;
// 1.224 m is 24.48 -> 24 = 1.20; 3.1 m = 10.1706 ft to 0.25 ft is 40.68 -> 41 = 10.25 ft, 3.0 m = 9.8425 ft is 39.37 -> 39 = 9.75 ft; 123.4 mm to
// 5 mm is 24.68 -> 25 = 125 mm; 0.125 m to 0.25 is exactly 0.5 -> 1 step = 0.25 and -0.125 gives -0.25. 10 m2 = 10 / 0.09290304 = 107.64 ft2.
D8_EXTRA_TEST(Sq10BimUnitFormatRoundingSymbolZerosSign) {
  d8test::Check(Len(2.54, Fm("in", 2)) == "100.00 in" && Len(2.54, Fm("cm", 2)) == "254.00 cm" && Len(2.54, Fm("ft", 3)) == "8.333 ft" && Len(2.54, Fm("yd", 2)) == "2.78 yd", "units: 2.54 m is 100.00 in, 254.00 cm, 8.333 ft, 2.78 yd");
  d8test::Check(Len(2.54, Fm("mm", 0)) == "2540 mm" && Len(2.54, Fm("km", 4)) == "0.0025 km" && Len(2.54, Fm("m", 1)) == "2.5 m", "units: 2540 mm, 0.0025 km, 2.5 m");
  d8test::Check(Len(1.226, Fm("m", 2, 0.05)) == "1.25 m" && Len(1.224, Fm("m", 2, 0.05)) == "1.20 m" && Len(1.0, Fm("m", 2, 0.05)) == "1.00 m", "rounding: 0.05 m increment: 1.226 -> 1.25, 1.224 -> 1.20, 1.0 stays");
  d8test::Check(Len(3.1, Fm("ft", 2, 0.25)) == "10.25 ft" && Len(3.0, Fm("ft", 2, 0.25)) == "9.75 ft", "rounding: a custom increment of 0.25 ft: 10.17 -> 10.25, 9.84 -> 9.75");
  d8test::Check(Len(0.1234, Fm("mm", 0, 5.0)) == "125 mm" && Len(0.125, Fm("m", 2, 0.25)) == "0.25 m" && Len(-0.125, Fm("m", 2, 0.25)) == "-0.25 m" && Len(0.12, Fm("m", 2, 0.25)) == "0.00 m", "rounding: 5 mm steps, a half goes away from zero (0.125 -> 0.25, -0.125 -> -0.25), 0.12 is under half a step");
  d8test::Check(Len(2.5, Fm("m", 2, 0.0)) == "2.50 m" && Len(2.5, Fm("m", 2, 0.0, false)) == "2.50", "symbol: on gives 2.50 m, off gives 2.50");
  d8test::Check(Len(12.5, Fm("m", 2, 0.0, true, true)) == "12.5 m" && Len(12.0, Fm("m", 2, 0.0, true, true)) == "12 m" && Len(0.0, Fm("m", 2, 0.0, true, true)) == "0 m" && Len(12.34, Fm("m", 2, 0.0, true, true)) == "12.34 m" && Len(100.0, Fm("m", 2, 0.0, true, true)) == "100 m", "zero suppression: 12.5, 12, 0, 12.34 and 100 (the zeros before the point stay)");
  d8test::Check(Len(100.0, Fm("m", 0, 0.0, true, true)) == "100 m" && Len(12.0, Fm("m", 2, 0.0, false, true)) == "12" && Len(12.5, Fm("m", 2)) == "12.50 m", "zero suppression: no decimals leaves 100 alone; without the symbol 12; switched off 12.50");
  d8test::Check(FormatValue(Quantity::Angle, 3.14159265358979323846 / 2.0, Fm("deg", 2, 0.0, true, true)) == "90\xC2\xB0" && FormatValue(Quantity::Angle, 3.14159265358979323846 / 2.0, Fm("deg", 2)) == "90.00\xC2\xB0", "zero suppression applies to every quantity: a right angle is 90 degrees");
  d8test::Check(Len(1.5, Fm("m", 2, 0.0, true, false, true)) == "+1.50 m" && Len(-1.5, Fm("m", 2, 0.0, true, false, true)) == "-1.50 m" && Len(0.0, Fm("m", 2, 0.0, true, false, true)) == "0.00 m" && Len(1.5, Fm("m", 2)) == "1.50 m", "sign: + before positive values only, none for zero, minus stays, off by default");
  d8test::Check(Len(0.004, Fm("m", 2, 0.0, true, false, true)) == "0.00 m" && Len(-0.004, Fm("m", 2, 0.0, true, false, true)) == "0.00 m", "sign: a value that shows as zero has no sign, and no minus either");
  d8test::Check(Len(1.5, Fm("m", 2, 0.0, true, true, true)) == "+1.5 m" && Len(2.0, Fm("m", 2, 0.0, false, true, true)) == "+2", "sign and zero suppression together: +1.5 m, +2");
  d8test::Check(FormatValue(Quantity::Currency, 5.0, Fm("usd", 2, 0.0, true, false, true)) == "+$5.00" && FormatValue(Quantity::Slope, 0.02, Fm("percent", 2, 0.0, true, false, true)) == "+2.00%", "sign: +$5.00 for a currency and +2.00% for a slope");
  d8test::Check(FormatValue(Quantity::Slope, 0.02, Fm("ratio", 0)) == "1:50" && FormatValue(Quantity::Slope, 0.25, Fm("rise12", 0, 0.0, true, false, true)) == "+3:12", "slope: 2 percent reads 1:50, a rise of 3 per 12 reads +3:12 with the sign");

  // Slope notations: 0.5 rise per run is 26.57 degrees (atan 0.5 = 26.565), 1:2 as a ratio, 50 percent, 6:12; 100 percent is 1:1, 25 percent is 1:4; a level slope has no ratio.
  d8test::Check(FormatValue(Quantity::Slope, 0.5, Fm("degrees", 2)) == "26.57\xC2\xB0" && FormatValue(Quantity::Slope, 0.5, Fm("ratio", 0)) == "1:2" && FormatValue(Quantity::Slope, 0.5, Fm("percent", 1)) == "50.0%" && FormatValue(Quantity::Slope, 0.5, Fm("rise12", 0)) == "6:12", "slope: 0.5 is 26.57 degrees, 1:2, 50.0 %, 6:12");
  d8test::Check(FormatValue(Quantity::Slope, 1.0, Fm("ratio", 0)) == "1:1" && FormatValue(Quantity::Slope, 0.25, Fm("ratio", 0)) == "1:4" && FormatValue(Quantity::Slope, 0.0, Fm("ratio", 0)) == "level" && FormatValue(Quantity::Slope, 0.0, Fm("percent", 2)) == "0.00%" && DisplayValue(Quantity::Slope, 0.0, Fm("ratio", 0)) == 0.0, "slope: 100 percent is 1:1, 25 percent is 1:4, a level slope has no ratio and reads level, 0.00 %");
  UnitSettings u;
  d8test::Check(u.Set(Quantity::Length, Fm("ft", 2)) && u.Show(Quantity::Length, 3.048) == "10.00 ft", "settings: the length format can be set to feet");
  d8test::Check(u.Show(Quantity::Area, 10.0) == "10.00 m2" && u.Show(Quantity::Volume, 2.0) == "2.00 m3" && u.Show(Quantity::Angle, 3.14159265358979323846) == "180.00\xC2\xB0", "settings: the other quantities keep their own formats");
  d8test::Check(u.Set(Quantity::Area, Fm("ft2", 2)) && u.Show(Quantity::Area, 10.0) == "107.64 ft2" && u.Show(Quantity::Length, 3.048) == "10.00 ft", "settings: setting the area format leaves the length format alone, 10 m2 is 107.64 ft2");
  Format z = Fm("m", 2, 0.0, true, true, true);
  d8test::Check(u.Set(Quantity::Length, z) && u.Show(Quantity::Length, 3.5) == "+3.5 m" && u.Get(Quantity::Length).suppress_zeros && u.Get(Quantity::Length).show_plus, "settings: zero suppression and the plus sign are part of the stored format");
  d8test::Check(!u.Set(Quantity::Length, Fm("m2", 2)) && !u.Set(Quantity::Length, Fm("m", 9)) && !u.Set(Quantity::Length, Fm("m", -1)) && !u.Set(Quantity::Length, Fm("m", 2, -0.5)) && !u.Set(Quantity::Length, Fm("nope", 2)), "settings refused: another quantity's unit, 9 or -1 decimals, a negative rounding increment, an unknown unit");
  d8test::Check(u.Show(Quantity::Length, 3.5) == "+3.5 m" && u.Get(Quantity::Length).unit == "m", "settings: a refused format changes nothing");
  d8test::Check(!FormatValid(Quantity::Area, Fm("m", 2)) && FormatValid(Quantity::Area, Fm("ha", 8)) && FormatValid(Quantity::Length, Fm("mm", 0)) && FormatValue(Quantity::Length, 1.0, Fm("kg", 2)).empty(), "format check: a length unit is not an area unit, 0 and 8 decimals are the limits, an unknown unit has no text");
}
}  // namespace
