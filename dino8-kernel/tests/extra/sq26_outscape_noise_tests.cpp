// SQ26 outscape: improved noise, marble and tile textures. Functions under test: dino8/kernel/outscape_sq26_noise.h. Rows: D8-RHINO-CENSUS-0509 (marble), D8-RHINO-CENSUS-0518 (tile).
// Oracles: the value of Perlin's reference implementation at (3.14, 42, 7), 0.13691995878400012 (published with the 2002 reference code), further noise values from an independent
// re-implementation of the published algorithm in Python (copied into the test as constants), the lattice and period properties of the noise, the closed form of a sine band pattern,
// and the floor arithmetic of tiles worked by hand.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq26_noise.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Rgb3;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
const double kTwoPi = 6.283185307179586;

}  // namespace

// Noise (support of the marble row). Clauses: the permutation table holds each of 0..255 once; the noise at (3.14, 42, 7) is Perlin's published 0.13691995878400012; at (0.25, 0.75, 0.5)
// -0.16791534423828125, at (6.28, 84, 14) 0.3405650411520003, at (-1.3, 2.7, 0.9) 0.0682853161116671, at (12.5, 3.25, 100.125) -0.29597923904657364 (Python re-implementation), and a table of 40 further points of that re-implementation; zero at every integer
// lattice point (also negative ones); period 256 along each axis; |noise| <= 1 on a grid of 21^3 points with a mean near 0 and a spread (not constant); a step of 0.01 changes it by at most 0.1.
D8_EXTRA_TEST(Sq26OutscapeImprovedNoiseMatchesTheReferenceImplementation) {
  std::set<int> seen;
  for (int i = 0; i < 256; ++i) seen.insert(os::kPerlinPermutation[i]);
  Chk(seen.size() == 256 && *seen.begin() == 0 && *seen.rbegin() == 255, "the permutation table holds each of 0..255 once");
  Chk(Near(os::ImprovedNoise(3.14, 42, 7), 0.13691995878400012, 1e-14), "the noise at (3.14, 42, 7) is the published reference value 0.13691995878400012");
  Chk(!Near(os::ImprovedNoise(3.15, 42, 7), 0.13691995878400012, 1e-6) && !Near(os::ImprovedNoise(3.14, 42.5, 7), 0.13691995878400012, 1e-6), "negative control: a neighbouring point has another value");
  Chk(Near(os::ImprovedNoise(0.25, 0.75, 0.5), -0.16791534423828125, 1e-14) && Near(os::ImprovedNoise(6.28, 84, 14), 0.3405650411520003, 1e-13), "the values at (0.25, 0.75, 0.5) and (6.28, 84, 14) equal the independent re-implementation");
  Chk(Near(os::ImprovedNoise(-1.3, 2.7, 0.9), 0.0682853161116671, 1e-13) && Near(os::ImprovedNoise(12.5, 3.25, 100.125), -0.29597923904657364, 1e-13), "negative and large coordinates equal the re-implementation too");
  static const double table[40][4] = {{9.892, -11.89, -11.794, 0.20470707010947833}, {4.03, -17.73, 11.053, -0.0826216253835662}, {10.576, -18.331, 7.336, 0.03548374423996602}, {0.109, 5.418, 18.149, 0.02930901668577998}, {19.47, -3.634, 13.766, -0.31097257059753364}, {11.452, 18.87, -18.848, -0.029297566286719257}, {17.516, -11.109, -14.824, 0.458546896343621}, {3.898, 13.554, 18.267, 0.0044527392632180175}, {-5.429, 13.108, -18.768, -0.07990412492036604}, {18.74, -8.262, 1.74, -0.5515368460332245}, {-15.027, -18.247, -19.692, 0.3862573521765954}, {4.006, 2.445, 12.638, 0.20540306732596092}, {14.046, -3.062, 13.894, -0.09579304463812599}, {-11.971, 15.236, -9.978, -0.26070184402686647}, {17.59, -4.628, -2.877, -0.47221011875267654}, {0.733, -17.643, -17.004, -0.24441321710906583}, {1.798, 8.564, -18.21, -0.5572831004008563}, {-3.73, -5.201, 11.246, 0.06944786299507766}, {19.617, -16.376, 1.748, -0.06827464840973968}, {-15.833, 11.35, 17.689, 0.09011080787228529}, {8.259, 3.262, -18.379, -0.169766601227822}, {-16.149, -10.413, -16.731, -0.1110184831669373}, {-14.649, 18.373, -6.083, -0.12107910249864873}, {16.274, 10.433, 11.016, 0.35247130524561143}, {16.514, 7.916, -6.094, 0.18760174257306672}, {-1.213, -4.397, -18.708, -0.009485093068915082}, {-18.236, 2.704, 0.91, 0.0756424755581202}, {18.897, 4.824, 12.748, 0.34668338303563695}, {-0.94, 3.281, 12.622, 0.3176113451816697}, {-18.637, -19.234, -2.815, 0.29523792172376295}, {-8.312, -2.876, -17.44, -0.20176708817771988}, {-13.244, -16.062, 4.349, -0.2222690614088945}, {-18.678, -19.18, 7.228, -0.2932267463184292}, {-3.068, -19.089, 17.617, -0.3108913915641193}, {-0.376, 17.483, 5.942, 0.14115338927439502}, {1.877, -4.192, -15.975, 0.17462342041256876}, {18.632, -2.414, -7.755, -0.3974453838055826}, {-14.181, 3.831, 19.329, -0.1280600215252805}, {-3.927, 12.282, 7.994, -0.2266045867538959}, {0.604, 6.134, 9.294, 0.12942040202311253}};
  bool all = true;
  for (const auto& row : table) all = all && Near(os::ImprovedNoise(row[0], row[1], row[2]), row[3], 1e-13);
  Chk(all, "40 points of a grid from -20 to 20 (all 16 gradient directions occur among their corners) equal the independent Python re-implementation to 1e-13");
  bool lattice = true;
  for (int i = -3; i <= 3; ++i)
    for (int j = -3; j <= 3; ++j)
      for (int k = -3; k <= 3; ++k) lattice = lattice && Near(os::ImprovedNoise(i, j, k), 0.0, 1e-15);
  Chk(lattice && Near(os::ImprovedNoise(259, -1000, 77), 0.0, 1e-15), "the noise is zero at every integer lattice point");
  bool period = true;
  for (int t = 0; t < 25; ++t) {
    const double x = 0.37 * t - 3.1, y = 1.13 * t + 0.2, z = 0.71 * t - 5.5;
    const double n = os::ImprovedNoise(x, y, z);
    period = period && Near(os::ImprovedNoise(x + 256, y, z), n, 1e-9) && Near(os::ImprovedNoise(x, y - 256, z), n, 1e-9) && Near(os::ImprovedNoise(x, y, z + 512), n, 1e-9);
  }
  Chk(period, "the noise repeats with the period 256 along each axis");
  int differs = 0;
  for (int t = 0; t < 25; ++t) {
    const double x = 0.37 * t - 3.1, y = 1.13 * t + 0.2, z = 0.71 * t - 5.5;
    const double n = os::ImprovedNoise(x, y, z);
    if (!Near(os::ImprovedNoise(x + 128, y, z), n, 1e-6) && !Near(os::ImprovedNoise(x, y + 128, z), n, 1e-6) && !Near(os::ImprovedNoise(x, y, z + 128), n, 1e-6)) ++differs;
  }
  Chk(differs >= 20, "negative control: a shift of 128 (half the period) along an axis changes the noise at most points");
  double sum = 0.0, sumsq = 0.0, mx = 0.0;
  int count = 0;
  bool slow = true;
  for (int i = 0; i <= 20; ++i)
    for (int j = 0; j <= 20; ++j)
      for (int k = 0; k <= 20; ++k) {
        const double x = i * 0.337 + 0.11, y = j * 0.291 + 0.07, z = k * 0.313 + 0.19;
        const double n = os::ImprovedNoise(x, y, z);
        sum += n;
        sumsq += n * n;
        mx = std::max(mx, std::fabs(n));
        ++count;
        slow = slow && std::fabs(os::ImprovedNoise(x + 0.01, y, z) - n) <= 0.1 && std::fabs(os::ImprovedNoise(x, y + 0.01, z) - n) <= 0.1 && std::fabs(os::ImprovedNoise(x, y, z + 0.01) - n) <= 0.1;
      }
  Chk(mx <= 1.0 && std::fabs(sum / count) < 0.05 && sumsq / count > 0.01, "on a 21^3 grid |noise| <= 1, the mean is near 0 and the spread is real");
  Chk(slow, "a step of 0.01 along any axis changes the noise by at most 0.1");
}

