// SQ22 r4 second repair test for include/dino8/kernel/bim8_units.h (row D8-ARCHICAD-ATTRIB-0032): the working setting shows slopes as ratios and never shows a negative zero.
// Hand values: a slope of 0.02 is a rise of 1 per run of 1 / 0.02 = 50, shown "1:50" with no decimals, 0.5 is "1:2"; a zero slope has no run and reads "level"; the working length in
// metres with 2 decimals shows -0.001 as "0.00 m" (the digits are all zero, so no minus sign) and -0.5 as "-0.50 m" (a sign stays when a digit is not zero).
#include <string>

#include "dino8/kernel/bim8_units.h"
#include "test_registry.h"

namespace b8 = dino8::kernel::bim8;

D8_EXTRA_TEST(Sq22R4BimWorkingSlopeRatioAndNegativeZeroText) {
  b8::ProjectUnits p;
  b8::Format ratio;
  ratio.unit = "ratio";
  ratio.decimals = 0;
  d8test::Check(p.working.Set(b8::Quantity::Slope, ratio), "the working slope is set to a ratio");
  d8test::Check(p.working.Show(b8::Quantity::Slope, 0.02) == "1:50" && p.working.Show(b8::Quantity::Slope, 0.5) == "1:2" && p.working.Show(b8::Quantity::Slope, 0.0) == "level",
                "slopes as ratios: 0.02 is 1:50, 0.5 is 1:2, zero is level");
  d8test::Check(p.dimension.Show(b8::Quantity::Slope, 0.02) == "2.00%", "the dimension setting keeps its own slope unit");
  d8test::Check(p.working.Show(b8::Quantity::Length, -0.001) == "0.00 m" && p.working.Show(b8::Quantity::Length, -0.5) == "-0.50 m" && p.working.Show(b8::Quantity::Length, -0.004) == "0.00 m",
                "a value that rounds to zero has no minus sign, a non-zero value keeps it");
}
