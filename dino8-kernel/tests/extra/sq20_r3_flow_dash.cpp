// SQ20 r3 test repair for row D8-GH-CURVE-0037 (Dash Pattern: a dash pattern applied along a curve).
//
// Gaps the mutation gate found: every earlier case used a curve 10 long and patterns whose dashes sum to more than 1, so the refusals "every dash has length 0" and "the curve
// has no length" were only told from "more than 1", and the limit of 20000 dashes was never reached. Oracles (all lengths are binary fractions, so the arithmetic is exact):
//  * Line from (0,0,0) to (0.75,0,0), pattern [0.125, 0.25]: dash [0, 0.125], gap to 0.375, dash [0.375, 0.5], gap to 0.75: two dashes, each 0.125 long; the pattern sums to
//    0.125 (below 1) and the curve is 0.75 long (below 1), neither is "no length".
//  * Pattern [0.25] on the same line (odd: dash 0.25, gap 0.25): dashes [0, 0.25], [0.5, 0.75]. A pattern [0, 0.5] has only zero dashes: flagged. A curve of length 0 (both
//    ends equal) is flagged as having no length.
//  * 20000 dashes are allowed, 20001 are not: line (0,0,0) to (9999.9,0,0) with [0.25, 0.25] has dashes starting at 0.5 k for k = 0..19999 (the last runs from 9999.5 to 9999.75)
//    and the next would start at 10000.0, beyond the end: exactly 20000 dashes; the line (10000.1,0,0) has one more start (10000.0) and is refused.
//  * A negative length in the pattern is flagged; so is a pattern of text only (no lengths).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

D8_EXTRA_TEST(Sq20R3DashPatternOnShortCurvesAndAtTheDashLimit) {
  using namespace sq6n;
  namespace bl = dino8::flow::bl;
  using dino8::kernel::Point3d;
  auto line = [&](double len) { return Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(len, 0, 0)}, false)); };
  struct Seg {
    double a, b;
  };
  auto run = [&](double len, const std::vector<double>& pattern, const std::vector<Seg>& want, const std::string& what) {
    Rig r("Dash Pattern");
    r.Feed(0, L({line(len)}));
    r.FeedNums(1, pattern);
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> d = x.Items(0);
      bool ok = x.node->error.empty() && d.size() == want.size();
      for (size_t i = 0; ok && i < d.size(); ++i) {
        if (d[i].kind != Kind::Curve || !d[i].curve) { ok = false; break; }
        const Point3d a = d[i].curve->PointAt(d[i].curve->Domain().min), b = d[i].curve->PointAt(d[i].curve->Domain().max);
        ok = Near(a.x, want[i].a, 1e-12) && Near(b.x, want[i].b, 1e-12) && Near(a.y, 0, 1e-12) && Near(b.y, 0, 1e-12);
      }
      Chk(ok, w + ": " + std::to_string(want.size()) + " dashes with the expected end points (got " + std::to_string(d.size()) + ", error '" + x.node->error + "')");
    });
  };
  run(0.75, {0.125, 0.25}, {{0, 0.125}, {0.375, 0.5}}, "Dash Pattern [0.125, 0.25] on a line 0.75 long");
  run(0.75, {0.25}, {{0, 0.25}, {0.5, 0.75}}, "Dash Pattern [0.25] on a line 0.75 long");
  {
    Rig r("Dash Pattern");
    r.Feed(0, L({line(0.75)}));
    r.FeedNums(1, {0, 0.5});
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.node->error.find("every dash") != std::string::npos, "a pattern whose dashes are all 0 long is flagged: " + r.node->error);
    Rig z("Dash Pattern");
    z.Feed(0, L({Value::Curve(bl::PolyCurve({Point3d(1, 1, 1), Point3d(1, 1, 1)}, false))}));
    z.FeedNums(1, {0.25});
    z.Solve();
    Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "a curve of length 0 is flagged");
    Rig n("Dash Pattern");
    n.Feed(0, L({line(0.75)}));
    n.FeedNums(1, {0.25, -0.25});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0 && n.node->error.find("0 or more") != std::string::npos, "a negative length in the pattern is flagged: " + n.node->error);
    Rig t("Dash Pattern");
    t.Feed(0, L({line(0.75)}));
    t.Feed(1, L({T("a"), T("b")}));
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "a pattern of text only has no lengths: flagged");
  }
  {
    Rig r("Dash Pattern");
    r.Feed(0, L({line(9999.9)}));
    r.FeedNums(1, {0.25, 0.25});
    r.Solve();
    const std::vector<Value> d = r.Items(0);
    Chk(r.node->error.empty() && d.size() == 20000, "20000 dashes are allowed (got " + std::to_string(d.size()) + ", error '" + r.node->error + "')");
    if (d.size() == 20000 && d[19999].curve) {
      const Point3d a = d[19999].curve->PointAt(d[19999].curve->Domain().min), b = d[19999].curve->PointAt(d[19999].curve->Domain().max);
      Chk(Near(a.x, 9999.5, 1e-9) && Near(b.x, 9999.75, 1e-9), "the last of the 20000 dashes runs from 9999.5 to 9999.75 (got " + std::to_string(a.x) + " to " + std::to_string(b.x) + ")");
    }
    Rig m("Dash Pattern");
    m.Feed(0, L({line(10000.1)}));
    m.FeedNums(1, {0.25, 0.25});
    m.Solve();
    Chk(!m.node->error.empty() && m.Out(0).ItemCount() == 0 && m.node->error.find("20000") != std::string::npos, "20001 dashes are refused with the limit named: " + m.node->error);
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
