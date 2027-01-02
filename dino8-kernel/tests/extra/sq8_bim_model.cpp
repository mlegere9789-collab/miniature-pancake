// SQ8 bim: electrical circuits, structural load cases and combinations with their XML exchange, and area schemes / plans / tags of
// include/dino8/kernel/bim8_model.h. Expected values are circuit arithmetic and polygon areas worked out by hand in the comment above each test
// (decimal literals computed outside the code); the XML text is written out in full.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// D8-ARCHICAD-MEP-0031: "Group electrical devices into named circuits fed by electrical panels with phases, voltage and wiring type, and compute per-phase
// load and demand load using the demand factor of each device's load classification."
// Panel P1 230 V phases ABC. Demand factors: lighting 0.8, receptacle 0.5; any other class demands everything.
//  C1 phases A,B wiring 3-wire: d1 40 VA (class general), d2 15 VA (lighting): load 55 VA = 27.5 VA on A and on B; demand 40 + 15 x 0.8 = 52 VA = 26 on each
//  C2 phase B wiring 2-wire: d3 100 VA (receptacle): load 100 on B, demand 50 on B
//  C3 phases A,B,C wiring 4-wire: d4 300 VA (motor): 100 VA on each phase, demand 100 on each
//  Panel per phase: A 27.5 + 100 = 127.5, B 27.5 + 100 + 100 = 227.5, C 100; demand A 26 + 100 = 126, B 26 + 50 + 100 = 176, C 100
//  Currents (VA / 230 V): A 127.5/230 = 0.5543478, demand B 176/230 = 0.7652174, C 100/230 = 0.4347826
//  Moving d4 to C1 (a device sits on one circuit): C1 = 355 VA = 177.5 on A and B, demand 352 = 176; C3 empty = 0; panel A 177.5, B 277.5, C 0
//  Refused: a circuit on a missing panel or with phases outside the panel's (panel AB, circuit BC), phase letters other than A, B, C, repeated, none; empty wiring;
//  duplicate names; a panel without voltage or phases; negative load; a demand factor below 0 or above 1 (0 and 1 are fine); assigning a missing device or circuit
D8_EXTRA_TEST(Sq8BimElectricalCircuitLoads) {
  ElectricalProject e;
  d8test::Check(e.SetDemandFactor("lighting", 0.8) && e.SetDemandFactor("receptacle", 0.5) && Near(e.DemandFactor("lighting"), 0.8) && Near(e.DemandFactor("motor"), 1.0), "electrical: demand factors per classification; an unlisted class demands everything");
  d8test::Check(e.AddPanel({"P1", 230.0, "ABC"}) && e.AddCircuit("C1", "P1", "AB", "3-wire") && e.AddCircuit("C2", "P1", "B", "2-wire") && e.AddCircuit("C3", "P1", "ABC", "4-wire"), "electrical: a panel and three circuits are added");
  d8test::Check(e.AddDevice({"d1", 40.0, "general"}) && e.AddDevice({"d2", 15.0, "lighting"}) && e.AddDevice({"d3", 100.0, "receptacle"}) && e.AddDevice({"d4", 300.0, "motor"}), "electrical: four devices are added");
  d8test::Check(e.Assign("d1", "C1") && e.Assign("d2", "C1") && e.Assign("d3", "C2") && e.Assign("d4", "C3"), "electrical: devices are assigned to circuits");
  d8test::Check(Near(e.CircuitLoad("C1"), 55.0) && Near(e.CircuitDemand("C1"), 52.0) && Near(e.CircuitLoad("C2"), 100.0) && Near(e.CircuitDemand("C2"), 50.0) && Near(e.CircuitLoad("C3"), 300.0) && Near(e.CircuitDemand("C3"), 300.0), "electrical: circuit loads 55, 100, 300 VA and demands 52, 50, 300 VA");
  const auto l1 = e.PhaseLoad("C1"), d1 = e.PhaseDemand("C1"), l2 = e.PhaseLoad("C2"), l3 = e.PhaseLoad("C3");
  d8test::Check(l1.size() == 2 && Near(l1.at('A'), 27.5) && Near(l1.at('B'), 27.5) && !l1.count('C') && Near(d1.at('A'), 26.0) && Near(d1.at('B'), 26.0), "electrical: a 55 VA load on phases A and B is 27.5 VA on each; its demand 26 on each");
  d8test::Check(l2.size() == 1 && Near(l2.at('B'), 100.0) && l3.size() == 3 && Near(l3.at('A'), 100.0) && Near(l3.at('C'), 100.0), "electrical: one phase takes the whole load; three phases a third each");
  const auto pl = e.PanelPhaseLoad("P1", false), pd = e.PanelPhaseLoad("P1", true);
  d8test::Check(Near(pl.at('A'), 127.5) && Near(pl.at('B'), 227.5) && Near(pl.at('C'), 100.0) && Near(pd.at('A'), 126.0) && Near(pd.at('B'), 176.0) && Near(pd.at('C'), 100.0), "electrical: panel phase loads 127.5, 227.5, 100 VA and demands 126, 176, 100 VA");
  d8test::Check(Near(e.PhaseCurrent("P1", 'A', false), 0.5543478260869565, 1e-12) && Near(e.PhaseCurrent("P1", 'B', true), 0.7652173913043478, 1e-12) && Near(e.PhaseCurrent("P1", 'C', true), 0.43478260869565216, 1e-12), "electrical: phase currents 0.5543 A, 0.7652 A (demand) and 0.4348 A (demand)");
  d8test::Check(e.Assign("d4", "C1") && Near(e.CircuitLoad("C1"), 355.0) && Near(e.CircuitDemand("C1"), 352.0) && Near(e.PhaseLoad("C1").at('A'), 177.5) && Near(e.PhaseDemand("C1").at('B'), 176.0) && Near(e.CircuitLoad("C3"), 0.0), "electrical: moving d4 to C1 gives 355 VA (177.5 per phase), demand 352 VA, and C3 empty");
  const auto pl2 = e.PanelPhaseLoad("P1", false);
  d8test::Check(Near(pl2.at('A'), 177.5) && Near(pl2.at('B'), 277.5) && Near(pl2.at('C'), 0.0), "electrical: after the move the panel shows 177.5, 277.5 and 0 VA");
  d8test::Check(e.AddPanel({"P2", 400.0, "AB"}) && !e.AddCircuit("X1", "P2", "BC", "3-wire") && !e.AddCircuit("X2", "NoPanel", "A", "2-wire") && !e.AddCircuit("X3", "P1", "AD", "2-wire") && !e.AddCircuit("X4", "P1", "AA", "2-wire") && !e.AddCircuit("X5", "P1", "", "2-wire") && !e.AddCircuit("X6", "P1", "A", "") && !e.AddCircuit("C1", "P1", "A", "2-wire") && !e.AddCircuit("", "P1", "A", "2-wire") && e.AddCircuit("X7", "P2", "AB", "3-wire"), "electrical: circuits with phases outside the panel, bad or repeated phase letters, no wiring, a missing panel or a duplicate name are refused");
  d8test::Check(!e.AddPanel({"P1", 230.0, "ABC"}) && !e.AddPanel({"P3", 0.0, "A"}) && !e.AddPanel({"P4", 230.0, ""}) && !e.AddPanel({"", 230.0, "A"}) && !e.AddDevice({"d1", 1.0, "x"}) && !e.AddDevice({"dn", -1.0, "x"}) && e.AddDevice({"dz", 0.0, "x"}), "electrical: duplicate panels or devices, a panel without voltage or phases and a negative load are refused; a 0 VA device is fine");
  d8test::Check(!e.SetDemandFactor("lighting", 1.2) && !e.SetDemandFactor("lighting", -0.1) && Near(e.DemandFactor("lighting"), 0.8) && e.SetDemandFactor("lighting", 1.0) && e.SetDemandFactor("lighting", 0.0) && Near(e.DemandFactor("lighting"), 0.0) && !e.SetDemandFactor("", 0.5), "electrical: a demand factor outside 0..1 is refused; 0 and 1 are accepted");
  d8test::Check(!e.Assign("ghost", "C1") && !e.Assign("d1", "ghost") && Near(e.CircuitLoad("C1"), 355.0), "electrical: assigning a missing device or circuit changes nothing");
}

