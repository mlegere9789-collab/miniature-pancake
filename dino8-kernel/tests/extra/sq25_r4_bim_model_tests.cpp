// SQ25 r4 test-repair squad: structural load cases and combinations with XML exchange (include/dino8/kernel/bim8_model.h), Register row D8-ARCHICAD-STRUCT-0015. The earlier test checks the
// exchange of one worked example; these add the text of numbers (the shortest form that reads back to the same double), the character references, every refusal of a malformed import
// (which must leave the manager as it was) and the forms of well-formed XML that are accepted. The shortest numbers were taken from an independent implementation (Python's repr, the
// same shortest round-trip rule); the rest is worked out from XML 1.0 (the five predefined entities, quoted attributes) in the comments.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

LoadManager Base25() {
  LoadManager m;
  m.AddGroup("G", "permanent", "standard");
  m.AddCase("G", {"c1", "permanent", "selfweight", "permanent"});
  m.AddCase("G", {"c2", "variable", "wind", "short"});
  m.AddCombination({"K", {{"c1", 1.35}, {"c2", 1.5}}});
  return m;
}
const char* kCase25 = "<case name=\"c\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>";
std::string Wrap25(const std::string& inner) { return "<loads>" + inner + "</loads>"; }
std::string Group25(const std::string& name, const std::string& body, bool closed = true) {
  return "<group name=\"" + name + "\" type=\"permanent\" relation=\"standard\">" + body + (closed ? "</group>" : "");
}
}  // namespace

// Numbers. Oracle: the shortest decimal text that reads back to exactly the same double (Python repr gives the same digits): 1/3 is 0.3333333333333333, 0.1 is 0.1, 2 is 2 (no point),
// 0.1 + 0.2 is 0.30000000000000004 (17 digits), 1e-300 is 1e-300, 1.5e22 is 1.5e+22, 1e21 is 1e+21, 123456.789, -0.25, the smallest denormal 5e-324 and the largest double 1.7976931348623157e+308,
// 1.2345678901234567e+19. Every value comes back from the import exactly (bit for bit) and the second export is the same text.
D8_EXTRA_TEST(Sq25R4LoadFactorsAreWrittenInTheShortestExactForm) {
  struct N { double v; const char* text; };
  const N nums[] = {{1.0 / 3.0, "0.3333333333333333"}, {0.1, "0.1"}, {2.0, "2"}, {0.1 + 0.2, "0.30000000000000004"}, {1e-300, "1e-300"}, {1.5e22, "1.5e+22"}, {1e21, "1e+21"}, {123456.789, "123456.789"}, {-0.25, "-0.25"},
                    {5e-324, "5e-324"}, {1.7976931348623157e308, "1.7976931348623157e+308"}, {12345678901234567890.0, "1.2345678901234567e+19"}, {0.0, "0"}, {1e16, "1e+16"}};
  for (const N& n : nums) {
    LoadManager m;
    m.AddGroup("G", "permanent", "standard");
    m.AddCase("G", {"c", "permanent", "selfweight", "permanent"});
    d8test::Check(m.AddCombination({"K", {{"c", n.v}}}), "load numbers: the combination is accepted");
    const std::string x = m.ExportXml();
    d8test::Check(x.find(std::string("value=\"") + n.text + "\"") != std::string::npos, (std::string("load numbers: the factor is written as ") + n.text).c_str());
    LoadManager back;
    d8test::Check(back.ImportXml(x) && back.Combinations().size() == 1 && back.Combinations()[0].factors[0].factor == n.v && back.ExportXml() == x, (std::string("load numbers: ") + n.text + " reads back exactly").c_str());
  }
  LoadManager inf;
  inf.AddGroup("G", "permanent", "standard");
  inf.AddCase("G", {"c", "permanent", "selfweight", "permanent"});
  d8test::Check(!inf.AddCombination({"K", {{"c", HUGE_VAL}}}) && !inf.AddCombination({"K", {{"c", std::nan("")}}}) && !inf.AddCombination({"K", {{"c", -HUGE_VAL}}}) && inf.Combinations().empty(), "load numbers: a factor that is not finite is refused");
}

