// SQ26 outscape: image-editor scopes, projections, HLS picker, false colour and film filter. Functions under test: dino8/kernel/outscape_sq26_scope.h. Rows:
// D8-BLENDER-CENSUS-2058 (vectorscope), -2059 (RGB parade), -2060 (sample line), -2048 (projection modes), D8-SKETCHUP-CENSUS-0325 (HLS picker),
// D8-GH-HONEYBEE-5346 (false colour), D8-BLENDER-CENSUS-2185 (film filter). Oracles: the ITU-R BT.709 constants and the complement symmetry of the chroma plane, counts worked
// by hand on small images, bilinear interpolation worked by hand, the hexcone definition of the HLS model worked per colour by hand, the closed forms of the log and linear
// legends, the Gaussian and the four-term Blackman-Harris window (Harris 1978) and the box mean worked by hand.
#include <cstdlib>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq26_scope.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Rgb3;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool Is(const Rgb3& c, double r, double g, double b, double tol = 1e-12) { return Near(c.r, r, tol) && Near(c.g, g, tol) && Near(c.b, b, tol); }
const double kNaN = std::numeric_limits<double>::quiet_NaN();

// The index of the only non-zero bin, or -1 when there is not exactly one (with the count in *count).
int OnlyBin(const std::vector<std::uint32_t>& bins, std::uint32_t* count) {
  int at = -1;
  for (size_t i = 0; i < bins.size(); ++i)
    if (bins[i] != 0) {
      if (at >= 0) return -1;
      at = static_cast<int>(i);
      if (count) *count = bins[i];
    }
  return at;
}

}  // namespace

// BLENDER-CENSUS-2058 (vectorscope). Clauses: the chroma of the primaries by BT.709 with Y = 0.2126 R + 0.7152 G + 0.0722 B: red (-0.2126 / 1.8556, 0.5), green (-0.7152 / 1.8556,
// -0.7152 / 1.5748), blue (0.5, -0.0722 / 1.5748); the complement of a colour has the negated chroma (so yellow is (-0.5, +0.0722 / 1.5748), cyan (0.2126 / 1.8556, -0.5), magenta
// (0.7152 / 1.8556, 0.7152 / 1.5748)); greys and black and white are at the centre; the bins of an n x n grid: column floor((Cb + 1/2) n) and row floor((1/2 - Cr) n) limited to n - 1,
// row 0 on top (n = 10: red col 3 row 0, green col 1 row 9, blue col 9 (limit) row 5, yellow col 0 row 4, cyan col 6 row 9 (limit), magenta col 8 row 0); the grey of n = 4 is col 2 row 2;
// every counted pixel adds one to one bin (the total equals the number of pixels), equal colours share a bin, a channel above 1 or below 0 is limited, a pixel with a NaN channel (in any one of the three)
// is not counted, and n below 1 gives an empty grid (n = 1 gives one bin).
D8_EXTRA_TEST(Sq26OutscapeVectorscopePlotsBt709Chroma) {
  using os::ChromaBt709;
  const double ycr = 1.5748, ycb = 1.8556;
  auto c = ChromaBt709({1, 0, 0});
  Chk(Near(c.cb, -0.2126 / ycb, 1e-12) && Near(c.cr, 0.5, 1e-12), "red sits at (-0.2126 / 1.8556, 0.5)");
  c = ChromaBt709({0, 1, 0});
  Chk(Near(c.cb, -0.7152 / ycb, 1e-12) && Near(c.cr, -0.7152 / ycr, 1e-12), "green sits at (-0.7152 / 1.8556, -0.7152 / 1.5748)");
  c = ChromaBt709({0, 0, 1});
  Chk(Near(c.cb, 0.5, 1e-12) && Near(c.cr, -0.0722 / ycr, 1e-12), "blue sits at (0.5, -0.0722 / 1.5748)");
  c = ChromaBt709({1, 1, 0});
  Chk(Near(c.cb, -0.5, 1e-12) && Near(c.cr, 0.0722 / ycr, 1e-12), "yellow sits at (-0.5, 0.0722 / 1.5748), the complement of blue");
  c = ChromaBt709({0, 1, 1});
  Chk(Near(c.cb, 0.2126 / ycb, 1e-12) && Near(c.cr, -0.5, 1e-12), "cyan sits at (0.2126 / 1.8556, -0.5), the complement of red");
  c = ChromaBt709({1, 0, 1});
  Chk(Near(c.cb, 0.7152 / ycb, 1e-12) && Near(c.cr, 0.7152 / ycr, 1e-12), "magenta sits at (0.7152 / 1.8556, 0.7152 / 1.5748), the complement of green");
  bool complement = true;
  const Rgb3 samples[] = {{0.2, 0.7, 0.4}, {0.9, 0.1, 0.3}, {0.05, 0.5, 0.95}, {0.6, 0.6, 0.1}};
  for (const Rgb3& s : samples) {
    const auto a = ChromaBt709(s), b = ChromaBt709({1 - s.r, 1 - s.g, 1 - s.b});
    complement = complement && Near(a.cb, -b.cb, 1e-12) && Near(a.cr, -b.cr, 1e-12);
  }
  Chk(complement, "the complement (1 - R, 1 - G, 1 - B) of any colour has the negated chroma");
  c = ChromaBt709({0.4, 0.4, 0.4});
  const auto w = ChromaBt709({1, 1, 1}), k = ChromaBt709({0, 0, 0});
  Chk(Near(c.cb, 0, 1e-12) && Near(c.cr, 0, 1e-12) && Near(w.cb, 0, 1e-12) && Near(w.cr, 0, 1e-12) && Near(k.cb, 0, 1e-12) && Near(k.cr, 0, 1e-12), "greys, white and black are at the centre");
  const auto big = ChromaBt709({5.0, -2.0, 0.0}), red = ChromaBt709({1, 0, 0});
  Chk(Near(big.cb, red.cb, 1e-12) && Near(big.cr, red.cr, 1e-12), "channels are limited to 0..1 before the conversion");
  struct Probe { Rgb3 colour; int col, row; const char* name; };
  const Probe probes[] = {{{1, 0, 0}, 3, 0, "red"}, {{0, 1, 0}, 1, 9, "green"}, {{0, 0, 1}, 9, 5, "blue"}, {{1, 1, 0}, 0, 4, "yellow"}, {{0, 1, 1}, 6, 9, "cyan"}, {{1, 0, 1}, 8, 0, "magenta"}};
  for (const Probe& p : probes) {
    std::uint32_t count = 0;
    const int at = OnlyBin(os::VectorscopeBins({p.colour, p.colour, p.colour}, 10), &count);
    Chk(at == p.row * 10 + p.col && count == 3, std::string(p.name) + " lands in its bin of the 10 x 10 grid (column, row from the top) and equal colours share it");
  }
  std::uint32_t count = 0;
  Chk(OnlyBin(os::VectorscopeBins({{0.5, 0.5, 0.5}}, 4), &count) == 2 * 4 + 2 && count == 1, "a grey is column 2, row 2 of a 4 x 4 grid (just right of and below the centre line)");
  const std::vector<Rgb3> mix = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0.3, 0.3, 0.3}, {kNaN, 0.5, 0.5}, {0.5, kNaN, 0.5}, {0.5, 0.5, kNaN}, {0.2, 0.9, 0.1}};
  const auto bins = os::VectorscopeBins(mix, 16);
  std::uint64_t total = 0;
  for (auto v : bins) total += v;
  Chk(bins.size() == 256 && total == 5, "the total of the bins is the number of counted pixels: the three NaN pixels are left out");
  Chk(OnlyBin(os::VectorscopeBins({{5.0, -2.0, 0.0}}, 10), nullptr) == 3, "a pixel with channels beyond 0..1 is plotted where the limited colour is plotted (red: column 3, row 0)");
  Chk(os::VectorscopeBins({{1, 0, 0}}, 0).empty() && os::VectorscopeBins({{1, 0, 0}}, -3).empty(), "a grid size below 1 gives an empty grid");
  const auto one = os::VectorscopeBins({{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {kNaN, 0.2, 0.2}, {0.2, kNaN, 0.2}, {0.2, 0.2, kNaN}}, 1);
  Chk(one.size() == 1 && one[0] == 3, "a 1 x 1 grid holds the 3 counted pixels (a NaN in any single channel leaves the pixel out)");
  Chk(OnlyBin(os::VectorscopeBins({{1, 0, 0}}, 10), nullptr) != OnlyBin(os::VectorscopeBins({{0, 1, 1}}, 10), nullptr), "negative control: red and cyan are in different bins");
}

