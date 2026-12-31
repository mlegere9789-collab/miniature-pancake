// Shared checks of the census88 family: one function per clause kind, each looping over the cases of one Register row.
// Expected values are in data/fam_censuseightyeight_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/command_prompt_census88.h"
#include "fam_censuseightyeight_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censuseightyeight {

namespace k = dino8::kernel::commandprompt_censuseightyeight;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline std::string At(const char* what, const char* in) { return std::string(what) + " for entry \"" + in + "\""; }

inline k::NumberSpec NumSpec(const NumDecl& d) {
  k::NumberSpec s;
  s.whole = d.whole;
  s.lo = d.lo;
  s.hi = d.hi;
  s.lo_excl = d.lo_excl;
  s.has_default = d.has_def;
  s.def = d.def;
  return s;
}

inline void CheckOutcome(const char* row, const char* label, const k::Outcome& o, const GetCase& c) {
  Ck(static_cast<int>(o.result) == c.result, row, label, At("result", c.in));
  Ck(o.text == c.text, row, label, At("text", c.in));
  Ck(o.message == c.message, row, label, At("message", c.in));
  Ck(o.index == c.index, row, label, At("index", c.in));
}

inline void CheckNumbers(const char* row, const std::vector<NumDecl>& specs, const std::vector<GetCase>& cases) {
  for (const GetCase& c : cases) CheckOutcome(row, "number", k::GetNumber(NumSpec(specs[static_cast<std::size_t>(c.spec)]), c.in), c);
}

inline void CheckStrings(const char* row, const std::vector<TextDecl>& specs, const std::vector<GetCase>& cases) {
  for (const GetCase& c : cases) {
    const TextDecl& d = specs[static_cast<std::size_t>(c.spec)];
    k::TextSpec s;
    s.max_len = d.max_len;
    s.has_default = d.has_def;
    s.def = d.def;
    CheckOutcome(row, "string", k::GetString(s, c.in), c);
  }
}

inline void CheckPoints(const char* row, const std::vector<PointCase>& cases) {
  for (const PointCase& c : cases) {
    k::Outcome o = k::GetPoint(c.last, c.in);
    Ck(static_cast<int>(o.result) == c.result, row, "point", At("result", c.in));
    Ck(o.text == c.text, row, "point", At("text", c.in));
    Ck(o.message == c.message, row, "point", At("message", c.in));
  }
}

inline void CheckClassify(const char* row, const std::vector<ClassCase>& cases) {
  for (const ClassCase& c : cases) {
    std::string v;
    k::Entry e = k::Classify(c.in, &v);
    Ck(static_cast<int>(e) == c.entry, row, "classify", At("entry kind", c.in));
    Ck(v == c.value, row, "classify", At("value", c.in));
  }
}

inline void CheckResults(const char* row, const std::vector<ResultCase>& cases, const char* const names[4]) {
  for (int i = 0; i < 4; ++i) Ck(std::string(k::ResultName(static_cast<k::Result>(i))) == names[i], row, "name", "result word of code " + std::to_string(i));
  for (const ResultCase& c : cases) {
    k::Result r = k::Result::Nothing;
    bool ok = k::ParseResult(c.in, &r);
    Ck(ok == c.ok, row, "parse", At("read or refused", c.in));
    if (ok && c.ok) Ck(static_cast<int>(r) == c.code, row, "parse", At("code", c.in));
  }
}

inline void CheckReads(const char* row, const std::vector<ReadCase>& real_cases, const std::vector<ReadCase>& whole_cases) {
  for (const ReadCase& c : real_cases) {
    double v = -777.0;
    bool ok = k::ParseReal(c.in, &v);
    Ck(ok == c.ok, row, "real", At("read or refused", c.in));
    if (ok && c.ok) Ck(v == c.value, row, "real", At("value", c.in));
  }
  for (const ReadCase& c : whole_cases) {
    long v = -777;
    bool ok = k::ParseWhole(c.in, &v);
    Ck(ok == c.ok, row, "whole", At("read or refused", c.in));
    if (ok && c.ok) Ck(static_cast<double>(v) == c.value, row, "whole", At("value", c.in));
  }
}

}  // namespace fam_censuseightyeight
