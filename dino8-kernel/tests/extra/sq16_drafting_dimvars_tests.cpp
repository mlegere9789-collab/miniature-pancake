// SQ16 drafting: the dimension-text variables DIMDSEP, DIMADEC, DIMZIN, DIMALTF, the dimension text with prefix, suffix, user text and alternate units, and
// DIMFXL (include/dino8/kernel/cad2d_sq16_dim.h, cad2d_sysvars.h). Every expected value is worked out on paper in the comment above its test from the plain
// arithmetic of rounding and scaling; none is read back from the code under test.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq14_vars.h"
#include "dino8/kernel/cad2d_sq16_dim.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using namespace dino8::kernel::cad2d::sq16;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
const std::string kDeg = "\xC2\xB0";

// DIMDSEP accepts one printable character that is not a digit, a minus sign or a blank, and refuses the rest with the value unchanged.
void CheckDsepRefusals(sv::Store& s, const std::string& keep) {
  const char* bad[] = {"", "..", ",,", "ab", "5", "0", "-", " ", ".5", "\t", "\xC3\xA9"};
  for (const char* b : bad) {
    d8test::Check(s.SetText("DIMDSEP", b) == sv::Res::OutOfRange && s.Str("DIMDSEP") == keep, (std::string("DIMDSEP refuses '") + b + "' and keeps '" + keep + "'").c_str());
  }
}

// D8-AUTOCAD-CENSUS-0294: "Dino 8 provides the DIMDSEP system variable, which holds or controls: decimal separator character."
// The variable holds one character, "." at the start in both unit systems. Dimension numbers use it in place of the decimal point. By hand: 1234.5678 with 2 places is 1234.57
// (the third place, 7, rounds the 6 up; no tie), so "." gives 1234.57 and "," gives 1234,57, ";" gives 1234;57. With 0 places the number is 1235 and has no separator at all.
// -3.14159 with 3 places is -3.142 and -3,142 with ",". 2.5 with 4 places is 2.5000 and 2,5000. The alternate number uses it too: 10 x 25.4 = 254 with 2 places is 254.00
// and 254,00. A value that rounds to zero keeps no sign: -0.0004 with 2 places is 0.00, with "," 0,00. The variable is written into the drawing text and read back; entering "." goes
// back to the point; the value in a store of another unit system is unaffected.
D8_EXTRA_TEST(Sq16DimDsepDecimalSeparator) {
  sv::Store s(false), m(true);
  d8test::Check(s.Str("DIMDSEP") == "." && m.Str("DIMDSEP") == ".", "DIMDSEP is a full stop at the start, imperial and metric");
  d8test::Check(PrimaryMeasurementText(s, 1234.5678, 1, 2) == "1234.57", "full stop: 1234.5678 with 2 places is 1234.57");
  d8test::Check(s.SetText("DIMDSEP", ",") == sv::Res::Ok && s.Str("DIMDSEP") == ",", "DIMDSEP accepts a comma");
  d8test::Check(PrimaryMeasurementText(s, 1234.5678, 1, 2) == "1234,57", "comma: 1234.5678 with 2 places is 1234,57");
  d8test::Check(PrimaryMeasurementText(m, 1234.5678, 1, 2) == "1234.57", "another store keeps the full stop");
  d8test::Check(PrimaryMeasurementText(s, 1234.5678, 1, 0) == "1235", "no places: 1235, no separator");
  d8test::Check(PrimaryMeasurementText(s, -3.14159, 1, 3) == "-3,142", "negative: -3,142");
  d8test::Check(PrimaryMeasurementText(s, 2.5, 1, 4) == "2,5000", "2,5000");
  d8test::Check(PrimaryMeasurementText(s, -0.0004, 1, 2) == "0,00" && PrimaryMeasurementText(s, 0.0004, 1, 2) == "0,00", "rounds to zero: 0,00 with no sign");
  d8test::Check(AlternateMeasurementText(s, 10, 2) == "254,00", "the alternate number uses it too: 254,00");
  d8test::Check(s.SetText("DIMDSEP", ";") == sv::Res::Ok && PrimaryMeasurementText(s, 1234.5678, 1, 2) == "1234;57", "any character: ;");
  CheckDsepRefusals(s, ";");
  d8test::Check(s.SetText("DIMDSEP", "'") == sv::Res::Ok && s.SetText("DIMDSEP", "#") == sv::Res::Ok && s.Str("DIMDSEP") == "#", "an apostrophe and a hash are characters too");
  // The drawing text.
  s.SetText("DIMDSEP", ",");
  const std::string saved = s.SaveDrawing();
  d8test::Check(saved.find("DIMDSEP=,\n") != std::string::npos, "DIMDSEP is written into the drawing text");
  sv::Store back(false);
  d8test::Check(back.Str("DIMDSEP") == "." && back.LoadDrawing(saved) > 0 && back.Str("DIMDSEP") == ",", "read back from the drawing text");
  sv::Store other(false);
  other.SetText("DIMDSEP", ";");
  other.LoadDrawing("CLAYER=0\n");
  d8test::Check(other.Str("DIMDSEP") == ".", "a drawing text without DIMDSEP resets it to the full stop");
  d8test::Check(s.SetText("DIMDSEP", ".") == sv::Res::Ok && PrimaryMeasurementText(s, 1234.5678, 1, 2) == "1234.57" && AlternateMeasurementText(s, 10, 2) == "254.00", "a full stop goes back to the point");
  d8test::Check(s.SetNumber("DIMDSEP", 1) == sv::Res::BadType && s.Str("DIMDSEP") == ".", "a number cannot be set into a text variable");
}

