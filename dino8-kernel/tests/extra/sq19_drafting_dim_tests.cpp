// SQ19 drafting: dimension text. DIMZIN for feet and inches, DIMTDEC, DIMCLRT, DIMTMOVE and the position of moved dimension text
// (include/dino8/kernel/cad2d_sq19_dim.h, cad2d_sysvars.h). Every expected value is worked out on paper in the comment above its test (arithmetic of rounding,
// 12 inches to the foot, plane geometry of a dimension line); none is read back from the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_text.h"
#include "dino8/kernel/cad2d_sq19_dim.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
namespace sq16 = dino8::kernel::cad2d::sq16;
using namespace dino8::kernel::cad2d::sq19;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool NearP(P2 p, double x, double y) { return Near(p.x, x) && Near(p.y, y); }

// D8-AUTOCAD-SPLIT-8701: "The zero suppression bits 1 to 3 of DIMZIN for feet-and-inches (engineering and architectural) units: zero feet and zero inches shown or left out."
// The low two bits of DIMZIN (the value 0 to 3) decide: 0 leaves out zero feet and precisely zero inches, 1 shows both, 2 shows zero feet and leaves out zero inches, 3 shows zero inches and
// leaves out zero feet. Lengths in inches, architectural with 4 places (sixteenths) unless said. By hand:
//   36 in = 3 ft 0 in:  0 "3'",    1 "3'-0\"",   2 "3'",      3 "3'-0\""   (feet are not zero, so mode 3 cannot leave them out, but it shows the zero inches)
//    5 in = 0 ft 5 in:  0 "5\"",   1 "0'-5\"",   2 "0'-5\"",  3 "5\""
//    0 in:              0 "0",     1 "0'-0\"",   2 "0'",      3 "0\""
//   41 in = 3 ft 5 in:  every mode "3'-5\""
//   12 in = 1 ft 0 in:  0 "1'",    1 "1'-0\"",   2 "1'",      3 "1'-0\""
// A fraction is not "precisely zero": 36.5 in with 1 place (halves) is 3 ft 0 1/2 in, "3'-0 1/2\"" in every mode; 41.5 is "3'-5 1/2\""; 0.5 in is "0 1/2\"" in mode 0 and "0'-0 1/2\"" in mode 1;
// 6.25 in with 4 places is 6 4/16 = "6 1/4\"" (reduced). Rounding to the place can carry: 11.99 in with 2 places (quarters) is 47.96 quarters, 48, so 12 in, "1'" and in mode 1 "1'-0\"".
// Negative: -41 in is "-3'-5\"", -36 in mode 0 is "-3'"; -0.0001 in rounds to zero and has no sign: "0". Fractions are reduced (41.375 in is 3'-5 3/8\", 5.1875 in is 5 3/16\"); engineering decimals keep the zeros in front of a small fraction (5.05 in with 2 places is 5.05\"). Places 0: 41.4 in is "3'-5\""; places are cut to 0 to 8 (1/256 in is "0 1/256\"" with 9 or 12 places).
// Engineering, decimal inches: 41.5 in with 2 places is "3'-5.50\""; 36 in is "3'" (0) and "3'-0.00\"" (1); 5.123 in is "5.12\"" (0) and "0'-5.12\"" (1); 11.999 in rounds to 1200 hundredths, 12.00 in, "1'" and
// "1'-0.00\"" in mode 1; 0.004 in is zero: "0" and "0'-0.00\"" in mode 1. With DIMDSEP "," 41.5 in is "3'-5,50\"". Through the dimension: 3 units times the length factor 12 is 36 in, and the
// bits 4 and 8 (which belong to decimal units) do not change feet and inches: DIMZIN 8 acts as 0, 9 as 1, 15 as 3; decimal units are not changed by the low bits (0.5 with 4 places is "0.5000" for DIMZIN 3).
D8_EXTRA_TEST(Sq19DimzinFeetInchZeroSuppression) {
  struct Row { double inches; int places; const char* want[4]; };
  const Row arch[] = {
      {36, 4, {"3'", "3'-0\"", "3'", "3'-0\""}},
      {5, 4, {"5\"", "0'-5\"", "0'-5\"", "5\""}},
      {0, 4, {"0", "0'-0\"", "0'", "0\""}},
      {41, 4, {"3'-5\"", "3'-5\"", "3'-5\"", "3'-5\""}},
      {12, 4, {"1'", "1'-0\"", "1'", "1'-0\""}},
      {36.5, 1, {"3'-0 1/2\"", "3'-0 1/2\"", "3'-0 1/2\"", "3'-0 1/2\""}},
      {41.5, 1, {"3'-5 1/2\"", "3'-5 1/2\"", "3'-5 1/2\"", "3'-5 1/2\""}},
      {0.5, 1, {"0 1/2\"", "0'-0 1/2\"", "0'-0 1/2\"", "0 1/2\""}},
      {6.25, 4, {"6 1/4\"", "0'-6 1/4\"", "0'-6 1/4\"", "6 1/4\""}},
      {11.99, 2, {"1'", "1'-0\"", "1'", "1'-0\""}},
      {-41, 4, {"-3'-5\"", "-3'-5\"", "-3'-5\"", "-3'-5\""}},
      {-36, 4, {"-3'", "-3'-0\"", "-3'", "-3'-0\""}},
      {-0.0001, 2, {"0", "0'-0\"", "0'", "0\""}},
      {41.4, 0, {"3'-5\"", "3'-5\"", "3'-5\"", "3'-5\""}},
  };
  for (const Row& r : arch)
    for (int z = 0; z < 4; ++z)
      d8test::Check(FeetInchText(r.inches, 4, r.places, z) == r.want[z], (std::string("architectural ") + std::to_string(r.inches) + " in, DIMZIN " + std::to_string(z) + " is " + r.want[z]).c_str());
  const Row eng[] = {
      {41.5, 2, {"3'-5.50\"", "3'-5.50\"", "3'-5.50\"", "3'-5.50\""}},
      {36, 2, {"3'", "3'-0.00\"", "3'", "3'-0.00\""}},
      {5.123, 2, {"5.12\"", "0'-5.12\"", "0'-5.12\"", "5.12\""}},
      {11.999, 2, {"1'", "1'-0.00\"", "1'", "1'-0.00\""}},
      {0.004, 2, {"0", "0'-0.00\"", "0'", "0.00\""}},
  };
  for (const Row& r : eng)
    for (int z = 0; z < 4; ++z) {
      const std::string want = r.want[z];
      d8test::Check(FeetInchText(r.inches, 3, r.places, z) == want, (std::string("engineering ") + std::to_string(r.inches) + " in, DIMZIN " + std::to_string(z) + " is " + want).c_str());
    }
  d8test::Check(FeetInchText(41.5, 3, 2, 0, ",") == "3'-5,50\"", "engineering with DIMDSEP comma: 3'-5,50\"");
  d8test::Check(FeetInchText(41.4, 3, 0, 0) == "3'-5\"", "engineering with no places: 3'-5\"");
  // Fractions that need reducing: 41.375 in is 662 sixteenths, 3 ft 5 in and 6/16 = 3/8; 5.1875 in is 83 sixteenths, 5 in and 3/16 (3 and 16 have no common factor); with 3 places (eighths) 41.375 is 331 eighths, 3/8.
  d8test::Check(FeetInchText(41.375, 4, 4, 0) == "3'-5 3/8\"" && FeetInchText(5.1875, 4, 4, 0) == "5 3/16\"" && FeetInchText(41.375, 4, 3, 0) == "3'-5 3/8\"" && FeetInchText(5.3125, 4, 4, 0) == "5 5/16\"",
                "architectural fractions are reduced: 3/8, 3/16, 5/16");
  // Engineering decimals: the places are all shown, with the zeros in front of a small fraction kept: 5.05 with 2 places, 41.001 with 3, 41.5 with 1.
  d8test::Check(FeetInchText(5.05, 3, 2, 0) == "5.05\"" && FeetInchText(41.001, 3, 3, 0) == "3'-5.001\"" && FeetInchText(41.5, 3, 1, 0) == "3'-5.5\"" && FeetInchText(41.05, 3, 2, 0) == "3'-5.05\"", "engineering decimals keep their zeros: 5.05, 3'-5.001, 3'-5.5");
  // The places are cut to 0 to 8: 1/256 in with 9 or 12 places is 8 places (denominator 256); -3 places is 0; engineering 41.123456789 in with 12 places is 8 decimals: 5.12345679.
  d8test::Check(FeetInchText(0.00390625, 4, 9, 0) == "0 1/256\"" && FeetInchText(0.00390625, 4, 12, 0) == "0 1/256\"" && FeetInchText(41.4, 4, -3, 0) == "3'-5\"", "architectural places cut to 0 to 8");
  d8test::Check(FeetInchText(41.123456789, 3, 12, 0) == "3'-5.12345679\"" && FeetInchText(41.4, 3, -2, 0) == "3'-5\"", "engineering places cut to 0 to 8");
  // Through a drawing's variables.
  sv::Store s(false);
  d8test::Check(DimLengthText(s, 3, 12, 4, 4) == "3'", "3 units times 12 is 36 in: 3' with DIMZIN 0");
  s.SetNumber("DIMZIN", 1);
  d8test::Check(DimLengthText(s, 3, 12, 4, 4) == "3'-0\"" && DimLengthText(s, 36, 1, 3, 2) == "3'-0.00\"", "DIMZIN 1 shows the zero inches, architectural and engineering");
  s.SetNumber("DIMZIN", 3);
  d8test::Check(DimLengthText(s, 5, 1, 4, 4) == "5\"" && DimLengthText(s, 36, 1, 4, 4) == "3'-0\"", "DIMZIN 3: zero feet left out, zero inches shown");
  d8test::Check(DimLengthText(s, 0.5, 1, 2, 4) == "0.5000", "decimal units are not changed by the low bits of DIMZIN");
  struct ZRow { int zin; const char* five; const char* thirty_six; };
  const ZRow zrows[] = {{8, "5\"", "3'"}, {9, "0'-5\"", "3'-0\""}, {10, "0'-5\"", "3'"}, {11, "5\"", "3'-0\""}, {12, "5\"", "3'"}, {15, "5\"", "3'-0\""}};
  for (const ZRow& z : zrows) {
    s.SetNumber("DIMZIN", z.zin);
    d8test::Check(DimLengthText(s, 5, 1, 4, 4) == z.five && DimLengthText(s, 36, 1, 4, 4) == z.thirty_six, (std::string("DIMZIN ") + std::to_string(z.zin) + " acts on feet and inches by its low two bits").c_str());
  }
  s.SetNumber("DIMZIN", 0);
  s.SetText("DIMDSEP", ",");
  d8test::Check(DimLengthText(s, 41.5, 1, 3, 2) == "3'-5,50\"", "the separator of the drawing is used");
}