// Character references. Oracle: XML 1.0: & < > and the double quote are the predefined entities &amp; &lt; &gt; &quot;; in a name they are written so on export (a plain apostrophe and other text are
// copied) and read back by the import. The name a&lt;b&gt;c&amp;d&quot;e reads as a<b>c&d"e; a reference that is not one of the four (&bogus;, &#65;, &apos;), a reference with no semicolon, and a lone &
// make the file wrong. Names of groups, cases, combinations and the case named by a factor are all escaped alike.
D8_EXTRA_TEST(Sq25R4LoadXmlWritesAndReadsTheCharacterReferences) {
  LoadManager m;
  m.AddGroup("g<1>&\"2\"", "variable", "standard");
  m.AddCase("g<1>&\"2\"", {"c>&<\"'", "variable", "wind", "short"});
  m.AddCombination({"k&\"<>", {{"c>&<\"'", 2.0}}});
  const std::string x = m.ExportXml();
  d8test::Check(x.find("name=\"g&lt;1&gt;&amp;&quot;2&quot;\"") != std::string::npos && x.find("name=\"c&gt;&amp;&lt;&quot;'\"") != std::string::npos && x.find("name=\"k&amp;&quot;&lt;&gt;\"") != std::string::npos && x.find("case=\"c&gt;&amp;&lt;&quot;'\"") != std::string::npos, "references: group, case, combination and factor names are escaped");
  LoadManager back;
  d8test::Check(back.ImportXml(x) && back.Groups()[0].name == "g<1>&\"2\"" && back.Groups()[0].cases[0].name == "c>&<\"'" && back.Combinations()[0].name == "k&\"<>" && back.Combinations()[0].factors[0].case_name == "c>&<\"'" && back.ExportXml() == x, "references: they read back as the original names");
  LoadManager one;
  d8test::Check(one.ImportXml(Wrap25("<group name=\"a&lt;b&gt;c&amp;d&quot;e\" type=\"permanent\" relation=\"standard\"/>")) && one.Groups().size() == 1 && one.Groups()[0].name == "a<b>c&d\"e", "references: all four entities are read");
  const LoadManager keep = Base25();
  for (const char* bad : {"a&bogus;b", "a&#65;b", "a&apos;b", "a&amp", "a&", "&;", "a&AMP;b", "a&lt b;"}) {
    LoadManager m2 = Base25();
    d8test::Check(!m2.ImportXml(Wrap25(std::string("<group name=\"") + bad + "\" type=\"permanent\" relation=\"standard\"/>")) && m2.ExportXml() == keep.ExportXml(), (std::string("references: ") + bad + " is refused and nothing changes").c_str());
  }
}

