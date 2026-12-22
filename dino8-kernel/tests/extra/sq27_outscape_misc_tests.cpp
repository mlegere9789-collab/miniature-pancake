// SQ27 outscape: shrinking a point selection and supersampled anti-aliasing. Functions under test: dino8/kernel/outscape_sq27_misc.h. Rows: D8-BLENDER-CENSUS-2511 (Select Less), D8-SKETCHUP-CENSUS-0636 (anti-aliasing of
// animation frames).
// Oracles: the selection arrays worked out by hand on strokes of 1 to 7 points (the rule 'a selected point stays only when all its neighbours are selected', judged on the selection before the step), the counts of a regular
// sample grid worked out by hand for half planes (the sample positions of n = 4 are 1/8, 3/8, 5/8, 7/8), and the area of a disk, pi r^2, for a fine grid.
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq27_misc.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using Sel = std::vector<bool>;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

}  // namespace

// D8-BLENDER-CENSUS-2511 (select less). Clauses (1 = selected): open stroke 1 1 1 1 1 0 gives 1 1 1 1 0 0 (the border point next to the unselected one goes, the run's other end at the stroke's end stays); 0 1 1 1 0 gives
// 0 0 1 0 0; 0 1 1 0 gives 0 0 0 0 (both points are judged by the selection before the step, no cascade); 0 1 0 1 0 gives all 0, an isolated selected point between unselected ones is deselected (0 1 0 gives
// 0 0 0), a selected point at an open end next to an unselected one is deselected (1 0 gives 0 0), a stroke of one selected point keeps it, everything selected stays, nothing selected stays; closed stroke 1 1 1 0 gives 0 1 0 0
// (the last and first points are neighbours), closed 1 1 1 1 stays, closed 1 1 0 1 gives 1 0 0 0 (the run 3 0 1 across the join keeps its middle point 0), closed 1 0 1 1 gives 0 0 0 1, closed 1 1 1 0 1 1 1 gives 1 1 0 0 0 1 1 (the run 4 5 6 0 1 2 shrinks at both
// borders), a closed stroke of two points is treated as open (the one neighbour is the same point twice), a closed stroke of three points 1 1 0 gives all 0, a run of 7 interior points shrinks to 5 after one step and to 1 after three, and an empty stroke stays empty; points never become selected (negative control: the result is a subset of the input).
D8_EXTRA_TEST(Sq27OutscapeSelectLessShrinksTheSelectionByOnePoint) {
  Chk(os::SelectLess(Sel{1, 1, 1, 1, 1, 0}, false) == Sel({1, 1, 1, 1, 0, 0}), "open: 1 1 1 1 1 0 gives 1 1 1 1 0 0");
  Chk(os::SelectLess(Sel{0, 1, 1, 1, 0}, false) == Sel({0, 0, 1, 0, 0}), "open: 0 1 1 1 0 gives 0 0 1 0 0");
  Chk(os::SelectLess(Sel{0, 1, 1, 0}, false) == Sel({0, 0, 0, 0}), "open: 0 1 1 0 gives 0 0 0 0 (no cascade within a step)");
  Chk(os::SelectLess(Sel{0, 1, 0, 1, 0}, false) == Sel({0, 0, 0, 0, 0}) && os::SelectLess(Sel{0, 1, 0}, false) == Sel({0, 0, 0}), "isolated selected points go");
  Chk(os::SelectLess(Sel{1, 0}, false) == Sel({0, 0}) && os::SelectLess(Sel{0, 1}, false) == Sel({0, 0}) && os::SelectLess(Sel{1}, false) == Sel({1}) && os::SelectLess(Sel{0}, false) == Sel({0}), "a selected end next to an unselected point goes; a stroke of one point keeps its selection");
  Chk(os::SelectLess(Sel{1, 1, 1, 1}, false) == Sel({1, 1, 1, 1}) && os::SelectLess(Sel{0, 0, 0}, false) == Sel({0, 0, 0}) && os::SelectLess(Sel{1, 1}, false) == Sel({1, 1}) && os::SelectLess(Sel{1, 1, 0}, false) == Sel({1, 0, 0}), "everything or nothing selected stays; 1 1 0 gives 1 0 0");
  Chk(os::SelectLess(Sel{1, 1, 1, 0}, true) == Sel({0, 1, 0, 0}) && os::SelectLess(Sel{0, 1, 1, 1}, true) == Sel({0, 0, 1, 0}), "closed: 1 1 1 0 gives 0 1 0 0 (the last point is next to the first)");
  Chk(os::SelectLess(Sel{1, 1, 1, 1}, true) == Sel({1, 1, 1, 1}) && os::SelectLess(Sel{1, 1, 1, 1, 1}, true) == Sel({1, 1, 1, 1, 1}), "closed and everything selected stays");
  Chk(os::SelectLess(Sel{1, 1, 0, 1}, true) == Sel({1, 0, 0, 0}) && os::SelectLess(Sel{1, 0, 1, 1}, true) == Sel({0, 0, 0, 1}) && os::SelectLess(Sel{1, 1, 1, 0, 1, 1, 1}, true) == Sel({1, 1, 0, 0, 0, 1, 1}), "closed: runs across the join shrink at their borders only: 1 1 0 1 gives 1 0 0 0, 1 0 1 1 gives 0 0 0 1, 1 1 1 0 1 1 1 gives 1 1 0 0 0 1 1");
  Chk(os::SelectLess(Sel{1, 0}, true) == Sel({0, 0}) && os::SelectLess(Sel{1, 1}, true) == Sel({1, 1}) && os::SelectLess(Sel{1, 1, 0}, true) == Sel({0, 0, 0}), "a closed stroke of two points is judged as open, three points join");
  Sel run(9, false);
  for (int i = 1; i <= 7; ++i) run[static_cast<size_t>(i)] = true;
  const Sel once = os::SelectLess(run, false), twice = os::SelectLess(once, false), thrice = os::SelectLess(twice, false);
  auto count = [](const Sel& s) { int c = 0; for (bool b : s) c += b ? 1 : 0; return c; };
  Chk(count(once) == 5 && count(twice) == 3 && count(thrice) == 1 && thrice[4] && os::SelectLess(thrice, false) == Sel(9, false), "a run of 7 interior points shrinks to 5, 3, 1 and then to nothing");
  Chk(os::SelectLess(Sel{}, false).empty() && os::SelectLess(Sel{}, true).empty(), "an empty stroke stays empty");
  bool subset = true;
  for (int m = 0; m < 128; ++m) {
    Sel s;
    for (int k = 0; k < 7; ++k) s.push_back(((m >> k) & 1) != 0);
    for (bool closed : {false, true}) {
      const Sel r = os::SelectLess(s, closed);
      for (size_t i = 0; i < 7; ++i) subset = subset && (!r[i] || s[i]);
    }
  }
  Chk(subset, "negative control: over all 128 selections of 7 points the result never selects a point that was not selected");
}

