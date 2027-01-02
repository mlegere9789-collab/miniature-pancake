// SQ11 drafting: dimension text rows of include/dino8/kernel/bim8_dimtext.h (zero suppression of feet and inches, the unit-format variables
// DIMLUNIT, DIMALTU, DIMAUNIT and the fraction format DIMFRAC). Every expected text is derived by hand below from the arithmetic of feet and
// inches (12 in per foot, binary fractions of an inch) and from the published meaning of the variables; none is the code's output.
#include <string>

#include "dino8/kernel/bim8_dimtext.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

DimTextStyle Arch(int dec, int zin) {
  DimTextStyle s;
  s.dimlunit = 4;
  s.dimdec = dec;
  s.dimzin = zin;
  return s;
}
const std::string kDeg = "\xC2\xB0";

// D8-AUTOCAD-SPLIT-7502: "Zero suppression of feet-and-inches dimension text: include or suppress zero feet and zero inches (DIMZIN values 0 to 3)
// for primary and alternate units."
// Definition (DXF reference, DIMZIN): 0 suppresses zero feet and precisely zero inches, 1 includes both, 2 includes zero feet and suppresses zero
// inches, 3 includes zero inches and suppresses zero feet. "Precisely zero inches" means no inch part at all (a fraction keeps the inch part).
// Architectural text with 1/4 in precision, inches given:
//   78.5 in = 6'-6 1/2"                      neither part is zero: the same for 0, 1, 2, 3
//    6.5 in = 0'-6 1/2": zero feet only      0 "6 1/2\""  1 "0'-6 1/2\""  2 "0'-6 1/2\""  3 "6 1/2\""
//   12   in = 1'-0": zero inches only        0 "1'"       1 "1'-0\""       2 "1'"           3 "1'-0\""
//    0   in = 0'-0": both zero               0 "0" (nothing left)  1 "0'-0\""  2 "0'"  3 "0\""
//    0.5 in = 0'-0 1/2": the fraction is an inch part, so only the feet part is zero: 0 "0 1/2\""  1 "0'-0 1/2\""  2 "0'-0 1/2\""  3 "0 1/2\""
//  -6.5 in: the sign stays in front: 0 "-6 1/2\""  1 "-0'-6 1/2\""  -12 in: 0 "-1'"  3 "-1'-0\""
// Engineering text with one decimal: 6.5 = 0'-6.5": 0 "6.5\"" 1 "0'-6.5\""; 12 = 1'-0.0": 0 "1'", 3 "1'-0.0\""; 12.04 rounds to 12.0 so the inches are
// precisely zero: 0 "1'"; 12.06 = 1'-0.1" has an inch part: stays "1'-0.1\"" for 0.
// Alternate units follow the same rule with DIMALTZ: 152.4 x (1/25.4) = 6 in = 0'-6": altz 0 "6\"", 1 "0'-6\"", 2 "0'-6\"", 3 "6\"".
// Other formats ignore the low bits: decimal 6.5 is "6.50" for DIMZIN 0 to 3; the bits 4 and 8 still act on decimals; DIMZIN 13 (8+4+1) on
// architectural text acts as 1 (the low two bits).
D8_EXTRA_TEST(Sq11DraftingDimZinFeetInches) {
  struct Row { double inches; const char* z0; const char* z1; const char* z2; const char* z3; };
  const Row rows[] = {
      {78.5, "6'-6 1/2\"", "6'-6 1/2\"", "6'-6 1/2\"", "6'-6 1/2\""},
      {6.5, "6 1/2\"", "0'-6 1/2\"", "0'-6 1/2\"", "6 1/2\""},
      {12.0, "1'", "1'-0\"", "1'", "1'-0\""},
      {0.0, "0", "0'-0\"", "0'", "0\""},
      {0.5, "0 1/2\"", "0'-0 1/2\"", "0'-0 1/2\"", "0 1/2\""},
      {-6.5, "-6 1/2\"", "-0'-6 1/2\"", "-0'-6 1/2\"", "-6 1/2\""},
      {-12.0, "-1'", "-1'-0\"", "-1'", "-1'-0\""},
      {9.0, "9\"", "0'-9\"", "0'-9\"", "9\""},
  };
  for (const Row& r : rows) {
    const std::string want[4] = {r.z0, r.z1, r.z2, r.z3};
    for (int z = 0; z < 4; ++z)
      d8test::Check(LinearText(Arch(2, z), r.inches) == want[z], ("dimzin " + std::to_string(z) + " architectural " + std::to_string(r.inches) + " in -> " + want[z]).c_str());
  }
  DimTextStyle e;
  e.dimlunit = 3;
  e.dimdec = 1;
  e.dimzin = 0;
  d8test::Check(LinearText(e, 6.5) == "6.5\"", "dimzin 0 engineering 6.5 in is 6.5\"");
  e.dimzin = 1;
  d8test::Check(LinearText(e, 6.5) == "0'-6.5\"", "dimzin 1 engineering 6.5 in is 0'-6.5\"");
  e.dimzin = 0;
  d8test::Check(LinearText(e, 12.0) == "1'", "dimzin 0 engineering 12 in is 1'");
  d8test::Check(LinearText(e, 12.04) == "1'", "dimzin 0 engineering 12.04 in rounds to 12.0 and is 1'");
  d8test::Check(LinearText(e, 12.06) == "1'-0.1\"", "dimzin 0 engineering 12.06 in is 1'-0.1\" (an inch part)");
  e.dimzin = 3;
  d8test::Check(LinearText(e, 12.0) == "1'-0.0\"", "dimzin 3 engineering 12 in is 1'-0.0\"");
  e.dimzin = 2;
  d8test::Check(LinearText(e, 12.0) == "1'", "dimzin 2 engineering 12 in is 1'");
  // alternate units
  DimTextStyle a;
  a.dimlunit = 2;
  a.dimalt = true;
  a.dimaltu = 4;
  a.dimaltd = 2;
  a.dimaltf = 1.0 / 25.4;
  const char* alt6[4] = {"6\"", "0'-6\"", "0'-6\"", "6\""};
  const char* alt12[4] = {"1'", "1'-0\"", "1'", "1'-0\""};
  for (int z = 0; z < 4; ++z) {
    a.dimaltz = z;
    d8test::Check(AlternateText(a, 152.4) == alt6[z], ("dimaltz " + std::to_string(z) + " alternate 152.4 mm = 6 in").c_str());
    d8test::Check(AlternateText(a, 304.8) == alt12[z], ("dimaltz " + std::to_string(z) + " alternate 304.8 mm = 12 in").c_str());
  }
  a.dimaltz = 0;
  a.dimzin = 3;  // the primary setting does not reach the alternate text
  d8test::Check(AlternateText(a, 152.4) == "6\"" && LinearText(a, 6.5) == "6.50", "the alternate zero rule is DIMALTZ, not DIMZIN");
  // other formats
  DimTextStyle d;
  d.dimlunit = 2;
  d.dimdec = 2;
  for (int z = 0; z < 4; ++z) {
    d.dimzin = z;
    d8test::Check(LinearText(d, 6.5) == "6.50" && LinearText(d, 0.0) == "0.00", "decimal text ignores DIMZIN 0 to 3");
  }
  d.dimzin = 12;
  d8test::Check(LinearText(d, 0.5) == ".5", "decimal bits 4 and 8 still suppress zeros");
  DimTextStyle z13 = Arch(2, 13);
  d8test::Check(LinearText(z13, 6.5) == "0'-6 1/2\"" && LinearText(z13, 12.0) == "1'-0\"", "dimzin 13 acts as 1 on architectural text");
  DimTextStyle z12 = Arch(2, 12);
  d8test::Check(LinearText(z12, 6.5) == "6 1/2\"", "dimzin 12 acts as 0 on architectural text");
  // Text that is not in the feet-and-inches form is left exactly as it is, whatever DIMZIN says: no foot mark, no dash after it, no closing inch mark, empty text.
  const char* odd[] = {"", "6.50", "-6.50\"", "-0.00\"", "5'", "5'6\"", "5'-6", "-6'"};
  for (const char* t : odd)
    for (int z = 0; z < 4; ++z) d8test::Check(dimdetail::SuppressFeetInchesZeros(t, z) == t, (std::string("text '") + t + "' is not feet-and-inches: unchanged for DIMZIN " + std::to_string(z)).c_str());
}