// BLENDER-CENSUS-2059 (RGB parade). Clauses: for a 3 x 2 image and 4 levels, element [x * 4 + k] of a channel counts the pixels of column x whose channel falls into level
// k = floor(value * 4) limited to 3: the values 0 and 0.2499 are level 0, 0.25 and 0.49 level 1, 0.5 and 0.74 level 2, 0.75, 1 and 7 level 3, a negative value level 0; every column
// of every channel adds up to the image height; the three channels are separate (red 0.1, green 0.6 and blue 0.9 fill levels 0, 2, 3); a pixel with a NaN channel is counted in no
// channel; a wrong image size or non-positive size gives empty grids.
D8_EXTRA_TEST(Sq26OutscapeParadeCountsChannelLevelsPerColumn) {
  // Column 0: (0, 0.25, 0.5) and (0.2499, 0.49, 0.74); column 1: (0.75, 1, 7) and (-1, 0, 0.9); column 2: red 0.1 green 0.6 blue 0.9 twice.
  const std::vector<Rgb3> img = {{0.0, 0.25, 0.5}, {0.75, 1.0, 7.0}, {0.1, 0.6, 0.9}, {0.2499, 0.49, 0.74}, {-1.0, 0.0, 0.9}, {0.1, 0.6, 0.9}};
  const auto p = os::RgbParade(img, 3, 2, 4);
  Chk(p.channel[0].size() == 12 && p.channel[1].size() == 12 && p.channel[2].size() == 12, "each channel grid is width x levels");
  auto at = [&](int c, int x, int k) { return p.channel[c][static_cast<size_t>(x) * 4 + k]; };
  Chk(at(0, 0, 0) == 2 && at(0, 0, 1) == 0 && at(0, 0, 2) == 0 && at(0, 0, 3) == 0, "red of column 0: 0 and 0.2499 are both level 0");
  Chk(at(1, 0, 0) == 0 && at(1, 0, 1) == 2 && at(1, 0, 2) == 0 && at(1, 0, 3) == 0, "green of column 0: 0.25 (the lower edge of level 1) and 0.49 are both level 1");
  Chk(at(2, 0, 0) == 0 && at(2, 0, 1) == 0 && at(2, 0, 2) == 2 && at(2, 0, 3) == 0, "blue of column 0: 0.5 and 0.74 are both level 2");
  bool columns = true;
  for (int c = 0; c < 3; ++c)
    for (int x = 0; x < 3; ++x) {
      std::uint32_t s = 0;
      for (int k = 0; k < 4; ++k) s += at(c, x, k);
      columns = columns && s == 2;
    }
  Chk(columns, "every column of every channel adds up to the image height 2");
  Chk(at(0, 1, 3) == 1 && at(0, 1, 0) == 1, "red of column 1: 0.75 is level 3 and -1 is limited to level 0");
  Chk(at(1, 1, 3) == 1 && at(1, 1, 0) == 1, "green of column 1: 1 is level 3 (limit) and 0 is level 0");
  Chk(at(2, 1, 3) == 2 && at(2, 1, 0) == 0, "blue of column 1: 7 is limited to level 3 and 0.9 is level 3");
  Chk(at(0, 2, 0) == 2 && at(1, 2, 2) == 2 && at(2, 2, 3) == 2, "the channels are separate: red 0.1 fills level 0, green 0.6 level 2 and blue 0.9 level 3 of column 2");
  std::vector<Rgb3> withNan = img;
  withNan[0] = {kNaN, 0.5, 0.5};
  const auto q = os::RgbParade(withNan, 3, 2, 4);
  std::uint32_t total = 0;
  for (int c = 0; c < 3; ++c) for (auto v : q.channel[c]) total += v;
  Chk(total == 15, "a pixel with a NaN channel is counted in no channel (5 pixels x 3 channels = 15 counts)");
  std::vector<Rgb3> nan3 = img;
  nan3[1].g = kNaN;
  nan3[2].b = kNaN;
  const auto q3 = os::RgbParade(nan3, 3, 2, 4);
  std::uint32_t total3 = 0;
  for (int c = 0; c < 3; ++c) for (auto v : q3.channel[c]) total3 += v;
  Chk(total3 == 12, "a NaN in only the green or only the blue channel also leaves the whole pixel out (4 pixels x 3 channels = 12 counts)");
  Chk(os::RgbParade(img, 3, 3, 4).channel[0].empty() && os::RgbParade(img, 0, 2, 4).channel[0].empty() && os::RgbParade(img, 3, 2, 0).channel[0].empty(), "a wrong image size or a non-positive size gives empty grids");
  const auto one = os::RgbParade({{0.99, 0.99, 0.99}}, 1, 1, 1);
  Chk(one.channel[0].size() == 1 && one.channel[0][0] == 1, "one level holds every pixel");
}

