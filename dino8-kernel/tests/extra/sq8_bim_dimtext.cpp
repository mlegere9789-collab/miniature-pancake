// SQ8 bim: dimension style primary and alternate units of include/dino8/kernel/bim8_dimtext.h.
// Expected strings are derived by hand from the meaning of the variables (rounding to a multiple, scale factor, decimals, zero-suppression
// bits, multiplier) before the code was run; none is the code's own output.
#include <cmath>
#include <string>

#include "dino8/kernel/bim8_dimtext.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

DimTextStyle Dec(int dec) {
  DimTextStyle s;
  s.dimlunit = 2;
  s.dimdec = dec;
  return s;
}
const std::string kDeg = "\xC2\xB0";

// D8-AUTOCAD-DIM-0024: "Let a dimension style set the primary unit format, precision, rounding (DIMRND), measurement scale factor (DIMLFAC),
// zero suppression, prefix and suffix, and angular unit format and precision."
// Oracle by hand:
//  1 format: 123.456 decimal 2 = "123.46"; scientific 2 = 1.23456e2 -> "1.23E+02"; 2.75 fractional with denominator 16 = "2 3/4"; 30.5 in = 2 ft
//    6.5 in: architectural with quarter-inch precision = 2'-6 1/2", engineering with 1 decimal = 2'-6.5"
//  2 precision: 3.14159 with 0, 3 and 8 decimals = "3", "3.142", "3.14159000"
//  3 DIMRND: round to the nearest multiple, ties away from zero: 7.3 by 0.5 = 7.5; 7.2 = 7.0; 7.25 = 7.5; -7.25 = -7.5; 7.5 by 1 = 8; 0.375 by 0.25 = 0.5; none: 7.30
//  4 DIMLFAC: 100 x 0.1 = 10; 10 x 2.54 = 25.4; applied before DIMRND: 73 x 0.1 = 7.3 -> 7.5 by 0.5 (rounding 73 first would give 7.30)
//  5 zero suppression (DIMZIN 4 leading, 8 trailing, 12 both): 12.5 with 4 decimals "12.5000" -> "12.5"; 12 -> "12"; 0.5 -> ".5000" (4), ".5" (12), "0.5" (8);
//    -0.5 -> "-.5000" (4); 1.5 keeps its leading digit with bit 4: "1.5000"; zero with 12 reads "0"
//  6 prefix and suffix around the number: prefix "R" suffix " mm" on 10 = "R10.00 mm"; applied after the scale: 10 x 2 = "R20.00 mm"
//  7 angular: 45.5 degrees decimal 2 = "45.50" + degree sign; DMS of 45 + 30/60 + 15/3600 degrees: 0 -> "46" deg sign, 2 -> 45 deg 30', 4 -> 45 deg 30'15",
//    6 -> 45 deg 30'15.00"; 30.5 DMS 0 -> "31" (tie away); gradians 45 deg = 50 gon "50.0g"; 90 deg = "100.00g"; radians 180 deg = "3.1416r";
//    DIMLFAC 2 and DIMRND 0.5 do not touch an angle; prefix/suffix do not either
//  8 a style with a bad value (6 as unit code, 9 decimals, DIMLFAC 0, negative rounding, DIMZIN 16, angular unit 4) is refused and the old style stays
D8_EXTRA_TEST(Sq8BimDimStylePrimaryUnits) {
  DimTextStyle s = Dec(2);
  d8test::Check(LinearText(s, 123.456) == "123.46", "dim primary: decimal 123.456 with 2 decimals is 123.46");
  s.dimlunit = 1;
  d8test::Check(LinearText(s, 123.456) == "1.23E+02", "dim primary: scientific 123.456 with 2 decimals is 1.23E+02");
  s.dimlunit = 5;
  s.dimdec = 4;
  d8test::Check(LinearText(s, 2.75) == "2 3/4", "dim primary: fractional 2.75 is 2 3/4");
  s.dimlunit = 4;
  s.dimdec = 2;
  d8test::Check(LinearText(s, 30.5) == "2'-6 1/2\"", "dim primary: architectural 30.5 in with quarter-inch precision is 2'-6 1/2\"");
  s.dimdec = 4;
  d8test::Check(LinearText(s, 30.3125) == "2'-6 5/16\"", "dim primary: architectural 30.3125 in with 1/16 in precision is 2'-6 5/16\"");
  s.dimdec = 2;
  d8test::Check(LinearText(s, 30.3125) == "2'-6 1/4\"", "dim primary: architectural 30.3125 in with 1/4 in precision is 2'-6 1/4\" (121.25 quarters round to 121)");
  s.dimlunit = 3;
  s.dimdec = 1;
  d8test::Check(LinearText(s, 30.5) == "2'-6.5\"", "dim primary: engineering 30.5 in with 1 decimal is 2'-6.5\"");
  // precision
  d8test::Check(LinearText(Dec(2), -0.001) == "0.00" && LinearText(Dec(2), -0.006) == "-0.01", "dim primary: a tiny negative reads 0.00, not -0.00");
  d8test::Check(LinearText(Dec(0), 3.14159) == "3" && LinearText(Dec(3), 3.14159) == "3.142" && LinearText(Dec(8), 3.14159) == "3.14159000", "dim primary: 0, 3 and 8 decimals of 3.14159");
  // rounding
  DimTextStyle r = Dec(2);
  r.dimrnd = 0.5;
  d8test::Check(LinearText(r, 7.3) == "7.50" && LinearText(r, 7.2) == "7.00" && LinearText(r, 7.25) == "7.50" && LinearText(r, -7.25) == "-7.50", "dim primary: DIMRND 0.5: 7.3 -> 7.50, 7.2 -> 7.00, 7.25 -> 7.50, -7.25 -> -7.50");
  r.dimrnd = 1.0;
  d8test::Check(LinearText(r, 7.5) == "8.00" && LinearText(r, 7.4) == "7.00", "dim primary: DIMRND 1: 7.5 -> 8, 7.4 -> 7");
  r.dimrnd = 0.25;
  d8test::Check(LinearText(r, 0.375) == "0.50" && LinearText(r, 0.37) == "0.25", "dim primary: DIMRND 0.25: 0.375 -> 0.50, 0.37 -> 0.25");
  r.dimrnd = 0.0;
  d8test::Check(LinearText(r, 7.3) == "7.30", "dim primary: DIMRND 0 leaves 7.30");
  // scale factor
  DimTextStyle f = Dec(2);
  f.dimlfac = 0.1;
  d8test::Check(LinearText(f, 100.0) == "10.00", "dim primary: DIMLFAC 0.1 reads 100 as 10.00");
  f.dimlfac = 2.54;
  d8test::Check(LinearText(f, 10.0) == "25.40" && LinearText(Dec(2), 100.0) == "100.00", "dim primary: DIMLFAC 2.54 reads 10 as 25.40; factor 1 leaves 100.00");
  f.dimlfac = 0.1;
  f.dimrnd = 0.5;
  d8test::Check(LinearText(f, 73.0) == "7.50", "dim primary: the scale factor is applied before the rounding (73 x 0.1 = 7.3 -> 7.50)");
  // zero suppression
  DimTextStyle z = Dec(4);
  z.dimzin = 8;
  d8test::Check(LinearText(z, 12.5) == "12.5" && LinearText(z, 12.0) == "12" && LinearText(z, 0.5) == "0.5" && LinearText(z, 12.5001) == "12.5001", "dim primary: DIMZIN 8 drops trailing zeros: 12.5, 12, 0.5, 12.5001 stays");
  z.dimzin = 4;
  d8test::Check(LinearText(z, 0.5) == ".5000" && LinearText(z, -0.5) == "-.5000" && LinearText(z, 1.5) == "1.5000" && LinearText(z, 10.5) == "10.5000", "dim primary: DIMZIN 4 drops the leading zero: .5000, -.5000; 1.5000 and 10.5000 keep their digits");
  z.dimzin = 12;
  d8test::Check(LinearText(z, 0.5) == ".5" && LinearText(z, 0.0) == "0" && LinearText(z, 12.0) == "12", "dim primary: DIMZIN 12 does both: .5, 0, 12");
  z.dimzin = 0;
  d8test::Check(LinearText(z, 0.5) == "0.5000" && LinearText(z, 12.0) == "12.0000", "dim primary: DIMZIN 0 suppresses nothing");
  // prefix and suffix
  DimTextStyle x = Dec(2);
  x.prefix = "R";
  x.suffix = " mm";
  d8test::Check(LinearText(x, 10.0) == "R10.00 mm", "dim primary: prefix R and suffix mm");
  x.dimlfac = 2.0;
  d8test::Check(LinearText(x, 10.0) == "R20.00 mm" && LinearText(Dec(2), 10.0) == "10.00", "dim primary: the prefix and suffix wrap the scaled value; no prefix, no suffix by default");
  // angular
  DimTextStyle a;
  a.dimaunit = 0;
  a.dimadec = 2;
  d8test::Check(AngularText(a, 45.5) == "45.50" + kDeg, "dim angular: decimal degrees 45.5 with 2 decimals");
  const double dms = 45.0 + 30.0 / 60.0 + 15.0 / 3600.0;
  d8test::Check(AngularText(a, -45.5) == "-45.50" + kDeg, "dim angular: a negative angle keeps its sign");
  a.dimaunit = 1;
  a.dimadec = 0;
  d8test::Check(AngularText(a, dms) == "46" + kDeg && AngularText(a, 30.5) == "31" + kDeg, "dim angular: DMS with precision 0 is whole degrees (45.504 -> 46, 30.5 -> 31)");
  a.dimadec = 2;
  d8test::Check(AngularText(a, dms) == "45" + kDeg + "30'", "dim angular: DMS with precision 2 is 45 deg 30 min");
  a.dimadec = 4;
  d8test::Check(AngularText(a, dms) == "45" + kDeg + "30'15\"", "dim angular: DMS with precision 4 is 45 deg 30 min 15 s");
  a.dimadec = 6;
  d8test::Check(AngularText(a, dms) == "45" + kDeg + "30'15.00\"", "dim angular: DMS with precision 6 has 2 decimals of seconds");
  a.dimaunit = 2;
  a.dimadec = 1;
  d8test::Check(AngularText(a, 45.0) == "50.0g", "dim angular: 45 degrees is 50.0 gradians");
  a.dimadec = 2;
  d8test::Check(AngularText(a, 90.0) == "100.00g", "dim angular: 90 degrees is 100.00 gradians");
  a.dimaunit = 3;
  a.dimadec = 4;
  d8test::Check(AngularText(a, 180.0) == "3.1416r", "dim angular: 180 degrees is 3.1416 radians");
  a.dimaunit = 0;
  a.dimadec = 2;
  a.dimlfac = 2.0;
  a.dimrnd = 0.5;
  a.prefix = "<";
  a.suffix = ">";
  d8test::Check(AngularText(a, 45.5) == "45.50" + kDeg && AngularText(a, 45.3) == "45.30" + kDeg, "dim angular: DIMLFAC, DIMRND, prefix and suffix do not apply to angles");
  // refusal
  DimTextStyle keep = Dec(3);
  const DimTextStyle good = keep;
  DimTextStyle bad = good;
  bool refused = true;
  bad = good; bad.dimlunit = 6; refused = refused && !SetDimStyle(keep, bad);
  bad = good; bad.dimdec = 9; refused = refused && !SetDimStyle(keep, bad);
  bad = good; bad.dimlfac = 0.0; refused = refused && !SetDimStyle(keep, bad);
  bad = good; bad.dimrnd = -0.5; refused = refused && !SetDimStyle(keep, bad);
  bad = good; bad.dimzin = 16; refused = refused && !SetDimStyle(keep, bad);
  bad = good; bad.dimaunit = 4; refused = refused && !SetDimStyle(keep, bad);
  bad = good; bad.dimadec = -1; refused = refused && !SetDimStyle(keep, bad);
  d8test::Check(refused && keep.dimdec == 3 && keep.dimlfac == 1.0 && keep.dimlunit == 2, "dim primary: a bad unit code, decimals, DIMLFAC 0, negative DIMRND, DIMZIN 16, angular unit 4 or negative angular decimals is refused");
  DimTextStyle ok = good;
  ok.dimdec = 8;
  ok.dimlfac = -2.0;
  ok.dimzin = 15;
  d8test::Check(SetDimStyle(keep, ok) && keep.dimdec == 8 && keep.dimlfac == -2.0, "dim primary: 8 decimals, a negative factor and DIMZIN 15 are accepted");
}

