// SQ22 r4 repair tests for the schedule engine and the material take-off of include/dino8/kernel/bimdoc_calc.h (rows D8-ARCHICAD-SPLIT-0023 field order and sort kinds, D8-REVIT-SPLIT-0040 three sort levels,
// D8-ARCHICAD-SPLIT-0034 merged-list line breaks, D8-ARCHICAD-SPLIT-0030 embodied energy). The expected texts and orders are worked out by hand in the comment above each test.
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/bimdoc_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bimdoc;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
Field P(const std::string& n, int decimals = -1) { Field f; f.name = n; f.decimals = decimals; return f; }
Record Rec(std::initializer_list<std::pair<const char*, Value>> kv) {
  Record r;
  for (auto& p : kv) r[p.first] = p.second;
  return r;
}
Value S(const char* s) { return Value::Of(s); }
Value N(double d) { return Value::Of(d); }

std::string OrderOf(const ScheduleDef& d, const std::vector<Record>& recs) {
  const ScheduleResult r = BuildSchedule(d, recs);
  std::string s;
  for (const Row& x : r.rows)
    if (x.kind == Row::Data) s += x.cells[0];
  return s;
}

}  // namespace

// Sort kinds (ARCHICAD-SPLIT-0023, REVIT-SPLIT-0040). Records, in input order, by Id with the value of the sort field K: a "x" (text), b 5, c (none), d 1, e "a" (text), f 5, g "B" (text). Not
// evaluated sorts first, then numbers, then text (text compared byte by byte, so "B" before "a"); equal values keep their input order in both directions. Ascending: c, d, b, f, g, e, a. Descending
// is the exact reverse of the kinds with ties still in input order: a, e, g, b, f, d, c.
D8_EXTRA_TEST(Sq22R4BimDocSortKindsNotEvaluatedFirstNumbersThenTextTiesStable) {
  const std::vector<Record> recs = {Rec({{"Id", S("a")}, {"K", S("x")}}), Rec({{"Id", S("b")}, {"K", N(5)}}), Rec({{"Id", S("c")}}),           Rec({{"Id", S("d")}, {"K", N(1)}}),
                                    Rec({{"Id", S("e")}, {"K", S("a")}}), Rec({{"Id", S("f")}, {"K", N(5)}}), Rec({{"Id", S("g")}, {"K", S("B")}})};
  ScheduleDef d;
  d.fields = {P("Id"), P("K")};
  SortKey k;
  k.field = "K";
  d.sort = {k};
  d8test::Check(OrderOf(d, recs) == "cdbfgea", "ascending: not evaluated, numbers 1, 5, 5 (ties in input order), text B before a before x");
  d.sort[0].descending = true;
  d8test::Check(OrderOf(d, recs) == "aegbfdc", "descending: text x, a, B, numbers 5, 5 (ties in input order), 1, not evaluated last");
  // two keys: the second breaks ties of the first: by K ascending then Id descending
  ScheduleDef two;
  two.fields = {P("Id"), P("K")};
  SortKey k1, k2;
  k1.field = "K";
  k2.field = "Id";
  k2.descending = true;
  two.sort = {k1, k2};
  d8test::Check(OrderOf(two, recs) == "cdfbgea", "two keys: the equal numbers 5 are ordered by the second key, descending: f before b");
  // equal numbers compare equal (not less) in both directions: ties in a descending sort of equal values keep the input order
  const std::vector<Record> eq = {Rec({{"Id", S("p")}, {"K", N(2)}}), Rec({{"Id", S("q")}, {"K", N(2)}}), Rec({{"Id", S("r")}, {"K", N(2)}}), Rec({{"Id", S("s")}, {"K", S("t")}}), Rec({{"Id", S("u")}, {"K", S("t")}})};
  ScheduleDef de;
  de.fields = {P("Id"), P("K")};
  SortKey ke;
  ke.field = "K";
  ke.descending = true;
  de.sort = {ke};
  d8test::Check(OrderOf(de, eq) == "supqr", "descending with equal values: text s, u first, then numbers p, q, r in input order");
}