// D8-RHINO-CENSUS-0061: "Dino 8 provides the Dimension decimal separator setting that does the following: character used between whole and fraction."
// The number text of a dimension puts the setting's character between the whole part and the fraction, and nowhere else. 7.25 with 2 places: "7.25" or with ',' "7,25", with '.'
// replaced by 'x' "7x25". 1000.5 with 1 place and ',' is "1000,5": the whole part keeps no thousands mark. 0.75 with 3 places is "0,750". Whole numbers (5 with 0 places) carry no separator;
// 5 with 2 places and ',' is "5,00" (a separator between the whole 5 and the fraction 00). A length times the length factor: 4 x 2.5 = 10 with 1 place is "10,0". The separator character is one of the
// setting's single characters; a longer text is refused. The places are 0 to 8: 2.5 with 12 places is 2.50000000 (8 places), 2.6 with -2 places is 3.
D8_EXTRA_TEST(Sq16DimensionDecimalSeparatorSetting) {
  sv::Store s(false);
  auto num = [&](double v, int dec) { return PrimaryMeasurementText(s, v, 1, dec); };
  d8test::Check(num(7.25, 2) == "7.25" && num(1000.5, 1) == "1000.5" && num(0.75, 3) == "0.750" && num(5, 0) == "5" && num(5, 2) == "5.00", "default: 7.25, 1000.5, 0.750, 5, 5.00");
  s.SetText("DIMDSEP", ",");
  d8test::Check(num(7.25, 2) == "7,25" && num(1000.5, 1) == "1000,5" && num(0.75, 3) == "0,750" && num(5, 0) == "5" && num(5, 2) == "5,00", "comma: 7,25, 1000,5, 0,750, 5, 5,00");
  d8test::Check(PrimaryMeasurementText(s, 4, 2.5, 1) == "10,0", "length factor 2.5: 4 x 2.5 = 10 with 1 place is 10,0");
  s.SetText("DIMDSEP", "x");
  d8test::Check(num(7.25, 2) == "7x25" && num(-7.25, 2) == "-7x25", "any other character stands in the same place: 7x25, -7x25");
  d8test::Check(s.SetText("DIMDSEP", "ab") == sv::Res::OutOfRange && num(7.25, 2) == "7x25", "two characters are refused and the setting stays");
  // The separator is not part of the digits: it appears once and the digits on both sides are those of the rounded value.
  s.SetText("DIMDSEP", ",");
  const std::string t = num(98765.4321, 3);
  d8test::Check(t == "98765,432" && t.find('.') == std::string::npos && t.find(',') == t.rfind(','), "98765,432: one separator, no full stop left");
  // The places are 0 to 8: more are cut to 8, fewer than 0 are 0 (2.5 with 12 places is 2.50000000, 2.6 with -2 places is 3).
  d8test::Check(DimNumber(2.5, 12, ".", 0) == "2.50000000" && DimNumber(2.5, 8, ",", 0) == "2,50000000" && DimNumber(2.6, -2, ".", 0) == "3" && DimNumber(2.5, 9, ".", 0).size() == 10, "at most 8 places, at least 0");
}

