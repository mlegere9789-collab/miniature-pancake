// AddressSanitizer reproducer for the two undefined-behaviour survivors at bim3_calc.h:299 (TopRailElevation loop bound `i + 1 < profile.size()` mutated to `i + 1 <= size` or `i + 0 < size`).
// Build: g++ -std=c++17 -g -fsanitize=address -I <mutated copy of the include dir> -I dino8-kernel/include censussixteen_asan_toprail.cpp; both mutants abort with heap-buffer-overflow at line 300; the unmutated header prints "done".
#include "dino8/kernel/bim3_calc.h"
#include <cstdio>
using namespace dino8::kernel::bim3;
int main() {
  std::vector<StairFlight> fl(2);
  for (auto& f : fl) { f.risers = 9; f.riser = 0.18; f.tread = 0.27; }
  auto prof = StairNosingProfile(fl, 1.0, 0.0);
  double sum = 0;
  for (double s : {-1.0, 0.0, 0.54, 2.16, 2.5, 3.16, 4.0, 5.32, 9.0}) sum += TopRailElevation(prof, s, 0.9, true);
  std::printf("done %g\n", sum);
}
