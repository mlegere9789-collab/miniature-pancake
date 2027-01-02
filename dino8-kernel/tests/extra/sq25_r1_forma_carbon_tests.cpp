// SQ25 repair squad r1: the inputs of the whole-life carbon figures (D8-FORMA-CARBON-0001).
//
// Whole-life carbon is the embodied carbon of the items (quantity x factor per unit, summed over the stages, by the factor chosen for the region) plus the
// operational carbon of the grid series. Row 0001's own test pins the totals and the per-area values; these tests pin the pieces they are built from.
//
// Oracle: plain arithmetic worked out in the comments (nothing is read from the code under test).
//   Items: e1 concrete 420 m3 (structure), e2 rebar 33600 kg (structure), e3 timber 150 m3 (envelope), e4 glazing 800 m2 (envelope), factors per unit
//   concrete A1A3 300, A4 20, A5 12, C1C4 18; rebar 1.4, 0.04, 0.03, 0.02, D -0.5; timber 120, 30, 10, 250, D -150; glazing 85, 5, 2, 6.
//   concrete 420 x 350 = 147000; rebar 33600 x (1.4 + 0.04 + 0.03 + 0.02 - 0.5) = 33600 x 0.99 = 33264; timber 150 x (120 + 30 + 10 + 250 - 150) = 150 x 260 = 39000;
//   glazing 800 x 98 = 78400; total 297664.
//   by stage: A1A3 126000 + 47040 + 18000 + 68000 = 259040; A4 8400 + 1344 + 4500 + 4000 = 18244; A5 5040 + 1008 + 1500 + 1600 = 9148;
//   C1C4 7560 + 672 + 37500 + 4800 = 50532; D -16800 - 22500 = -39300; sum 259040 + 18244 + 9148 + 50532 - 39300 = 297664.
//   Grid: points (2020, 0.4), (2030, 0.2), (2040, 0.1): linear between, held outside: 2025 -> 0.3, 2035 -> 0.15.
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/forma_carbon.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::forma;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

EmissionFactor Fac(const char* mat, const char* region, std::map<std::string, double> st, bool user = false) {
  EmissionFactor f;
  f.material = mat;
  f.region = region;
  f.unit = "unit";
  f.perUnit = st;
  f.user = user;
  return f;
}

FactorDb Db() {
  FactorDb db;
  db.Add(Fac("concrete", "global", {{"A1A3", 300}, {"A4", 20}, {"A5", 12}, {"C1C4", 18}}));
  db.Add(Fac("rebar", "global", {{"A1A3", 1.4}, {"A4", 0.04}, {"A5", 0.03}, {"C1C4", 0.02}, {"D", -0.5}}));
  db.Add(Fac("timber", "global", {{"A1A3", 120}, {"A4", 30}, {"A5", 10}, {"C1C4", 250}, {"D", -150}}));
  db.Add(Fac("glazing", "global", {{"A1A3", 85}, {"A4", 5}, {"A5", 2}, {"C1C4", 6}}));
  return db;
}

std::vector<CarbonItem> Items() { return {{"e1", "structure", "concrete", 420}, {"e2", "structure", "rebar", 33600}, {"e3", "envelope", "timber", 150}, {"e4", "envelope", "glazing", 800}}; }

double Get(const std::map<std::string, double>& m, const char* k) {
  const auto it = m.find(k);
  return it == m.end() ? -1e300 : it->second;
}

// The hit's A1A3 value, or -1 for no hit.
double Pick(const FactorDb& db, const char* material, const char* region) {
  const EmissionFactor* f = db.Find(material, region);
  return f ? f->perUnit.at("A1A3") : -1;
}
}  // namespace