// BLENDER-CENSUS-2060 (sample line). Clauses (image 4 x 2, red = column index, green = row index, blue 0.5, pixel (i, j) at the point (i + 1/2, j + 1/2)): the line from (0.5, 0.5)
// to (3.5, 0.5) read at 4 points gives red 0, 1, 2, 3 and 7 points 0, 0.5, ..., 3 (the first sample is the start, the last the end); a diagonal from (0.5, 0.5) to (3.5, 1.5) at 4
// points gives red 0..3 and green 0, 1/3, 2/3, 1; a start left of the image repeats the edge (red 0), an end beyond the right edge gives red 3; a count of 1 reads the start; the length
// of (0, 0) to (3, 4) is 5; bilinear mixing in both directions (the centre of a 2 x 2 image 0, 1, 2, 4 reads 1.75); a count below 1 or a wrong image size gives no samples.
D8_EXTRA_TEST(Sq26OutscapeSampleLineReadsBilinearValuesAlongTheLine) {
  std::vector<Rgb3> img;
  for (int j = 0; j < 2; ++j)
    for (int i = 0; i < 4; ++i) img.push_back({static_cast<double>(i), static_cast<double>(j), 0.5});
  auto s = os::SampleImageLine(img, 4, 2, 0.5, 0.5, 3.5, 0.5, 4);
  bool ok = s.values.size() == 4;
  for (int k = 0; ok && k < 4; ++k) ok = Is(s.values[k], k, 0.0, 0.5);
  Chk(ok && Near(s.lengthPixels, 3.0, 1e-12), "along the first row the 4 samples read red 0, 1, 2, 3 and the length is 3");
  s = os::SampleImageLine(img, 4, 2, 0.5, 0.5, 3.5, 0.5, 7);
  ok = s.values.size() == 7;
  for (int k = 0; ok && k < 7; ++k) ok = Is(s.values[k], k * 0.5, 0.0, 0.5);
  Chk(ok, "7 samples over the same line read 0, 0.5, ..., 3 (linear in between)");
  s = os::SampleImageLine(img, 4, 2, 0.5, 0.5, 3.5, 1.5, 4);
  ok = s.values.size() == 4;
  for (int k = 0; ok && k < 4; ++k) ok = Is(s.values[k], k, k / 3.0, 0.5);
  Chk(ok && Near(s.lengthPixels, std::sqrt(10.0), 1e-12), "the diagonal reads red 0..3 and green 0, 1/3, 2/3, 1 and has length sqrt(10)");
  s = os::SampleImageLine(img, 4, 2, -2.0, 0.5, 0.5, 0.5, 2);
  Chk(s.values.size() == 2 && Is(s.values[0], 0.0, 0.0, 0.5) && Is(s.values[1], 0.0, 0.0, 0.5), "a start left of the image repeats the edge pixel (red 0)");
  s = os::SampleImageLine(img, 4, 2, 3.5, 0.5, 10.0, 0.5, 2);
  Chk(s.values.size() == 2 && Is(s.values[0], 3.0, 0.0, 0.5) && Is(s.values[1], 3.0, 0.0, 0.5), "an end beyond the right edge reads red 3");
  s = os::SampleImageLine(img, 4, 2, 2.5, 1.5, 0.5, 0.5, 1);
  Chk(s.values.size() == 1 && Is(s.values[0], 2.0, 1.0, 0.5), "a count of 1 reads the start point (pixel (2, 1))");
  s = os::SampleImageLine(img, 4, 2, 0.0, 0.0, 3.0, 4.0, 2);
  Chk(Near(s.lengthPixels, 5.0, 1e-12), "the length of the line from (0, 0) to (3, 4) is 5");
  s = os::SampleImageLine(img, 4, 2, 0.5, 1.5, 3.5, 0.5, 4);
  ok = s.values.size() == 4;
  for (int k = 0; ok && k < 4; ++k) ok = Is(s.values[k], k, 1.0 - k / 3.0, 0.5);
  Chk(ok, "a line running up the image reads green 1, 2/3, 1/3, 0 (the second row is the lower one)");
  const std::vector<Rgb3> quad = {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {4, 0, 0}};
  s = os::SampleImageLine(quad, 2, 2, 1.0, 1.0, 1.0, 1.0, 1);
  Chk(s.values.size() == 1 && Near(s.values[0].r, 1.75, 1e-12), "the centre of a 2 x 2 image 0, 1 / 2, 4 reads the bilinear mean 1.75");
  s = os::SampleImageLine(quad, 2, 2, 0.5, 1.0, 1.5, 1.0, 3);
  Chk(s.values.size() == 3 && Near(s.values[0].r, 1.0, 1e-12) && Near(s.values[1].r, 1.75, 1e-12) && Near(s.values[2].r, 2.5, 1e-12), "a line across the middle of that image reads 1, 1.75, 2.5 (mixing in x and in y)");
  const std::vector<Rgb3> nine = {{1, 0, 0}, {2, 0, 0}, {4, 0, 0}, {8, 0, 0}, {16, 0, 0}, {32, 0, 0}, {64, 0, 0}, {128, 0, 0}, {256, 0, 0}};
  s = os::SampleImageLine(nine, 3, 3, 1.2, 1.9, 1.2, 1.9, 1);
  Chk(s.values.size() == 1 && Near(s.values[0].r, 51.68, 1e-12), "inside a 3 x 3 image of powers of two the point (1.2, 1.9) mixes (8, 16, 64, 128) with the weights 0.7 and 0.4 to 51.68");
  s = os::SampleImageLine(nine, 3, 3, 2.6, 2.1, 2.6, 2.1, 1);
  Chk(s.values.size() == 1 && Near(s.values[0].r, 166.4, 1e-9), "the point (2.6, 2.1) at the lower right corner repeats the edge texels: 32 x 0.4 + 256 x 0.6 = 166.4");
  Chk(os::SampleImageLine({}, 4, 0, 0, 0, 1, 1, 2).values.empty() && os::SampleImageLine({}, 0, 2, 0, 0, 1, 1, 2).values.empty() && os::SampleImageLine({}, 0, 0, 0, 0, 1, 1, 2).values.empty() && os::SampleImageLine({}, -1, -1, 0, 0, 1, 1, 2).values.empty(), "an empty image of zero width or height gives no samples (the sizes match 0 but are not positive)");
  const std::vector<Rgb3> col = {{1, 0, 0}, {2, 0, 0}, {3, 0, 0}};
  s = os::SampleImageLine(col, 1, 3, 0.5, 1.5, 0.5, 2.0, 2);
  Chk(s.values.size() == 2 && Near(s.values[0].r, 2.0, 1e-12) && Near(s.values[1].r, 2.5, 1e-12), "an image one pixel wide is read down its single column (2 at the centre of the middle pixel, 2.5 half a pixel further)");
  s = os::SampleImageLine(col, 1, 3, 9.0, 0.5, 9.0, 0.5, 1);
  Chk(s.values.size() == 1 && Near(s.values[0].r, 1.0, 1e-12), "a point far right of a one-pixel-wide image repeats its column");
  Chk(os::SampleImageLine(img, 4, 2, 0, 0, 1, 1, 0).values.empty() && os::SampleImageLine(img, 4, 3, 0, 0, 1, 1, 4).values.empty() && os::SampleImageLine(img, 0, 2, 0, 0, 1, 1, 4).values.empty(),
      "a count below 1, a wrong image size or a non-positive size gives no samples");
}

