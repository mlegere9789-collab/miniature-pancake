// SQ24 outscape: procedural texture and colour tests for the Register rows D8-RHINO-CENSUS-0503 (checker), -0502 (blend by a factor), -0511 (multiply), D8-REVIT-CENSUS-1735 (gradient
// colour range with a slider) and D8-REVIT-CENSUS-1730 (hue of a colour). Functions under test: dino8/kernel/outscape_sq24_tex.h (CheckerColour, BlendColours, MultiplyColours,
// ColourRangeAt, ColourHueDegrees). Oracles: the cell parity i + j worked per cell, the linear interpolation worked per channel, the product of channels, the hexcone definition of hue
// (A. R. Smith 1978: sectors of 60 degrees from red 0 through yellow, green, cyan, blue, magenta).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq24_tex.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Rgb3;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool Is(const Rgb3& c, double r, double g, double b, double tol = 1e-12) { return Near(c.r, r, tol) && Near(c.g, g, tol) && Near(c.b, b, tol); }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

}  // namespace

// CENSUS-0503 (checker). Clauses (colours a = red (1, 0, 0), b = blue (0, 0, 1)): with 4 x 3 cells the cell (i, j) shows a when i + j is even and b when it is odd, tested at the 12 cell
// centres ((i + 1/2) / 4, (j + 1/2) / 3); the checkerboard continues over the whole plane: the same colours at u + 1, v - 2 and at u - 3, v + 4 (shifts by an even number of cells: 4 and 6, 12 and 12), while with the odd
// count 3 in v a shift of v by 1 (3 cells) swaps the colours; in a row of 8 samples across 4 cells (two per cell) the colours run
// a a b b a a b b and down a column of 6 samples across 3 cells a a b b a a for the first cell column, so neighbours across a cell edge differ and a cell's diagonal neighbours match
// (cells (0, 0), (1, 1) and (2, 2) are all a); in a 4 x 4 pattern 8 of the 16 cells are a and 8 are b; a cell includes its lower edge and excludes its upper edge (u = 0.25 is already the second cell,
// 0.25 - 1e-9 still the first); negative coordinates continue the pattern (u = -0.1 with 4 cells is the last cell: b; v = -0.1 likewise); a cell count of 0 or below counts as 1 (one colour a over 0 <= u, v < 1);
// swapping the two colours swaps the result everywhere (negative control: the pattern is not constant).
D8_EXTRA_TEST(Sq24OutscapeCheckerAlternatesTwoColoursByCellParity) {
  const Rgb3 a{1.0, 0.0, 0.0}, b{0.0, 0.0, 1.0};
  bool centres = true, periodic = true, swapped = true;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 4; ++i) {
      const double u = (i + 0.5) / 4.0, v = (j + 0.5) / 3.0;
      const bool even = (i + j) % 2 == 0;
      const Rgb3 c = os::CheckerColour(u, v, 4, 3, a, b);
      centres = centres && (even ? Is(c, 1, 0, 0, 0) : Is(c, 0, 0, 1, 0));
      const Rgb3 p1 = os::CheckerColour(u + 1.0, v - 2.0, 4, 3, a, b), p2 = os::CheckerColour(u - 3.0, v + 4.0, 4, 3, a, b), p3 = os::CheckerColour(u, v + 1.0, 4, 3, a, b);
      periodic = periodic && Is(p1, c.r, c.g, c.b, 0) && Is(p2, c.r, c.g, c.b, 0) && !Is(p3, c.r, c.g, c.b, 0.5);
      const Rgb3 sw = os::CheckerColour(u, v, 4, 3, b, a);
      swapped = swapped && (even ? Is(sw, 0, 0, 1, 0) : Is(sw, 1, 0, 0, 0));
    }
  Chk(centres, "the 12 cell centres of a 4 x 3 checker show a when i + j is even, b when odd");
  Chk(periodic, "the checkerboard continues over whole units (even cell shifts keep the colour, an odd shift of 3 cells swaps it)");
  Chk(swapped, "negative control: with the colours swapped every cell swaps");
  bool row = true;
  const bool rowA[8] = {true, true, false, false, true, true, false, false};
  for (int k = 0; k < 8; ++k) row = row && (rowA[k] ? Is(os::CheckerColour((k + 0.5) / 8.0, 0.1, 4, 3, a, b), 1, 0, 0, 0) : Is(os::CheckerColour((k + 0.5) / 8.0, 0.1, 4, 3, a, b), 0, 0, 1, 0));
  Chk(row, "along a row of 8 samples (two per cell) the colours run a a b b a a b b");
  bool col = true;
  const bool colA[6] = {true, true, false, false, true, true};
  for (int k = 0; k < 6; ++k) col = col && (colA[k] ? Is(os::CheckerColour(0.1, (k + 0.5) / 6.0, 4, 3, a, b), 1, 0, 0, 0) : Is(os::CheckerColour(0.1, (k + 0.5) / 6.0, 4, 3, a, b), 0, 0, 1, 0));
  Chk(col, "down a column of 6 samples (two per cell) the colours run a a b b a a");
  Chk(Is(os::CheckerColour(0.125, 0.125, 4, 4, a, b), 1, 0, 0, 0) && Is(os::CheckerColour(0.375, 0.375, 4, 4, a, b), 1, 0, 0, 0) && Is(os::CheckerColour(0.625, 0.625, 4, 4, a, b), 1, 0, 0, 0) && Is(os::CheckerColour(0.375, 0.125, 4, 4, a, b), 0, 0, 1, 0) && Is(os::CheckerColour(0.125, 0.375, 4, 4, a, b), 0, 0, 1, 0), "diagonal neighbours match (cells (0, 0), (1, 1), (2, 2) are a) and edge neighbours differ ((1, 0) and (0, 1) are b)");
  int na = 0, nb = 0;
  for (int j = 0; j < 4; ++j)
    for (int i = 0; i < 4; ++i) (Is(os::CheckerColour((i + 0.5) / 4.0, (j + 0.5) / 4.0, 4, 4, a, b), 1, 0, 0, 0) ? na : nb)++;
  Chk(na == 8 && nb == 8, "a 4 x 4 checker has 8 cells of each colour");
  Chk(Is(os::CheckerColour(0.25, 0.1, 4, 4, a, b), 0, 0, 1, 0) && Is(os::CheckerColour(0.25 - 1e-9, 0.1, 4, 4, a, b), 1, 0, 0, 0), "a cell includes its lower edge: u = 0.25 is the second cell, 0.25 - 1e-9 the first");
  Chk(Is(os::CheckerColour(0.1, 0.5, 4, 2, a, b), 0, 0, 1, 0) && Is(os::CheckerColour(0.1, 0.5 - 1e-9, 4, 2, a, b), 1, 0, 0, 0), "the same along v with 2 cells: v = 0.5 is the second row");
  Chk(Is(os::CheckerColour(-0.1, 0.1, 4, 4, a, b), 0, 0, 1, 0) && Is(os::CheckerColour(0.1, -0.1, 4, 4, a, b), 0, 0, 1, 0) && Is(os::CheckerColour(-0.1, -0.1, 4, 4, a, b), 1, 0, 0, 0), "negative coordinates continue the pattern (u = -0.1 is the last cell: b; both negative: a)");
  Chk(Is(os::CheckerColour(0.3, 0.7, 0, 0, a, b), 1, 0, 0, 0) && Is(os::CheckerColour(0.9, 0.2, -3, 0, a, b), 1, 0, 0, 0), "a cell count of 0 or below counts as one cell");
  Chk(Is(os::CheckerColour(1.3, 0.2, 0, 1, a, b), 0, 0, 1, 0) && Is(os::CheckerColour(0.1, 1.3, 1, 0, a, b), 0, 0, 1, 0) && Is(os::CheckerColour(0.1, 1.3, 1, -2, a, b), 0, 0, 1, 0) && Is(os::CheckerColour(1.3, 1.3, 0, 0, a, b), 1, 0, 0, 0), "one cell per unit alternates every whole unit: u = 1.3 or v = 1.3 is the next cell, b, and both is a again");
}

