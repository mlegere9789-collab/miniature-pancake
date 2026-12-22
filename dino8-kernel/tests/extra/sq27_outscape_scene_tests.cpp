// SQ27 outscape: many lights, blade colour variation and the atmosphere stored with saved views. Functions under test: dino8/kernel/outscape_sq27_scene.h. Rows: D8-ENSCAPE-LIGHT-0025 (hundreds of lights),
// D8-ENSCAPE-FOLIAGE-0004 (blade colour variation), D8-ENSCAPE-VIEWS-0008 (time, date, clouds and fog stored with each view).
// Oracles: the inverse square law with Lambert's cosine, E = I cos(theta) / d^2 (hand-worked values), the closed form of the illuminance on the axis of a ring of N equal lights, E = N I h / (r^2 + h^2)^(3/2),
// the published first output of SplitMix64 for seed 0 (0xe220a8397b1dcdaf) and an independent Python port of it for the blade colours, the mean and spread of a uniform distribution on [-1, 1) (0 and 1/sqrt(3)),
// and the calendar (leap rules of the Gregorian calendar) and the hand-written text form for the views.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq27_scene.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Pt3;
using os::PointLight;
using os::Rgb3;
using os::SavedViewAtmosphere;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
const double kPi = 3.14159265358979323846;
bool Same(const Rgb3& c, double r, double g, double b, double tol = 1e-12) { return Near(c.r, r, tol) && Near(c.g, g, tol) && Near(c.b, b, tol); }

}  // namespace

