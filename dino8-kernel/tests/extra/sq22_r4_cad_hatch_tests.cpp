// SQ22 r4 repair tests for the pattern hatch library dino8-app/src/drafting/HatchLibrary.cpp (row D8-AUTOCAD-HATCH-0029). Expected values come from the PAT line
// definition worked out by hand in the comment above each test (the brick of the existing SQ6 test, a plus-shaped pattern, padded text).
#include <cmath>
#include <string>
#include <vector>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_DRAFTING
#include "drafting/HatchLibrary.h"

namespace {

namespace hl = dino8::app::drafting;
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

}  // namespace

// D8-AUTOCAD-HATCH-0029.
//  * Padded text: "  *PADDED ,  padded description  " names a pattern PADDED with the description "padded description"; the line "   45 ,  0 , 0 ,  0 ,  .5  " is a family at 45 degrees with origin (0,0), no
//    offset and spacing 0.5; a comment line that is indented and blank lines are skipped; the line "\t0, 1,1, 0,2, .25 , -.25" is a family at angle 0 with origin (1,1), spacing 2 and dashes 0.25, -0.25.
//    One pattern is read. A later definition of the same name in another letter case replaces the earlier one (the pattern count of the call is 2, the list holds 1 pattern with the second description).
//  * Errors are numbered by line: data before any *NAME header on line 3 ("; c", an empty line, then the data) reads "line 3"; a family line with fewer than five numbers on line 2 reads "line 2".
//  * Segment cap on the brick of the SQ6 test (courses 0, 0,0, 0,8; joints 90, 0,0, 8,16, 8,-8) over the region [3,35]^2: 4 courses and 5 joint dashes, 9 segments. A cap of 9 gives all 9 and no truncation; a cap of 8
//    gives 8 and the truncation flag; a cap of 5 gives 5 and the flag; a cap of 4 (exactly the courses) gives the 4 courses and the flag, because the joints are left out.
//  * A plus pattern ("0, 0,5, 0,20" and "90, 5,0, 0,20") in the thumbnail square of 10: the horizontal line y = 5 from (0,5) to (10,5), then the vertical line x = 5 from (5,0) to (5,10): the eight numbers
//    0 5 10 5 5 0 5 10; with a cap of one segment only the first four.
D8_EXTRA_TEST(Sq22R4CadHatchPaddedPatTextSegmentCapAndPreviewFamilies) {
  std::vector<hl::HatchPattern> pats;
  std::string err;
  const int n = hl::ParsePatText("  *PADDED ,  padded description  \n   45 ,  0 , 0 ,  0 ,  .5  \n  ; indented comment\n\n\t0, 1,1, 0,2, .25 , -.25\n", pats, &err);
  d8test::Check(n == 1 && pats.size() == 1 && pats[0].name == "PADDED" && pats[0].description == "padded description" && pats[0].families.size() == 2 && err.empty(), "padded text: one pattern PADDED with two families");
  const hl::HatchFamily& f0 = pats[0].families[0];
  const hl::HatchFamily& f1 = pats[0].families[1];
  d8test::Check(Near(f0.angle, 45) && Near(f0.x0, 0) && Near(f0.y0, 0) && Near(f0.dx, 0) && Near(f0.dy, 0.5) && f0.dashes.empty() && Near(f1.angle, 0) && Near(f1.x0, 1) && Near(f1.y0, 1) && Near(f1.dx, 0) && Near(f1.dy, 2) &&
                    f1.dashes.size() == 2 && Near(f1.dashes[0], 0.25) && Near(f1.dashes[1], -0.25),
                "padded text: the numbers are read without their blanks");
  std::vector<hl::HatchPattern> twice;
  const int n2 = hl::ParsePatText("*Brick, first\n0, 0,0, 0,1\n*BRICK, second\n90, 0,0, 0,2\n", twice, nullptr);
  d8test::Check(n2 == 2 && twice.size() == 1 && twice[0].name == "BRICK" && twice[0].description == "second" && twice[0].families.size() == 1 && Near(twice[0].families[0].angle, 90), "a later definition of the same name replaces the earlier one");
  std::vector<hl::HatchPattern> bad;
  std::string e1, e2;
  hl::ParsePatText("; c\n\n45, 0,0, 0,1\n", bad, &e1);
  hl::ParsePatText("*A, d\n0, 0,0, 0\n", bad, &e2);
  d8test::Check(e1.rfind("line 3", 0) == 0 && e2.rfind("line 2", 0) == 0, "parse errors name the line");

  std::vector<hl::HatchPattern> bp;
  hl::ParsePatText("*SQ6BRICK, brick courses with staggered joints\n0, 0,0, 0,8\n90, 0,0, 8,16, 8,-8\n", bp, nullptr);
  const ON_Plane plane(ON_origin, ON_xaxis, ON_yaxis);
  const hl::Loop loop = {Point3d(3, 3, 0), Point3d(35, 3, 0), Point3d(35, 35, 0), Point3d(3, 35, 0)};
  bool trunc = true;
  const auto all = hl::HatchPatternCurves(bp[0], {loop}, plane, 1.0, 0.0, Point3d(0, 0, 0), 200000, &trunc);
  d8test::Check(all.size() == 9 && !trunc, "brick over [3,35]^2: 9 segments, no truncation");
  trunc = true;
  const auto c9 = hl::HatchPatternCurves(bp[0], {loop}, plane, 1.0, 0.0, Point3d(0, 0, 0), 9, &trunc);
  d8test::Check(c9.size() == 9 && !trunc, "a cap of 9 holds everything: 9 segments, no truncation");
  trunc = false;
  const auto c8 = hl::HatchPatternCurves(bp[0], {loop}, plane, 1.0, 0.0, Point3d(0, 0, 0), 8, &trunc);
  d8test::Check(c8.size() == 8 && trunc, "a cap of 8: 8 segments and the truncation flag");
  trunc = false;
  const auto c5 = hl::HatchPatternCurves(bp[0], {loop}, plane, 1.0, 0.0, Point3d(0, 0, 0), 5, &trunc);
  d8test::Check(c5.size() == 5 && trunc, "a cap of 5: 5 segments and the truncation flag");
  trunc = false;
  const auto c4 = hl::HatchPatternCurves(bp[0], {loop}, plane, 1.0, 0.0, Point3d(0, 0, 0), 4, &trunc);
  d8test::Check(c4.size() == 4 && trunc, "a cap of exactly the 4 courses leaves the joints out and reports the truncation");
  const auto nopointer = hl::HatchPatternCurves(bp[0], {loop}, plane, 1.0, 0.0, Point3d(0, 0, 0), 5, nullptr);
  d8test::Check(nopointer.size() == 5, "a cap works without a truncation pointer");

  std::vector<hl::HatchPattern> pp;
  hl::ParsePatText("*PLUS, plus\n0, 0,5, 0,20\n90, 5,0, 0,20\n", pp, nullptr);
  const std::vector<double> pv = hl::HatchPatternPreview(pp[0], 10.0, 1.0, 0.0);
  const double want[8] = {0, 5, 10, 5, 5, 0, 5, 10};
  bool plus_ok = pv.size() == 8;
  for (size_t i = 0; i < pv.size() && i < 8; ++i) plus_ok = plus_ok && Near(pv[i], want[i]);
  d8test::Check(plus_ok, "preview of the plus pattern in the square of 10: (0,5)-(10,5) then (5,0)-(5,10)");
  const std::vector<double> one = hl::HatchPatternPreview(pp[0], 10.0, 1.0, 0.0, 1);
  d8test::Check(one.size() == 4 && Near(one[0], 0) && Near(one[1], 5) && Near(one[2], 10) && Near(one[3], 5), "preview with a cap of one segment keeps only the first");
}

#endif  // DINO8_TEST_HAS_APP_DRAFTING
