// SQ20 r3 test repair for the dimension-style rows D8-AUTOCAD-DIM-0024 (primary and angular units) and D8-AUTOCAD-DIM-0025 (alternate units) of
// include/dino8/kernel/bim8_dimtext.h. Oracles are worked from the meaning of the dimension variables, not from the code.
//
// Angles in degrees-minutes-seconds (DIMAUNIT 1): the angle 10.2589 degrees is 10 degrees, 0.2589 x 60 = 15.534 minutes, 0.534 x 60 = 32.04 seconds, i.e. exactly
// 36932.04 seconds. The precision DIMADEC gives: 0 whole degrees (10.2589 -> 10), 1 and 2 minutes (615.534 minutes in all -> 616 -> 10 deg 16'), 3 and 4 whole seconds
// (36932 s -> 10 deg 15' 32"), 5 to 8 seconds with 1 to 4 decimals (32.0, 32.04, 32.040, 32.0400). A negative angle is the same text with a minus sign, and an angle
// below one degree is not negative: 0.4 degrees is "0.4" with the degree sign (decimal, one decimal), 24 minutes in DMS ("0 deg 24'"), and -0.4 the same with a sign.
//
// The ranges of the variables (as published for the dimension variables): DIMLUNIT 1 to 5, DIMDEC 0 to 8, DIMZIN 0 to 15, DIMFRAC 0 to 2, DIMAUNIT 0 to 3, DIMADEC 0 to 8,
// DIMALTU 1 to 5, DIMALTD 0 to 8, DIMALTZ 0 to 15, DIMRND and DIMALTRND zero or more (finite), DIMLFAC and DIMALTF finite, DIMLFAC not 0, DIMALTF above 0. Both ends of every
// range are accepted and the values just outside refused; a refused style leaves the old style as it was.
//
// Feet-and-inches text (DIMLUNIT 3 engineering, 4 architectural; the measurement is in inches). The two low bits of DIMZIN say which zero parts are written: 0 neither a zero feet
// part nor a zero inches part, 1 both, 2 the zero feet part only, 3 the zero inches part only; when nothing is left the text is "0". 24 in = 2 ft 0 in: parts 2' and 0 (engineering
// with one decimal 0.0, architectural with whole inches 0): modes 0 and 2 give 2', modes 1 and 3 give 2'-0.0" (2'-0" architectural). 6.5 in = 0 ft 6.5 in: modes 0 and 3 give
// 6.5", modes 1 and 2 give 0'-6.5" (architectural 6 in: 6" and 0'-6"). 0 in: mode 0 gives 0, mode 1 gives 0'-0.0", mode 2 gives 0', mode 3 gives 0.0" (architectural 0'-0", 0', 0").
// A minus sign stays in front: -24 in is -2' in mode 0, -6.5 in is -6.5" in mode 0.
// The fraction of architectural and fractional text is written as a stacked-fraction code by DIMFRAC: 30.5 in to the half inch is 2'-6 1/2": DIMFRAC 0 gives 2'-6 \S1/2;" and
// DIMFRAC 1 gives 2'-6 \S1#2;" (DIMFRAC 2 leaves 1/2); fractional text 2.75 to the sixteenth is 2 3/4: "2 \S3/4;" and "2 \S3#4;".
//
// Alternate text: the measurement times DIMALTF rounded to the nearest multiple of DIMALTRND. 1 x 25.4 = 25.4: to 0.25 it is 25.5 (101.6 quarters round to 102), to 1 it is 25,
// to 5 it is 25 (5.08 fives round to 5), none leaves 25.4. Leading-zero suppression (DIMALTZ bit 4) on a negative number keeps the sign: -0.02 x 25 = -0.5 -> "-.5",
// and trailing-zero suppression (bit 8) gives "-.5" for -0.50 too.
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_dimtext.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;
const std::string kDeg20 = "\xC2\xB0";
const double kInf20 = std::numeric_limits<double>::infinity(), kNaN20 = std::numeric_limits<double>::quiet_NaN();
}  // namespace

