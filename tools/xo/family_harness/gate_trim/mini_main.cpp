#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>
#include <string>
#include "test_registry.h"
namespace d8test {
static int fails = 0;
void Check(bool c, const char* w) { if (c) std::printf("ok: %s\n", w); else { std::fprintf(stderr, "FAILED: %s\n", w); ++fails; } }
int& Failures() { return fails; }
bool ShouldRun(const char*) { return true; }
bool ListMode() { return false; }
static std::vector<std::pair<std::string, TestFn>>& R() { static std::vector<std::pair<std::string, TestFn>> r; return r; }
Registrar::Registrar(const char* n, TestFn f) { R().push_back({n, f}); }
void RunExtras() { for (auto& p : R()) p.second(); }
}
int main() { d8test::RunExtras(); std::printf("failures %d\n", d8test::Failures()); return d8test::Failures() != 0; }
