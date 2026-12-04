// Register rows of the SPLIT remainder for schedules (bimdoc_calc.h): the parent tests check the schedule features themselves; these check what they
// left out and the engine can do: SELECTION (a schedule limited to the selected elements, its subtotals and grand total computed over them only) and the
// FILE FORMAT (the delimited-text export, read back here by a separate reader of the quoted-field format). Undo and the dialogs are not exercised.
//
// Oracle: every table below is worked out by hand from the records in the comment of the test (sums of the selected values, which rows the filters keep);
// the exported text is read back by ParseDelimited, written here from the quoted-field rules (a field in quotes, a quote inside a field doubled, the
// delimiter and line breaks inside quotes are data), not by the code under test.
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/bimdoc_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bimdoc;

using Table = std::vector<std::vector<std::string>>;

// A reader of delimited text: fields in `q` quotes (a doubled quote is one quote), `delim` between fields, a line break ends a record outside quotes.
Table ParseDelimited(const std::string& text, char delim, char q) {
  Table t;
  std::vector<std::string> row;
  std::string cell;
  bool in_q = false, any = false;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (in_q) {
      if (c == q) {
        if (i + 1 < text.size() && text[i + 1] == q) { cell += q; ++i; }
        else in_q = false;
      } else cell += c;
      continue;
    }
    if (c == q) { in_q = true; any = true; }
    else if (c == delim) { row.push_back(cell); cell.clear(); any = true; }
    else if (c == '\n') { row.push_back(cell); t.push_back(row); row.clear(); cell.clear(); any = false; }
    else { cell += c; any = true; }
  }
  if (any) { row.push_back(cell); t.push_back(row); }
  return t;
}

Field F(const std::string& n, int decimals = -1) { Field f; f.name = n; f.decimals = decimals; return f; }
Value S(const char* s) { return Value::Of(s); }
Value N(double d) { return Value::Of(d); }
Record Rec(std::initializer_list<std::pair<const char*, Value>> kv) {
  Record r;
  for (auto& p : kv) r[p.first] = p.second;
  return r;
}

// "*" in an expected cell stands for any non-empty text (the title the engine puts in the first cell of a grand-total line).
bool SameTable(const Table& got, const Table& want, std::string& why) {
  if (got.size() != want.size()) { why = "line count " + std::to_string(got.size()) + ", expected " + std::to_string(want.size()); return false; }
  for (size_t i = 0; i < got.size(); ++i) {
    if (got[i].size() != want[i].size()) { why = "line " + std::to_string(i) + " has " + std::to_string(got[i].size()) + " cells"; return false; }
    for (size_t j = 0; j < got[i].size(); ++j) {
      const bool ok = want[i][j] == "*" ? !got[i][j].empty() : got[i][j] == want[i][j];
      if (!ok) { why = "line " + std::to_string(i) + " cell " + std::to_string(j) + " is '" + got[i][j] + "', expected '" + want[i][j] + "'"; return false; }
    }
  }
  return true;
}

// Builds the schedule (all records, or only the selected ones when `select` is non-null), exports it with header and group rows, tab separated and
// quoted, and reads the text back.
Table Exported(ScheduleDef def, const std::vector<Record>& recs, const std::set<std::string>* select, const char* idField) {
  def.idField = idField;
  if (select) { def.selectedOnly = true; def.selection = *select; }
  const ScheduleResult r = BuildSchedule(def, recs);
  ExportOptions o;
  o.groupRows = true;
  return ParseDelimited(ExportDelimited(def, r, o), '\t', '"');
}

void CheckTable(const char* what, const Table& got, const Table& want) {
  std::string why;
  const bool ok = SameTable(got, want, why);
  d8test::Check(ok, (std::string(what) + (ok ? "" : " [" + why + "]")).c_str());
}

}  // namespace