// CENSUS-0509 (marble). Clauses: with strength 0 the veins are straight bands: the value is 1/2 + 1/2 sin(2 pi frequency scale x) whatever y and z are (x = 0: 0.5; 0.25: 1; 0.75: 0; 0.125: 0.85355;
// frequency 2 at x = 0.125 is 1); the colour is the stone colour at value 0, the vein colour at 1 and the mean at 0.5 (stone (0.8, 0.7, 0.6), vein (0.2, 0.1, 0): (0.5, 0.4, 0.3)); scale 2 at p equals scale 1
// at 2p; with strength 2, frequency 1/4 and one octave at (3.14, 42, 7) the value is 1/2 + 1/2 sin(2 pi (0.785 + 2 x 0.13691995878400012)) (published noise value); with two octaves the turbulence adds
// |noise(6.28, 84, 14)| / 2 = 0.3405650411520003 / 2; octaves 0 or below count as 1; the strength changes the colour there (negative control); every colour of 1000 points lies between the stone and the vein colour in
// every channel; with strength 1 the value differs from the straight band at some points (veins are bent by the noise).
D8_EXTRA_TEST(Sq26OutscapeMarbleVeinsFollowTheSineOfTheTurbulence) {
  os::MarbleSettings m;
  m.strength = 0.0;
  Chk(Near(os::MarbleVeinValue(m, 0.0, 5.5, -2.0), 0.5, 1e-12) && Near(os::MarbleVeinValue(m, 0.25, 0.0, 0.0), 1.0, 1e-12) && Near(os::MarbleVeinValue(m, 0.75, 9.0, 9.0), 0.0, 1e-12) && Near(os::MarbleVeinValue(m, 0.125, 1.0, 1.0), 0.5 + 0.5 * std::sin(kTwoPi / 8), 1e-12), "straight bands: 0.5 at x = 0, 1 at 0.25, 0 at 0.75, 0.85355 at 0.125 whatever y and z are");
  m.frequency = 2.0;
  Chk(Near(os::MarbleVeinValue(m, 0.125, 0.0, 0.0), 1.0, 1e-12) && Near(os::MarbleVeinValue(m, 0.25, 0.0, 0.0), 0.5, 1e-12), "frequency 2 doubles the band rate: x = 0.125 gives 1, x = 0.25 gives 0.5");
  m.frequency = 1.0;
  m.stone = {0.8, 0.7, 0.6};
  m.vein = {0.2, 0.1, 0.0};
  const Rgb3 s0 = os::MarbleColour(m, 0.75, 0, 0), s1 = os::MarbleColour(m, 0.25, 0, 0), sh = os::MarbleColour(m, 0.0, 0, 0);
  Chk(Near(s0.r, 0.8, 1e-12) && Near(s0.g, 0.7, 1e-12) && Near(s0.b, 0.6, 1e-12) && Near(s1.r, 0.2, 1e-12) && Near(s1.g, 0.1, 1e-12) && Near(s1.b, 0.0, 1e-12) && Near(sh.r, 0.5, 1e-12) && Near(sh.g, 0.4, 1e-12) && Near(sh.b, 0.3, 1e-12), "the colour is the stone colour at value 0, the vein colour at 1 and their mean at 0.5");
  os::MarbleSettings a, b;
  a.scale = 2.0; a.strength = 1.5; a.octaves = 3; a.frequency = 0.7;
  b = a;
  b.scale = 1.0;
  Chk(Near(os::MarbleVeinValue(a, 0.31, 0.62, 0.17), os::MarbleVeinValue(b, 0.62, 1.24, 0.34), 1e-12), "scale 2 at p equals scale 1 at 2p");
  os::MarbleSettings t;
  t.strength = 2.0; t.frequency = 0.25; t.octaves = 1;
  const double want1 = 0.5 + 0.5 * std::sin(kTwoPi * (0.25 * 3.14 + 2.0 * 0.13691995878400012));
  Chk(Near(os::MarbleVeinValue(t, 3.14, 42, 7), want1, 1e-12), "strength 2, frequency 1/4, one octave at (3.14, 42, 7) uses the published noise value 0.13691995878400012");
  t.octaves = 2;
  const double want2 = 0.5 + 0.5 * std::sin(kTwoPi * (0.25 * 3.14 + 2.0 * (0.13691995878400012 + 0.3405650411520003 / 2.0)));
  Chk(Near(os::MarbleVeinValue(t, 3.14, 42, 7), want2, 1e-12) && !Near(want1, want2, 1e-3), "two octaves add |noise(2q)| / 2 (0.3405650411520003 / 2) to the turbulence");
  os::MarbleSettings neg1;
  neg1.strength = 2.0; neg1.frequency = 0.25; neg1.octaves = 1;
  const double wantNeg = 0.5 + 0.5 * std::sin(kTwoPi * (0.25 * 0.25 + 2.0 * 0.16791534423828125));
  Chk(Near(os::MarbleVeinValue(neg1, 0.25, 0.75, 0.5), wantNeg, 1e-12), "where the noise is negative (-0.16791534423828125 at (0.25, 0.75, 0.5)) the turbulence takes its absolute value");
  os::MarbleSettings z = t;
  z.octaves = 0;
  os::MarbleSettings neg = t;
  neg.octaves = -4;
  Chk(Near(os::MarbleVeinValue(z, 3.14, 42, 7), want1, 1e-12) && Near(os::MarbleVeinValue(neg, 3.14, 42, 7), want1, 1e-12), "octaves 0 or below count as one octave");
  os::MarbleSettings flat = t;
  flat.strength = 0.0;
  Chk(!Near(os::MarbleVeinValue(flat, 3.14, 42, 7), want1, 1e-3), "negative control: strength 0 gives another value at the same point");
  os::MarbleSettings w;
  w.stone = {0.8, 0.7, 0.6}; w.vein = {0.2, 0.1, 0.0}; w.strength = 1.0; w.octaves = 3; w.frequency = 1.3; w.scale = 1.7;
  bool within = true;
  int bent = 0;
  os::MarbleSettings straight = w;
  straight.strength = 0.0;
  for (int i = 0; i < 1000; ++i) {
    const double x = 0.113 * i - 20.0, y = 0.071 * i + 3.0, zz = 0.029 * i - 1.0;
    const Rgb3 c = os::MarbleColour(w, x, y, zz);
    within = within && c.r >= 0.2 - 1e-12 && c.r <= 0.8 + 1e-12 && c.g >= 0.1 - 1e-12 && c.g <= 0.7 + 1e-12 && c.b >= -1e-12 && c.b <= 0.6 + 1e-12;
    if (!Near(os::MarbleVeinValue(w, x, y, zz), os::MarbleVeinValue(straight, x, y, zz), 1e-3)) ++bent;
  }
  Chk(within, "every colour of 1000 points lies between the stone and the vein colour in every channel");
  Chk(bent > 500, "with strength 1 the veins differ from the straight bands at most points");
}