// D8-AUTOCAD-CENSUS-0270: "Dino 8 provides the DIMADEC system variable, which holds or controls: decimal places for angular dimensions."
// DIMADEC is -1 at the start (angular dimensions then use the places of DIMDEC), or a whole number 0 to 8; -2, 9, 2.5 and text are refused with the value kept. By hand, 30.456 degrees:
// 0 places 30, 1 place 30.5 (the next digit 5, then 6, rounds up), 2 places 30.46, 3 places 30.456, 8 places 30.45600000; -1 with DIMDEC 1 gives 30.5 and with DIMDEC 4 gives 30.4560. The text ends in
// the degree sign. 0.04 degrees with 1 place is 0.0. The value is written into the drawing and read back. It does not change the length places: PrimaryMeasurementText ignores it.
D8_EXTRA_TEST(Sq16DimAdecAngularPlaces) {
  sv::Store s(false);
  d8test::Check(s.Num("DIMADEC") == -1, "DIMADEC is -1 at the start");
  d8test::Check(AngularMeasurementText(s, 30.456, 1) == "30.5" + kDeg && AngularMeasurementText(s, 30.456, 4) == "30.4560" + kDeg, "-1 follows the places of DIMDEC: 1 gives 30.5, 4 gives 30.4560");
  const int places[] = {0, 1, 2, 3, 8};
  const char* want[] = {"30", "30.5", "30.46", "30.456", "30.45600000"};
  for (int i = 0; i < 5; ++i) {
    d8test::Check(s.SetNumber("DIMADEC", places[i]) == sv::Res::Ok && s.Num("DIMADEC") == places[i], (std::string("DIMADEC ") + std::to_string(places[i]) + " is accepted").c_str());
    d8test::Check(AngularMeasurementText(s, 30.456, 4) == std::string(want[i]) + kDeg, (std::string("DIMADEC ") + std::to_string(places[i]) + " gives " + want[i] + " whatever DIMDEC is").c_str());
  }
  s.SetNumber("DIMADEC", 1);
  d8test::Check(AngularMeasurementText(s, 0.04, 4) == "0.0" + kDeg && AngularMeasurementText(s, 359.96, 4) == "360.0" + kDeg, "0.04 degrees is 0.0 and 359.96 is 360.0 with one place");
  d8test::Check(PrimaryMeasurementText(s, 30.456, 1, 3) == "30.456", "the places of lengths are not changed by DIMADEC");
  d8test::Check(s.SetNumber("DIMADEC", -2) == sv::Res::OutOfRange && s.SetNumber("DIMADEC", 9) == sv::Res::OutOfRange && s.SetText("DIMADEC", "2.5") == sv::Res::BadType && s.SetText("DIMADEC", "two") == sv::Res::BadType &&
                    s.Num("DIMADEC") == 1,
                "-2, 9, 2.5 and text are refused and the value stays");
  d8test::Check(s.SetNumber("DIMADEC", -1) == sv::Res::Ok && s.Num("DIMADEC") == -1 && s.SetNumber("DIMADEC", 8) == sv::Res::Ok, "-1 and 8 are the ends of the range");
  s.SetNumber("DIMADEC", 2);
  const std::string saved = s.SaveDrawing();
  d8test::Check(saved.find("DIMADEC=2\n") != std::string::npos, "written into the drawing");
  sv::Store back(false);
  d8test::Check(back.LoadDrawing(saved) > 0 && back.Num("DIMADEC") == 2 && AngularMeasurementText(back, 30.456, 4) == "30.46" + kDeg, "read back and in force");
}