// D8-ARCHICAD-SCHED-0028 (custom text for zero and not-evaluated values) with SELECTION and FILE FORMAT. Elements (Group, Qty): e1 (G1, 0), e2 (G1, none),
// e3 (G2, 5), e4 (G3, none). Texts: zero value "none", zero total "zero total", zero grand total "zero grand", not evaluated "?"; sorted by Group with
// footers, grand total on.
//  all four:   G1 none / G1 ? / G1: 2 zero total / G2 5 / G2: 1 5 / G3 ? / G3: 1 ? / grand 5
//  select e1 e2 e4: G1 none / G1 ? / G1: 2 zero total / G3 ? / G3: 1 ? / grand: the defined values add to 0, so "zero grand"
//  select e3:  G2 5 / G2: 1 5 / grand 5   (the zero texts do not appear: nothing selected is zero)
// The group footer lines are "<group>: <number of records>".
D8_EXTRA_TEST(Sq6SplSchedZeroTextSelectionExport) {
  const std::vector<Record> recs = {Rec({{"Id", S("e1")}, {"Group", S("G1")}, {"Qty", N(0)}}), Rec({{"Id", S("e2")}, {"Group", S("G1")}}),
                                    Rec({{"Id", S("e3")}, {"Group", S("G2")}, {"Qty", N(5)}}), Rec({{"Id", S("e4")}, {"Group", S("G3")}})};
  ScheduleDef d;
  Field q = F("Qty", 0);
  q.aggregate = Aggregate::Total;
  q.zeroValueText = true; q.zeroValue = "none"; q.zeroTotalText = true; q.zeroTotal = "zero total"; q.zeroGrandText = true; q.zeroGrand = "zero grand"; q.notEvaluated = "?";
  d.fields = {F("Group"), q};
  SortKey k; k.field = "Group"; k.footer = true;
  d.sort = {k};
  d.grandTotal = true;
  CheckTable("zero text, all elements: the exported lines", Exported(d, recs, nullptr, "Id"),
             {{"Group", "Qty"}, {"G1", "none"}, {"G1", "?"}, {"G1: 2", "zero total"}, {"G2", "5"}, {"G2: 1", "5"}, {"G3", "?"}, {"G3: 1", "?"}, {"*", "5"}});
  const std::set<std::string> s124 = {"e1", "e2", "e4"}, s3 = {"e3"};
  CheckTable("zero text, e1 e2 e4 selected: only their lines, grand total over them is 0", Exported(d, recs, &s124, "Id"),
             {{"Group", "Qty"}, {"G1", "none"}, {"G1", "?"}, {"G1: 2", "zero total"}, {"G3", "?"}, {"G3: 1", "?"}, {"*", "zero grand"}});
  CheckTable("zero text, e3 selected: one group, grand total 5", Exported(d, recs, &s3, "Id"), {{"Group", "Qty"}, {"G2", "5"}, {"G2: 1", "5"}, {"*", "5"}});
  const std::set<std::string> none = {"zz"};
  const Table nothing = Exported(d, recs, &none, "Id");
  d8test::Check(!nothing.empty() && nothing[0] == std::vector<std::string>({"Group", "Qty"}) && nothing.size() <= 2,
                "zero text, an id that matches nothing: no element line (negative control for the selection)");
}

