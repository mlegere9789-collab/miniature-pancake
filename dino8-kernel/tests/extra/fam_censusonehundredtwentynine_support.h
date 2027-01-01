// Shared checks of the census129 family: one runner per clause group of one Register row plus one adapter per implementation function.
// Expected values are in data/fam_censusonehundredtwentynine_data.h (Python oracles); the only quantities computed here are closed-form counts and
// areas of the input rectangle or polygon, never a value taken from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/gh_censusonehundredtwentynine.h"
#include "fam_censusonehundredtwentynine_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusonehundredtwentynine {

namespace k = dino8::kernel::gh_censusonehundredtwentynine;
using Vec = std::vector<double>;
using Adapter = std::string (*)(const Vec&, Vec&);

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }
inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}
inline bool Close(double got, double want, double tol) {
  if (std::isnan(got) || std::isnan(want)) return false;
  return tol < 0 ? std::fabs(got - want) <= -tol * std::fabs(want) : std::fabs(got - want) <= tol;
}

inline double SentinelValue() { return -777.25; }

// Newell area of a flat polygon.
inline double PolyArea(const double* p, std::size_t n) {
  double sx = 0, sy = 0, sz = 0;
  for (std::size_t i = 0; i < n; ++i) {
    const double* a = p + 3 * i;
    const double* b = p + 3 * ((i + 1) % n);
    sx += (a[1] - b[1]) * (a[2] + b[2]);
    sy += (a[2] - b[2]) * (a[0] + b[0]);
    sz += (a[0] - b[0]) * (a[1] + b[1]);
  }
  return 0.5 * std::sqrt(sx * sx + sy * sy + sz * sz);
}

// Adds the areas and the face count of an output made of [corner count, coordinates...] faces.
inline bool SumFaces(const Vec& out, double& area, std::size_t& faces) {
  area = 0;
  faces = 0;
  std::size_t i = 0;
  while (i < out.size()) {
    const std::size_t n = static_cast<std::size_t>(out[i]);
    if (n < 3 || i + 1 + 3 * n > out.size()) return false;
    area += PolyArea(&out[i + 1], n);
    i += 1 + 3 * n;
    ++faces;
  }
  return true;
}

inline std::size_t PanelCount(AreaMode m, int nu, int nv) {
  const std::size_t u = static_cast<std::size_t>(nu), v = static_cast<std::size_t>(nv);
  switch (m) {
    case AreaMode::kTriangle: return 2 * u * v;
    case AreaMode::kStaggered: return ((v + 1) / 2) * u + (v / 2) * (u + 1);
    default: return u * v;
  }
}

inline void CheckArea(const char* row, const Case& c, const Vec& out, AreaMode mode) {
  double area = 0;
  std::size_t faces = 0;
  Ck(SumFaces(out, area, faces), row, c.label, "the result is a list of faces");
  if (mode == AreaMode::kPolygon) {
    const double want = PolyArea(c.in.data(), c.in.size() / 3);
    Ck(Close(area, want, -1e-12), row, c.label, "areas add up: got " + Num(area) + ", want " + Num(want));
  } else {
    const double w = c.in[0], h = c.in[1];
    const double want = mode == AreaMode::kDiamond ? w * h / 2 : w * h;
    Ck(Close(area, want, -1e-12), row, c.label, "areas add up: got " + Num(area) + ", want " + Num(want));
    const std::size_t cnt = PanelCount(mode, static_cast<int>(c.in[2]), static_cast<int>(c.in[3]));
    Ck(faces == cnt, row, c.label, "panel count: got " + std::to_string(faces) + ", want " + std::to_string(cnt));
  }
}

// Runs every case of the clause through the adapter. A refused case must give exactly the expected message and leave a pre-filled result alone.
inline void RunCases(const char* row, const std::vector<Case>& table, const char* clause, Adapter f, AreaMode area = AreaMode::kNone) {
  int n = 0;
  for (const Case& c : table) {
    if (std::string(c.clause) != clause) continue;
    ++n;
    Vec out = {SentinelValue()};
    const std::string got = f(c.in, out);
    if (*c.err) {
      Ck(got == c.err, row, c.label, "message: got <" + got + ">, want <" + c.err + ">");
      Ck(out.size() == 1 && out[0] == SentinelValue(), row, c.label, "the result is left unchanged on a refusal");
      continue;
    }
    Ck(got.empty(), row, c.label, "accepted, got message <" + got + ">");
    if (!got.empty()) continue;
    std::string diff;
    if (out.size() != c.want.size()) {
      diff = "result length: got " + std::to_string(out.size()) + ", want " + std::to_string(c.want.size());
    } else {
      for (std::size_t i = 0; i < out.size() && diff.empty(); ++i)
        if (!Close(out[i], c.want[i], c.tol)) diff = "value " + std::to_string(i) + ": got " + Num(out[i]) + ", want " + Num(c.want[i]) + ", tolerance " + Num(c.tol);
    }
    Ck(diff.empty(), row, c.label, diff);
    if (!diff.empty()) continue;
    if (area != AreaMode::kNone) CheckArea(row, c, out, area);
  }
  Ck(n > 0, row, clause, "the clause group has cases");
}

