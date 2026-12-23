// SQ28 splitcad: shared helpers of the residual cad-2d rows (compare a vector with the generated table value and name the first difference).
#pragma once
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

#include "test_registry.h"

namespace sq28 {

inline bool NearVec(const std::vector<double>& got, const std::vector<double>& want, double tol, std::string* why) {
  if (got.size() != want.size()) {
    std::ostringstream o;
    o << "count " << got.size() << " instead of " << want.size();
    if (why) *why = o.str();
    return false;
  }
  for (std::size_t i = 0; i < got.size(); ++i) {
    if (!(std::fabs(got[i] - want[i]) <= tol)) {
      std::ostringstream o;
      o.precision(17);
      o << "value " << i << " is " << got[i] << " instead of " << want[i];
      if (why) *why = o.str();
      return false;
    }
  }
  return true;
}

// One reported check per table case: "<row>: <case label>", with the first difference appended when it fails.
inline void Report(const char* row, const char* label, bool ok, const std::string& why) {
  const std::string what = std::string(row) + ": " + label + (ok ? "" : " - " + why);
  d8test::Check(ok, what.c_str());
}

inline void ReportVec(const char* row, const char* label, const std::vector<double>& got, const std::vector<double>& want, double tol) {
  std::string why;
  const bool ok = NearVec(got, want, tol, &why);
  Report(row, label, ok, why);
}

inline bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

}  // namespace sq28