// D8-ARCHICAD-SCHED-0006 (classification and defined tests) with SELECTION and FILE FORMAT. Elements (Id, Class, Fire): e0 (Wall, 60), e1 (Wall/Exterior, -),
// e2 (Wall/Interior, 30), e3 (Slab/Floor, -), e4 (no class, -). Filters keep: under "Wall" -> e1 e2; Fire defined -> e0 e2; is not "Wall" and Fire undefined -> e1 e3 e4.
// With a selection the schedule shows the filter result inside the selection:
//  under Wall, selected e0 e1 e3 -> e1;  Fire defined, selected e0 e1 e4 -> e0;  not Wall and no Fire, selected e1 e2 e3 -> e1 e3.
// Undefined cells print as "-". A class path with a quote and a tab inside ("5\" slab\tA") survives the export.
D8_EXTRA_TEST(Sq6SplSchedClassificationFiltersSelectionExport) {
  const std::vector<Record> recs = {Rec({{"Id", S("e0")}, {"Class", S("Wall")}, {"Fire", N(60)}}), Rec({{"Id", S("e1")}, {"Class", S("Wall/Exterior")}}),
                                    Rec({{"Id", S("e2")}, {"Class", S("Wall/Interior")}, {"Fire", N(30)}}), Rec({{"Id", S("e3")}, {"Class", S("Slab/Floor")}}),
                                    Rec({{"Id", S("e4")}})};
  ScheduleDef d;
  d.fields = {F("Id"), F("Class"), F("Fire", 0)};
  const Table head = {{"Id", "Class", "Fire"}};
  auto lines = [&](Table t, const Table& rows) { t.insert(t.end(), rows.begin(), rows.end()); return t; };
  d.filters = {{"Class", Op::ClassUnder, S("Wall")}};
  CheckTable("under Wall, all elements", Exported(d, recs, nullptr, "Id"), lines(head, {{"e1", "Wall/Exterior", "-"}, {"e2", "Wall/Interior", "30"}}));
  const std::set<std::string> a = {"e0", "e1", "e3"};
  CheckTable("under Wall, e0 e1 e3 selected: e1 only", Exported(d, recs, &a, "Id"), lines(head, {{"e1", "Wall/Exterior", "-"}}));
  d.filters = {{"Fire", Op::HasValue, Value()}};
  CheckTable("Fire defined, all elements", Exported(d, recs, nullptr, "Id"), lines(head, {{"e0", "Wall", "60"}, {"e2", "Wall/Interior", "30"}}));
  const std::set<std::string> b = {"e0", "e1", "e4"};
  CheckTable("Fire defined, e0 e1 e4 selected: e0 only", Exported(d, recs, &b, "Id"), lines(head, {{"e0", "Wall", "60"}}));
  d.filters = {{"Class", Op::ClassIsNot, S("Wall")}, {"Fire", Op::HasNoValue, Value()}};
  CheckTable("not Wall and no Fire, all elements", Exported(d, recs, nullptr, "Id"),
             lines(head, {{"e1", "Wall/Exterior", "-"}, {"e3", "Slab/Floor", "-"}, {"e4", "-", "-"}}));
  const std::set<std::string> c = {"e1", "e2", "e3"};
  CheckTable("not Wall and no Fire, e1 e2 e3 selected: e1 e3", Exported(d, recs, &c, "Id"), lines(head, {{"e1", "Wall/Exterior", "-"}, {"e3", "Slab/Floor", "-"}}));
  d.filters.clear();
  std::vector<Record> odd = recs;
  odd[3]["Class"] = S("5\" slab\tA");
  const std::set<std::string> only3 = {"e3"};
  CheckTable("a quote and a tab inside a cell survive the export", Exported(d, odd, &only3, "Id"), lines(head, {{"e3", "5\" slab\tA", "-"}}));
}

// D8-ARCHICAD-SCHED-0010 (grand totals and subdivision totals) with SELECTION and FILE FORMAT. Doors (Id, Type, Width): d1 (B, 1.0), d2 (A, 0.9), d3 (B, 1.2),
// d4 (A, 0.8), d5 (C, 1.0); sorted by Type with footers, widths descending inside a type, total cells "= <sum> m" (one decimal).
//  all: A 0.9, A 0.8, "A: 2" = 1.7 m; B 1.2, B 1.0, "B: 2" = 2.2 m; C 1.0, "C: 1" = 1.0 m; grand = 4.9 m
//  select d1 d2 d3: A 0.9, "A: 1" = 0.9 m; B 1.2, B 1.0, "B: 2" = 2.2 m; grand 0.9 + 1.2 + 1.0 = 3.1 m
//  select d4 d5: A 0.8, "A: 1" = 0.8 m; C 1.0, "C: 1" = 1.0 m; grand 1.8 m
D8_EXTRA_TEST(Sq6SplSchedGrandTotalsSelectionExport) {
  const std::vector<Record> recs = {Rec({{"Id", S("d1")}, {"Type", S("B")}, {"Width", N(1.0)}}), Rec({{"Id", S("d2")}, {"Type", S("A")}, {"Width", N(0.9)}}),
                                    Rec({{"Id", S("d3")}, {"Type", S("B")}, {"Width", N(1.2)}}), Rec({{"Id", S("d4")}, {"Type", S("A")}, {"Width", N(0.8)}}),
                                    Rec({{"Id", S("d5")}, {"Type", S("C")}, {"Width", N(1.0)}})};
  ScheduleDef d;
  Field w = F("Width", 1);
  w.aggregate = Aggregate::Total; w.totalPrefix = "= "; w.totalSuffix = " m";
  d.fields = {F("Type"), w};
  SortKey t; t.field = "Type"; t.footer = true;
  SortKey wd; wd.field = "Width"; wd.descending = true;
  d.sort = {t, wd};
  d.grandTotal = true;
  CheckTable("grand totals, all doors", Exported(d, recs, nullptr, "Id"),
             {{"Type", "Width"}, {"A", "0.9"}, {"A", "0.8"}, {"A: 2", "= 1.7 m"}, {"B", "1.2"}, {"B", "1.0"}, {"B: 2", "= 2.2 m"}, {"C", "1.0"}, {"C: 1", "= 1.0 m"}, {"*", "= 4.9 m"}});
  const std::set<std::string> s123 = {"d1", "d2", "d3"}, s45 = {"d4", "d5"};
  CheckTable("grand totals, d1 d2 d3 selected: 3.1 m", Exported(d, recs, &s123, "Id"),
             {{"Type", "Width"}, {"A", "0.9"}, {"A: 1", "= 0.9 m"}, {"B", "1.2"}, {"B", "1.0"}, {"B: 2", "= 2.2 m"}, {"*", "= 3.1 m"}});
  CheckTable("grand totals, d4 d5 selected: 1.8 m", Exported(d, recs, &s45, "Id"),
             {{"Type", "Width"}, {"A", "0.8"}, {"A: 1", "= 0.8 m"}, {"C", "1.0"}, {"C: 1", "= 1.0 m"}, {"*", "= 1.8 m"}});
  // the selection is not part of a saved view: SaveAsView drops it, so the view lists every door again
  ScheduleDef sel = d;
  sel.selectedOnly = true;
  sel.selection = s45;
  const ScheduleDef view = SaveAsView(sel);
  d8test::Check(!view.selectedOnly && view.selection.empty() && BuildSchedule(view, recs).rows.size() == BuildSchedule(d, recs).rows.size(),
                "a saved view does not keep the selection: it lists all doors again");
}

