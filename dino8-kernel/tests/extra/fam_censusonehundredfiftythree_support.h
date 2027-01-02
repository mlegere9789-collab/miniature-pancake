// Shared checks of the census153 family: one runner per clause group of one Register row. Expected values are in data/fam_censusonehundredfiftythree_data.h
// (made by independent Python oracles); nothing is computed from the code under test here.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/calc_censusonehundredfiftythree.h"
#include "fam_censusonehundredfiftythree_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusonehundredfiftythree {

namespace k = dino8::kernel::calc_censusonehundredfiftythree;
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

// Runs every case of the clause through the adapter. A refused case must give exactly the expected message and leave a pre-filled result alone.
inline void RunCases(const char* row, const std::vector<Case>& table, const char* clause, Adapter f) {
  int n = 0;
  for (const Case& c : table) {
    if (std::string(c.clause) != clause) continue;
    ++n;
    Vec out = {SentinelValue(), SentinelValue() + 1};
    const std::string got = f(c.in, out);
    if (*c.err) {
      Ck(got == c.err, row, c.label, "message: got <" + got + ">, want <" + c.err + ">");
      Ck(out.size() == 2 && out[0] == SentinelValue() && out[1] == SentinelValue() + 1, row, c.label, "the result is left unchanged on a refusal");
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
  }
  Ck(n > 0, row, clause, "the clause group has cases");
}

enum class TextFn { kLen, kStr, kSub };

inline void RunTexts(const char* row, const std::vector<TextCase>& table, const char* clause, TextFn fn) {
  int n = 0;
  for (const TextCase& c : table) {
    if (std::string(c.clause) != clause) continue;
    ++n;
    double num = SentinelValue();
    std::string text = "unchanged";
    std::string got;
    if (fn == TextFn::kLen) got = k::StrLen(c.a, num);
    else if (fn == TextFn::kStr) got = k::StrStr(c.a, c.b, num);
    else got = k::StrSub(c.a, c.n1, c.n2, text);
    if (*c.err) {
      Ck(got == c.err, row, c.label, "message: got <" + got + ">, want <" + c.err + ">");
      Ck(num == SentinelValue() && text == "unchanged", row, c.label, "the result is left unchanged on a refusal");
      continue;
    }
    Ck(got.empty(), row, c.label, "accepted, got message <" + got + ">");
    if (fn == TextFn::kSub) Ck(text == c.want_text, row, c.label, "text: got <" + text + ">, want <" + c.want_text + ">");
    else Ck(num == c.want_num, row, c.label, "number: got " + Num(num) + ", want " + Num(c.want_num));
  }
  Ck(n > 0, row, clause, "the clause group has cases");
}

}  // namespace fam_censusonehundredfiftythree
