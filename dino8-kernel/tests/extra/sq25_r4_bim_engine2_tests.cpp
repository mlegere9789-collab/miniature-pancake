// SQ25 r4 test-repair squad, second part of the schedule engine tests (include/dino8/kernel/bimdoc_calc.h; see sq25_r4_bim_engine_tests.cpp): the test of one condition against a record
// (every operator, numbers against texts, a field that is not there), the criteria rows with parentheses and AND / OR, every field of a material take-off record, and the delimited export.
// Expected values are worked out by hand in the comments, never taken from a run of the code.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/bimdoc_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bimdoc;

Condition C25(const char* field, Op op, Value v = Value()) { Condition c; c.field = field; c.op = op; c.value = v; return c; }
}  // namespace

// One condition against one record. Oracle: the comment above Test: all comparisons are case-sensitive; a comparison with an undefined field is false, except Ne, NotContains and ClassIsNot (true)
// and HasNoValue. Record: n = 5 (a number), s = "Concrete wall", e = "" (an empty text, which is a value), c = "Walls/Exterior/Brick", p = "Walls", t = "10" (a text that looks like a number); no field "u".
// Numbers compare as numbers when both sides are numbers (5 < 10, 5 <= 5, 5 > 4, 5 >= 6 false); otherwise the shortest text forms compare as texts by byte value: the text "10" is before the text "9"
// ("1" < "9") although the number 10 is above 9, so t < "9" is true and t > 9 (a number 9, as the text "9") is false; a number equals a text of the same digits (5 = "5").
// Contains / BeginsWith / EndsWith work on the text forms: "Concrete wall" contains "wall" and "Concrete", begins with "Conc" and not with "conc", ends with "wall" and not with "Wall"; the empty text is
// contained in, begins and ends every value; a text longer than the value is none of the three. ClassUnder: strictly below the path: "Walls/Exterior/Brick" is under "Walls" and under "Walls/Exterior"
// and not under "Walls/Exterior/Brick" or "Wall", "Walls" is not under "Walls". ClassIs / ClassIsNot compare the whole text.
D8_EXTRA_TEST(Sq25R4EveryConditionOperatorTestsTheValueTheWayItIsDefined) {
  Record r;
  r["n"] = Value::Of(5.0); r["s"] = Value::Of("Concrete wall"); r["e"] = Value::Of(""); r["c"] = Value::Of("Walls/Exterior/Brick"); r["p"] = Value::Of("Walls"); r["t"] = Value::Of("10");
  r["n@global"] = Value::Of("G1");
  const Value N5 = Value::Of(5.0), N4 = Value::Of(4.0), N6 = Value::Of(6.0), N10 = Value::Of(10.0), N9 = Value::Of(9.0);
  struct T { Condition c; bool want; const char* what; };
  const T cases[] = {
      {C25("n", Op::Eq, N5), true, "n = 5"}, {C25("n", Op::Eq, N4), false, "n = 4"}, {C25("n", Op::Ne, N4), true, "n <> 4"}, {C25("n", Op::Ne, N5), false, "n <> 5"},
      {C25("n", Op::Gt, N4), true, "n > 4"}, {C25("n", Op::Gt, N5), false, "n > 5"}, {C25("n", Op::Ge, N5), true, "n >= 5"}, {C25("n", Op::Ge, N6), false, "n >= 6"},
      {C25("n", Op::Lt, N6), true, "n < 6"}, {C25("n", Op::Lt, N5), false, "n < 5"}, {C25("n", Op::Le, N5), true, "n <= 5"}, {C25("n", Op::Le, N4), false, "n <= 4"},
      {C25("n", Op::Lt, N10), true, "5 < 10 as numbers"}, {C25("n", Op::Lt, Value::Of("10")), false, "5 < the text 10 as texts (\"5\" is after \"10\")"}, {C25("n", Op::Gt, Value::Of("10")), true, "5 > the text 10 as texts"},
      {C25("n", Op::Eq, Value::Of("5")), true, "5 = the text 5"}, {C25("n", Op::Ne, Value::Of("5")), false, "5 <> the text 5"}, {C25("t", Op::Eq, N10), true, "the text 10 = 10"},
      {C25("t", Op::Lt, N9), true, "the text 10 < 9 as texts"}, {C25("t", Op::Gt, N9), false, "the text 10 > 9 as texts"}, {C25("t", Op::Ge, N10), true, "the text 10 >= 10"}, {C25("t", Op::Le, N10), true, "the text 10 <= 10"},
      {C25("s", Op::Eq, Value::Of("Concrete wall")), true, "s = same"}, {C25("s", Op::Eq, Value::Of("concrete wall")), false, "case-sensitive"}, {C25("s", Op::Lt, Value::Of("Concrete wallx")), true, "a prefix is below"}, {C25("s", Op::Gt, Value::Of("Concrete")), true, "longer above its prefix"},
      {C25("s", Op::Lt, Value::Of("a")), true, "upper case before lower case"}, {C25("s", Op::Ge, Value::Of("Concrete wall")), true, "text >= equal"}, {C25("s", Op::Le, Value::Of("Concrete wall")), true, "text <= equal"}, {C25("s", Op::Gt, Value::Of("Concrete wall")), false, "text > equal"},
      {C25("s", Op::Contains, Value::Of("wall")), true, "contains wall"}, {C25("s", Op::Contains, Value::Of("Concrete")), true, "contains Concrete"}, {C25("s", Op::Contains, Value::Of("Wall")), false, "contains is case-sensitive"}, {C25("s", Op::Contains, Value::Of("")), true, "contains the empty text"},
      {C25("s", Op::NotContains, Value::Of("wall")), false, "not contains wall"}, {C25("s", Op::NotContains, Value::Of("beam")), true, "not contains beam"}, {C25("n", Op::Contains, Value::Of("5")), true, "5 contains the text 5"},
      {C25("s", Op::BeginsWith, Value::Of("Conc")), true, "begins Conc"}, {C25("s", Op::BeginsWith, Value::Of("conc")), false, "begins is case-sensitive"}, {C25("s", Op::BeginsWith, Value::Of("")), true, "begins with the empty text"},
      {C25("s", Op::BeginsWith, Value::Of("Concrete wall and more")), false, "begins with a longer text"}, {C25("s", Op::BeginsWith, Value::Of("wall")), false, "wall is not the beginning"},
      {C25("s", Op::EndsWith, Value::Of("wall")), true, "ends wall"}, {C25("s", Op::EndsWith, Value::Of("Wall")), false, "ends is case-sensitive"}, {C25("s", Op::EndsWith, Value::Of("")), true, "ends with the empty text"},
      {C25("s", Op::EndsWith, Value::Of("A Concrete wall")), false, "ends with a longer text"}, {C25("s", Op::EndsWith, Value::Of("Conc")), false, "Conc is not the end"}, {C25("s", Op::EndsWith, Value::Of("Concrete wall")), true, "ends with itself"},
      {C25("n", Op::HasValue), true, "n has a value"}, {C25("e", Op::HasValue), true, "an empty text is a value"}, {C25("u", Op::HasValue), false, "u has no value (not there)"}, {C25("n", Op::HasNoValue), false, "n has none"}, {C25("u", Op::HasNoValue), true, "u has none"},
      {C25("c", Op::ClassIs, Value::Of("Walls/Exterior/Brick")), true, "class is"}, {C25("c", Op::ClassIs, Value::Of("Walls")), false, "class is not a prefix"}, {C25("c", Op::ClassIsNot, Value::Of("Walls")), true, "class is not"}, {C25("c", Op::ClassIsNot, Value::Of("Walls/Exterior/Brick")), false, "class is not itself"},
      {C25("c", Op::ClassUnder, Value::Of("Walls")), true, "under Walls"}, {C25("c", Op::ClassUnder, Value::Of("Walls/Exterior")), true, "under Walls/Exterior"}, {C25("c", Op::ClassUnder, Value::Of("Walls/Exterior/Brick")), false, "not under itself"},
      {C25("c", Op::ClassUnder, Value::Of("Wall")), false, "not under Wall (a path part is whole)"}, {C25("p", Op::ClassUnder, Value::Of("Walls")), false, "Walls is not under Walls"}, {C25("p", Op::ClassUnder, Value::Of("Wal")), false, "not under a part"},
      {C25("n", Op::AssocGlobal, Value::Of("G1")), true, "tied to G1"}, {C25("n", Op::AssocGlobal, Value::Of("G2")), false, "not tied to G2"}, {C25("n", Op::NotAssocGlobal, Value::Of("G1")), false, "not-tied G1 false"}, {C25("n", Op::NotAssocGlobal, Value::Of("G2")), true, "not-tied G2"},
      {C25("s", Op::AssocGlobal, Value::Of("G1")), false, "no global on s"}, {C25("s", Op::NotAssocGlobal, Value::Of("G1")), true, "s is not tied"},
      // a field that is not in the record: false except Ne, NotContains, ClassIsNot
      {C25("u", Op::Eq, N5), false, "u = 5"}, {C25("u", Op::Ne, N5), true, "u <> 5"}, {C25("u", Op::Gt, N5), false, "u > 5"}, {C25("u", Op::Ge, N5), false, "u >= 5"}, {C25("u", Op::Lt, N5), false, "u < 5"}, {C25("u", Op::Le, N5), false, "u <= 5"},
      {C25("u", Op::Contains, Value::Of("")), false, "u contains"}, {C25("u", Op::NotContains, Value::Of("x")), true, "u not contains"}, {C25("u", Op::BeginsWith, Value::Of("")), false, "u begins"}, {C25("u", Op::EndsWith, Value::Of("")), false, "u ends"},
      {C25("u", Op::ClassIs, Value::Of("x")), false, "u class is"}, {C25("u", Op::ClassIsNot, Value::Of("x")), true, "u class is not"}, {C25("u", Op::ClassUnder, Value::Of("x")), false, "u under"},
  };
  for (const T& t : cases) d8test::Check(Test(t.c, r) == t.want, (std::string("condition: ") + t.what).c_str());
}

