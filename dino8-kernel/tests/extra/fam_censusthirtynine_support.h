// Shared checks of the censusthirtynine family (lane census39: procedural texture items of the Rhino material editor and graph mapper types of the node canvas): one function per
// kind of table, each looping over the cases of one Register row's clause. Expected values are in data/fam_censusthirtynine_data.h (Python oracles in
// tools/xo/family_harness/gen_censusthirtynine.py); nothing here computes an expectation from the code under test. A case with an empty `want` expects the call to be refused.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "dino8/kernel/census39_mappers.h"
#include "dino8/kernel/census39_textures.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusthirtynine {

namespace k = dino8::kernel::censusthirtynine;

struct Case {
  const char* label;
  std::vector<double> in;
  std::vector<double> want;  // empty: the call is refused
  double tol;
};
struct ParseCase {
  const char* label;
  const char* text;
  int index;  // the accepted index of the name in the list of the family, or -1 when the text is refused
};

inline std::string Key(const char* clause, const std::string& what) { return std::string(clause) + " " + what; }

inline void Compare(const char* row, const char* clause, const Case& c, const std::vector<double>& got) {
  d8test::Check(got.size() == c.want.size(), famh::Where(row, c.label, Key(clause, "has the expected number of values").c_str()).c_str());
  if (got.size() != c.want.size()) return;
  for (std::size_t i = 0; i < got.size(); ++i) famh::CheckNumber(row, c.label, Key(clause, "value " + std::to_string(i)), got[i], c.want[i], c.tol);
}

inline std::vector<double> Rgb(const k::Rgb3& c) { return {c.r, c.g, c.b}; }
inline std::vector<double> Pair(const k::Uv& p) { return {p.u, p.v}; }

// in = a rgb, b rgb, clamp flag
inline void RunAdd(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, Rgb(k::AddColours({c.in[0], c.in[1], c.in[2]}, {c.in[3], c.in[4], c.in[5]}, c.in[6] != 0.0)));
}
// in = rgb, stops
inline void RunExpose(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, Rgb(k::ExposeColour({c.in[0], c.in[1], c.in[2]}, c.in[3])));
}
// in = cell x, y, z, seed
inline void RunCell(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {k::CellNoise(static_cast<long long>(c.in[0]), static_cast<long long>(c.in[1]), static_cast<long long>(c.in[2]), static_cast<std::uint32_t>(c.in[3]))});
}
// in = point coordinate, scale; the cell number as a double (every value of the table is exactly representable)
inline void RunCellof(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {static_cast<double>(k::CellOf(c.in[0], c.in[1]))});
}
// in = x, y, z, scale, seed
inline void RunNoisetex(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {k::NoiseTexture(c.in[0], c.in[1], c.in[2], c.in[3], static_cast<std::uint32_t>(c.in[4]))});
}
// in = x, y, z, scale, density, seed; base colour (0.2 0.2 0.2), speck colour (0.9 0.8 0.7)
inline void RunGranite(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, Rgb(k::GraniteColour(c.in[0], c.in[1], c.in[2], c.in[3], c.in[4], static_cast<std::uint32_t>(c.in[5]), {0.2, 0.2, 0.2}, {0.9, 0.8, 0.7})));
}
// in = x, y, z, octaves, lacunarity, gain
inline void RunFbm(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {k::FbmValue(c.in[0], c.in[1], c.in[2], static_cast<int>(c.in[3]), c.in[4], c.in[5])});
}
// in = x, y, z, octaves
inline void RunTurb(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {k::TurbulenceValue(c.in[0], c.in[1], c.in[2], static_cast<int>(c.in[3]))});
}
// in = x, y, z, frequency, strength, octaves
inline void RunPmarble(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {k::PerlinMarbleValue(c.in[0], c.in[1], c.in[2], c.in[3], c.in[4], static_cast<int>(c.in[5]))});
}
// in = u, v, centre u, centre v, frequency, phase
inline void RunWaves(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {k::WavesValue(c.in[0], c.in[1], c.in[2], c.in[3], c.in[4], c.in[5])});
}
// in = u, v, amplitude, frequency, phase
inline void RunWarp(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, Pair(k::WaveWarp(c.in[0], c.in[1], c.in[2], c.in[3], c.in[4])));
}
// in = x, y, z, ring scale, strength
inline void RunWood(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {k::WoodValue(c.in[0], c.in[1], c.in[2], c.in[3], c.in[4])});
}
// in = mode index into u, v, diagonal, radial; u, v; a rgb; b rgb; out = the colour and the ramp position. The mode is read from its name with ParseGradientMode.
inline void RunGrad(const char* row, const char* clause, const std::vector<Case>& cases) {
  static const char* const names[] = {"u", "v", "diagonal", "radial"};
  for (const Case& c : cases) {
    k::GradientMode mode = k::GradientMode::AlongU;
    std::string err;
    d8test::Check(k::ParseGradientMode(names[static_cast<int>(c.in[0])], &mode, &err), famh::Where(row, c.label, Key(clause, "the mode name is accepted").c_str()).c_str());
    std::vector<double> got = Rgb(k::GradientColour(mode, c.in[1], c.in[2], {c.in[3], c.in[4], c.in[5]}, {c.in[6], c.in[7], c.in[8]}));
    got.push_back(k::GradientPosition(mode, c.in[1], c.in[2]));
    Compare(row, clause, c, got);
  }
}

