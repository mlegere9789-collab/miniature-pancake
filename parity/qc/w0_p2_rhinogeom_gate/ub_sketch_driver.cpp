#include <cstdio>
#include <vector>
#include "data/fam_rhinogeom_data.h"
#include "dino8/kernel/cad2d_sketch.h"
int main() {
  namespace sk = dino8::kernel::cad2d::sketch_detail;
  using dino8::kernel::cad2d::P2;
  int bad = 0;
  for (const fam_rhinogeom::DpCase& c : fam_rhinogeom::DpCases()) {
    std::vector<P2> pts;
    for (const auto& p : c.pts) pts.push_back(P2{p.x, p.y});
    const auto got = sk::Simplify(pts, c.tol);
    std::vector<int> g(got.begin(), got.end());
    if (g != c.kept) { std::printf("MISMATCH %s\n", c.label); ++bad; }
  }
  std::printf("bad=%d\n", bad);
  return bad ? 1 : 0;
}
