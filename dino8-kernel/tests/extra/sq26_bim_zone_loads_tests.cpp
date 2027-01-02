// SQ26 bim: further clauses of D8-ARCHICAD-STRUCT-0017 (surface live loads of zones from a classification to load category mapping; include/dino8/kernel/struct_calc.h).
// The row is pinned by the earlier test extra::StructZoneLiveLoads together with this one. Oracle (the acceptance sketch and hand arithmetic): a 20 m2 zone mapped to a
// category of 3 kN/m2 carries 60 kN; changing the category value to 4.5 gives 90; reclassifying the zone to a 0.5 kN/m2 category gives 10; a classification written with a
// different case is another classification and is unmapped; a zone of zero area is mapped and carries 0; two zones of one classification are loaded independently.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/struct_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq26StructZoneLiveLoadsRowClauses) {
  std::vector<LoadCategory> map = {{"Office", "Cat B", 3.0}, {"Balcony", "Cat C", 0.5}};
  std::vector<ZoneLoadInput> zones = {{"Office", 20.0}};
  ZoneLoadsResult r = GenerateZoneLiveLoads(zones, map);
  d8test::Check(r.zones.size() == 1 && r.zones[0].mapped && Near(r.zones[0].load, 60.0) && Near(r.zones[0].unit_value, 3.0) && r.zones[0].category == "Cat B" && r.unmapped == 0 && Near(r.total_load, 60.0), "zone load: 20 m2 x 3 kN/m2 = 60 kN, the category and its unit value are reported");
  map[0].unit_value = 4.5;
  r = GenerateZoneLiveLoads(zones, map);
  d8test::Check(Near(r.zones[0].load, 90.0) && Near(r.zones[0].unit_value, 4.5), "zone load: the category value changed to 4.5 gives 90 kN and 4.5");
  zones[0].classification = "Balcony";
  r = GenerateZoneLiveLoads(zones, map);
  d8test::Check(r.zones[0].category == "Cat C" && Near(r.zones[0].load, 10.0), "zone load: reclassified to Balcony (0.5 kN/m2) gives 10 kN");
  zones[0].classification = "Office";
  zones[0].area = 20.0;
  map[0].unit_value = 3.0;
  r = GenerateZoneLiveLoads(zones, map);
  d8test::Check(Near(r.zones[0].load, 60.0), "zone load: changing everything back gives the first result again (the result keeps no state)");
  zones[0].classification = "office";
  r = GenerateZoneLiveLoads(zones, map);
  d8test::Check(!r.zones[0].mapped && r.zones[0].load == 0.0 && r.zones[0].category.empty() && r.unmapped == 1 && r.total_load == 0.0, "zone load: 'office' is not 'Office': unmapped, no load, no category");
  zones[0].classification = "Office Space";
  r = GenerateZoneLiveLoads(zones, map);
  d8test::Check(!r.zones[0].mapped && r.unmapped == 1, "zone load: a longer name does not match by prefix");
  zones = {{"Office", 0.0}, {"Office", 12.5}, {"Balcony", 8.0}, {"Garage", 100.0}};
  r = GenerateZoneLiveLoads(zones, map);
  d8test::Check(r.zones.size() == 4 && r.zones[0].mapped && r.zones[0].load == 0.0 && Near(r.zones[1].load, 37.5) && Near(r.zones[2].load, 4.0) && !r.zones[3].mapped && r.unmapped == 1 && Near(r.total_load, 41.5), "zone load: zero area is mapped with load 0, 12.5 x 3 = 37.5, 8 x 0.5 = 4, one unmapped zone, total 41.5");
  d8test::Check(r.zones[0].category == "Cat B" && r.zones[1].category == "Cat B" && r.zones[2].category == "Cat C" && r.zones[3].category.empty() && !r.zones[3].mapped, "zone load: each zone keeps its own category in input order");
  const ZoneLoadsResult none = GenerateZoneLiveLoads({}, map);
  d8test::Check(none.zones.empty() && none.unmapped == 0 && none.total_load == 0.0, "zone load: no zones, no loads");
  const ZoneLoadsResult nomap = GenerateZoneLiveLoads(zones, {});
  d8test::Check(nomap.zones.size() == 4 && nomap.unmapped == 4 && nomap.total_load == 0.0 && !nomap.zones[1].mapped, "zone load: with an empty mapping every zone is unmapped");
  std::vector<LoadCategory> zero = {{"Roof", "Cat H", 0.0}};
  const ZoneLoadsResult z = GenerateZoneLiveLoads({{"Roof", 50.0}}, zero);
  d8test::Check(z.zones[0].mapped && z.zones[0].load == 0.0 && z.unmapped == 0 && z.zones[0].category == "Cat H", "zone load: a category with unit value 0 still counts as mapped");
  const ZoneLoadsResult dup = GenerateZoneLiveLoads({{"Office", 10.0}}, {{"Office", "First", 3.0}, {"Office", "Second", 9.0}});
  d8test::Check(dup.zones[0].category == "First" && Near(dup.zones[0].load, 30.0) && Near(dup.zones[0].unit_value, 3.0), "zone load: a classification listed twice in the mapping takes the first entry (30, not 90)");
  const ZoneLoadsResult neg = GenerateZoneLiveLoads({{"Office", -4.0}, {"Office", 2.0}}, map);
  d8test::Check(neg.zones[0].load == 0.0 && neg.zones[0].mapped && Near(neg.zones[1].load, 6.0) && Near(neg.total_load, 6.0), "zone load: a negative area never gives a load, the next zone is unaffected");
}