// Number text of the engine (SPLIT-0023 and SPLIT-0034). Field Q with 2 decimals, the unit "m" shown, zero text "none" and not-evaluated text "n/a": 0 shows "none", 0.004 shows "none" (it rounds to zero), 0.006 shows
// "0.01m", 2.5 shows "2.50m", an undefined value "n/a", a text value its text. With no decimals (shortest form, up to 10 significant digits) 0.25 is "0.25", 1234567.891 is "1234567.891", minus zero is "0", 1e-9 is "1e-09" and
// 1e-12 counts as zero ("none" when a zero text is set: the zero test uses 10 decimals). A scale of 1000 with no decimals shows 2.5 as "2500" and 0.0004 (0.4) as "0".
D8_EXTRA_TEST(Sq22R4BimDocNumberTextZeroTextUnitsAndScale) {
  Field q = P("Q", 2);
  q.zeroValueText = true;
  q.zeroValue = "none";
  q.unit = "m";
  q.showUnit = true;
  q.notEvaluated = "n/a";
  Field z = P("Z");
  z.zeroValueText = true;
  z.zeroValue = "none";
  Field zz = P("W");  // no zero text
  Field sc = P("S", 0);
  sc.scale = 1000;
  ScheduleDef d;
  d.fields = {P("Id"), q, z, zz, sc};
  auto cells = [&](double qv, bool qdef, double zv, double wv, double sv) {
    Record r = Rec({{"Id", S("r")}, {"Z", N(zv)}, {"W", N(wv)}, {"S", N(sv)}});
    if (qdef) r["Q"] = N(qv);
    const ScheduleResult res = BuildSchedule(d, {r});
    return res.rows[0].cells;
  };
  d8test::Check(cells(0, true, 1, 1, 1)[1] == "none" && cells(0.004, true, 1, 1, 1)[1] == "none" && cells(0.006, true, 1, 1, 1)[1] == "0.01m" && cells(2.5, true, 1, 1, 1)[1] == "2.50m" && cells(0, false, 1, 1, 1)[1] == "n/a",
                "2 decimals with a unit and a zero text");
  Record text = Rec({{"Id", S("r")}, {"Q", S("abc")}});
  d8test::Check(BuildSchedule(d, {text}).rows[0].cells[1] == "abc", "a text value shows its text");
  d8test::Check(cells(1, true, 0.25, 0.25, 1)[2] == "0.25" && cells(1, true, 1234567.891, 1, 1)[2] == "1234567.891" && cells(1, true, 1e-9, 1, 1)[2] == "1e-09" && cells(1, true, 1e-12, 1, 1)[2] == "none" && cells(1, true, 0, 1, 1)[2] == "none",
                "shortest form with up to 10 significant digits; 1e-12 is zero for the zero text, 1e-9 is not");
  d8test::Check(cells(1, true, 1, -0.0, 1)[3] == "0" && cells(1, true, 1, 0.5, 1)[3] == "0.5", "minus zero in the shortest form shows 0");
  d8test::Check(cells(1, true, 1, 1, 2.5)[4] == "2500" && cells(1, true, 1, 1, 0.0004)[4] == "0", "scale 1000: 2.5 shows 2500, 0.0004 shows 0");
}