D8_EXTRA_TEST(Sq20R3AngularDmsHasEveryPrecisionAndNoSignBelowOneDegree) {
  DimTextStyle s;
  s.dimaunit = 1;
  const char* want[9] = {"10\xC2\xB0", "10\xC2\xB0" "16'", "10\xC2\xB0" "16'", "10\xC2\xB0" "15'32\"", "10\xC2\xB0" "15'32\"", "10\xC2\xB0" "15'32.0\"", "10\xC2\xB0" "15'32.04\"",
                         "10\xC2\xB0" "15'32.040\"", "10\xC2\xB0" "15'32.0400\""};
  for (int p = 0; p <= 8; ++p) {
    s.dimadec = p;
    const std::string got = AngularText(s, 10.2589);
    d8test::Check(got == want[p], ("angular DMS 10.2589 at precision " + std::to_string(p) + " is '" + want[p] + "' (got '" + got + "')").c_str());
  }
  s.dimadec = 1;
  d8test::Check(AngularText(s, -10.2589) == "-10\xC2\xB0" "16'", "angular DMS: -10.2589 at precision 1 is -10 deg 16'");
  d8test::Check(AngularText(s, 0.4) == "0\xC2\xB0" "24'" && AngularText(s, -0.4) == "-0\xC2\xB0" "24'", "angular DMS: 0.4 degrees is 0 deg 24' and -0.4 is -0 deg 24'");
  s.dimadec = 0;
  d8test::Check(AngularText(s, 0.4) == "0\xC2\xB0" && AngularText(s, 0.6) == "1\xC2\xB0", "angular DMS: whole degrees round 0.4 to 0 and 0.6 to 1, without a sign");
  DimTextStyle d;
  d.dimaunit = 0;
  d.dimadec = 1;
  d8test::Check(AngularText(d, 0.4) == "0.4" + kDeg20 && AngularText(d, -0.4) == "-0.4" + kDeg20 && AngularText(d, 0.9) == "0.9" + kDeg20, "angular decimal: 0.4 and 0.9 degrees carry no minus sign, -0.4 does");
  DimTextStyle g;
  g.dimaunit = 2;
  g.dimadec = 1;
  DimTextStyle r;
  r.dimaunit = 3;
  r.dimadec = 1;
  d8test::Check(AngularText(g, 0.9) == "1.0g" && AngularText(g, -0.9) == "-1.0g" && AngularText(r, 0.9) == "0.0r" && AngularText(r, -0.9) == "-0.0r",
                "angular gradians and radians: 0.9 degrees is 1.0 gradian (0.9 x 400/360) and 0.0157 radian, no sign for a positive angle");
}