// CENSUS-0502 (blend). Clauses (a = (0.2, 0.4, 0.8), b = (0.6, 0, 0.4)): factor 0 gives a and 1 gives b; 0.25 gives (0.3, 0.3, 0.7); 0.5 gives (0.4, 0.2, 0.6); a factor below 0 counts as 0 and above 1 as 1 (-1,
// 2, -infinity, +infinity); a factor that is not a number counts as 0; swapping the textures turns the factor into 1 - f (blend(b, a, 0.25) = blend(a, b, 0.75)); equal textures give that texture for
// every factor; the result is linear in the factor (equal steps of 0.1 give equal colour steps); every channel is mixed on its own (a pure red a and a pure green b at 0.3 give (0.7, 0.3, 0)).
D8_EXTRA_TEST(Sq24OutscapeBlendMixesTwoColoursByAFactor) {
  const Rgb3 a{0.2, 0.4, 0.8}, b{0.6, 0.0, 0.4};
  Chk(Is(os::BlendColours(a, b, 0.0), 0.2, 0.4, 0.8) && Is(os::BlendColours(a, b, 1.0), 0.6, 0.0, 0.4), "factor 0 gives the first texture and 1 the second");
  Chk(Is(os::BlendColours(a, b, 0.25), 0.3, 0.3, 0.7) && Is(os::BlendColours(a, b, 0.5), 0.4, 0.2, 0.6), "factor 0.25 gives (0.3, 0.3, 0.7) and 0.5 gives (0.4, 0.2, 0.6)");
  const double inf = std::numeric_limits<double>::infinity();
  Chk(Is(os::BlendColours(a, b, -1.0), 0.2, 0.4, 0.8) && Is(os::BlendColours(a, b, 2.0), 0.6, 0.0, 0.4) && Is(os::BlendColours(a, b, -inf), 0.2, 0.4, 0.8) && Is(os::BlendColours(a, b, inf), 0.6, 0.0, 0.4), "a factor below 0 counts as 0 and above 1 as 1");
  Chk(Is(os::BlendColours(a, b, std::nan("")), 0.2, 0.4, 0.8), "a factor that is not a number counts as 0");
  const Rgb3 s1 = os::BlendColours(b, a, 0.25), s2 = os::BlendColours(a, b, 0.75);
  Chk(Is(s1, s2.r, s2.g, s2.b) && Is(s1, 0.5, 0.1, 0.5), "swapping the textures turns the factor into 1 - f");
  bool same = true, lin = true;
  for (double f : {0.0, 0.3, 0.7, 1.0}) same = same && Is(os::BlendColours(a, a, f), 0.2, 0.4, 0.8);
  Chk(same, "equal textures give that texture for every factor");
  const Rgb3 c0 = os::BlendColours(a, b, 0.0);
  for (int k = 1; k <= 10; ++k) {
    const Rgb3 c = os::BlendColours(a, b, 0.1 * k);
    lin = lin && Near(c.r, c0.r + 0.04 * k, 1e-12) && Near(c.g, c0.g - 0.04 * k, 1e-12) && Near(c.b, c0.b - 0.04 * k, 1e-12);
  }
  Chk(lin, "the result is linear in the factor (steps of 0.1 move red by +0.04, green by -0.04 and blue by -0.04)");
  Chk(Is(os::BlendColours(Rgb3{1, 0, 0}, Rgb3{0, 1, 0}, 0.3), 0.7, 0.3, 0.0), "every channel is mixed on its own: red over green at 0.3 gives (0.7, 0.3, 0)");
  Chk(!Is(os::BlendColours(a, b, 0.25), 0.4, 0.2, 0.6, 1e-3), "negative control: the quarter blend is not the half blend");
}