// Totals (SPLIT-0030, SPLIT-0023). Field V with 2 decimals, totals with the prefix "T:" and suffix "!", zero total text "zt", zero grand total text "zg". Records (Cat, V): (A, 0.001) (A, 0.002) (B, 2) sorted by Cat with
// footers and a grand total: rows 0 and 1 are the A records, row 2 the footer A (0.003 rounds to 0.00: "zt"), row 3 the B record, row 4 the footer B "T:2.00!", row 5 the grand total 2.003 = "T:2.00!". Only the A records:
// footer "zt" and grand total "zg". With the zero texts off the zero total shows "T:0.00!". With a unit "m" shown the footer reads "T:2.00m!". Aggregates over (A 3), (A 7.5), (B 2) and (B not evaluated), one decimal:
// Total A 10.5 and B 2.0; Min A 3.0 and B 2.0; Max A 7.5 and B 2.0; MinMax A "3.0 - 7.5", B "2.0 - 2.0", with the separator ".." "3.0..7.5"; grand totals: Total 12.5, Min 2.0, Max 7.5. A footer over records that all lack the
// value shows the not-evaluated text "-". Rounded grand totals: three values of 0.04 at one decimal: the footer adds the true values 0.12 ("0.1"), the grand total that adds the displayed values adds three zeros ("0.0") and
// without that option shows 0.12 ("0.1"). A scale of 100 on the total: the total 0.25 shows "25.0".
D8_EXTRA_TEST(Sq22R4BimDocTotalsPrefixZeroTextsAggregatesAndRoundedGrand) {
  Field v = P("V", 2);
  v.aggregate = Aggregate::Total;
  v.totalPrefix = "T:";
  v.totalSuffix = "!";
  v.zeroTotalText = true;
  v.zeroTotal = "zt";
  v.zeroGrandText = true;
  v.zeroGrand = "zg";
  ScheduleDef d;
  d.fields = {P("Cat"), v};
  SortKey k;
  k.field = "Cat";
  k.footer = true;
  d.sort = {k};
  d.grandTotal = true;
  const std::vector<Record> recs = {Rec({{"Cat", S("A")}, {"V", N(0.001)}}), Rec({{"Cat", S("A")}, {"V", N(0.002)}}), Rec({{"Cat", S("B")}, {"V", N(2)}})};
  ScheduleResult r = BuildSchedule(d, recs);
  d8test::Check(r.rows.size() == 6 && r.rows[2].kind == Row::GroupFooter && r.rows[2].label == "A" && r.rows[2].count == 2 && r.rows[2].cells[0].empty() && r.rows[2].cells[1] == "zt" && r.rows[4].kind == Row::GroupFooter &&
                    r.rows[4].label == "B" && r.rows[4].cells[1] == "T:2.00!" && r.rows[5].kind == Row::GrandTotal && r.rows[5].cells[1] == "T:2.00!" && r.rows[5].count == 3,
                "footers: A is zero (zt), B is T:2.00!; the grand total is T:2.00!");
  r = BuildSchedule(d, {recs[0], recs[1]});
  d8test::Check(r.rows.back().kind == Row::GrandTotal && r.rows.back().cells[1] == "zg" && r.rows[2].cells[1] == "zt", "only the A records: footer zt and grand total zg");
  d.fields[1].zeroTotalText = false;
  d.fields[1].zeroGrandText = false;
  r = BuildSchedule(d, {recs[0], recs[1]});
  d8test::Check(r.rows[2].cells[1] == "T:0.00!" && r.rows.back().cells[1] == "T:0.00!", "with the zero texts off a zero total shows T:0.00!");
  d.fields[1].unit = "m";
  d.fields[1].showUnit = true;
  r = BuildSchedule(d, recs);
  d8test::Check(r.rows[4].cells[1] == "T:2.00m!", "with a unit the total reads T:2.00m!");

  // aggregates
  auto agg = [&](Aggregate a, const std::string& sep) {
    Field f = P("V", 1);
    f.aggregate = a;
    f.minMaxSeparator = sep;
    ScheduleDef e;
    e.fields = {P("Cat"), f};
    SortKey sk;
    sk.field = "Cat";
    sk.footer = true;
    e.sort = {sk};
    e.grandTotal = true;
    const std::vector<Record> rs = {Rec({{"Cat", S("A")}, {"V", N(3)}}), Rec({{"Cat", S("A")}, {"V", N(7.5)}}), Rec({{"Cat", S("B")}, {"V", N(2)}}), Rec({{"Cat", S("B")}})};
    const ScheduleResult x = BuildSchedule(e, rs);
    // rows: A, A, footer A, B, B, footer B, grand
    return std::vector<std::string>{x.rows[2].cells[1], x.rows[5].cells[1], x.rows[6].cells[1]};
  };
  d8test::Check(agg(Aggregate::Total, " - ") == std::vector<std::string>({"10.5", "2.0", "12.5"}), "aggregate Total: A 10.5, B 2.0, grand 12.5");
  d8test::Check(agg(Aggregate::Min, " - ") == std::vector<std::string>({"3.0", "2.0", "2.0"}), "aggregate Min: A 3.0, B 2.0, grand 2.0");
  d8test::Check(agg(Aggregate::Max, " - ") == std::vector<std::string>({"7.5", "2.0", "7.5"}), "aggregate Max: A 7.5, B 2.0, grand 7.5");
  d8test::Check(agg(Aggregate::MinMax, " - ") == std::vector<std::string>({"3.0 - 7.5", "2.0 - 2.0", "2.0 - 7.5"}) && agg(Aggregate::MinMax, "..")[0] == "3.0..7.5", "aggregate MinMax: min - max, with the chosen separator");
  {
    Field f = P("V", 1);
    f.aggregate = Aggregate::Total;
    ScheduleDef e;
    e.fields = {P("Cat"), f};
    SortKey sk;
    sk.field = "Cat";
    sk.footer = true;
    e.sort = {sk};
    const ScheduleResult x = BuildSchedule(e, {Rec({{"Cat", S("A")}}), Rec({{"Cat", S("A")}})});
    d8test::Check(x.rows.size() == 3 && x.rows[2].cells[1] == "-", "a footer over records that all lack the value shows the not-evaluated text");
    f.scale = 100;
    e.fields = {P("Cat"), f};
    const ScheduleResult y = BuildSchedule(e, {Rec({{"Cat", S("A")}, {"V", N(0.25)}})});
    d8test::Check(y.rows[1].cells[1] == "25.0", "a scale of 100 applies to the total: 0.25 shows 25.0");
  }
  // rounded grand totals
  Field rf = P("V", 1);
  rf.aggregate = Aggregate::Total;
  ScheduleDef g;
  g.fields = {P("Cat"), rf};
  SortKey gk;
  gk.field = "Cat";
  gk.footer = true;
  g.sort = {gk};
  g.grandTotal = true;
  const std::vector<Record> small = {Rec({{"Cat", S("A")}, {"V", N(0.04)}}), Rec({{"Cat", S("A")}, {"V", N(0.04)}}), Rec({{"Cat", S("A")}, {"V", N(0.04)}})};
  ScheduleResult plain = BuildSchedule(g, small);
  g.roundedGrandTotals = true;
  ScheduleResult rounded = BuildSchedule(g, small);
  d8test::Check(plain.rows[3].cells[1] == "0.1" && plain.rows[4].cells[1] == "0.1" && rounded.rows[3].cells[1] == "0.1" && rounded.rows[4].cells[1] == "0.0", "rounded grand totals add the displayed values (0.0); footers and the plain grand total add the true ones (0.1)");
}

