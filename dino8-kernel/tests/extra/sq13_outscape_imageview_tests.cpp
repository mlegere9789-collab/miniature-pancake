// SQ13 outscape: image viewer maths (dino8/kernel/outscape_imageview.h).
//
//  D8-BLENDER-CENSUS-2046 Image Filter Modes (narrowed): Closest reads the texel that contains the position (a position
//    on a texel edge reads the texel to its right / below), Linear is bilinear between the four texel centres around the
//    position, Cubic is the 4 x 4 cubic convolution (Catmull-Rom) of the texel centres around it; positions outside the
//    plane read the nearest edge texel; Linear reproduces a plane a + b x + c y + d x y exactly inside, Cubic reproduces
//    x^2 + y^2 exactly inside and passes through every texel value, and Cubic overshoots beside a sharp edge where Linear
//    does not.
//  D8-BLENDER-CENSUS-2055 Image Editor Display Channels (narrowed): Color & Alpha shows rgb * a + background * (1 - a),
//    Color shows rgb ignoring alpha, and Alpha, Red, Green, Blue show that one channel as grey.
//
// Oracles: hand arithmetic on small planes; the cubic values are from a separate Python implementation of the cubic
// convolution kernel in its piecewise form (1D, then separable), e.g. the row [0 0 1 1] sampled at u = 1, 1.5, 2, 2.5, 3
// gives -0.0625, 0, 0.5, 1, 1.0625; polynomial reproduction is an analytic property checked at interior points.
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_imageview.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using F = os::ImageFilter;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const char* what) { d8test::Check(ok, what); }

}  // namespace

D8_EXTRA_TEST(Sq13OutscapeClosestReadsTheTexelThatContainsThePosition) {
  const std::vector<double> p = {1, 2, 3, 4, 5, 6};  // 3 x 2: row 0 = 1 2 3, row 1 = 4 5 6
  Chk(os::SamplePlane(p, 3, 2, 0.1, 0.1, F::Closest) == 1.0 && os::SamplePlane(p, 3, 2, 0.999, 0.5, F::Closest) == 1.0, "inside the first texel");
  Chk(os::SamplePlane(p, 3, 2, 1.0, 0.5, F::Closest) == 2.0 && os::SamplePlane(p, 3, 2, 2.0, 0.5, F::Closest) == 3.0, "a position on a vertical texel edge reads the texel to the right");
  Chk(os::SamplePlane(p, 3, 2, 0.5, 1.0, F::Closest) == 4.0 && os::SamplePlane(p, 3, 2, 1.5, 0.999, F::Closest) == 2.0, "a position on a horizontal edge reads the texel below");
  Chk(os::SamplePlane(p, 3, 2, 2.9, 1.9, F::Closest) == 6.0 && os::SamplePlane(p, 3, 2, 1.5, 1.5, F::Closest) == 5.0, "other texels");
  Chk(os::SamplePlane(p, 3, 2, -5.0, 0.3, F::Closest) == 1.0 && os::SamplePlane(p, 3, 2, 7.0, 9.0, F::Closest) == 6.0 && os::SamplePlane(p, 3, 2, 1.5, -2.0, F::Closest) == 2.0,
      "outside the plane the nearest edge texel is read");
  Chk(os::SamplePlane(p, 3, 2, 1.0, 0.5, F::Closest) != os::SamplePlane(p, 3, 2, 1.0, 0.5, F::Linear), "closest and linear differ on a texel edge (2 against 1.5)");
  Chk(os::SamplePlane({}, 0, 0, 0.5, 0.5, F::Closest) == 0.0 && os::SamplePlane(p, 0, 2, 0.5, 0.5, F::Linear) == 0.0, "an empty plane reads 0");
}

