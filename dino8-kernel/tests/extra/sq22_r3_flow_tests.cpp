// SQ22 r3 test repair for flow rows that sit on QC hold (see parity/qc/w22_r3_gate): extra assertions with independent oracles.
//
// D8-GH-SETS-0040 Concatenate: a closing brace that is followed by some other character is a stray brace (only "}}" is a literal brace). The earlier tests put the stray brace
//   at the very end of a format only, so reading the next character of the format as "a second brace" went unnoticed.
//   Worked by hand: "a}b" has a '}' at index 1 whose neighbour is 'b', not '}' -> flagged with the message about a '}' with no matching '{'; "}x{0}" likewise; "{0}}x" is the placeholder
//   {0} followed by a lone '}' and then 'x' -> flagged; whereas "}}x" is a literal '}' followed by 'x' -> "}x".
//
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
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


// D8-GH-XSECT-0008 Brep x Curve: a line that only grazes the cap of a sphere still meets it twice. Sphere of radius 5 about the origin and the line y = 4.99, z = 0 along x: the line meets the sphere where
// x^2 + 4.99^2 = 25, that is x = +-sqrt(25 - 24.9001) = +-sqrt(0.0999) = +-0.3160696...; the cap above the chord is only 0.01 high, far below any coarse tessellation of a sphere of radius 5, so the points
// must be found with the exact surface and not from a coarse facet mesh. The line (-10, 4.99, 0) -> (10, 4.99, 0) is parametrised by length, so the hits lie at the fractions (10 -+ x) / 20 of its domain.
// A line at y = 5.01 (just outside the sphere) meets nothing.
D8_EXTRA_TEST(Sq22R3BrepXCurveFindsTheTwoPointsOfAGrazingLineAndNoneBeyondTheCap) {
  auto line = [](Point3d a, Point3d b) {
    dino8::kernel::NurbsCurve c;
    ON_NurbsCurve nc;
    ON_LineCurve(ON_3dPoint(a), ON_3dPoint(b)).GetNurbForm(nc);
    c.raw() = nc;
    return Value::Curve(c);
  };
  const double gx = std::sqrt(25.0 - 4.99 * 4.99);
  {
    Rig r("Brep x Curve");
    r.Feed(0, L({Value::BrepV(dino8::kernel::Brep::Sphere(Point3d(0, 0, 0), 5.0))}));
    const Value through = line(Point3d(-10, 4.99, 0), Point3d(10, 4.99, 0));
    const ON_Interval dm = through.curve->raw().Domain();
    r.Feed(1, L({through}));
    BothWays(r, "grazing line", [&](Rig& x, const std::string& w) {
      const std::vector<Value> p = x.Items(0);
      Point3d a, b;
      const bool two = p.size() == 2 && p[0].AsPoint(a) && p[1].AsPoint(b);
      Chk(two, w + ": two points");
      if (!two) return;
      Chk(Near(a.x, -gx, 1e-8) && Near(a.y, 4.99, 1e-8) && Near(a.z, 0, 1e-8) && Near(b.x, gx, 1e-8) && Near(b.y, 4.99, 1e-8) && Near(b.z, 0, 1e-8), w + ": (-+sqrt(0.0999), 4.99, 0)");
      const std::vector<double> t = x.Numbers(1);
      Chk(t.size() == 2 && Near((t[0] - dm.Min()) / dm.Length(), (10 - gx) / 20, 1e-8) && Near((t[1] - dm.Min()) / dm.Length(), (10 + gx) / 20, 1e-8), w + ": at the fractions (10 -+ 0.3160696) / 20 of the line");
    });
  }
  {
    Rig r("Brep x Curve");
    r.Feed(0, L({Value::BrepV(dino8::kernel::Brep::Sphere(Point3d(0, 0, 0), 5.0))}));
    r.Feed(1, L({line(Point3d(-10, 5.01, 0), Point3d(10, 5.01, 0))}));
    r.Solve();
    Chk(r.Out(0).ItemCount() == 0 && r.node->error.empty(), "a line just beyond the sphere meets nothing and raises no error");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
