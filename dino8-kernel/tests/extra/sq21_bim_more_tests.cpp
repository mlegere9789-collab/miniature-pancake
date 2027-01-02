// SQ21 bim, element IDs and electrical demand factors. Expected values are worked out by hand in the comment above each test.
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "dino8/kernel/sq21_bim_ids.h"
#include "test_registry.h"

namespace {
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
}  // namespace

// D8-ARCHICAD-PROPS-0009: an element gets a free-form ID whose number (the last number inside it) goes up by one for each newly placed element,
// together with a permanent unique identifier, and duplicate IDs are not prevented.
// Placing three walls from "W-1": W-1, W-2, W-3 (the template moves on after each). The incremented number keeps its zero padding and grows when
// it has to: W-009 -> W-010, W-99 -> W-100, 9 -> 10, 0999 -> 1000. Only the last number changes: A-1-B -> A-2-B, 12-34 -> 12-35, 9.9 -> 9.10,
// room 3.07 -> room 3.08. An ID without a digit stays: "Wall" -> "Wall". A number of 25 digits is carried exactly (digit strings).
// Duplicating an element keeps its ID and gives a new unique identifier; the unique identifiers of 50 placed and 50 duplicated elements are all
// different and do not change when read again; two elements can hold the same ID.
D8_EXTRA_TEST(Sq21ElementIdsCountUpWithAPermanentUniqueIdentifier) {
  using namespace dino8::kernel::sq21;
  IdAllocator a;
  d8test::Check(a.SetNext("W-1") && a.Next() == "W-1", "template W-1");
  const PlacedElement w1 = a.Place(), w2 = a.Place(), w3 = a.Place();
  d8test::Check(w1.id == "W-1" && w2.id == "W-2" && w3.id == "W-3" && a.Next() == "W-4", "three walls: W-1, W-2, W-3, the next one would be W-4");
  d8test::Check(IncrementLastNumber("W-009") == "W-010" && IncrementLastNumber("W-99") == "W-100" && IncrementLastNumber("9") == "10" && IncrementLastNumber("0999") == "1000", "padding kept and grown: W-010, W-100, 10, 1000");
  d8test::Check(IncrementLastNumber("A-1-B") == "A-2-B" && IncrementLastNumber("12-34") == "12-35" && IncrementLastNumber("9.9") == "9.10" && IncrementLastNumber("room 3.07") == "room 3.08", "only the last number changes");
  d8test::Check(IncrementLastNumber("Wall") == "Wall" && IncrementLastNumber("") == "" && IncrementLastNumber("W-") == "W-", "no digit: unchanged");
  d8test::Check(IncrementLastNumber("0") == "1" && IncrementLastNumber("19") == "20" && IncrementLastNumber("W7") == "W8" && IncrementLastNumber("W7x") == "W8x" && IncrementLastNumber("a199b") == "a200b", "carries: 1, 20, W8, W8x, a200b");
  d8test::Check(IncrementLastNumber("9999999999999999999999999") == "10000000000000000000000000" && IncrementLastNumber("1999999999999999999999999") == "2000000000000000000000000", "25 digit numbers are carried exactly");
  d8test::Check(!a.SetNext("") && a.Next() == "W-4", "an empty template is refused and keeps the old one");
  d8test::Check(a.SetNext("Wall") && a.Place().id == "Wall" && a.Place().id == "Wall", "a template without a number repeats");
  IdAllocator b;
  b.SetNext("D-7");
  const PlacedElement d1 = b.Place();
  b.SetNext("D-7");
  const PlacedElement d2 = b.Place();
  d8test::Check(d1.id == "D-7" && d2.id == "D-7" && d1.uid != d2.uid, "the same ID can be used twice: no uniqueness check, the unique identifiers differ");
  const PlacedElement dup = b.Duplicate(d1);
  d8test::Check(dup.id == d1.id && dup.uid != d1.uid && dup.uid != d2.uid && b.Next() == "D-8", "a duplicate keeps the ID, gets a new unique identifier and does not move the template");
  IdAllocator c;
  std::set<std::string> uids;
  std::vector<PlacedElement> els;
  for (int i = 0; i < 50; ++i) els.push_back(c.Place());
  for (int i = 0; i < 50; ++i) els.push_back(c.Duplicate(els[static_cast<size_t>(i)]));
  for (const PlacedElement& e : els) uids.insert(e.uid);
  d8test::Check(uids.size() == 100 && els[49].id == "50" && els[50].id == "1" && els[0].uid == "UID-00000001", "100 elements: 100 different unique identifiers, the first one is UID-00000001");
  d8test::Check(els[10].id == "11" && els[10].uid == "UID-00000011" && els[60].uid == "UID-00000061" && c.Next() == "51", "the unique identifier of an element does not change and follows the creation order");
}