// Criteria rows. Oracle: boolean algebra with AND binding tighter than OR and parentheses as written (the header comment says so). Records x = 1, 2, 3, 4. Rows "x > 1 AND x < 4" keep x = 2, 3 (indexes 1, 2);
// "x = 1 OR x > 2 AND x < 4" is x = 1 OR (x > 2 AND x < 4): x = 1 and x = 3 (indexes 0, 2); "x = 4 OR x > 2 AND x < 4": x = 4 and x = 3 (2, 3), while "(x = 4 OR x > 2) AND x < 4" is x = 3 only (2);
// "x = 1 OR x = 2 OR x = 3" gives 0, 1, 2; "NOT-like" nesting ((x = 1 OR x = 2) AND (x = 2 OR x = 3)) is x = 2 (1). No rows keep everything. A bracket opened and not closed, or closed and not opened, or
// closed before it is opened (a close at the first row) makes the whole list invalid: no match, valid false and the warning "invalid criteria: unbalanced parentheses".
D8_EXTRA_TEST(Sq25R4CriteriaRowsCombineWithAndBeforeOrAndHonourBrackets) {
  std::vector<Record> recs;
  for (int x = 1; x <= 4; ++x) { Record r; r["x"] = Value::Of(static_cast<double>(x)); recs.push_back(r); }
  auto row = [](Op op, double v, int open, int close, bool orPrev) { CriterionRow c; c.cond = C25("x", op, Value::Of(v)); c.open = open; c.close = close; c.orWithPrevious = orPrev; return c; };
  auto idx = [&](const std::vector<CriterionRow>& rows) {
    const CriteriaResult res = FilterByCriteria(rows, recs);
    std::string s = res.valid ? "" : "!";
    for (size_t i : res.matches) s += std::to_string(i);
    return s;
  };
  d8test::Check(idx({}) == "0123", "criteria: no rows keep every record");
  d8test::Check(idx({row(Op::Gt, 1, 0, 0, false), row(Op::Lt, 4, 0, 0, false)}) == "12", "criteria: x > 1 AND x < 4");
  d8test::Check(idx({row(Op::Eq, 1, 0, 0, false), row(Op::Gt, 2, 0, 0, true), row(Op::Lt, 4, 0, 0, false)}) == "02", "criteria: x = 1 OR x > 2 AND x < 4 binds AND first");
  d8test::Check(idx({row(Op::Eq, 4, 0, 0, false), row(Op::Gt, 2, 0, 0, true), row(Op::Lt, 4, 0, 0, false)}) == "23", "criteria: x = 4 OR x > 2 AND x < 4");
  d8test::Check(idx({row(Op::Eq, 4, 1, 0, false), row(Op::Gt, 2, 0, 1, true), row(Op::Lt, 4, 0, 0, false)}) == "2", "criteria: (x = 4 OR x > 2) AND x < 4");
  d8test::Check(idx({row(Op::Eq, 1, 0, 0, false), row(Op::Eq, 2, 0, 0, true), row(Op::Eq, 3, 0, 0, true)}) == "012", "criteria: three ORs");
  d8test::Check(idx({row(Op::Eq, 1, 2, 0, false), row(Op::Eq, 2, 0, 1, true), row(Op::Eq, 2, 1, 0, false), row(Op::Eq, 3, 0, 2, true)}) == "1", "criteria: ((x = 1 OR x = 2) AND (x = 2 OR x = 3))");
  d8test::Check(idx({row(Op::Gt, 0, 0, 0, true)}) == "0123", "criteria: the join of the first row is ignored");
  d8test::Check(idx({row(Op::Eq, 1, 1, 0, false)}) == "!" && idx({row(Op::Eq, 1, 0, 1, false)}) == "!" && idx({row(Op::Eq, 1, 1, 0, false), row(Op::Eq, 2, 0, 2, true)}) == "!" && idx({row(Op::Eq, 1, 0, 1, false), row(Op::Eq, 2, 1, 0, true)}) == "!", "criteria: unbalanced brackets make the list invalid");
  const CriteriaResult bad = FilterByCriteria({row(Op::Eq, 1, 1, 0, false)}, recs);
  d8test::Check(!bad.valid && bad.matches.empty() && bad.warning == "invalid criteria: unbalanced parentheses", "criteria: the warning of an invalid list");
  const CriteriaResult good = FilterByCriteria({row(Op::Gt, 1, 0, 0, false)}, recs);
  d8test::Check(good.valid && good.warning.empty() && good.matches.size() == 3, "criteria: a valid list has no warning");
}