// Malformed and unusual files. Oracle: the grammar the file format states (root loads, group with case elements, combination with factor elements, quoted attributes, one value for each
// attribute) and XML 1.0 for the blanks: blanks, tabs and line breaks may stand between tags, any number of spaces between attributes. Accepted: an empty root (open and close), blanks around, a group
// written with a separate closing tag, a group with no cases. Refused (the manager keeps its content): a root that is closed on itself or not closed, text before or after the root, a second
// root, a group without name, type or relation or with an empty name or a type or relation outside the lists, a second group of the same name, a case outside a group, a case that is not closed
// on itself, a case with an unknown action, load or duration, a case name used twice, a group inside a group, a factor outside a combination, a combination without name, closed on itself, with no
// factor, with an unknown case or the same case twice, a factor without case or value or with a value that is not a number, an unknown element, a closing tag that nothing opened, an unclosed group
// or combination, an attribute without quotes, with a missing closing quote or given twice, an empty tag, a tag with a blank after the opening bracket.
D8_EXTRA_TEST(Sq25R4LoadXmlAcceptsWellFormedFilesAndRefusesTheOthersWithoutChange) {
  LoadManager ok1;
  d8test::Check(ok1.ImportXml("<loads></loads>") && ok1.Groups().empty() && ok1.Combinations().empty(), "xml: an empty root");
  LoadManager ok2;
  d8test::Check(ok2.ImportXml("\n\t <loads>\r\n  <group  name=\"A\"   type=\"variable\" relation=\"exclusive\"  />\n\t</loads>  \n\n") && ok2.Groups().size() == 1 && ok2.Groups()[0].type == "variable", "xml: blanks, tabs and line breaks around the tags, several spaces between attributes");
  LoadManager ok3;
  d8test::Check(ok3.ImportXml("\n <loads>\r\n  <group name=\"A\"   type=\"variable\" relation=\"exclusive\" >\n </group>\n</loads>  \n\n") && ok3.Groups().size() == 1 && ok3.Groups()[0].relation == "exclusive" && ok3.Groups()[0].cases.empty(), "xml: blanks between tags and attributes, a group with a separate closing tag");
  LoadManager ok4;
  d8test::Check(ok4.ImportXml(Wrap25(Group25("A", std::string(kCase25), true))) && ok4.Groups()[0].cases.size() == 1 && ok4.Groups()[0].cases[0].name == "c", "xml: a group with a case");
  LoadManager ok5;
  d8test::Check(ok5.ImportXml(Wrap25(Group25("A", std::string(kCase25), true) + "<combination name=\"X\"><factor case=\"c\" value=\"-1.5e0\"/></combination>")) && ok5.Combinations()[0].factors[0].factor == -1.5, "xml: a combination, a factor in exponent form");
  const std::string keep = Base25().ExportXml();
  const std::string G = Group25("A", "");
  const std::vector<std::string> bad = {
      "", "   ", "<loads/>", "<loads>", "</loads>", "<loads></loads>x", "x<loads></loads>", "<loads></loads><loads></loads>", "<loads></loads><group name=\"A\" type=\"permanent\" relation=\"standard\"/>", "<other></other>", "<loads></notloads>",
      "<loads><group type=\"permanent\" relation=\"standard\"/></loads>", "<loads><group name=\"A\" relation=\"standard\"/></loads>", "<loads><group name=\"A\" type=\"permanent\"/></loads>",
      "<loads><group name=\"\" type=\"permanent\" relation=\"standard\"/></loads>", "<loads><group name=\"A\" type=\"bogus\" relation=\"standard\"/></loads>", "<loads><group name=\"A\" type=\"permanent\" relation=\"bogus\"/></loads>",
      Wrap25(G + G), Wrap25(std::string(kCase25)), Wrap25(Group25("A", "<case name=\"c\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"></case>")),
      Wrap25(Group25("A", "<case name=\"c\" action=\"bogus\" load=\"selfweight\" duration=\"permanent\"/>")), Wrap25(Group25("A", "<case name=\"c\" action=\"permanent\" load=\"bogus\" duration=\"permanent\"/>")),
      Wrap25(Group25("A", "<case name=\"c\" action=\"permanent\" load=\"selfweight\" duration=\"bogus\"/>")), Wrap25(Group25("A", std::string(kCase25) + kCase25)),
      Wrap25(Group25("A", Group25("B", ""))), Wrap25(Group25("A", "", false)), Wrap25(G + "</group>"), Wrap25("</combination>"), Wrap25("<foo/>"), Wrap25(Group25("A", "<foo/>")),
      Wrap25("<factor case=\"c\" value=\"1\"/>"), Wrap25(Group25("A", std::string(kCase25)) + "<combination><factor case=\"c\" value=\"1\"/></combination>"),
      Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"/>"), Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"></combination>"),
      Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor case=\"zz\" value=\"1\"/></combination>"),
      Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor case=\"c\" value=\"1\"/><factor case=\"c\" value=\"2\"/></combination>"),
      Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor value=\"1\"/></combination>"), Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor case=\"c\"/></combination>"),
      Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor case=\"c\" value=\"abc\"/></combination>"), Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor case=\"c\" value=\"\"/></combination>"),
      Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor case=\"c\" value=\"1\">"), Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor case=\"c\" value=\"1\"></factor></combination>"),
      Wrap25(Group25("A", std::string(kCase25)) + "<combination name=\"X\"><factor case=\"c\" value=\"1\"/>"), "<loads><group name=A type=\"permanent\" relation=\"standard\"/></loads>",
      "<loads><group name=\"A type=\"permanent\" relation=\"standard\"/></loads>", "<loads><group name=\"A\" name=\"B\" type=\"permanent\" relation=\"standard\"/></loads>", "<loads><group name=\"A\" type=\"permanent\" relation=\"standard\"</loads>",
      "<loads><></loads>", "<loads>< group name=\"A\" type=\"permanent\" relation=\"standard\"/></loads>", "<loads><group =\"A\" type=\"permanent\" relation=\"standard\"/></loads>", "<loads><group name \"A\" type=\"permanent\" relation=\"standard\"/></loads>",
      "<loads><group name=\"A\" type=\"permanent\" relation=\"standard\"/ ></loads>", "<loads><group name=\"A\" type=\"permanent\" relation=\"standard\"/>text</loads>", "<loads>text</loads>"};
  int n = 0;
  for (const std::string& b : bad) {
    LoadManager m = Base25();
    const bool refused = !m.ImportXml(b) && m.ExportXml() == keep;
    d8test::Check(refused, ("xml: refused and unchanged #" + std::to_string(n) + ": " + b.substr(0, 90)).c_str());
    ++n;
  }
}
