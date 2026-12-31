// Shared checks of the census102 family: one function per clause of one Register row. Expected values are in
// data/fam_censushundredtwo_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/layout_edit_ops_census102.h"
#include "data/fam_censushundredtwo_data.h"
#include "fam_censushundredtwo_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censushundredtwo {

namespace lo = dino8::kernel::layouteditopsonehundredtwo;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline const RowCase& RowFor(const char* row) {
  for (const RowCase& c : k_rows)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a row case").c_str());
  return k_rows.front();
}

inline std::string Show(const std::vector<double>& v) {
  std::string s = "[";
  for (size_t i = 0; i < v.size() && i < 14; ++i) {
    char b[40];
    std::snprintf(b, sizeof b, "%s%.6g", i ? "," : "", v[i]);
    s += b;
  }
  return s + (v.size() > 14 ? ",...]" : "]");
}

// within 1e-12 relative, absolute below 1; lengths must match
inline bool Close(const std::vector<double>& got, const std::vector<double>& want) {
  if (got.size() != want.size()) return false;
  for (size_t i = 0; i < got.size(); ++i) {
    const double scale = std::fabs(want[i]) > 1 ? std::fabs(want[i]) : 1.0;
    if (!(std::fabs(got[i] - want[i]) <= 1e-12 * scale)) return false;
  }
  return true;
}

inline bool Same(const std::vector<double>& got, const std::vector<double>& want) {
  if (got.size() != want.size()) return false;
  for (size_t i = 0; i < got.size(); ++i)
    if (!(got[i] == want[i])) return false;
  return true;
}

inline bool StartsWith(const std::string& s, const std::string& p) { return s.compare(0, p.size(), p) == 0; }

inline void CheckDeclared(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<std::string>& names = lo::Names();
  Ck(names.size() == k_names.size(), row, c.op, "the table declares exactly " + std::to_string(k_names.size()) + " operations, got " + std::to_string(names.size()));
  for (size_t i = 0; i < names.size() && i < k_names.size(); ++i) Ck(names[i] == k_names[i], row, c.op, std::string("declared name ") + std::to_string(i) + " is " + k_names[i] + ", got " + names[i]);
  Ck(lo::Has(c.op), row, c.op, "the operation is declared");
  int times = 0;
  for (const std::string& n : names) times += (n == c.op);
  Ck(times == 1, row, c.op, "the name is declared once");
  Ck(!lo::Has(std::string(c.op) + "x"), row, c.op, "a longer name is not declared");
  Ck(!lo::Has(std::string(c.op).substr(1)), row, c.op, "a shorter name is not declared");
  Ck(!lo::Has(""), row, c.op, "the empty name is not declared");
  std::vector<double> out{1.0};
  std::string msg;
  Ck(!lo::Run("no.such_operation", c.cases.front().in, out, msg) && out.empty() && StartsWith(msg, "no.such_operation: "), row, c.op, "an unknown operation is refused by name with an empty result");
  Ck(!lo::Run(std::string(c.op) + "x", c.cases.front().in, out, msg) && out.empty(), row, c.op, "a name that only starts like the operation is refused");
}

inline void CheckResults(const char* row) {
  const RowCase& c = RowFor(row);
  int n = 0;
  for (const Case& k : c.cases) {
    if (!k.ok) continue;
    ++n;
    std::vector<double> out{99.0};
    std::string msg = "stale";
    const bool ok = lo::Run(c.op, k.in, out, msg);
    const std::string label = std::string(c.op) + " in " + Show(k.in);
    Ck(ok, row, label.c_str(), "accepted");
    Ck(msg.empty(), row, label.c_str(), "no message on success, got " + msg);
    Ck(k.exact ? Same(out, k.out) : Close(out, k.out), row, label.c_str(), "wanted " + Show(k.out) + ", got " + Show(out));
  }
  Ck(n >= 4, row, c.op, "at least four accepted inputs are offered");
}

inline void CheckRefusals(const char* row) {
  const RowCase& c = RowFor(row);
  int n = 0;
  const std::string prefix = std::string(c.op) + ": ";
  for (const Case& k : c.cases) {
    if (k.ok) continue;
    ++n;
    std::vector<double> out{99.0};
    std::string msg;
    const bool ok = lo::Run(c.op, k.in, out, msg);
    const std::string label = std::string(c.op) + " in " + Show(k.in);
    Ck(!ok, row, label.c_str(), "refused");
    Ck(out.empty(), row, label.c_str(), "empty result on refusal");
    Ck(StartsWith(msg, prefix) && msg.size() > prefix.size(), row, label.c_str(), "message starts with the operation name and says why, got " + msg);
  }
  Ck(n >= 2, row, c.op, "at least two refused inputs are offered");
  // a non-finite number in any position of any accepted input is refused, and so is any input one number longer or shorter when the length is fixed
  const double bad[3] = {std::nan(""), HUGE_VAL, -HUGE_VAL};
  for (const Case& k : c.cases) {
    if (!k.ok) continue;
    for (size_t i = 0; i < k.in.size(); ++i) {
      for (double b : bad) {
        std::vector<double> in = k.in, out{99.0};
        in[i] = b;
        std::string msg;
        const bool ok = lo::Run(c.op, in, out, msg);
        const std::string label = std::string(c.op) + " non-finite at " + std::to_string(i) + " in " + Show(k.in);
        Ck(!ok && out.empty() && StartsWith(msg, prefix) && msg.find("finite") != std::string::npos, row, label.c_str(), "a number that is not finite is refused with a message about it, got " + msg);
      }
    }
  }
  const size_t arity = lo::Arity(c.op);
  if (arity != 0) {
    const std::vector<double> base = c.cases.front().in;
    for (int d : {-1, 1}) {
      std::vector<double> in = base, out{99.0};
      if (d < 0) in.pop_back(); else in.push_back(1.0);
      std::string msg;
      Ck(!lo::Run(c.op, in, out, msg) && out.empty() && StartsWith(msg, prefix) && msg.find(std::to_string(arity)) != std::string::npos, row, c.op, "an input of the wrong length is refused naming the length wanted, got " + msg);
    }
  }
}

inline void CheckAgain(const char* row) {
  const RowCase& c = RowFor(row);
  int n = 0;
  for (const Case& k : c.cases) {
    if (k.in2.empty()) continue;
    ++n;
    std::vector<double> out;
    std::string msg;
    const bool ok = lo::Run(c.op, k.in2, out, msg);
    const std::string label = std::string(c.op) + " again from " + Show(k.in2);
    Ck(ok && (k.exact ? Same(out, k.out2) : Close(out, k.out2)), row, label.c_str(), "wanted " + Show(k.out2) + ", got " + Show(out));
  }
  if (n == 0) Ck(true, row, c.op, "no second application is defined for this operation");
}

}  // namespace fam_censushundredtwo