inline void RunWords(const char* row, const std::vector<TextCase>& table, const char* clause) {
  int n = 0;
  for (const TextCase& c : table) {
    if (std::string(c.clause) != clause) continue;
    ++n;
    int idx = -42;
    const std::string got = k::RoughnessIndex(c.word, idx);
    if (*c.err) {
      Ck(got == c.err, row, c.label, "message: got <" + got + ">, want <" + c.err + ">");
      Ck(idx == -42, row, c.label, "the result is left unchanged on a refusal");
    } else {
      Ck(got.empty() && idx == c.want, row, c.label, "index: got " + std::to_string(idx) + ", want " + std::to_string(c.want) + ", message <" + got + ">");
    }
  }
  Ck(n > 0, row, clause, "the clause group has cases");
}

inline void CheckWordList(const char* row, const std::vector<std::string>& want) {
  Ck(k::RoughnessWords() == want, row, "word list", "the declared roughness words equal the oracle list exactly");
}

// ---- adapters: input numbers -> implementation call -> result numbers ----
inline int I(double v) { return static_cast<int>(v); }
inline Vec Tail(const Vec& v, std::size_t from) { return v.size() > from ? Vec(v.begin() + static_cast<std::ptrdiff_t>(from), v.end()) : Vec(); }
inline Vec Flatten(const k::Faces& faces) {
  Vec r;
  for (const Vec& f : faces) {
    r.push_back(static_cast<double>(f.size() / 3));
    r.insert(r.end(), f.begin(), f.end());
  }
  return r;
}
// A point written as a length followed by that many numbers; advances the position.
inline Vec TakePoint(const Vec& in, std::size_t& pos) {
  const std::size_t n = static_cast<std::size_t>(in[pos++]);
  Vec p(in.begin() + static_cast<std::ptrdiff_t>(pos), in.begin() + static_cast<std::ptrdiff_t>(pos + n));
  pos += n;
  return p;
}

// Result structs and face lists are handed to the function pre-filled with a sentinel; after a refusal the adapter leaves the one-number sentinel
// result alone only when every field of the real result object is still the sentinel, otherwise it reports the changed fields plus two extra
// numbers so that the runner's unchanged-on-refusal check fails.
inline void Report(const std::string& e, Vec& out, const Vec& fields, const Vec& prefill) {
  if (e.empty()) {
    out = fields;
    return;
  }
  if (fields != prefill) {
    out = fields;
    out.push_back(SentinelValue());
    out.push_back(SentinelValue());
  }
}
inline k::Faces PrefilledFaces() { return k::Faces{Vec{SentinelValue()}}; }

inline std::string AdPeriod(const Vec& in, Vec& out) {
  k::PeriodSpec p;
  if (in.size() > 0) p.startMonth = I(in[0]);
  if (in.size() > 1) p.startDay = I(in[1]);
  if (in.size() > 2) p.startHour = I(in[2]);
  if (in.size() > 3) p.endMonth = I(in[3]);
  if (in.size() > 4) p.endDay = I(in[4]);
  if (in.size() > 5) p.endHour = I(in[5]);
  if (in.size() > 6) p.timestep = I(in[6]);
  long steps = -777;
  const std::string e = k::AnalysisPeriodSteps(p, steps);
  Report(e, out, {static_cast<double>(steps)}, {-777.0});
  return e;
}
inline std::string AdChoices(const Vec&, Vec& out) {
  out.clear();
  for (int t : k::TimestepChoices()) out.push_back(t);
  return "";
}
inline std::string AdJulian(const Vec& in, Vec& out) {
  k::Date d;
  d.year = d.month = d.day = -777;
  const std::string e = k::JulianToGregorian(I(in[0]), I(in[1]), I(in[2]), d);
  Report(e, out, {static_cast<double>(d.year), static_cast<double>(d.month), static_cast<double>(d.day)}, {-777.0, -777.0, -777.0});
  return e;
}
inline std::string AdElastic(const Vec& in, Vec& out) {
  k::Elastic r;
  r.shear = r.bulk = r.lame = SentinelValue();
  const std::string e = k::ElasticConstants(in[0], in[1], r);
  Report(e, out, {r.shear, r.bulk, r.lame}, {SentinelValue(), SentinelValue(), SentinelValue()});
  return e;
}
inline std::string AdLayer(const Vec& in, Vec& out) {
  k::Layer r;
  r.resistance = r.massPerArea = r.heatCapacityPerArea = SentinelValue();
  const std::string e = k::OpaqueLayer(in[0], in[1], in[2], in[3], r);
  Report(e, out, {r.resistance, r.massPerArea, r.heatCapacityPerArea}, {SentinelValue(), SentinelValue(), SentinelValue()});
  return e;
}
inline std::string AdAssembly(const Vec& in, Vec& out) {
  k::Assembly r;
  r.totalResistance = r.transmittance = SentinelValue();
  const double inside = in[0], outside = in[1];
  const std::string e = k::OpaqueAssembly(Tail(in, 2), std::isnan(inside) ? nullptr : &inside, std::isnan(outside) ? nullptr : &outside, r);
  Report(e, out, {r.totalResistance, r.transmittance}, {SentinelValue(), SentinelValue()});
  return e;
}
inline std::string AdThermal(const Vec& in, Vec& out) {
  k::Thermal r;
  r.strain = r.force = SentinelValue();
  const std::string e = k::TemperatureLoad(in[0], in[1], in[2], in[3], r);
  Report(e, out, {r.strain, r.force}, {SentinelValue(), SentinelValue()});
  return e;
}
inline std::string AdGrid(const Vec& in, Vec& out) { return k::PointGrid(I(in[0]), I(in[1]), in[2], in[3], in[4], out); }
inline std::string AdLegend(const Vec& in, Vec& out) { return k::LegendBreaks(in[0], in[1], in.size() > 2 ? I(in[2]) : 0, out); }
inline std::string AdAverage(const Vec& in, Vec& out) { return k::AverageBlocks(Tail(in, 1), I(in[0]), out); }