// D8-AUTOCAD-CENSUS-0303: "Dino 8 provides the DIMLUNIT system variable, which holds or controls: unit format of linear dimensions."
// The value 5432.1 in: 5432.1 / 12 = 452.675 so 452 ft; 5432.1 - 5424 = 8.1 in.
//  1 scientific, 3 decimals: 5.4321E+03 -> "5.432E+03"          2 decimal, 2 decimals: "5432.10"
//  3 engineering, 1 decimal: 452'-8.1"                            4 architectural, 3 (eighths): 8.1 in = 8 + 0.8/8 -> 8 1/8 (rounds to 1/8): 452'-8 1/8"
//  5 fractional, 3 (eighths): 5432 + 0.1 -> 1/8 : "5432 1/8"
// 0 and 6 are not unit formats and are refused, the style stays.
D8_EXTRA_TEST(Sq11DraftingDimlunitFormats) {
  DimTextStyle s;
  s.dimdec = 3;
  s.dimlunit = 1;
  d8test::Check(LinearText(s, 5432.1) == "5.432E+03", "dimlunit 1 scientific 5432.1 with 3 decimals");
  s.dimlunit = 2;
  s.dimdec = 2;
  d8test::Check(LinearText(s, 5432.1) == "5432.10", "dimlunit 2 decimal 5432.1 with 2 decimals");
  s.dimlunit = 3;
  s.dimdec = 1;
  d8test::Check(LinearText(s, 5432.1) == "452'-8.1\"", "dimlunit 3 engineering 5432.1 in with 1 decimal");
  s.dimlunit = 4;
  s.dimdec = 3;
  d8test::Check(LinearText(s, 5432.1) == "452'-8 1/8\"", "dimlunit 4 architectural 5432.1 in with eighths");
  s.dimlunit = 5;
  d8test::Check(LinearText(s, 5432.1) == "5432 1/8", "dimlunit 5 fractional 5432.1 with eighths");
  // each code gives a different text for the same value
  d8test::Check(LinearText(Arch(3, 0), 5432.1) != LinearText([] { DimTextStyle t; t.dimlunit = 5; t.dimdec = 3; return t; }(), 5432.1), "architectural and fractional differ");
  // Engineering carry: 11.96 in with one decimal rounds to 12.0 in and is 1'-0.0" (23.96 in is 2'-0.0"). Architectural eighths: 98.2 in = 8 ft 2.2 in, the nearest eighth of 2.2 is 2.25 = 2 1/4
  // (a sixteenth grid would give 2 3/16). Fractional units without a whole part or without a fraction: 0.25 = "1/4", 3 = "3". A negative value keeps its sign in every format; -0.001 and
  // -0.004 with 2 decimals are "0.00" (no minus zero), -0.006 is "-0.01".
  DimTextStyle e1;
  e1.dimlunit = 3;
  e1.dimdec = 1;
  e1.dimzin = 1;  // keep the zero parts so that the carried text 1'-0.0" stays visible
  d8test::Check(LinearText(e1, 11.96) == "1'-0.0\"" && LinearText(e1, 23.96) == "2'-0.0\"" && LinearText(e1, 11.94) == "0'-11.9\"", "engineering: 11.96 in carries to 1'-0.0\" (DIMZIN 1), 11.94 does not");
  e1.dimzin = 0;
  d8test::Check(LinearText(e1, 11.96) == "1'" && LinearText(Arch(3, 0), 98.2) == "8'-2 1/4\"" && LinearText(Arch(3, 0), -77.625) == "-6'-5 5/8\"" && LinearText(e1, -30.5) == "-2'-6.5\"", "architectural 98.2 in is 8'-2 1/4\"; negatives keep the sign");
  DimTextStyle fr;
  fr.dimlunit = 5;
  fr.dimdec = 3;
  d8test::Check(LinearText(fr, 0.25) == "1/4" && LinearText(fr, 3.0) == "3" && LinearText(fr, -0.25) == "-1/4" && LinearText(fr, -2.5) == "-2 1/2", "fractional: fraction only, whole only, negatives");
  DimTextStyle dc;
  dc.dimlunit = 2;
  dc.dimdec = 2;
  dc.dimzin = 8;  // the decimal format also takes DIMZIN bit 8 (trailing zeros dropped): 5432.1 is "5432.1" and 5432 is "5432"
  d8test::Check(LinearText(dc, 5432.1) == "5432.1" && LinearText(dc, 5432.0) == "5432", "decimal text with DIMZIN 8 drops trailing zeros");
  dc.dimzin = 0;
  d8test::Check(LinearText(dc, -1.234) == "-1.23" && LinearText(dc, -0.001) == "0.00" && LinearText(dc, -0.004) == "0.00" && LinearText(dc, -0.006) == "-0.01", "decimal: negatives and no minus zero");
  DimTextStyle keep = s, bad = s;
  bad.dimlunit = 0;
  d8test::Check(!SetDimStyle(keep, bad) && keep.dimlunit == 5, "dimlunit 0 refused, style unchanged");
  bad.dimlunit = 6;
  d8test::Check(!SetDimStyle(keep, bad) && keep.dimlunit == 5, "dimlunit 6 refused, style unchanged");
  bad.dimlunit = 1;
  d8test::Check(SetDimStyle(keep, bad) && keep.dimlunit == 1, "dimlunit 1 accepted");
  bad.dimlunit = 5;
  d8test::Check(SetDimStyle(keep, bad) && keep.dimlunit == 5, "dimlunit 5 accepted");
  // the code applies to the measured value only after DIMLFAC: 543.21 x 10 in fractional
  DimTextStyle f;
  f.dimlunit = 5;
  f.dimdec = 3;
  f.dimlfac = 10;
  d8test::Check(LinearText(f, 543.21) == "5432 1/8", "dimlunit 5 text of 543.21 x DIMLFAC 10");
}

