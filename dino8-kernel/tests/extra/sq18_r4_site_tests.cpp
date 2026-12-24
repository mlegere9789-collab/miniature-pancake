// SQ18 r4 test repair: site envelope (D8-FORMA-REQ-0009) on parcels that do not touch the origin. Expected values are closed forms derived in the comments.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq13bim;
}  // namespace

// D8-FORMA-REQ-0009: the buildable envelope of a parcel does not depend on where the parcel lies or which corner is listed first. The parcel is the right triangle with legs 1 and 1 (area
// 1/2, hypotenuse sqrt 2, inradius r = (1 + 1 - sqrt2) / 2), moved by (10, 10) and by (100, 100) and listed counter-clockwise starting at the corner whose cross product with the next
// corner is the largest term of the signed area sum (so a polygon whose orientation is read from the corners must read it from all of them). Moving every edge inward by d shrinks a
// triangle to the similar triangle with inradius r - d: area (1/2) ((r - d) / r)^2. With d = 0.1 that is the footprint, and the volume is the footprint times the allowed height
// (limit 53 over ground 35 = 18). The same parcel listed clockwise gives the same envelope.
D8_EXTRA_TEST(Sq18R4EnvelopeOfAParcelAwayFromTheOriginDoesNotDependOnTheFirstCorner) {
  const double r = (2.0 - std::sqrt(2.0)) / 2.0, d = 0.1;
  const double k = (r - d) / r;
  const double want_area = 0.5 * k * k;
  SiteRules rules;
  rules.groundElevation = 35.0;
  rules.maxTopElevation = 53.0;
  rules.setback = d;
  for (double off : {10.0, 100.0}) {
    const std::vector<Pt> a = {{off + 0, off + 1}, {off + 0, off + 0}, {off + 1, off + 0}};  // counter-clockwise, large last term
    const std::vector<Pt> b = {{off + 1, off + 0}, {off + 0, off + 1}, {off + 0, off + 0}};  // the same corners, another start
    const std::vector<Pt> c = {{off + 1, off + 0}, {off + 0, off + 0}, {off + 0, off + 1}};  // clockwise
    for (const auto* parcel : {&a, &b, &c}) {
      const Envelope e = BuildingEnvelope(*parcel, rules);
      d8test::Check(std::fabs(e.footprintArea - want_area) < 1e-9 && std::fabs(e.allowedHeight - 18.0) < 1e-12 && std::fabs(e.volume - want_area * 18.0) < 1e-8, "envelope: a unit right triangle away from the origin gives footprint (1/2)((r-d)/r)^2 and volume 18 times that");
    }
  }
}