// CENSUS-0511 (multiply). Clauses: (0.5, 0.8, 1) times (0.4, 0.25, 0.3) is (0.2, 0.2, 0.3); white (1, 1, 1) leaves a texture as it is (both orders); black gives black; the product is commutative;
// every channel on its own (red (1, 0, 0) times green (0, 1, 0) is black, and (1, 0.5, 0) times (0.5, 1, 1) is (0.5, 0.5, 0)); values above 1 are not clamped ((2, 3, 4) times (0.5, 0.5, 0.5) is
// (1, 1.5, 2)); for inputs in 0..1 the product is never above either input (darkens), shown on a 5 x 5 x 5 grid of grey and colour pairs.
D8_EXTRA_TEST(Sq24OutscapeMultiplyGivesTheChannelProduct) {
  Chk(Is(os::MultiplyColours(Rgb3{0.5, 0.8, 1.0}, Rgb3{0.4, 0.25, 0.3}), 0.2, 0.2, 0.3), "(0.5, 0.8, 1) x (0.4, 0.25, 0.3) = (0.2, 0.2, 0.3)");
  const Rgb3 t{0.3, 0.6, 0.9}, white{1, 1, 1}, black{0, 0, 0};
  Chk(Is(os::MultiplyColours(t, white), 0.3, 0.6, 0.9) && Is(os::MultiplyColours(white, t), 0.3, 0.6, 0.9), "white leaves a texture as it is, in both orders");
  Chk(Is(os::MultiplyColours(t, black), 0, 0, 0) && Is(os::MultiplyColours(black, t), 0, 0, 0), "black gives black");
  const Rgb3 u{0.9, 0.2, 0.5}, ab = os::MultiplyColours(t, u), ba = os::MultiplyColours(u, t);
  Chk(Is(ab, ba.r, ba.g, ba.b, 0) && Is(ab, 0.27, 0.12, 0.45), "the product is commutative: (0.27, 0.12, 0.45)");
  Chk(Is(os::MultiplyColours(Rgb3{1, 0, 0}, Rgb3{0, 1, 0}), 0, 0, 0) && Is(os::MultiplyColours(Rgb3{1, 0.5, 0}, Rgb3{0.5, 1, 1}), 0.5, 0.5, 0.0), "every channel is multiplied on its own");
  Chk(Is(os::MultiplyColours(Rgb3{2, 3, 4}, Rgb3{0.5, 0.5, 0.5}), 1.0, 1.5, 2.0), "values above 1 are not clamped");
  bool dark = true;
  for (int i = 0; i < 5; ++i)
    for (int j = 0; j < 5; ++j)
      for (int k = 0; k < 5; ++k) {
        const Rgb3 p{i / 4.0, j / 4.0, k / 4.0}, q{k / 4.0, i / 4.0, (j + 1) / 5.0};
        const Rgb3 m = os::MultiplyColours(p, q);
        dark = dark && m.r <= p.r + 1e-15 && m.r <= q.r + 1e-15 && m.g <= p.g + 1e-15 && m.g <= q.g + 1e-15 && m.b <= p.b + 1e-15 && m.b <= q.b + 1e-15;
      }
  Chk(dark, "for inputs in 0..1 the product is never above either input");
  Chk(!Is(os::MultiplyColours(Rgb3{0.5, 0.5, 0.5}, Rgb3{0.5, 0.5, 0.5}), 0.5, 0.5, 0.5, 1e-3), "negative control: grey times grey is darker than grey");
}