// D8-ARCHICAD-ATTRIB-0023: "Manage structural load cases grouped into load groups in a load manager and combine cases with factors in named load combinations
// that only store data for export, not run any calculation in the program."
// Groups: Permanent (type permanent, relation standard) with case G (permanent, selfweight, permanent); Imposed (variable, exclusive) with Q1 (variable, imposed,
// medium) and Q2 (variable, imposed, short); Wind (variable, together) with W (variable, wind, instantaneous). Combinations after EN 1990 (6.10): ULS1 = 1.35 G +
// 1.5 Q1 (factors 1.35 and 1.5 stored on G and Q1 in that order), ULS2 = 1.0 G + 1.5 W + 0.7 Q1 (three factors, order kept), SLS = 1.0 G + 1.0 Q1. The manager lists
// 3 groups, 4 cases, 3 combinations; it computes no result (it only stores the factors). Refused: a duplicate group, case (even in another group) or combination name,
// a case in a missing group, an unknown action type / load type / duration / group type / relation, a combination with a missing case, a repeated case, no factors, a
// non-finite factor, an empty name.
D8_EXTRA_TEST(Sq8BimLoadCasesCombinations) {
  LoadManager m;
  d8test::Check(m.AddGroup("Permanent", "permanent", "standard") && m.AddGroup("Imposed", "variable", "exclusive") && m.AddGroup("Wind", "variable", "together") && m.Groups().size() == 3, "load manager: three load groups");
  d8test::Check(m.AddCase("Permanent", {"G", "permanent", "selfweight", "permanent"}) && m.AddCase("Imposed", {"Q1", "variable", "imposed", "medium"}) && m.AddCase("Imposed", {"Q2", "variable", "imposed", "short"}) && m.AddCase("Wind", {"W", "variable", "wind", "instantaneous"}), "load manager: four load cases in their groups");
  d8test::Check(m.Groups()[1].cases.size() == 2 && m.Groups()[1].cases[0].name == "Q1" && m.Groups()[1].cases[1].name == "Q2" && m.Groups()[0].type == "permanent" && m.Groups()[1].relation == "exclusive" && m.Groups()[1].cases[0].duration == "medium" && m.Groups()[1].cases[0].load == "imposed" && m.Groups()[2].cases[0].action == "variable", "load manager: cases and groups keep their action type, load type, duration, group type and relation");
  d8test::Check(m.AddCombination({"ULS1", {{"G", 1.35}, {"Q1", 1.5}}}) && m.AddCombination({"ULS2", {{"G", 1.0}, {"W", 1.5}, {"Q1", 0.7}}}) && m.AddCombination({"SLS", {{"G", 1.0}, {"Q1", 1.0}}}) && m.Combinations().size() == 3, "load manager: three named combinations");
  const LoadCombination& u1 = m.Combinations()[0];
  const LoadCombination& u2 = m.Combinations()[1];
  d8test::Check(u1.name == "ULS1" && u1.factors.size() == 2 && u1.factors[0].case_name == "G" && u1.factors[0].factor == 1.35 && u1.factors[1].case_name == "Q1" && u1.factors[1].factor == 1.5, "load manager: ULS1 stores 1.35 on G and 1.5 on Q1");
  d8test::Check(u2.factors.size() == 3 && u2.factors[1].case_name == "W" && u2.factors[1].factor == 1.5 && u2.factors[2].factor == 0.7, "load manager: ULS2 keeps three factors in the entered order");
  d8test::Check(!m.AddGroup("Permanent", "variable", "standard") && !m.AddGroup("", "variable", "standard") && !m.AddGroup("X", "sometimes", "standard") && !m.AddGroup("X", "variable", "maybe") && m.Groups().size() == 3, "load manager: a duplicate or empty group name, an unknown group type or relation is refused");
  d8test::Check(!m.AddCase("Wind", {"G", "variable", "wind", "short"}) && !m.AddCase("Nowhere", {"Z", "variable", "wind", "short"}) && !m.AddCase("Wind", {"Z", "sometimes", "wind", "short"}) && !m.AddCase("Wind", {"Z", "variable", "lava", "short"}) && !m.AddCase("Wind", {"Z", "variable", "wind", "forever"}) && !m.AddCase("Wind", {"", "variable", "wind", "short"}) && m.Groups()[2].cases.size() == 1, "load manager: a case name already used in another group, a missing group and unknown action / load type / duration are refused");
  d8test::Check(!m.AddCombination({"ULS1", {{"G", 1.0}}}) && !m.AddCombination({"BAD1", {{"Nope", 1.0}}}) && !m.AddCombination({"BAD2", {{"G", 1.0}, {"G", 2.0}}}) && !m.AddCombination({"BAD3", {}}) && !m.AddCombination({"BAD4", {{"G", std::nan("")}}}) && !m.AddCombination({"", {{"G", 1.0}}}) && m.Combinations().size() == 3, "load manager: a duplicate name, a missing case, a repeated case, no factors, a non-finite factor or an empty name is refused");
  d8test::Check(m.AddCombination({"NEG", {{"G", -1.0}, {"W", 0.0}}}) && m.Combinations()[3].factors[0].factor == -1.0, "load manager: a negative and a zero factor are stored as given");
}