// D8-AUTOCAD-CENSUS-0326 (narrowed to decimal units): "Dino 8 provides the DIMZIN system variable, which holds or controls: zero suppression of primary units."
// For decimal units, bit 4 of DIMZIN leaves out the zero before the separator when the whole part is zero and bit 8 leaves out the zeros after the last non-zero place (and the separator
// when nothing is left); 12 does both; 0 neither; the bits 1 to 3 belong to feet and inches and change nothing here. By hand, with 4 places: 0.5 is 0.5000, .5000 (4), 0.5 (8), .5 (12);
// 3.5 is 3.5000, 3.5000 (4), 3.5 (8), 3.5 (12); with 3 places 2 is 2.000, 2.000 (4), 2 (8), 2 (12); 100 with 2 places and 8 is 100 (the zeros of the whole part stay); 10.5 with 2 places and 8 is 10.5;
// -0.25 with 3 places is -0.250, -.250 (4), -0.25 (8), -.25 (12); 0 with 2 places is 0.00, .00 (4), 0 (8), 0 (12). The default is 0 for imperial and 8 for metric units. 0 to 15 are accepted;
// -1, 16, 2.5 are refused. Written into the drawing. The separator comes after the suppression: with a comma 0.5 and 12 is ,5 and 3.50 with 8 is 3,5.
D8_EXTRA_TEST(Sq16DimZinDecimalZeroSuppression) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("DIMZIN") == 0 && m.Num("DIMZIN") == 8, "DIMZIN is 0 imperial, 8 metric at the start");
  struct Row { double v; int dec; int zin; const char* want; };
  const Row rows[] = {
      {0.5, 4, 0, "0.5000"}, {0.5, 4, 4, ".5000"}, {0.5, 4, 8, "0.5"}, {0.5, 4, 12, ".5"},
      {3.5, 4, 0, "3.5000"}, {3.5, 4, 4, "3.5000"}, {3.5, 4, 8, "3.5"}, {3.5, 4, 12, "3.5"},
      {2, 3, 0, "2.000"}, {2, 3, 4, "2.000"}, {2, 3, 8, "2"}, {2, 3, 12, "2"},
      {100, 2, 8, "100"}, {10.5, 2, 8, "10.5"}, {100, 2, 0, "100.00"},
      {-0.25, 3, 0, "-0.250"}, {-0.25, 3, 4, "-.250"}, {-0.25, 3, 8, "-0.25"}, {-0.25, 3, 12, "-.25"},
      {0, 2, 0, "0.00"}, {0, 2, 4, ".00"}, {0, 2, 8, "0"}, {0, 2, 12, "0"},
      {0.5, 4, 1, "0.5000"}, {0.5, 4, 2, "0.5000"}, {0.5, 4, 3, "0.5000"}, {0.5, 4, 15, ".5"}, {0.5, 4, 5, ".5000"}, {0.5, 4, 9, "0.5"},
      {0.05, 2, 12, ".05"}, {0.004, 2, 12, "0"}, {0.004, 2, 4, ".00"}, {1.05, 2, 12, "1.05"}, {1.6, 0, 12, "2"}, {0.4, 0, 4, "0"},
  };
  for (const Row& r : rows) {
    s.SetNumber("DIMZIN", r.zin);
    d8test::Check(PrimaryMeasurementText(s, r.v, 1, r.dec) == r.want,
                  (std::string("DIMZIN ") + std::to_string(r.zin) + ": " + std::to_string(r.v) + " with " + std::to_string(r.dec) + " places is " + r.want).c_str());
  }
  s.SetNumber("DIMZIN", 12);
  s.SetText("DIMDSEP", ",");
  d8test::Check(PrimaryMeasurementText(s, 0.5, 1, 4) == ",5" && PrimaryMeasurementText(s, 3.5, 1, 2) == "3,5" && PrimaryMeasurementText(s, 3, 1, 2) == "3", "with a comma: 12 gives ,5 and 3,5, a whole number has none");
  d8test::Check(PrimaryMeasurementText(m, 12.5, 1, 3) == "12.5" && PrimaryMeasurementText(sv::Store(false), 12.5, 1, 3) == "12.500", "metric default 8: 12.5; imperial default 0: 12.500");
  d8test::Check(AlternateMeasurementText(s, 10, 2) == "254,00", "the alternate number is not suppressed by DIMZIN");
  for (int z : {0, 1, 7, 8, 15}) d8test::Check(s.SetNumber("DIMZIN", z) == sv::Res::Ok && s.Num("DIMZIN") == z, (std::string("DIMZIN ") + std::to_string(z) + " is accepted").c_str());
  s.SetNumber("DIMZIN", 4);
  d8test::Check(s.SetNumber("DIMZIN", -1) == sv::Res::OutOfRange && s.SetNumber("DIMZIN", 16) == sv::Res::OutOfRange && s.SetText("DIMZIN", "2.5") == sv::Res::BadType && s.Num("DIMZIN") == 4, "-1, 16 and 2.5 are refused");
  const std::string saved = s.SaveDrawing();
  sv::Store back(false);
  d8test::Check(saved.find("DIMZIN=4\n") != std::string::npos && back.LoadDrawing(saved) > 0 && back.Num("DIMZIN") == 4, "written into the drawing and read back");
}