D8_EXTRA_TEST(Sq13OutscapeLinearIsBilinearBetweenTexelCentres) {
  const std::vector<double> p = {1, 2, 3, 4, 5, 6};  // 3 x 2
  Chk(Near(os::SamplePlane(p, 3, 2, 0.5, 0.5, F::Linear), 1.0) && Near(os::SamplePlane(p, 3, 2, 1.5, 0.5, F::Linear), 2.0) && Near(os::SamplePlane(p, 3, 2, 2.5, 1.5, F::Linear), 6.0), "at a texel centre the texel value");
  Chk(Near(os::SamplePlane(p, 3, 2, 1.0, 0.5, F::Linear), 1.5) && Near(os::SamplePlane(p, 3, 2, 1.5, 1.0, F::Linear), 3.5), "half way between two centres: the mean (1.5, 3.5)");
  Chk(Near(os::SamplePlane(p, 3, 2, 1.0, 1.0, F::Linear), 3.0), "the middle of four centres is their mean (1 2 4 5 -> 3)");
  Chk(Near(os::SamplePlane(p, 3, 2, 0.75, 0.5, F::Linear), 1.25) && Near(os::SamplePlane(p, 3, 2, 0.5, 0.75, F::Linear), 1.75), "a quarter of the way: 1.25 and 1.75");
  const std::vector<double> q = {0, 1, 2, 7};  // 2 x 2 with an xy term
  Chk(Near(os::SamplePlane(q, 2, 2, 1.0, 1.0, F::Linear), 2.5) && Near(os::SamplePlane(q, 2, 2, 1.25, 1.0, F::Linear), 3.25), "bilinear mix of [[0,1],[2,7]]: 2.5 in the middle and 3.25 at x = 1.25");
  Chk(Near(os::SamplePlane(p, 3, 2, 0.0, 0.5, F::Linear), 1.0) && Near(os::SamplePlane(p, 3, 2, 3.0, 0.5, F::Linear), 3.0) && Near(os::SamplePlane(p, 3, 2, 1.5, 0.0, F::Linear), 2.0) && Near(os::SamplePlane(p, 3, 2, 1.5, 2.0, F::Linear), 5.0),
      "beyond the outer centres the edge texel is held");
  // A plane a + b i + c j + d i j (texel values) is reproduced at interior positions: value(u, v) = f(u - 0.5, v - 0.5).
  std::vector<double> r(5 * 4);
  for (int j = 0; j < 4; ++j)
    for (int i = 0; i < 5; ++i) r[static_cast<size_t>(j) * 5 + i] = 2.0 + 3.0 * i + 5.0 * j + 0.5 * i * j;
  bool ok = true;
  for (double u : {0.5, 1.2, 2.5, 3.9, 4.5})
    for (double v : {0.5, 0.9, 2.0, 3.5}) {
      const double x = u - 0.5, y = v - 0.5;
      if (!Near(os::SamplePlane(r, 5, 4, u, v, F::Linear), 2.0 + 3.0 * x + 5.0 * y + 0.5 * x * y, 1e-11)) ok = false;
    }
  Chk(ok, "a bilinear surface 2 + 3x + 5y + 0.5xy is reproduced at 20 interior positions");
}