D8_EXTRA_TEST(Sq25R1EmbodiedCarbonIsTheSumOfQuantityTimesFactorGroupedByStageMaterialSystemAndElement) {
  const CarbonBreakdown r = EmbodiedCarbon(Db(), "global", Items());
  d8test::Check(Near(r.total, 297664, 1e-6), "embodied total 297664");
  d8test::Check(r.byStage.size() == 5 && Near(Get(r.byStage, "A1A3"), 259040, 1e-6) && Near(Get(r.byStage, "A4"), 18244, 1e-6) && Near(Get(r.byStage, "A5"), 9148, 1e-6) && Near(Get(r.byStage, "C1C4"), 50532, 1e-6) && Near(Get(r.byStage, "D"), -39300, 1e-6), "by stage: 259040, 18244, 9148, 50532 and the credit -39300");
  d8test::Check(r.byMaterial.size() == 4 && Near(Get(r.byMaterial, "concrete"), 147000, 1e-6) && Near(Get(r.byMaterial, "rebar"), 33264, 1e-6) && Near(Get(r.byMaterial, "timber"), 39000, 1e-6) && Near(Get(r.byMaterial, "glazing"), 78400, 1e-6), "by material: 147000, 33264, 39000, 78400");
  d8test::Check(r.bySystem.size() == 2 && Near(Get(r.bySystem, "structure"), 147000 + 33264, 1e-6) && Near(Get(r.bySystem, "envelope"), 39000 + 78400, 1e-6), "by system: structure 180264, envelope 117400");
  d8test::Check(r.byElement.size() == 4 && Near(Get(r.byElement, "e1"), 147000, 1e-6) && Near(Get(r.byElement, "e2"), 33264, 1e-6) && Near(Get(r.byElement, "e3"), 39000, 1e-6) && Near(Get(r.byElement, "e4"), 78400, 1e-6), "by element: e1 147000, e2 33264, e3 39000, e4 78400");
  d8test::Check(r.missing.empty(), "no material is missing");
  // Two items of one element and one material add up in the groups: a second e1 of 10 m3 concrete (3500) gives e1 150500 and concrete 150500.
  std::vector<CarbonItem> more = Items();
  more.push_back({"e1", "structure", "concrete", 10});
  const CarbonBreakdown m = EmbodiedCarbon(Db(), "global", more);
  d8test::Check(Near(m.total, 297664 + 3500, 1e-6) && Near(Get(m.byElement, "e1"), 150500, 1e-6) && Near(Get(m.byMaterial, "concrete"), 150500, 1e-6) && Near(Get(m.byStage, "A1A3"), 259040 + 3000, 1e-6), "a second item of the same element and material adds to the same groups");
}

D8_EXTRA_TEST(Sq25R1EmbodiedCarbonOfSomeStagesAndOfMaterialsWithoutAFactor) {
  // Only the stages named count: A1A3 and A4 give 259040 + 18244 = 277284 and nothing is grouped under the others.
  const CarbonBreakdown s = EmbodiedCarbon(Db(), "global", Items(), {"A1A3", "A4"});
  d8test::Check(Near(s.total, 277284, 1e-6) && s.byStage.size() == 2 && Near(Get(s.byStage, "A1A3"), 259040, 1e-6) && Near(Get(s.byStage, "A4"), 18244, 1e-6) && Near(Get(s.byMaterial, "rebar"), 47040 + 1344, 1e-6), "stages A1A3 and A4 only: total 277284, rebar 48384");
  // The credit stage alone: -16800 - 22500 = -39300 (a stage that only some materials carry).
  const CarbonBreakdown d = EmbodiedCarbon(Db(), "global", Items(), {"D"});
  d8test::Check(Near(d.total, -39300, 1e-6) && d.byStage.size() == 1 && Near(Get(d.byMaterial, "concrete"), 0, 1e-12) && Near(Get(d.byMaterial, "timber"), -22500, 1e-6), "stage D only: -39300 (concrete carries none: 0 in its group)");
  // A material without a factor adds nothing and is named once, in order: bronze x 5 and steel x 3 and bronze again.
  std::vector<CarbonItem> items = Items();
  items.push_back({"e5", "structure", "steel", 3});
  items.push_back({"e6", "structure", "bronze", 5});
  items.push_back({"e7", "structure", "bronze", 7});
  const CarbonBreakdown r = EmbodiedCarbon(Db(), "global", items);
  d8test::Check(Near(r.total, 297664, 1e-6) && r.missing.size() == 2 && r.missing[0] == "bronze" && r.missing[1] == "steel", "materials without a factor are listed once each, sorted (bronze, steel), and add nothing");
  d8test::Check(r.byElement.count("e5") == 0 && r.byElement.count("e6") == 0 && r.byMaterial.count("steel") == 0 && r.bySystem.size() == 2, "and they open no group");
  // No items at all: nothing.
  const CarbonBreakdown none = EmbodiedCarbon(Db(), "global", {});
  d8test::Check(none.total == 0 && none.byStage.empty() && none.missing.empty(), "no items, no carbon");
}

