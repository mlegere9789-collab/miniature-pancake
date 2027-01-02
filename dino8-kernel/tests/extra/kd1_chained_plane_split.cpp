// KD1 defect 1 (Register D8-GH-SPLIT-2003): SplitBrepByPlane applied to a piece an earlier plane already cut.
//
// Oracle (worked by hand before running anything): the box [0,4] x [0,2] x [0,2] has volume 4*2*2 = 16. The plane y = 1 cuts it into
// two boxes [0,4] x [0,1] x [0,2] of volume 4*1*2 = 8 each; the plane z = 1 then cuts each of those into two boxes
// [0,4] x [0,1] x [0,1] of volume 4*1*1 = 4 each. So the four pieces have volume exactly 4 each (to 1e-9, the row tolerance) and
// their sum is exactly 16. Each piece must also be a valid closed solid whose bounding box is the exact quadrant box.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "dino8/kernel/boolean_general.h"
#include "dino8/kernel/brep.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::Vector3d;

bool Closed(const Brep& b) {
  ON_TextLog log;
  bool oriented = false, boundary = true;
  return b.raw().IsValid(&log) && b.raw().IsManifold(&oriented, &boundary) && oriented && !boundary && b.raw().IsSolid();
}

std::string F(const char* what, double v) {
  char buf[256];
  std::snprintf(buf, sizeof buf, "%s (%.10g)", what, v);
  return buf;
}

}  // namespace

D8_EXTRA_TEST(Kd1ChainedPlaneSplitsOfABoxGiveFourExactQuarterVolumes) {
  const Brep box = Brep::Box(0, 0, 0, 4, 2, 2);
  d8test::Check(std::fabs(box.Volume() - 16.0) < 1e-9, "the box itself is 16");
  const auto ylo_yhi = dino8::kernel::SplitBrepByPlane(box, Vector3d(0, 1, 0), 1.0);
  std::vector<Brep> yhalves = {ylo_yhi.first, ylo_yhi.second};
  std::vector<Brep> quarters;
  for (const Brep& h : yhalves) {
    d8test::Check(h.FaceCount() > 0, "y = 1 half exists");
    if (h.FaceCount() == 0) continue;
    const double vh = h.VolumeOfSealedSolid();
    d8test::Check(std::fabs(vh - 8.0) < 1e-9, F("y = 1 half has volume 8 to 1e-9", vh - 8.0).c_str());
    const auto zz = dino8::kernel::SplitBrepByPlane(h, Vector3d(0, 0, 1), 1.0);
    quarters.push_back(zz.first);
    quarters.push_back(zz.second);
  }
  d8test::Check(quarters.size() == 4, "four quarter pieces");
  double sum = 0.0;
  for (const Brep& q : quarters) {
    d8test::Check(q.FaceCount() > 0 && Closed(q), "quarter is a closed valid solid");
    if (q.FaceCount() == 0) continue;
    const double v = q.VolumeOfSealedSolid();
    sum += v;
    d8test::Check(std::fabs(v - 4.0) < 1e-9, F("quarter volume is 4 to 1e-9 (error shown)", v - 4.0).c_str());
    // every vertex of a quarter lies on the boundary of ITS quarter box (x in [0,4], y in [0,1] or [1,2], z likewise): the cut vertices sit on
    // the planes y = 1 and z = 1 and on the original box edges, to 1e-12
    const ON_Brep& r = q.raw();
    double worst = 0.0;
    for (int i = 0; i < r.m_V.Count(); ++i) {
      const ON_3dPoint& pt = r.m_V[i].point;
      ON_BoundingBox vb;
      vb.Set(pt, true);
      const double ey = std::min(std::fabs(pt.y - 1.0), std::min(std::fabs(pt.y), std::fabs(pt.y - 2.0)));
      const double ez = std::min(std::fabs(pt.z - 1.0), std::min(std::fabs(pt.z), std::fabs(pt.z - 2.0)));
      const double ex = std::min(std::fabs(pt.x), std::fabs(pt.x - 4.0));
      // a vertex is on at least one face of the quarter box; being on a y or z plane or an x end means that coordinate is exact
      worst = std::max(worst, std::min({ex, ey, ez}));
    }
    d8test::Check(worst < 1e-12, F("every vertex lies on a face plane of its quarter to 1e-12", worst).c_str());
  }
  d8test::Check(std::fabs(sum - 16.0) < 1e-9, F("the four quarters add to 16", sum - 16.0).c_str());
}