// D8-AUTOCAD-CENSUS-0277: "Dino 8 provides the DIMALTU system variable, which holds or controls: format of alternate units."
// Alternate text = measured x DIMALTF in the chosen format; with DIMALTF 1 the value 5432.1 gives the same texts as above for 1 to 5. Off: no text.
D8_EXTRA_TEST(Sq11DraftingDimaltuFormats) {
  DimTextStyle s;
  s.dimalt = true;
  s.dimaltf = 1.0;
  s.dimaltd = 3;
  s.dimaltu = 1;
  d8test::Check(AlternateText(s, 5432.1) == "5.432E+03", "dimaltu 1 scientific");
  s.dimaltu = 2;
  s.dimaltd = 2;
  d8test::Check(AlternateText(s, 5432.1) == "5432.10", "dimaltu 2 decimal");
  s.dimaltu = 3;
  s.dimaltd = 1;
  d8test::Check(AlternateText(s, 5432.1) == "452'-8.1\"", "dimaltu 3 engineering");
  s.dimaltu = 4;
  s.dimaltd = 3;
  d8test::Check(AlternateText(s, 5432.1) == "452'-8 1/8\"", "dimaltu 4 architectural");
  s.dimaltu = 5;
  d8test::Check(AlternateText(s, 5432.1) == "5432 1/8", "dimaltu 5 fractional");
  // the primary format does not decide the alternate one
  s.dimlunit = 2;
  s.dimaltu = 3;
  s.dimaltd = 1;
  s.dimaltf = 1.0;
  d8test::Check(AlternateText(s, 30.5) == "2'-6.5\"" && LinearText(s, 30.5) == "30.50", "alternate engineering beside a decimal primary");
  d8test::Check(DimensionText(s, 30.5) == "30.50 2'-6.5\"", "the alternate follows the primary after a space");
  // the multiplier acts before the format: 100 x 2.54 = 254 -> scientific with 3 decimals 2.540E+02
  s.dimaltu = 1;
  s.dimaltd = 3;
  s.dimaltf = 2.54;
  d8test::Check(AlternateText(s, 100.0) == "2.540E+02", "the multiplier acts before the alternate format");
  s.dimaltf = 1.0;
  s.dimaltu = 3;
  s.dimaltd = 1;
  s.dimalt = false;
  d8test::Check(AlternateText(s, 30.5).empty() && DimensionText(s, 30.5) == "30.50", "no alternate text with DIMALT off");
  s.dimalt = true;
  // Alternate prefix and suffix are their own: P5432.10S primary text belongs to the primary; the alternate of 5432.1 in decimal with 2 decimals is "[5432.10]".
  DimTextStyle ps;
  ps.dimalt = true;
  ps.dimaltu = 2;
  ps.dimaltd = 2;
  ps.dimaltf = 1.0;
  ps.prefix = "P";
  ps.suffix = "S";
  ps.altprefix = "[";
  ps.altsuffix = "]";
  ps.dimaltz = 8;  // the alternate decimal text takes DIMALTZ bit 8 (trailing zeros dropped): "[5432.1]"
  d8test::Check(AlternateText(ps, 5432.1) == "[5432.1]" && AlternateText(ps, 5432.0) == "[5432]", "decimal alternate text with DIMALTZ 8 drops trailing zeros");
  ps.dimaltz = 0;
  d8test::Check(AlternateText(ps, 5432.1) == "[5432.10]" && LinearText(ps, 5432.1) == "P5432.10S", "alternate prefix and suffix are separate from the primary ones");
  // Alternate rounding is DIMALTRND, not DIMRND: 40 mm x (1/25.4) = 1.5748 in; DIMALTRND 0.25 gives 1.50 (DIMRND 0 does not round), DIMRND 1 with DIMALTRND 0 leaves 1.57.
  DimTextStyle rn;
  rn.dimalt = true;
  rn.dimaltu = 2;
  rn.dimaltd = 2;
  rn.dimaltf = 1.0 / 25.4;
  rn.dimaltrnd = 0.25;
  d8test::Check(AlternateText(rn, 40.0) == "1.50", "alternate rounding to a quarter");
  rn.dimaltrnd = 0.0;
  rn.dimrnd = 1.0;
  d8test::Check(AlternateText(rn, 40.0) == "1.57", "the primary rounding does not reach the alternate text");
  DimTextStyle keep = s, bad = s;
  bad.dimaltu = 0;
  d8test::Check(!SetDimStyle(keep, bad) && keep.dimaltu == 3, "dimaltu 0 refused");
  bad.dimaltu = 6;
  d8test::Check(!SetDimStyle(keep, bad) && keep.dimaltu == 3, "dimaltu 6 refused");
}

