// SQ22 r3 test repair for flow rows that sit on QC hold (see parity/qc/w22_r3_gate): extra assertions with independent oracles.
//
// D8-GH-SETS-0040 Concatenate: a closing brace that is followed by some other character is a stray brace (only "}}" is a literal brace). The earlier tests put the stray brace
//   at the very end of a format only, so reading the next character of the format as "a second brace" went unnoticed.
//   Worked by hand: "a}b" has a '}' at index 1 whose neighbour is 'b', not '}' -> flagged with the message about a '}' with no matching '{'; "}x{0}" likewise; "{0}}x" is the placeholder
//   {0} followed by a lone '}' and then 'x' -> flagged; whereas "}}x" is a literal '}' followed by 'x' -> "}x".
//
// D8-GH-SURFACE-0051 Box Rectangle: the prism goes along the right-hand normal of the corner order, wherever the loop sits in space.
//   Fixture: the square with corners p0 = (1,2,3), p1 = p0 + u, p2 = p1 + v, p3 = p0 + v, u = (2,2,1), v = (-2,1,2): u . v = -4 + 2 + 2 = 0, |u| = |v| = 3, so a square of side 3 (area 9) lying away from the origin
//   in a plane whose normal has all three components: u x v = (2*2 - 1*1, 1*(-2) - 2*2, 2*1 - 2*(-2)) = (3, -6, 6), length 9, unit normal n = (1/3, -2/3, 2/3).
//   Height 2: volume 9 * 2 = 18, area 2 * 9 + 12 * 2 = 42 (perimeter 12 times the height), the top face is the base moved by 2 n = (2/3, -4/3, 4/3), so the bounding box is
//   x [-1, 3 + 2/3], y [2 - 4/3, 5], z [3, 6 + 4/3] (base x in [-1,3], y in [2,5], z in [3,6]; top shifted by the offset; n has x > 0, y < 0, z > 0).
//   The same corners in the reverse order have the normal -n and the prism goes the other way: base box as above, top shifted by -2 n: x [-1 - 2/3, 3], y [2, 5 + 4/3], z [3 - 4/3, 6].
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;
using dino8::kernel::Point3d;
}  // namespace

D8_EXTRA_TEST(Sq22R3ConcatenateStrayClosingBraceBeforeAnotherCharacter) {
  auto run = [&](const std::string& fmt, std::string& error) {
    Rig r("Concatenate");
    r.Set(0, T(fmt));
    r.Set(1, N(7));
    r.Solve();
    error = r.node->error;
    const std::vector<std::string> t = r.Texts(0);
    return t.size() == 1 ? t[0] : std::string("<") + std::to_string(t.size()) + " items>";
  };
  const char* stray = "The format has a '}' with no matching '{'";
  for (const char* fmt : {"a}b", "}x{0}", "{0}}x", "ab}c"}) {
    std::string err;
    const std::string got = run(fmt, err);
    Chk(err == stray && got == "<0 items>", std::string("the format '") + fmt + "' has a lone closing brace: flagged with no output (got '" + got + "', error '" + err + "')");
  }
  std::string err;
  Chk(run("}}x", err) == "}x" && err.empty(), "'}}x' is a literal brace followed by x");
  Chk(run("{0}}}x", err) == "7}x" && err.empty(), "'{0}}}x' is the placeholder, a literal brace and x");
}

D8_EXTRA_TEST(Sq22R3BoxRectanglePrismFollowsTheNormalOfALoopAwayFromTheOrigin) {
  const double third = 1.0 / 3.0;
  const Point3d p0(1, 2, 3), p1(3, 4, 4), p2(1, 5, 6), p3(-1, 3, 5);
  auto box = [&](const std::vector<Point3d>& corners, double lo[3], double hi[3], const std::string& what) {
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve(corners, true))}));
    r.Set(1, N(2));
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> b = x.Items(0);
      Chk(b.size() == 1 && b[0].kind == Kind::Brep && b[0].brep, w + ": a Brep comes out");
      if (b.size() != 1 || !b[0].brep) return;
      Chk(b[0].brep->raw().IsSolid(), w + ": it is a closed solid");
      Chk(Near(std::fabs(b[0].brep->Volume()), 18.0, 1e-9), w + ": volume 9 * 2 = 18");
      Chk(Near(b[0].brep->Area(), 42.0, 1e-9), w + ": surface area 2 * 9 + 12 * 2 = 42");
      const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
      Chk(Near(bb.min.x, lo[0], 1e-9) && Near(bb.min.y, lo[1], 1e-9) && Near(bb.min.z, lo[2], 1e-9) && Near(bb.max.x, hi[0], 1e-9) && Near(bb.max.y, hi[1], 1e-9) && Near(bb.max.z, hi[2], 1e-9),
          w + ": bounding box as worked by hand");
    });
  };
  double lo1[3] = {-1.0, 2.0 - 4.0 * third, 3.0}, hi1[3] = {3.0 + 2.0 * third, 5.0, 6.0 + 4.0 * third};
  box({p0, p1, p2, p3}, lo1, hi1, "Box Rectangle tilted square away from the origin, corners in the order of u then v");
  double lo2[3] = {-1.0 - 2.0 * third, 2.0, 3.0 - 4.0 * third}, hi2[3] = {3.0, 5.0 + 4.0 * third, 6.0};
  box({p3, p2, p1, p0}, lo2, hi2, "Box Rectangle the same square with its corners reversed");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