D8_EXTRA_TEST(Sq25R1FactorLookupPrefersAUserEntryOfTheRegionThenAUserGlobalOneThenTheBuiltInOnes) {
  // One material x with A1A3 values: built-in global 10, built-in region R 20, user global 30, user region R 40, and a user entry of another region Q 99 (never used for R).
  const EmissionFactor bg = Fac("x", "global", {{"A1A3", 10}}), br = Fac("x", "R", {{"A1A3", 20}}), ug = Fac("x", "global", {{"A1A3", 30}}, true), ur = Fac("x", "R", {{"A1A3", 40}}, true), uq = Fac("x", "Q", {{"A1A3", 99}}, true), bq = Fac("x", "Q", {{"A1A3", 98}});
  FactorDb all;
  for (const auto& f : {bg, br, ug, ur, uq, bq}) all.Add(f);
  d8test::Check(Pick(all, "x", "R") == 40, "a user entry of the region beats everything");
  FactorDb rev;
  for (const auto& f : {bq, uq, ur, ug, br, bg}) rev.Add(f);
  d8test::Check(Pick(rev, "x", "R") == 40, "whatever the order the entries were added in");
  FactorDb no_ur;
  for (const auto& f : {br, ug, bg, uq}) no_ur.Add(f);
  d8test::Check(Pick(no_ur, "x", "R") == 30, "without a user entry of the region, the user global entry beats the built-in entry of the region");
  FactorDb no_ur2;
  for (const auto& f : {ug, br, bg, uq}) no_ur2.Add(f);
  d8test::Check(Pick(no_ur2, "x", "R") == 30, "the same with the user global entry first");
  FactorDb builtin;
  for (const auto& f : {bg, br, uq}) builtin.Add(f);
  d8test::Check(Pick(builtin, "x", "R") == 20, "with only built-in entries, the one of the region beats the global one");
  FactorDb builtin2;
  for (const auto& f : {br, bg, uq}) builtin2.Add(f);
  d8test::Check(Pick(builtin2, "x", "R") == 20, "in either order");
  FactorDb only_global;
  for (const auto& f : {uq, bg}) only_global.Add(f);
  d8test::Check(Pick(only_global, "x", "R") == 10, "a user entry of another region is not used: the global built-in entry is");
  FactorDb two_users;
  for (const auto& f : {ug, ur}) two_users.Add(f);
  d8test::Check(Pick(two_users, "x", "R") == 40, "user global first, then user region: the region one wins");
  FactorDb two_users2;
  for (const auto& f : {ur, ug}) two_users2.Add(f);
  d8test::Check(Pick(two_users2, "x", "R") == 40, "user region first, then user global: the region one stays");
  FactorDb other;
  for (const auto& f : {uq, bq}) other.Add(f);
  d8test::Check(Pick(other, "x", "R") == -1 && Pick(other, "y", "Q") == -1, "no entry for the region or for a global one, or no such material: no factor");
  FactorDb mixed;
  for (const auto& f : {bg, ur, br}) mixed.Add(f);
  d8test::Check(Pick(mixed, "x", "R") == 40 && Pick(mixed, "x", "Q") == 10, "the user entry of the region applies to its own region only; another region falls back to the global entry");
}

D8_EXTRA_TEST(Sq25R1OperationalCarbonFollowsTheGridSeriesLinearlyAndHoldsItsEnds) {
  GridFactors g;
  g.SetRegion("R", {{2040, 0.1}, {2020, 0.4}, {2030, 0.2}});   // given out of order
  d8test::Check(Near(g.Factor("R", 2020), 0.4, 1e-12) && Near(g.Factor("R", 2030), 0.2, 1e-12) && Near(g.Factor("R", 2040), 0.1, 1e-12), "the factor at a point of the series is the point's value");
  d8test::Check(Near(g.Factor("R", 2025), 0.3, 1e-12) && Near(g.Factor("R", 2035), 0.15, 1e-12) && Near(g.Factor("R", 2022), 0.36, 1e-12) && Near(g.Factor("R", 2031), 0.19, 1e-12), "between points it is linear: 2025 -> 0.3, 2035 -> 0.15, 2022 -> 0.36, 2031 -> 0.19");
  d8test::Check(Near(g.Factor("R", 1990), 0.4, 1e-12) && Near(g.Factor("R", 2019), 0.4, 1e-12) && Near(g.Factor("R", 2041), 0.1, 1e-12) && Near(g.Factor("R", 2100), 0.1, 1e-12), "before the first point and after the last it is held at the end values");
  d8test::Check(g.Factor("Q", 2025) == 0 && !g.Has("Q") && g.Has("R"), "a region without a series has factor 0");
  // Five years of 1000 kWh from 2022: 0.36 + 0.34 + 0.32 + 0.30 + 0.28 = 1.60 -> 1600 kgCO2e; from 2038: (0.12 + 0.11 + 0.10 + 0.10) = 0.43 per 1000 kWh for four years -> 430.
  d8test::Check(Near(OperationalCarbon(g, "R", 1000, 2022, 5), 1600, 1e-9), "1000 kWh a year for 2022..2026: 0.36 + 0.34 + 0.32 + 0.30 + 0.28 = 1.6 -> 1600");
  d8test::Check(Near(OperationalCarbon(g, "R", 1000, 2038, 4), 430, 1e-9), "1000 kWh a year for 2038..2041: 0.12 + 0.11 + 0.10 + 0.10 -> 430");
  d8test::Check(OperationalCarbon(g, "R", 1000, 2022, 0) == 0 && OperationalCarbon(g, "Q", 1000, 2022, 5) == 0, "no years or no region: 0");
  GridFactors one;
  one.SetRegion("S", {{2030, 0.25}});
  d8test::Check(Near(one.Factor("S", 2000), 0.25, 1e-12) && Near(one.Factor("S", 2030), 0.25, 1e-12) && Near(one.Factor("S", 2090), 0.25, 1e-12), "a single point holds everywhere");
}