// D8-AUTOCAD-CENSUS-0284: "Dino 8 provides the DIMAUNIT system variable, which holds or controls: unit format of angular dimensions."
// 12.3456 degrees: 0 decimal degrees with 3 decimals "12.346" + degree sign; 1 degrees/minutes/seconds: 12.3456 x 60 = 740.736 min -> with
// precision 2 minutes: 741 min = 12 d 21' ; precision 4 seconds: 12.3456 x 3600 = 44444.16 s -> 44444 s = 12 d 20' 44"; precision 0: 12 d;
// 2 gradians: x 400/360 = 13.7173 -> "13.72g"; 3 radians: x pi/180 = 0.215471 -> "0.2155r"; the unit follows the code (a different text each).
// A negative angle keeps its sign: -45 -> "-45.0" + degree sign. A code above 3 is refused here (the variable's surveyor setting is not
// part of the dimension text; see the split row).
D8_EXTRA_TEST(Sq11DraftingDimaunitFormats) {
  DimTextStyle s;
  s.dimaunit = 0;
  s.dimadec = 3;
  d8test::Check(AngularText(s, 12.3456) == "12.346" + kDeg, "dimaunit 0 decimal degrees 12.3456 with 3 decimals");
  s.dimaunit = 1;
  s.dimadec = 2;
  d8test::Check(AngularText(s, 12.3456) == "12" + kDeg + "21'", "dimaunit 1 degrees minutes, precision 2");
  s.dimadec = 4;
  d8test::Check(AngularText(s, 12.3456) == "12" + kDeg + "20'44\"", "dimaunit 1 degrees minutes seconds, precision 4");
  s.dimadec = 0;
  d8test::Check(AngularText(s, 12.3456) == "12" + kDeg, "dimaunit 1 whole degrees, precision 0");
  s.dimadec = 5;
  d8test::Check(AngularText(s, 12.3456) == "12" + kDeg + "20'44.2\"", "dimaunit 1 precision 5: one decimal of seconds (44.16 -> 44.2)");
  s.dimadec = 6;
  d8test::Check(AngularText(s, 12.3456) == "12" + kDeg + "20'44.16\"", "dimaunit 1 precision 6: two decimals of seconds");
  s.dimaunit = 2;
  s.dimadec = 2;
  d8test::Check(AngularText(s, 12.3456) == "13.72g", "dimaunit 2 gradians");
  s.dimaunit = 3;
  s.dimadec = 4;
  d8test::Check(AngularText(s, 12.3456) == "0.2155r", "dimaunit 3 radians");
  s.dimaunit = 0;
  s.dimadec = 1;
  d8test::Check(AngularText(s, -45.0) == "-45.0" + kDeg, "a negative angle keeps its sign");
  // Precision 1 and 3 behave as the next finer one the doc names (1 or 2 minutes, 3 or 4 seconds); large angles carry the degrees through the 3600 s per degree: 100.5 = 100 d 30' 0",
  // 270.25 = 270 d 15' 0"; a value under one degree and zero keep their sign rule: 0.5 -> "0.5", 0 -> "0.0" without a minus, -0.5 -> "-0.5" and in minutes and seconds "-0 d 30' 0"".
  s.dimaunit = 1;
  s.dimadec = 1;
  d8test::Check(AngularText(s, 12.3456) == "12" + kDeg + "21'", "dimaunit 1 precision 1 is minutes too");
  s.dimadec = 3;
  d8test::Check(AngularText(s, 12.3456) == "12" + kDeg + "20'44\"", "dimaunit 1 precision 3 is whole seconds");
  s.dimadec = 4;
  d8test::Check(AngularText(s, 100.5) == "100" + kDeg + "30'0\"" && AngularText(s, 270.25) == "270" + kDeg + "15'0\"" && AngularText(s, 0.0) == "0" + kDeg + "0'0\"", "dimaunit 1 precision 4 for 100.5, 270.25 and 0");
  s.dimadec = 2;
  d8test::Check(AngularText(s, 270.25) == "270" + kDeg + "15'" && AngularText(s, -0.5) == "-0" + kDeg + "30'", "dimaunit 1 precision 2: 270 d 15' and -0 d 30'");
  s.dimaunit = 0;
  s.dimadec = 1;
  d8test::Check(AngularText(s, 0.5) == "0.5" + kDeg && AngularText(s, 0.0) == "0.0" + kDeg && AngularText(s, -0.5) == "-0.5" + kDeg, "a small angle, zero and a small negative angle in decimal degrees");
  DimTextStyle keep = s, bad = s;
  bad.dimaunit = 4;
  d8test::Check(!SetDimStyle(keep, bad) && keep.dimaunit == 0, "dimaunit 4 refused, style unchanged");
  bad.dimaunit = -1;
  d8test::Check(!SetDimStyle(keep, bad) && keep.dimaunit == 0, "dimaunit -1 refused, style unchanged");
  bad.dimaunit = 3;
  d8test::Check(SetDimStyle(keep, bad) && keep.dimaunit == 3, "dimaunit 3 accepted");
  bad.dimaunit = 0;
  d8test::Check(SetDimStyle(keep, bad) && keep.dimaunit == 0, "dimaunit 0 accepted");
  // linear settings do not reach angles
  DimTextStyle l;
  l.dimlunit = 5;
  l.dimlfac = 3;
  l.dimadec = 2;
  d8test::Check(AngularText(l, 12.5) == "12.50" + kDeg, "DIMLUNIT and DIMLFAC do not change an angle");
}