// D8-ENSCAPE-LIGHT-0025 (hundreds of lights). Clauses: one light of 100 cd 2 m above the point lights an upward surface with 25 lx; a light at (3, 0, 4) gives 100 x 0.8 / 25 = 3.2 lx; a light behind the surface, a light at the point,
// a negative or not-a-number intensity and a normal of length 0 give 0; the length of the normal does not matter; a ring of 300 lights (2 cd each) of radius 3 at height 4 gives 300 x 2 x 4 / 125 = 19.2 lx on the axis;
// the image of a 6 x 4 plane under one light at (2.5, 1.5, 3) (candela 80) has in every pixel 80 x 3 / (r^2 + 9)^(3/2) with r the horizontal distance of the pixel centre (pitch 0.5); the image of 300 scattered lights equals, in
// every pixel, the sum of their 300 single-light images (relative difference below 1e-12, well inside the row's 2 %) and the sum is not merely one dominant light (at the brightest pixel it is more than 5 times the largest single light); more lights never darken a pixel; doubling every candela doubles every pixel; the order of the lights does not matter; an empty set gives 0 and a size or pitch that is not positive an empty image.
D8_EXTRA_TEST(Sq27OutscapeManyLightsSumToTheSingleLightImages) {
  const Pt3 up{0, 0, 1}, origin{0, 0, 0};
  auto many0 = []() { return std::vector<PointLight>{{{0.5, 0.5, 2.0}, 10.0}}; };
  Chk(Near(os::LightsIlluminance({{{0, 0, 2}, 100.0}}, origin, up), 25.0, 1e-12), "a light of 100 cd 2 m above the point gives 25 lx");
  Chk(Near(os::LightsIlluminance({{{3, 0, 4}, 100.0}}, origin, up), 3.2, 1e-12) && Near(os::LightsIlluminance({{{0, 3, 4}, 100.0}}, origin, {0, 0, 7}), 3.2, 1e-12), "a light at (3, 0, 4) gives 100 x 0.8 / 25 = 3.2 lx whatever the length of the normal");
  Chk(Near(os::LightsIlluminance({{{0, 0, -2}, 100.0}}, origin, up), 0.0, 0.0) && Near(os::LightsIlluminance({{{4, 0, 0}, 100.0}}, origin, up), 0.0, 1e-12) && Near(os::LightsIlluminance({{{0, 0, 0}, 100.0}}, origin, up), 0.0, 0.0), "a light behind the surface, one in its plane (cos 0) and one at the point give 0");
  Chk(Near(os::LightsIlluminance({{{5, 0, 1}, 100.0}}, origin, up), 100.0 * (1.0 / std::sqrt(26.0)) / 26.0, 1e-12) && Near(os::LightsIlluminance({{{0, 0, 1}, 0.3}}, origin, up), 0.3, 1e-12) && Near(os::LightsIlluminance({{{0, 0, 1}, 0.9}}, origin, up), 0.9, 1e-12) && Near(os::LightsIlluminance({{{0, 0, 1}, 1e-9}}, origin, up), 1e-9, 1e-15), "a light at a low angle (cos 0.196) and lights of 0.3, 0.9 and 1e-9 cd still count");
  Chk(os::LightsIlluminanceImage(many0(), 1, 1, 1.0).size() == 1 && os::LightsIlluminanceImage(many0(), 5, 1, 1.0).size() == 5 && os::LightsIlluminanceImage(many0(), 1, 4, 1.0).size() == 4 && os::LightsIlluminanceImage(many0(), 0, 4, 1.0).empty() && os::LightsIlluminanceImage(many0(), 4, 0, 1.0).empty() && os::LightsIlluminanceImage(many0(), -2, 3, 1.0).empty() && os::LightsIlluminanceImage(many0(), 3, -2, 1.0).empty(), "images of 1 x 1, 5 x 1 and 1 x 4 pixels have 1, 5 and 4 values; a width or height of 0 or below gives none");
  Chk(Near(os::LightsIlluminance({{{0, 0, 2}, -100.0}}, origin, up), 0.0, 0.0) && Near(os::LightsIlluminance({{{0, 0, 2}, std::nan("")}}, origin, up), 0.0, 0.0) && Near(os::LightsIlluminance({{{0, 0, 2}, 0.0}}, origin, up), 0.0, 0.0), "a negative, not-a-number or zero intensity gives 0");
  Chk(Near(os::LightsIlluminance({{{0, 0, 2}, 100.0}}, origin, {0, 0, 0}), 0.0, 0.0) && Near(os::LightsIlluminance({{{0, 0, 2}, 100.0}}, origin, {std::nan(""), 0, 1}), 0.0, 0.0) && Near(os::LightsIlluminance({}, origin, up), 0.0, 0.0), "a normal of length 0 or not a number, and an empty set, give 0");
  Chk(Near(os::LightsIlluminance({{{0, 0, 2}, 100.0}}, origin, {0, 1, 0}), 0.0, 1e-12) && Near(os::LightsIlluminance({{{0, 2, 0}, 100.0}}, origin, {0, 1, 0}), 25.0, 1e-12) && Near(os::LightsIlluminance({{{0, 2, 2}, 100.0}}, origin, {0, 1, 0}), 100.0 * std::sqrt(0.5) / 8.0, 1e-12), "the normal decides which side counts: facing +y, a light 2 m along +y gives 25 lx, one at (0, 2, 2) gives 100 cos 45 / 8");
  std::vector<PointLight> ring;
  for (int k = 0; k < 300; ++k) ring.push_back({{3.0 * std::cos(2.0 * kPi * k / 300.0), 3.0 * std::sin(2.0 * kPi * k / 300.0), 4.0}, 2.0});
  Chk(Near(os::LightsIlluminance(ring, origin, up), 300.0 * 2.0 * 4.0 / 125.0, 1e-9) && Near(os::LightsIlluminance(ring, origin, up), 19.2, 1e-9), "a ring of 300 lights gives N I h / (r^2 + h^2)^1.5 = 19.2 lx on its axis");
  Chk(!Near(os::LightsIlluminance(ring, {1.5, 0.0, 0.0}, up), 19.2, 1e-3), "negative control: off the axis the illuminance is another value");
  std::vector<PointLight> one = {{{2.5, 1.5, 3.0}, 80.0}};
  const std::vector<double> img = os::LightsIlluminanceImage(one, 6, 4, 0.5);
  bool formula = img.size() == 24;
  for (int j = 0; j < 4 && formula; ++j)
    for (int i = 0; i < 6; ++i) {
      const double dx = (i + 0.5) * 0.5 - 2.5, dy = (j + 0.5) * 0.5 - 1.5;
      formula = formula && Near(img[static_cast<size_t>(j) * 6 + i], 80.0 * 3.0 / std::pow(dx * dx + dy * dy + 9.0, 1.5), 1e-12);
    }
  Chk(formula, "the image under one light follows I h / (r^2 + h^2)^1.5 in every pixel (row-major, pixel centres at (i + 1/2) pitch)");
  std::vector<PointLight> many;
  uint32_t s = 12345u;
  auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; };
  double totalCd = 0.0;
  for (int k = 0; k < 300; ++k) {
    many.push_back({{rnd() * 8.0 - 2.0, rnd() * 6.0 - 1.0, 0.5 + rnd() * 3.0}, 5.0 + rnd() * 20.0});
    totalCd += many.back().candela;
  }
  const std::vector<double> combined = os::LightsIlluminanceImage(many, 8, 6, 0.75);
  std::vector<double> summed(48, 0.0);
  for (const PointLight& l : many) {
    const std::vector<double> single = os::LightsIlluminanceImage({l}, 8, 6, 0.75);
    for (size_t i = 0; i < 48; ++i) summed[i] += single[i];
  }
  bool sumOk = combined.size() == 48;
  double worst = 0.0, peak = 0.0;
  for (size_t i = 0; i < 48 && sumOk; ++i) {
    worst = std::max(worst, std::fabs(combined[i] - summed[i]) / summed[i]);
    peak = std::max(peak, combined[i]);
  }
  Chk(sumOk && worst < 1e-12, "the image of 300 lights equals the sum of the 300 single-light images in every pixel");
  size_t brightest = 0;
  for (size_t i = 0; i < 48; ++i) if (combined[i] > combined[brightest]) brightest = i;
  double biggestSingle = 0.0;
  for (const PointLight& l : many) biggestSingle = std::max(biggestSingle, os::LightsIlluminanceImage({l}, 8, 6, 0.75)[brightest]);
  Chk(peak > 0.0 && totalCd > 3000.0 && peak > 5.0 * biggestSingle, "the scene really holds many lights (no single one dominates the brightest pixel: the sum is over 5 times the largest single light)");
  std::vector<PointLight> fewer(many.begin(), many.begin() + 299);
  const std::vector<double> less = os::LightsIlluminanceImage(fewer, 8, 6, 0.75);
  bool monotone = true;
  for (size_t i = 0; i < 48; ++i) monotone = monotone && combined[i] >= less[i] && (combined[i] > less[i] || less[i] == combined[i]);
  Chk(monotone, "one more light never darkens a pixel");
  std::vector<PointLight> doubled = many, reversed(many.rbegin(), many.rend());
  for (PointLight& l : doubled) l.candela *= 2.0;
  const std::vector<double> d2 = os::LightsIlluminanceImage(doubled, 8, 6, 0.75), rv = os::LightsIlluminanceImage(reversed, 8, 6, 0.75);
  bool lin = true, order = true;
  for (size_t i = 0; i < 48; ++i) {
    lin = lin && Near(d2[i], 2.0 * combined[i], 1e-9 * combined[i]);
    order = order && Near(rv[i], combined[i], 1e-9 * combined[i]);
  }
  Chk(lin && order, "doubling every candela doubles every pixel and the order of the lights does not matter");
  Chk(os::LightsIlluminanceImage(many, 0, 6, 0.75).empty() && os::LightsIlluminanceImage(many, 8, -1, 0.75).empty() && os::LightsIlluminanceImage(many, 8, 6, 0.0).empty() && os::LightsIlluminanceImage(many, 8, 6, std::nan("")).empty() && os::LightsIlluminanceImage(many, 8, 6, -1.0).empty(), "a size or pitch that is not positive gives an empty image");
  const std::vector<double> dark = os::LightsIlluminanceImage({}, 3, 2, 1.0);
  Chk(dark.size() == 6 && *std::max_element(dark.begin(), dark.end()) == 0.0, "no lights give a black image of the right size");
}

