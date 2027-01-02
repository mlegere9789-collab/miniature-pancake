// SQ20 repair squad r2: extra assertions for D8-BLENDER-CENSUS-0435 (the Format String node). The row says that a field without a value, an empty, non-numeric, negative,
// spaced or over-long field and an unmatched brace are FLAGGED; a flag is only useful when it says which defect it is. Oracle (from the row statement, one clause per
// template): an empty field "{}" is flagged as a field that is not a value number, whatever follows it; a field naming a missing value is flagged as having no value;
// an unclosed "{0" is flagged as having no closing brace; a single "}" is flagged as a single closing brace. Each template gives no output.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

// the error text of the node after solving the template with the given values ("" when it was not flagged)
std::string FlagOf(const std::string& fmt, const std::vector<Value>& vals, size_t* outputs) {
  Rig q("Format String");
  if (!q.node) return "<no node>";
  q.Set(0, T(fmt));
  if (!vals.empty()) q.FeedList(1, vals);
  q.Solve();
  *outputs = static_cast<size_t>(q.Out(0).ItemCount());
  return q.node->error;
}

bool FlaggedAs(const std::string& fmt, const std::vector<Value>& vals, const std::string& what) {
  size_t outputs = 99;
  const std::string e = FlagOf(fmt, vals, &outputs);
  return outputs == 0 && e.find(what) != std::string::npos;
}
}  // namespace

D8_EXTRA_TEST(Sq20R2FormatStringFlagsEachDefectWithItsOwnReason) {
  const std::vector<Value> one = {I(1)};
  Chk(FlaggedAs("{}", one, "not a value number"), "Format String: the empty field {} is flagged as not a value number");
  Chk(FlaggedAs("a {} b", one, "not a value number"), "Format String: an empty field in the middle of a text is flagged as not a value number");
  Chk(FlaggedAs("{} {0}", one, "not a value number"), "Format String: an empty field before a good one is flagged as not a value number");
  Chk(FlaggedAs("{a}", one, "not a value number") && FlaggedAs("{-1}", one, "not a value number") && FlaggedAs("{ 0}", one, "not a value number"), "Format String: a word, a negative number and a spaced number are flagged as not a value number");
  Chk(FlaggedAs("{0000001}", {I(1), I(2)}, "not a value number"), "Format String: a field of seven digits is flagged as not a value number");
  Chk(FlaggedAs("{2}", {I(1), I(2)}, "has no value") && FlaggedAs("{0}", {}, "has no value"), "Format String: a field naming a value that is not there is flagged as having no value");
  Chk(FlaggedAs("{0", one, "no closing") && FlaggedAs("{", one, "no closing"), "Format String: an unclosed { is flagged as having no closing }");
  Chk(FlaggedAs("}", one, "single }") && FlaggedAs("a}b", one, "single }"), "Format String: a single } is flagged as a single closing brace");
  size_t outputs = 99;
  Chk(FlagOf("{0}{{}}", one, &outputs).empty() && outputs == 1, "Format String: {0}{{}} (a field, then literal braces) is not flagged and gives one output");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