// D8-AUTOCAD-CENSUS-0295: "Dino 8 provides the DIMFRAC system variable, which holds or controls: fraction format for architectural and fractional units."
// The stacked-fraction code of multiline text (DXF reference): \Snum/den; a horizontal bar, \Snum#den; a diagonal bar. DIMFRAC 0 horizontal stack,
// 1 diagonal stack, 2 not stacked.
//   architectural 77.625 in = 6 ft (72) + 5.625 in = 5 5/8 in (eighths): 2 "6'-5 5/8\"", 0 "6'-5 \S5/8;\"", 1 "6'-5 \S5#8;\""
//   fractional 2.5 (eighths) = 2 4/8 = "2 1/2": 0 "2 \S1/2;" 1 "2 \S1#2;" ; 0.25 = "1/4": 0 "\S1/4;"
//   no fraction (72 in -> "6'", 3 fractional "3") and decimal text never get a code; a fraction in the alternate text is formatted the same way.
// Values other than 0, 1, 2 are refused.
D8_EXTRA_TEST(Sq11DraftingDimfracFormats) {
  DimTextStyle a;
  a.dimlunit = 4;
  a.dimdec = 3;
  a.dimfrac = 2;
  d8test::Check(LinearText(a, 77.625) == "6'-5 5/8\"", "dimfrac 2 architectural 77.625 in is plain 5/8");
  a.dimfrac = 0;
  d8test::Check(LinearText(a, 77.625) == "6'-5 \\S5/8;\"", "dimfrac 0 architectural 77.625 in is a horizontal stack");
  a.dimfrac = 1;
  d8test::Check(LinearText(a, 77.625) == "6'-5 \\S5#8;\"", "dimfrac 1 architectural 77.625 in is a diagonal stack");
  d8test::Check(LinearText(a, 72.0) == "6'", "no fraction, no stack code (architectural 72 in)");
  DimTextStyle f;
  f.dimlunit = 5;
  f.dimdec = 3;
  f.dimfrac = 0;
  d8test::Check(LinearText(f, 2.5) == "2 \\S1/2;", "dimfrac 0 fractional 2.5");
  f.dimfrac = 1;
  d8test::Check(LinearText(f, 2.5) == "2 \\S1#2;", "dimfrac 1 fractional 2.5");
  f.dimfrac = 0;
  d8test::Check(LinearText(f, 0.25) == "\\S1/4;", "dimfrac 0 fractional 0.25 (fraction only)");
  d8test::Check(LinearText(f, 3.0) == "3", "dimfrac 0 fractional 3 has no fraction");
  f.dimdec = 5;  // 1/32 in: 2.53125 = 2 17/32 (two-digit numerator and denominator)
  d8test::Check(LinearText(f, 2.53125) == "2 \\S17/32;", "dimfrac 0 with a two-digit numerator and denominator");
  f.dimfrac = 1;
  d8test::Check(LinearText(f, 2.53125) == "2 \\S17#32;", "dimfrac 1 with a two-digit numerator and denominator");
  f.dimdec = 7;  // 1/128 in: 2.8203125 = 2 + 105/128 (a zero inside the numerator), and 0.80078125 x 256 = 205/256 with dec 8 (a zero inside the numerator again, hundreds)
  f.dimfrac = 0;
  d8test::Check(LinearText(f, 2.8203125) == "2 \\S105/128;", "dimfrac 0 with a zero inside the numerator");
  f.dimdec = 8;
  d8test::Check(LinearText(f, 0.80078125) == "\\S205/256;", "dimfrac 0 with the numerator 205 over 256");
  f.dimdec = 3;
  f.dimfrac = 0;
  f.dimfrac = 2;
  d8test::Check(LinearText(f, 2.5) == "2 1/2" && LinearText(f, 0.25) == "1/4", "dimfrac 2 fractional stays plain");
  DimTextStyle d;
  d.dimlunit = 2;
  d.dimdec = 2;
  for (int k = 0; k < 3; ++k) {
    d.dimfrac = k;
    d8test::Check(LinearText(d, 2.5) == "2.50", "decimal text is not changed by DIMFRAC");
  }
  d.dimlunit = 3;
  d.dimdec = 1;
  d.dimfrac = 0;
  d8test::Check(LinearText(d, 30.5) == "2'-6.5\"", "engineering text is not changed by DIMFRAC");
  DimTextStyle alt;
  alt.dimalt = true;
  alt.dimaltu = 5;
  alt.dimaltd = 3;
  alt.dimaltf = 1.0;
  alt.dimfrac = 0;
  d8test::Check(AlternateText(alt, 2.5) == "2 \\S1/2;", "the alternate fractional text is stacked too");
  DimTextStyle keep = a, bad = a;
  bad.dimfrac = 3;
  d8test::Check(!SetDimStyle(keep, bad) && keep.dimfrac == 1, "dimfrac 3 refused, style unchanged");
  bad.dimfrac = -1;
  d8test::Check(!SetDimStyle(keep, bad) && keep.dimfrac == 1, "dimfrac -1 refused, style unchanged");
  bad.dimfrac = 0;
  d8test::Check(SetDimStyle(keep, bad) && keep.dimfrac == 0, "dimfrac 0 accepted");
}

}  // namespace
