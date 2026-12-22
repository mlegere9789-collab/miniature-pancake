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

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
