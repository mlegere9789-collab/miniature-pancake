// SQ27 outscape: the fractal (fBm), turbulence, noise and waves procedural textures. Functions under test: dino8/kernel/outscape_sq27_tex.h. Rows: D8-RHINO-CENSUS-0505 (fractal),
// D8-RHINO-CENSUS-0519 (turbulence), D8-RHINO-CENSUS-0512 (noise), D8-RHINO-CENSUS-0520 (waves).
// Oracles: the published value of K. Perlin's improved-noise reference at (3.14, 42, 7), 0.13691995878400012 (2002 paper and code); tables of an independent Python port of that
// reference (the three-dimensional Java code of the paper, run on the statement formulas of each pattern; the values are copied in as constants); the lattice zeros and the period of
// the noise; the closed form of sine bands and of circles of constant distance.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq27_tex.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
const double kTwoPi = 6.283185307179586;
const double kPerlinRef = 0.13691995878400012;  // noise(3.14, 42, 7), the published value

struct Row { double x, y, z, v; };

template <typename F>
bool TableMatches(const std::vector<Row>& t, F&& f, double tol) {
  for (const Row& r : t)
    if (!Near(f(r.x, r.y, r.z), r.v, tol)) return false;
  return true;
}

// Python port of the reference, sc 1, lac 2, gain 0.5, 4 octaves.
const std::vector<Row> kFbmDefault = {{3.14, 42, 7, 0.10600285702826689}, {0.25, 0.75, 0.5, -0.056221516927083333}, {-1.3, 2.7, 0.9, 0.045173486489927389}, {12.5, 3.25, 100.125, 0.0076391975084940588}, {0.37, -4.21, 1.66, -0.068861412388136811}, {-7.9, 0.05, -3.3, 0.019863708857616045}, {1.5, 1.5, 1.5, -0.26666666666666666}, {9.123, -2.5, 6.75, -0.074872263830310704}};
// scale 0.8, lacunarity 2.5, gain 0.6, 3 octaves.
const std::vector<Row> kFbmOther = {{3.14, 42, 7, -0.05257278100531193}, {0.25, 0.75, 0.5, -0.03817199078627298}, {-1.3, 2.7, 0.9, -0.10324113170621842}, {12.5, 3.25, 100.125, 0.29706292876362134}, {0.37, -4.21, 1.66, 0.10577210697963403}, {-7.9, 0.05, -3.3, -0.14966950449145541}, {1.5, 1.5, 1.5, -0.17692063114386297}, {9.123, -2.5, 6.75, 0.11222344443129743}};
// turbulence: scale 1.3, lacunarity 2, gain 0.5, 5 octaves.
const std::vector<Row> kTurbA = {{3.14, 42, 7, 0.31601687968505893}, {0.25, 0.75, 0.5, 0.15848374116977931}, {-1.3, 2.7, 0.9, 0.19166632321357127}, {12.5, 3.25, 100.125, 0.25471160587747638}, {0.37, -4.21, 1.66, 0.13145486461037223}, {-7.9, 0.05, -3.3, 0.12085223306631067}, {1.5, 1.5, 1.5, 0.15308658850289825}, {9.123, -2.5, 6.75, 0.25142630718217734}};
// turbulence: scale 0.7, lacunarity 3, gain 0.25, 2 octaves.
const std::vector<Row> kTurbB = {{3.14, 42, 7, 0.38305841843295257}, {0.25, 0.75, 0.5, 0.048910148874270962}, {-1.3, 2.7, 0.9, 0.1777741585713325}, {12.5, 3.25, 100.125, 0.29968963665619497}, {0.37, -4.21, 1.66, 0.13366908342515965}, {-7.9, 0.05, -3.3, 0.12467703715438243}, {1.5, 1.5, 1.5, 0.1387250862949399}, {9.123, -2.5, 6.75, 0.094473833399105506}};
// noise pattern: scale 1.7, contrast 1, seed 0 / seed 3; scale 0.9, contrast 2.5, seed -2 (clamped at 1 in one entry).
const std::vector<Row> kNoise0 = {{3.14, 42, 7, 0.46241137287462758}, {0.25, 0.75, 0.5, 0.51116526406165086}, {-1.3, 2.7, 0.9, 0.53875386326889307}, {12.5, 3.25, 100.125, 0.38239921713696379}, {0.37, -4.21, 1.66, 0.4256517111565265}, {-7.9, 0.05, -3.3, 0.52904011705721765}, {1.5, 1.5, 1.5, 0.64301001055165463}, {9.123, -2.5, 6.75, 0.57291550088859733}};
const std::vector<Row> kNoise3 = {{3.14, 42, 7, 0.37244270692281206}, {0.25, 0.75, 0.5, 0.3254541567497295}, {-1.3, 2.7, 0.9, 0.25450442024895853}, {12.5, 3.25, 100.125, 0.65470300676534543}, {0.37, -4.21, 1.66, 0.51686628267229429}, {-7.9, 0.05, -3.3, 0.51264510488936266}, {1.5, 1.5, 1.5, 0.40431580004214812}, {9.123, -2.5, 6.75, 0.5981463846513978}};
const std::vector<Row> kNoiseC = {{3.14, 42, 7, 0.031929570312692834}, {0.25, 0.75, 0.5, 0.13011569168362147}, {-1.3, 2.7, 0.9, 1}, {12.5, 3.25, 100.125, 0.22388195314029874}, {0.37, -4.21, 1.66, 0.99512549378773307}, {-7.9, 0.05, -3.3, 0.59044027036023894}, {1.5, 1.5, 1.5, 0.29636609238288375}, {9.123, -2.5, 6.75, 0.63934280885040717}};
// waves: rings, scale 1.2, frequency 0.9, phase 0.1, distortion 0.6, 3 octaves; bands, scale 0.8, frequency 1.3, phase -0.2, distortion 1.4, 2 octaves.
const std::vector<Row> kWavesRings = {{3.14, 42, 7, 0.99481238673860939}, {0.25, 0.75, 0.5, 0.83278253899792332}, {-1.3, 2.7, 0.9, 0.68407237244186336}, {12.5, 3.25, 100.125, 0.99986346375472313}, {0.37, -4.21, 1.66, 0.68484910670952048}, {-7.9, 0.05, -3.3, 0.46490560560343663}, {1.5, 1.5, 1.5, 0.0067351547883216512}, {9.123, -2.5, 6.75, 0.11412682159778831}};
const std::vector<Row> kWavesBands = {{3.14, 42, 7, 0.22225966900741861}, {0.25, 0.75, 0.5, 0.43054758201355786}, {-1.3, 2.7, 0.9, 0.90042948084779906}, {12.5, 3.25, 100.125, 0.92023239692867875}, {0.37, -4.21, 1.66, 0.91901378562271518}, {-7.9, 0.05, -3.3, 0.45931096065542509}, {1.5, 1.5, 1.5, 0.90954833875221164}, {9.123, -2.5, 6.75, 0.3964522979600435}};