// BLENDER-CENSUS-2048 (projection modes). Clauses: Flat gives (x, y) whatever the normal; Box takes the face of the largest absolute normal component (first of x, y, z on a tie) and
// reads +x (y, z), -x (-y, z), +y (-x, z), -y (x, z), +z (x, y), -z (x, -y); Sphere gives longitude u = atan2(y, x) / 2 pi + 1/2 and latitude v = atan2(z, hypot(x, y)) / pi + 1/2 (+x is
// (0.5, 0.5), +y (0.75, 0.5), -y (0.25, 0.5), -x (1, 0.5), +z (.., 1), -z (.., 0), a diagonal in the x-y plane at 45 degrees (0.625, 0.5), the elevation 45 degrees v = 0.75); the sphere
// map does not depend on the distance from the origin; Tube gives the same u and v = z + 1/2 whatever the radius.
D8_EXTRA_TEST(Sq26OutscapeProjectionModesMapPointsToImageCoordinates) {
  using os::ProjectionMode;
  auto P = [](ProjectionMode m, double x, double y, double z, double nx, double ny, double nz) { return os::ProjectImagePoint(m, x, y, z, nx, ny, nz); };
  auto same = [](const os::Uv& a, double u, double v) { return Near(a.u, u, 1e-12) && Near(a.v, v, 1e-12); };
  Chk(same(P(ProjectionMode::Flat, 0.3, -0.7, 5.0, 0, 0, 1), 0.3, -0.7) && same(P(ProjectionMode::Flat, 0.3, -0.7, 5.0, 1, 0, 0), 0.3, -0.7), "Flat gives (x, y) whatever the normal");
  const double x = 0.2, y = 0.3, z = 0.4;
  Chk(same(P(ProjectionMode::Box, x, y, z, 1, 0, 0), y, z), "Box +x face reads (y, z)");
  Chk(same(P(ProjectionMode::Box, x, y, z, -1, 0, 0), -y, z), "Box -x face reads (-y, z)");
  Chk(same(P(ProjectionMode::Box, x, y, z, 0, 1, 0), -x, z), "Box +y face reads (-x, z)");
  Chk(same(P(ProjectionMode::Box, x, y, z, 0, -1, 0), x, z), "Box -y face reads (x, z)");
  Chk(same(P(ProjectionMode::Box, x, y, z, 0, 0, 1), x, y), "Box +z face reads (x, y)");
  Chk(same(P(ProjectionMode::Box, x, y, z, 0, 0, -1), x, -y), "Box -z face reads (x, -y)");
  Chk(same(P(ProjectionMode::Box, x, y, z, 0.5, -0.8, 0.3), x, z), "the face follows the largest component: (0.5, -0.8, 0.3) is the -y face");
  Chk(same(P(ProjectionMode::Box, x, y, z, -0.2, 0.1, 0.9), x, y), "(-0.2, 0.1, 0.9) is the +z face");
  Chk(same(P(ProjectionMode::Box, x, y, z, 0, 0, 0), y, z) && same(P(ProjectionMode::Box, x, y, z, -0.0, 0, 0), -y, z), "the zero normal reads the +x face and a normal component of -0 counts as negative");
  Chk(same(P(ProjectionMode::Box, x, y, z, 0.1, 0.9, 0.3), -x, z) && same(P(ProjectionMode::Box, x, y, z, 0.1, -0.9, 0.3), x, z) && same(P(ProjectionMode::Box, x, y, z, -0.4, 0.2, 0.9), x, y) && same(P(ProjectionMode::Box, x, y, z, -0.4, 0.2, -0.9), x, -y) && same(P(ProjectionMode::Box, x, y, z, 0.9, 0.2, -0.3), y, z) && same(P(ProjectionMode::Box, x, y, z, -0.9, 0.2, 0.3), -y, z), "off-axis normals pick their dominant face on both signs");
  Chk(same(P(ProjectionMode::Box, x, y, z, 0.6, 0.6, 0.1), y, z) && same(P(ProjectionMode::Box, x, y, z, 0.1, 0.6, 0.6), -x, z) && same(P(ProjectionMode::Box, x, y, z, 0.6, 0.1, 0.6), y, z) && same(P(ProjectionMode::Box, x, y, z, 0.5, 0.5, 0.5), y, z), "on a tie the first of x, y, z wins");
  const double s2 = std::sqrt(0.5);
  Chk(same(P(ProjectionMode::Sphere, 1, 0, 0, 0, 0, 1), 0.5, 0.5) && same(P(ProjectionMode::Sphere, 0, 1, 0, 0, 0, 1), 0.75, 0.5) && same(P(ProjectionMode::Sphere, 0, -1, 0, 0, 0, 1), 0.25, 0.5), "Sphere: +x is (0.5, 0.5), +y (0.75, 0.5), -y (0.25, 0.5)");
  Chk(same(P(ProjectionMode::Sphere, -1, 0, 0, 0, 0, 1), 1.0, 0.5), "Sphere: -x is (1, 0.5)");
  Chk(same(P(ProjectionMode::Sphere, 0, 0, 1, 0, 0, 1), 0.5, 1.0) && same(P(ProjectionMode::Sphere, 0, 0, -1, 0, 0, 1), 0.5, 0.0), "Sphere: +z is v = 1 and -z is v = 0");
  Chk(same(P(ProjectionMode::Sphere, s2, s2, 0, 0, 0, 1), 0.625, 0.5) && same(P(ProjectionMode::Sphere, s2, 0, s2, 0, 0, 1), 0.5, 0.75) && same(P(ProjectionMode::Sphere, s2, 0, -s2, 0, 0, 1), 0.5, 0.25), "Sphere: 45 degrees of longitude is u = 0.625, 45 degrees of latitude v = 0.75 (and 0.25 below)");
  Chk(same(P(ProjectionMode::Sphere, 3 * s2, 3 * s2, 0, 0, 0, 1), 0.625, 0.5) && same(P(ProjectionMode::Sphere, 0, 0, 0, 0, 0, 1), 0.5, 0.5), "Sphere does not depend on the distance; the origin reads (0.5, 0.5)");
  Chk(same(P(ProjectionMode::Tube, 1, 0, 0.25, 0, 0, 1), 0.5, 0.75) && same(P(ProjectionMode::Tube, 0, 2, -0.5, 0, 0, 1), 0.75, 0.0) && same(P(ProjectionMode::Tube, -3, 0, 0.5, 0, 0, 1), 1.0, 1.0), "Tube: u is the longitude and v = z + 1/2 whatever the radius");
  Chk(!same(P(ProjectionMode::Tube, 1, 0, 0.25, 0, 0, 1), P(ProjectionMode::Sphere, 1, 0, 0.25, 0, 0, 1).u, P(ProjectionMode::Sphere, 1, 0, 0.25, 0, 0, 1).v), "negative control: tube and sphere differ above the equator");
}