D8_EXTRA_TEST(Sq20R3DimStyleRangesAcceptBothEndsAndRefuseTheValuesBeside) {
  struct Case {
    const char* what;
    std::function<void(DimTextStyle&)> set;
    bool valid;
  };
  const std::vector<Case> cases = {
      {"lunit 1", [](DimTextStyle& s) { s.dimlunit = 1; }, true},        {"lunit 5", [](DimTextStyle& s) { s.dimlunit = 5; }, true},
      {"lunit 0", [](DimTextStyle& s) { s.dimlunit = 0; }, false},       {"lunit 6", [](DimTextStyle& s) { s.dimlunit = 6; }, false},
      {"dec 0", [](DimTextStyle& s) { s.dimdec = 0; }, true},            {"dec 8", [](DimTextStyle& s) { s.dimdec = 8; }, true},
      {"dec -1", [](DimTextStyle& s) { s.dimdec = -1; }, false},         {"dec 9", [](DimTextStyle& s) { s.dimdec = 9; }, false},
      {"zin 0", [](DimTextStyle& s) { s.dimzin = 0; }, true},            {"zin 15", [](DimTextStyle& s) { s.dimzin = 15; }, true},
      {"zin -1", [](DimTextStyle& s) { s.dimzin = -1; }, false},         {"zin 16", [](DimTextStyle& s) { s.dimzin = 16; }, false},
      {"frac 0", [](DimTextStyle& s) { s.dimfrac = 0; }, true},          {"frac 2", [](DimTextStyle& s) { s.dimfrac = 2; }, true},
      {"frac -1", [](DimTextStyle& s) { s.dimfrac = -1; }, false},       {"frac 3", [](DimTextStyle& s) { s.dimfrac = 3; }, false},
      {"aunit 0", [](DimTextStyle& s) { s.dimaunit = 0; }, true},        {"aunit 3", [](DimTextStyle& s) { s.dimaunit = 3; }, true},
      {"aunit -1", [](DimTextStyle& s) { s.dimaunit = -1; }, false},     {"aunit 4", [](DimTextStyle& s) { s.dimaunit = 4; }, false},
      {"adec 0", [](DimTextStyle& s) { s.dimadec = 0; }, true},          {"adec 8", [](DimTextStyle& s) { s.dimadec = 8; }, true},
      {"adec -1", [](DimTextStyle& s) { s.dimadec = -1; }, false},       {"adec 9", [](DimTextStyle& s) { s.dimadec = 9; }, false},
      {"altu 1", [](DimTextStyle& s) { s.dimaltu = 1; }, true},          {"altu 5", [](DimTextStyle& s) { s.dimaltu = 5; }, true},
      {"altu 0", [](DimTextStyle& s) { s.dimaltu = 0; }, false},         {"altu 6", [](DimTextStyle& s) { s.dimaltu = 6; }, false},
      {"altd 0", [](DimTextStyle& s) { s.dimaltd = 0; }, true},          {"altd 8", [](DimTextStyle& s) { s.dimaltd = 8; }, true},
      {"altd -1", [](DimTextStyle& s) { s.dimaltd = -1; }, false},       {"altd 9", [](DimTextStyle& s) { s.dimaltd = 9; }, false},
      {"altz 0", [](DimTextStyle& s) { s.dimaltz = 0; }, true},          {"altz 15", [](DimTextStyle& s) { s.dimaltz = 15; }, true},
      {"altz -1", [](DimTextStyle& s) { s.dimaltz = -1; }, false},       {"altz 16", [](DimTextStyle& s) { s.dimaltz = 16; }, false},
      {"rnd 0", [](DimTextStyle& s) { s.dimrnd = 0.0; }, true},          {"rnd 0.25", [](DimTextStyle& s) { s.dimrnd = 0.25; }, true},
      {"rnd -0.25", [](DimTextStyle& s) { s.dimrnd = -0.25; }, false},   {"rnd inf", [](DimTextStyle& s) { s.dimrnd = kInf20; }, false},
      {"rnd nan", [](DimTextStyle& s) { s.dimrnd = kNaN20; }, false},       {"altrnd 0", [](DimTextStyle& s) { s.dimaltrnd = 0.0; }, true},
      {"altrnd 0.25", [](DimTextStyle& s) { s.dimaltrnd = 0.25; }, true}, {"altrnd -0.25", [](DimTextStyle& s) { s.dimaltrnd = -0.25; }, false},
      {"altrnd inf", [](DimTextStyle& s) { s.dimaltrnd = kInf20; }, false}, {"altrnd nan", [](DimTextStyle& s) { s.dimaltrnd = kNaN20; }, false},
      {"lfac 2.5", [](DimTextStyle& s) { s.dimlfac = 2.5; }, true},      {"lfac 0", [](DimTextStyle& s) { s.dimlfac = 0.0; }, false},       {"lfac inf", [](DimTextStyle& s) { s.dimlfac = kInf20; }, false},
      {"lfac nan", [](DimTextStyle& s) { s.dimlfac = kNaN20; }, false},     {"altf 1e-9", [](DimTextStyle& s) { s.dimaltf = 1e-9; }, true},
      {"altf 0", [](DimTextStyle& s) { s.dimaltf = 0.0; }, false},       {"altf -1", [](DimTextStyle& s) { s.dimaltf = -1.0; }, false},
      {"altf inf", [](DimTextStyle& s) { s.dimaltf = kInf20; }, false},     {"altf nan", [](DimTextStyle& s) { s.dimaltf = kNaN20; }, false}};
  for (const Case& c : cases) {
    DimTextStyle target;
    target.prefix = "keep";
    DimTextStyle proposed;
    proposed.prefix = "new";
    c.set(proposed);
    const bool accepted = SetDimStyle(target, proposed);
    d8test::Check(accepted == c.valid, (std::string("style with ") + c.what + (c.valid ? " is accepted" : " is refused")).c_str());
    d8test::Check(target.prefix == (c.valid ? "new" : "keep"), (std::string("style with ") + c.what + (c.valid ? " replaces the old style" : " leaves the old style as it was")).c_str());
  }
}

