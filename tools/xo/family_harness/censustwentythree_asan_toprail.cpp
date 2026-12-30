// AddressSanitizer reproducer for the two undefined-behaviour survivors at bim3_calc.h:299 (TopRailElevation loop bound `i + 1 < profile.size()` mutated to `i + 1 <= size` or `i + 0 < size`).
// Build: g++ -std=c++17 -g -fsanitize=address -I <mutated copy of the include dir> censustwentythree_asan_toprail.cpp; both mutants abort with heap-buffer-overflow when a station lies beyond the end of the profile; the unmutated header prints "done".
#include "dino8/kernel/bim3_calc.h"
#include <cstdio>
using namespace dino8::kernel::bim3;
int main() {
  const std::vector<P2> prof = {{0, 0}, {9.6, 0.8}, {11.1, 0.8}, {20.7, 1.6}};
  double sum = 0;
  for (double s : {-1.0, 0.0, 5.0, 11.1, 20.7, 22.7}) sum += TopRailElevation(prof, s, 1.0, true);
  std::printf("done %g\n", sum);
}