// D8-AUTOCAD-CENSUS-0314: "Dino 8 provides the DIMTDEC system variable, which holds or controls: decimals of tolerance values."
// DIMTDEC is a whole number 0 to 8, 4 in an imperial and 2 in a metric drawing at the start; 9, -1 and 2.5 are refused. The tolerance text of a dimension shows its upper and lower values with
// that many places. By hand, upper DIMTP 0.0126 and lower DIMTM 0.0074 (different): 4 places "+0.0126" over "-0.0074"; 3 places "+0.013" and "-0.007"; 2 places "+0.01" and "-0.01".
// Equal values are one symmetrical tolerance: 0.0126 with 3 places "±0.013". 2.6 and 1.4: 0 places "+3" and "-1", 8 places "+2.60000000" and "-1.40000000". A negative DIMTM is a plus: DIMTP 0.02, DIMTM -0.01
// with 4 places "+0.0200" and "+0.0100"; a negative DIMTP keeps its minus: -0.01 and 0.02 give "-0.0100" and "-0.0200"; a lower value of zero has no sign: 0.02 and 0 give "+0.0200" and "0.0000".
// The stacked multiline code is \S<upper>^<lower>; and reads back as one stacked pair with the upper as numerator and the lower as denominator and no bar; the symmetrical text is the sign and the value.
// With DIMDSEP "," the separator is a comma: "+0,0200". The value is written into the drawing and read back.
D8_EXTRA_TEST(Sq19DimtdecToleranceDecimals) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("DIMTDEC") == 4 && m.Num("DIMTDEC") == 2, "DIMTDEC is 4 imperial and 2 metric at the start");
  ToleranceText t = DimToleranceText(s, 0.0126, 0.0074);
  d8test::Check(!t.symmetric && t.upper == "+0.0126" && t.lower == "-0.0074", "4 places: +0.0126 over -0.0074");
  d8test::Check(DimToleranceText(m, 0.0126, 0.0074).upper == "+0.01" && DimToleranceText(m, 0.0126, 0.0074).lower == "-0.01", "the metric start gives 2 places");
  struct Row { int places; const char* up; const char* lo; };
  const Row rows[] = {{4, "+0.0126", "-0.0074"}, {3, "+0.013", "-0.007"}, {2, "+0.01", "-0.01"}};
  for (const Row& r : rows) {
    d8test::Check(s.SetNumber("DIMTDEC", r.places) == sv::Res::Ok, (std::string("DIMTDEC ") + std::to_string(r.places) + " accepted").c_str());
    t = DimToleranceText(s, 0.0126, 0.0074);
    d8test::Check(t.upper == r.up && t.lower == r.lo, (std::string("DIMTDEC ") + std::to_string(r.places) + ": " + r.up + " over " + r.lo).c_str());
  }
  s.SetNumber("DIMTDEC", 3);
  t = DimToleranceText(s, 0.0126, 0.0126);
  d8test::Check(t.symmetric && t.mtext == "\xC2\xB1" "0.013", "equal values: one symmetrical tolerance, 3 places");
  s.SetNumber("DIMTDEC", 0);
  t = DimToleranceText(s, 2.6, 1.4);
  d8test::Check(t.upper == "+3" && t.lower == "-1", "0 places: +3 and -1");
  s.SetNumber("DIMTDEC", 8);
  t = DimToleranceText(s, 2.6, 1.4);
  d8test::Check(t.upper == "+2.60000000" && t.lower == "-1.40000000", "8 places: +2.60000000 and -1.40000000");
  s.SetNumber("DIMTDEC", 4);
  d8test::Check(DimToleranceText(s, 0.02, -0.01).upper == "+0.0200" && DimToleranceText(s, 0.02, -0.01).lower == "+0.0100", "a negative DIMTM is a plus");
  d8test::Check(DimToleranceText(s, -0.01, 0.02).upper == "-0.0100" && DimToleranceText(s, -0.01, 0.02).lower == "-0.0200", "a negative DIMTP keeps its minus");
  d8test::Check(DimToleranceText(s, 0.02, 0).upper == "+0.0200" && DimToleranceText(s, 0.02, 0).lower == "0.0000", "a lower value of zero has no sign");
  t = DimToleranceText(s, 0.02, 0.01);
  d8test::Check(t.mtext == "\\S+0.0200^-0.0100;", "stacked code: \\S+0.0200^-0.0100;");
  std::vector<c2::sq11::MRun> runs;
  d8test::Check(c2::sq11::ParseMText(t.mtext, runs) && runs.size() == 1 && runs[0].stack && runs[0].stack_kind == '^' && runs[0].numerator == "+0.0200" && runs[0].denominator == "-0.0100",
                "the multiline parser reads one stack with the upper over the lower and no bar");
  d8test::Check(DimToleranceText(s, 0.0126, 0.0126).mtext == "\xC2\xB1" "0.0126", "symmetrical text at 4 places: ±0.0126");
  s.SetText("DIMDSEP", ",");
  d8test::Check(DimToleranceText(s, 0.02, 0.01).upper == "+0,0200" && DimToleranceText(s, 0.02, 0.01).lower == "-0,0100", "the separator of the drawing: +0,0200 and -0,0100");
  d8test::Check(s.SetNumber("DIMTDEC", 9) == sv::Res::OutOfRange && s.SetNumber("DIMTDEC", -1) == sv::Res::OutOfRange && s.SetText("DIMTDEC", "2.5") == sv::Res::BadType && s.Num("DIMTDEC") == 4,
                "9, -1 and 2.5 are refused and the value stays");
  d8test::Check(s.SetNumber("DIMTDEC", 0) == sv::Res::Ok && s.SetNumber("DIMTDEC", 8) == sv::Res::Ok, "0 and 8 are the ends of the range");
  s.SetNumber("DIMTDEC", 5);
  const std::string saved = s.SaveDrawing();
  sv::Store back(false);
  d8test::Check(saved.find("DIMTDEC=5\n") != std::string::npos && back.LoadDrawing(saved) > 0 && back.Num("DIMTDEC") == 5, "written into the drawing and read back");
}