// Material take-off records. Oracle: arithmetic. Wall W of category Wall: face 20 m2, openings 4 m2 -> area 16; one layer of Concrete 0.2 m: volume 3.2 m3, density 2400 -> mass 7680 kg, cost 150 per
// m3 -> 480, carbon 0.15 per kg -> 1152, energy 1.1 per kg -> 8448. Every field of the record: Element "W", Category "Wall", Material "Concrete", Area 16, Thickness 0.2, Volume 3.2, Cost 480, Mass 7680,
// EmbodiedCarbon 1152, EmbodiedEnergy 8448. A material that is not in the list leaves cost, mass and indicators undefined; a material with a duplicate name uses the last entry of the list.
D8_EXTRA_TEST(Sq25R4TakeoffRecordsHoldEveryFieldOfTheLayer) {
  std::vector<MaterialDef> mats(1);
  mats[0].name = "Concrete"; mats[0].density = 2400; mats[0].costPerM3 = 150; mats[0].hasCarbon = true; mats[0].carbonPerKg = 0.15; mats[0].hasEnergy = true; mats[0].energyPerKg = 1.1;
  LayeredElement w; w.id = "W"; w.category = "Wall"; w.faceArea = 20; w.openingArea = 4; w.layers = {{"Concrete", 0.2}, {"Mystery", 0.1}};
  const std::vector<Record> recs = TakeoffRecords({w}, mats);
  auto num = [](const Record& r, const char* k, double want) { const Value v = Get(r, k); return v.kind == Value::Num && std::abs(v.n - want) <= 1e-9 * (1.0 + std::abs(want)); };
  auto txt = [](const Record& r, const char* k, const char* want) { const Value v = Get(r, k); return v.kind == Value::Str && v.s == want; };
  d8test::Check(recs.size() == 2, "take-off: one record per layer");
  if (recs.size() != 2) return;
  d8test::Check(txt(recs[0], "Element", "W") && txt(recs[0], "Category", "Wall") && txt(recs[0], "Material", "Concrete"), "take-off: element, category and material");
  d8test::Check(num(recs[0], "Area", 16) && num(recs[0], "Thickness", 0.2) && num(recs[0], "Volume", 3.2) && num(recs[0], "Cost", 480) && num(recs[0], "Mass", 7680) && num(recs[0], "EmbodiedCarbon", 1152) && num(recs[0], "EmbodiedEnergy", 8448), "take-off: area, thickness, volume, cost, mass, carbon and energy");
  d8test::Check(txt(recs[1], "Element", "W") && txt(recs[1], "Material", "Mystery") && num(recs[1], "Area", 16) && num(recs[1], "Thickness", 0.1) && num(recs[1], "Volume", 1.6) && !Get(recs[1], "Cost").Defined() && !Get(recs[1], "Mass").Defined() && !Get(recs[1], "EmbodiedCarbon").Defined(), "take-off: a material that is not listed has no cost, mass or indicator");
  MaterialDef dup = mats[0]; dup.density = 1000; dup.costPerM3 = 10;
  const std::vector<Record> d2 = TakeoffRecords({w}, {mats[0], dup});
  d8test::Check(d2.size() == 2 && num(d2[0], "Mass", 3200) && num(d2[0], "Cost", 32), "take-off: with a duplicate name the last entry of the list is used");
}