// Merged rows, percentages, sheets, selection and component order (SPLIT-0034, SPLIT-0023). Merging (itemize off) puts records together when every field that is not a count and not "merge any" is identical, comparing
// numbers with 17 digits: widths 0.1 + 0.2 and 0.3 are different (0.30000000000000004 against 0.3), so those two doors stay apart; two doors of width 0.9 are one row of count 2. A merged field in Sum mode shows the
// sum (1 + 2 = 3), "-" when one member lacks the value; in Uniform mode the common value or nothing when the members differ; in List mode "1, 2" with the quantities "1 (1), 2 (1)". Percentages over the whole schedule: areas
// 1, 3, 4 give 12.5, 37.5 and 50; within a group (x: 1, 3; y: 4) 25, 75 and 100; a group whose total is zero gives not evaluated. A sheet filter with sheet "A102" keeps the records whose list "A101;A102" holds it exactly
// ("A10" matches nothing). A selection {"a", "7"} keeps the record with Id "a" and the record whose numeric Id is 7. Components of an element stay together: records (E2 p1) (E1 q) (E2 p0) sorted by the part give E2 p1,
// E2 p0, E1 q when the elements are kept together (the element with the smaller first part first) and p0 p1 q when they are not.
D8_EXTRA_TEST(Sq22R4BimDocMergedRowsPercentSheetsSelectionAndComponentOrder) {
  // merging
  {
    Field w = P("W", 17);
    Field q = P("Q", 0);
    q.mergeAny = true;
    q.mergeShow = MergeShow::Sum;
    Field cnt = P("N");
    cnt.kind = FieldKind::Count;
    ScheduleDef d;
    d.fields = {P("T"), w, q, cnt};
    d.itemize = false;
    const std::vector<Record> recs = {Rec({{"T", S("D")}, {"W", N(0.1 + 0.2)}, {"Q", N(1)}}), Rec({{"T", S("D")}, {"W", N(0.3)}, {"Q", N(1)}}), Rec({{"T", S("D")}, {"W", N(0.9)}, {"Q", N(1)}}),
                                      Rec({{"T", S("D")}, {"W", N(0.9)}, {"Q", N(2)}})};
    ScheduleResult r = BuildSchedule(d, recs);
    d8test::Check(r.rows.size() == 3 && r.rows[0].cells[3] == "1" && r.rows[1].cells[3] == "1" && r.rows[2].cells[3] == "2" && r.rows[2].cells[2] == "3" && r.rows[0].cells[2] == "1" && r.rows[0].cells[1] == "0.30000000000000004" &&
                      r.rows[1].cells[1] == "0.29999999999999999",
                  "merging: 0.1 + 0.2 and 0.3 stay apart, the two 0.9 doors are one row of 2 with the sum 3");
    std::vector<Record> miss = {Rec({{"T", S("D")}, {"W", N(0.9)}, {"Q", N(1)}}), Rec({{"T", S("D")}, {"W", N(0.9)}})};
    r = BuildSchedule(d, miss);
    d8test::Check(r.rows.size() == 1 && r.rows[0].cells[2] == "-", "merging: a sum with a member that lacks the value is not evaluated");
    d.fields[2].mergeShow = MergeShow::Uniform;
    r = BuildSchedule(d, recs);
    d8test::Check(r.rows[2].cells[2].empty() && r.rows[0].cells[2] == "1", "merging: Uniform shows nothing when the members differ and the value when there is one record");
    const std::vector<Record> same = {Rec({{"T", S("D")}, {"W", N(0.9)}, {"Q", N(2)}}), Rec({{"T", S("D")}, {"W", N(0.9)}, {"Q", N(2)}})};
    r = BuildSchedule(d, same);
    d8test::Check(r.rows.size() == 1 && r.rows[0].cells[2] == "2", "merging: Uniform shows the common value");
    d.fields[2].mergeShow = MergeShow::List;
    r = BuildSchedule(d, recs);
    d8test::Check(r.rows[2].cells[2] == "1 (1), 2 (1)", "merging: List shows the values with their quantities");
  }
  // percentages
  {
    Field a = P("A", 0);
    Field share = P("Share", 1);
    share.kind = FieldKind::Percent;
    share.percentOf = "A";
    ScheduleDef d;
    d.fields = {P("G"), a, share};
    const std::vector<Record> recs = {Rec({{"G", S("x")}, {"A", N(1)}}), Rec({{"G", S("x")}, {"A", N(3)}}), Rec({{"G", S("y")}, {"A", N(4)}})};
    ScheduleResult r = BuildSchedule(d, recs);
    d8test::Check(r.rows[0].cells[2] == "12.5" && r.rows[1].cells[2] == "37.5" && r.rows[2].cells[2] == "50.0", "percentages of the whole schedule: 12.5, 37.5, 50.0");
    d.fields[2].percentBy = "G";
    r = BuildSchedule(d, recs);
    d8test::Check(r.rows[0].cells[2] == "25.0" && r.rows[1].cells[2] == "75.0" && r.rows[2].cells[2] == "100.0", "percentages within a group: 25, 75, 100");
    const std::vector<Record> zero = {Rec({{"G", S("z")}, {"A", N(0)}}), Rec({{"G", S("w")}, {"A", N(2)}})};
    r = BuildSchedule(d, zero);
    d8test::Check(r.rows[0].cells[2] == "-" && r.rows[1].cells[2] == "100.0", "a group with a zero total has no percentage");
  }
  // sheets and selection
  {
    ScheduleDef d;
    d.fields = {P("Id")};
    const std::vector<Record> recs = {Rec({{"Id", S("a")}, {"Sheets", S("A101;A102")}}), Rec({{"Id", S("b")}, {"Sheets", S("A103")}}), Rec({{"Id", S("c")}}), Rec({{"Id", N(7)}, {"Sheets", S("A102")}})};
    d.filterBySheet = true;
    d.sheet = "A102";
    d8test::Check(OrderOf(d, recs) == "a7", "sheet filter: the records listing A102 exactly");
    d.sheet = "A10";
    d8test::Check(OrderOf(d, recs).empty(), "sheet filter: A10 is not A101");
    d.sheet = "A101";
    d8test::Check(OrderOf(d, recs) == "a", "sheet filter: the first of a list");
    d.filterBySheet = false;
    d.selectedOnly = true;
    d.selection = {"a", "7"};
    d8test::Check(OrderOf(d, recs) == "a7", "selection: the text Id a and the numeric Id 7");
    const ScheduleDef saved = SaveAsView(d);
    d8test::Check(!saved.selectedOnly && saved.selection.empty() && OrderOf(saved, recs) == "abc7", "a saved view does not store the selection");
  }
  // component order
  {
    ScheduleDef d;
    d.fields = {P("Elem"), P("Part")};
    SortKey sk;
    sk.field = "Part";
    d.sort = {sk};
    const std::vector<Record> recs = {Rec({{"Elem", S("E2")}, {"Part", S("p1")}}), Rec({{"Elem", S("E1")}, {"Part", S("q")}}), Rec({{"Elem", S("E2")}, {"Part", S("p0")}})};
    ScheduleResult r = BuildSchedule(d, recs);
    d8test::Check(r.rows[0].cells[1] == "p0" && r.rows[1].cells[1] == "p1" && r.rows[2].cells[1] == "q", "without keeping together: p0, p1, q");
    d.keepTogetherBy = "Elem";
    r = BuildSchedule(d, recs);
    d8test::Check(r.rows[0].cells[0] == "E2" && r.rows[0].cells[1] == "p1" && r.rows[1].cells[0] == "E2" && r.rows[1].cells[1] == "p0" && r.rows[2].cells[0] == "E1" && r.rows[2].cells[1] == "q", "elements kept together: E2 p1, E2 p0, E1 q");
  }
}