inline std::string Faced(const std::string& e, const k::Faces& faces, Vec& out) {
  const bool untouched = faces.size() == 1 && faces[0].size() == 1 && faces[0][0] == SentinelValue();
  if (e.empty() || !untouched) {
    out = Flatten(faces);
    if (!e.empty()) {
      out.push_back(SentinelValue());
      out.push_back(SentinelValue());
    }
  }
  return e;
}
inline std::string AdSplitTri(const Vec& in, Vec& out) {
  k::Faces f = PrefilledFaces();
  const std::string e = k::SplitTriangle(in, f);
  return Faced(e, f, out);
}
inline std::string AdSplitQuad(const Vec& in, Vec& out) {
  k::Faces f = PrefilledFaces();
  const std::string e = k::SplitQuad(in, f);
  return Faced(e, f, out);
}
inline std::string AdMidEdge(const Vec& in, Vec& out) {
  k::Faces f = PrefilledFaces();
  const std::string e = k::MidEdgeTriangle(in, f);
  return Faced(e, f, out);
}
inline std::string AdQuadPanels(const Vec& in, Vec& out) {
  k::Faces f = PrefilledFaces();
  const std::string e = k::QuadPanels(in[0], in[1], I(in[2]), I(in[3]), f);
  return Faced(e, f, out);
}
inline std::string AdTriPanels(const Vec& in, Vec& out) {
  k::Faces f = PrefilledFaces();
  const std::string e = k::TrianglePanels(in[0], in[1], I(in[2]), I(in[3]), f);
  return Faced(e, f, out);
}
inline std::string AdDiamondPanels(const Vec& in, Vec& out) {
  k::Faces f = PrefilledFaces();
  const std::string e = k::DiamondPanels(in[0], in[1], I(in[2]), I(in[3]), f);
  return Faced(e, f, out);
}
inline std::string AdStaggeredPanels(const Vec& in, Vec& out) {
  k::Faces f = PrefilledFaces();
  const std::string e = k::StaggeredPanels(in[0], in[1], I(in[2]), I(in[3]), f);
  return Faced(e, f, out);
}
inline std::string AdLengthGoal(const Vec& in, Vec& out) {
  std::size_t pos = 0;
  const Vec p0 = TakePoint(in, pos);
  const Vec p1 = TakePoint(in, pos);
  return k::LengthGoal(p0, p1, in[pos], in[pos + 1], out);
}
inline std::string AdSpring(const Vec& in, Vec& out) {
  std::size_t pos = 0;
  const Vec a0 = TakePoint(in, pos);
  const Vec a1 = TakePoint(in, pos);
  const Vec q0 = TakePoint(in, pos);
  const Vec q1 = TakePoint(in, pos);
  return k::SpringFromLine(a0, a1, q0, q1, in[pos], out);
}
inline std::string AdUnary(const Vec& in, Vec& out) {
  std::size_t pos = 0;
  const Vec d = TakePoint(in, pos);
  return k::UnaryForce(d, in[pos], out);
}

}  // namespace fam_censusonehundredtwentynine