os::FractalSettings Fs(double scale, double lac, double gain, int oct) {
  os::FractalSettings s;
  s.scale = scale; s.lacunarity = lac; s.gain = gain; s.octaves = oct;
  return s;
}

}  // namespace

// D8-RHINO-CENSUS-0505 (fractal pattern). Clauses: with q = scale p the value F = sum_k gain^k noise(lacunarity^k q) / sum_k gain^k over n octaves; the independent port gives the tables for
// (scale 1, lacunarity 2, gain 0.5, 4 octaves) and (0.8, 2.5, 0.6, 3) at eight points; one octave is the plain noise (0.13691995878400012 at (3.14, 42, 7)); two octaves are (noise(q) + gain noise(2q)) / (1 + gain);
// octaves below 1 count as 1 and above 16 as 16 (16 octaves with gain 0.9, lacunarity 1.5: 0.055692674143853385, 15 octaves 0.055430818084394616); gain 0 or below leaves the first octave, gain 1 or above equals
// gain 1 (0.07700553425920079 for 5 octaves); lacunarity below 1 counts as 1 (every octave reads the same noise, F = noise(q)); F is 0 at integer points for integer scale and lacunarity (octave 0 too);
// |F| <= 1; the grey is 1/2 + F/2; scale 2 at p equals scale 1 at 2p; the period is 256 / scale; a scale that is not a number counts as 1; negative control: another gain or another octave count changes F.
D8_EXTRA_TEST(Sq27OutscapeFractalPatternSumsWeightedOctavesOfNoise) {
  const os::FractalSettings def = Fs(1.0, 2.0, 0.5, 4), oth = Fs(0.8, 2.5, 0.6, 3);
  Chk(TableMatches(kFbmDefault, [&](double x, double y, double z) { return os::FractalValue(def, x, y, z); }, 1e-12), "the fractal value (scale 1, lacunarity 2, gain 0.5, 4 octaves) equals the independent port at eight points");
  Chk(TableMatches(kFbmOther, [&](double x, double y, double z) { return os::FractalValue(oth, x, y, z); }, 1e-12), "the fractal value (scale 0.8, lacunarity 2.5, gain 0.6, 3 octaves) equals the independent port at eight points");
  Chk(Near(os::FractalValue(Fs(1, 2, 0.5, 1), 3.14, 42, 7), kPerlinRef, 1e-14) && Near(os::FractalValue(Fs(1, 2, 0.5, 1), 0.25, 0.75, 0.5), -0.16791534423828125, 1e-14), "one octave is the plain noise (published value at (3.14, 42, 7))");
  Chk(Near(os::FractalValue(Fs(1, 2, 0.5, 2), 3.14, 42, 7), (kPerlinRef + 0.5 * 0.3405650411520003) / 1.5, 1e-13), "two octaves are (noise(q) + gain noise(2q)) / (1 + gain) with the published noise(6.28, 84, 14) = 0.3405650411520003");
  const os::FractalSettings g16 = Fs(1, 1.5, 0.9, 16), g15 = Fs(1, 1.5, 0.9, 15);
  Chk(Near(os::FractalValue(g16, 3.14, 42, 7), 0.055692674143853385, 1e-12) && Near(os::FractalValue(g15, 3.14, 42, 7), 0.055430818084394616, 1e-12), "16 and 15 octaves differ and equal the port");
  Chk(Near(os::FractalValue(Fs(1, 1.5, 0.9, 40), 3.14, 42, 7), 0.055692674143853385, 1e-12) && Near(os::FractalValue(Fs(1, 1.5, 0.9, 17), 3.14, 42, 7), 0.055692674143853385, 1e-12), "octaves above 16 count as 16");
  Chk(Near(os::FractalValue(Fs(1, 2, 0.5, 0), 3.14, 42, 7), kPerlinRef, 1e-14) && Near(os::FractalValue(Fs(1, 2, 0.5, -7), 3.14, 42, 7), kPerlinRef, 1e-14), "octaves 0 or below count as 1");
  Chk(Near(os::FractalValue(Fs(1, 2, 0.0, 5), 3.14, 42, 7), kPerlinRef, 1e-14) && Near(os::FractalValue(Fs(1, 2, -3.0, 5), 3.14, 42, 7), kPerlinRef, 1e-14), "gain 0 or below leaves the first octave only");
  Chk(Near(os::FractalValue(Fs(1, 2, 1.0, 5), 3.14, 42, 7), 0.07700553425920079, 1e-12) && Near(os::FractalValue(Fs(1, 2, 7.0, 5), 3.14, 42, 7), 0.07700553425920079, 1e-12), "gain 1 and gain above 1 (counted as 1) give the equal-weight sum 0.07700553425920079");
  Chk(Near(os::FractalValue(Fs(1, 0.3, 0.5, 5), 3.14, 42, 7), kPerlinRef, 1e-14) && Near(os::FractalValue(Fs(1, -2.0, 0.5, 5), 0.25, 0.75, 0.5), -0.16791534423828125, 1e-14), "lacunarity below 1 counts as 1, every octave reads the same noise");
  bool lattice = true;
  for (int i = -2; i <= 2; ++i)
    for (int j = -2; j <= 2; ++j) lattice = lattice && Near(os::FractalValue(Fs(2, 3, 0.5, 4), i, j, 3 - i), 0.0, 1e-14);
  Chk(lattice, "F is 0 at integer points for integer scale and lacunarity");
  bool bounded = true;
  double mx = 0.0;
  for (int i = 0; i < 400; ++i) {
    const double v = os::FractalValue(def, 0.173 * i - 9.0, 0.091 * i + 1.1, 0.37 * i - 20.0);
    bounded = bounded && std::fabs(v) <= 1.0;
    mx = std::max(mx, std::fabs(v));
  }
  Chk(bounded && mx > 0.05, "|F| <= 1 over 400 points and the pattern is not flat");
  Chk(Near(os::FractalGrey(def, 3.14, 42, 7), 0.5 + 0.5 * 0.10600285702826689, 1e-12) && Near(os::FractalGrey(def, 1, 2, 3), 0.5, 1e-14), "the grey is 1/2 + F/2 (0.5530014... at (3.14, 42, 7), 1/2 on the lattice)");
  Chk(Near(os::FractalValue(Fs(2, 2, 0.5, 4), 0.31, 0.62, 0.17), os::FractalValue(Fs(1, 2, 0.5, 4), 0.62, 1.24, 0.34), 1e-12) && Near(os::FractalValue(Fs(0.5, 2, 0.5, 3), 0.31, 0.62, 0.17), os::FractalValue(Fs(1, 2, 0.5, 3), 0.155, 0.31, 0.085), 1e-12), "scale 2 at p equals scale 1 at 2p");
  Chk(Near(os::FractalValue(def, 0.4, 0.9, 1.3 + 256.0), os::FractalValue(def, 0.4, 0.9, 1.3), 1e-9) && Near(os::FractalValue(Fs(2, 2, 0.5, 4), 0.4 + 128.0, 0.9, 1.3), os::FractalValue(Fs(2, 2, 0.5, 4), 0.4, 0.9, 1.3), 1e-9), "the period is 256 / scale");
  Chk(Near(os::FractalValue(Fs(std::nan(""), 2, 0.5, 4), 3.14, 42, 7), os::FractalValue(def, 3.14, 42, 7), 1e-14) && Near(os::FractalValue(Fs(1, std::nan(""), 0.5, 4), 3.14, 42, 7), os::FractalValue(def, 3.14, 42, 7), 1e-14) && Near(os::FractalValue(Fs(1, 2, std::nan(""), 4), 3.14, 42, 7), os::FractalValue(def, 3.14, 42, 7), 1e-14), "a scale, lacunarity or gain that is not a number counts as 1, 2 or 0.5");
  Chk(!Near(os::FractalValue(Fs(1, 2, 0.6, 4), 3.14, 42, 7), 0.10600285702826689, 1e-3) && !Near(os::FractalValue(Fs(1, 2, 0.5, 5), 3.14, 42, 7), 0.10600285702826689, 1e-4) && !Near(os::FractalValue(Fs(1, 2.5, 0.5, 4), 3.14, 42, 7), 0.10600285702826689, 1e-3), "negative control: another gain, octave count or lacunarity changes the value");
}