// D8-AUTOCAD-CENSUS-0291: "Dino 8 provides the DIMCLRT system variable, which holds or controls: colour of dimension text."
// DIMCLRT is a whole number 0 to 256, 0 at the start; 257, -1 and 3.5 are refused. 0 takes the colour of the block (or object) that holds the dimension, 256 the colour of its layer and 1 to 255 are the
// colour index itself. By hand with the block colour 5 and the layer colour 7: 0 gives 5, 256 gives 7, 1 gives 1, 3 gives 3, 255 gives 255, 7 gives 7 (a layer colour that is only the same number), 5 gives 5.
// The value is written into the drawing and read back and then still decides the colour.
D8_EXTRA_TEST(Sq19DimclrtTextColour) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("DIMCLRT") == 0 && m.Num("DIMCLRT") == 0, "DIMCLRT is 0 at the start, imperial and metric");
  d8test::Check(DimTextColorIndex(s, 5, 7) == 5, "0: the colour of the block, 5");
  const int vals[] = {256, 1, 3, 255, 7, 5};
  const int want[] = {7, 1, 3, 255, 7, 5};
  for (int i = 0; i < 6; ++i) {
    d8test::Check(s.SetNumber("DIMCLRT", vals[i]) == sv::Res::Ok && s.Num("DIMCLRT") == vals[i], (std::string("DIMCLRT ") + std::to_string(vals[i]) + " accepted").c_str());
    d8test::Check(DimTextColorIndex(s, 5, 7) == want[i], (std::string("DIMCLRT ") + std::to_string(vals[i]) + " gives colour " + std::to_string(want[i])).c_str());
    d8test::Check(DimTextColorIndex(s, 9, 11) == (vals[i] == 256 ? 11 : vals[i]), (std::string("DIMCLRT ") + std::to_string(vals[i]) + " with other block and layer colours (9, 11)").c_str());
  }
  s.SetNumber("DIMCLRT", 0);
  d8test::Check(DimTextColorIndex(s, 9, 11) == 9, "0 with the block colour 9 gives 9");
  d8test::Check(s.SetNumber("DIMCLRT", 257) == sv::Res::OutOfRange && s.SetNumber("DIMCLRT", -1) == sv::Res::OutOfRange && s.SetText("DIMCLRT", "3.5") == sv::Res::BadType && s.Num("DIMCLRT") == 0,
                "257, -1 and 3.5 are refused and the value stays");
  s.SetNumber("DIMCLRT", 170);
  const std::string saved = s.SaveDrawing();
  sv::Store back(false);
  d8test::Check(saved.find("DIMCLRT=170\n") != std::string::npos && back.LoadDrawing(saved) > 0 && DimTextColorIndex(back, 5, 7) == 170, "written into the drawing, read back and in force");
}