// D8-REVIT-SCHED-0026 (filter by association with a global parameter) with SELECTION and FILE FORMAT. Doors 1..5 (Id, Width 0.9): Width is tied to GW for doors 1
// and 3, to GX for door 4, untied for 2 and 5. Associated with GW: 1 3; not associated with GW: 2 4 5; GX: 4. With doors 1 2 3 selected: associated GW -> 1 3,
// not associated GW -> 2; with doors 4 5 selected: associated GW -> none, GX -> 4.
D8_EXTRA_TEST(Sq6SplSchedGlobalParameterFilterSelectionExport) {
  std::vector<Record> recs;
  const char* g[] = {"GW", "", "GW", "GX", ""};
  for (int i = 0; i < 5; ++i) {
    Record r = Rec({{"Id", N(i + 1)}, {"Width", N(0.9)}});
    if (*g[i]) r["Width@global"] = S(g[i]);
    recs.push_back(r);
  }
  ScheduleDef d;
  d.fields = {F("Id", 0), F("Width", 1)};
  const Table head = {{"Id", "Width"}};
  auto lines = [&](const Table& rows) { Table t = head; t.insert(t.end(), rows.begin(), rows.end()); return t; };
  d.filters = {{"Width", Op::AssocGlobal, S("GW")}};
  CheckTable("associated with GW, all doors", Exported(d, recs, nullptr, "Id"), lines({{"1", "0.9"}, {"3", "0.9"}}));
  const std::set<std::string> s123 = {"1", "2", "3"}, s45 = {"4", "5"};
  CheckTable("associated with GW, doors 1 2 3 selected", Exported(d, recs, &s123, "Id"), lines({{"1", "0.9"}, {"3", "0.9"}}));
  CheckTable("associated with GW, doors 4 5 selected: none", Exported(d, recs, &s45, "Id"), head);
  d.filters = {{"Width", Op::NotAssocGlobal, S("GW")}};
  CheckTable("not associated with GW, all doors", Exported(d, recs, nullptr, "Id"), lines({{"2", "0.9"}, {"4", "0.9"}, {"5", "0.9"}}));
  CheckTable("not associated with GW, doors 1 2 3 selected: door 2", Exported(d, recs, &s123, "Id"), lines({{"2", "0.9"}}));
  d.filters = {{"Width", Op::AssocGlobal, S("GX")}};
  CheckTable("associated with GX, doors 4 5 selected: door 4", Exported(d, recs, &s45, "Id"), lines({{"4", "0.9"}}));
}