// D8-AUTOCAD-CENSUS-0273: "Dino 8 provides the DIMALTF system variable, which holds or controls: multiplier for alternate units."
// The alternate number is the measured length times DIMALTF. The starting value is 25.4 (millimetres in an inch) imperial, and for metric drawings its inverse 1/25.4 to the four places the
// variable shows (0.03937). By hand: 10 x 25.4 = 254.00; 2.5 x 25.4 = 63.5 (63.50); with the factor 2: 10 x 2 = 20.00; with 0.5 and 3 places: 7 x 0.5 = 3.500; metric: 100 x 0.03937 = 3.937.
// A factor of zero or less is refused (the value stays); text is refused. It is written into the drawing and read back.
D8_EXTRA_TEST(Sq16DimAltfAlternateFactor) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("DIMALTF") == 25.4, "DIMALTF is 25.4 at the start");
  d8test::Check(std::fabs(m.Num("DIMALTF") - 1.0 / 25.4) < 1e-6, "metric start: 1/25.4 within 1e-6");
  d8test::Check(AlternateMeasurementText(s, 10, 2) == "254.00" && AlternateMeasurementText(s, 2.5, 2) == "63.50", "10 x 25.4 = 254.00, 2.5 x 25.4 = 63.50");
  d8test::Check(AlternateMeasurementText(m, 100, 3) == "3.937", "metric: 100 x 0.03937 = 3.937");
  d8test::Check(s.SetNumber("DIMALTF", 2) == sv::Res::Ok && AlternateMeasurementText(s, 10, 2) == "20.00", "factor 2: 10 gives 20.00");
  d8test::Check(s.SetNumber("DIMALTF", 0.5) == sv::Res::Ok && AlternateMeasurementText(s, 7, 3) == "3.500", "factor 0.5: 7 gives 3.500");
  d8test::Check(PrimaryMeasurementText(s, 7, 1, 3) == "7.000", "the primary number does not use the factor");
  d8test::Check(s.SetNumber("DIMALTF", 0) == sv::Res::OutOfRange && s.SetNumber("DIMALTF", -25.4) == sv::Res::OutOfRange && s.SetText("DIMALTF", "inch") == sv::Res::BadType && s.Num("DIMALTF") == 0.5,
                "zero, negative and text are refused and the value stays");
  d8test::Check(s.SetNumber("DIMALTF", 1e-3) == sv::Res::Ok && AlternateMeasurementText(s, 1000, 2) == "1.00", "a small positive factor is accepted: 1000 x 0.001 = 1.00");
  s.SetNumber("DIMALTF", 3.5);
  const std::string saved = s.SaveDrawing();
  sv::Store back(false);
  d8test::Check(saved.find("DIMALTF=3.5\n") != std::string::npos && back.LoadDrawing(saved) > 0 && back.Num("DIMALTF") == 3.5 && AlternateMeasurementText(back, 2, 1) == "7.0", "written into the drawing and read back: 2 x 3.5 = 7.0");
}

