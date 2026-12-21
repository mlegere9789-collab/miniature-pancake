// SQ20 r4 test repair: formula engine (D8-REVIT-PARAM-0015, CSV lookup by key columns with fallback). The lookup result is a value like any other, so it must take part in the operators
// of the language; the expected numbers below are worked out by hand from the table and from arithmetic, trigonometry and the dimension rules written in sq15_bim_formula.h.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/sq15_bim_formula.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
}  // namespace

// D8-REVIT-PARAM-0015. Table pipes: Size,Weight with rows 15,0.5 / 20,0.75 / 25,1.25. A looked-up weight is an ordinary number: 0.75 * 4 - 1 + 6 / 2 = 3 - 1 + 3 = 5; 0.5 + 1.25 - 0.25 = 1.5;
// 1.25 / 0.5 * 2 = 5; -(weight of 15) = -0.5. A comparison of a looked-up weight is a boolean: 0.75 > 0.5 is true, 0.5 > 0.6 is false, the fallback -1 < 0 is true. The fallback is an
// ordinary number too: sin(pi/6) = 0.5, cos(0) = 1, tan(pi/4) = 1 when the key is not found and the fallback is the argument. With a length factor the product has the Length dimension:
// 0.75 * 2 m = 1.5 m and the weight times 1 m times 1 m is the area 0.75 m2.
D8_EXTRA_TEST(Sq20R4LookupResultsTakePartInOperatorsAndFunctions) {
  LookupTable t;
  std::string err;
  d8test::Check(LookupTable::ParseCsv("Size,Weight\n15,0.5\n20,0.75\n25,1.25\n", t, err), "lookup operators: the table parses");
  Tables tables;
  tables["pipes"] = t;
  const std::map<std::string, Value> none;
  const auto num = [&](const std::string& f) {
    const EvalResult r = Evaluate(f, none, &tables);
    return r.ok && r.value.kind == Value::Kind::Number ? r.value.num : -9999.0;
  };
  const std::string w20 = "size_lookup(\"pipes\", \"Weight\", -1, 20)", w15 = "size_lookup(\"pipes\", \"Weight\", -1, 15)", w25 = "size_lookup(\"pipes\", \"Weight\", -1, 25)";
  d8test::Check(Near(num(w20 + " * 4 - 1 + 6 / 2"), 5.0), "lookup operators: 0.75 * 4 - 1 + 6 / 2 = 5");
  d8test::Check(Near(num(w15 + " + " + w25 + " - 0.25"), 1.5), "lookup operators: 0.5 + 1.25 - 0.25 = 1.5");
  d8test::Check(Near(num(w25 + " / " + w15 + " * 2"), 5.0), "lookup operators: 1.25 / 0.5 * 2 = 5");
  d8test::Check(Near(num("-" + w15), -0.5), "lookup operators: the weight of size 15 negated is -0.5");
  const auto flag = [&](const std::string& f, bool& value) {
    const EvalResult r = Evaluate(f, none, &tables);
    value = r.value.flag;
    return r.ok && r.value.kind == Value::Kind::Bool;
  };
  bool v = false;
  d8test::Check(flag(w20 + " > 0.5", v) && v, "lookup comparison: 0.75 > 0.5 is the boolean true");
  d8test::Check(flag(w15 + " > 0.6", v) && !v, "lookup comparison: 0.5 > 0.6 is the boolean false");
  d8test::Check(flag("size_lookup(\"pipes\", \"Weight\", -1, 99) < 0", v) && v, "lookup comparison: the fallback -1 < 0 is true");
  d8test::Check(Near(num("sin(size_lookup(\"pipes\", \"Weight\", pi / 6, 99))"), 0.5) && Near(num("cos(size_lookup(\"pipes\", \"Weight\", 0, 99))"), 1.0) && Near(num("tan(size_lookup(\"pipes\", \"Weight\", pi / 4, 99))"), 1.0),
                "lookup fallback as an argument: sin(pi/6) = 0.5, cos(0) = 1, tan(pi/4) = 1");
  const EvalResult len = Evaluate(w20 + " * 2m", none, &tables);
  d8test::Check(len.ok && len.value.dim == Dim::Length && Near(len.value.num, 1.5), "lookup times a length: 0.75 * 2 m = 1.5 m (Length)");
  const EvalResult area = Evaluate(w20 + " * 1m * 1m", none, &tables);
  d8test::Check(area.ok && area.value.dim == Dim::Area && Near(area.value.num, 0.75), "lookup times two lengths: 0.75 m2 (Area)");
}
