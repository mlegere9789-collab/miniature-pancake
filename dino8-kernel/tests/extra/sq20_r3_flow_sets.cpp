// SQ20 r3 test repair (row D8-GH-SETS-0012, Weave): a pattern entry far outside 0..2 is flagged and the message names it clamped to plus or minus one million (the
// component clamps before rounding so that an absurd number cannot overflow the integer; any value from 1e6 upward reads "1000000", from -1e6 downward "-1000000").
// Oracle: the entries 5e6, -5e6 and 1e300 are all outside the three streams, so each flags with no output, and the stream number in the message is the clamped value
// 1000000, -1000000 and 1000000; an entry of 1.4 rounds to stream 1 (it is a valid entry), and 2.6 rounds to 3 and is flagged naming "3".
// Weaving goes on while any named stream still has items: pattern [0,1] with S0 = [1] and S1 = [10,20,30] takes 1 10 | (S0 empty) 20 | (S0 empty) 30 and stops after a whole turn
// that took nothing, so the output is [1,10,20,30]; a counter of empty entries that were never cleared by a taken item would stop it at [1,10,20] (two empty S0 entries).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cstdio>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

D8_EXTRA_TEST(Sq20R3WeaveFlagsHugePatternEntriesAndNamesTheClampedStream) {
  using namespace sq6n;
  struct Case {
    double entry;
    const char* named;
  };
  const Case cases[] = {{5e6, "stream 1000000;"}, {-5e6, "stream -1000000;"}, {1e300, "stream 1000000;"}, {-1e300, "stream -1000000;"}, {2.6, "stream 3;"}};
  for (const Case& cs : cases) {
    char label[32];
    std::snprintf(label, sizeof label, "%g", cs.entry);
    Rig r("Weave");
    r.FeedNums(0, {0, cs.entry});
    r.FeedNums(1, {1, 2});
    r.FeedNums(2, {10});
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.node->error.find(cs.named) != std::string::npos,
        "a pattern entry of " + std::string(label) + " is flagged with no output and the message names '" + cs.named + "' (got '" + r.node->error + "')");
  }
  // The ports: the pattern and the first two streams are required lists, the third stream is optional ("up to three streams").
  const NodeDef* def = Palette("Weave");
  Chk(def && def->inputs.size() == 4 && PortSignature(def->inputs) == "Pattern:Integer:list, Stream 0:Any:list, Stream 1:Any:list, Stream 2:Any:list" && !def->inputs[0].optional && !def->inputs[1].optional && !def->inputs[2].optional && def->inputs[3].optional,
      "Weave: Pattern, Stream 0 and Stream 1 are required, Stream 2 is optional");
  Rig ok("Weave");
  ok.FeedNums(0, {1.4, 0});
  ok.FeedNums(1, {1, 2});
  ok.FeedNums(2, {10});
  ok.Solve();
  Chk(ok.node->error.empty() && SameNums(ok.Numbers(0), {10, 1, 2}, 0.0), "an entry of 1.4 rounds to stream 1: [10, 1, 2] (got " + Join(ok.Numbers(0)) + ")");
  Rig lop("Weave");
  lop.FeedNums(0, {0, 1});
  lop.FeedNums(1, {1});
  lop.FeedNums(2, {10, 20, 30});
  lop.Solve();
  Chk(lop.node->error.empty() && SameNums(lop.Numbers(0), {1, 10, 20, 30}, 0.0), "pattern [0,1] with S0 = [1] and S1 = [10,20,30] keeps taking from S1: [1, 10, 20, 30] (got " + Join(lop.Numbers(0)) + ")");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