// D8-RHINO-CENSUS-0519 (turbulence pattern). Clauses: T = sum_k gain^k |noise(lacunarity^k q)| / sum_k gain^k with q = scale p, in 0 .. 1; the independent port gives the tables for (scale 1.3, lacunarity 2,
// gain 0.5, 5 octaves) and (0.7, 3, 0.25, 2); one octave is |noise| (0.16791534423828125 at (0.25, 0.75, 0.5) where the noise is negative, 0.13691995878400012 at (3.14, 42, 7)); T >= |F| of the fractal
// pattern with the same settings and T > F where the octaves disagree in sign; T is 0 at the integer lattice for integer scale and lacunarity; octave counts below 1 (1) and above 16 (16: 0.16601410324876156,
// 15: 0.16861258597290346, gain 0.9, lacunarity 1.5); gain 0 leaves one octave; gain above 1 counts as 1 (0.2716571503104007 for 5 octaves); lacunarity below 1 counts as 1; T <= 1 everywhere.
D8_EXTRA_TEST(Sq27OutscapeTurbulencePatternSumsAbsoluteNoiseOctaves) {
  Chk(TableMatches(kTurbA, [&](double x, double y, double z) { return os::TurbulenceValue(Fs(1.3, 2, 0.5, 5), x, y, z); }, 1e-12), "turbulence (scale 1.3, lacunarity 2, gain 0.5, 5 octaves) equals the independent port at eight points");
  Chk(TableMatches(kTurbB, [&](double x, double y, double z) { return os::TurbulenceValue(Fs(0.7, 3, 0.25, 2), x, y, z); }, 1e-12), "turbulence (scale 0.7, lacunarity 3, gain 0.25, 2 octaves) equals the independent port at eight points");
  Chk(Near(os::TurbulenceValue(Fs(1, 2, 0.5, 1), 0.25, 0.75, 0.5), 0.16791534423828125, 1e-14) && Near(os::TurbulenceValue(Fs(1, 2, 0.5, 1), 3.14, 42, 7), kPerlinRef, 1e-14), "one octave is |noise|: a negative noise value gives its absolute value");
  const os::FractalSettings d = Fs(1, 2, 0.5, 4);
  bool atLeast = true;
  int greater = 0;
  for (int i = 0; i < 300; ++i) {
    const double x = 0.211 * i - 12.0, y = 0.083 * i + 0.5, z = 0.57 * i - 30.0;
    const double t = os::TurbulenceValue(d, x, y, z), f = os::FractalValue(d, x, y, z);
    atLeast = atLeast && t + 1e-12 >= std::fabs(f) && t >= 0.0 && t <= 1.0;
    if (t > std::fabs(f) + 1e-3) ++greater;
  }
  Chk(atLeast, "T is between |F| and 1 and never negative over 300 points");
  Chk(greater > 100, "T exceeds |F| where octaves of opposite sign cancel in F (more than 100 of 300 points)");
  bool lattice = true;
  for (int i = -2; i <= 2; ++i)
    for (int j = -2; j <= 2; ++j) lattice = lattice && Near(os::TurbulenceValue(Fs(3, 2, 0.5, 5), i, j, i * j), 0.0, 1e-14);
  Chk(lattice, "T is 0 at integer points for integer scale and lacunarity");
  Chk(Near(os::TurbulenceValue(Fs(1, 1.5, 0.9, 16), 3.14, 42, 7), 0.16601410324876156, 1e-12) && Near(os::TurbulenceValue(Fs(1, 1.5, 0.9, 15), 3.14, 42, 7), 0.16861258597290346, 1e-12) && Near(os::TurbulenceValue(Fs(1, 1.5, 0.9, 99), 3.14, 42, 7), 0.16601410324876156, 1e-12), "16 octaves, 15 octaves and 99 octaves (counted as 16) equal the port");
  Chk(Near(os::TurbulenceValue(Fs(1, 2, 0.5, 0), 3.14, 42, 7), kPerlinRef, 1e-14) && Near(os::TurbulenceValue(Fs(1, 2, 0.0, 6), 3.14, 42, 7), kPerlinRef, 1e-14) && Near(os::TurbulenceValue(Fs(1, 2, -1.0, 6), 3.14, 42, 7), kPerlinRef, 1e-14), "octaves below 1 count as 1 and gain 0 or below leaves the first octave");
  Chk(Near(os::TurbulenceValue(Fs(1, 2, 1.0, 5), 3.14, 42, 7), 0.2716571503104007, 1e-12) && Near(os::TurbulenceValue(Fs(1, 2, 4.0, 5), 3.14, 42, 7), 0.2716571503104007, 1e-12), "gain above 1 counts as 1");
  Chk(Near(os::TurbulenceValue(Fs(1, 0.2, 0.5, 5), 3.14, 42, 7), kPerlinRef, 1e-14) && Near(os::TurbulenceValue(Fs(1, 0.0, 0.5, 5), 0.25, 0.75, 0.5), 0.16791534423828125, 1e-14), "lacunarity below 1 counts as 1");
  Chk(Near(os::TurbulenceValue(Fs(1, std::nan(""), 0.5, 5), 3.14, 42, 7), os::TurbulenceValue(Fs(1, 2, 0.5, 5), 3.14, 42, 7), 1e-14) && Near(os::TurbulenceValue(Fs(1, 2, std::nan(""), 5), 3.14, 42, 7), os::TurbulenceValue(Fs(1, 2, 0.5, 5), 3.14, 42, 7), 1e-14), "a lacunarity or gain that is not a number counts as 2 or 0.5");
  Chk(Near(os::TurbulenceValue(Fs(std::nan(""), 2, 0.5, 5), 3.14, 42, 7), os::TurbulenceValue(Fs(1, 2, 0.5, 5), 3.14, 42, 7), 1e-14) && !Near(os::TurbulenceValue(Fs(1, 2, 0.5, 5), 3.14, 42, 7), os::TurbulenceValue(Fs(1, 2, 0.5, 4), 3.14, 42, 7), 1e-5), "a scale that is not a number counts as 1; negative control: another octave count changes T");
}