// D8-SKETCHUP-CENSUS-0636 (anti-aliasing of animation frames). Clauses: a pixel's value is the mean of n x n regular samples of the shape; for the half plane x < 0.3 on pixel (0, 0) one sample (n = 1, the centre 0.5) gives 0 (a hard edge),
// n = 2 (samples 1/4, 3/4) gives 1/2, n = 4 (1/8, 3/8, 5/8, 7/8) gives 1/4 and for x < 0.5 gives 1/2 and for x < 0.8 gives 3/4 and for x < 0.9 and x < 1 gives 1; the edge value does not depend on y; pixel (3, 2) uses its own area (the half plane x < 3.3 gives 1/4 at n = 4,
// y < 2.5 gives 1/2); the whole pixel inside gives 1 and fully outside 0 at any n; n below 1 counts as 1; a disk of radius 0.4 centred in the pixel has the coverage pi 0.16 = 0.50265 within 0.01 at n = 32 and the finer grid is
// closer (n = 64 within 0.003); a diagonal edge x + y < 0.9 at n = 4 gives 6/16 (the 16 sample sums are .25 .5 .75 1 | .5 .75 1 1.25 | .75 1 1.25 1.5 | 1 1.25 1.5 1.75 and six are below 0.9); the image of a w x h picture is row-major with the pixel
// values (a half plane x < 1.5 on 3 x 2 pixels at n = 2 gives 1 1/2 0 in both rows), an empty image for a size below 1, and with n = 1 the image has only the values 0 and 1 while with n = 4 an edge pixel has a value between (negative control).
D8_EXTRA_TEST(Sq27OutscapeSupersamplingGivesEdgePixelsTheirCoverage) {
  using F = std::function<bool(double, double)>;
  const F left03 = [](double x, double) { return x < 0.3; };
  Chk(os::SupersampleCoverage(left03, 0, 0, 1) == 0.0 && Near(os::SupersampleCoverage(left03, 0, 0, 2), 0.5, 1e-15) && Near(os::SupersampleCoverage(left03, 0, 0, 4), 0.25, 1e-15), "x < 0.3: 0 with one sample, 1/2 with 2 x 2 and 1/4 with 4 x 4 samples");
  const F left05 = [](double x, double) { return x < 0.5; }, left08 = [](double x, double) { return x < 0.8; }, left09 = [](double x, double) { return x < 0.9; }, left1 = [](double x, double) { return x < 1.0; }, none = [](double, double) { return false; };
  Chk(Near(os::SupersampleCoverage(left05, 0, 0, 4), 0.5, 1e-15) && Near(os::SupersampleCoverage(left08, 0, 0, 4), 0.75, 1e-15) && Near(os::SupersampleCoverage(left09, 0, 0, 4), 1.0, 1e-15) && Near(os::SupersampleCoverage(left1, 0, 0, 4), 1.0, 1e-15) && os::SupersampleCoverage(none, 0, 0, 4) == 0.0, "x < 0.5 gives 1/2, x < 0.8 gives 3/4, x < 1 gives 1 and nothing gives 0 at n = 4");
  Chk(Near(os::SupersampleCoverage(left03, 0, 0, 4), os::SupersampleCoverage([](double x, double y) { return x < 0.3 && y > -5.0; }, 0, 0, 4), 1e-15) && Near(os::SupersampleCoverage([](double x, double y) { return x < 3.3 && y > 0.0; }, 3, 2, 4), 0.25, 1e-15) && Near(os::SupersampleCoverage([](double, double y) { return y < 2.5; }, 3, 2, 4), 0.5, 1e-15), "the edge value does not depend on the other coordinate and a pixel (3, 2) uses its own area");
  const F all = [](double, double) { return true; };
  bool fullEmpty = true;
  for (int n : {1, 2, 3, 5, 8}) fullEmpty = fullEmpty && os::SupersampleCoverage(all, 4, 7, n) == 1.0 && os::SupersampleCoverage(none, 4, 7, n) == 0.0;
  Chk(fullEmpty, "a pixel completely inside gives 1 and one completely outside 0 at any n");
  Chk(os::SupersampleCoverage(left03, 0, 0, 0) == os::SupersampleCoverage(left03, 0, 0, 1) && os::SupersampleCoverage(left03, 0, 0, -9) == 0.0 && os::SupersampleCoverage(left09, 0, 0, 0) == 1.0, "n below 1 counts as 1 (centre sample only)");
  const F disk = [](double x, double y) { return (x - 0.5) * (x - 0.5) + (y - 0.5) * (y - 0.5) < 0.16; };
  const double area = 3.14159265358979323846 * 0.16;
  Chk(Near(os::SupersampleCoverage(disk, 0, 0, 32), area, 0.01) && Near(os::SupersampleCoverage(disk, 0, 0, 64), area, 0.003) && Near(os::SupersampleCoverage(disk, 0, 0, 1), 1.0, 0.0), "a disk of radius 0.4 covers pi 0.16 = 0.50265 of the pixel: within 0.01 at n = 32 and within 0.003 at n = 64; one sample gives 1");
  const F diag = [](double x, double y) { return x + y < 0.9; };
  Chk(Near(os::SupersampleCoverage(diag, 0, 0, 4), 6.0 / 16.0, 1e-15), "the diagonal edge x + y < 0.9 at n = 4 gives 6/16 (six of the 16 sample sums are below 0.9)");
  const F half15 = [](double x, double) { return x < 1.5; };
  const std::vector<double> img = os::SupersampleImage(half15, 3, 2, 2);
  Chk(img.size() == 6 && Near(img[0], 1.0, 1e-15) && Near(img[1], 0.5, 1e-15) && Near(img[2], 0.0, 1e-15) && Near(img[3], 1.0, 1e-15) && Near(img[4], 0.5, 1e-15) && Near(img[5], 0.0, 1e-15), "the image of x < 1.5 on 3 x 2 pixels at n = 2 is 1 1/2 0 in both rows (row-major)");
  const F row1 = [](double, double y) { return y < 1.5; };
  const std::vector<double> img2 = os::SupersampleImage(row1, 2, 3, 2);
  Chk(img2.size() == 6 && Near(img2[0], 1.0, 1e-15) && Near(img2[1], 1.0, 1e-15) && Near(img2[2], 0.5, 1e-15) && Near(img2[3], 0.5, 1e-15) && Near(img2[4], 0.0, 1e-15) && Near(img2[5], 0.0, 1e-15), "y < 1.5 on 2 x 3 pixels at n = 2: rows 1, 1/2, 0 (the first row is the top)");
  Chk(os::SupersampleImage(all, 0, 3, 2).empty() && os::SupersampleImage(all, 3, 0, 2).empty() && os::SupersampleImage(all, -2, 3, 2).empty() && os::SupersampleImage(all, 3, -2, 2).empty() && os::SupersampleImage(all, 1, 1, 2).size() == 1, "a size below 1 gives an empty image");
  bool hard = true, soft = false;
  for (double v : os::SupersampleImage(half15, 3, 2, 1)) hard = hard && (v == 0.0 || v == 1.0);
  for (double v : os::SupersampleImage(half15, 3, 2, 4)) soft = soft || (v > 0.0 && v < 1.0);
  Chk(hard && soft, "negative control: one sample per pixel gives only 0 and 1, 4 x 4 samples give an edge pixel in between");
}