// SKETCHUP-CENSUS-0325 (HLS picker). Clauses (the hexcone worked per colour by hand): (h, l, s) -> rgb: (0, 0.5, 1) red, (60) yellow, (120) green, (180) cyan, (240) blue, (300) magenta,
// (30, 0.5, 1) (1, 0.5, 0), (120, 0.25, 1) (0, 0.5, 0), (240, 0.5, 0.5) (0.25, 0.25, 0.75), (210, 0.4, 0.6) (0.16, 0.4, 0.64), (45, 0.8, 0.5) (0.9, 0.85, 0.7); l = 0 is black and
// l = 1 white for any hue and saturation; s = 0 is the grey l; hue wraps modulo 360 (360 = 0, -60 = 300, 420 = 60); saturation and lightness are limited to 0..1; the inverse gives
// those triples back (hue 0 and saturation 0 for greys, black and white), (1, 0, 0.5) is hue 330, and every colour of a grid survives the round trip.
D8_EXTRA_TEST(Sq26OutscapeHlsPickerConvertsBothWays) {
  using os::Hls;
  Chk(Is(os::HlsToRgb({0, 0.5, 1}), 1, 0, 0) && Is(os::HlsToRgb({60, 0.5, 1}), 1, 1, 0) && Is(os::HlsToRgb({120, 0.5, 1}), 0, 1, 0), "hue 0, 60, 120 at l = 0.5, s = 1 are red, yellow, green");
  Chk(Is(os::HlsToRgb({180, 0.5, 1}), 0, 1, 1) && Is(os::HlsToRgb({240, 0.5, 1}), 0, 0, 1) && Is(os::HlsToRgb({300, 0.5, 1}), 1, 0, 1), "hue 180, 240, 300 are cyan, blue, magenta");
  Chk(Is(os::HlsToRgb({30, 0.5, 1}), 1, 0.5, 0), "hue 30 is (1, 0.5, 0)");
  Chk(Is(os::HlsToRgb({120, 0.25, 1}), 0, 0.5, 0), "(120, 0.25, 1) is the dark green (0, 0.5, 0)");
  Chk(Is(os::HlsToRgb({240, 0.5, 0.5}), 0.25, 0.25, 0.75), "(240, 0.5, 0.5) is (0.25, 0.25, 0.75)");
  Chk(Is(os::HlsToRgb({210, 0.4, 0.6}), 0.16, 0.4, 0.64), "(210, 0.4, 0.6) is (0.16, 0.4, 0.64)");
  Chk(Is(os::HlsToRgb({45, 0.8, 0.5}), 0.9, 0.85, 0.7), "(45, 0.8, 0.5) is (0.9, 0.85, 0.7)");
  Chk(Is(os::HlsToRgb({77, 0, 1}), 0, 0, 0) && Is(os::HlsToRgb({77, 1, 1}), 1, 1, 1), "lightness 0 is black and lightness 1 white whatever hue and saturation");
  Chk(Is(os::HlsToRgb({200, 0.3, 0}), 0.3, 0.3, 0.3), "saturation 0 is the grey of the lightness");
  Chk(Is(os::HlsToRgb({360, 0.5, 1}), 1, 0, 0) && Is(os::HlsToRgb({-60, 0.5, 1}), 1, 0, 1) && Is(os::HlsToRgb({420, 0.5, 1}), 1, 1, 0) && Is(os::HlsToRgb({-720, 0.5, 1}), 1, 0, 0), "hue wraps modulo 360");
  Chk(Is(os::HlsToRgb({120, 0.5, 2.0}), 0, 1, 0) && Is(os::HlsToRgb({120, -1.0, 1.0}), 0, 0, 0) && Is(os::HlsToRgb({120, 2.0, 1.0}), 1, 1, 1) && Is(os::HlsToRgb({120, 0.5, -1.0}), 0.5, 0.5, 0.5), "saturation and lightness are limited to 0..1");
  auto h = os::RgbToHls({0.25, 0.25, 0.75});
  Chk(Near(h.h, 240, 1e-9) && Near(h.l, 0.5, 1e-12) && Near(h.s, 0.5, 1e-12), "(0.25, 0.25, 0.75) is (240, 0.5, 0.5)");
  h = os::RgbToHls({0, 0.5, 0});
  Chk(Near(h.h, 120, 1e-9) && Near(h.l, 0.25, 1e-12) && Near(h.s, 1.0, 1e-12), "(0, 0.5, 0) is (120, 0.25, 1)");
  h = os::RgbToHls({1, 0, 0.5});
  Chk(Near(h.h, 330, 1e-9) && Near(h.l, 0.5, 1e-12) && Near(h.s, 1.0, 1e-12), "(1, 0, 0.5) is hue 330 (the red sector below the axis wraps up)");
  h = os::RgbToHls({0.9, 0.85, 0.7});
  Chk(Near(h.h, 45, 1e-9) && Near(h.l, 0.8, 1e-12) && Near(h.s, 0.5, 1e-12), "(0.9, 0.85, 0.7) is (45, 0.8, 0.5)");
  const auto g = os::RgbToHls({0.3, 0.3, 0.3}), wh = os::RgbToHls({1, 1, 1}), bk = os::RgbToHls({0, 0, 0});
  Chk(Near(g.h, 0, 0) && Near(g.s, 0, 0) && Near(g.l, 0.3, 1e-12) && Near(wh.s, 0, 0) && Near(wh.l, 1, 1e-12) && Near(bk.s, 0, 0) && Near(bk.l, 0, 1e-12), "greys, white and black have hue 0 and saturation 0");
  bool round = true;
  for (int hi = 0; hi < 360; hi += 15)
    for (int li = 1; li < 10; ++li)
      for (int si = 1; si <= 10; ++si) {
        const Hls in{static_cast<double>(hi), li / 10.0, si / 10.0};
        const Hls out = os::RgbToHls(os::HlsToRgb(in));
        round = round && Near(out.h, in.h, 1e-7) && Near(out.l, in.l, 1e-12) && Near(out.s, in.s, 1e-9);
      }
  Chk(round, "every colour of a grid of hues, lightnesses and saturations survives the round trip");
  Chk(!Is(os::HlsToRgb({120, 0.5, 1}), 0, 0, 1), "negative control: hue 120 is not blue");
}

