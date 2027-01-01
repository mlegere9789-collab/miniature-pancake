// Shared checks of the census110 family: one function per implementation, each looping over the cases of one clause group of one Register row.
// Expected values are in data/fam_censusonehundredten_data.h (Python oracles); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/gh_censusonehundredten.h"
#include "fam_censusonehundredten_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusonehundredten {

namespace k = dino8::kernel::gh_censusonehundredten;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }
inline int Count(const char* row, const char* group, int n) {
  Ck(n > 0, row, group, "the clause group has cases");
  return n;
}
inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}
inline double D(const std::string& s) { return std::strtod(s.c_str(), nullptr); }
inline long long L(const std::string& s) { return std::strtoll(s.c_str(), nullptr, 10); }
inline bool T(const std::string& s) { return s == "1"; }
inline std::string Join(const Items& v) {
  std::string s = "[";
  for (const std::string& x : v) s += "<" + x + ">";
  return s + "]";
}
inline bool Close(double got, double want, double tol) {
  if (std::isnan(want)) return std::isnan(got);
  if (std::isinf(want)) return got == want;
  return tol < 0 ? std::fabs(got - want) <= -tol * std::fabs(want) : std::fabs(got - want) <= tol;
}
inline void CkNum(const char* row, const char* label, const std::string& name, double got, double want, double tol) {
  Ck(Close(got, want, tol), row, label, name + ": got " + Num(got) + ", want " + Num(want) + ", tolerance " + Num(tol));
}
inline void CkNums(const char* row, const char* label, const char* name, const std::vector<double>& got, const Items& want, double tol) {
  Ck(got.size() == want.size(), row, label, std::string(name) + ": number of values");
  for (size_t i = 0; i < got.size() && i < want.size(); ++i) CkNum(row, label, std::string(name) + " " + std::to_string(i), got[i], D(want[i]), tol);
}
inline std::string Show(const std::vector<k::Item>& v) {
  std::string s = "[";
  for (const k::Item& x : v) s += x.has_value() ? "<" + *x + ">" : "<null>";
  return s + "]";
}
inline std::string ShowTree(const Tree& t) {
  std::string s;
  for (const Branch& b : t) {
    s += "{";
    for (int p : b.path) s += std::to_string(p) + ";";
    s += "}" + Show(b.items);
  }
  return s;
}

#define D8_CASES(CASETYPE, CASES, GROUP) \
  int n = 0;                             \
  for (const CASETYPE& c : CASES) {      \
    if (std::string(c.clause) != GROUP) continue; \
    ++n;

inline int CheckSmaller(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    bool sm = true, se = false;
    const bool ok = k::SmallerThan(D(c.in[0]), D(c.in[1]), D(c.in[2]), sm, se);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the comparison is refused" : "the comparison is accepted");
    if (c.refuse) {
      Ck(sm && !se, row, c.label, "the outputs are left untouched");
      continue;
    }
    Ck(sm == T(c.want[0]), row, c.label, std::string("smaller is ") + c.want[0]);
    Ck(se == T(c.want[1]), row, c.label, std::string("smaller or equal is ") + c.want[1]);
  }
  return Count(row, group, n);
}

inline int CheckDateTime(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    long long ep = -777;
    std::string text = "untouched";
    const bool ok = k::CombineDateTime(static_cast<int>(L(c.in[0])), static_cast<int>(L(c.in[1])), static_cast<int>(L(c.in[2])), static_cast<int>(L(c.in[3])), static_cast<int>(L(c.in[4])),
                                       static_cast<int>(L(c.in[5])), ep, text);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the date is refused" : "the date is accepted");
    if (c.refuse) {
      Ck(ep == -777 && text == "untouched", row, c.label, "the outputs are left untouched");
      continue;
    }
    Ck(ep == L(c.want[0]), row, c.label, "seconds: got " + std::to_string(ep) + ", want " + c.want[0]);
    Ck(text == c.want[1], row, c.label, "text: got <" + text + ">, want <" + c.want[1] + ">");
  }
  return Count(row, group, n);
}

inline int CheckSmooth(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    std::vector<double> v;
    for (const std::string& s : c.in2) v.push_back(D(s));
    std::vector<double> out = {-777.0};
    const bool ok = k::SmoothNumbers(v, D(c.in[0]), static_cast<int>(L(c.in[1])), out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the smoothing is refused" : "the smoothing is accepted");
    if (c.refuse) {
      Ck(out.size() == 1 && out[0] == -777.0, row, c.label, "the result is left untouched");
      continue;
    }
    CkNums(row, c.label, "number", out, c.want, c.tol);
  }
  return Count(row, group, n);
}