// CENSUS-1735 (colour range). Clauses (stops red at 0, green at 0.5, blue at 1): the slider 0 gives red, 0.5 green, 1 blue; 0.25 gives (0.5, 0.5, 0) and 0.75 gives (0, 0.5, 0.5), 0.1 gives (0.8, 0.2, 0);
// below the first stop (-0.5) the first colour and above the last stop (1.5) the last; a slider that is not a number reads the first stop, an infinite one the end it points to; two stops at one position make a hard edge (0.5 gives the first colour, 0.5 + 1e-9 the second); uneven stops (black at 0.2, white at 0.6): 0.4 gives mid grey,
// 0.1 black, 0.9 white, 0.3 and 0.5 the quarter and three quarter greys (0.25, 0.75); a single stop gives its colour for every slider; no stop gives black; a stop is reached exactly at its position
// (stop at 0.3 colour (0.2, 0.4, 0.6) among others); the colour is a continuous function of the slider (steps of 1e-4 move every channel by less than 5e-4).
D8_EXTRA_TEST(Sq24OutscapeColourRangeReadsAGradientWithASlider) {
  const std::vector<os::RangeStop> rgb = {{0.0, Rgb3{1, 0, 0}}, {0.5, Rgb3{0, 1, 0}}, {1.0, Rgb3{0, 0, 1}}};
  Chk(Is(os::ColourRangeAt(rgb, 0.0), 1, 0, 0) && Is(os::ColourRangeAt(rgb, 0.5), 0, 1, 0) && Is(os::ColourRangeAt(rgb, 1.0), 0, 0, 1), "the slider at the stops gives the stop colours");
  Chk(Is(os::ColourRangeAt(rgb, 0.25), 0.5, 0.5, 0) && Is(os::ColourRangeAt(rgb, 0.75), 0, 0.5, 0.5) && Is(os::ColourRangeAt(rgb, 0.1), 0.8, 0.2, 0), "between the stops the colours are interpolated linearly");
  Chk(Is(os::ColourRangeAt(rgb, -0.5), 1, 0, 0) && Is(os::ColourRangeAt(rgb, 1.5), 0, 0, 1), "outside the range the end colours are held");
  Chk(Is(os::ColourRangeAt(rgb, std::nan("")), 1, 0, 0), "a slider that is not a number reads the first stop");
  const double inf = std::numeric_limits<double>::infinity();
  Chk(Is(os::ColourRangeAt(rgb, inf), 0, 0, 1) && Is(os::ColourRangeAt(rgb, -inf), 1, 0, 0), "an infinite slider reads the end it points to");
  const std::vector<os::RangeStop> edge = {{0.0, Rgb3{1, 0, 0}}, {0.5, Rgb3{0, 1, 0}}, {0.5, Rgb3{0, 0, 1}}, {1.0, Rgb3{1, 1, 1}}};
  Chk(Is(os::ColourRangeAt(edge, 0.5), 0, 1, 0) && Is(os::ColourRangeAt(edge, 0.5 + 1e-9), 0, 0, 1, 1e-6) && Is(os::ColourRangeAt(edge, 0.25), 0.5, 0.5, 0) && Is(os::ColourRangeAt(edge, 0.75), 0.5, 0.5, 1), "two stops at one position make a hard edge: green at 0.5, blue just above, white at the end");
  const std::vector<os::RangeStop> bw = {{0.2, Rgb3{0, 0, 0}}, {0.6, Rgb3{1, 1, 1}}};
  Chk(Is(os::ColourRangeAt(bw, 0.4), 0.5, 0.5, 0.5) && Is(os::ColourRangeAt(bw, 0.1), 0, 0, 0) && Is(os::ColourRangeAt(bw, 0.9), 1, 1, 1) && Is(os::ColourRangeAt(bw, 0.3), 0.25, 0.25, 0.25) && Is(os::ColourRangeAt(bw, 0.5), 0.75, 0.75, 0.75), "uneven stops: the span 0.2 to 0.6 runs black to white");
  Chk(Is(os::ColourRangeAt({{0.5, Rgb3{0.3, 0.2, 0.1}}}, 0.0), 0.3, 0.2, 0.1) && Is(os::ColourRangeAt({{0.5, Rgb3{0.3, 0.2, 0.1}}}, 0.9), 0.3, 0.2, 0.1), "a single stop gives its colour for every slider");
  Chk(Is(os::ColourRangeAt({}, 0.5), 0, 0, 0), "no stop gives black");
  const std::vector<os::RangeStop> four = {{0.0, Rgb3{0, 0, 0}}, {0.3, Rgb3{0.2, 0.4, 0.6}}, {0.6, Rgb3{1, 1, 1}}, {1.0, Rgb3{0.5, 0.5, 0.5}}};
  Chk(Is(os::ColourRangeAt(four, 0.3), 0.2, 0.4, 0.6) && Is(os::ColourRangeAt(four, 0.6), 1, 1, 1) && Is(os::ColourRangeAt(four, 0.8), 0.75, 0.75, 0.75) && Is(os::ColourRangeAt(four, 0.45), 0.6, 0.7, 0.8), "a stop is reached exactly at its position and the segments are read in order: 0.45 is half way from (0.2, 0.4, 0.6) to white");
  bool cont = true;
  Rgb3 prev = os::ColourRangeAt(four, 0.0);
  for (int k = 1; k <= 10000; ++k) {
    const Rgb3 c = os::ColourRangeAt(four, k * 1e-4);
    cont = cont && Near(c.r, prev.r, 5e-4) && Near(c.g, prev.g, 5e-4) && Near(c.b, prev.b, 5e-4);
    prev = c;
  }
  Chk(cont, "the colour is continuous in the slider");
  Chk(!Is(os::ColourRangeAt(rgb, 0.25), 1, 0, 0, 1e-3) && !Is(os::ColourRangeAt(rgb, 0.25), 0, 1, 0, 1e-3), "negative control: a quarter of the way is neither end colour");
}