// Take-off record fields (SPLIT-0030). Wall W, face 20 m2 with a 4 m2 opening, concrete layer 0.2 thick: area 16, volume 3.2 m3; concrete 2400 kg/m3, 150 per m3, carbon 0.15 kg per kg, energy 1.1 MJ per kg: cost
// 3.2 x 150 = 480, mass 3.2 x 2400 = 7680 kg, carbon 7680 x 0.15 = 1152 kg, energy 7680 x 1.1 = 8448 MJ. A second layer of a material without indicators (brick, 1800 kg/m3, no cost) at 0.1: volume 1.6, mass 2880,
// no carbon and no energy entries. An opening as large as the face leaves area 0 and volume 0 (every number 0, no negative area). The element id, the category, the material, the thickness appear in the record, and a
// layer of a material that is not listed has them but no cost or mass.
D8_EXTRA_TEST(Sq22R4BimDocTakeoffRecordNumbers) {
  std::vector<MaterialDef> mats(2);
  mats[0].name = "Concrete"; mats[0].density = 2400; mats[0].costPerM3 = 150; mats[0].hasCarbon = true; mats[0].carbonPerKg = 0.15; mats[0].hasEnergy = true; mats[0].energyPerKg = 1.1;
  mats[1].name = "Brick"; mats[1].density = 1800;
  LayeredElement w; w.id = "W"; w.category = "Wall"; w.faceArea = 20; w.openingArea = 4; w.layers = {{"Concrete", 0.2}, {"Brick", 0.1}};
  LayeredElement hole; hole.id = "H"; hole.category = "Wall"; hole.faceArea = 3; hole.openingArea = 3; hole.layers = {{"Concrete", 0.2}};
  LayeredElement over; over.id = "O"; over.category = "Slab"; over.faceArea = 3; over.openingArea = 5; over.layers = {{"Concrete", 0.2}};
  LayeredElement lost; lost.id = "L"; lost.category = "Slab"; lost.faceArea = 2; lost.layers = {{"Mystery", 0.5}};
  std::vector<Record> recs = TakeoffRecords({w, hole, over, lost}, mats);
  d8test::Check(recs.size() == 5 && recs[0]["Element"].s == "W" && recs[0]["Category"].s == "Wall" && recs[0]["Material"].s == "Concrete" && Near(recs[0]["Thickness"].n, 0.2) && Near(recs[0]["Area"].n, 16) && Near(recs[0]["Volume"].n, 3.2),
                "take-off: element, category, material, thickness, area 16 and volume 3.2");
  d8test::Check(Near(recs[0]["Cost"].n, 480, 1e-9) && Near(recs[0]["Mass"].n, 7680, 1e-9) && Near(recs[0]["EmbodiedCarbon"].n, 1152, 1e-9) && Near(recs[0]["EmbodiedEnergy"].n, 8448, 1e-9), "take-off: cost 480, mass 7680, carbon 1152, energy 8448");
  d8test::Check(Near(recs[1]["Volume"].n, 1.6) && Near(recs[1]["Mass"].n, 2880, 1e-9) && Near(recs[1]["Cost"].n, 0.0) && !recs[1].count("EmbodiedCarbon") && !recs[1].count("EmbodiedEnergy"), "take-off: brick volume 1.6, mass 2880, no indicators");
  d8test::Check(Near(recs[2]["Area"].n, 0) && Near(recs[2]["Volume"].n, 0) && Near(recs[2]["EmbodiedEnergy"].n, 0) && Near(recs[3]["Area"].n, 0) && Near(recs[3]["Volume"].n, 0) && Near(recs[3]["Mass"].n, 0), "take-off: an opening as large as or larger than the face leaves nothing");
  d8test::Check(recs[4]["Material"].s == "Mystery" && Near(recs[4]["Volume"].n, 1.0) && !recs[4].count("Cost") && !recs[4].count("Mass"), "take-off: an unlisted material has a volume (2 x 0.5) but no cost or mass");
}