// D8-ENSCAPE-FOLIAGE-0004 (blade colour variation). Clauses: SplitMix64 seed 0 starts with 0xe220a8397b1dcdaf (published), and the colour of blade (seed, index) around (0.2, 0.5, 0.8) with variation 0.3 is, from an
// independent Python port: (0,0) (0.15891679822910598, 0.21586026295555866, 1), (0,1) (0.1754403872859611, 0.5151312265243262, 0.7158931369499355), (1,0) (0.34746905435762065, 0.7826016521520778, 0.7666155302334633),
// (12345,7) (0.25396834861057105, 0.7628323606789986, 0.829533407266743), (987654321,31), (2^63,5); around (0.02, 0.5, 0.98) with variation 0.5 the blade (4242, 9) is (0, 0.8207425236189533, 1) (clamped at both ends);
// variation 0, below 0 or not a number gives the base colour for every blade; the same seed and index always give the same colour and another index or seed another one; over 5000 blades around (0.5, 0.5, 0.5) with variation
// 0.4 every channel stays in 0.1 .. 0.9 (the variation is the largest deviation), its mean is within 0.02 of 0.5 and its standard deviation within 0.01 of 0.4 / sqrt(3) = 0.2309 (uniform spread); half the variation
// gives half the spread; the channels of one blade and the neighbouring blades are uncorrelated (|correlation| below 0.05 for red against green, and for green of blade i against red of blade i + 1).
D8_EXTRA_TEST(Sq27OutscapeBladeColoursVaryAroundTheBase) {
  uint64_t st = 0;
  Chk(os::SplitMix64Next(&st) == 0xe220a8397b1dcdafull, "the generator's first output for seed 0 is the published 0xe220a8397b1dcdaf");
  const Rgb3 base{0.2, 0.5, 0.8};
  Chk(Same(os::BladeColour(base, 0.3, 0, 0), 0.15891679822910598, 0.21586026295555866, 1.0) && Same(os::BladeColour(base, 0.3, 0, 1), 0.1754403872859611, 0.5151312265243262, 0.7158931369499355) && Same(os::BladeColour(base, 0.3, 1, 0), 0.34746905435762065, 0.7826016521520778, 0.7666155302334633), "blades (0, 0), (0, 1) and (1, 0) equal the independent port");
  Chk(Same(os::BladeColour(base, 0.3, 12345, 7), 0.25396834861057105, 0.7628323606789986, 0.829533407266743) && Same(os::BladeColour(base, 0.3, 987654321, 31), 0.3236613400842696, 0.6438845642621271, 0.7943909689186724) && Same(os::BladeColour(base, 0.3, 9223372036854775808ull, 5), 0.4601814631100889, 0.7928854302670146, 0.6176435525527991), "blades (12345, 7), (987654321, 31) and (2^63, 5) equal the independent port");
  Chk(Same(os::BladeColour({0.02, 0.5, 0.98}, 0.5, 4242, 9), 0.0, 0.8207425236189533, 1.0), "the channels are limited to 0 .. 1 at both ends");
  bool flat = true;
  for (uint64_t i = 0; i < 100; ++i) {
    flat = flat && Same(os::BladeColour(base, 0.0, 77, i), 0.2, 0.5, 0.8, 0.0) && Same(os::BladeColour(base, -0.4, 77, i), 0.2, 0.5, 0.8, 0.0) && Same(os::BladeColour(base, std::nan(""), 77, i), 0.2, 0.5, 0.8, 0.0);
  }
  Chk(flat, "a variation of 0, below 0 or not a number gives the base colour for every blade");
  const Rgb3 a = os::BladeColour(base, 0.3, 5, 5), b = os::BladeColour(base, 0.3, 5, 5), c = os::BladeColour(base, 0.3, 5, 6), d = os::BladeColour(base, 0.3, 6, 5);
  Chk(Same(a, b.r, b.g, b.b, 0.0) && !Same(a, c.r, c.g, c.b, 1e-6) && !Same(a, d.r, d.g, d.b, 1e-6), "the same seed and index repeat, another index or seed gives another colour");
  const int n = 5000;
  std::vector<Rgb3> blades;
  for (int i = 0; i < n; ++i) blades.push_back(os::BladeColour({0.5, 0.5, 0.5}, 0.4, 77, static_cast<uint64_t>(i)));
  double mean[3] = {0, 0, 0}, sd[3] = {0, 0, 0}, lo = 1.0, hi = 0.0;
  for (const Rgb3& x : blades) {
    const double v[3] = {x.r, x.g, x.b};
    for (int k = 0; k < 3; ++k) { mean[k] += v[k] / n; lo = std::min(lo, v[k]); hi = std::max(hi, v[k]); }
  }
  for (const Rgb3& x : blades) {
    const double v[3] = {x.r, x.g, x.b};
    for (int k = 0; k < 3; ++k) sd[k] += (v[k] - mean[k]) * (v[k] - mean[k]) / n;
  }
  bool stats = lo >= 0.1 - 1e-12 && hi <= 0.9 + 1e-12 && lo < 0.12 && hi > 0.88;
  for (int k = 0; k < 3; ++k) stats = stats && Near(mean[k], 0.5, 0.02) && Near(std::sqrt(sd[k]), 0.4 / std::sqrt(3.0), 0.01);
  Chk(stats, "5000 blades around mid grey with variation 0.4: channels within 0.1 .. 0.9 reaching both ends, mean 0.5 +- 0.02, spread 0.2309 +- 0.01");
  double sdHalf = 0.0, mHalf = 0.0;
  for (int i = 0; i < n; ++i) mHalf += os::BladeColour({0.5, 0.5, 0.5}, 0.2, 77, static_cast<uint64_t>(i)).r / n;
  for (int i = 0; i < n; ++i) { const double x = os::BladeColour({0.5, 0.5, 0.5}, 0.2, 77, static_cast<uint64_t>(i)).r - mHalf; sdHalf += x * x / n; }
  Chk(Near(std::sqrt(sdHalf) / std::sqrt(sd[0]), 0.5, 0.01), "half the variation gives half the spread");
  auto corr = [&](auto fa, auto fb) {
    double ma = 0, mb = 0;
    const int m = n - 1;
    for (int i = 0; i < m; ++i) { ma += fa(i) / m; mb += fb(i) / m; }
    double sab = 0, saa = 0, sbb = 0;
    for (int i = 0; i < m; ++i) { sab += (fa(i) - ma) * (fb(i) - mb); saa += (fa(i) - ma) * (fa(i) - ma); sbb += (fb(i) - mb) * (fb(i) - mb); }
    return sab / std::sqrt(saa * sbb);
  };
  const double rg = corr([&](int i) { return blades[i].r; }, [&](int i) { return blades[i].g; });
  const double gr = corr([&](int i) { return blades[i].g; }, [&](int i) { return blades[i + 1].r; });
  const double rr = corr([&](int i) { return blades[i].r; }, [&](int i) { return blades[i + 1].r; });
  Chk(std::fabs(rg) < 0.05 && std::fabs(gr) < 0.05 && std::fabs(rr) < 0.05, "the channels of one blade and neighbouring blades are uncorrelated");
}

