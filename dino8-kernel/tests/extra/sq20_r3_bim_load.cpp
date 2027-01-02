// SQ20 r3 test repair (row D8-ARCHICAD-STRUCT-0015, load cases in load groups with action, load and duration types, and load combinations).
//
// The XML exchange test only builds valid managers. These checks pin the rules that decide what is a load case or combination at all, one refusal at a time, each with ONE thing
// wrong and everything else valid so that the refusal is the work of that rule:
//  - a case needs an existing group, a non-empty name that is new in the whole project (not only in its group), an action in {permanent, variable, accidental, seismic}, a load type in
//    {selfweight, imposed, snow, wind, thermal, other} and a duration in {permanent, long, medium, short, instantaneous};
//  - a group needs a non-empty new name, a type in {permanent, variable, accidental} and a relation in {standard, exclusive, together};
//  - a combination needs a non-empty name that is new, at least one factor, only existing cases, each case once and finite factors.
// Counts after each refusal are compared with the number of things that were valid (EN 1990 action classes, EN 1991 load types, EN 1995 duration classes are the source of the lists).
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq20R3LoadManagerRefusesWhatIsNotAValidGroupCaseOrCombination) {
  using namespace dino8::kernel::bim8;
  LoadManager m;
  d8test::Check(!m.AddGroup("", "permanent", "standard") && !m.AddGroup("G0", "seismic", "standard") && !m.AddGroup("G0", "permanent", "sequential") && m.Groups().empty(), "load groups: an empty name, a type outside the list and a relation outside the list are each refused");
  d8test::Check(m.AddGroup("Dead", "permanent", "standard") && !m.AddGroup("Dead", "variable", "exclusive") && m.AddGroup("Live", "variable", "exclusive") && m.AddGroup("Fire", "accidental", "together") && m.Groups().size() == 3,
                "load groups: three groups with the three types and relations; a second group named Dead is refused");
  const LoadCase ok = {"G1", "permanent", "selfweight", "permanent"};
  d8test::Check(!m.AddCase("Nowhere", ok), "load cases: a case for a group that does not exist is refused");
  d8test::Check(!m.AddCase("Dead", {"", "permanent", "selfweight", "permanent"}), "load cases: a case with an empty name is refused");
  d8test::Check(!m.AddCase("Dead", {"G1", "dynamic", "selfweight", "permanent"}), "load cases: an action type outside the list is refused");
  d8test::Check(!m.AddCase("Dead", {"G1", "permanent", "ice", "permanent"}), "load cases: a load type outside the list is refused");
  d8test::Check(!m.AddCase("Dead", {"G1", "permanent", "selfweight", "forever"}), "load cases: a duration outside the list is refused");
  d8test::Check(m.AddCase("Dead", ok) && m.Groups()[0].cases.size() == 1, "load cases: the valid case G1 is accepted into Dead");
  d8test::Check(!m.AddCase("Live", ok) && !m.AddCase("Dead", ok) && m.Groups()[1].cases.empty(), "load cases: the name G1 is taken for the whole project, in another group or in the same one");
  int accepted = 0;
  const char* actions[4] = {"permanent", "variable", "accidental", "seismic"};
  const char* loads[6] = {"selfweight", "imposed", "snow", "wind", "thermal", "other"};
  const char* durations[5] = {"permanent", "long", "medium", "short", "instantaneous"};
  for (const char* a : actions) accepted += m.AddCase("Live", {std::string("A-") + a, a, "imposed", "medium"}) ? 1 : 0;
  for (const char* l : loads) accepted += m.AddCase("Live", {std::string("L-") + l, "variable", l, "medium"}) ? 1 : 0;
  for (const char* d : durations) accepted += m.AddCase("Live", {std::string("D-") + d, "variable", "imposed", d}) ? 1 : 0;
  d8test::Check(accepted == 15 && m.Groups()[1].cases.size() == 15, "load cases: all 4 action types, 6 load types and 5 durations are accepted (15 cases)");
  d8test::Check(!m.AddCombination({"", {{"G1", 1.35}}}) && !m.AddCombination({"ULS", {}}) && m.Combinations().empty(), "combinations: an empty name, and no factor, are each refused");
  d8test::Check(!m.AddCombination({"ULS", {{"Missing", 1.0}}}) && !m.AddCombination({"ULS", {{"G1", 1.35}, {"A-variable", 1.5}, {"Missing", 1.0}}}) && m.Combinations().empty(), "combinations: a case that does not exist is refused, also behind valid ones");
  d8test::Check(!m.AddCombination({"ULS", {{"G1", 1.35}, {"G1", 1.0}}}) && m.Combinations().empty(), "combinations: the same case twice is refused");
  d8test::Check(!m.AddCombination({"ULS", {{"G1", std::numeric_limits<double>::quiet_NaN()}}}) && !m.AddCombination({"ULS", {{"G1", std::numeric_limits<double>::infinity()}}}) && m.Combinations().empty(), "combinations: a NaN or infinite factor is refused");
  d8test::Check(m.AddCombination({"ULS", {{"G1", 1.35}, {"A-variable", 1.5}}}) && !m.AddCombination({"ULS", {{"G1", 1.0}}}) && m.AddCombination({"SLS", {{"G1", 1.0}}}) && m.Combinations().size() == 2, "combinations: ULS and SLS are accepted, a second ULS is refused");
  LoadManager back;
  d8test::Check(back.ImportXml(m.ExportXml()) && back.Groups().size() == 3 && back.Groups()[1].cases.size() == 15 && back.Combinations().size() == 2 && back.ExportXml() == m.ExportXml(), "load xml: the manager with 3 groups, 16 cases and 2 combinations survives export and import");
}