// HONEYBEE-5346 (false colour). Clauses: the legend of a linear range 0..100 with 5 segments is 0, 20, 40, 60, 80, 100 and of a log range 1..1000 with 3 segments 1, 10, 100, 1000; a
// value is in segment floor((v - min) / (max - min) n) (values 10, 30, 50, 90 are segments 0, 1, 2, 4; 19.9 and 20.1 are 0 and 1), below the range the first and above (and at) the
// maximum the last; on the log axis 5, 15, 150 are 0, 1, 2, 0.5, 0, -3 the first and 1e6 the last; a value that is not a number, no segments, max not above min and a log scale with a
// minimum of 0 give -1; the spectrum palette of 5 segments is blue, cyan, green, yellow, red and of 7 segments the second is (0, 2/3, 1); the grey palette of 5 segments is 0, 1/4, 1/2, 3/4, 1;
// a single segment is blue (spectrum) or black (grey); the picture of a 4 x 2 image without contours shows the colour of each pixel's segment, a NaN pixel black, and with contours a
// pixel whose segment differs from the pixel to its right or the one below is white (the last column and row compare only with their other neighbour); a wrong image size or settings that
// do not make sense give an empty picture.
D8_EXTRA_TEST(Sq26OutscapeFalseColourMapsValuesToLegendSegments) {
  os::FalseColourSettings lin;
  lin.minValue = 0.0; lin.maxValue = 100.0; lin.segments = 5;
  os::FalseColourSettings lg;
  lg.minValue = 1.0; lg.maxValue = 1000.0; lg.segments = 3; lg.logScale = true;
  const auto l1 = os::FalseColourLegend(lin), l2 = os::FalseColourLegend(lg);
  bool legend = l1.size() == 6 && l2.size() == 4;
  for (int i = 0; legend && i < 6; ++i) legend = Near(l1[i], 20.0 * i, 1e-9);
  const double want[4] = {1, 10, 100, 1000};
  for (int i = 0; legend && i < 4; ++i) legend = Near(l2[i], want[i], 1e-9 * want[i]);
  Chk(legend, "the legend is 0, 20, ..., 100 on the linear axis and 1, 10, 100, 1000 on the log axis");
  Chk(os::FalseColourSegment(10, lin) == 0 && os::FalseColourSegment(30, lin) == 1 && os::FalseColourSegment(50, lin) == 2 && os::FalseColourSegment(90, lin) == 4, "10, 30, 50, 90 are segments 0, 1, 2, 4");
  Chk(os::FalseColourSegment(19.9, lin) == 0 && os::FalseColourSegment(20.1, lin) == 1 && os::FalseColourSegment(79.9, lin) == 3 && os::FalseColourSegment(80.1, lin) == 4, "the boundaries are at 20 and 80");
  Chk(os::FalseColourSegment(0, lin) == 0 && os::FalseColourSegment(100, lin) == 4 && os::FalseColourSegment(-5, lin) == 0 && os::FalseColourSegment(1e9, lin) == 4 && os::FalseColourSegment(std::numeric_limits<double>::infinity(), lin) == 4 && os::FalseColourSegment(-std::numeric_limits<double>::infinity(), lin) == 0, "below the range is the first segment, the maximum and above it the last");
  Chk(os::FalseColourSegment(5, lg) == 0 && os::FalseColourSegment(15, lg) == 1 && os::FalseColourSegment(150, lg) == 2 && os::FalseColourSegment(0.5, lg) == 0 && os::FalseColourSegment(0, lg) == 0 && os::FalseColourSegment(-3, lg) == 0 && os::FalseColourSegment(1e6, lg) == 2, "on the log axis 5, 15, 150 are segments 0, 1, 2; values at or below the minimum, zero and negative are 0; 1e6 is the last");
  Chk(os::FalseColourSegment(kNaN, lin) == -1 && os::FalseColourSegment(kNaN, lg) == -1, "a value that is not a number is -1");
  os::FalseColourSettings bad = lin;
  bad.segments = 0;
  Chk(os::FalseColourSegment(10, bad) == -1 && os::FalseColourLegend(bad).empty(), "no segments is refused");
  bad = lin; bad.maxValue = 0.0;
  Chk(os::FalseColourSegment(10, bad) == -1 && os::FalseColourLegend(bad).empty(), "a maximum equal to the minimum is refused");
  bad = lin; bad.maxValue = -1.0;
  Chk(os::FalseColourSegment(10, bad) == -1, "a maximum below the minimum is refused");
  bad = lg; bad.minValue = 0.0;
  Chk(os::FalseColourSegment(10, bad) == -1 && os::FalseColourLegend(bad).empty(), "a log scale with a minimum of 0 is refused");
  bad = lin; bad.minValue = -10.0;
  Chk(os::FalseColourSegment(-10, bad) == 0 && os::FalseColourSegment(45, bad) == 2 && os::FalseColourSegment(60, bad) == 3 && os::FalseColourLegend(bad).size() == 6, "a linear range may start below 0 (-10..100: 45 is segment 2, 60 segment 3)");
  const Rgb3 want5[5] = {{0, 0, 1}, {0, 1, 1}, {0, 1, 0}, {1, 1, 0}, {1, 0, 0}};
  bool pal = true;
  for (int k = 0; k < 5; ++k) pal = pal && Is(os::FalseColourOfSegment(k, lin), want5[k].r, want5[k].g, want5[k].b, 1e-12);
  Chk(pal, "the spectrum palette of 5 segments is blue, cyan, green, yellow, red");
  os::FalseColourSettings seven = lin;
  seven.segments = 7;
  Chk(Is(os::FalseColourOfSegment(1, seven), 0.0, 2.0 / 3.0, 1.0, 1e-12) && Is(os::FalseColourOfSegment(0, seven), 0, 0, 1) && Is(os::FalseColourOfSegment(6, seven), 1, 0, 0), "with 7 segments the second colour is (0, 2/3, 1) (hue 200)");
  Chk(Is(os::FalseColourOfSegment(-4, lin), 0, 0, 1) && Is(os::FalseColourOfSegment(9, lin), 1, 0, 0), "a segment outside the range is limited to it");
  os::FalseColourSettings grey = lin;
  grey.palette = os::FalseColourSettings::Palette::Grey;
  bool gp = true;
  for (int k = 0; k < 5; ++k) gp = gp && Is(os::FalseColourOfSegment(k, grey), k / 4.0, k / 4.0, k / 4.0);
  Chk(gp, "the grey palette of 5 segments is 0, 1/4, 1/2, 3/4, 1");
  os::FalseColourSettings one = lin;
  one.segments = 1;
  os::FalseColourSettings oneGrey = one;
  oneGrey.palette = os::FalseColourSettings::Palette::Grey;
  Chk(Is(os::FalseColourOfSegment(0, one), 0, 0, 1) && Is(os::FalseColourOfSegment(0, oneGrey), 0, 0, 0), "a single segment is blue (spectrum) or black (grey)");
  const std::vector<double> lum = {10, 30, 50, 90, 12, 31, 52, 95};
  auto img = os::FalseColourImage(lum, 4, 2, lin, false);
  Chk(img.size() == 8 && Is(img[0], 0, 0, 1) && Is(img[1], 0, 1, 1) && Is(img[2], 0, 1, 0) && Is(img[3], 1, 0, 0) && Is(img[4], 0, 0, 1) && Is(img[5], 0, 1, 1) && Is(img[6], 0, 1, 0) && Is(img[7], 1, 0, 0), "without contours each pixel shows the colour of its segment");
  img = os::FalseColourImage(lum, 4, 2, lin, true);
  // segments: row 0: 0 1 2 4, row 1: 0 1 2 4. Right neighbours differ for x = 0, 1, 2 in both rows; the last column has none; rows are equal vertically.
  Chk(img.size() == 8 && Is(img[0], 1, 1, 1) && Is(img[1], 1, 1, 1) && Is(img[2], 1, 1, 1) && Is(img[3], 1, 0, 0) && Is(img[4], 1, 1, 1) && Is(img[5], 1, 1, 1) && Is(img[6], 1, 1, 1) && Is(img[7], 1, 0, 0), "with contours a pixel whose right neighbour is in another segment is white; the last column keeps its colour");
  const std::vector<double> stack = {10, 10, 10, 50, 50, 50};
  img = os::FalseColourImage(stack, 3, 2, lin, true);
  Chk(img.size() == 6 && Is(img[0], 1, 1, 1) && Is(img[1], 1, 1, 1) && Is(img[2], 1, 1, 1) && Is(img[3], 0, 1, 0) && Is(img[4], 0, 1, 0) && Is(img[5], 0, 1, 0), "a boundary between two rows whitens the upper row only (the pixel below is the neighbour, the lower row has none)");
  img = os::FalseColourImage(lum, 4, 2, lin, true);
  const std::vector<double> flat = {10, 11, 12, 13};
  Chk(os::FalseColourImage(flat, 2, 2, lin, true).size() == 4 && Is(os::FalseColourImage(flat, 2, 2, lin, true)[1], 0, 0, 1), "pixels of one segment draw no contour");
  const std::vector<double> withNan = {10, kNaN};
  img = os::FalseColourImage(withNan, 2, 1, lin, false);
  Chk(img.size() == 2 && Is(img[0], 0, 0, 1) && Is(img[1], 0, 0, 0), "a NaN pixel is black");
  Chk(os::FalseColourImage(lum, 3, 2, lin, false).empty() && os::FalseColourImage(lum, 0, 2, lin, false).empty(), "a wrong image size gives an empty picture");
  bad = lin; bad.segments = 0;
  Chk(os::FalseColourImage(lum, 4, 2, bad, false).empty(), "settings that do not make sense give an empty picture");
}