// Delimited export. Oracle: the options of ExportOptions: the first line holds the headings of the visible fields (when asked), each data row one line with the cells joined by the delimiter and each cell wrapped
// in the qualifier with a qualifier inside doubled; a grand total row has its label in the first cell when that is empty; group header, footer and blank rows appear only when group rows are asked: a header has its label in
// the first cell, a footer its cells and "label: count" in the first cell when that is empty, a blank row is empty cells. Records (Zone, Area): (A,2) (A,3) (B,4) with the area total in the footers; the text with a quote "5"
// is written as """5""" (the quote doubled and wrapped). No qualifier (0) writes the text as it is; a delimiter of a comma.
D8_EXTRA_TEST(Sq25R4DelimitedExportFollowsTheOptions) {
  std::vector<Record> recs;
  { Record r; r["Zone"] = Value::Of("A"); r["Area"] = Value::Of(2.0); recs.push_back(r); }
  { Record r; r["Zone"] = Value::Of("A"); r["Area"] = Value::Of(3.0); recs.push_back(r); }
  { Record r; r["Zone"] = Value::Of("B"); r["Area"] = Value::Of(4.0); recs.push_back(r); }
  ScheduleDef d;
  Field area; area.name = "Area"; area.aggregate = Aggregate::Total;
  Field zone; zone.name = "Zone";
  d.fields = {zone, area};
  SortKey k; k.field = "Zone"; k.header = true; k.footer = true; k.blankAfter = true;
  d.sort = {k};
  d.grandTotal = true;
  const ScheduleResult res = BuildSchedule(d, recs);
  ExportOptions o;
  o.delimiter = ';';
  d8test::Check(ExportDelimited(d, res, o) == "\"Zone\";\"Area\"\n\"A\";\"2\"\n\"A\";\"3\"\n\"B\";\"4\"\n\"Grand total\";\"9\"\n", "export: headings, data rows and the grand total row, no group rows by default");
  o.headerRow = false; o.qualifier = 0; o.delimiter = ',';
  d8test::Check(ExportDelimited(d, res, o) == "A,2\nA,3\nB,4\nGrand total,9\n", "export: no heading line, no qualifier, a comma");
  o.groupRows = true;
  d8test::Check(ExportDelimited(d, res, o) == "A,\nA,2\nA,3\nA: 2,5\n,\nB,\nB,4\nB: 1,4\n,\nGrand total,9\n", ("export: group rows: " + ExportDelimited(d, res, o)).c_str());
  Record q; q["Zone"] = Value::Of("5\" pipe"); q["Area"] = Value::Of(1.0);
  ScheduleDef plain; plain.fields = {zone, area};
  const ScheduleResult pr = BuildSchedule(plain, {q});
  ExportOptions t;
  d8test::Check(ExportDelimited(plain, pr, t) == "\"Zone\"\t\"Area\"\n\"5\"\" pipe\"\t\"1\"\n", "export: a quote inside a cell is doubled, the default delimiter is a tab");
  t.qualifier = '\'';
  d8test::Check(ExportDelimited(plain, pr, t) == "'Zone'\t'Area'\n'5\" pipe'\t'1'\n", "export: another qualifier leaves double quotes alone");
  ScheduleDef hid = plain; hid.fields[1].hidden = true;
  d8test::Check(Headings(hid) == std::vector<std::string>{"Zone"} && Headings(plain) == std::vector<std::string>{"Zone", "Area"}, "headings: the visible fields in order");
}
