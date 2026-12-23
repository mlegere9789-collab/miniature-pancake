// SQ28 splitcad: the linetype scale factor (row D8-AUTOCAD-SPLIT-0023, narrowed). Kernel code under test: cad2d_sq12_lin.h (LayoutLinetype, LinetypeAlongPolyline).
// Oracle: data/sq28_splitcad_data.h from tools/xo/family_harness/gen_splitcad.py, which lays the pattern out in exact rational arithmetic from the stated rule: every length of the pattern is multiplied by the
// factor, whole repeats are laid while a repeat and a closing dash still fit, and the closing dash ends flush with the line.
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "data/sq28_splitcad_data.h"
#include "dino8/kernel/cad2d_sq12_lin.h"
#include "sq28_splitcad_support.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using c2::P2;
}  // namespace

D8_EXTRA_TEST(Sq28SplitcadLinetypeFactorMultipliesEveryPatternLength) {
  // clause: D8-AUTOCAD-SPLIT-0023 1
  // The factor multiplies every dash, space and dot spacing of the pattern: a repeat is the factor times the sum of the absolute lengths, whole repeats are laid while a repeat plus the closing dash fit,
  // the closing dash ends flush with the line, a leftover widens the last space, touching dashes join, dots stay single points; a line too short for a repeat and the closing dash is one dash. So a smaller
  // factor gives more repeats per unit length and a larger one fewer.
  for (const sq28data::LtCase& c : sq28data::kLt) {
    const c2::sq12::LtLayout lay = c2::sq12::LayoutLinetype(c.pattern, c.length, c.scale);
    std::vector<double> got;
    for (const c2::sq12::LtPiece& p : lay.pieces) { got.push_back(p.from); got.push_back(p.to); got.push_back(p.dot ? 1 : 0); }
    std::string why;
    bool same = lay.ok == c.ok && sq28::NearVec(got, c.pieces, 1e-12, &why);
    if (!c.ok) same = same && !lay.error.empty();
    sq28::Report("linetype layout", c.label, same, why.empty() ? "wrong acceptance or message" : why);
  }
  // A factor, a length or a pattern value that is not a finite number is refused with a message and nothing is laid.
  const double inf = std::numeric_limits<double>::infinity(), nan = std::numeric_limits<double>::quiet_NaN();
  const std::vector<c2::sq12::LtLayout> bad = {c2::sq12::LayoutLinetype({4, -2}, 20, inf), c2::sq12::LayoutLinetype({4, -2}, 20, nan), c2::sq12::LayoutLinetype({4, -2}, inf, 1),
                                               c2::sq12::LayoutLinetype({4, -2}, nan, 1), c2::sq12::LayoutLinetype({4, nan, -2}, 20, 1), c2::sq12::LayoutLinetype({4, -inf}, 20, 1)};
  bool all_refused = true;
  for (const c2::sq12::LtLayout& l : bad) all_refused = all_refused && !l.ok && l.pieces.empty() && !l.error.empty();
  sq28::Report("linetype layout", "an infinite or NaN factor, length or pattern value is refused", all_refused, "accepted or no message");
  // By hand, dash 4 space 2 on a line of 20: factor 1 has dashes [0,4], [6,10] and the closing [16,20]; factor 0.5 (dash 2 space 1): six repeats [0,2] ... [15,17] and the closing [18,20]: 7 dashes;
  // factor 0.25 (dash 1, period 1.5): floor(19 / 1.5) = 12 repeats and the closing dash: 13 dashes. So 3, 7 and 13 dashes for the factors 1, 0.5 and 0.25.
  auto dashes = [&](double f) { return c2::sq12::LayoutLinetype({4, -2}, 20, f).pieces.size(); };
  sq28::Report("linetype factor", "dash counts 3, 7 and 13 for the factors 1, 0.5 and 0.25", dashes(1) == 3 && dashes(0.5) == 7 && dashes(0.25) == 13, "wrong counts");
  const c2::sq12::LtLayout dflt = c2::sq12::LayoutLinetype({4, -2}, 20);
  sq28::Report("linetype factor", "the default factor is 1", dflt.ok && dflt.pieces.size() == 3 && dflt.pieces[1].from == 6 && dflt.pieces[1].to == 10, "wrong default");
  // (not claimed by the row, kept as a regression check)
  // Along a polyline the pattern runs on over the corners measured along the polyline: each dash lists its two ends and every corner strictly between them, a dot is one point; a polyline of one point, of no
  // length or with a refused factor draws nothing and reports not ok.
  for (const sq28data::LtpCase& c : sq28data::kLtp) {
    std::vector<P2> poly;
    for (std::size_t i = 0; i + 1 < c.poly.size(); i += 2) poly.push_back({c.poly[i], c.poly[i + 1]});
    bool ok = true;
    const std::vector<c2::sq12::DrawnPiece> out = c2::sq12::LinetypeAlongPolyline(c.pattern, poly, c.scale, &ok);
    bool same = ok == c.ok && out.size() == c.dots.size();
    std::string why = "wrong acceptance or piece count";
    for (std::size_t i = 0; same && i < out.size(); ++i) {
      std::vector<double> got;
      for (const P2& p : out[i].pts) { got.push_back(p.x); got.push_back(p.y); }
      same = (out[i].dot ? 1 : 0) == c.dots[i] && sq28::NearVec(got, c.pieces[i], 1e-12, &why);
    }
    sq28::Report("linetype along a polyline", c.label, same, why);
  }
}