// BLENDER-CENSUS-2185 (film filter). Clauses: the weight at distance x for radius r: Box 1 up to and including r, 0 beyond; Gaussian exp(-x^2 / (2 sigma^2)) with sigma = r / 3 (r = 3:
// w(1) = exp(-1/2), w(2) = exp(-2), w(3) = exp(-4.5), 0 beyond); Blackman-Harris with a = pi x / r (r = 2: w(0) = 1, w(1) = 0.35875 - 0.14128, w(2) = 0.35875 - 0.48829 + 0.14128 - 0.01168 =
// 0.00006, 0 beyond); the weight is even in x; a radius of 0 or below passes only x = 0. The filtered image: a constant image stays constant everywhere including the edges for every
// filter; the impulse response of an interior pixel is w(dx) w(dy) over the squared sum of the 1-D weights (box r = 1: 1/9 on the 3 x 3 block; Gaussian r = 2 computed per offset),
// which adds up to 1; at the edges the missing pixels are left out (3 x 3 image 1..9, box r = 1: centre 5, corner (0, 0) 3, edge (1, 0) 3.5; 3 x 1 image 0, 3, 6 gives 1.5, 3, 4.5); a
// radius below 1 leaves the image as it is; a wrong image size gives nothing; Gaussian and box differ on a non-constant image.
D8_EXTRA_TEST(Sq26OutscapeFilmFilterWeightsAndReconstruction) {
  using os::FilmFilter;
  Chk(os::FilmFilterWeight(FilmFilter::Box, 0.0, 1.5) == 1.0 && os::FilmFilterWeight(FilmFilter::Box, 1.5, 1.5) == 1.0 && os::FilmFilterWeight(FilmFilter::Box, -1.5, 1.5) == 1.0 && os::FilmFilterWeight(FilmFilter::Box, 1.5001, 1.5) == 0.0, "Box: weight 1 up to and including the radius, 0 beyond");
  Chk(Near(os::FilmFilterWeight(FilmFilter::Gaussian, 0, 3), 1.0, 1e-15) && Near(os::FilmFilterWeight(FilmFilter::Gaussian, 1, 3), std::exp(-0.5), 1e-12) && Near(os::FilmFilterWeight(FilmFilter::Gaussian, 2, 3), std::exp(-2.0), 1e-12) && Near(os::FilmFilterWeight(FilmFilter::Gaussian, 3, 3), std::exp(-4.5), 1e-12) && os::FilmFilterWeight(FilmFilter::Gaussian, 3.0001, 3) == 0.0, "Gaussian of radius 3: sigma 1, w(1) = exp(-1/2), w(2) = exp(-2), w(3) = exp(-4.5), 0 beyond");
  Chk(Near(os::FilmFilterWeight(FilmFilter::Gaussian, 1, 6), std::exp(-1.0 / 8.0), 1e-12), "Gaussian of radius 6: sigma 2, w(1) = exp(-1/8)");
  Chk(Near(os::FilmFilterWeight(FilmFilter::BlackmanHarris, 0, 2), 1.0, 1e-12) && Near(os::FilmFilterWeight(FilmFilter::BlackmanHarris, 1, 2), 0.35875 - 0.14128, 1e-12) && Near(os::FilmFilterWeight(FilmFilter::BlackmanHarris, 2, 2), 0.00006, 1e-12) && os::FilmFilterWeight(FilmFilter::BlackmanHarris, 2.01, 2) == 0.0, "Blackman-Harris of radius 2: w(0) = 1, w(1) = 0.21747, w(2) = 0.00006, 0 beyond");
  Chk(Near(os::FilmFilterWeight(FilmFilter::BlackmanHarris, 0.5, 2), 0.35875 + 0.48829 * std::sqrt(0.5) + 0.0 - 0.01168 * std::sqrt(0.5), 1e-12), "Blackman-Harris at x = r / 4 (a = pi / 4: cos 1/sqrt2, cos(pi/2) = 0, cos(3pi/4) = -1/sqrt2)");
  bool even = true;
  for (FilmFilter f : {FilmFilter::Box, FilmFilter::Gaussian, FilmFilter::BlackmanHarris}) even = even && Near(os::FilmFilterWeight(f, -0.7, 2.0), os::FilmFilterWeight(f, 0.7, 2.0), 1e-15);
  Chk(even, "the weight is even in x");
  Chk(os::FilmFilterWeight(FilmFilter::Gaussian, 0.0, 0.0) == 1.0 && os::FilmFilterWeight(FilmFilter::Gaussian, 0.1, 0.0) == 0.0 && os::FilmFilterWeight(FilmFilter::Box, 0.0, -2.0) == 1.0 && os::FilmFilterWeight(FilmFilter::Box, 1.0, -2.0) == 0.0, "a radius of 0 or below passes only x = 0");
  for (FilmFilter f : {FilmFilter::Box, FilmFilter::Gaussian, FilmFilter::BlackmanHarris}) {
    const auto out = os::FilmFilterImage(std::vector<double>(35, 0.37), 7, 5, f, 2.0);
    bool flat = out.size() == 35;
    for (double v : out) flat = flat && Near(v, 0.37, 1e-12);
    Chk(flat, "a constant image stays constant everywhere, edges included");
  }
  std::vector<double> imp(81, 0.0);
  imp[4 * 9 + 4] = 1.0;
  auto box = os::FilmFilterImage(imp, 9, 9, FilmFilter::Box, 1.0);
  bool boxOk = box.size() == 81;
  for (int y = 0; boxOk && y < 9; ++y)
    for (int x = 0; boxOk && x < 9; ++x) boxOk = Near(box[y * 9 + x], (std::abs(x - 4) <= 1 && std::abs(y - 4) <= 1) ? 1.0 / 9.0 : 0.0, 1e-12);
  Chk(boxOk, "the impulse response of the box filter of radius 1 is 1/9 on the 3 x 3 block");
  auto gauss = os::FilmFilterImage(imp, 9, 9, FilmFilter::Gaussian, 2.0);
  const double sig = 2.0 / 3.0;
  const double g1[3] = {1.0, std::exp(-1.0 / (2 * sig * sig)), std::exp(-4.0 / (2 * sig * sig))};
  const double sum1 = g1[0] + 2 * g1[1] + 2 * g1[2];
  bool gOk = gauss.size() == 81;
  double all = 0.0;
  for (int y = 0; gOk && y < 9; ++y)
    for (int x = 0; gOk && x < 9; ++x) {
      const int ax = std::abs(x - 4), ay = std::abs(y - 4);
      const double expect = (ax <= 2 && ay <= 2) ? g1[ax] * g1[ay] / (sum1 * sum1) : 0.0;
      gOk = Near(gauss[y * 9 + x], expect, 1e-12);
      all += gauss[y * 9 + x];
    }
  Chk(gOk && Near(all, 1.0, 1e-12), "the Gaussian impulse response of radius 2 is w(dx) w(dy) / (sum of w)^2 and adds up to 1");
  auto bh = os::FilmFilterImage(imp, 9, 9, FilmFilter::BlackmanHarris, 2.0);
  const double b1[3] = {1.0, 0.35875 - 0.14128, 0.00006};
  const double bsum = b1[0] + 2 * b1[1] + 2 * b1[2];
  Chk(Near(bh[4 * 9 + 4], 1.0 / (bsum * bsum), 1e-9) && Near(bh[4 * 9 + 5], b1[1] / (bsum * bsum), 1e-9) && Near(bh[3 * 9 + 5], b1[1] * b1[1] / (bsum * bsum), 1e-9), "the Blackman-Harris response at the centre, one pixel aside and diagonal follows the window values");
  std::vector<double> nine(9);
  for (int i = 0; i < 9; ++i) nine[i] = i + 1;
  const auto m = os::FilmFilterImage(nine, 3, 3, FilmFilter::Box, 1.0);
  Chk(m.size() == 9 && Near(m[4], 5.0, 1e-12) && Near(m[0], 3.0, 1e-12) && Near(m[1], 3.5, 1e-12) && Near(m[8], 7.0, 1e-12) && Near(m[3], 4.5, 1e-12), "at the edges the missing pixels are left out: centre 5, corner 3, top edge 3.5, opposite corner 7, left edge 4.5");
  const auto line = os::FilmFilterImage({0.0, 3.0, 6.0}, 3, 1, FilmFilter::Box, 1.0);
  Chk(line.size() == 3 && Near(line[0], 1.5, 1e-12) && Near(line[1], 3.0, 1e-12) && Near(line[2], 4.5, 1e-12), "a 3 x 1 image 0, 3, 6 gives 1.5, 3, 4.5");
  const auto same = os::FilmFilterImage(nine, 3, 3, FilmFilter::Gaussian, 0.9);
  const auto same0 = os::FilmFilterImage(nine, 3, 3, FilmFilter::Box, 0.0);
  Chk(same == nine && same0 == nine, "a radius below 1 leaves the image as it is");
  Chk(os::FilmFilterImage(nine, 3, 2, FilmFilter::Box, 1.0).empty() && os::FilmFilterImage(nine, 0, 3, FilmFilter::Box, 1.0).empty(), "a wrong image size gives nothing");
  const auto gm = os::FilmFilterImage(nine, 3, 3, FilmFilter::Gaussian, 1.0);
  Chk(!Near(gm[4], m[4], 1e-12) || !Near(gm[0], m[0], 1e-12), "negative control: the Gaussian of radius 1 does not give the box mean on a non-constant image");
}