// D8-REVIT-SYS-0042: load classifications such as lighting or HVAC have a demand factor each.
// Panel P1 400 V on phases A B C. Circuit C1 on phase A: L1 lighting 1000 VA, L2 lighting 2000 VA, R1 receptacle 3000 VA. Circuit C2 on B and C: H1 hvac
// 6000 VA, X1 other 500 VA. Factors lighting 0.8, hvac 1.0, receptacle 0.5; "other" has none and demands everything.
// C1 load 6000, demand 0.8 x 3000 + 0.5 x 3000 = 3900; C2 load 6500, demand 6000 + 500 = 6500, per phase 3250. Phase A of the panel: load 6000, demand 3900,
// current 3900 / 400 = 9.75 A (15 A without the factors); phases B and C: demand 3250 (8.125 A). Lighting to 0.5: C1 demand 1500 + 1500 = 3000, 7.5 A.
// Factors from 0 to 1 are accepted (the ends included); 1.01, -0.01, not-a-number, or an empty classification are refused and change nothing.
D8_EXTRA_TEST(Sq21DemandFactorPerLoadClassification) {
  using namespace dino8::kernel::bim8;
  ElectricalProject e;
  d8test::Check(e.SetDemandFactor("lighting", 0.8) && e.SetDemandFactor("hvac", 1.0) && e.SetDemandFactor("receptacle", 0.5), "three factors are accepted");
  d8test::Check(Near(e.DemandFactor("lighting"), 0.8) && Near(e.DemandFactor("hvac"), 1.0) && Near(e.DemandFactor("receptacle"), 0.5) && e.DemandFactor("other") == 1.0, "each classification keeps its factor; one without a factor demands everything");
  d8test::Check(e.AddPanel({"P1", 400.0, "ABC"}) && e.AddCircuit("C1", "P1", "A", "cable") && e.AddCircuit("C2", "P1", "BC", "cable"), "panel and circuits");
  d8test::Check(e.AddDevice({"L1", 1000, "lighting"}) && e.AddDevice({"L2", 2000, "lighting"}) && e.AddDevice({"R1", 3000, "receptacle"}) && e.AddDevice({"H1", 6000, "hvac"}) && e.AddDevice({"X1", 500, "other"}), "devices");
  d8test::Check(e.Assign("L1", "C1") && e.Assign("L2", "C1") && e.Assign("R1", "C1") && e.Assign("H1", "C2") && e.Assign("X1", "C2"), "devices on circuits");
  d8test::Check(Near(e.CircuitLoad("C1"), 6000) && Near(e.CircuitDemand("C1"), 3900) && Near(e.CircuitLoad("C2"), 6500) && Near(e.CircuitDemand("C2"), 6500), "C1: load 6000, demand 3900; C2: load 6500, demand 6500");
  const auto pa = e.PanelPhaseLoad("P1", true), pl = e.PanelPhaseLoad("P1", false);
  d8test::Check(Near(pa.at('A'), 3900) && Near(pa.at('B'), 3250) && Near(pa.at('C'), 3250), "panel demand per phase: 3900, 3250, 3250");
  d8test::Check(Near(pl.at('A'), 6000) && Near(pl.at('B'), 3250) && Near(pl.at('C'), 3250), "panel load per phase: 6000, 3250, 3250");
  d8test::Check(Near(e.PhaseCurrent("P1", 'A', true), 9.75) && Near(e.PhaseCurrent("P1", 'A', false), 15.0) && Near(e.PhaseCurrent("P1", 'B', true), 8.125), "currents 9.75 A with the factors, 15 A without; 8.125 A on B");
  d8test::Check(e.SetDemandFactor("lighting", 0.5) && Near(e.CircuitDemand("C1"), 3000) && Near(e.PhaseCurrent("P1", 'A', true), 7.5), "lighting to 0.5: C1 demands 3000, 7.5 A");
  d8test::Check(Near(e.CircuitLoad("C1"), 6000), "the connected load does not depend on the factors");
  d8test::Check(e.SetDemandFactor("lighting", 0.0) && Near(e.CircuitDemand("C1"), 1500) && e.SetDemandFactor("lighting", 1.0) && Near(e.CircuitDemand("C1"), 4500), "factor 0 and factor 1 are accepted: 1500 and 4500");
  e.SetDemandFactor("lighting", 0.8);
  d8test::Check(!e.SetDemandFactor("lighting", 1.01) && !e.SetDemandFactor("lighting", -0.01) && !e.SetDemandFactor("lighting", std::nan("")) && !e.SetDemandFactor("", 0.5) && Near(e.DemandFactor("lighting"), 0.8), "1.01, -0.01, NaN and an empty name are refused and the factor stays 0.8");
  d8test::Check(Near(e.CircuitDemand("C1"), 3900) && Near(e.DemandFactor("receptacle"), 0.5), "the other values are untouched");
}
