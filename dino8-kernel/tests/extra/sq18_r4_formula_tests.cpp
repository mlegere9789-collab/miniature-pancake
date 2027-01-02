// SQ18 r4 test repair: formula engine (D8-REVIT-PARAM-0015, CSV lookup by key columns with fallback).
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/sq15_bim_formula.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;
}  // namespace

// D8-REVIT-PARAM-0015: size_lookup(table, column, fallback, key...) names the table and the result column by text. A number in either place is not a name: the formula is refused
// (nothing is looked up and the fallback is not returned). With both names given as text the same call finds the row: size 20 weighs 0.75 in the table below.
D8_EXTRA_TEST(Sq18R4SizeLookupNeedsTextNamesForTableAndColumn) {
  LookupTable t;
  std::string err;
  d8test::Check(LookupTable::ParseCsv("Size,Weight\n15,0.5\n20,0.75\n", t, err), "lookup names: the table parses");
  Tables tables;
  tables["pipes"] = t;
  const std::map<std::string, Value> none;
  const auto refused = [&](const std::string& f) { return !Evaluate(f, none, &tables).ok; };
  const EvalResult good = Evaluate("size_lookup(\"pipes\", \"Weight\", -1, 20)", none, &tables);
  d8test::Check(good.ok && good.value.kind == Value::Kind::Number && std::fabs(good.value.num - 0.75) < 1e-12, "lookup names: text names find the weight 0.75 of size 20");
  d8test::Check(refused("size_lookup(\"pipes\", 7, -1, 20)"), "lookup names: a number as the column name is refused");
  d8test::Check(refused("size_lookup(7, \"Weight\", -1, 20)"), "lookup names: a number as the table name is refused");
  d8test::Check(refused("size_lookup(7, 8, -1, 20)"), "lookup names: numbers for both names are refused");
}
