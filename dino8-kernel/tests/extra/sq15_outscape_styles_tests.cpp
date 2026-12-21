// SQ15 outscape: visual style tests for the Register rows D8-ENSCAPE-STYLES-0002 (white mode keeps the lighting), -0007 (strength blends realistic and style) and
// -0014 (depth view). Functions under test: dino8/kernel/outscape_styles.h.
// Oracles: the Lambertian reflection law L = a E / pi worked by hand for the irradiance 1000 (E / pi = 318.30989), the linear blend (1 - s) a + s b, and the linear
// map of distance to grey.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/outscape_styles.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

}  // namespace

// STYLES-0002. Clauses (irradiance 1000, so E / pi = 318.309886): in white mode every material gives the same pixel, the one matte white of albedo 0.8, 254.647909 in
// each channel, whatever the material (0.5 0.2 0.1, 0.05 0.9 0.4, black and white all alike); the realistic pixel of (0.5, 0.2, 0.1) is (159.154943, 63.661977, 31.830989)
// and differs; the lighting is kept: the white pixel is proportional to the irradiance (500 gives half, 2000 double) and is 0 in the dark, so the form and the light show
// and nothing glows by itself; the albedo the style gives is 0.8 for white while realistic keeps the material.
D8_EXTRA_TEST(Sq15OutscapeWhiteModeReplacesEveryMaterialAndKeepsTheLighting) {
  os::StyleSettings white;
  white.style = os::VisualStyle::White;
  const os::Rgb3 mats[] = {{0.5, 0.2, 0.1}, {0.05, 0.9, 0.4}, {0.0, 0.0, 0.0}, {1.0, 1.0, 1.0}, {0.3, 0.3, 0.9}};
  for (const os::Rgb3& m : mats) {
    const os::Rgb3 p = os::StyledPixel(white, m, 1000.0);
    Chk(Near(p.r, 254.64790895, 1e-6) && Near(p.g, 254.64790895, 1e-6) && Near(p.b, 254.64790895, 1e-6), "white mode gives the one matte white for material " + S(m.r) + " " + S(m.g) + " " + S(m.b));
    const os::Rgb3 a = os::StyleAlbedo(white, m);
    Chk(a.r == 0.8 && a.g == 0.8 && a.b == 0.8, "the white albedo is 0.8");
  }
  os::StyleSettings real;
  const os::Rgb3 r = os::StyledPixel(real, os::Rgb3{0.5, 0.2, 0.1}, 1000.0);
  Chk(Near(r.r, 159.15494309, 1e-6) && Near(r.g, 63.66197724, 1e-6) && Near(r.b, 31.83098862, 1e-6), "the realistic pixel of (0.5, 0.2, 0.1)");
  const os::Rgb3 ra = os::StyleAlbedo(real, os::Rgb3{0.5, 0.2, 0.1});
  Chk(ra.r == 0.5 && ra.g == 0.2 && ra.b == 0.1, "realistic keeps the material albedo");
  const os::Rgb3 w1 = os::StyledPixel(white, os::Rgb3{0.5, 0.2, 0.1}, 500.0), w2 = os::StyledPixel(white, os::Rgb3{0.5, 0.2, 0.1}, 2000.0), w0 = os::StyledPixel(white, os::Rgb3{0.5, 0.2, 0.1}, 0.0);
  Chk(Near(w1.r, 127.32395447, 1e-6) && Near(w2.g, 509.29581790, 1e-6), "the white pixel follows the irradiance");
  Chk(w0.r == 0.0 && w0.g == 0.0 && w0.b == 0.0, "no light, no pixel");
  Chk(Near(os::LambertRadiance(os::Rgb3{1.0, 0.5, 0.25}, 3.14159265358979323846).g, 0.5, 1e-12), "Lambert radiance is a E / pi");
  white.strength = 2.0;
  Chk(os::StyledPixel(white, os::Rgb3{0.5, 0.2, 0.1}, 1000.0).g == os::StyledPixel(os::StyleSettings{os::VisualStyle::White, {0.6, 0.55, 0.5}, 1.0}, os::Rgb3{0.5, 0.2, 0.1}, 1000.0).g, "a strength above 1 counts as 1");
  white.strength = std::nan("");
  Chk(os::StyledPixel(white, os::Rgb3{0.5, 0.2, 0.1}, 1000.0).g == r.g, "an unknown strength counts as 0 (realistic)");
  white.strength = 0.0;
  const os::Rgb3 m0 = os::StyledPixel(white, os::Rgb3{0.5, 0.2, 0.1}, 1000.0);
  Chk(m0.r == r.r && m0.g == r.g && m0.b == r.b, "white mode at strength 0 is the realistic image (the strength is a blend, 0 is realistic)");
  white.strength = 0.5;
  const os::Rgb3 mh = os::StyledPixel(white, os::Rgb3{0.5, 0.2, 0.1}, 1000.0);
  Chk(Near(mh.r, 0.5 * (159.15494309 + 254.64790895), 1e-6) && Near(mh.g, 0.5 * (63.66197724 + 254.64790895), 1e-6), "white mode at strength 0.5 is the mean of realistic and white, lit the same");
}

