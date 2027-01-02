// SQ6 cad squad: small file formats (kernel header cad2d_io.h): model view option sets as XML and the clipping section listing as CSV. The XML text is the example written out by hand with XML 1.0 escaping;
// areas follow the shoelace formula and the CSV follows RFC 4180.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_io.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;

// D8-ARCHICAD-GRAPHIC-0040: "A model view option set can be exported to XML and imported into another project, and the active set shows in the quick options bar."
// The set "A & B" with the options Structure = Core Only and Zones = <none> exports exactly as the text below: the ampersand, the angle brackets (and quotes) are written as the XML entities &amp; &lt; &gt; &quot;.
// Importing it into a project reads the same set back (name, options, order). Importing into a project that already has "A & B" adds it as "A & B (2)", a third time "A & B (3)", and nothing is overwritten. A document that is
// not well formed (a text outside tags, an unclosed set, a missing key, an unknown element, a bad entity, no root) is refused and adds nothing. The quick bar shows the active set's name; after an option is changed by hand
// "(modified)" is added; with no active set it shows "Custom".
D8_EXTRA_TEST(Sq6CadModelViewOptionSets) {
  c2::ModelViewOptionSet set{"A & B", {{"Structure", "Core Only"}, {"Zones", "<none>"}}};
  const std::string expected =
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<ModelViewOptionSets>\n  <OptionSet name=\"A &amp; B\">\n    <Option key=\"Structure\" value=\"Core Only\"/>\n    <Option key=\"Zones\" value=\"&lt;none&gt;\"/>\n  </OptionSet>\n</ModelViewOptionSets>\n";
  d8test::Check(c2::ExportOptionSets({set}) == expected, "option sets: the export is the expected XML with &amp; &lt; &gt; written as entities");
  c2::ModelViewOptionSet quoted{"Say \"hi\"", {{"k", "it's"}}};
  const std::string qx = c2::ExportOptionSets({quoted});
  d8test::Check(qx.find("name=\"Say &quot;hi&quot;\"") != std::string::npos && qx.find("value=\"it&apos;s\"") != std::string::npos, "option sets: quotes and apostrophes are escaped");
  std::vector<c2::ModelViewOptionSet> back;
  std::string err;
  d8test::Check(c2::ImportOptionSets(expected, back, err) && back.size() == 1 && back[0].name == "A & B" && back[0].options.size() == 2 && back[0].options[0].first == "Structure" && back[0].options[1].second == "<none>", "option sets: the exported text is read back as the same set");
  std::vector<c2::ModelViewOptionSet> two = {set, quoted};
  d8test::Check(c2::ImportOptionSets(c2::ExportOptionSets(two), back, err) && back.size() == 2 && back[1].name == "Say \"hi\"" && back[1].options[0].second == "it's", "option sets: two sets round trip with their escapes");
  c2::OptionSetProject proj;
  std::string e2;
  d8test::Check(proj.Import(expected, e2) && proj.Import(expected, e2) && proj.Import(expected, e2) && proj.sets().size() == 3 && proj.sets()[0].name == "A & B" && proj.sets()[1].name == "A & B (2)" && proj.sets()[2].name == "A & B (3)",
                "option sets: importing the same set again adds it as (2) and (3) and overwrites nothing");
  const std::vector<std::string> bad = {"", "text<ModelViewOptionSets></ModelViewOptionSets>", "<ModelViewOptionSets><OptionSet name=\"x\"></ModelViewOptionSets>", "<ModelViewOptionSets><OptionSet name=\"x\"><Option key=\"k\"/></OptionSet></ModelViewOptionSets>",
                                        "<ModelViewOptionSets><Thing/></ModelViewOptionSets>", "<ModelViewOptionSets><OptionSet name=\"a&bogus;\"></OptionSet></ModelViewOptionSets>", "<OptionSet name=\"x\"></OptionSet>", "<ModelViewOptionSets><OptionSet></OptionSet></ModelViewOptionSets>",
                                        "<ModelViewOptionSets>"};
  bool all_refused = true;
  for (const std::string& b : bad) { c2::OptionSetProject p; std::string e; all_refused = all_refused && !p.Import(b, e) && p.sets().empty() && !e.empty(); }
  d8test::Check(all_refused, "option sets: nine documents that are not well formed or not complete are refused and add nothing");
  c2::OptionSetProject p2;
  p2.Add({"Structure Only", {{"Structure", "Core Only"}, {"Zones", "off"}}});
  d8test::Check(p2.QuickBarLabel() == "Custom" && p2.Activate("Structure Only") && p2.QuickBarLabel() == "Structure Only" && p2.SetCurrent("Zones", "on") && p2.QuickBarLabel() == "Structure Only (modified)" && p2.SetCurrent("Zones", "off") && p2.QuickBarLabel() == "Structure Only" && !p2.Activate("Nope") && !p2.SetCurrent("Missing", "x"),
                "option sets: the quick bar shows Custom, then the active set, then (modified) after a hand change and the name again when the options match");
}

