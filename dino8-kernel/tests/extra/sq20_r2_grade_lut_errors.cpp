// SQ20 repair squad r2: extra assertions for D8-ENSCAPE-EXPOSURE-0021 (cube-format 3D colour lookup table). Oracle from the format description (Adobe Cube LUT
// specification as recalled in the row): a malformed table is REJECTED and the caller is told WHY, naming the offending keyword. Every bad text below is a
// minimal table of size 2 (eight data lines of 0 0 0) with exactly one defect, so the reason must name that defect: a DOMAIN_MIN or DOMAIN_MAX line that does
// not hold exactly three numbers (two numbers, four numbers, a word), a LUT_3D_SIZE that is not an integer in 2..256, an unquoted TITLE, a LUT_1D_SIZE table, an
// unknown keyword (named in the reason), a data line before the size, a data line with two numbers, a wrong line count (the expected count 8 is named), a domain
// whose maximum is not above the minimum on any one channel. A rejected parse leaves the output table untouched, and the same text without the defect parses.
#include <string>

#include "dino8/kernel/outscape_grade.h"
#include "test_registry.h"

namespace {
using dino8::kernel::outscape::Lut3D;
using dino8::kernel::outscape::ParseCubeLut;

std::string Eight() { std::string t; for (int i = 0; i < 8; ++i) t += "0 0 0\n"; return t; }

bool RejectedWith(const std::string& text, const std::string& needle) {
  Lut3D lut;
  lut.size = 77;
  std::string err;
  const bool ok = ParseCubeLut(text, &lut, &err);
  return !ok && lut.size == 77 && err.find(needle) != std::string::npos;
}
}  // namespace

D8_EXTRA_TEST(Sq20R2CubeLutRejectsEachDefectWithAReasonNamingIt) {
  const std::string head = "LUT_3D_SIZE 2\n";
  d8test::Check(RejectedWith(head + "DOMAIN_MIN 0 0\n" + Eight(), "DOMAIN_MIN"), "cube: DOMAIN_MIN with two numbers is rejected naming DOMAIN_MIN");
  d8test::Check(RejectedWith(head + "DOMAIN_MIN 0 0 0 0\n" + Eight(), "DOMAIN_MIN"), "cube: DOMAIN_MIN with four numbers is rejected naming DOMAIN_MIN");
  d8test::Check(RejectedWith(head + "DOMAIN_MIN a b c\n" + Eight(), "DOMAIN_MIN"), "cube: DOMAIN_MIN with words is rejected naming DOMAIN_MIN");
  d8test::Check(RejectedWith(head + "DOMAIN_MAX 1 1\n" + Eight(), "DOMAIN_MAX"), "cube: DOMAIN_MAX with two numbers is rejected naming DOMAIN_MAX");
  d8test::Check(RejectedWith(head + "DOMAIN_MAX 1 1 1 1\n" + Eight(), "DOMAIN_MAX"), "cube: DOMAIN_MAX with four numbers is rejected naming DOMAIN_MAX");
  d8test::Check(RejectedWith(head + "DOMAIN_MAX 1e999 1 1\n" + Eight(), "DOMAIN_MAX"), "cube: a DOMAIN_MAX number beyond the double range is rejected naming DOMAIN_MAX");
  d8test::Check(RejectedWith("LUT_3D_SIZE 1\n0 0 0\n", "LUT_3D_SIZE"), "cube: size 1 is rejected naming LUT_3D_SIZE");
  d8test::Check(RejectedWith("LUT_3D_SIZE 257\n", "LUT_3D_SIZE"), "cube: size 257 is rejected naming LUT_3D_SIZE");
  d8test::Check(RejectedWith("LUT_3D_SIZE two\n", "LUT_3D_SIZE"), "cube: a word as the size is rejected naming LUT_3D_SIZE");
  d8test::Check(RejectedWith("LUT_3D_SIZE 2 3\n" + Eight(), "LUT_3D_SIZE"), "cube: two numbers after LUT_3D_SIZE are rejected naming LUT_3D_SIZE");
  d8test::Check(RejectedWith("TITLE unquoted\n" + head + Eight(), "TITLE"), "cube: an unquoted TITLE is rejected naming TITLE");
  d8test::Check(RejectedWith("LUT_1D_SIZE 4\n", "one-dimensional"), "cube: a LUT_1D_SIZE table is rejected as one-dimensional");
  d8test::Check(RejectedWith(head + "BLUE_SHIFT 1\n" + Eight(), "BLUE_SHIFT"), "cube: an unknown keyword is rejected and named");
  d8test::Check(RejectedWith(head + "X 1 2 3\n" + Eight(), "unknown keyword X"), "cube: a one-letter unknown keyword is rejected and named (the first character decides that a line is a keyword)");
  d8test::Check(RejectedWith(head + "1x 0 0\n" + Eight(), "three numbers") && !RejectedWith(head + "1x 0 0\n" + Eight(), "unknown keyword"), "cube: a line that starts with a digit is a data line, not an unknown keyword, whatever letters follow");
  d8test::Check(RejectedWith("0 0 0\n" + head + Eight(), "before LUT_3D_SIZE"), "cube: a data line before the size is rejected");
  d8test::Check(RejectedWith(head + "0 0\n" + Eight(), "three numbers"), "cube: a data line with two numbers is rejected");
  d8test::Check(RejectedWith(head + Eight() + "0 0 0\n", "8"), "cube: nine data lines for size 2 are rejected naming the expected count 8");
  d8test::Check(RejectedWith(head + "0 0 0\n", "8"), "cube: one data line for size 2 is rejected naming the expected count 8");
  d8test::Check(RejectedWith(Eight(), "LUT_3D_SIZE"), "cube: no size line at all is rejected naming LUT_3D_SIZE");
  d8test::Check(RejectedWith(head + "DOMAIN_MAX 1 1 0\n" + Eight(), "DOMAIN_MAX"), "cube: a domain whose blue maximum is not above the minimum is rejected naming DOMAIN_MAX");
  d8test::Check(RejectedWith(head + "DOMAIN_MIN 0 0.5 0\nDOMAIN_MAX 1 0.5 1\n" + Eight(), "DOMAIN_MAX"), "cube: a domain whose green maximum equals the minimum is rejected naming DOMAIN_MAX");
  Lut3D ok;
  std::string err;
  d8test::Check(ParseCubeLut(head + "DOMAIN_MIN 0 0 0\nDOMAIN_MAX 1 1 1\n" + Eight(), &ok, &err) && ok.size == 2 && ok.table.size() == 8, "cube: the defect-free text of the same shape parses");
}
