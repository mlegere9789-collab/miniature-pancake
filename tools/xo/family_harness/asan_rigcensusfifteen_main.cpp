#include <cstdio>
#include "dino8/kernel/rigmath_sq31.h"
int main() {
  namespace rm = dino8::kernel::rigmath31;
  rm::V3 h{{0, 0, 0}}, t{{0, 1, 0}}, g{{1, 0, 0}};
  std::printf("%g\n", rm::CalculateRoll(h, t, g));
  return 0;
}