// D8-AUTOCAD-DIM-0021 (narrowed): dimension text is the style's prefix and suffix around the generated measurement; user text in which "<>" stands for that generated text (prefix and suffix included)
// and "[]" for the alternate units, shown in square brackets; user text without a marker replaces the generated text. By hand, with the measurement 10.00, alternate 254.00, prefix "R=", suffix " mm",
// alternate prefix "", alternate suffix " in": no user text gives "R=10.00 mm". "<> TYP" gives "R=10.00 mm TYP". "TYP" gives "TYP". "<><>" doubles it. "<> []" gives "R=10.00 mm [254.00 in]".
// "[]" alone gives "[254.00 in]". "A<>B" gives "AR=10.00 mmB". Characters that only look like markers stay: "<" ">" "< >" "[ ]" "><" "][" "<[]>" (gives "<[254.00 in]>"). With no prefix and suffix the text is
// the measurement. The numbers come from the measurement variables: with DIMDSEP "," the 10.00 is 10,00, and the alternate 254,00.
D8_EXTRA_TEST(Sq16DimTextPrefixSuffixAndUserText) {
  DimTextStyle st;
  st.prefix = "R=";
  st.suffix = " mm";
  st.alt_suffix = " in";
  const std::string p = "10.00", a = "254.00";
  d8test::Check(ComposeDimensionText("", p, a, st) == "R=10.00 mm", "no user text: prefix, measurement and suffix");
  d8test::Check(ComposeDimensionText("<> TYP", p, a, st) == "R=10.00 mm TYP", "\"<> TYP\": the generated text, then TYP");
  d8test::Check(ComposeDimensionText("TYP", p, a, st) == "TYP", "text without a marker replaces the generated text");
  d8test::Check(ComposeDimensionText("<><>", p, a, st) == "R=10.00 mmR=10.00 mm", "two markers give it twice");
  d8test::Check(ComposeDimensionText("<> []", p, a, st) == "R=10.00 mm [254.00 in]", "\"<> []\": primary and alternate units in square brackets");
  d8test::Check(ComposeDimensionText("[]", p, a, st) == "[254.00 in]", "\"[]\" alone is the alternate units in brackets");
  d8test::Check(ComposeDimensionText("A<>B", p, a, st) == "AR=10.00 mmB", "text on both sides of the marker");
  d8test::Check(ComposeDimensionText("<[]>", p, a, st) == "<[254.00 in]>", "an alternate marker inside single angle brackets");
  const char* lookalikes[] = {"<", ">", "< >", "[ ]", "><", "][", "<", "x<y", "[a]", "<a>"};
  for (const char* t : lookalikes) d8test::Check(ComposeDimensionText(t, p, a, st) == t, (std::string("\"") + t + "\" is not a marker and stays as typed").c_str());
  DimTextStyle plain;
  d8test::Check(ComposeDimensionText("", p, a, plain) == "10.00" && ComposeDimensionText("<>", p, a, plain) == "10.00" && ComposeDimensionText("<> []", p, a, plain) == "10.00 [254.00]",
                "no prefix and no suffix: the measurement alone");
  DimTextStyle alt = plain;
  alt.alt_prefix = "~";
  d8test::Check(ComposeDimensionText("[]", p, a, alt) == "[~254.00]" && ComposeDimensionText("<>", p, a, alt) == "10.00", "the alternate prefix goes inside the brackets and not on the primary");
  // From the variables: 10 mm measured, factor 25.4.
  sv::Store s(false);
  s.SetText("DIMDSEP", ",");
  d8test::Check(ComposeDimensionText("<> []", PrimaryMeasurementText(s, 10, 1, 2), AlternateMeasurementText(s, 10, 2), st) == "R=10,00 mm [254,00 in]", "with DIMDSEP a comma: R=10,00 mm [254,00 in]");
  d8test::Check(ComposeDimensionText("<> []", PrimaryMeasurementText(s, 10, 1, 2), AlternateMeasurementText(s, 10, 2), plain) == "10,00 [254,00]", "and without prefix and suffix: 10,00 [254,00]");
}