D8_EXTRA_TEST(Sq20R3AlternateTextRoundsToSmallMultiplesAndKeepsTheSignWhenSuppressing) {
  DimTextStyle s;
  s.dimalt = true;
  s.dimaltu = 2;
  s.dimaltd = 2;
  s.dimaltf = 25.4;
  s.dimaltrnd = 0.0;
  d8test::Check(AlternateText(s, 1.0) == "25.40", "alternate: 1 x 25.4 with no rounding is 25.40");
  s.dimaltrnd = 0.25;
  d8test::Check(AlternateText(s, 1.0) == "25.50", "alternate: 25.4 rounded to a multiple of 0.25 is 25.50");
  s.dimaltrnd = 1.0;
  d8test::Check(AlternateText(s, 1.0) == "25.00", "alternate: 25.4 rounded to a multiple of 1 is 25.00");
  s.dimaltrnd = 5.0;
  d8test::Check(AlternateText(s, 1.0) == "25.00", "alternate: 25.4 rounded to a multiple of 5 is 25.00");
  DimTextStyle z;
  z.dimalt = true;
  z.dimaltu = 2;
  z.dimaltd = 1;
  z.dimaltf = 25.0;
  z.dimaltz = 4;
  d8test::Check(AlternateText(z, -0.02) == "-.5" && AlternateText(z, 0.02) == ".5" && AlternateText(z, 0.06) == "1.5", "alternate: leading-zero suppression keeps the sign: -0.5 is -.5, 0.5 is .5, 1.5 stays");
  z.dimaltz = 12;
  d8test::Check(AlternateText(z, -0.02) == "-.5" && AlternateText(z, 0.04) == "1" && AlternateText(z, 0.02) == ".5", "alternate: both suppressions: -0.5 is -.5, 1.0 is 1, 0.5 is .5");
  z.dimaltz = 0;
  d8test::Check(AlternateText(z, -0.02) == "-0.5", "alternate: with no suppression -0.5 stays -0.5");
  // A negative value that rounds to zero is written without the minus sign: -0.0001 x 25 = -0.0025, with 2 decimals "0.00" (not "-0.00"); +0.0025 reads "0.00" too; -1 x 25 = -25 keeps its sign.
  z.dimaltd = 2;
  d8test::Check(AlternateText(z, -0.0001) == "0.00" && AlternateText(z, 0.0001) == "0.00" && AlternateText(z, -1.0) == "-25.00", "alternate: -0.0025 reads 0.00 (no minus sign for zero), 0.0025 reads 0.00, -25 keeps its sign");
}

D8_EXTRA_TEST(Sq20R3FeetAndInchesZeroSuppressionAndStackedFractions) {
  struct Case {
    int unit, dec;
    double value;
    const char* want[4];  // for DIMZIN 0, 1, 2, 3
  };
  const Case cases[] = {
      {3, 1, 24.0, {"2'", "2'-0.0\"", "2'", "2'-0.0\""}},   {3, 1, 6.5, {"6.5\"", "0'-6.5\"", "0'-6.5\"", "6.5\""}},   {3, 1, 0.0, {"0", "0'-0.0\"", "0'", "0.0\""}},
      {3, 1, -24.0, {"-2'", "-2'-0.0\"", "-2'", "-2'-0.0\""}}, {3, 1, -6.5, {"-6.5\"", "-0'-6.5\"", "-0'-6.5\"", "-6.5\""}},
      {4, 0, 24.0, {"2'", "2'-0\"", "2'", "2'-0\""}},       {4, 0, 6.0, {"6\"", "0'-6\"", "0'-6\"", "6\""}},       {4, 0, 0.0, {"0", "0'-0\"", "0'", "0\""}},
  };
  for (const Case& c : cases)
    for (int z = 0; z < 4; ++z) {
      DimTextStyle s;
      s.dimlunit = c.unit;
      s.dimdec = c.dec;
      s.dimzin = z;
      const std::string got = LinearText(s, c.value);
      d8test::Check(got == c.want[z], ("feet and inches: unit " + std::to_string(c.unit) + " value " + std::to_string(c.value) + " DIMZIN " + std::to_string(z) + " is '" + c.want[z] + "' (got '" + got + "')").c_str());
    }
  DimTextStyle hi;
  hi.dimlunit = 3;
  hi.dimdec = 1;
  hi.dimzin = 4 + 1;  // higher bits do not change the feet-and-inches choice
  d8test::Check(LinearText(hi, 6.5) == "0'-6.5\"", "feet and inches: DIMZIN 5 reads like 1 for engineering text");
  struct Frac {
    int unit, dec, frac;
    double value;
    const char* want;
  };
  const Frac fracs[] = {{4, 1, 0, 30.5, "2'-6 \\S1/2;\""}, {4, 1, 1, 30.5, "2'-6 \\S1#2;\""}, {4, 1, 2, 30.5, "2'-6 1/2\""}, {5, 4, 0, 2.75, "2 \\S3/4;"}, {5, 4, 1, 2.75, "2 \\S3#4;"}, {5, 4, 2, 2.75, "2 3/4"}};
  for (const Frac& f : fracs) {
    DimTextStyle s;
    s.dimlunit = f.unit;
    s.dimdec = f.dec;
    s.dimfrac = f.frac;
    const std::string got = LinearText(s, f.value);
    d8test::Check(got == f.want, ("stacked fraction: unit " + std::to_string(f.unit) + " DIMFRAC " + std::to_string(f.frac) + " of " + std::to_string(f.value) + " is '" + f.want + "' (got '" + got + "')").c_str());
  }
}
