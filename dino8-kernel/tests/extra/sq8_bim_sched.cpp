// SQ8 bim: schedule engine and material take-off clauses of include/dino8/kernel/bimdoc_calc.h that the earlier row tests leave open:
// three sort levels with their own header / footer / blank flags, field (column) order and sorting by every kind of field, line
// breaks between the values of a merged-field list, and embodied energy per component. Expected values are worked out by hand in the
// comment above each test.
#include <cmath>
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

struct Want { Row::Kind kind; int level; const char* label; const char* area; };

// D8-REVIT-SPLIT-0040 (narrowed): sort levels beyond two, each with its own header, footer and blank-line options.
// Records (Zone, Floor, Type, Area): (A,1,X,10) (A,1,Y,5) (A,2,X,7) (B,1,X,3), sorted by Zone (header and footer), then Floor (footer and blank line), then
// Type (header only). Rows by hand: a level opens whenever the key at that level or above changes; footers and blanks come when it closes, deepest level first.
//   H0 "A", H2 "X", data 10 | H2 "Y", data 5 | F1 "1" (15), blank1 | H2 "X", data 7 | F1 "2" (7), blank1, F0 "A" (22) |
//   H0 "B", H2 "X", data 3 | F1 "1" (3), blank1, F0 "B" (3)
// With the Type level descending, Y comes before X inside floor 1: H2 "Y", 5, H2 "X", 10. With every flag off only the four data rows remain.
D8_EXTRA_TEST(Sq8BimScheduleThreeSortLevels) {
  std::vector<Record> recs = {Rec({{"Zone", S("A")}, {"Floor", N(1)}, {"Type", S("X")}, {"Area", N(10)}}), Rec({{"Zone", S("A")}, {"Floor", N(1)}, {"Type", S("Y")}, {"Area", N(5)}}),
                              Rec({{"Zone", S("A")}, {"Floor", N(2)}, {"Type", S("X")}, {"Area", N(7)}}), Rec({{"Zone", S("B")}, {"Floor", N(1)}, {"Type", S("X")}, {"Area", N(3)}})};
  ScheduleDef d;
  Field a = P("Area", 0);
  a.aggregate = Aggregate::Total;
  d.fields = {P("Zone"), P("Floor"), P("Type"), a};
  SortKey k0; k0.field = "Zone"; k0.header = true; k0.footer = true;
  SortKey k1; k1.field = "Floor"; k1.footer = true; k1.blankAfter = true;
  SortKey k2; k2.field = "Type"; k2.header = true;
  d.sort = {k0, k1, k2};
  ScheduleResult r = BuildSchedule(d, recs);
  const std::vector<Want> want = {{Row::GroupHeader, 0, "A", nullptr}, {Row::GroupHeader, 2, "X", nullptr}, {Row::Data, 0, nullptr, "10"}, {Row::GroupHeader, 2, "Y", nullptr}, {Row::Data, 0, nullptr, "5"},
                                  {Row::GroupFooter, 1, "1", "15"}, {Row::Blank, 1, nullptr, nullptr}, {Row::GroupHeader, 2, "X", nullptr}, {Row::Data, 0, nullptr, "7"},
                                  {Row::GroupFooter, 1, "2", "7"}, {Row::Blank, 1, nullptr, nullptr}, {Row::GroupFooter, 0, "A", "22"},
                                  {Row::GroupHeader, 0, "B", nullptr}, {Row::GroupHeader, 2, "X", nullptr}, {Row::Data, 0, nullptr, "3"},
                                  {Row::GroupFooter, 1, "1", "3"}, {Row::Blank, 1, nullptr, nullptr}, {Row::GroupFooter, 0, "B", "3"}};
  bool same = r.rows.size() == want.size();
  for (size_t i = 0; same && i < want.size(); ++i) {
    const Row& x = r.rows[i];
    same = x.kind == want[i].kind;
    if (same && want[i].kind != Row::Data) same = x.level == want[i].level;
    if (same && (want[i].kind == Row::GroupHeader || want[i].kind == Row::GroupFooter)) same = x.label == want[i].label;
    if (same && want[i].area) same = x.cells[3] == want[i].area;
  }
  d8test::Check(same, "three sort levels: headers, footers and blank lines appear per level in the hand-derived order");
  int footers_with_count = 0;
  for (const Row& x : r.rows) if (x.kind == Row::GroupFooter) footers_with_count += x.count;
  d8test::Check(r.rows.size() == 18 && footers_with_count == 3 + 1 + 1 + 3 && r.rows[5].count == 2 && r.rows[11].count == 3, "three sort levels: footer counts 2, 1, 3 (A), 1, 1 (B)");
  ScheduleDef desc = d;
  desc.sort[2].descending = true;
  ScheduleResult rd = BuildSchedule(desc, recs);
  d8test::Check(rd.rows.size() == 18 && rd.rows[1].kind == Row::GroupHeader && rd.rows[1].label == "Y" && rd.rows[2].cells[3] == "5" && rd.rows[3].label == "X" && rd.rows[4].cells[3] == "10", "three sort levels: the third level descending lists Y before X");
  ScheduleDef off = d;
  for (SortKey& k : off.sort) k.header = k.footer = k.blankAfter = false;
  ScheduleResult ro = BuildSchedule(off, recs);
  bool all_data = ro.rows.size() == 4;
  for (const Row& x : ro.rows) all_data = all_data && x.kind == Row::Data;
  d8test::Check(all_data && ro.rows[0].cells[3] == "10" && ro.rows[1].cells[3] == "5" && ro.rows[2].cells[3] == "7" && ro.rows[3].cells[3] == "3", "three sort levels: with every flag off only the four data rows remain, in sort order");
  ScheduleDef only1 = off;
  only1.sort[1].footer = true;
  ScheduleResult r1 = BuildSchedule(only1, recs);
  int f = 0, h = 0, b = 0;
  for (const Row& x : r1.rows) { f += x.kind == Row::GroupFooter; h += x.kind == Row::GroupHeader; b += x.kind == Row::Blank; }
  d8test::Check(f == 3 && h == 0 && b == 0 && r1.rows.size() == 7, "three sort levels: a footer on the middle level alone gives three footers (A/1, A/2, B/1) and nothing else");
}