// D8-RHINO-LAYOUT-0010: "Write a CSV listing sections with location and area values." (Narrowed to sections given as outlines; cutting the sections from the model is a separate row.)
// Section A at (0,0,1.5): a 10 x 4 rectangle with a 2 x 2 hole: area 40 - 4 = 36, whichever way round the hole is drawn. Section B at (0,0,3): the triangle (0,0), (6,0), (0,8): area 24. A section named "Level 1, east" is
// quoted. The file is the header Section,X,Y,Z,Area and one line per section with three decimals, lines ending in CRLF: "A,0.000,0.000,1.500,36.000". No sections give only the header. A hole larger than the outline, or a section without an
// outline, is refused with the section's name in the message.
D8_EXTRA_TEST(Sq6CadSectionInfoCsv) {
  using c2::P2;
  c2::SectionRecord a{"A", {0, 0, 1.5}, {{P2{0, 0}, P2{10, 0}, P2{10, 4}, P2{0, 4}}, {P2{4, 1}, P2{4, 3}, P2{6, 3}, P2{6, 1}}}};
  c2::SectionRecord b{"B", {0, 0, 3}, {{P2{0, 0}, P2{6, 0}, P2{0, 8}}}};
  c2::SectionRecord named{"Level 1, east", {-2.5, 7.125, 0}, {{P2{0, 0}, P2{1, 0}, P2{1, 1}, P2{0, 1}}}};
  d8test::Check(std::fabs(c2::SectionArea(a.loops) - 36) < 1e-12 && std::fabs(c2::SectionArea(b.loops) - 24) < 1e-12 && std::fabs(c2::LoopArea(a.loops[1]) - 4) < 1e-12 && c2::SectionArea({}) < 0, "section list: areas by the shoelace formula (36 with the hole, 24, hole 4)");
  std::vector<P2> reversed_hole = {P2{4, 1}, P2{6, 1}, P2{6, 3}, P2{4, 3}};
  a.loops[1] = reversed_hole;
  d8test::Check(std::fabs(c2::SectionArea(a.loops) - 36) < 1e-12, "section list: the hole's direction does not matter");
  std::string csv, err;
  d8test::Check(c2::SectionInfoCsv({a, b, named}, csv, err) && csv == "Section,X,Y,Z,Area\r\nA,0.000,0.000,1.500,36.000\r\nB,0.000,0.000,3.000,24.000\r\n\"Level 1, east\",-2.500,7.125,0.000,1.000\r\n", "section list: the CSV text with its header, three decimals, CRLF and the quoted name");
  d8test::Check(c2::SectionInfoCsv({}, csv, err) && csv == "Section,X,Y,Z,Area\r\n", "section list: no sections give only the header");
  c2::SectionRecord big_hole{"Holey", {0, 0, 0}, {{P2{0, 0}, P2{2, 0}, P2{2, 2}, P2{0, 2}}, {P2{-5, -5}, P2{5, -5}, P2{5, 5}, P2{-5, 5}}}};
  c2::SectionRecord empty{"Nothing", {0, 0, 0}, {}};
  d8test::Check(!c2::SectionInfoCsv({big_hole}, csv, err) && err.find("Holey") != std::string::npos && !c2::SectionInfoCsv({a, empty}, csv, err) && err.find("Nothing") != std::string::npos, "section list: a hole larger than the outline or a section without an outline is refused, naming the section");
  // H7 hardening. Oracles by hand. An outline drawn clockwise, (0,0) (0,4) (10,4) (10,0), is 10 x 4 = 40 as well; two 2 x 2 holes inside a 10 x 4 outline leave 40 - 4 - 4 = 32; a hole exactly the size of the outline is not
  // larger, so the area is 0.000 and the section is listed ("Z,0.000,0.000,0.000,0.000" for a location written as -0, which prints without a sign); the sections come out in the order given (B before A), not sorted by name.
  c2::SectionRecord cw{"CW", {1, 2, 3}, {{P2{0, 0}, P2{0, 4}, P2{10, 4}, P2{10, 0}}}};
  c2::SectionRecord two{"Two", {0, 0, 0}, {{P2{0, 0}, P2{10, 0}, P2{10, 4}, P2{0, 4}}, {P2{1, 1}, P2{3, 1}, P2{3, 3}, P2{1, 3}}, {P2{6, 1}, P2{8, 1}, P2{8, 3}, P2{6, 3}}}};
  c2::SectionRecord zero{"Z", {-0.0, 0, 0}, {{P2{0, 0}, P2{2, 0}, P2{2, 2}, P2{0, 2}}, {P2{0, 0}, P2{2, 0}, P2{2, 2}, P2{0, 2}}}};
  d8test::Check(std::fabs(c2::SectionArea(cw.loops) - 40) < 1e-12 && std::fabs(c2::SectionArea(two.loops) - 32) < 1e-12 && std::fabs(c2::SectionArea(zero.loops)) < 1e-12 && c2::SectionArea(zero.loops) >= 0,
                "section list: a clockwise outline, two holes, and a hole as big as the outline (area 0, not an error)");
  d8test::Check(c2::SectionInfoCsv({zero}, csv, err) && csv == "Section,X,Y,Z,Area\r\nZ,0.000,0.000,0.000,0.000\r\n" && c2::SectionInfoCsv({b, cw}, csv, err) && csv == "Section,X,Y,Z,Area\r\nB,0.000,0.000,3.000,24.000\r\nCW,1.000,2.000,3.000,40.000\r\n" &&
                    c2::SectionInfoCsv({cw, b}, csv, err) && csv == "Section,X,Y,Z,Area\r\nCW,1.000,2.000,3.000,40.000\r\nB,0.000,0.000,3.000,24.000\r\n",
                "section list: a zero area is listed with no sign on the location, and the sections stay in the order given");
}

}  // namespace