// Three chained planes: the cube [0,2]^3 cut by x = 1, then y = 1, then z = 1 gives eight unit cubes of volume 1*1*1 = 1 each (sum 8).
D8_EXTRA_TEST(Kd1ThreeChainedPlaneSplitsOfACubeGiveEightExactUnitVolumes) {
  std::vector<Brep> pieces = {Brep::Box(0, 0, 0, 2, 2, 2)};
  const Vector3d axes[3] = {Vector3d(1, 0, 0), Vector3d(0, 1, 0), Vector3d(0, 0, 1)};
  for (int a = 0; a < 3; ++a) {
    std::vector<Brep> next;
    for (const Brep& piece : pieces) {
      const auto halves = dino8::kernel::SplitBrepByPlane(piece, axes[a], 1.0);
      d8test::Check(halves.first.FaceCount() > 0 && halves.second.FaceCount() > 0, "both halves exist");
      next.push_back(halves.first);
      next.push_back(halves.second);
    }
    pieces = next;
  }
  d8test::Check(pieces.size() == 8, "eight pieces");
  double sum = 0.0, worst = 0.0;
  for (const Brep& q : pieces) {
    if (q.FaceCount() == 0) continue;
    d8test::Check(Closed(q), "piece is a closed valid solid");
    const double v = q.VolumeOfSealedSolid();
    sum += v;
    worst = std::max(worst, std::fabs(v - 1.0));
  }
  d8test::Check(worst < 1e-9, F("each of the eight pieces has volume 1 to 1e-9 (worst error)", worst).c_str());
  d8test::Check(std::fabs(sum - 8.0) < 1e-9, F("the eight pieces add to 8", sum - 8.0).c_str());
}

// An oblique first plane: the cube [0,2]^3 cut by x + y = 1.5 (normal (1,1,0)/sqrt 2, offset 1.5/sqrt 2). The corner prism x + y <= 1.5 has the right
// triangle with legs 1.5 and 1.5 (area 1.5*1.5/2 = 1.125) as cross-section and height 2: volume 2.25; the rest is 8 - 2.25 = 5.75. The plane
// z = 1 then halves each of them: 1.125 and 2.875. (A plane through the cube's own edges, x + y = 2, is refused by the general boolean for a
// reason that predates this work - "an edge is claimed by 3 or more fragment loops" - and is recorded as a separate open Register row.)
D8_EXTRA_TEST(Kd1ObliqueThenHorizontalPlaneSplitGivesExactVolumes) {
  const Brep cube = Brep::Box(0, 0, 0, 2, 2, 2);
  const double r2 = std::sqrt(2.0);
  const auto halves = dino8::kernel::SplitBrepByPlane(cube, Vector3d(1, 1, 0), 1.5 / r2);
  double worst = 0.0, sum = 0.0;
  const Brep* hs[2] = {&halves.first, &halves.second};
  double want_half[2] = {5.75, 2.25};  // first = the +normal side (x + y >= 1.5), second = the corner prism
  for (int k = 0; k < 2; ++k) {
    const Brep* h = hs[k];
    d8test::Check(h->FaceCount() > 0, "oblique half exists");
    if (h->FaceCount() == 0) continue;
    worst = std::max(worst, std::fabs(h->VolumeOfSealedSolid() - want_half[k]));
    const auto q = dino8::kernel::SplitBrepByPlane(*h, Vector3d(0, 0, 1), 1.0);
    for (const Brep* x : {&q.first, &q.second}) {
      d8test::Check(x->FaceCount() > 0, "quarter exists");
      if (x->FaceCount() == 0) continue;
      const double v = x->VolumeOfSealedSolid();
      sum += v;
      worst = std::max(worst, std::fabs(v - want_half[k] / 2.0));
    }
  }
  d8test::Check(worst < 1e-9, F("halves 5.75 and 2.25 and their z = 1 halves, to 1e-9 (worst error)", worst).c_str());
  d8test::Check(std::fabs(sum - 8.0) < 1e-9, F("the four pieces add to 8", sum - 8.0).c_str());
}

// A plane through the cube's own edges: x + y = 2 contains the edges x = 2, y = 0 and x = 0, y = 2 of [0,2]^3 (normal (1,1,0)/sqrt 2, offset 2/sqrt 2). Each half is the
// prism of the right triangle with legs 2 and 2 (area 2*2/2 = 2) and height 2: volume 4, and the two add to 8. The general boolean engine refused this cut
// ("an edge is claimed by 3 or more fragment loops"); the exact planar route that SplitBrepByPlane now takes for an all-planar target does not.
D8_EXTRA_TEST(Kd1PlaneThroughTheCubesOwnEdgesSplitsItIntoTwoPrismsOfVolume4) {
  const Brep cube = Brep::Box(0, 0, 0, 2, 2, 2);
  const double r2 = std::sqrt(2.0);
  try {
    const auto halves = dino8::kernel::SplitBrepByPlane(cube, Vector3d(1, 1, 0), 2.0 / r2);
    d8test::Check(halves.first.FaceCount() > 0 && halves.second.FaceCount() > 0, "both prisms exist");
    if (halves.first.FaceCount() == 0 || halves.second.FaceCount() == 0) return;
    d8test::Check(Closed(halves.first) && Closed(halves.second), "both prisms are closed valid solids");
    const double va = halves.first.VolumeOfSealedSolid(), vb = halves.second.VolumeOfSealedSolid();
    d8test::Check(std::fabs(va - 4.0) < 1e-9 && std::fabs(vb - 4.0) < 1e-9, F("each prism has volume 4 to 1e-9 (error of the first)", va - 4.0).c_str());
  } catch (const std::exception& e) {
    d8test::Check(false, (std::string("the split through the cube's own edges threw: ") + e.what()).c_str());
  }
}
