// Family test harness, generic part (P0-6). A family = one shared implementation + one generated data table with an
// independent oracle column + one registered test per Register row. This header holds what every family needs:
// byte and number comparison that names the failing row, case and position, and a scratch-file helper. Family-specific
// checks live next to it (see fam_dxf_support.h) and tools/xo/family_harness/README.md says how to add a family.
#pragma once

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "test_registry.h"

namespace famh {

inline std::string Where(const char* row, const char* label, const char* what) {
  return std::string(row) + " [" + label + "] " + what;
}

// A scratch file name that is unique per call and per process start.
inline std::string TempPath(const std::string& leaf) {
  static long counter = 0;
  const long stamp = static_cast<long>(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000007LL);
  return (std::filesystem::temp_directory_path() / ("d8_fam_" + std::to_string(stamp) + "_" + std::to_string(++counter) + "_" + leaf)).string();
}

inline std::string ReadBytes(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

inline bool Exists(const std::string& path) {
  std::error_code ec;
  return std::filesystem::exists(path, ec);
}

inline void Remove(const std::string& path) {
  std::error_code ec;
  std::filesystem::remove(path, ec);
}

// Compares two byte strings; on a mismatch the failure text gives the first differing offset and the bytes there.
inline void CheckBytes(const char* row, const char* label, const char* what, const std::string& got, const std::string& want) {
  const std::string name = Where(row, label, what);
  if (got == want) {
    d8test::Check(true, name.c_str());
    return;
  }
  std::size_t i = 0;
  while (i < got.size() && i < want.size() && got[i] == want[i]) ++i;
  char buf[200];
  std::snprintf(buf, sizeof buf, ": differs at byte %zu (got size %zu, want size %zu; got 0x%02X, want 0x%02X)", i, got.size(), want.size(),
                i < got.size() ? static_cast<unsigned>(static_cast<unsigned char>(got[i])) : 0u,
                i < want.size() ? static_cast<unsigned>(static_cast<unsigned char>(want[i])) : 0u);
  d8test::Check(false, (name + buf).c_str());
}

// |got - want| <= tol (tol 0 = equal); NaN never matches.
inline void CheckNumber(const char* row, const char* label, const std::string& what, double got, double want, double tol) {
  const bool ok = std::fabs(got - want) <= tol;
  char buf[160];
  std::snprintf(buf, sizeof buf, ": got %.17g, want %.17g, tolerance %g", got, want, tol);
  const std::string name = Where(row, label, what.c_str()) + (ok ? "" : buf);
  d8test::Check(ok, name.c_str());
}

}  // namespace famh
