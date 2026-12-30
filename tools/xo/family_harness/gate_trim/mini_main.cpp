// Small test runner for the reduced gate project: the same environment switches as the kernel test binary (DINO8_TEST_LIST=1 lists the names without
// running, DINO8_TEST_FILTER holds a substring or a comma separated list of names), Check prints "ok:" or "FAILED:" lines and the exit status is non-zero
// after a failure.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "test_registry.h"

namespace d8test {
static int fails = 0;
void Check(bool c, const char* w) {
  if (c) {
    std::printf("ok: %s\n", w);
  } else {
    std::fprintf(stderr, "FAILED: %s\n", w);
    ++fails;
  }
}
int& Failures() { return fails; }
static bool ListFlag() {
  const char* v = std::getenv("DINO8_TEST_LIST");
  return v && std::string(v) == "1";
}
bool ListMode() { return ListFlag(); }
bool ShouldRun(const char* name) {
  const char* f = std::getenv("DINO8_TEST_FILTER");
  bool pass = true;
  if (f && *f) {
    pass = false;
    const std::string list = f;
    std::size_t at = 0;
    while (at <= list.size()) {
      std::size_t comma = list.find(',', at);
      if (comma == std::string::npos) comma = list.size();
      const std::string part = list.substr(at, comma - at);
      if (!part.empty() && std::string(name).find(part) != std::string::npos) pass = true;
      at = comma + 1;
    }
  }
  if (pass && ListFlag()) {
    std::printf("%s\n", name);
    return false;
  }
  return pass;
}
static std::vector<std::pair<std::string, TestFn>>& Tests() {
  static std::vector<std::pair<std::string, TestFn>> t;
  return t;
}
Registrar::Registrar(const char* n, TestFn f) { Tests().push_back({n, f}); }
void RunExtras() {
  std::vector<std::pair<std::string, TestFn>> t = Tests();
  std::sort(t.begin(), t.end(), [](const std::pair<std::string, TestFn>& a, const std::pair<std::string, TestFn>& b) { return a.first < b.first; });
  for (const auto& p : t)
    if (ShouldRun(p.first.c_str())) p.second();
}
}  // namespace d8test

int main() {
  d8test::RunExtras();
  if (!d8test::ListMode()) std::printf("failures %d\n", d8test::Failures());
  return d8test::Failures() != 0;
}