// D8-AUTOCAD-CENSUS-0317: "Dino 8 provides the DIMTMOVE system variable, which holds or controls: how dimension text moves from default position."
// DIMTMOVE is 0, 1 or 2 (0 at the start); 3, -1 and 0.5 are refused. A linear dimension from (0,0) to (10,0) with its dimension line at offset 2 (the line y = 2 from x 0 to 10, to the left of the direction)
// has its text at the middle, (5,2). Moving the text to (7,5): mode 0 takes the dimension line along, to y = 5 (offset 5), text at (7,5), no leader; mode 1 leaves the line at y = 2, text at (7,5), and a
// leader from the nearest point of the line, (7,2), to (7,5); mode 2 text at (7,5), line at y = 2, no leader. To (12,5) beyond the end in mode 1: the nearest point of the segment is its end (10,2), leader
// (10,2) to (12,5). To (7,2), on the line, in mode 1: no leader (the text did not leave the line); to (7,-1) in mode 0 the offset is -1. Any other mode is refused. A dimension of no length is refused.
// A short dimension (0,0)-(0.5,0) with offset 2 starts its text at (0.25,2); text 1e-7 above the line in mode 1 is off it and gets a leader from (7,2) to (7,2.0000001).
D8_EXTRA_TEST(Sq19DimtmoveMovedTextBehaviour) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("DIMTMOVE") == 0 && m.Num("DIMTMOVE") == 0, "DIMTMOVE is 0 at the start");
  const LinearDimGeom g{{0, 0}, {10, 0}, 2};
  DimTextPlacement r;
  d8test::Check(NearP(DefaultDimTextPoint(g), 5, 2), "the text starts at the middle of the dimension line, (5,2)");
  d8test::Check(NearP(DefaultDimTextPoint(LinearDimGeom{{0, 0}, {0.5, 0}, 2}), 0.25, 2), "a short dimension (length 0.5, offset 2): the text starts at (0.25,2)");
  r = MoveDimensionText(g, 1, {7, 2 + 1e-7});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, 7, 2) && NearP(r.leader_to, 7, 2 + 1e-7), "mode 1, text 1e-7 off the line: still off it, so there is a leader");
  r = MoveDimensionText(g, 0, {7, 5});
  d8test::Check(r.ok && NearP(r.text, 7, 5) && Near(r.offset, 5) && !r.leader, "mode 0: text (7,5), the line goes to offset 5, no leader");
  r = MoveDimensionText(g, 1, {7, 5});
  d8test::Check(r.ok && NearP(r.text, 7, 5) && Near(r.offset, 2) && r.leader && NearP(r.leader_from, 7, 2) && NearP(r.leader_to, 7, 5), "mode 1: line stays at 2, leader (7,2) to (7,5)");
  r = MoveDimensionText(g, 2, {7, 5});
  d8test::Check(r.ok && NearP(r.text, 7, 5) && Near(r.offset, 2) && !r.leader, "mode 2: text (7,5), line stays at 2, no leader");
  r = MoveDimensionText(g, 1, {12, 5});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, 10, 2) && NearP(r.leader_to, 12, 5), "mode 1 beyond the end: the leader starts at the end of the line, (10,2)");
  r = MoveDimensionText(g, 1, {-3, 6});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, 0, 2) && NearP(r.leader_to, -3, 6), "mode 1 before the start: the leader starts at (0,2)");
  r = MoveDimensionText(g, 1, {7, 2});
  d8test::Check(r.ok && NearP(r.text, 7, 2) && !r.leader, "mode 1, text moved along the line: no leader");
  r = MoveDimensionText(g, 0, {7, -1});
  d8test::Check(r.ok && Near(r.offset, -1) && NearP(r.text, 7, -1), "mode 0 to the other side of the measured line: offset -1");
  // A dimension away from the origin and not along an axis: from (1,2) to (4,6), length 5, direction (0.6,0.8), left normal (-0.8,0.6), offset 2: the dimension line runs from (-0.6,3.2) to (2.4,7.2) and
  // the text starts at (2.5,4) + 2 (-0.8,0.6) = (0.9,5.2). To (0,8): mode 0 offset (-1,6).(-0.8,0.6) = 4.4; mode 1 parameter 4.2 along the line, the nearest point (-0.6,3.2) + 4.2 (0.6,0.8) = (1.92,6.56).
  // To (-3,2): parameter -2.4, so the start (-0.6,3.2). To (5,9): parameter 8.0, so the end (2.4,7.2).
  const LinearDimGeom sl{{1, 2}, {4, 6}, 2};
  d8test::Check(NearP(DefaultDimTextPoint(sl), 0.9, 5.2), "slanted away from the origin: the text starts at (0.9,5.2)");
  r = MoveDimensionText(sl, 0, {0, 8});
  d8test::Check(r.ok && Near(r.offset, 4.4) && NearP(r.text, 0, 8) && !r.leader, "mode 0 to (0,8): offset 4.4");
  r = MoveDimensionText(sl, 1, {0, 8});
  d8test::Check(r.ok && Near(r.offset, 2) && r.leader && NearP(r.leader_from, 1.92, 6.56) && NearP(r.leader_to, 0, 8), "mode 1 to (0,8): the leader starts at (1.92,6.56)");
  r = MoveDimensionText(sl, 1, {-3, 2});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, -0.6, 3.2) && NearP(r.leader_to, -3, 2), "mode 1 to (-3,2): the leader starts at the start (-0.6,3.2)");
  r = MoveDimensionText(sl, 1, {5, 9});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, 2.4, 7.2) && NearP(r.leader_to, 5, 9), "mode 1 to (5,9): the leader starts at the end (2.4,7.2)");
  r = MoveDimensionText(sl, 2, {5, 9});
  d8test::Check(r.ok && !r.leader && Near(r.offset, 2) && NearP(r.text, 5, 9), "mode 2 to (5,9): no leader, offset 2");
  d8test::Check(!MoveDimensionText(g, 3, {7, 5}).ok && !MoveDimensionText(g, -1, {7, 5}).ok, "modes 3 and -1 are refused");
  d8test::Check(!MoveDimensionText(LinearDimGeom{{1, 1}, {1, 1}, 2}, 0, {7, 5}).ok, "a dimension of no length is refused");
  d8test::Check(s.SetNumber("DIMTMOVE", 1) == sv::Res::Ok && s.SetNumber("DIMTMOVE", 2) == sv::Res::Ok && s.SetNumber("DIMTMOVE", 0) == sv::Res::Ok, "0, 1 and 2 are accepted");
  d8test::Check(s.SetNumber("DIMTMOVE", 3) == sv::Res::OutOfRange && s.SetNumber("DIMTMOVE", -1) == sv::Res::OutOfRange && s.SetText("DIMTMOVE", "0.5") == sv::Res::BadType && s.Num("DIMTMOVE") == 0,
                "3, -1 and 0.5 are refused and the value stays");
  s.SetNumber("DIMTMOVE", 2);
  const std::string saved = s.SaveDrawing();
  sv::Store back(false);
  d8test::Check(saved.find("DIMTMOVE=2\n") != std::string::npos && back.LoadDrawing(saved) > 0 && back.Num("DIMTMOVE") == 2, "written into the drawing and read back");
  // The variable chooses the mode.
  s.SetNumber("DIMTMOVE", 1);
  r = MoveDimensionText(g, static_cast<int>(s.Num("DIMTMOVE")), {7, 5});
  d8test::Check(r.leader && Near(r.offset, 2), "the value of the variable picks the behaviour");
}