// D8-ARCHICAD-SPLIT-0023 (narrowed): the fields appear as columns in the order of the field list, and a schedule sorts ascending on a numeric field and by
// every kind of field: a parameter, a calculated field, a percentage field and a combined field.
// Doors (Mark, Zone, Level, Width, Height): (D1, Z1, L1, 1.2, 2.0) (D2, Z1, L3, 0.9, 2.1) (D3, Z2, L2, 1.0, 2.0).
// Area = Width x Height = 2.4, 1.89, 2.0. Share = area as percent of its zone: Z1 total 4.29 -> D1 55.9441, D2 44.0559; Z2 -> D3 100.
// Tag = Level + "-" + Mark = L1-D1, L3-D2, L2-D3.
// Ascending orders: Width D2 D3 D1 (0.9, 1.0, 1.2); Area D2 D3 D1 (1.89, 2.0, 2.4); Share D2 D1 D3 (44.06, 55.94, 100); Tag D1 D3 D2 (L1, L2, L3). Descending the reverse.
// Columns: fields {Mark, Width, Area} give cells (D2, 0.9, 1.89) for the first row; the order {Area, Mark, Width} gives (1.89, D2, 0.9); a hidden field has no
// column and no heading.
D8_EXTRA_TEST(Sq8BimScheduleFieldOrderAndSortKinds) {
  std::vector<Record> recs = {Rec({{"Mark", S("D1")}, {"Zone", S("Z1")}, {"Level", S("L1")}, {"Width", N(1.2)}, {"Height", N(2.0)}}),
                              Rec({{"Mark", S("D2")}, {"Zone", S("Z1")}, {"Level", S("L3")}, {"Width", N(0.9)}, {"Height", N(2.1)}}),
                              Rec({{"Mark", S("D3")}, {"Zone", S("Z2")}, {"Level", S("L2")}, {"Width", N(1.0)}, {"Height", N(2.0)}})};
  auto fields = [&]() {
    Field w = P("Width", 1);
    Field area = P("Area", 2); area.kind = FieldKind::Formula; area.formula = "Width * Height";
    Field share = P("Share", 2); share.kind = FieldKind::Percent; share.percentOf = "Area"; share.percentBy = "Zone";
    Field tag = P("Tag"); tag.kind = FieldKind::Combined; tag.separator = "-";
    CombinedPart a; a.field = "Level"; CombinedPart b; b.field = "Mark";
    tag.parts = {a, b};
    return std::vector<Field>{P("Mark"), w, area, share, tag};
  };
  auto order = [&](const char* key, bool desc) {
    ScheduleDef d;
    d.fields = fields();
    SortKey k; k.field = key; k.descending = desc;
    d.sort = {k};
    ScheduleResult r = BuildSchedule(d, recs);
    std::string s;
    for (const Row& x : r.rows) s += x.cells[0];
    return s;
  };
  d8test::Check(order("Width", false) == "D2D3D1" && order("Width", true) == "D1D3D2", "field sort: ascending on a numeric parameter: 0.9, 1.0, 1.2; descending the reverse");
  d8test::Check(order("Area", false) == "D2D3D1" && order("Area", true) == "D1D3D2", "field sort: a calculated field: 1.89, 2.0, 2.4");
  d8test::Check(order("Share", false) == "D2D1D3" && order("Share", true) == "D3D1D2", "field sort: a percentage field: 44.06, 55.94, 100 (not the order of the area)");
  d8test::Check(order("Tag", false) == "D1D3D2" && order("Tag", true) == "D2D3D1", "field sort: a combined field: L1-D1, L2-D3, L3-D2");
  d8test::Check(order("Mark", false) == "D1D2D3" && order("Mark", true) == "D3D2D1", "field sort: a text parameter in both directions");
  // columns
  ScheduleDef c;
  Field w = P("Width", 1);
  Field area = P("Area", 2); area.kind = FieldKind::Formula; area.formula = "Width * Height";
  c.fields = {P("Mark"), w, area};
  SortKey k; k.field = "Width";
  c.sort = {k};
  ScheduleResult r = BuildSchedule(c, recs);
  d8test::Check(Headings(c) == std::vector<std::string>({"Mark", "Width", "Area"}) && r.rows[0].cells == std::vector<std::string>({"D2", "0.9", "1.89"}) && r.rows[2].cells == std::vector<std::string>({"D1", "1.2", "2.40"}), "field order: columns Mark, Width, Area; first row D2, 0.9, 1.89");
  c.fields = {area, P("Mark"), w};
  r = BuildSchedule(c, recs);
  d8test::Check(Headings(c) == std::vector<std::string>({"Area", "Mark", "Width"}) && r.rows[0].cells == std::vector<std::string>({"1.89", "D2", "0.9"}), "field order: reordering the list reorders headings and cells: Area, Mark, Width");
  c.fields[1].hidden = true;
  r = BuildSchedule(c, recs);
  d8test::Check(Headings(c) == std::vector<std::string>({"Area", "Width"}) && r.rows[0].cells == std::vector<std::string>({"1.89", "0.9"}) && r.rows[0].cells.size() == 2, "field order: a hidden field has no heading and no cell");
}