// D8-RHINO-CENSUS-0512 (noise pattern). Clauses: grey = clamp(1/2 + contrast/2 noise(scale p + (17, 31, 5) seed), 0, 1); the independent port gives the tables for (scale 1.7, contrast 1, seed 0), (1.7, 1, seed 3)
// and (0.9, 2.5, seed -2) where one entry (-1.3, 2.7, 0.9) is clamped to 1; at integer scaled points the grey is 1/2 for every seed; contrast 0 gives 1/2 everywhere; contrast -1 mirrors the grey about 1/2; the
// grey stays within 0 .. 1 for contrast 6 and covers more than 0.1 .. 0.9 over 400 points; seed 1 at p equals seed 0 at p + (17, 31, 5) / scale; a scale or contrast that is not a number counts as 1; negative control:
// another seed gives another pattern.
D8_EXTRA_TEST(Sq27OutscapeNoisePatternIsSeededScaledGradientNoise) {
  os::NoiseSettings a; a.scale = 1.7;
  os::NoiseSettings b = a; b.seed = 3;
  os::NoiseSettings c; c.scale = 0.9; c.contrast = 2.5; c.seed = -2;
  Chk(TableMatches(kNoise0, [&](double x, double y, double z) { return os::NoiseGrey(a, x, y, z); }, 1e-12), "the grey (scale 1.7, seed 0) equals the independent port at eight points");
  Chk(TableMatches(kNoise3, [&](double x, double y, double z) { return os::NoiseGrey(b, x, y, z); }, 1e-12), "the grey (scale 1.7, seed 3) equals the independent port at eight points");
  Chk(TableMatches(kNoiseC, [&](double x, double y, double z) { return os::NoiseGrey(c, x, y, z); }, 1e-12), "the grey (scale 0.9, contrast 2.5, seed -2) equals the port, one entry clamped to 1");
  os::NoiseSettings unit;
  Chk(Near(os::NoiseGrey(unit, 3.14, 42, 7), 0.5 + 0.5 * kPerlinRef, 1e-14), "scale 1, contrast 1, seed 0 reads the published noise value 0.13691995878400012");
  bool lattice = true;
  for (int s = -2; s <= 4; ++s) {
    os::NoiseSettings n; n.seed = s; n.scale = 2.0;
    for (int i = -2; i <= 2; ++i) lattice = lattice && Near(os::NoiseGrey(n, i * 0.5, 3 * i, 7 - i), 0.5, 1e-14);
  }
  Chk(lattice, "the grey is 1/2 at integer scaled points for every seed");
  os::NoiseSettings flat; flat.contrast = 0.0; flat.scale = 1.7;
  os::NoiseSettings inv = a; inv.contrast = -1.0;
  bool shape = true;
  for (const Row& r : kNoise0) {
    shape = shape && Near(os::NoiseGrey(flat, r.x, r.y, r.z), 0.5, 1e-14);
    shape = shape && Near(os::NoiseGrey(inv, r.x, r.y, r.z), 1.0 - r.v, 1e-12);
  }
  Chk(shape, "contrast 0 gives 1/2 everywhere and contrast -1 mirrors the grey about 1/2");
  os::NoiseSettings big; big.contrast = 6.0;
  double lo = 1.0, hi = 0.0;
  bool inRange = true;
  for (int i = 0; i < 400; ++i) {
    const double g = os::NoiseGrey(big, 0.173 * i - 9.0, 0.091 * i + 1.1, 0.37 * i - 20.0);
    inRange = inRange && g >= 0.0 && g <= 1.0;
    lo = std::min(lo, g); hi = std::max(hi, g);
  }
  Chk(inRange && lo < 0.1 && hi > 0.9, "contrast 6 stays within 0 .. 1 and reaches both ends over 400 points");
  os::NoiseSettings s0; s0.scale = 2.0;
  os::NoiseSettings s1 = s0; s1.seed = 1;
  Chk(Near(os::NoiseGrey(s1, 0.3, 0.7, 1.1), os::NoiseGrey(s0, 0.3 + 17.0 / 2.0, 0.7 + 31.0 / 2.0, 1.1 + 5.0 / 2.0), 1e-12), "seed 1 at p equals seed 0 at p + (17, 31, 5) / scale");
  os::NoiseSettings nanS; nanS.scale = std::nan(""); nanS.contrast = std::nan("");
  Chk(Near(os::NoiseGrey(nanS, 3.14, 42, 7), 0.5 + 0.5 * kPerlinRef, 1e-14), "a scale or contrast that is not a number counts as 1");
  Chk(!Near(os::NoiseGrey(a, 0.25, 0.75, 0.5), os::NoiseGrey(b, 0.25, 0.75, 0.5), 1e-3) && !Near(os::NoiseGrey(a, 0.37, -4.21, 1.66), os::NoiseGrey(b, 0.37, -4.21, 1.66), 1e-3), "negative control: another seed gives another grey");
}