// D8-AUTOCAD-CENSUS-1012: "Dino 8 provides the Text placement when not in default position dimension style setting: beside dimension line or over with leader."
// The setting is the value of DIMTMOVE: 0 "beside the dimension line" (the text keeps its place on the line, which moves with it), 1 "over the dimension line, with leader", 2 over it without a leader. The
// setting is entered as text too ("1"). By hand on a vertical dimension (0,0) to (0,10) with offset 1 (left of up is -x, so the line is x = -1 and the text starts at (-1,5)): to (-4,3) mode 0 gives offset
// 4 (the line x = -4), no leader; mode 1 leader from (-1,3) to (-4,3), line x = -1; mode 2 none; to (-4,-3), before the start of the line, mode 1 starts the leader at the start of the line (-1,0); to (-1,3) or the default point (-1,5), on the line, there is no leader; 5, 3 and -1 are not settings. A slanted dimension (0,0)-(3,4), length 5, direction (0.6,0.8), left normal (-0.8,0.6), offset 5: the line runs
// from (-4,3) to (-1,7) and the text starts at (-2.5,5). Moved to (0,10): mode 0 offset 0*(-0.8)+10*0.6 = 6; mode 1 the nearest point is the end (-1,7) (the foot would be 8 along, past the length 5), leader
// (-1,7) to (0,10); moved to (-3,8): foot 4.6 along, (-4+2.76, 3+3.68) = (-1.24,6.68), leader to (-3,8), the offset in mode 0 is (-3)(-0.8)+8(0.6) = 7.2.
D8_EXTRA_TEST(Sq19TextPlacementWhenNotInDefaultPosition) {
  sv::Store s(false);
  const LinearDimGeom v{{0, 0}, {0, 10}, 1};
  d8test::Check(NearP(DefaultDimTextPoint(v), -1, 5), "vertical dimension: the text starts at (-1,5)");
  s.SetText("DIMTMOVE", "0");
  DimTextPlacement r = MoveDimensionText(v, static_cast<int>(s.Num("DIMTMOVE")), {-4, 3});
  d8test::Check(r.ok && Near(r.offset, 4) && NearP(r.text, -4, 3) && !r.leader, "beside the line (0): the line moves to x = -4, no leader");
  s.SetText("DIMTMOVE", "1");
  d8test::Check(s.Num("DIMTMOVE") == 1, "the setting can be entered as text");
  r = MoveDimensionText(v, static_cast<int>(s.Num("DIMTMOVE")), {-4, 3});
  d8test::Check(r.ok && Near(r.offset, 1) && r.leader && NearP(r.leader_from, -1, 3) && NearP(r.leader_to, -4, 3), "over with a leader (1): line stays at x = -1, leader (-1,3) to (-4,3)");
  s.SetText("DIMTMOVE", "2");
  r = MoveDimensionText(v, static_cast<int>(s.Num("DIMTMOVE")), {-4, 3});
  d8test::Check(r.ok && Near(r.offset, 1) && !r.leader && NearP(r.text, -4, 3), "over without a leader (2)");
  const LinearDimGeom d{{0, 0}, {3, 4}, 5};
  d8test::Check(NearP(DefaultDimTextPoint(d), -2.5, 5), "slanted dimension: the text starts at (-2.5,5)");
  r = MoveDimensionText(d, 0, {0, 10});
  d8test::Check(r.ok && Near(r.offset, 6) && !r.leader, "slanted, mode 0 to (0,10): offset 6");
  r = MoveDimensionText(d, 1, {0, 10});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, -1, 7) && NearP(r.leader_to, 0, 10) && Near(r.offset, 5), "slanted, mode 1 to (0,10): leader from the end (-1,7)");
  r = MoveDimensionText(d, 1, {-3, 8});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, -1.24, 6.68) && NearP(r.leader_to, -3, 8), "slanted, mode 1 to (-3,8): leader from (-1.24,6.68)");
  r = MoveDimensionText(d, 0, {-3, 8});
  d8test::Check(r.ok && Near(r.offset, 7.2), "slanted, mode 0 to (-3,8): offset 7.2");
  // A dimension drawn downwards and to the left, (5,5) to (2,1): length 5, direction (-0.6,-0.8), left normal (0.8,-0.6); offset 1 puts the dimension line from (5.8,4.4) to (2.8,0.4) and the text at
  // (3.5,3) + (0.8,-0.6) = (4.3,2.4). To (0,0): mode 0 offset (-5,-5).(0.8,-0.6) = -1 (the line goes to the other side of the measured points); mode 1 parameter 7.0, past the end, the leader starts at the end
  // (2.8,0.4). To (6,3): mode 0 offset (1,-2).(0.8,-0.6) = 2.0; mode 1 parameter 1.0, the leader starts at (5.2,3.6).
  const LinearDimGeom dn{{5, 5}, {2, 1}, 1};
  d8test::Check(NearP(DefaultDimTextPoint(dn), 4.3, 2.4), "a dimension drawn down and left: the text starts at (4.3,2.4)");
  r = MoveDimensionText(dn, 0, {0, 0});
  d8test::Check(r.ok && Near(r.offset, -1) && !r.leader, "down and left, setting 0 to (0,0): offset -1");
  r = MoveDimensionText(dn, 1, {0, 0});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, 2.8, 0.4) && NearP(r.leader_to, 0, 0) && Near(r.offset, 1), "down and left, setting 1 to (0,0): the leader starts at the end (2.8,0.4)");
  r = MoveDimensionText(dn, 0, {6, 3});
  d8test::Check(r.ok && Near(r.offset, 2), "down and left, setting 0 to (6,3): offset 2");
  r = MoveDimensionText(dn, 1, {6, 3});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, 5.2, 3.6) && NearP(r.leader_to, 6, 3), "down and left, setting 1 to (6,3): the leader starts at (5.2,3.6)");
  // A short dimension (0,0)-(0.5,0) with offset 2 starts its text at (0.25,2); with setting 1, text 1e-7 above the line is off it and gets a leader from (0.25,2) to (0.25,2.0000001).
  d8test::Check(NearP(DefaultDimTextPoint(LinearDimGeom{{0, 0}, {0.5, 0}, 2}), 0.25, 2), "a short dimension: the text starts at (0.25,2)");
  r = MoveDimensionText(LinearDimGeom{{0, 0}, {0.5, 0}, 2}, 1, {0.25, 2 + 1e-7});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, 0.25, 2) && NearP(r.leader_to, 0.25, 2 + 1e-7), "setting 1, text 1e-7 off the line: a leader");
  d8test::Check(!MoveDimensionText(d, 5, {-3, 8}).ok && !MoveDimensionText(v, 3, {-4, 3}).ok && !MoveDimensionText(v, -1, {-4, 3}).ok, "a value that is not a setting (5, 3, -1) is refused");
  r = MoveDimensionText(v, 1, {-4, -3});
  d8test::Check(r.ok && r.leader && NearP(r.leader_from, -1, 0) && NearP(r.leader_to, -4, -3), "over with a leader, text before the start of the line: the leader starts at the start (-1,0)");
  r = MoveDimensionText(v, 1, {-1, 3});
  d8test::Check(r.ok && !r.leader && NearP(r.text, -1, 3), "over with a leader, text moved along the line: no leader");
  r = MoveDimensionText(v, 1, {-1, 5});
  d8test::Check(r.ok && !r.leader, "text put back at the default point: no leader");
}