// CENSUS-0518 (tile). Clauses (repeat 4 x 2): (0.3, 0.3) is tile (1, 0) at local (0.2, 0.6); u = -0.1 is tile -1 at local 0.6; u = 0.25 starts tile 1 (local 0) while 0.25 - 1e-9 is still tile 0 near local 1; u = 1 is
// tile 4 at local 0; v = -1.5 is tile -3 at local 0; with mirror, odd tiles are flipped in their own direction: (0.3, 0.3) gives local (0.8, 0.6) and tile index as before, (0.55, 0.6) gives (0.2, 0.8) (tile (2, 1)), u = -0.1
// gives local 0.4; mirrored coordinates are continuous across tile edges (also at negative ones: u = -0.25 +- 1e-7 and 0.5 +- 1e-7); without mirror the local coordinate repeats with the period 1 / repeat; counts below 1
// count as 1 (u = 1.3 is tile 1 at local 0.3); a NaN coordinate gives tile 0, local 0 in its own direction only.
D8_EXTRA_TEST(Sq26OutscapeTileRepeatsTheTextureOverCells) {
  using os::TileCoordinates;
  auto t = TileCoordinates(0.3, 0.3, 4, 2, false);
  Chk(t.i == 1 && t.j == 0 && Near(t.u, 0.2, 1e-12) && Near(t.v, 0.6, 1e-12), "(0.3, 0.3) is tile (1, 0) at local (0.2, 0.6)");
  t = TileCoordinates(-0.1, 0.3, 4, 2, false);
  Chk(t.i == -1 && Near(t.u, 0.6, 1e-12), "u = -0.1 is tile -1 at local 0.6");
  t = TileCoordinates(0.25, 0.0, 4, 2, false);
  auto t2 = TileCoordinates(0.25 - 1e-9, 0.0, 4, 2, false);
  Chk(t.i == 1 && Near(t.u, 0.0, 1e-12) && t2.i == 0 && t2.u > 0.999999, "a tile includes its lower edge: u = 0.25 starts tile 1, 0.25 - 1e-9 is still tile 0");
  t = TileCoordinates(1.0, -1.5, 4, 2, false);
  Chk(t.i == 4 && Near(t.u, 0.0, 1e-12) && t.j == -3 && Near(t.v, 0.0, 1e-12), "u = 1 is tile 4 at local 0 and v = -1.5 is tile -3 at local 0");
  t = TileCoordinates(0.3, 0.3, 4, 2, true);
  Chk(t.i == 1 && t.j == 0 && Near(t.u, 0.8, 1e-12) && Near(t.v, 0.6, 1e-12), "with mirror the odd tile 1 in u is flipped (0.8) and the even tile 0 in v is not (0.6)");
  t = TileCoordinates(0.55, 0.6, 4, 2, true);
  Chk(t.i == 2 && t.j == 1 && Near(t.u, 0.2, 1e-12) && Near(t.v, 0.8, 1e-12), "(0.55, 0.6) is tile (2, 1): even in u (0.2), odd in v (0.8)");
  t = TileCoordinates(-0.1, 0.3, 4, 2, true);
  Chk(t.i == -1 && Near(t.u, 0.4, 1e-12), "mirrored u = -0.1 is the odd tile -1 at local 0.4");
  bool continuous = true;
  for (double edge : {-0.75, -0.5, -0.25, 0.25, 0.5, 0.75, 1.25}) {
    const auto lo = TileCoordinates(edge - 1e-7, 0.1, 4, 2, true), hi = TileCoordinates(edge + 1e-7, 0.1, 4, 2, true);
    continuous = continuous && lo.i + 1 == hi.i && Near(lo.u, hi.u, 1e-5);
  }
  for (double edge : {-1.0, -0.5, 0.5, 1.0}) {
    const auto lo = TileCoordinates(0.1, edge - 1e-7, 4, 2, true), hi = TileCoordinates(0.1, edge + 1e-7, 4, 2, true);
    continuous = continuous && lo.j + 1 == hi.j && Near(lo.v, hi.v, 1e-5);
  }
  Chk(continuous, "mirrored coordinates are continuous across every tile edge, negative ones included");
  bool repeats = true;
  for (int k = 0; k < 20; ++k) {
    const double u = 0.0371 * k - 0.3, v = 0.0517 * k - 0.4;
    const auto a = TileCoordinates(u, v, 4, 2, false), b = TileCoordinates(u + 0.25, v + 0.5, 4, 2, false);
    repeats = repeats && Near(a.u, b.u, 1e-9) && Near(a.v, b.v, 1e-9) && b.i == a.i + 1 && b.j == a.j + 1;
  }
  Chk(repeats, "without mirror the local coordinates repeat with the period 1 / repeat in each direction");
  t = TileCoordinates(1.3, 0.4, 0, 0, false);
  Chk(t.i == 1 && Near(t.u, 0.3, 1e-12) && t.j == 0 && Near(t.v, 0.4, 1e-12), "counts of 0 count as 1");
  t = TileCoordinates(1.3, 0.4, -5, -2, true);
  Chk(t.i == 1 && Near(t.u, 0.7, 1e-12) && t.j == 0 && Near(t.v, 0.4, 1e-12), "negative counts count as 1 too (mirrored u = 1.3: tile 1 flipped to 0.7)");
  t = TileCoordinates(std::nan(""), 0.3, 4, 2, false);
  Chk(t.i == 0 && t.u == 0.0 && t.j == 0 && Near(t.v, 0.6, 1e-12), "a NaN u gives tile 0, local 0 and leaves v alone");
  t = TileCoordinates(0.3, std::nan(""), 4, 2, true);
  Chk(t.j == 0 && t.v == 0.0 && t.i == 1 && Near(t.u, 0.8, 1e-12), "a NaN v gives tile 0, local 0 (even with mirror) and leaves u alone");
}