// CENSUS-1730 (hue). Clauses (hue in degrees, hexcone definition): red (1, 0, 0) 0, yellow (1, 1, 0) 60, green (0, 1, 0) 120, cyan (0, 1, 1) 180, blue (0, 0, 1) 240, magenta (1, 0, 1) 300; the half steps
// (1, 0.5, 0) 30, (0.5, 1, 0) 90, (0, 1, 0.5) 150, (0, 0.5, 1) 210, (0.5, 0, 1) 270, (1, 0, 0.5) 330; a grey has the hue 0 (black, (0.4, 0.4, 0.4), white); the hue does not change with the brightness scale
// ((0.5, 0.25, 0) is 30 like (1, 0.5, 0)) nor when the same amount is added to every channel ((0.7, 0.45, 0.2) is 30 as well); the hue is below 360 (the colour (1, 0, 0.001) has 359.94) and at least 0; a general colour
// (0.2, 0.6, 0.4) has the hue 60 (2 + (0.4 - 0.2) / 0.4) = 150 (worked from the sector formula) and eight colours with spreads other than 1 in every sector have the hues listed in the test; two colours that differ in hue differ in the result (negative control).
D8_EXTRA_TEST(Sq24OutscapeHueOfAColourFollowsTheHexcone) {
  const struct { Rgb3 c; double h; } cases[] = {{{1, 0, 0}, 0}, {{1, 1, 0}, 60}, {{0, 1, 0}, 120}, {{0, 1, 1}, 180}, {{0, 0, 1}, 240}, {{1, 0, 1}, 300},
                                               {{1, 0.5, 0}, 30}, {{0.5, 1, 0}, 90}, {{0, 1, 0.5}, 150}, {{0, 0.5, 1}, 210}, {{0.5, 0, 1}, 270}, {{1, 0, 0.5}, 330}};
  bool all = true;
  for (const auto& k : cases) all = all && Near(os::ColourHueDegrees(k.c), k.h, 1e-9);
  Chk(all, "the six primaries and secondaries and the six half steps have the hues 0, 60, ..., 330 and 30, 90, ..., 330");
  Chk(os::ColourHueDegrees(Rgb3{0, 0, 0}) == 0.0 && os::ColourHueDegrees(Rgb3{0.4, 0.4, 0.4}) == 0.0 && os::ColourHueDegrees(Rgb3{1, 1, 1}) == 0.0, "greys have the hue 0");
  Chk(Near(os::ColourHueDegrees(Rgb3{0.5, 0.25, 0.0}), 30.0, 1e-9) && Near(os::ColourHueDegrees(Rgb3{0.7, 0.45, 0.2}), 30.0, 1e-9), "the hue does not change with brightness scale or when the same amount is added to every channel");
  {  // general colours with a spread other than 1 in each sector: (max, mid, min) by hand
    const struct { Rgb3 c; double h; } gen[] = {{{0.8, 0.4, 0.2}, 20.0}, {{0.8, 0.2, 0.4}, 340.0}, {{0.4, 0.8, 0.2}, 100.0}, {{0.2, 0.8, 0.5}, 150.0}, {{0.1, 0.3, 0.5}, 210.0}, {{0.5, 0.1, 0.3}, 330.0}, {{0.3, 0.1, 0.5}, 270.0}, {{0.4, 0.2, 0.8}, 260.0}};
    bool g = true;
    for (const auto& k : gen) g = g && Near(os::ColourHueDegrees(k.c), k.h, 1e-9);
    Chk(g, "general colours: (0.8, 0.4, 0.2) 20, (0.8, 0.2, 0.4) 340, (0.4, 0.8, 0.2) 100, (0.2, 0.8, 0.5) 150, (0.1, 0.3, 0.5) 210, (0.5, 0.1, 0.3) 330, (0.3, 0.1, 0.5) 270, (0.4, 0.2, 0.8) 260");
  }
  const double h = os::ColourHueDegrees(Rgb3{1.0, 0.0, 0.001});
  Chk(h >= 0.0 && h < 360.0 && Near(h, 360.0 - 0.06, 1e-3), "the hue of (1, 0, 0.001) is 359.94, below 360");
  Chk(Near(os::ColourHueDegrees(Rgb3{0.2, 0.6, 0.4}), 150.0, 1e-9), "(0.2, 0.6, 0.4) has the hue 60 (2 + 0.2 / 0.4) = 150");
  Chk(!Near(os::ColourHueDegrees(Rgb3{1, 0.5, 0}), os::ColourHueDegrees(Rgb3{0.5, 1, 0}), 1.0), "negative control: orange and chartreuse have different hues");
  bool inRange = true;
  for (int i = 0; i <= 4; ++i)
    for (int j = 0; j <= 4; ++j)
      for (int k = 0; k <= 4; ++k) {
        const double hh = os::ColourHueDegrees(Rgb3{i / 4.0, j / 4.0, k / 4.0});
        inRange = inRange && hh >= 0.0 && hh < 360.0;
      }
  Chk(inRange, "every colour of a 5 x 5 x 5 grid has a hue in [0, 360)");
}