// D8-ARCHICAD-STRUCT-0015 (narrowed): "Manage load cases, each with an action type, load type and duration, inside load groups with a group type and relation, and
// import or export them as XML." (import from SAF files is open row D8-ARCHICAD-SPLIT-7504)
// XML written out in full below: one permanent group with case G, one exclusive group with Q1, combination ULS1 (1.35, 1.5). Special characters in a name are written as
// character references (& < > "): the name A&B <1> "x" is exported as A&amp;B &lt;1&gt; &quot;x&quot;. Exporting then importing into an empty manager reproduces every case, group
// and combination and the second export is identical. An import replaces the content (a manager with other groups ends with only the imported ones); a file that is not XML,
// has another root, an unknown element, a missing attribute, a duplicate case name, an unknown enumerated value, a combination with a missing case, an unclosed element or text
// after the root is refused and leaves the manager exactly as it was. An empty root imports as an empty manager. A factor 0.1 + 0.2 survives export and import exactly.
D8_EXTRA_TEST(Sq8BimLoadManagerXmlExchange) {
  LoadManager m;
  m.AddGroup("Permanent", "permanent", "standard");
  m.AddCase("Permanent", {"G", "permanent", "selfweight", "permanent"});
  m.AddGroup("Imposed", "variable", "exclusive");
  m.AddCase("Imposed", {"Q1", "variable", "imposed", "medium"});
  m.AddCombination({"ULS1", {{"G", 1.35}, {"Q1", 1.5}}});
  const std::string want =
      "<loads>\n"
      "  <group name=\"Permanent\" type=\"permanent\" relation=\"standard\">\n"
      "    <case name=\"G\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>\n"
      "  </group>\n"
      "  <group name=\"Imposed\" type=\"variable\" relation=\"exclusive\">\n"
      "    <case name=\"Q1\" action=\"variable\" load=\"imposed\" duration=\"medium\"/>\n"
      "  </group>\n"
      "  <combination name=\"ULS1\">\n"
      "    <factor case=\"G\" value=\"1.35\"/>\n"
      "    <factor case=\"Q1\" value=\"1.5\"/>\n"
      "  </combination>\n"
      "</loads>\n";
  d8test::Check(m.ExportXml() == want, "load xml: the export is the expected text");
  LoadManager back;
  d8test::Check(back.ImportXml(m.ExportXml()) && back.ExportXml() == want && back.Groups().size() == 2 && back.Groups()[1].cases[0].name == "Q1" && back.Combinations()[0].factors[1].factor == 1.5, "load xml: import of the export reproduces groups, cases and combinations; the second export is identical");
  LoadManager sp;
  sp.AddGroup("A&B <1> \"x\"", "variable", "standard");
  sp.AddCase("A&B <1> \"x\"", {"c<1>", "variable", "wind", "short"});
  const std::string spx = sp.ExportXml();
  d8test::Check(spx.find("name=\"A&amp;B &lt;1&gt; &quot;x&quot;\"") != std::string::npos && spx.find("name=\"c&lt;1&gt;\"") != std::string::npos, "load xml: & < > and \" in names are written as character references");
  LoadManager sp2;
  d8test::Check(sp2.ImportXml(spx) && sp2.Groups()[0].name == "A&B <1> \"x\"" && sp2.Groups()[0].cases[0].name == "c<1>" && sp2.ExportXml() == spx, "load xml: names with special characters round-trip");
  LoadManager prec;
  prec.AddGroup("G", "permanent", "standard");
  prec.AddCase("G", {"a", "permanent", "selfweight", "permanent"});
  prec.AddCombination({"P", {{"a", 0.1 + 0.2}}});
  LoadManager prec2;
  d8test::Check(prec2.ImportXml(prec.ExportXml()) && prec2.Combinations()[0].factors[0].factor == 0.1 + 0.2, "load xml: a factor of 0.1 + 0.2 survives export and import exactly");
  // import replaces
  LoadManager other;
  other.AddGroup("Old", "accidental", "together");
  other.AddCase("Old", {"OldCase", "accidental", "other", "instantaneous"});
  d8test::Check(other.ImportXml(want) && other.Groups().size() == 2 && other.Groups()[0].name == "Permanent" && other.ExportXml() == want, "load xml: an import replaces what the manager held");
  // refusals leave the manager as it was
  const std::string before = m.ExportXml();
  const std::vector<std::string> bad = {
      "not xml at all",
      "",
      "<other>\n</other>\n",
      "<loads>\n  <wrong/>\n</loads>\n",
      "<loads>\n  <group name=\"G\" type=\"permanent\">\n  </group>\n</loads>\n",
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n    <case name=\"a\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>\n    <case name=\"a\" action=\"permanent\" load=\"selfweight\" duration=\"permanent\"/>\n  </group>\n</loads>\n",
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n    <case name=\"a\" action=\"sometimes\" load=\"selfweight\" duration=\"permanent\"/>\n  </group>\n</loads>\n",
      "<loads>\n  <combination name=\"C\">\n    <factor case=\"ghost\" value=\"1\"/>\n  </combination>\n</loads>\n",
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n",
      want + "extra",
      "<loads>\n  <group name=\"G&bogus;\" type=\"permanent\" relation=\"standard\">\n  </group>\n</loads>\n",
      "<loads>\n  <combination name=\"C\">\n    <factor case=\"G\" value=\"abc\"/>\n  </combination>\n</loads>\n",
      want + "<loads>\n</loads>\n",
      "<loads>\n  <group name=\"G\" name=\"H\" type=\"permanent\" relation=\"standard\">\n  </group>\n</loads>\n",
      "<loads>\n  <group name=\"G\" type=\"permanent\" relation=\"standard\">\n  </combination>\n</loads>\n",
  };
  bool all_refused = true, all_same = true;
  for (const std::string& b : bad) {
    all_refused = all_refused && !m.ImportXml(b);
    all_same = all_same && m.ExportXml() == before;
  }
  d8test::Check(all_refused && all_same, "load xml: fifteen malformed or inconsistent files are refused and leave the manager unchanged");
  LoadManager empty;
  d8test::Check(m.ImportXml("<loads>\n</loads>\n") && m.Groups().empty() && m.Combinations().empty() && m.ExportXml() == "<loads>\n</loads>\n" && empty.ExportXml() == "<loads>\n</loads>\n", "load xml: an empty root imports as an empty manager");
}