D8_EXTRA_TEST(Sq13OutscapeCubicInterpolatesTheTexelsAndReproducesQuadratics) {
  const std::vector<double> step = {0, 0, 1, 1};  // 4 x 1, sampled on the row centre v = 0.5
  const double expect[][2] = {{1.0, -0.0625}, {1.5, 0.0}, {2.0, 0.5}, {2.5, 1.0}, {3.0, 1.0625}, {0.2, 0.0}, {3.9, 1.0}};
  for (const auto& e : expect) {
    Chk(Near(os::SamplePlane(step, 4, 1, e[0], 0.5, F::Cubic), e[1], 1e-12), "cubic across a step: -0.0625 / 0 / 0.5 / 1 / 1.0625 and the held edges");
  }
  Chk(os::SamplePlane(step, 4, 1, 1.0, 0.5, F::Cubic) < 0.0 && os::SamplePlane(step, 4, 1, 3.0, 0.5, F::Cubic) > 1.0, "cubic overshoots beside a sharp edge");
  Chk(Near(os::SamplePlane(step, 4, 1, 1.0, 0.5, F::Linear), 0.0) && Near(os::SamplePlane(step, 4, 1, 3.0, 0.5, F::Linear), 1.0), "linear does not overshoot there");
  // Interpolation: every texel centre returns the texel, on an irregular plane.
  const std::vector<double> irr = {3, -1, 4, 1, -5, 9, 2, 6, -5, 3, 5, 8};  // 4 x 3
  bool ok = true;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 4; ++i)
      if (!Near(os::SamplePlane(irr, 4, 3, i + 0.5, j + 0.5, F::Cubic), irr[static_cast<size_t>(j) * 4 + i], 1e-12)) ok = false;
  Chk(ok, "at all 12 texel centres the cubic returns the texel value");
  // Quadratic reproduction: f(i, j) = i^2 + j^2 on 8 x 8, value at (u, v) is (u - 0.5)^2 + (v - 0.5)^2 in the interior.
  std::vector<double> sq(64);
  for (int j = 0; j < 8; ++j)
    for (int i = 0; i < 8; ++i) sq[static_cast<size_t>(j) * 8 + i] = static_cast<double>(i * i + j * j);
  bool quad = true;
  for (double u : {2.5, 3.0, 3.25, 4.5, 5.0})
    for (double v : {2.5, 3.5, 4.0, 4.75}) {
      const double x = u - 0.5, y = v - 0.5;
      if (!Near(os::SamplePlane(sq, 8, 8, u, v, F::Cubic), x * x + y * y, 1e-10)) quad = false;
    }
  Chk(quad, "the quadratic x^2 + y^2 is reproduced at 20 interior positions");
  Chk(Near(os::SamplePlane(sq, 8, 8, 3.0, 4.5, F::Cubic), 22.25, 1e-10), "(3.0, 4.5): 2.5^2 + 4^2 = 22.25");
  Chk(!Near(os::SamplePlane(sq, 8, 8, 3.0, 4.5, F::Linear), 22.25, 1e-3), "linear is not exact on a quadratic (negative control)");
  // A 2D separable case with a value computed by a separate script: rows 0 0 1 1 / 0 0 1 1 / 0 0 1 1 give the 1D result.
  const std::vector<double> rows = {0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1};
  Chk(Near(os::SamplePlane(rows, 4, 3, 3.0, 1.5, F::Cubic), 1.0625, 1e-12) && Near(os::SamplePlane(rows, 4, 3, 3.0, 2.2, F::Cubic), 1.0625, 1e-12), "identical rows give the 1D cubic at any height inside");
  Chk(Near(os::SamplePlane(rows, 4, 3, 1.0, 0.1, F::Cubic), -0.0625, 1e-12), "and the held edge row above the first centre gives the same");
}

D8_EXTRA_TEST(Sq13OutscapeImageViewerShowsTheChosenChannel) {
  using C = os::DisplayChannel;
  const os::Rgba px{0.8, 0.4, 0.2, 0.5};
  const os::Rgb3 bg{0.2, 0.2, 0.2};
  auto near3 = [](const os::Rgb3& c, double r, double g, double b) { return Near(c.r, r) && Near(c.g, g) && Near(c.b, b); };
  Chk(near3(os::DisplayedPixel(px, C::ColorAndAlpha, bg), 0.5, 0.3, 0.2), "colour and alpha over grey 0.2: 0.5 / 0.3 / 0.2");
  Chk(near3(os::DisplayedPixel(px, C::ColorAndAlpha), 0.4, 0.2, 0.1), "colour and alpha over the default black background: half the colour");
  Chk(near3(os::DisplayedPixel(px, C::Color, bg), 0.8, 0.4, 0.2), "colour ignores the alpha");
  Chk(near3(os::DisplayedPixel(px, C::Alpha, bg), 0.5, 0.5, 0.5), "alpha as grey");
  Chk(near3(os::DisplayedPixel(px, C::Red, bg), 0.8, 0.8, 0.8) && near3(os::DisplayedPixel(px, C::Green, bg), 0.4, 0.4, 0.4) && near3(os::DisplayedPixel(px, C::Blue, bg), 0.2, 0.2, 0.2), "red, green and blue as grey");
  const os::Rgba opaque{0.8, 0.4, 0.2, 1.0}, clear{0.8, 0.4, 0.2, 0.0};
  Chk(near3(os::DisplayedPixel(opaque, C::ColorAndAlpha, bg), 0.8, 0.4, 0.2), "an opaque pixel hides the background");
  Chk(near3(os::DisplayedPixel(clear, C::ColorAndAlpha, bg), 0.2, 0.2, 0.2), "a clear pixel shows only the background");
  Chk(near3(os::DisplayedPixel(clear, C::Alpha, bg), 0.0, 0.0, 0.0) && near3(os::DisplayedPixel(clear, C::Color, bg), 0.8, 0.4, 0.2), "alpha view of a clear pixel is black; colour view still shows its colour");
}