// D8-AUTOCAD-DIM-0025: "Let a dimension style add alternate units to the text with their own format, precision, multiplier (for example
// 25.4), rounding, prefix/suffix and zero suppression, placed after or below the primary value."
// Oracle by hand, measurement 10 (inches) with multiplier 25.4 = 254 (millimetres):
//  1 on / off: alternate off gives only the primary "10.00"; on gives a second text
//  2 multiplier 25.4: 10 -> "254.00"; multiplier 2: 20.00; the multiplier acts on the raw measurement, not on the DIMLFAC-scaled one (DIMLFAC 0.5
//    shows the primary 5.00 and the alternate still 254.00)
//  3 own format and precision: 1 decimal "254.0"; 0 decimals "254"; scientific 2 decimals "2.54E+02"; fractional with quarter precision: 10 x 0.275 = 2.75 -> "2 3/4"
//  4 rounding to 5: 254 -> 255 ("255.00"); to 10: 254 -> 250; 255 by 10 -> 260 (tie away)
//  5 prefix "[" and suffix "]": "[254.00]"
//  6 zero suppression: DIMALTZ 8 turns 254.00 into "254"; DIMALTZ 4 on 0.02 x 25.4 = 0.508 with 3 decimals gives ".508", without "0.508"; the primary zero
//    suppression does not act on the alternate
//  7 placement: after = "10.00 [254.00]", below = "10.00" + new line + "[254.00]"
//  8 the alternate has its own precision: primary 0 decimals "10" with alternate 2 decimals
//  9 a bad alternate (multiplier 0 or negative, 9 decimals, unit code 6, negative rounding, DIMALTZ 16) is refused
D8_EXTRA_TEST(Sq8BimDimStyleAlternateUnits) {
  DimTextStyle s = Dec(2);
  d8test::Check(DimensionText(s, 10.0) == "10.00" && AlternateText(s, 10.0).empty(), "dim alternate: off gives only the primary text");
  s.dimalt = true;
  s.altprefix = "[";
  s.altsuffix = "]";
  d8test::Check(DimensionText(s, 10.0) == "10.00 [254.00]", "dim alternate: 10 with multiplier 25.4 reads 10.00 [254.00]");
  s.dimaltf = 2.0;
  d8test::Check(AlternateText(s, 10.0) == "[20.00]", "dim alternate: multiplier 2 gives 20.00");
  s.dimaltf = 25.4;
  s.dimlfac = 0.5;
  d8test::Check(LinearText(s, 10.0) == "5.00" && AlternateText(s, 10.0) == "[254.00]", "dim alternate: the multiplier acts on the raw measurement, not the DIMLFAC-scaled one");
  s.dimlfac = 1.0;
  // own format and precision
  s.altprefix.clear();
  s.altsuffix.clear();
  s.dimaltd = 1;
  d8test::Check(AlternateText(s, 10.0) == "254.0", "dim alternate: 1 decimal");
  s.dimaltd = 0;
  d8test::Check(AlternateText(s, 10.0) == "254", "dim alternate: 0 decimals");
  s.dimaltu = 1;
  s.dimaltd = 2;
  d8test::Check(AlternateText(s, 10.0) == "2.54E+02", "dim alternate: scientific format");
  s.dimaltu = 5;
  s.dimaltd = 2;
  s.dimaltf = 0.275;
  d8test::Check(AlternateText(s, 10.0) == "2 3/4", "dim alternate: fractional format with quarter precision: 2.75 is 2 3/4");
  s.dimaltu = 2;
  s.dimaltd = 2;
  s.dimaltf = 25.4;
  // rounding
  s.dimaltrnd = 5.0;
  d8test::Check(AlternateText(s, 10.0) == "255.00", "dim alternate: rounding to 5 turns 254 into 255");
  s.dimaltrnd = 10.0;
  d8test::Check(AlternateText(s, 10.0) == "250.00" && AlternateText(s, 9.9) == "250.00", "dim alternate: rounding to 10 turns 254 into 250");
  s.dimaltf = 25.5;
  d8test::Check(AlternateText(s, 10.0) == "260.00", "dim alternate: 255 rounded to 10 is 260 (tie away from zero)");
  s.dimaltf = 25.4;
  s.dimaltrnd = 0.0;
  // zero suppression
  s.dimaltz = 8;
  d8test::Check(AlternateText(s, 10.0) == "254" && AlternateText(s, 10.5) == "266.7", "dim alternate: DIMALTZ 8 drops trailing zeros: 254 and 266.7");
  s.dimaltz = 4;
  s.dimaltd = 3;
  d8test::Check(AlternateText(s, 0.02) == ".508", "dim alternate: DIMALTZ 4 drops the leading zero of 0.508");
  s.dimaltz = 0;
  d8test::Check(AlternateText(s, 0.02) == "0.508", "dim alternate: without suppression 0.508");
  s.dimzin = 12;
  d8test::Check(AlternateText(s, 0.02) == "0.508" && LinearText(s, 0.5) == ".5", "dim alternate: the primary zero suppression does not act on the alternate text");
  s.dimzin = 0;
  s.dimaltd = 2;
  // placement
  s.altprefix = "[";
  s.altsuffix = "]";
  s.alt_below = false;
  d8test::Check(DimensionText(s, 10.0) == "10.00 [254.00]", "dim alternate: placed after the primary value");
  s.alt_below = true;
  d8test::Check(DimensionText(s, 10.0) == "10.00\n[254.00]", "dim alternate: placed below the primary value");
  s.alt_below = false;
  s.dimdec = 0;
  d8test::Check(DimensionText(s, 10.0) == "10 [254.00]", "dim alternate: the alternate keeps its own precision");
  // refusal
  DimTextStyle keep = s;
  DimTextStyle bad;
  bool refused = true;
  bad = s; bad.dimaltf = 0.0; refused = refused && !SetDimStyle(keep, bad);
  bad = s; bad.dimaltf = -25.4; refused = refused && !SetDimStyle(keep, bad);
  bad = s; bad.dimaltd = 9; refused = refused && !SetDimStyle(keep, bad);
  bad = s; bad.dimaltu = 6; refused = refused && !SetDimStyle(keep, bad);
  bad = s; bad.dimaltrnd = -1.0; refused = refused && !SetDimStyle(keep, bad);
  bad = s; bad.dimaltz = 16; refused = refused && !SetDimStyle(keep, bad);
  d8test::Check(refused && keep.dimaltf == 25.4 && keep.dimaltd == 2, "dim alternate: a zero or negative multiplier, 9 decimals, unit code 6, negative rounding or DIMALTZ 16 is refused");
  DimTextStyle ok = s;
  ok.dimaltd = 8;
  ok.dimaltf = 0.001;
  d8test::Check(SetDimStyle(keep, ok) && keep.dimaltd == 8 && keep.dimaltf == 0.001, "dim alternate: 8 decimals and a small positive multiplier are accepted");
}

}  // namespace