// D8-ENSCAPE-VIEWS-0008 (atmosphere stored with each view). Clauses: the text of two views 'Living room' (2026-12-21, 14.5 h, clouds 0.35, fog 0.1) and 'Kitchen' (2024-02-29, 7.25 h, clouds 0, fog 1) is exactly
// 'view "Living room" date=2026-12-21 time=14.500000 clouds=0.350000 fog=0.100000' and 'view "Kitchen" date=2024-02-29 time=7.250000 clouds=0.000000 fog=1.000000', one per line, in order; a name with a quote, a backslash,
// a line feed and a carriage return is escaped ('a"b\c' + LF + 'd' + CR -> 'a\"b\\c\nd\r'); an empty list gives an empty text; reading returns the same views in order with their own values (the two views differ in time:
// 14.5 and 7.25); the round trip keeps names with special characters and values to 1e-6; blank lines are skipped, the fields may come in any order, and a missing final line feed is fine; refused with a message
// naming the line and the output untouched: a line not starting with 'view "', an unclosed name, an unknown escape, a missing date, time, clouds or fog, a doubled field, an unknown field, a field without '=', month 13, day 0,
// 30 February, 29 February 2023 and 1900 (not leap) while 2000 and 2024 are fine, year 0, time 24 (23.999999 is fine) and -0.5, clouds or fog above 1 (1.000001) or below 0, and numbers that are not numbers.
D8_EXTRA_TEST(Sq27OutscapeSavedViewsKeepTheirOwnAtmosphere) {
  SavedViewAtmosphere living; living.name = "Living room"; living.year = 2026; living.month = 12; living.day = 21; living.hours = 14.5; living.clouds = 0.35; living.fog = 0.1;
  SavedViewAtmosphere kitchen; kitchen.name = "Kitchen"; kitchen.year = 2024; kitchen.month = 2; kitchen.day = 29; kitchen.hours = 7.25; kitchen.clouds = 0.0; kitchen.fog = 1.0;
  const std::string text = os::SerializeViewAtmospheres({living, kitchen});
  Chk(text == "view \"Living room\" date=2026-12-21 time=14.500000 clouds=0.350000 fog=0.100000\nview \"Kitchen\" date=2024-02-29 time=7.250000 clouds=0.000000 fog=1.000000\n", "the text of two views is exactly the documented form, one per line in order");
  Chk(os::SerializeViewAtmospheres({}).empty(), "an empty list gives an empty text");
  SavedViewAtmosphere odd = living; odd.name = std::string("a\"b\\c\nd\r");
  Chk(os::SerializeViewAtmospheres({odd}) == "view \"a\\\"b\\\\c\\nd\\r\" date=2026-12-21 time=14.500000 clouds=0.350000 fog=0.100000\n", "quote, backslash, line feed and carriage return in a name are escaped");
  std::vector<SavedViewAtmosphere> back;
  std::string err;
  Chk(os::ParseViewAtmospheres(text, &back, &err) && back.size() == 2 && back[0].name == "Living room" && back[1].name == "Kitchen" && back[0].year == 2026 && back[0].month == 12 && back[0].day == 21 && back[1].year == 2024 && back[1].month == 2 && back[1].day == 29, "reading returns the views in order with their dates");
  Chk(Near(back[0].hours, 14.5, 1e-9) && Near(back[1].hours, 7.25, 1e-9) && Near(back[0].clouds, 0.35, 1e-9) && Near(back[1].clouds, 0.0, 1e-9) && Near(back[0].fog, 0.1, 1e-9) && Near(back[1].fog, 1.0, 1e-9) && back[0].hours != back[1].hours, "each view keeps its own time, clouds and fog (the two views differ)");
  std::vector<SavedViewAtmosphere> rt;
  SavedViewAtmosphere fine = living; fine.hours = 23.999999; fine.clouds = 0.123456; fine.fog = 0.654321; fine.name = "";
  Chk(os::ParseViewAtmospheres(os::SerializeViewAtmospheres({odd, fine}), &rt, &err) && rt.size() == 2 && rt[0].name == odd.name && rt[1].name.empty() && Near(rt[1].hours, 23.999999, 1e-6) && Near(rt[1].clouds, 0.123456, 1e-6) && Near(rt[1].fog, 0.654321, 1e-6), "the round trip keeps names with special characters, an empty name and values to 1e-6");
  Chk(os::ParseViewAtmospheres("\n\nview \"A\" fog=0.5 clouds=0.25 time=1 date=2020-02-29\n\nview \"B\" date=2000-02-29 time=0 clouds=1 fog=0", &rt, &err) && rt.size() == 2 && rt[0].name == "A" && Near(rt[0].fog, 0.5, 1e-12) && Near(rt[0].clouds, 0.25, 1e-12) && Near(rt[0].hours, 1.0, 1e-12) && rt[1].year == 2000 && Near(rt[1].clouds, 1.0, 0.0), "blank lines are skipped, the fields may come in any order and the last line need not end in a line feed");
  Chk(os::ParseViewAtmospheres("", &rt, &err) && rt.empty(), "an empty text reads as no views");
  const char* good = "view \"A\" date=2026-06-21 time=12 clouds=0.5 fog=0.5";
  const char* bad[] = {
      "view A date=2026-06-21 time=12 clouds=0.5 fog=0.5", "view \"A date=2026-06-21 time=12 clouds=0.5 fog=0.5", "view \"A\\x\" date=2026-06-21 time=12 clouds=0.5 fog=0.5", "view \"A\\",
      "view \"A\" time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=12 fog=0.5", "view \"A\" date=2026-06-21 time=12 clouds=0.5",
      "view \"A\" date=2026-06-21 date=2026-06-22 time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=12 time=13 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=12 clouds=0.5 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=12 clouds=0.5 fog=0.5 fog=0.5",
      "view \"A\" date=2026-06-21 time=12 clouds=0.5 fog=0.5 sun=1", "view \"A\" date=2026-06-21 time 12 clouds=0.5 fog=0.5",
      "view \"A\" date=2026-13-01 time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026-00-10 time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-00 time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-31 time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026-02-30 time=12 clouds=0.5 fog=0.5",
      "view \"A\" date=2023-02-29 time=12 clouds=0.5 fog=0.5", "view \"A\" date=1900-02-29 time=12 clouds=0.5 fog=0.5", "view \"A\" date=0000-06-21 time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026-6-21 time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026/06/21 time=12 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21x time=12 clouds=0.5 fog=0.5",
      "view \"A\" date=2026-06-21 time=24 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=-0.5 clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=12 clouds=1.000001 fog=0.5", "view \"A\" date=2026-06-21 time=12 clouds=-0.1 fog=0.5", "view \"A\" date=2026-06-21 time=12 clouds=0.5 fog=1.5", "view \"A\" date=2026-06-21 time=12 clouds=0.5 fog=-1",
      "view \"A\" date=2026-06-21 time=abc clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=12 clouds=0.5x fog=0.5", "view \"A\" date=2026-06-21 time= clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=nan clouds=0.5 fog=0.5", "view \"A\" date=2026-06-21 time=12 clouds=inf fog=0.5"};
  Chk(os::ParseViewAtmospheres(good, &rt, &err) && rt.size() == 1, "the reference line is accepted");
  std::string firstBad;
  bool refused = true, untouched = true;
  for (const char* b : bad) {
    std::vector<SavedViewAtmosphere> keep = {living};
    std::string e;
    const bool ok = os::ParseViewAtmospheres(std::string(good) + "\n" + b + "\n", &keep, &e);
    if (ok || keep.size() != 1 || keep[0].name != "Living room" || e.find("line 2") == std::string::npos) { refused = false; if (firstBad.empty()) firstBad = b; }
    if (keep.size() != 1) untouched = false;
  }
  Chk(refused && untouched, "every malformed line is refused with a message naming line 2 and the output untouched" + (firstBad.empty() ? std::string() : " [" + firstBad + "]"));
  Chk(os::ParseViewAtmospheres("view \"A\" date=2024-02-29 time=23.999999 clouds=0 fog=0", &rt, &err) && os::ParseViewAtmospheres("view \"A\" date=2000-02-29 time=0 clouds=1 fog=1", &rt, &err) && os::ParseViewAtmospheres("view \"A\" date=9999-12-31 time=0 clouds=0 fog=0", &rt, &err) && os::ParseViewAtmospheres("view \"A\" date=0001-01-01 time=0 clouds=0 fog=0", &rt, &err), "the limits are accepted: 29 February 2024 and 2000, time 23.999999, clouds and fog 1, years 1 and 9999");
  Chk(!os::ViewDateValid(2026, 2, 29) && os::ViewDateValid(2024, 2, 29) && !os::ViewDateValid(1900, 2, 29) && os::ViewDateValid(2000, 2, 29) && os::ViewDateValid(2026, 4, 30) && !os::ViewDateValid(2026, 4, 31) && os::ViewDateValid(2026, 12, 31) && !os::ViewDateValid(10000, 1, 1) && !os::ViewDateValid(0, 1, 1), "the calendar: leap years 2024 and 2000 yes, 1900 and 2026 no; 30 days in April; years 1 .. 9999");
}
