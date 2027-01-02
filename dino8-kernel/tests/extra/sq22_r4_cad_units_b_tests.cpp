// SQ22 r4 second repair test for cad2d_units_calc.h (row D8-AUTOCAD-SYSVAR-0019): the rounding of fractional lengths and the saved text of the unit settings. Every expected
// value is derived on paper in the comment above the test.
#include <cmath>
#include <string>

#include "dino8/kernel/cad2d_units_calc.h"
#include "test_registry.h"

namespace c2 = dino8::kernel::cad2d;

// D8-AUTOCAD-SYSVAR-0019, fractional units (LUNITS 5) at LUPREC 4, which is sixteenths: 0.28 x 16 = 4.48 rounds to 4 sixteenths = 1/4 (a rounding to thirty-seconds would
// give 9/32 instead); 2.28 is 2 and 1/4 ("2 1/4" shown, "2-1/4" in the input format); -0.28 reads "-1/4". The saved text keeps every digit a double needs (17 significant
// digits): ANGBASE 0.1 + 0.2, which is 0.30000000000000004 and differs from 0.3, reads back bit for bit. A line without an equals sign is skipped and the lines after it are
// still read: "JUNK", then LUNITS=4 and AUPREC=2.
D8_EXTRA_TEST(Sq22R4CadFractionalLengthsRoundToTheDenominatorAndSavedTextKeepsEveryDigit) {
  c2::DrawingUnits u;
  c2::SetLunits(u, 5);
  c2::SetLuprec(u, 4);
  d8test::Check(c2::FormatLength(0.28, u) == "1/4", "0.28 at sixteenths is 1/4");
  d8test::Check(c2::FormatLength(2.28, u) == "2 1/4", "2.28 at sixteenths is 2 1/4");
  d8test::Check(c2::FormatLength(-0.28, u) == "-1/4", "-0.28 at sixteenths is -1/4");
  c2::SetUnitmode(u, 1);
  d8test::Check(c2::FormatLength(2.28, u) == "2-1/4", "input format 2-1/4");
  c2::DrawingUnits s;
  c2::SetAngbase(s, 0.1 + 0.2);
  c2::DrawingUnits back;
  d8test::Check(c2::UnitsFromText(c2::UnitsToText(s), back) && back.angbase == s.angbase && back.angbase != 0.3, "ANGBASE 0.1 + 0.2 reads back bit for bit");
  c2::DrawingUnits j;
  d8test::Check(c2::UnitsFromText("JUNK\nLUNITS=4\nAUPREC=2\n", j) && j.lunits == 4 && j.auprec == 2, "a line without an equals sign is skipped and the lines after it are read");
}
