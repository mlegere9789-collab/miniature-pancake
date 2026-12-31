// Shared checks of the geonodes census17 family: one runner per Register row (unpacking one table case into a call of the code under test and
// flattening the result into numbers). The comparison with the oracle's numbers is fam_geonodes::CheckGroup. Expected values are in
// data/fam_geonodescensusseventeen_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/geonodes_census17.h"
#include "fam_geonodescensusseventeen_types.h"
#include "fam_geonodes_support.h"

namespace fam_geonodescensusseventeen {

namespace gc = dino8::kernel::geonodes_census17;
using fam_geonodes::CheckGroup;
using fam_geonodes::I;
using fam_geonodes::Ints;
using fam_geonodes::Mask;
using Vec = std::vector<double>;

inline Vec DoublesOf(const std::vector<int>& v) { return Vec(v.begin(), v.end()); }
inline Vec DoublesOfFlags(const std::vector<char>& v) { return Vec(v.begin(), v.end()); }

// Flag lists are passed to the code under test as the raw table numbers (a char cast of each number, so 2, 3 and -1 reach the code unchanged).
inline std::vector<char> RawFlags(const Vec& v) {
  std::vector<char> r;
  for (double x : v) r.push_back(static_cast<char>(static_cast<int>(x)));
  return r;
}

// Strings are written as their character codes, each followed by a 0; the code 256 stands for a NUL character inside a string.
inline char CharOfCode(double x) { return x == 256.0 ? '\0' : static_cast<char>(static_cast<int>(x)); }
inline std::vector<std::string> StringsOf(const Vec& v) {
  std::vector<std::string> out;
  std::string cur;
  for (double x : v) {
    if (x == 0.0) {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += CharOfCode(x);
    }
  }
  return out;
}
inline std::string StringOf(const Vec& v) {
  std::string s;
  for (double x : v) s += CharOfCode(x);
  return s;
}
inline Vec CodesOfStrings(const std::vector<std::string>& v) {
  Vec out;
  for (const std::string& s : v) {
    for (char ch : s) out.push_back(ch == '\0' ? 256.0 : static_cast<double>(static_cast<unsigned char>(ch)));
    out.push_back(0.0);
  }
  return out;
}

inline Vec RunG0143(const Case& c) {
  const gc::SceneClock k = gc::SceneTimeAt(c.p.at(0), c.p.at(1), c.p.at(2));
  return {k.frame, k.seconds};
}
inline Vec RunG0048(const Case& c) {
  const std::vector<std::vector<int>> paths = gc::EdgePathsToCurves(Ints(c.a), Mask(c.b));
  Vec out;
  out.push_back(static_cast<double>(paths.size()));
  for (const std::vector<int>& p : paths) {
    out.push_back(static_cast<double>(p.size()));
    for (int v : p) out.push_back(v);
  }
  return out;
}
inline Vec RunG0047(const Case& c) {
  const gc::Duplicated d = gc::DuplicateElements(Mask(c.a), Ints(c.b));
  Vec out;
  out.push_back(static_cast<double>(d.source.size()));
  if (c.p.at(0) != 0.0) {  // a summary for the large cases: first and last source, last copy number
    if (!d.source.empty()) {
      out.push_back(d.source.front());
      out.push_back(d.source.back());
      out.push_back(d.copy.back());
    }
    return out;
  }
  for (int s : d.source) out.push_back(s);
  for (int k : d.copy) out.push_back(k);
  return out;
}
inline Vec RunG0195(const Case& c) { return CodesOfStrings(gc::RemoveNamedAttributes(StringsOf(c.a), StringOf(c.b))); }
inline Vec RunG0196(const Case& c) { return CodesOfStrings(gc::RenameAttribute(StringsOf(c.a), StringOf(c.b), StringOf(c.c))); }

inline gc::NamedAttributeTable TableOf(const Case& c) {
  gc::NamedAttributeTable t;
  t.names = StringsOf(c.a);
  std::size_t at = 0;
  for (double len : c.d) {
    std::vector<double> col;
    for (std::size_t i = 0; i < static_cast<std::size_t>(len); ++i) col.push_back(c.b.at(at++));
    t.columns.push_back(col);
  }
  return t;
}
inline Vec RunG0137(const Case& c) {
  const gc::NamedAttribute r = gc::NamedAttributeField(TableOf(c), StringOf(c.c), static_cast<std::size_t>(c.p.at(0)), c.p.at(1));
  Vec out;
  out.push_back(r.exists ? 1.0 : 0.0);
  for (double v : r.values) out.push_back(v);
  return out;
}
inline Vec RunG0254(const Case& c) {
  const std::size_t n = static_cast<std::size_t>(c.p.at(0));
  std::vector<char> sel;
  Vec val;
  for (std::size_t i = 0; i < n; ++i) sel.push_back(c.p.at(1 + i) != 0.0 ? 1 : 0);
  for (std::size_t i = 1 + n; i < c.p.size(); ++i) val.push_back(c.p[i]);
  return gc::StoreNamedAttribute(TableOf(c), StringOf(c.c), sel, val);
}

inline Vec RunG0117(const Case& c) { return gc::CurveTiltField(c.p.at(0) != 0.0, c.a, static_cast<std::size_t>(c.p.at(1))); }
inline Vec RunG0180(const Case& c) { return gc::NurbsWeightField(c.p.at(0) != 0.0, c.a, static_cast<std::size_t>(c.p.at(1))); }
inline Vec RunG0179(const Case& c) { return DoublesOf(gc::NurbsOrderField(c.p.at(0) != 0.0, Ints(c.a), static_cast<std::size_t>(c.p.at(1)))); }
inline Vec RunG0147(const Case& c) { return DoublesOf(gc::SplineResolutionField(c.p.at(0) != 0.0, Ints(c.a), static_cast<std::size_t>(c.p.at(1)))); }
inline Vec RunG0226(const Case& c) { return gc::SetCurveTilt(c.p.at(0) != 0.0, c.a, Mask(c.b), c.c); }
inline Vec RunG0240(const Case& c) { return gc::SetNurbsWeight(c.p.at(0) != 0.0, c.a, Mask(c.b), c.c); }
inline Vec RunG0144(const Case& c) { return DoublesOfFlags(gc::SmoothField(c.p.at(0) != 0.0, RawFlags(c.a), static_cast<std::size_t>(c.p.at(1)))); }
inline Vec RunG0118(const Case& c) { return RunG0144(c); }
inline Vec RunG0243(const Case& c) { return DoublesOfFlags(gc::SetShadeSmooth(c.p.at(0) != 0.0, RawFlags(c.a), RawFlags(c.b), RawFlags(c.c))); }

inline Vec RunG0105(const Case& c) {
  const gc::CsvTable t = gc::ImportCsv(StringOf(c.a), static_cast<char>(static_cast<int>(c.p.at(0))));
  Vec out;
  out.push_back(static_cast<double>(t.header.size()));
  out.push_back(static_cast<double>(t.rows.size()));
  if (t.header.empty()) return out;
  const Vec h = CodesOfStrings(t.header);
  out.insert(out.end(), h.begin(), h.end());
  for (const std::vector<std::string>& row : t.rows) {
    const Vec r = CodesOfStrings(row);
    out.insert(out.end(), r.begin(), r.end());
  }
  return out;
}

}  // namespace fam_geonodescensusseventeen