// in = {"P" or "R", x, y}: P = rectangular to polar (want modulus, argument), R = polar to rectangular (want re, im)
inline int CheckComplex(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    double p = -777, q = -777;
    const bool polar = c.in[0] == "P";
    const bool ok = polar ? k::ComplexToPolar(D(c.in[1]), D(c.in[2]), p, q) : k::ComplexFromPolar(D(c.in[1]), D(c.in[2]), p, q);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the conversion is refused" : "the conversion is accepted");
    if (c.refuse) {
      Ck(p == -777 && q == -777, row, c.label, "the outputs are left untouched");
      continue;
    }
    CkNum(row, c.label, polar ? "modulus" : "real part", p, D(c.want[0]), c.tol);
    CkNum(row, c.label, polar ? "argument" : "imaginary part", q, D(c.want[1]), c.tol);
  }
  return Count(row, group, n);
}

inline int CheckCross(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    Items a = {"untouched"}, b = {"untouched"};
    k::CrossReference(c.in, c.in2, a, b);
    Ck(a == c.want, row, c.label, "first list got " + Join(a) + ", want " + Join(c.want));
    Ck(b == c.want2, row, c.label, "second list got " + Join(b) + ", want " + Join(c.want2));
  }
  return Count(row, group, n);
}

inline int CheckCombine(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    std::vector<bool> mask;
    for (const std::string& s : c.in3) mask.push_back(T(s));
    Items out = {"untouched"};
    const bool ok = k::CombineData(c.in, c.in2, mask, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the combination is refused" : "the combination is accepted");
    Ck(out == (c.refuse ? Items{"untouched"} : c.want), row, c.label, "got " + Join(out) + ", want " + Join(c.refuse ? Items{"untouched"} : c.want));
  }
  return Count(row, group, n);
}

// in = {start, count}, in2 = steps
inline int CheckSeries(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    std::vector<double> steps;
    for (const std::string& s : c.in2) steps.push_back(D(s));
    std::vector<double> out = {-777.0};
    const bool ok = k::SteppedSeries(D(c.in[0]), steps, static_cast<int>(L(c.in[1])), out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the series is refused" : "the series is accepted");
    if (c.refuse) {
      Ck(out.size() == 1 && out[0] == -777.0, row, c.label, "the result is left untouched");
      continue;
    }
    CkNums(row, c.label, "number", out, c.want, c.tol);
  }
  return Count(row, group, n);
}

// in = {first, last, step}
inline int CheckChars(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    Items out = {"untouched"};
    const bool ok = k::CharSequence(c.in[0], c.in[1], static_cast<int>(L(c.in[2])), out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the series is refused" : "the series is accepted");
    Ck(out == (c.refuse ? Items{"untouched"} : c.want), row, c.label, "got " + Join(out) + ", want " + Join(c.refuse ? Items{"untouched"} : c.want));
  }
  return Count(row, group, n);
}

// in = keys, in2 = values, in3 = {key}; want = {code, value}
inline int CheckLookup(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    std::string value = "untouched";
    const int code = k::KeyValueSearch(c.in, c.in2, c.in3[0], value);
    Ck(code == L(c.want[0]), row, c.label, "code " + std::to_string(code) + ", want " + c.want[0]);
    Ck(value == (code == 0 ? c.want[1] : "untouched"), row, c.label, "value <" + value + ">");
  }
  return Count(row, group, n);
}

// in = {text, mode}
inline int CheckTrim(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    std::string out = "untouched";
    const bool ok = k::TextTrim(c.in[0], static_cast<int>(L(c.in[1])), out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the mode is refused" : "the trim is accepted");
    const std::string want = c.refuse ? "untouched" : c.want[0];
    Ck(out == want, row, c.label, "got <" + out + ">, want <" + want + ">");
  }
  return Count(row, group, n);
}

inline bool SameTree(const Tree& a, const Tree& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].path != b[i].path || a[i].items != b[i].items) return false;
  return true;
}

inline int CheckClean(const char* row, const std::vector<TreeCase>& cases, const char* group) {
  D8_CASES(TreeCase, cases, group)
    const Tree got = k::CleanTree(c.source, c.flag1, c.flag2);
    Ck(SameTree(got, c.want), row, c.label, "got " + ShowTree(got) + ", want " + ShowTree(c.want));
  }
  return Count(row, group, n);
}