// D8-REVIT-SCHED-0008 (material takeoff) with SELECTION and FILE FORMAT. Walls W1 (face 30 m2, a 2 m2 opening: 28 m2; layers brick 0.1, insulation 0.05, gypsum
// 0.0125) and W2 (20 m2; brick 0.1). Brick 1800 kg/m3, 400 per m3, carbon 0.22 kg/kg; insulation 30 kg/m3 (no carbon, no cost); gypsum 800 kg/m3, carbon 0.12.
// Select W1 only, per material (sorted by name), columns Area (1 decimal), Volume (2), Mass (0), Carbon (1), Cost (0):
//  Brick  : area 28.0, volume 2.8, mass 5040, carbon 5040 x 0.22 = 1108.8, cost 2.8 x 400 = 1120
//  Gypsum : area 28.0, volume 28 x 0.0125 = 0.35, mass 280, carbon 280 x 0.12 = 33.6, cost 0
//  Insulation: area 28.0, volume 1.4, mass 42, carbon not evaluated, cost 0
//  grand: area 84.0, volume 4.55, mass 5362, carbon 1142.4, cost 1120
// Select W2 only: Brick area 20.0, volume 2.00, mass 3600, carbon 792.0, cost 800; grand the same.
D8_EXTRA_TEST(Sq6SplSchedMaterialTakeoffSelectionExport) {
  std::vector<MaterialDef> mats(3);
  mats[0].name = "Brick"; mats[0].density = 1800; mats[0].hasCarbon = true; mats[0].carbonPerKg = 0.22; mats[0].costPerM3 = 400;
  mats[1].name = "Insulation"; mats[1].density = 30;
  mats[2].name = "Gypsum"; mats[2].density = 800; mats[2].hasCarbon = true; mats[2].carbonPerKg = 0.12;
  LayeredElement w1; w1.id = "W1"; w1.category = "Wall"; w1.faceArea = 30; w1.openingArea = 2;
  w1.layers = {{"Brick", 0.1}, {"Insulation", 0.05}, {"Gypsum", 0.0125}};
  LayeredElement w2; w2.id = "W2"; w2.category = "Wall"; w2.faceArea = 20; w2.layers = {{"Brick", 0.1}};
  const std::vector<Record> recs = TakeoffRecords({w1, w2}, mats);
  ScheduleDef d;
  Field area = F("Area", 1); area.aggregate = Aggregate::Total;
  Field vol = F("Volume", 2); vol.aggregate = Aggregate::Total;
  Field mass = F("Mass", 0); mass.aggregate = Aggregate::Total;
  Field co2 = F("EmbodiedCarbon", 1); co2.aggregate = Aggregate::Total;
  Field cost = F("Cost", 0); cost.aggregate = Aggregate::Total;
  d.fields = {F("Material"), area, vol, mass, co2, cost};
  SortKey k; k.field = "Material"; k.footer = true;
  d.sort = {k};
  d.grandTotal = true;
  const std::set<std::string> only1 = {"W1"}, only2 = {"W2"};
  const Table head = {{"Material", "Area", "Volume", "Mass", "EmbodiedCarbon", "Cost"}};
  Table want1 = head;
  want1.push_back({"Brick", "28.0", "2.80", "5040", "1108.8", "1120"});
  want1.push_back({"Brick: 1", "28.0", "2.80", "5040", "1108.8", "1120"});
  want1.push_back({"Gypsum", "28.0", "0.35", "280", "33.6", "0"});
  want1.push_back({"Gypsum: 1", "28.0", "0.35", "280", "33.6", "0"});
  want1.push_back({"Insulation", "28.0", "1.40", "42", "-", "0"});
  want1.push_back({"Insulation: 1", "28.0", "1.40", "42", "-", "0"});
  want1.push_back({"*", "84.0", "4.55", "5362", "1142.4", "1120"});
  CheckTable("takeoff, W1 selected: per material lines and totals", Exported(d, recs, &only1, "Element"), want1);
  Table want2 = head;
  want2.push_back({"Brick", "20.0", "2.00", "3600", "792.0", "800"});
  want2.push_back({"Brick: 1", "20.0", "2.00", "3600", "792.0", "800"});
  want2.push_back({"*", "20.0", "2.00", "3600", "792.0", "800"});
  CheckTable("takeoff, W2 selected: brick only", Exported(d, recs, &only2, "Element"), want2);
  const Table all = Exported(d, recs, nullptr, "Element");
  bool brick_footer = false;
  for (const auto& line : all) if (line.size() == 6 && line[0] == "Brick: 2") brick_footer = line[1] == "48.0" && line[2] == "4.80" && line[3] == "8640" && line[4] == "1900.8" && line[5] == "1920";
  d8test::Check(brick_footer, "takeoff, no selection: the brick footer adds both walls (48.0, 4.80, 8640, 1900.8, 1920)");
}