// D8-AUTOCAD-CENSUS-0296: "Dino 8 provides the DIMFXL system variable, which holds or controls: length of fixed extension lines."
// DIMFXL is the length of an extension line that is made fixed (DIMFXLON 1): measured from the dimension line back toward the origin, scaled by DIMSCALE. The start is 1 (a fixed length of
// one unit) and the value is 0 or more (-0.5 refused). The dimension line at (0,5), origin (0,0), DIMEXE 0.2: DIMFXL 0.75 starts at (0,4.25); 3 at (0,2); 7.5 (longer than the 5 to the origin) at (0,-2.5);
// 0 at (0,5) itself, and the end is always (0,5.2). With DIMSCALE 3 and DIMFXL 0.75: the start is 2.25 back, (0,2.75), and the end 0.6 past, (0,5.6). A slanted line, origin (1,1) to the
// foot (4,5) (unit direction (0.6,0.8)): DIMFXL 2.5 starts at (4,5) - 2.5 (0.6,0.8) = (2.5,3). Off (DIMFXLON 0): DIMFXL is not used, the start is DIMEXO from the origin.
D8_EXTRA_TEST(Sq16DimFxlFixedLength) {
  std::map<std::string, c2::DimStyle> styles;
  c2::DimStyle st;
  st.name = "STD";
  st.vars = DimDefaultsAll(false);
  styles["STD"] = st;
  auto& v = styles["STD"].vars;
  c2::Dimension d;
  d.style = "STD";
  d8test::Check(v["DIMFXL"] == 1 && DimDefaultsAll(true)["DIMFXL"] == 1 && v["DIMFXLON"] == 0, "DIMFXL is 1 at the start in a new style (and the fixed length is off)");
  d8test::Check(c2::SetDimVar(v, "DIMEXE", 0.2) && c2::SetDimVar(v, "DIMEXO", 0.1) && c2::SetDimVar(v, "DIMFXLON", 1), "DIMEXE 0.2, DIMEXO 0.1, fixed length on");
  d8test::Check(!c2::SetDimVar(v, "DIMFXL", -0.5) && v["DIMFXL"] == 1, "a negative length is refused and the value stays");
  P2 a, b;
  struct Row { double fxl; double sy; };
  const Row rows[] = {{1, 4}, {0.75, 4.25}, {3, 2}, {7.5, -2.5}, {0, 5}};
  for (const Row& r : rows) {
    d8test::Check(c2::SetDimVar(v, "DIMFXL", r.fxl) && v["DIMFXL"] == r.fxl, (std::string("DIMFXL ") + std::to_string(r.fxl) + " accepted").c_str());
    d8test::Check(c2::sq14::ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && Near(a.x, 0) && Near(a.y, r.sy) && Near(b.x, 0) && Near(b.y, 5.2),
                  (std::string("DIMFXL ") + std::to_string(r.fxl) + ": the line starts at y " + std::to_string(r.sy) + " and ends at 5.2").c_str());
  }
  c2::SetDimVar(v, "DIMFXL", 0.75);
  c2::SetDimVar(v, "DIMSCALE", 3);
  d8test::Check(c2::sq14::ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && Near(a.y, 2.75) && Near(b.y, 5.6), "DIMSCALE 3: starts 2.25 back at 2.75, ends 0.6 past at 5.6");
  c2::SetDimVar(v, "DIMSCALE", 1);
  c2::SetDimVar(v, "DIMFXL", 2.5);
  d8test::Check(c2::sq14::ExtensionLineEnds(styles, d, {1, 1}, {4, 5}, a, b) && Near(a.x, 2.5) && Near(a.y, 3) && Near(b.x, 4.12) && Near(b.y, 5.16), "slanted: starts at (2.5,3), ends at (4.12,5.16)");
  c2::SetDimVar(v, "DIMFXLON", 0);
  d8test::Check(c2::sq14::ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && Near(a.y, 0.1) && Near(b.y, 5.2), "fixed length off: from DIMEXO, DIMFXL not used");
  std::vector<c2::Dimension*> sel{&d};
  d8test::Check(c2::DimOverrideSet(sel, "DIMFXLON", 1) && c2::DimOverrideSet(sel, "DIMFXL", 4) && c2::sq14::ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && Near(a.y, 1) && Near(b.y, 5.2),
                "an override of DIMFXL on the dimension: 4 back from (0,5) is (0,1)");
  d8test::Check(!c2::DimOverrideSet(sel, "DIMFXL", -1) && c2::sq14::ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && Near(a.y, 1), "a negative override is refused");
}

}  // namespace