// STYLES-0007. Clauses (material (0.5, 0.2, 0.1), irradiance 1000, white style): strength 0 is the realistic pixel exactly; 1 is the full white pixel; 0.25 gives 0.75 realistic
// plus 0.25 white (183.028 for red: 159.154943 * 0.75 + 254.647909 * 0.25 = 183.0282; 0.75 gives 230.7746, 0.5 gives 206.9014); the pixel moves steadily from realistic to the
// style as the strength grows; strength beyond 0..1 is limited (2 counts as 1, -1 as 0) and an unknown strength as 0; the same holds for the clay style with its base colour
// (0.6, 0.55, 0.5): strength 1 gives the clay pixel (190.985932, 175.070437, 159.154943 with E / pi 318.309886), strength 0.5 the mean of that and the realistic pixel.
D8_EXTRA_TEST(Sq15OutscapeStyleStrengthBlendsFromRealisticToTheStyle) {
  const os::Rgb3 mat{0.5, 0.2, 0.1};
  const os::Rgb3 real = os::StyledPixel(os::StyleSettings{}, mat, 1000.0);
  os::StyleSettings s;
  s.style = os::VisualStyle::White;
  s.strength = 0.0;
  const os::Rgb3 p0 = os::StyledPixel(s, mat, 1000.0);
  Chk(p0.r == real.r && p0.g == real.g && p0.b == real.b, "strength 0 is the realistic image exactly");
  s.strength = 1.0;
  const os::Rgb3 p1 = os::StyledPixel(s, mat, 1000.0);
  Chk(Near(p1.r, 254.64790895, 1e-6) && Near(p1.g, 254.64790895, 1e-6) && Near(p1.b, 254.64790895, 1e-6), "strength 1 is the full style");
  s.strength = 0.25;
  const os::Rgb3 q = os::StyledPixel(s, mat, 1000.0);
  Chk(Near(q.r, 183.02818, 1e-4) && Near(q.g, 0.75 * 63.66197724 + 0.25 * 254.64790895, 1e-6) && Near(q.b, 0.75 * 31.83098862 + 0.25 * 254.64790895, 1e-6), "strength 0.25");
  s.strength = 0.5;
  Chk(Near(os::StyledPixel(s, mat, 1000.0).r, 206.90142602, 1e-5), "strength 0.5");
  s.strength = 0.75;
  Chk(Near(os::StyledPixel(s, mat, 1000.0).r, 230.77466, 1e-4), "strength 0.75");
  double prev = -1.0;
  for (int i = 0; i <= 20; ++i) {
    s.strength = i / 20.0;
    const double v = os::StyledPixel(s, mat, 1000.0).g;
    Chk(v > prev, "the green of the pixel rises steadily with the strength at step " + S(i));
    prev = v;
  }
  s.strength = 2.0;
  Chk(os::StyledPixel(s, mat, 1000.0).r == p1.r, "strength above 1 counts as 1");
  s.strength = -1.0;
  Chk(os::StyledPixel(s, mat, 1000.0).r == real.r, "a negative strength counts as 0");
  s.strength = std::nan("");
  Chk(os::StyledPixel(s, mat, 1000.0).r == real.r, "an unknown strength counts as 0");
  os::StyleSettings clay;
  clay.style = os::VisualStyle::Clay;
  clay.clayColour = {0.6, 0.55, 0.5};
  const os::Rgb3 c1 = os::StyledPixel(clay, mat, 1000.0);
  Chk(Near(c1.r, 190.98593171, 1e-6) && Near(c1.g, 175.0704373, 1e-4) && Near(c1.b, 159.15494309, 1e-6), "clay at strength 1 is the base colour lit");
  clay.strength = 0.5;
  const os::Rgb3 c5 = os::StyledPixel(clay, mat, 1000.0);
  Chk(Near(c5.r, 0.5 * (190.98593171 + 159.15494309), 1e-6), "clay at strength 0.5 is the mean of clay and realistic");
  Chk(Near(os::StyleAlbedo(clay, mat).g, 0.55, 0.0), "the clay albedo is the base colour");
}