D8_EXTRA_TEST(Sq25R1WholeLifePerAreaValuesDivideByAnyPositiveFloorAreaAndAreZeroOtherwise) {
  // Per area is value / area for every area above 0, also below 1 square metre: 1000 kg and 500 kg on 0.5 m2 are 2000 and 1000 kg per m2 (3000 together); on 1 m2 they
  // are 1000 and 500; on 4 m2 250 and 125 (375 together). An area of 0 gives 0 and not a division by zero.
  const WholeLife h = WholeLifeCarbon(1000, 500, 0.5), one = WholeLifeCarbon(1000, 500, 1), four = WholeLifeCarbon(1000, 500, 4), zero = WholeLifeCarbon(1000, 500, 0);
  d8test::Check(Near(h.embodiedPerM2, 2000, 1e-9) && Near(h.operationalPerM2, 1000, 1e-9) && Near(h.totalPerM2, 3000, 1e-9) && Near(h.total, 1500, 1e-12), "0.5 m2: 2000, 1000 and 3000 kg per m2");
  d8test::Check(Near(one.embodiedPerM2, 1000, 1e-9) && Near(one.operationalPerM2, 500, 1e-9) && Near(one.totalPerM2, 1500, 1e-9), "1 m2: 1000, 500 and 1500 kg per m2");
  d8test::Check(Near(four.embodiedPerM2, 250, 1e-9) && Near(four.operationalPerM2, 125, 1e-9) && Near(four.totalPerM2, 375, 1e-9), "4 m2: 250, 125 and 375 kg per m2");
  d8test::Check(zero.embodiedPerM2 == 0 && zero.operationalPerM2 == 0 && zero.totalPerM2 == 0 && Near(zero.embodied, 1000, 0) && Near(zero.operational, 500, 0) && Near(zero.total, 1500, 0), "0 m2: the per-area values are 0, the totals stay 1000, 500, 1500");
  // The totals do not depend on the area; a credit (negative embodied) is carried through: -300 + 800 = 500, per 2 m2 -150, 400 and 250.
  const WholeLife c = WholeLifeCarbon(-300, 800, 2);
  d8test::Check(Near(c.total, 500, 1e-12) && Near(c.embodiedPerM2, -150, 1e-12) && Near(c.operationalPerM2, 400, 1e-12) && Near(c.totalPerM2, 250, 1e-12), "a negative embodied value is carried: total 500, per m2 -150, 400, 250");
}

D8_EXTRA_TEST(Sq25R1WholeLifeFiguresHoldToOneNanoKilogram) {
  // The row states the whole-life figures to an absolute error of 1e-9: embodied 297664 (the items above), operational 117500 (100000 kWh a year for 2026..2035 at a grid
  // factor falling linearly from 0.20 in 2025 to 0.05 in 2035: the ten factors 0.185, 0.17, ..., 0.05 add up to 1.175), total 415164, and on 2500 m2: 119.0656, 47 and 166.0656.
  GridFactors g;
  g.SetRegion("UK", {{2025, 0.20}, {2035, 0.05}});
  const CarbonBreakdown e = EmbodiedCarbon(Db(), "global", Items());
  const double op = OperationalCarbon(g, "UK", 100000, 2026, 10);
  const WholeLife w = WholeLifeCarbon(e.total, op, 2500);
  d8test::Check(Near(w.embodied, 297664, 1e-9) && Near(w.operational, 117500, 1e-9) && Near(w.total, 415164, 1e-9), "embodied 297664, operational 117500 and total 415164 to 1e-9");
  d8test::Check(Near(w.embodiedPerM2, 119.0656, 1e-9) && Near(w.operationalPerM2, 47.0, 1e-9) && Near(w.totalPerM2, 166.0656, 1e-9), "per m2: 119.0656, 47 and 166.0656 to 1e-9");
  d8test::Check(Near(e.total, 297664, 1e-9) && Near(op, 117500, 1e-9), "the pieces: the breakdown total 297664 and the operational sum 117500 to 1e-9");
}