// D8-REVIT-CENSUS-0388: "Dino 8 provides Reset Dimension Text Position, which restores default text position of a dimension."
// Resetting puts the text back at the middle of the dimension line as the line now is, and removes the leader. The dimension (0,0)-(10,0) with the line at offset 2 has its default text point at (5,2); with the
// line moved to offset 5 (by a text move with the dimension line following) the reset puts the text at (5,5), the middle of the line where it now is, not back at y = 2; with the line at offset -1 at (5,-1).
// The slanted dimension (0,0)-(3,4), direction (0.6,0.8), left normal (-0.8,0.6): offset 5 gives (1.5,2) + 5 (-0.8,0.6) = (-2.5,5); offset 6 gives (-3.3,5.6). Away from the origin, (1,2)-(4,6), offset 2:
// (2.5,4) + 2 (-0.8,0.6) = (0.9,5.2); offset 4.4: (-1.02,6.64). Drawn down and left, (5,5)-(2,1), left normal (0.8,-0.6), offset 1: (3.5,3) + (0.8,-0.6) = (4.3,2.4). A vertical dimension (0,0)-(0,10), left normal
// (-1,0), offset 1: (-1,5); a short one, (0,0)-(0.5,0) with offset 2: (0.25,2). The reset keeps the offset and never has a leader. A dimension whose text was never moved is unchanged by a reset: the text is not sent to the origin or onto the measured line. A dimension
// of no length is refused by the reset, and its default text point is its own point (no direction to offset along): (2,2) for the dimension (2,2)-(2,2) with offset 3.
D8_EXTRA_TEST(Sq19ResetDimensionTextPosition) {
  struct Row { LinearDimGeom g; double x, y; const char* what; };
  const Row rows[] = {
      {{{0, 0}, {10, 0}, 2}, 5, 2, "horizontal, offset 2: (5,2)"},
      {{{0, 0}, {10, 0}, 5}, 5, 5, "horizontal, the line moved to offset 5: (5,5)"},
      {{{0, 0}, {10, 0}, -1}, 5, -1, "horizontal, offset -1: (5,-1)"},
      {{{0, 0}, {3, 4}, 5}, -2.5, 5, "slanted, offset 5: (-2.5,5)"},
      {{{0, 0}, {3, 4}, 6}, -3.3, 5.6, "slanted, offset 6: (-3.3,5.6)"},
      {{{1, 2}, {4, 6}, 2}, 0.9, 5.2, "away from the origin, offset 2: (0.9,5.2)"},
      {{{1, 2}, {4, 6}, 4.4}, -1.02, 6.64, "away from the origin, offset 4.4: (-1.02,6.64)"},
      {{{5, 5}, {2, 1}, 1}, 4.3, 2.4, "drawn down and left, offset 1: (4.3,2.4)"},
      {{{0, 0}, {0, 10}, 1}, -1, 5, "vertical, offset 1: (-1,5)"},
      {{{0, 0}, {0.5, 0}, 2}, 0.25, 2, "a short dimension, length 0.5, offset 2: (0.25,2)"},
  };
  for (const Row& r : rows) {
    const DimTextPlacement p = ResetDimensionText(r.g);
    d8test::Check(p.ok && NearP(p.text, r.x, r.y) && Near(p.offset, r.g.offset) && !p.leader, (std::string("reset, ") + r.what).c_str());
    d8test::Check(NearP(DefaultDimTextPoint(r.g), r.x, r.y), (std::string("the default text point, ") + r.what).c_str());
  }
  const DimTextPlacement same = ResetDimensionText({{0, 0}, {10, 0}, 2});
  d8test::Check(same.ok && !NearP(same.text, 0, 0) && !NearP(same.text, 5, 0) && !NearP(same.text, 5, 5), "the reset text is neither at the origin nor on the measured line, nor at another offset");
  d8test::Check(!ResetDimensionText(LinearDimGeom{{2, 2}, {2, 2}, 1}).ok, "a dimension of no length is refused");
  d8test::Check(NearP(DefaultDimTextPoint(LinearDimGeom{{2, 2}, {2, 2}, 3}), 2, 2), "its default text point is its own point");
}