inline void CheckParse(const char* row, const char* clause, const ParseCase& c, bool accepted, int index, const char* name, const std::string& err, bool target_untouched) {
  if (c.index >= 0) {
    d8test::Check(accepted, famh::Where(row, c.label, Key(clause, "the name is accepted").c_str()).c_str());
    d8test::Check(index == c.index, famh::Where(row, c.label, Key(clause, "the name gives the expected kind").c_str()).c_str());
    d8test::Check(std::strcmp(name, c.text) == 0, famh::Where(row, c.label, Key(clause, "the kind has the typed name").c_str()).c_str());
    d8test::Check(err.empty(), famh::Where(row, c.label, Key(clause, "no message for an accepted name").c_str()).c_str());
  } else {
    d8test::Check(!accepted, famh::Where(row, c.label, Key(clause, "the text is refused").c_str()).c_str());
    d8test::Check(err.find(c.text) != std::string::npos && !err.empty(), famh::Where(row, c.label, Key(clause, "the message names the text").c_str()).c_str());
    d8test::Check(target_untouched, famh::Where(row, c.label, Key(clause, "the target is left as it was").c_str()).c_str());
  }
}
inline void RunGradparse(const char* row, const char* clause, const std::vector<ParseCase>& cases) {
  for (const ParseCase& c : cases) {
    k::GradientMode mode = k::GradientMode::Radial;
    std::string err;
    const bool ok = k::ParseGradientMode(c.text, &mode, &err);
    CheckParse(row, clause, c, ok, static_cast<int>(mode), k::GradientModeName(mode), err, mode == k::GradientMode::Radial);
  }
}
inline void RunProjparse(const char* row, const char* clause, const std::vector<ParseCase>& cases) {
  for (const ParseCase& c : cases) {
    k::Projection p = k::Projection::Spherical;
    std::string err;
    const bool ok = k::ParseProjection(c.text, &p, &err);
    CheckParse(row, clause, c, ok, static_cast<int>(p), k::ProjectionName(p), err, p == k::Projection::Spherical);
  }
}
inline void RunMapparse(const char* row, const char* clause, const std::vector<ParseCase>& cases) {
  for (const ParseCase& c : cases) {
    k::MapperKind m = k::MapperKind::SquareRoot;
    std::string err;
    const bool ok = k::ParseMapperKind(c.text, &m, &err);
    CheckParse(row, clause, c, ok, static_cast<int>(m), k::MapperName(m), err, m == k::MapperKind::SquareRoot);
  }
}