// D8-RHINO-CENSUS-0520 (waves pattern). Clauses: d = q.x (bands) or |q| (rings) with q = scale p; value = 1/2 + 1/2 sin(2 pi (frequency d + phase + distortion F(q))) with F the fractal value (3 or 2 octaves given,
// lacunarity 2, gain 1/2); distortion 0 gives exact bands: x = 0 -> 1/2, x = 1/4 -> 1, x = 3/4 -> 0 for frequency 1, independent of y and z; exact rings: the circle |p| = 5 (points (3, 4, 0), (0, -5, 0), (0, 3, -4)) gives
// the same value 1 at frequency 1/4, the origin 1/2, radius 1/4 gives 1 at frequency 1; a phase of 1/4 turns a ring of value 1/2 into 1; frequency 0 gives the constant 1/2 + 1/2 sin(2 pi phase); the independent port gives
// tables for rings (scale 1.2, frequency 0.9, phase 0.1, distortion 0.6, 3 octaves) and bands (scale 0.8, frequency 1.3, phase -0.2, distortion 1.4, 2 octaves); the octave count changes the distorted value and not the
// undistorted one; the value stays within 0 .. 1; rings and bands differ (negative control); scale 2 at p equals scale 1 at 2p.
D8_EXTRA_TEST(Sq27OutscapeWavesPatternGivesSineBandsAndRings) {
  os::WavesSettings band; band.shape = os::WaveShape::Bands;
  Chk(Near(os::WavesValue(band, 0.0, 9.5, -3.0), 0.5, 1e-12) && Near(os::WavesValue(band, 0.25, -2.0, 7.0), 1.0, 1e-12) && Near(os::WavesValue(band, 0.75, 4.0, 4.0), 0.0, 1e-12) && Near(os::WavesValue(band, 0.125, 1.0, 1.0), 0.5 + 0.5 * std::sin(kTwoPi * 0.125), 1e-12), "bands: sine of x only, 1/2 at 0, 1 at 1/4, 0 at 3/4, whatever y and z are");
  band.frequency = 2.5; band.scale = 0.4; band.phase = 0.3;
  Chk(Near(os::WavesValue(band, 1.3, 0.0, 0.0), 0.5 + 0.5 * std::sin(kTwoPi * (2.5 * 0.4 * 1.3 + 0.3)), 1e-12), "bands with frequency 2.5, scale 0.4 and phase 0.3 follow the closed form");
  os::WavesSettings ring;
  ring.frequency = 0.25;
  Chk(Near(os::WavesValue(ring, 3, 4, 0), 1.0, 1e-12) && Near(os::WavesValue(ring, 0, -5, 0), 1.0, 1e-12) && Near(os::WavesValue(ring, 0, 3, -4), 1.0, 1e-12) && Near(os::WavesValue(ring, 0, 0, 0), 0.5, 1e-12), "rings: the circle |p| = 5 has one value (1 at frequency 1/4) and the origin 1/2");
  ring.frequency = 1.0;
  Chk(Near(os::WavesValue(ring, 0.25, 0, 0), 1.0, 1e-12) && Near(os::WavesValue(ring, 0, 0, -0.75), 0.0, 1e-12) && Near(os::WavesValue(ring, 0.2, 0.2, 0.0), 0.5 + 0.5 * std::sin(kTwoPi * 0.28284271247461901), 1e-12), "rings at frequency 1: radius 1/4 gives 1, radius 3/4 gives 0, radius 0.2828427 follows the sine");
  os::WavesSettings ph; ph.phase = 0.25;
  Chk(Near(os::WavesValue(ph, 0, 0, 0), 1.0, 1e-12) && Near(os::WavesValue(ph, 0.5, 0, 0), 0.5 + 0.5 * std::sin(kTwoPi * 0.75), 1e-12), "a phase of 1/4 turns the origin value 1/2 into 1");
  os::WavesSettings fz; fz.frequency = 0.0; fz.phase = 0.125;
  Chk(Near(os::WavesValue(fz, 4, 5, 6), 0.5 + 0.5 * std::sin(kTwoPi * 0.125), 1e-12) && Near(os::WavesValue(fz, -9, 0.1, 2), 0.5 + 0.5 * std::sin(kTwoPi * 0.125), 1e-12), "frequency 0 gives the constant 1/2 + 1/2 sin(2 pi phase)");
  os::WavesSettings wr; wr.scale = 1.2; wr.frequency = 0.9; wr.phase = 0.1; wr.distortion = 0.6; wr.octaves = 3; wr.shape = os::WaveShape::Rings;
  os::WavesSettings wb; wb.scale = 0.8; wb.frequency = 1.3; wb.phase = -0.2; wb.distortion = 1.4; wb.octaves = 2; wb.shape = os::WaveShape::Bands;
  Chk(TableMatches(kWavesRings, [&](double x, double y, double z) { return os::WavesValue(wr, x, y, z); }, 1e-9), "distorted rings equal the independent port at eight points");
  Chk(TableMatches(kWavesBands, [&](double x, double y, double z) { return os::WavesValue(wb, x, y, z); }, 1e-9), "distorted bands equal the independent port at eight points");
  os::WavesSettings wr1 = wr; wr1.octaves = 1;
  os::WavesSettings nod = wr; nod.distortion = 0.0;
  os::WavesSettings nod1 = nod; nod1.octaves = 6;
  Chk(!Near(os::WavesValue(wr1, 0.25, 0.75, 0.5), os::WavesValue(wr, 0.25, 0.75, 0.5), 1e-4) && Near(os::WavesValue(nod, 0.25, 0.75, 0.5), os::WavesValue(nod1, 0.25, 0.75, 0.5), 1e-14), "the octave count changes the distorted value and not the undistorted one");
  os::WavesSettings d05 = wr; d05.scale = 1.0; d05.distortion = 0.5;
  os::WavesSettings d10 = d05; d10.distortion = 1.0;
  Chk(Near(os::WavesValue(d05, 0.37, -4.21, 1.66), 0.8708342145368164, 1e-9) && Near(os::WavesValue(d05, 1.5, 0.75, -0.4), 0.049302349573493665, 1e-9) && Near(os::WavesValue(d10, 0.37, -4.21, 1.66), 0.7394153896204261, 1e-9) && Near(os::WavesValue(d10, 1.5, 0.75, -0.4), 0.019182640536068996, 1e-9), "distortion 0.5 and 1 (scale 1, frequency 0.9, phase 0.1, 3 octaves) equal the independent port");
  os::WavesSettings o1 = d05; o1.scale = 1.0; o1.distortion = 0.6; o1.octaves = 1;
  os::WavesSettings o3 = o1, o16 = o1;
  o3.octaves = 3; o16.octaves = 16;
  Chk(Near(os::WavesValue(o1, 0.37, -4.21, 1.66), 0.5995351449934215, 1e-9) && Near(os::WavesValue(o3, 0.37, -4.21, 1.66), 0.8474597391368259, 1e-9) && Near(os::WavesValue(o16, 0.37, -4.21, 1.66), 0.8811991103739373, 1e-9), "the distortion with 1, 3 and 16 octaves equals the independent port");
  os::WavesSettings o0 = o1, o40 = o1, om = o1;
  o0.octaves = 0; o40.octaves = 40; om.octaves = -5;
  Chk(Near(os::WavesValue(o0, 0.37, -4.21, 1.66), 0.5995351449934215, 1e-9) && Near(os::WavesValue(om, 0.37, -4.21, 1.66), 0.5995351449934215, 1e-9) && Near(os::WavesValue(o40, 0.37, -4.21, 1.66), 0.8811991103739373, 1e-9), "octaves below 1 count as 1 and above 16 as 16");
  os::WavesSettings nanScale = d05; nanScale.scale = std::nan("");
  Chk(Near(os::WavesValue(nanScale, 0.37, -4.21, 1.66), 0.8708342145368164, 1e-9), "a scale that is not a number counts as 1");
  Chk(!Near(os::WavesValue(nod, 0.25, 0.75, 0.5), os::WavesValue(wr, 0.25, 0.75, 0.5), 1e-3), "negative control: distortion changes the value");
  os::WavesSettings wb0 = wb; wb0.shape = os::WaveShape::Rings;
  Chk(!Near(os::WavesValue(wb, 0.37, -4.21, 1.66), os::WavesValue(wb0, 0.37, -4.21, 1.66), 1e-3), "negative control: rings and bands of the same settings differ");
  bool range = true;
  for (int i = 0; i < 400; ++i) {
    const double v = os::WavesValue(wr, 0.173 * i - 9.0, 0.091 * i + 1.1, 0.37 * i - 20.0), w = os::WavesValue(wb, 0.173 * i - 9.0, 0.091 * i + 1.1, 0.37 * i - 20.0);
    range = range && v >= 0.0 && v <= 1.0 && w >= 0.0 && w <= 1.0;
  }
  Chk(range, "the value stays within 0 .. 1 over 400 points");
  os::WavesSettings s2 = wr; s2.scale = 2.4;
  os::WavesSettings s1 = wr; s1.scale = 1.2;
  Chk(Near(os::WavesValue(s2, 0.3, 0.6, 0.2), os::WavesValue(s1, 0.6, 1.2, 0.4), 1e-12), "scale 2 at p equals scale 1 at 2p");
}