// D8-ARCHICAD-SPLIT-0034 (narrowed): the values of a merged field's list are separated by line breaks when the separator is a new line.
// Four doors with widths 0.9, 0.9, 1.0, 1.0 collapse to one row. List with quantities and separator "\n": "0.9 (2)\n1.0 (2)"; without quantities "0.9\n1.0"; three
// distinct widths 0.9, 1.0, 1.1 give two line breaks "0.9\n1.0\n1.1" and none after the last value; one common width has no break "0.9"; the default separator
// stays ", " and the separator " / " gives "0.9 / 1.0".
D8_EXTRA_TEST(Sq8BimMergedListLineBreaks) {
  auto show = [](std::vector<double> w, const std::string& sep, bool qty) {
    std::vector<Record> recs;
    for (double x : w) recs.push_back(Rec({{"Type", S("D")}, {"Width", N(x)}}));
    ScheduleDef d;
    Field f = P("Width", 1);
    f.mergeAny = true;
    f.mergeShow = MergeShow::List;
    f.mergeAppendQuantity = qty;
    f.listSeparator = sep;
    d.fields = {P("Type"), f};
    d.itemize = false;
    ScheduleResult r = BuildSchedule(d, recs);
    return r.rows.size() == 1 ? r.rows[0].cells[1] : std::string("rows=") + std::to_string(r.rows.size());
  };
  d8test::Check(show({0.9, 0.9, 1.0, 1.0}, "\n", true) == "0.9 (2)\n1.0 (2)", "list breaks: values with quantities on separate lines");
  d8test::Check(show({0.9, 0.9, 1.0, 1.0}, "\n", false) == "0.9\n1.0", "list breaks: values without quantities on separate lines");
  d8test::Check(show({0.9, 1.0, 1.1}, "\n", false) == "0.9\n1.0\n1.1", "list breaks: three values have two line breaks and none after the last");
  d8test::Check(show({0.9, 0.9}, "\n", false) == "0.9" && show({0.9, 0.9}, "\n", true) == "0.9 (2)", "list breaks: one common value has no line break");
  d8test::Check(show({0.9, 0.9, 1.0, 1.0}, ", ", true) == "0.9 (2), 1.0 (2)" && show({0.9, 1.0}, " / ", false) == "0.9 / 1.0", "list breaks: other separators are used as given");
  const std::string two = show({1.0, 0.9, 1.0}, "\n", true);
  d8test::Check(two == "1.0 (2)\n0.9 (1)", "list breaks: values appear in the order of first occurrence");
}

