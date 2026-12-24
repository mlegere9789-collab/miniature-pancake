// SQ22 r4 repair test for the load manager of include/dino8/kernel/bim8_model.h (row D8-ARCHICAD-STRUCT-0015). The accepted words come from the row: group types
// permanent / variable / accidental (the action classes of EN 1990 for a group), relations standard / exclusive / together, case actions permanent / variable / accidental / seismic,
// load types selfweight / imposed / snow / wind / thermal / other, durations permanent / long / medium / short / instantaneous. The XML text is written out in full below.
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

LoadCase C(const char* n, const char* a = "permanent", const char* l = "selfweight", const char* d = "permanent") { return LoadCase{n, a, l, d}; }

}  // namespace

D8_EXTRA_TEST(Sq22R4BimLoadManagerWordsCombinationsAndMalformedXml) {
  LoadManager m;
  // Groups: a name, a type from the three group classes and a relation from the three relations; a duplicate name or an empty name is refused; "seismic" is a case action, not a group type.
  d8test::Check(!m.AddGroup("", "permanent", "standard") && !m.AddGroup("G", "seismic", "standard") && !m.AddGroup("G", "snow", "standard") && !m.AddGroup("G", "permanent", "alone") && m.Groups().empty(),
                "load groups: an empty name, a type outside the three classes and a relation outside the three are refused");
  d8test::Check(m.AddGroup("Dead", "permanent", "standard") && m.AddGroup("Live", "variable", "exclusive") && m.AddGroup("Acc", "accidental", "together") && !m.AddGroup("Dead", "variable", "standard") && m.Groups().size() == 3,
                "load groups: every type and relation word is accepted once");
  // Cases: names are unique over the whole project; every word list is fixed; a missing group refuses.
  d8test::Check(!m.AddCase("Nope", C("c0")) && !m.AddCase("Dead", C("")) && !m.AddCase("Dead", C("c1", "wind")) && !m.AddCase("Dead", C("c1", "permanent", "gravity")) && !m.AddCase("Dead", C("c1", "permanent", "selfweight", "forever")) &&
                    m.Groups()[0].cases.empty(),
                "load cases: a missing group, an empty name and a word outside each list are refused");
  d8test::Check(m.AddCase("Dead", C("Self")) && m.AddCase("Live", C("Imp", "variable", "imposed", "medium")) && m.AddCase("Live", C("Snow", "variable", "snow", "short")) && m.AddCase("Live", C("Wind", "variable", "wind", "instantaneous")) &&
                    m.AddCase("Live", C("Temp", "variable", "thermal", "long")) && m.AddCase("Acc", C("Quake", "seismic", "other", "instantaneous")) && m.AddCase("Acc", C("Blast", "accidental", "other", "short")) && !m.AddCase("Acc", C("Self")) &&
                    !m.AddCase("Live", C("Self")) && m.Groups()[0].cases.size() == 1 && m.Groups()[1].cases.size() == 4 && m.Groups()[2].cases.size() == 2,
                "load cases: every word of every list is accepted; a case name used in another group is refused");
  // Combinations: unique name, at least one factor, every case exists and appears once, factors finite.
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  d8test::Check(!m.AddCombination({"", {{"Self", 1.0}}}) && !m.AddCombination({"E1", {}}) && !m.AddCombination({"E2", {{"Ghost", 1.0}}}) && !m.AddCombination({"E3", {{"Self", 1.0}, {"Self", 1.5}}}) && !m.AddCombination({"E4", {{"Self", nan}}}) &&
                    !m.AddCombination({"E5", {{"Self", inf}}}) && !m.AddCombination({"E6", {{"Self", 1.0}, {"Ghost", 1.0}}}) && m.Combinations().empty(),
                "load combinations: an empty name, no factors, an unknown case, a repeated case and a non-finite factor are refused");
  d8test::Check(m.AddCombination({"ULS", {{"Self", 1.35}, {"Imp", 0.1 + 0.2}, {"Wind", -0.5}}}) && !m.AddCombination({"ULS", {{"Self", 1.0}}}) && m.AddCombination({"SLS", {{"Self", 1.0}, {"Snow", 0.0}}}) && m.Combinations().size() == 2,
                "load combinations: valid ones are added, a second one of the same name is refused, a zero or negative factor is fine");
  // XML in full (hand written from the stated format; 0.1 + 0.2 is 0.30000000000000004 and prints with all 17 digits, the others with the shortest exact text).
  const std::string xml =
      "<loads>\n"
      "  <group name=\"Dead\" type=\"permanent\" relation=\"standard\">\n"
      "    <case name=\"Self\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>\n"
      "  </group>\n"
      "  <group name=\"Live\" type=\"variable\" relation=\"exclusive\">\n"
      "    <case name=\"Imp\" action=\"variable\" load=\"imposed\" duration=\"medium\"/>\n"
      "    <case name=\"Snow\" action=\"variable\" load=\"snow\" duration=\"short\"/>\n"
      "    <case name=\"Wind\" action=\"variable\" load=\"wind\" duration=\"instantaneous\"/>\n"
      "    <case name=\"Temp\" action=\"variable\" load=\"thermal\" duration=\"long\"/>\n"
      "  </group>\n"
      "  <group name=\"Acc\" type=\"accidental\" relation=\"together\">\n"
      "    <case name=\"Quake\" action=\"seismic\" load=\"other\" duration=\"instantaneous\"/>\n"
      "    <case name=\"Blast\" action=\"accidental\" load=\"other\" duration=\"short\"/>\n"
      "  </group>\n"
      "  <combination name=\"ULS\">\n"
      "    <factor case=\"Self\" value=\"1.35\"/>\n"
      "    <factor case=\"Imp\" value=\"0.30000000000000004\"/>\n"
      "    <factor case=\"Wind\" value=\"-0.5\"/>\n"
      "  </combination>\n"
      "  <combination name=\"SLS\">\n"
      "    <factor case=\"Self\" value=\"1\"/>\n"
      "    <factor case=\"Snow\" value=\"0\"/>\n"
      "  </combination>\n"
      "</loads>\n";
  d8test::Check(m.ExportXml() == xml, "load XML: the export is the hand-written text");
  LoadManager r;
  d8test::Check(r.ImportXml(xml) && r.ExportXml() == xml && r.Combinations()[0].factors[1].factor == 0.1 + 0.2 && r.Groups()[2].cases[0].action == "seismic", "load XML: the text imports and exports unchanged, the factor reads back exactly");
  // Escapes: names holding & < > " are escaped on export and read back.
  LoadManager e;
  d8test::Check(e.AddGroup("A&B<\"C\">", "variable", "standard") && e.AddCase("A&B<\"C\">", C("x&y", "variable", "wind", "short")) && e.AddCombination({"c<1>", {{"x&y", 2.5}}}), "load XML: names with markup characters are accepted");
  const std::string ex = e.ExportXml();
  d8test::Check(ex.find("name=\"A&amp;B&lt;&quot;C&quot;&gt;\"") != std::string::npos && ex.find("name=\"x&amp;y\"") != std::string::npos && ex.find("name=\"c&lt;1&gt;\"") != std::string::npos, "load XML: & < > \" are written as entities");
  LoadManager back;
  d8test::Check(back.ImportXml(ex) && back.Groups()[0].name == "A&B<\"C\">" && back.Groups()[0].cases[0].name == "x&y" && back.Combinations()[0].name == "c<1>" && back.ExportXml() == ex, "load XML: the entities read back to the same names");
  // Malformed text is refused and the manager keeps its content.
  const std::string before = m.ExportXml();
  const char* bad[] = {
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n  </group>\n",                                                                       // no closing loads
      "<loads>\n</loads>\n<x/>\n",                                                                                                                                    // a tag after the end
      "<loads>\n</loads>junk",                                                                                                                                        // text after the end
      "<loads/>",                                                                                                                                                     // self-closed root
      "<group name=\"G\" type=\"permanent\" relation=\"standard\"/>",                                                                                                 // wrong root
      "<loads>\n  <group name=\"a&foo;b\" type=\"permanent\" relation=\"standard\"/>\n</loads>\n",                                                                    // unknown entity
      "<loads>\n  <group name=\"a&amp\" type=\"permanent\" relation=\"standard\"/>\n</loads>\n",                                                                      // entity without ;
      "<loads>\n  <group name=\"G\" name=\"H\" type=\"permanent\" relation=\"standard\"/>\n</loads>\n",                                                                // repeated attribute
      "<loads>\n  <group name=G type=\"permanent\" relation=\"standard\"/>\n</loads>\n",                                                                               // attribute without quotes
      "<loads>\n  <group name=\"G\" type=\"permanent\"/>\n</loads>\n",                                                                                                // missing relation
      "<loads>\n  <group name=\"G\" type=\"seismic\" relation=\"standard\"/>\n</loads>\n",                                                                             // bad group type
      "<loads>\n  <case name=\"c\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>\n</loads>\n",                                                      // case outside a group
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n    <case name=\"c\" action=\"wind\" load=\"selfweight\" duration=\"permanent\"/>\n  </group>\n</loads>\n",  // bad action
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n    <group name=\"H\" type=\"permanent\" relation=\"standard\"/>\n  </group>\n</loads>\n",             // nested group
      "<loads>\n  <factor case=\"c\" value=\"1\"/>\n</loads>\n",                                                                                                       // factor outside a combination
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n    <case name=\"c\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>\n  </group>\n  <combination name=\"K\">\n    <factor case=\"c\" value=\"abc\"/>\n  </combination>\n</loads>\n",  // bad number
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n    <case name=\"c\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>\n  </group>\n  <combination name=\"K\">\n    <factor case=\"zz\" value=\"1\"/>\n  </combination>\n</loads>\n",   // unknown case
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n    <case name=\"c\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>\n  </group>\n  <combination name=\"K\"/>\n</loads>\n",                                         // self-closed combination
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n</loads>\n",                                                                                // unclosed group
      "<loads>\n  </group>\n</loads>\n",                                                                                                                              // close without open
  };
  bool all_refused = true, unchanged = true;
  for (const char* s : bad) {
    LoadManager copy = m;
    all_refused = all_refused && !copy.ImportXml(s);
    unchanged = unchanged && copy.ExportXml() == before;
  }
  d8test::Check(all_refused && unchanged, "load XML: every malformed text is refused and leaves the manager as it was");
  LoadManager ok_empty;
  d8test::Check(ok_empty.ImportXml("<loads>\n</loads>\n") && ok_empty.Groups().empty() && ok_empty.ExportXml() == "<loads>\n</loads>\n" && ok_empty.ImportXml("  <loads> </loads>  ") && ok_empty.ExportXml() == "<loads>\n</loads>\n",
                "load XML: an empty list imports, blanks between tags are ignored");
}