// in = u, v, cells u, cells v, line width
inline void RunGrid(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, {k::GridValue(c.in[0], c.in[1], static_cast<int>(c.in[2]), static_cast<int>(c.in[3]), c.in[4])});
}
// in = rgb, mask, threshold, invert flag
inline void RunMask(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, Rgb(k::MaskColour({c.in[0], c.in[1], c.in[2]}, c.in[3], c.in[4], c.in[5] != 0.0)));
}
// in = u, v, amplitude, frequency
inline void RunPerturb(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, Pair(k::PerturbUv(c.in[0], c.in[1], c.in[2], c.in[3])));
}
// in = mapping index into planar xy, planar xz, planar yz, cylindrical, spherical; x, y, z. The mapping is read from its name with ParseProjection.
inline void RunProject(const char* row, const char* clause, const std::vector<Case>& cases) {
  static const char* const names[] = {"planar xy", "planar xz", "planar yz", "cylindrical", "spherical"};
  for (const Case& c : cases) {
    k::Projection p = k::Projection::PlanarXy;
    std::string err;
    d8test::Check(k::ParseProjection(names[static_cast<int>(c.in[0])], &p, &err), famh::Where(row, c.label, Key(clause, "the mapping name is accepted").c_str()).c_str());
    Compare(row, clause, c, Pair(k::ProjectPoint(p, c.in[1], c.in[2], c.in[3])));
  }
}
// in = u, v, scale u, scale v, offset u, offset v, wrap flag
inline void RunResample(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) Compare(row, clause, c, Pair(k::ResampleUv(c.in[0], c.in[1], c.in[2], c.in[3], c.in[4], c.in[5], c.in[6] != 0.0)));
}
// in = u, v, wrap flag, variant (0 a 3 by 2 bitmap of red green blue / yellow cyan magenta, 1 an empty bitmap, 2 a 3 by 2 bitmap with five texels, 3 width 0 and height 2 without texels,
// 4 width 3 and height 0 without texels, 5 a 1 by 1 bitmap of white, 6 a 3 by 2 bitmap with seven texels)
inline void RunBitmap(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    k::Bitmap bm;
    const int variant = static_cast<int>(c.in[3]);
    if (variant == 3) {
      bm.width = 0;
      bm.height = 2;
    } else if (variant == 4) {
      bm.width = 3;
      bm.height = 0;
    } else if (variant == 5) {
      bm.width = 1;
      bm.height = 1;
      bm.texels = {{1, 1, 1}};
    } else if (variant != 1) {
      bm.width = 3;
      bm.height = 2;
      bm.texels = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 0}, {0, 1, 1}, {1, 0, 1}};
      if (variant == 2) bm.texels.pop_back();
      if (variant == 6) bm.texels.push_back({1, 1, 1});
    }
    Compare(row, clause, c, Rgb(k::SampleBitmap(bm, c.in[0], c.in[1], c.in[2] != 0.0)));
  }
}

inline k::MapperKind KindOf(int index) {
  static const char* const names[] = {"Bezier", "Conic", "Gaussian", "Linear", "Parabola", "Perlin", "Power", "Sinc", "Sine", "Sine Summation", "Square Root"};
  k::MapperKind kind = k::MapperKind::Linear;
  std::string err;
  d8test::Check(k::ParseMapperKind(names[index], &kind, &err), "the mapper name of the family list is accepted");
  return kind;
}
// in = type index (the alphabetical list of the eleven names), x, then the numbers of the type; an empty want expects EvalMapper to refuse with a message and to leave y alone
inline void RunMapper(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::vector<double> numbers(c.in.begin() + 2, c.in.end());
    double y = -777.0;
    std::string err;
    const bool ok = k::EvalMapper(KindOf(static_cast<int>(c.in[0])), numbers, c.in[1], &y, &err);
    d8test::Check(ok, famh::Where(row, c.label, Key(clause, "the call is accepted").c_str()).c_str());
    if (ok) famh::CheckNumber(row, c.label, Key(clause, "y"), y, c.want[0], c.tol);
  }
}
inline void RunMapperrefuse(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::vector<double> numbers(c.in.begin() + 2, c.in.end());
    double y = -777.0;
    std::string err;
    const bool ok = k::EvalMapper(KindOf(static_cast<int>(c.in[0])), numbers, c.in[1], &y, &err);
    d8test::Check(!ok, famh::Where(row, c.label, Key(clause, "the call is refused").c_str()).c_str());
    d8test::Check(!err.empty(), famh::Where(row, c.label, Key(clause, "a message is given").c_str()).c_str());
    d8test::Check(y == -777.0, famh::Where(row, c.label, Key(clause, "y is left as it was").c_str()).c_str());
  }
}

}  // namespace fam_censusthirtynine