// D8-REVIT-ARCH-0084: "Define named area schemes (built-in Gross Building, which is not editable, and Rentable, plus custom ones) so that each scheme gets its own area
// plans, boundaries, tags and schedules."
// A new model has two schemes, Gross Building (locked) and Rentable (editable); custom ones are added by unique non-empty names. Gross Building can be neither renamed
// nor removed; a custom scheme can (Rentable -> Net keeps its plans). Areas by hand: Gross Building level 1: 10 x 12 = 120 and 8 x 10 = 80 (200), level 2: 15 x 10 = 150: total 350;
// Rentable level 1: right triangle (0,0) (6,0) (0,8) = 24 and 5 x 4 = 20 (44). Each scheme's schedule lists only its own areas: Gross {L1 200, L2 150, Total 350}, Rentable {L1 44, Total 44};
// a clockwise outline has the same positive area; fewer than 3 points or collinear points make no area.
D8_EXTRA_TEST(Sq8BimAreaSchemes) {
  AreaModel m;
  d8test::Check(m.SchemeCount() == 2 && m.HasScheme("Gross Building") && m.HasScheme("Rentable") && m.Locked("Gross Building") && !m.Locked("Rentable"), "area schemes: Gross Building (locked) and Rentable exist from the start");
  d8test::Check(m.AddScheme("Lettable") && m.HasScheme("Lettable") && !m.Locked("Lettable") && !m.AddScheme("Lettable") && !m.AddScheme("") && !m.AddScheme("Rentable") && m.SchemeCount() == 3, "area schemes: a custom scheme is added once; empty or duplicate names are refused");
  d8test::Check(!m.RenameScheme("Gross Building", "Gross") && !m.RemoveScheme("Gross Building") && m.HasScheme("Gross Building") && !m.HasScheme("Gross"), "area schemes: Gross Building cannot be renamed or removed");
  d8test::Check(!m.RenameScheme("Rentable", "Lettable") && !m.RenameScheme("Rentable", "") && !m.RenameScheme("Ghost", "X") && !m.RemoveScheme("Ghost") && m.HasScheme("Rentable"), "area schemes: renaming to a taken or empty name or a missing scheme, removing a missing one, is refused");
  m.AddAreaPlan("Gross Building", "L1"); m.AddAreaPlan("Gross Building", "L2"); m.AddAreaPlan("Rentable", "L1");
  auto rect = [](double x, double y, double w, double h) { return std::vector<Pt>{{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}; };
  d8test::Check(m.AddArea("Gross Building", "L1", {"Hall", rect(0, 0, 10, 12)}) && m.AddArea("Gross Building", "L1", {"Lab", rect(20, 0, 8, 10)}) && m.AddArea("Gross Building", "L2", {"Open", rect(0, 0, 15, 10)}), "area schemes: three gross areas are drawn");
  d8test::Check(m.AddArea("Rentable", "L1", {"Shop", {{0, 0}, {6, 0}, {0, 8}}}) && m.AddArea("Rentable", "L1", {"Kiosk", rect(10, 0, 5, 4)}), "area schemes: a triangle and a rectangle are drawn in the rentable plan");
  d8test::Check(Near(m.LevelTotal("Gross Building", "L1"), 200.0) && Near(m.LevelTotal("Gross Building", "L2"), 150.0) && Near(m.LevelTotal("Rentable", "L1"), 44.0) && Near(m.LevelTotal("Rentable", "L2"), 0.0), "area schemes: level totals 200, 150 (gross) and 44 (rentable)");
  const auto gs = m.Schedule("Gross Building"), rs = m.Schedule("Rentable");
  d8test::Check(gs.size() == 3 && gs[0].first == "L1" && Near(gs[0].second, 200.0) && gs[1].first == "L2" && Near(gs[1].second, 150.0) && gs[2].first == "Total" && Near(gs[2].second, 350.0), "area schemes: the gross schedule lists L1 200, L2 150, Total 350");
  d8test::Check(rs.size() == 2 && rs[0].first == "L1" && Near(rs[0].second, 44.0) && rs[1].first == "Total" && Near(rs[1].second, 44.0) && m.Schedule("Lettable").empty() && m.Schedule("Ghost").empty(), "area schemes: the rentable schedule lists only its own areas; a scheme without plans has no schedule");
  UnitSettings u;
  Format f2; f2.unit = "m2"; f2.decimals = 2;
  u.Set(Quantity::Area, f2);
  d8test::Check(m.Tag("Gross Building", "L1", 0, u) == "Hall\n120.00 m2" && m.Tag("Rentable", "L1", 0, u) == "Shop\n24.00 m2" && m.Tag("Rentable", "L1", 1, u) == "Kiosk\n20.00 m2", "area schemes: each scheme's tags show the areas of its own plan");
  d8test::Check(m.EditBoundary("Gross Building", "L1", 0, rect(0, 0, 10, 13)) && m.Tag("Gross Building", "L1", 0, u) == "Hall\n130.00 m2" && m.Tag("Rentable", "L1", 0, u) == "Shop\n24.00 m2" && Near(m.LevelTotal("Rentable", "L1"), 44.0), "area schemes: editing a gross boundary leaves the rentable boundaries and totals alone");
  m.EditBoundary("Gross Building", "L1", 0, rect(0, 0, 10, 12));
  d8test::Check(m.AddArea("Gross Building", "L2", {"Cw", {{0, 10}, {15, 10}, {15, 0}, {0, 0}}}) && Near(m.LevelTotal("Gross Building", "L2"), 300.0), "area schemes: a clockwise outline has a positive area (150 more)");
  d8test::Check(!m.AddArea("Gross Building", "L2", {"Two", {{0, 0}, {1, 1}}}) && !m.AddArea("Gross Building", "L2", {"Line", {{0, 0}, {1, 1}, {2, 2}}}) && !m.AddArea("Gross Building", "L9", {"NoPlan", rect(0, 0, 1, 1)}) && m.AreaCount("Gross Building", "L2") == 2, "area schemes: two points, collinear points and an area in a missing plan are refused");
  d8test::Check(m.RenameScheme("Rentable", "Net") && !m.HasScheme("Rentable") && m.HasScheme("Net") && Near(m.LevelTotal("Net", "L1"), 44.0) && m.AreaCount("Net", "L1") == 2 && Near(m.LevelTotal("Rentable", "L1"), 0.0), "area schemes: a renamed scheme keeps its plans and areas");
  d8test::Check(m.RemoveScheme("Net") && !m.HasScheme("Net") && !m.HasPlan("Net", "L1") && Near(m.LevelTotal("Net", "L1"), 0.0) && Near(m.LevelTotal("Gross Building", "L1"), 200.0), "area schemes: removing a custom scheme removes its plans and leaves the others");
}

// D8-REVIT-ARCH-0085: "Create an area plan view per scheme and level that hosts area boundaries and areas."
// One plan per scheme and level: Gross Building / L1, Gross Building / L2 and Rentable / L1 are three plans (the same level in two schemes is two plans); a second plan for the
// same scheme and level, a missing scheme, an empty level name are refused. A new plan holds no areas; areas drawn in one plan do not appear in another (Gross L1 holds a 6 x 5 = 30
// area, Rentable L1 still holds none, then one of 4 x 4 = 16). An area cannot be drawn where no plan exists.
D8_EXTRA_TEST(Sq8BimAreaPlansPerSchemeLevel) {
  AreaModel m;
  d8test::Check(m.AddAreaPlan("Gross Building", "L1") && m.AddAreaPlan("Gross Building", "L2") && m.AddAreaPlan("Rentable", "L1") && m.PlanCount() == 3, "area plans: three plans for two schemes and two levels");
  d8test::Check(m.HasPlan("Gross Building", "L1") && m.HasPlan("Rentable", "L1") && !m.HasPlan("Rentable", "L2") && !m.HasPlan("Ghost", "L1"), "area plans: the same level has one plan per scheme; a missing combination has none");
  d8test::Check(!m.AddAreaPlan("Gross Building", "L1") && !m.AddAreaPlan("Ghost", "L1") && !m.AddAreaPlan("Rentable", "") && m.PlanCount() == 3, "area plans: a second plan for the same scheme and level, a missing scheme and an empty level are refused");
  d8test::Check(m.AreaCount("Gross Building", "L1") == 0 && m.AreaCount("Rentable", "L1") == 0 && Near(m.LevelTotal("Gross Building", "L1"), 0.0), "area plans: a new plan holds no areas");
  const std::vector<Pt> six_by_five = {{0, 0}, {6, 0}, {6, 5}, {0, 5}};
  d8test::Check(m.AddArea("Gross Building", "L1", {"A", six_by_five}) && m.AreaCount("Gross Building", "L1") == 1 && m.AreaCount("Rentable", "L1") == 0 && m.AreaCount("Gross Building", "L2") == 0 && Near(m.LevelTotal("Gross Building", "L1"), 30.0) && Near(m.LevelTotal("Rentable", "L1"), 0.0), "area plans: an area drawn in Gross Building L1 (30) is not in Rentable L1 or Gross L2");
  d8test::Check(m.AddArea("Rentable", "L1", {"B", {{0, 0}, {4, 0}, {4, 4}, {0, 4}}}) && Near(m.LevelTotal("Rentable", "L1"), 16.0) && Near(m.LevelTotal("Gross Building", "L1"), 30.0), "area plans: the rentable plan holds its own area (16)");
  d8test::Check(!m.AddArea("Rentable", "L2", {"C", six_by_five}) && !m.AddArea("Ghost", "L1", {"C", six_by_five}) && m.AreaCount("Rentable", "L2") == 0, "area plans: no area without a plan");
}

// D8-REVIT-ARCH-0070: "Tag an area element with its name and area value."
// The tag is the area's name, a new line and its area in the project area unit: a 10 x 12 area "Office" is "Office" + newline + "120.00 m2" (2 decimals, m2), "1291.67 ft2" in ft2 with 2
// decimals (120 / 0.09290304 = 1291.669), and "120" with no symbol and 0 decimals. After the boundary is edited to 11 x 12 the tag reads 132.00 m2 (the tag follows the boundary); a
// missing plan or index gives an empty tag; an edit with a degenerate outline is refused and the tag stays.
D8_EXTRA_TEST(Sq8BimAreaTag) {
  AreaModel m;
  m.AddAreaPlan("Gross Building", "L1");
  m.AddArea("Gross Building", "L1", {"Office", {{0, 0}, {10, 0}, {10, 12}, {0, 12}}});
  UnitSettings u;
  Format f; f.unit = "m2"; f.decimals = 2;
  u.Set(Quantity::Area, f);
  d8test::Check(m.Tag("Gross Building", "L1", 0, u) == "Office\n120.00 m2", "area tag: name, new line and 120.00 m2");
  Format ft; ft.unit = "ft2"; ft.decimals = 2;
  u.Set(Quantity::Area, ft);
  d8test::Check(m.Tag("Gross Building", "L1", 0, u) == "Office\n1291.67 ft2", "area tag: the same area in square feet is 1291.67 ft2");
  Format bare; bare.unit = "m2"; bare.decimals = 0; bare.symbol = false;
  u.Set(Quantity::Area, bare);
  d8test::Check(m.Tag("Gross Building", "L1", 0, u) == "Office\n120", "area tag: no decimals and no symbol give 120");
  u.Set(Quantity::Area, f);
  d8test::Check(m.EditBoundary("Gross Building", "L1", 0, {{0, 0}, {11, 0}, {11, 12}, {0, 12}}) && m.Tag("Gross Building", "L1", 0, u) == "Office\n132.00 m2" && Near(m.LevelTotal("Gross Building", "L1"), 132.0), "area tag: after the boundary edit the tag reads 132.00 m2");
  d8test::Check(!m.EditBoundary("Gross Building", "L1", 0, {{0, 0}, {1, 1}, {2, 2}}) && !m.EditBoundary("Gross Building", "L1", 3, {{0, 0}, {1, 0}, {0, 1}}) && !m.EditBoundary("Ghost", "L1", 0, {{0, 0}, {1, 0}, {0, 1}}) && m.Tag("Gross Building", "L1", 0, u) == "Office\n132.00 m2", "area tag: a degenerate outline, a missing index or plan is refused and the tag stays");
  d8test::Check(m.Tag("Gross Building", "L1", 1, u).empty() && m.Tag("Gross Building", "L2", 0, u).empty() && m.Tag("Ghost", "L1", 0, u).empty(), "area tag: a missing area or plan has no tag");
}

}  // namespace