// D8-ARCHICAD-SPLIT-0030 (narrowed): embodied energy per component layer is its volume times the material density times the material's energy indicator.
// Wall W: face 20 m2, opening 4 m2 -> 16 m2. Layers: concrete 0.2 m (3.2 m3, 2400 kg/m3 = 7680 kg, 1.1 MJ/kg = 8448 MJ), timber 0.05 m (0.8 m3, 500 kg/m3 = 400 kg,
// 8.5 MJ/kg = 3400 MJ), plaster 0.0125 m (0.2 m3, 1000 kg/m3, no energy indicator -> not evaluated). Floor F: face 10 m2, concrete 0.3 m = 3 m3, 7200 kg, 7920 MJ.
// Footers by material: concrete 16368 MJ (8448 + 7920), timber 3400, plaster not evaluated "-"; grand total 19768 MJ. A material with a carbon factor but no energy
// indicator has no energy, one with energy but no carbon has no carbon; an opening larger than the face leaves area 0 and energy 0; a layer of a material that is not
// in the list has no mass and no energy.
D8_EXTRA_TEST(Sq8BimTakeoffEmbodiedEnergy) {
  std::vector<MaterialDef> mats(4);
  mats[0].name = "Concrete"; mats[0].density = 2400; mats[0].hasEnergy = true; mats[0].energyPerKg = 1.1;
  mats[1].name = "Timber"; mats[1].density = 500; mats[1].hasEnergy = true; mats[1].energyPerKg = 8.5; mats[1].hasCarbon = false;
  mats[2].name = "Plaster"; mats[2].density = 1000; mats[2].hasCarbon = true; mats[2].carbonPerKg = 0.12;
  mats[3].name = "Glass"; mats[3].density = 2500; mats[3].hasEnergy = true; mats[3].energyPerKg = 15.0;
  LayeredElement w; w.id = "W"; w.category = "Wall"; w.faceArea = 20; w.openingArea = 4; w.layers = {{"Concrete", 0.2}, {"Timber", 0.05}, {"Plaster", 0.0125}};
  LayeredElement fl; fl.id = "F"; fl.category = "Slab"; fl.faceArea = 10; fl.layers = {{"Concrete", 0.3}};
  std::vector<Record> recs = TakeoffRecords({w, fl}, mats);
  d8test::Check(recs.size() == 4 && Near(recs[0]["Volume"].n, 3.2) && Near(recs[1]["Volume"].n, 0.8) && Near(recs[2]["Volume"].n, 0.2) && Near(recs[3]["Volume"].n, 3.0), "embodied energy: volumes 3.2, 0.8, 0.2 and 3.0 m3");
  d8test::Check(Near(recs[0]["EmbodiedEnergy"].n, 8448.0, 1e-6) && Near(recs[1]["EmbodiedEnergy"].n, 3400.0, 1e-6) && Near(recs[3]["EmbodiedEnergy"].n, 7920.0, 1e-6), "embodied energy: concrete 8448, timber 3400, slab concrete 7920 MJ");
  d8test::Check(!recs[2].count("EmbodiedEnergy") && Near(recs[2]["EmbodiedCarbon"].n, 24.0, 1e-9) && !recs[0].count("EmbodiedCarbon") && !recs[1].count("EmbodiedCarbon"), "embodied energy: plaster without an energy indicator has none (but its 24 kg carbon); concrete and timber have no carbon");
  ScheduleDef d;
  Field mat = P("Material");
  Field en = P("EmbodiedEnergy", 0); en.aggregate = Aggregate::Total;
  d.fields = {mat, en};
  SortKey k; k.field = "Material"; k.footer = true;
  d.sort = {k};
  d.grandTotal = true;
  ScheduleResult r = BuildSchedule(d, recs);
  const Row* conc = nullptr; const Row* tim = nullptr; const Row* pl = nullptr; const Row* grand = nullptr;
  for (const Row& x : r.rows) {
    if (x.kind == Row::GroupFooter && x.label == "Concrete") conc = &x;
    if (x.kind == Row::GroupFooter && x.label == "Timber") tim = &x;
    if (x.kind == Row::GroupFooter && x.label == "Plaster") pl = &x;
    if (x.kind == Row::GrandTotal) grand = &x;
  }
  d8test::Check(conc && conc->cells[1] == "16368" && tim && tim->cells[1] == "3400" && pl && pl->cells[1] == "-" && grand && grand->cells[1] == "19768", "embodied energy: footers concrete 16368, timber 3400, plaster not evaluated; grand total 19768 MJ");
  LayeredElement big; big.id = "B"; big.category = "Wall"; big.faceArea = 5; big.openingArea = 9; big.layers = {{"Glass", 0.1}};
  LayeredElement ghost; ghost.id = "G"; ghost.category = "Wall"; ghost.faceArea = 5; ghost.layers = {{"Unknown", 0.1}};
  std::vector<Record> extra = TakeoffRecords({big, ghost}, mats);
  d8test::Check(extra.size() == 2 && Near(extra[0]["Area"].n, 0.0) && Near(extra[0]["EmbodiedEnergy"].n, 0.0) && !extra[1].count("EmbodiedEnergy") && !extra[1].count("Mass"), "embodied energy: an opening larger than the face leaves 0; an unknown material has no energy and no mass");
}

}  // namespace