// STYLES-0014. Clauses (near 1, far 11): the grey is the linear map of the distance, 0 at the near distance, 0.5 at 6, 0.25 at 3.5, 1 at the far distance, with near dark; with near
// light the same distances give 1, 0.5, 0.75 and 0; distances beyond the range are limited (21 gives 1 and -5 gives 0 with near dark); the map is increasing for near dark and decreasing
// for near light; a far distance that is not above the near distance, an unknown distance and an unknown range give 0.
D8_EXTRA_TEST(Sq15OutscapeDepthViewMapsDistanceToGrey) {
  Chk(os::DepthViewGrey(1.0, 1.0, 11.0, true) == 0.0 && os::DepthViewGrey(6.0, 1.0, 11.0, true) == 0.5 && os::DepthViewGrey(3.5, 1.0, 11.0, true) == 0.25 && os::DepthViewGrey(11.0, 1.0, 11.0, true) == 1.0, "near dark");
  Chk(os::DepthViewGrey(1.0, 1.0, 11.0, false) == 1.0 && os::DepthViewGrey(6.0, 1.0, 11.0, false) == 0.5 && os::DepthViewGrey(3.5, 1.0, 11.0, false) == 0.75 && os::DepthViewGrey(11.0, 1.0, 11.0, false) == 0.0, "near light");
  Chk(os::DepthViewGrey(21.0, 1.0, 11.0, true) == 1.0 && os::DepthViewGrey(-5.0, 1.0, 11.0, true) == 0.0, "distances beyond the range are limited (near dark)");
  Chk(os::DepthViewGrey(21.0, 1.0, 11.0, false) == 0.0 && os::DepthViewGrey(-5.0, 1.0, 11.0, false) == 1.0, "distances beyond the range are limited (near light)");
  double pd = -1.0, pl = 2.0;
  for (double d = 1.0; d <= 11.0; d += 0.5) {
    const double a = os::DepthViewGrey(d, 1.0, 11.0, true), b = os::DepthViewGrey(d, 1.0, 11.0, false);
    Chk(a > pd, "near dark grows with distance at " + S(d));
    Chk(b < pl, "near light falls with distance at " + S(d));
    Chk(Near(a + b, 1.0, 1e-15), "the two settings are complements at " + S(d));
    pd = a; pl = b;
  }
  Chk(os::DepthViewGrey(5.0, 11.0, 11.0, true) == 0.0 && os::DepthViewGrey(5.0, 11.0, 1.0, true) == 0.0, "an empty or reversed range gives 0");
  Chk(os::DepthViewGrey(11.0, 11.0, 11.0, true) == 0.0 && os::DepthViewGrey(11.0, 11.0, 11.0, false) == 0.0 && os::DepthViewGrey(11.0, 1.0, 1.0, false) == 0.0, "an empty range gives 0 also at its own distance");
  Chk(os::DepthViewGrey(std::nan(""), 1.0, 11.0, true) == 0.0 && os::DepthViewGrey(5.0, std::nan(""), 11.0, true) == 0.0 && os::DepthViewGrey(5.0, 1.0, std::nan(""), false) == 0.0, "unknown values give 0");
  Chk(Near(os::DepthViewGrey(40.0, 20.0, 100.0, true), 0.25, 1e-15), "another range: 40 in 20..100 is 0.25");
}
