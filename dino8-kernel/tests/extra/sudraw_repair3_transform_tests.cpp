// Repair round 3 (held rows D8-SKETCHUP-EDIT-0009, -0013, -0017, -0018): cases for the guards that Brep::Transform applies before it maps a
// box, which the closed-form tests of sudraw_transform_tests.cpp never reached. Oracle: the definition of a usable transform used by the
// function's own doc comment, restated here independently: a map is refused when it carries a NaN coefficient, and when |det| is not above 1e-9
// times the product of the three column lengths (so a tiny uniform scale is fine, a collapsed or almost collapsed shear is not). The two
// near-threshold 4 x 4 matrices were produced by a separate Python script (random columns, third column adjusted until |det| / product of the
// column lengths is 1.5e-9 and 0.7e-9); the 3 x 3 shears are written by hand: columns (1,0,0), (1,e,0), (0,0,1) have determinant e and unit
// column lengths for e below 1e-3 to double precision.
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

#include "dino8/kernel/brep.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;

bool Throws(const ON_Xform& x) {
  const Brep box = Brep::BoxWelded(1, 0, 0, 3, 2, 1);
  try {
    (void)box.Transform(x);
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

ON_Xform Shear(double e) {
  ON_Xform x = ON_Xform::IdentityTransformation;
  x.m_xform[0][1] = 1.0;
  x.m_xform[1][1] = e;
  return x;
}

ON_Xform FromRows(const double m[4][4]) {
  ON_Xform x;
  for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) x.m_xform[i][j] = m[i][j];
  return x;
}

}  // namespace

D8_EXTRA_TEST(SuTransformRefusesNanAndCollapsedMapsAndKeepsTinyScales) {
  // clause: D8-SKETCHUP-EDIT-0009 2
  // clause: D8-SKETCHUP-EDIT-0013 2
  // clause: D8-SKETCHUP-EDIT-0017 2
  // clause: D8-SKETCHUP-EDIT-0018 2
  ON_Xform nan = ON_Xform::IdentityTransformation;
  nan.m_xform[0][3] = std::numeric_limits<double>::quiet_NaN();
  d8test::Check(Throws(nan), "a transform with a NaN coefficient is refused");
  ON_Xform flat = ON_Xform::IdentityTransformation;
  flat.m_xform[2][2] = 0.0;
  d8test::Check(Throws(flat), "a zero scale along z is refused");
  ON_Xform tiny = ON_Xform::IdentityTransformation;
  tiny.m_xform[0][0] = tiny.m_xform[1][1] = tiny.m_xform[2][2] = 1e-6;
  d8test::Check(!Throws(tiny), "a uniform scale of 1e-6 is a genuine scale and is accepted");
  // Shear: det e, unit column lengths. Just above 1e-9 accepted; exactly 1e-9 (the threshold itself) and below refused.
  d8test::Check(!Throws(Shear(2e-9)), "a shear of determinant 2e-9 (ratio 2e-9 above the 1e-9 threshold) is accepted");
  d8test::Check(Throws(Shear(5e-10)), "a shear of determinant 5e-10 is refused");
  d8test::Check(Throws(Shear(1e-9)), "a shear of determinant exactly 1e-9 is refused (the test is strictly greater)");
  // Column lengths enter the test: scaling every column by 1000 makes the product 1e9 times larger, so a determinant that was accepted becomes refused
  // while the same shear embedded in columns scaled by 1e3 (det 2e-9 * 1e9 = 2) is accepted.
  {
    ON_Xform big = Shear(2e-9);
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) big.m_xform[i][j] *= 1000.0;
    // det = 1e9 * 2e-9 = 2, product of lengths about 1e9: ratio 2e-9 again: accepted.
    d8test::Check(!Throws(big), "scaling all three columns by 1000 keeps the ratio 2e-9: accepted");
    ON_Xform big2 = Shear(5e-10);
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) big2.m_xform[i][j] *= 1000.0;
    d8test::Check(Throws(big2), "scaling all three columns by 1000 keeps the ratio 5e-10: refused");
  }
  // Two generic matrices (every cell of the 3 x 3 part non-zero, a translation in the first) built by the Python oracle to have |det| / (product of the column
  // lengths) of 1.5e-9 (accepted) and 7e-10 (refused). The translation column is not a column of the linear map and must not enter the product.
  const double accepted[4][4] = {{0.9491958186906109, 0.08812195977192427, 0.6291882892100565, 300},
                                 {-0.2357798125407311, -0.4009795472117701, -0.004654050132505195, -200},
                                 {0.1075022938985235, -0.20359415176384665, 0.15668926752776868, 500},
                                 {0, 0, 0, 1}};
  const double refused[4][4] = {{2.5264771108208173, 0.6921852920843348, 1.4916598610914027, 0},
                                {-2.3816341529407716, 0.9061648201522381, -2.02960983349485, 0},
                                {-0.9336018738641085, -2.165174698001956, 0.2125485689246986, 0},
                                {0, 0, 0, 1}};
  d8test::Check(!Throws(FromRows(accepted)), "a generic near-collapsed map with ratio 1.5e-9 and a large translation is accepted");
  d8test::Check(Throws(FromRows(refused)), "a generic near-collapsed map with ratio 7e-10 is refused");
}