// D8-AUTOCAD-SPLIT-8703: "Editing dimension text with the in-place text editor: opening the editor on a dimension, showing the markers for the measurement and the alternate units, and writing the result back to the dimension."
// With the measurement 10.00, the alternate 254.00, prefix "R=", suffix " mm", alternate suffix " in". A dimension with no typed text and no alternate units opens the editor on "<>"; with alternate units on it opens
// on "<> []"; a dimension with typed text "<> TYP" opens on exactly that. Writing back "<>" or "" (alternate off), or "<> []" or "" (alternate on), clears the typed text, and the dimension shows its generated
// text: "R=10.00 mm" (alternate off) or "R=10.00 mm [254.00 in]" (on). "<>" written back to an alternate-units dimension is typed text: it shows "R=10.00 mm" without the alternate units. "TYP" written
// back is kept and shown as "TYP"; "<> TYP" shows "R=10.00 mm TYP"; "<> [] TYP" shows "R=10.00 mm [254.00 in] TYP"; a marker typed twice shows twice. Opening and writing back unchanged leaves the dimension as it
// was, whether it had typed text (an unchanged "A<>B" stays "A<>B") or not (it stays without). The editor text is not the shown text: opening never shows the filled-in numbers ("R=10.00 mm" is not what it shows).
D8_EXTRA_TEST(Sq19DimensionTextEditorMarkers) {
  sq16::DimTextStyle st;
  st.prefix = "R=";
  st.suffix = " mm";
  st.alt_suffix = " in";
  const std::string p = "10.00", a = "254.00";
  DimTextRecord d;
  d8test::Check(OpenDimensionTextEditor(d) == "<>", "no typed text, no alternate units: the editor opens on <>");
  d.alt_units_on = true;
  d8test::Check(OpenDimensionTextEditor(d) == "<> []", "alternate units on: the editor opens on <> []");
  d.alt_units_on = false;
  d.user_text = "<> TYP";
  d8test::Check(OpenDimensionTextEditor(d) == "<> TYP", "typed text is shown as it is");
  d.alt_units_on = true;
  d8test::Check(OpenDimensionTextEditor(d) == "<> TYP", "typed text is shown as it is also with alternate units");
  // Writing back the generated markers or nothing clears the typed text.
  DimTextRecord e;
  e.user_text = "OLD";
  WriteBackDimensionText(e, "<>");
  d8test::Check(e.user_text.empty() && ShownDimensionText(e, p, a, st) == "R=10.00 mm", "<> written back (alternate off): generated text R=10.00 mm");
  e.user_text = "OLD";
  WriteBackDimensionText(e, "");
  d8test::Check(e.user_text.empty() && ShownDimensionText(e, p, a, st) == "R=10.00 mm", "empty written back: generated text");
  e.alt_units_on = true;
  e.user_text = "OLD";
  WriteBackDimensionText(e, "<> []");
  d8test::Check(e.user_text.empty() && ShownDimensionText(e, p, a, st) == "R=10.00 mm [254.00 in]", "<> [] written back (alternate on): generated text with the alternate units");
  e.user_text = "OLD";
  WriteBackDimensionText(e, "");
  d8test::Check(e.user_text.empty() && ShownDimensionText(e, p, a, st) == "R=10.00 mm [254.00 in]", "empty written back (alternate on): the generated text");
  WriteBackDimensionText(e, "<>");
  d8test::Check(e.user_text == "<>" && ShownDimensionText(e, p, a, st) == "R=10.00 mm", "<> is typed text when the alternate units are on: no alternate units shown");
  DimTextRecord f;
  WriteBackDimensionText(f, "<> []");
  d8test::Check(f.user_text == "<> []" && ShownDimensionText(f, p, a, st) == "R=10.00 mm [254.00 in]", "<> [] on a dimension without alternate units is typed text");
  // Other text is kept.
  WriteBackDimensionText(f, "TYP");
  d8test::Check(f.user_text == "TYP" && ShownDimensionText(f, p, a, st) == "TYP", "TYP is kept and shown");
  WriteBackDimensionText(f, "<> TYP");
  d8test::Check(ShownDimensionText(f, p, a, st) == "R=10.00 mm TYP", "<> TYP shows the measurement then TYP");
  WriteBackDimensionText(f, "<> [] TYP");
  d8test::Check(ShownDimensionText(f, p, a, st) == "R=10.00 mm [254.00 in] TYP", "<> [] TYP shows both and TYP");
  WriteBackDimensionText(f, "<><>");
  d8test::Check(ShownDimensionText(f, p, a, st) == "R=10.00 mmR=10.00 mm", "a marker typed twice shows twice");
  // Open then write back unchanged.
  DimTextRecord g;
  g.user_text = "A<>B";
  WriteBackDimensionText(g, OpenDimensionTextEditor(g));
  d8test::Check(g.user_text == "A<>B", "typed text opened and written back unchanged stays");
  DimTextRecord h;
  WriteBackDimensionText(h, OpenDimensionTextEditor(h));
  d8test::Check(h.user_text.empty(), "a dimension without typed text stays without");
  h.alt_units_on = true;
  WriteBackDimensionText(h, OpenDimensionTextEditor(h));
  d8test::Check(h.user_text.empty(), "also with alternate units");
  d8test::Check(OpenDimensionTextEditor(h) != "R=10.00 mm [254.00 in]" && OpenDimensionTextEditor(h).find("10.00") == std::string::npos, "the editor shows markers, not the numbers");
}

}  // namespace