inline int CheckMatch(const char* row, const std::vector<TreeCase>& cases, const char* group) {
  D8_CASES(TreeCase, cases, group)
    Tree out = {B({99}, {I("untouched")})};
    const bool ok = k::MatchTree(c.source, c.guide, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the match is refused" : "the match is accepted");
    const Tree want = c.refuse ? Tree{B({99}, {I("untouched")})} : c.want;
    Ck(SameTree(out, want), row, c.label, "got " + ShowTree(out) + ", want " + ShowTree(want));
  }
  return Count(row, group, n);
}

// in = list, in2 = {offset, wrap}; want items: "S" + text, or "N" for null
inline int CheckRelative(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    const std::vector<k::Item> got = k::RelativeItems(c.in, L(c.in2[0]), T(c.in2[1]));
    Ck(got.size() == c.want.size(), row, c.label, "number of items, got " + Show(got));
    for (size_t i = 0; i < got.size() && i < c.want.size(); ++i) {
      const bool null = c.want[i] == "N";
      Ck(got[i].has_value() == !null, row, c.label, "item " + std::to_string(i) + (null ? " is null" : " is present"));
      if (!null && got[i].has_value()) Ck(*got[i] == c.want[i].substr(1), row, c.label, "item " + std::to_string(i) + " is <" + c.want[i].substr(1) + ">, got <" + *got[i] + ">");
    }
  }
  return Count(row, group, n);
}

inline std::string ShowRgba(const k::Rgba& v) { return "(" + std::to_string(v[0]) + "," + std::to_string(v[1]) + "," + std::to_string(v[2]) + "," + std::to_string(v[3]) + ")"; }

// in = {r, g, b, a}
inline int CheckFractions(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    k::Rgba out = {-7, -7, -7, -7};
    const bool ok = k::ColourFromFractions(D(c.in[0]), D(c.in[1]), D(c.in[2]), D(c.in[3]), out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the colour is refused" : "the colour is accepted");
    const k::Rgba want = c.refuse ? k::Rgba{-7, -7, -7, -7} : k::Rgba{static_cast<int>(L(c.want[0])), static_cast<int>(L(c.want[1])), static_cast<int>(L(c.want[2])), static_cast<int>(L(c.want[3]))};
    Ck(out == want, row, c.label, "got " + ShowRgba(out) + ", want " + ShowRgba(want));
  }
  return Count(row, group, n);
}

// in = {r, g, b, a} bytes; want = {alpha, hue, saturation, value}
inline int CheckSplitColour(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    double a = -777, h = -777, s = -777, v = -777;
    const k::Rgba in = {static_cast<int>(L(c.in[0])), static_cast<int>(L(c.in[1])), static_cast<int>(L(c.in[2])), static_cast<int>(L(c.in[3]))};
    const bool ok = k::SplitAhsv(in, a, h, s, v);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the colour is refused" : "the colour is accepted");
    if (c.refuse) {
      Ck(a == -777 && h == -777 && s == -777 && v == -777, row, c.label, "the outputs are left untouched");
      continue;
    }
    CkNum(row, c.label, "alpha", a, D(c.want[0]), c.tol);
    CkNum(row, c.label, "hue", h, D(c.want[1]), c.tol);
    CkNum(row, c.label, "saturation", s, D(c.want[2]), c.tol);
    CkNum(row, c.label, "value", v, D(c.want[3]), c.tol);
  }
  return Count(row, group, n);
}

// in = c1 bytes, in2 = c2 bytes, in3 = {t}
inline int CheckBlend(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(Case, cases, group)
    const k::Rgba c1 = {static_cast<int>(L(c.in[0])), static_cast<int>(L(c.in[1])), static_cast<int>(L(c.in[2])), static_cast<int>(L(c.in[3]))};
    const k::Rgba c2 = {static_cast<int>(L(c.in2[0])), static_cast<int>(L(c.in2[1])), static_cast<int>(L(c.in2[2])), static_cast<int>(L(c.in2[3]))};
    k::Rgba out = {-7, -7, -7, -7};
    const bool ok = k::BlendColours(c1, c2, D(c.in3[0]), out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the blend is refused" : "the blend is accepted");
    const k::Rgba want = c.refuse ? k::Rgba{-7, -7, -7, -7} : k::Rgba{static_cast<int>(L(c.want[0])), static_cast<int>(L(c.want[1])), static_cast<int>(L(c.want[2])), static_cast<int>(L(c.want[3]))};
    Ck(out == want, row, c.label, "got " + ShowRgba(out) + ", want " + ShowRgba(want));
  }
  return Count(row, group, n);
}

#undef D8_CASES

}  // namespace fam_censusonehundredten
