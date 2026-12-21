// SQ16 interop squad: delimited text export of schedules and material takeoffs (bimdoc_calc.h: ExportDelimited, ExportOptions, BuildSchedule, TakeoffRecords).
//
// Row D8-REVIT-INTEROP-0009 (schedule or material takeoff exported to delimited text with chosen separators and header options) -> Sq16InteropScheduleDelimitedExport,
//                                                                                                                                Sq16InteropTakeoffDelimitedExport
//
// ORACLE. Delimited text as in RFC 4180 and its usual tab / semicolon / pipe variants: one line per row ending in LF, cells separated by the delimiter,
// a cell wrapped in the qualifier when a qualifier is chosen and a qualifier character inside a cell written twice, and (here) no escaping at all when no
// qualifier is chosen. The expected files are written out by hand in this file from the schedule rows worked out below; the exported text is also read back by
// a small parser written here (quoted cells may hold the delimiter, line breaks and doubled qualifiers). The decimal texts are the stored numbers rounded to
// the field's decimals, summed by hand:
//   doors (Level, Mark, Width): (L1, D1, 0.9) (L1, D2, 1.0) (L2, D3, 0.8), Width shown with 2 decimals and totalled; the field Note is hidden;
//   L1 total 0.9 + 1.0 = 1.90, L2 total 0.80, grand total 0.9 + 1.0 + 0.8 = 2.70; group header = the group value; group footer first cell = "<value>: <records>".
//   takeoff: wall W1 with a face of 10 m2 less a 2 m2 opening = 8 m2: brick 0.1 m thick = 0.8 m3 at 1800 kg/m3 = 1440 kg; insulation 0.05 m = 0.4 m3 at 30 kg/m3
//   = 12 kg; wall W2 of 5 m2 with brick 0.2 m = 1.0 m3 = 1800 kg; totals 0.8 + 0.4 + 1.0 = 2.20 m3 and 1440 + 12 + 1800 = 3252 kg.
//
// Clauses (Sq16InteropScheduleDelimitedExport):
//  x1 header row: the names of the visible fields in field order (a hidden field is left out), switched off by headerRow = false; with no rows and no header
//     the text is empty, with a header only the header line;
//  x2 delimiter: any single character (tab, comma, semicolon, pipe, space) between the cells, none after the last;
//  x3 qualifier: a character wrapping every cell with the same character doubled inside (quote and apostrophe tried; the other character stays as it is), or
//     none (qualifier 0: the text as it is);
//  x4 group rows (groupRows = true): header row with the group value in the first cell and the others empty, footer row with "<value>: <count>" in the first
//     cell and the totals in the total columns; with groupRows = false only the data rows and the grand total remain;
//  x5 the grand total row (label "Grand total" in the first cell when it is empty, the totals in their columns) is exported with or without group rows, and
//     only when the schedule has one;
//  x6 every line ends with a line feed; a cell with a tab, a line feed and quotes survives the export and the independent reader returns the same cell,
//     and every record of the file has one cell per visible field;
//  x7 the number of data lines equals the number of schedule data rows (3), the cells are the displayed values (0.90, 1.00).
// Clauses (Sq16InteropTakeoffDelimitedExport):
//  t1 a material takeoff schedule (Element, Material, Volume, Mass) exports its rows in the order of the elements and layers with the displayed volumes and
//     masses, the row count equals the number of element layers (3) and the grand total row carries 2.20 and 3252;
//  t4 the other takeoff columns (Category, Area, Thickness, Volume, Cost, Mass, EmbodiedCarbon, EmbodiedEnergy) carry the hand-worked numbers of every layer row, and a layer of
//     a material that is not in the list keeps its geometry and shows the field's not-evaluated text in the cost, mass and indicator cells;
//  t2 a different delimiter and no qualifier change only the separators, not the cells; the header line may be switched off;
//  t3 an opening area larger than the face leaves no volume: the row stays with 0.00 and 0 (no negative numbers), the totals do not change.
// ============================================================================================================================================
#include <string>
#include <vector>

#include "dino8/kernel/bimdoc_calc.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::bimdoc;

Field P(const std::string& name, int decimals = -1) {
  Field f;
  f.name = name;
  f.decimals = decimals;
  return f;
}

Record Rec(std::initializer_list<std::pair<const char*, Value>> kv) {
  Record r;
  for (const auto& p : kv) r[p.first] = p.second;
  return r;
}

using Table = std::vector<std::vector<std::string>>;

// The reader of the test: records separated by LF, cells by `delim`; with a qualifier a cell starts with it, ends with it, and a doubled qualifier inside is one
// character of the cell; without one the cell is the text up to the next delimiter or LF.
bool ReadBack(const std::string& text, char delim, char qual, Table& out) {
  out.clear();
  std::vector<std::string> row;
  std::string cell;
  size_t i = 0;
  const size_t n = text.size();
  while (i < n) {
    cell.clear();
    if (qual && text[i] == qual) {
      ++i;
      for (;;) {
        if (i >= n) return false;
        if (text[i] == qual) {
          if (i + 1 < n && text[i + 1] == qual) { cell.push_back(qual); i += 2; continue; }
          ++i;
          break;
        }
        cell.push_back(text[i++]);
      }
    } else {
      while (i < n && text[i] != delim && text[i] != '\n') cell.push_back(text[i++]);
    }
    row.push_back(cell);
    if (i >= n) return false;  // every line must end with LF
    if (text[i] == delim) { ++i; continue; }
    if (text[i] == '\n') { ++i; out.push_back(row); row.clear(); continue; }
    return false;
  }
  return row.empty();
}

std::vector<Record> Doors() {
  return {Rec({{"Level", Value::Of("L1")}, {"Mark", Value::Of("D1")}, {"Width", Value::Of(0.9)}, {"Note", Value::Of("n1")}}),
          Rec({{"Level", Value::Of("L1")}, {"Mark", Value::Of("D2")}, {"Width", Value::Of(1.0)}, {"Note", Value::Of("n2")}}),
          Rec({{"Level", Value::Of("L2")}, {"Mark", Value::Of("D3")}, {"Width", Value::Of(0.8)}, {"Note", Value::Of("n3")}})};
}

ScheduleDef DoorSchedule(bool grand) {
  ScheduleDef d;
  Field w = P("Width", 2);
  w.aggregate = Aggregate::Total;
  Field note = P("Note");
  note.hidden = true;
  d.fields = {P("Level"), P("Mark"), w, note};
  SortKey k;
  k.field = "Level";
  k.header = k.footer = true;
  d.sort = {k};
  d.grandTotal = grand;
  return d;
}

std::string Export(const ScheduleDef& d, const std::vector<Record>& recs, const ExportOptions& o) { return ExportDelimited(d, BuildSchedule(d, recs), o); }

}  // namespace

D8_EXTRA_TEST(Sq16InteropScheduleDelimitedExport) {
  using d8test::Check;
  const ScheduleDef d = DoorSchedule(true);
  const std::vector<Record> recs = Doors();
  // x1, x2, x3, x5, x7: tab, double quote, header row, no group rows, grand total.
  {
    ExportOptions o;
    const std::string want = "\"Level\"\t\"Mark\"\t\"Width\"\n\"L1\"\t\"D1\"\t\"0.90\"\n\"L1\"\t\"D2\"\t\"1.00\"\n\"L2\"\t\"D3\"\t\"0.80\"\n\"Grand total\"\t\"\"\t\"2.70\"\n";
    Check(Export(d, recs, o) == want, "x1/x3/x5/x7: header, three data rows with 2 decimals, grand total row; tab and double-quote qualifier; hidden Note left out");
    ExportOptions off = o;
    off.headerRow = false;
    const std::string want2 = want.substr(want.find('\n') + 1);
    Check(Export(d, recs, off) == want2, "x1: headerRow = false leaves exactly the header line out");
    // the schedule without grand total: no such row
    const ScheduleDef plain = DoorSchedule(false);
    const std::string want3 = want.substr(0, want.rfind("\"Grand total\""));
    Check(Export(plain, recs, o) == want3, "x5: without a grand total in the schedule there is no such row");
  }
  // x2: delimiters, no qualifier.
  {
    for (char delim : {'\t', ',', ';', '|', ' '}) {
      ExportOptions o;
      o.delimiter = delim;
      o.qualifier = 0;
      const std::string D(1, delim);
      const std::string want = "Level" + D + "Mark" + D + "Width\nL1" + D + "D1" + D + "0.90\nL1" + D + "D2" + D + "1.00\nL2" + D + "D3" + D + "0.80\nGrand total" + D + D + "2.70\n";
      Check(Export(d, recs, o) == want, (std::string("x2: delimiter '") + (delim == '\t' ? "TAB" : D) + "' without qualifier").c_str());
    }
  }
  // x4: group rows, semicolon, no qualifier, no header.
  {
    ExportOptions o;
    o.delimiter = ';';
    o.qualifier = 0;
    o.headerRow = false;
    o.groupRows = true;
    const std::string want = "L1;;\nL1;D1;0.90\nL1;D2;1.00\nL1: 2;;1.90\nL2;;\nL2;D3;0.80\nL2: 1;;0.80\nGrand total;;2.70\n";
    Check(Export(d, recs, o) == want, "x4: group header, data, footer ('L1: 2' and the total 1.90), second group, grand total");
    // with the quote qualifier and the header row
    ExportOptions q;
    q.groupRows = true;
    const std::string wantq = "\"Level\"\t\"Mark\"\t\"Width\"\n\"L1\"\t\"\"\t\"\"\n\"L1\"\t\"D1\"\t\"0.90\"\n\"L1\"\t\"D2\"\t\"1.00\"\n\"L1: 2\"\t\"\"\t\"1.90\"\n"
                              "\"L2\"\t\"\"\t\"\"\n\"L2\"\t\"D3\"\t\"0.80\"\n\"L2: 1\"\t\"\"\t\"0.80\"\n\"Grand total\"\t\"\"\t\"2.70\"\n";
    Check(Export(d, recs, q) == wantq, "x4: the same with header row and quote qualifier");
    // group rows off: only data and the grand total (checked above); on without any sort: no group lines at all
    ScheduleDef flat = d;
    flat.sort.clear();
    ExportOptions f;
    f.groupRows = true;
    f.qualifier = 0;
    f.delimiter = ',';
    Check(Export(flat, recs, f) == "Level,Mark,Width\nL1,D1,0.90\nL1,D2,1.00\nL2,D3,0.80\nGrand total,,2.70\n", "x4: without sort keys there are no group rows even when asked for");
  }
  // x3: the qualifier characters.
  {
    std::vector<Record> r2 = {Rec({{"Level", Value::Of("O'Brien \"x\"")}, {"Mark", Value::Of("D1")}, {"Width", Value::Of(0.9)}, {"Note", Value::Of("")}})};
    ScheduleDef plain = DoorSchedule(false);
    plain.sort.clear();
    ExportOptions q;
    q.delimiter = '|';
    q.qualifier = '\'';
    Check(Export(plain, r2, q) == "'Level'|'Mark'|'Width'\n'O''Brien \"x\"'|'D1'|'0.90'\n", "x3: apostrophe qualifier doubles the apostrophe and leaves the double quote alone");
    ExportOptions dq;
    Check(Export(plain, r2, dq) == "\"Level\"\t\"Mark\"\t\"Width\"\n\"O'Brien \"\"x\"\"\"\t\"D1\"\t\"0.90\"\n", "x3: double-quote qualifier doubles the double quotes and leaves the apostrophe alone");
    ExportOptions nq;
    nq.qualifier = 0;
    nq.delimiter = ',';
    Check(Export(plain, r2, nq) == "Level,Mark,Width\nO'Brien \"x\",D1,0.90\n", "x3: no qualifier: the text as it is");
  }
  // x6: a nasty cell and the independent reader.
  {
    const std::string nasty = std::string("a\"b\tc\nd");
    std::vector<Record> r3 = Doors();
    r3[1]["Mark"] = Value::Of(nasty);
    ExportOptions o;
    o.groupRows = true;
    const std::string text = Export(d, r3, o);
    Check(text.find("\"a\"\"b\tc\nd\"") != std::string::npos, "x6: the cell is written quoted with the quote doubled, tab and line feed inside");
    Table t;
    Check(ReadBack(text, '\t', '"', t), "x6: the reader takes the whole text apart (every line ends with a line feed)");
    bool widths = !t.empty(), found = false;
    for (const auto& row : t) {
      widths = widths && row.size() == 3;
      for (const auto& c : row) found = found || c == nasty;
    }
    Check(widths && found, "x6: every record has 3 cells and the nasty cell comes back unchanged");
    Check(t.size() == 9, "x6: header + 2 group headers + 3 data + 2 footers + grand total = 9 records");
    Check(!text.empty() && text.back() == '\n' && text.find("\r") == std::string::npos, "x6: LF line ends, no CR");
  }
  // x1: empty schedules.
  {
    const ScheduleDef plain = DoorSchedule(false);
    ExportOptions o;
    o.qualifier = 0;
    o.delimiter = ',';
    Check(Export(plain, {}, o) == "Level,Mark,Width\n", "x1: no rows: the header line only");
    o.headerRow = false;
    Check(Export(plain, {}, o).empty(), "x1: no rows and no header: empty text");
  }
  // x7: read back equals the displayed rows.
  {
    ExportOptions o;
    const std::string text = Export(d, recs, o);
    Table t;
    Check(ReadBack(text, '\t', '"', t) && t.size() == 5 && t[1] == std::vector<std::string>({"L1", "D1", "0.90"}) && t[3] == std::vector<std::string>({"L2", "D3", "0.80"}) &&
              t[4] == std::vector<std::string>({"Grand total", "", "2.70"}),
          "x7: the reader returns the displayed cells of the data rows and the grand total row");
  }
}

D8_EXTRA_TEST(Sq16InteropTakeoffDelimitedExport) {
  using d8test::Check;
  MaterialDef brick;
  brick.name = "Brick";
  brick.density = 1800;
  MaterialDef ins;
  ins.name = "Insulation";
  ins.density = 30;
  LayeredElement w1;
  w1.id = "W1";
  w1.category = "Wall";
  w1.faceArea = 10;
  w1.openingArea = 2;
  w1.layers = {{"Brick", 0.1}, {"Insulation", 0.05}};
  LayeredElement w2;
  w2.id = "W2";
  w2.category = "Wall";
  w2.faceArea = 5;
  w2.layers = {{"Brick", 0.2}};
  ScheduleDef d;
  Field vol = P("Volume", 2);
  vol.aggregate = Aggregate::Total;
  Field mass = P("Mass", 0);
  mass.aggregate = Aggregate::Total;
  d.fields = {P("Element"), P("Material"), vol, mass};
  d.grandTotal = true;
  const std::vector<Record> recs = TakeoffRecords({w1, w2}, {brick, ins});
  Check(recs.size() == 3, "t1: three element layers give three takeoff records");
  ExportOptions o;
  const std::string want = "\"Element\"\t\"Material\"\t\"Volume\"\t\"Mass\"\n\"W1\"\t\"Brick\"\t\"0.80\"\t\"1440\"\n\"W1\"\t\"Insulation\"\t\"0.40\"\t\"12\"\n"
                           "\"W2\"\t\"Brick\"\t\"1.00\"\t\"1800\"\n\"Grand total\"\t\"\"\t\"2.20\"\t\"3252\"\n";
  Check(Export(d, recs, o) == want, "t1: takeoff rows with volumes and masses, grand total 2.20 and 3252");
  Table t;
  Check(ReadBack(Export(d, recs, o), '\t', '"', t) && t.size() == 1 + 3 + 1 && t[0].size() == 4, "t1: header + 3 rows + grand total, 4 cells each");
  // t2: another delimiter, no qualifier, no header.
  ExportOptions semi;
  semi.delimiter = ';';
  semi.qualifier = 0;
  semi.headerRow = false;
  Check(Export(d, recs, semi) == "W1;Brick;0.80;1440\nW1;Insulation;0.40;12\nW2;Brick;1.00;1800\nGrand total;;2.20;3252\n", "t2: semicolons, no qualifier, no header: the same cells");
  // t3: an opening larger than the face.
  LayeredElement w3 = w2;
  w3.id = "W3";
  w3.faceArea = 1;
  w3.openingArea = 4;
  const std::vector<Record> recs3 = TakeoffRecords({w1, w2, w3}, {brick, ins});
  Check(Export(d, recs3, semi) == "W1;Brick;0.80;1440\nW1;Insulation;0.40;12\nW2;Brick;1.00;1800\nW3;Brick;0.00;0\nGrand total;;2.20;3252\n", "t3: an opening beyond the face leaves a 0.00 / 0 row and the totals unchanged");
  // t4: the other takeoff columns, worked by hand. Brick: 200 per m3, 0.2 kg CO2e and 3 MJ per kg; insulation: 100 per m3, 1.5 kg CO2e and 40 MJ per kg.
  //   W1 brick: area 10 - 2 = 8, thickness 0.1, volume 0.8, cost 160, mass 1440, carbon 1440 * 0.2 = 288, energy 1440 * 3 = 4320
  //   W1 insulation: area 8, thickness 0.05, volume 0.4, cost 40, mass 12, carbon 12 * 1.5 = 18, energy 12 * 40 = 480
  //   W2 brick: area 5, thickness 0.2, volume 1.0, cost 200, mass 1800, carbon 360, energy 5400.
  brick.costPerM3 = 200;
  brick.hasCarbon = true;
  brick.carbonPerKg = 0.2;
  brick.hasEnergy = true;
  brick.energyPerKg = 3;
  ins.costPerM3 = 100;
  ins.hasCarbon = true;
  ins.carbonPerKg = 1.5;
  ins.hasEnergy = true;
  ins.energyPerKg = 40;
  ScheduleDef d4;
  d4.fields = {P("Element"), P("Category"), P("Area", 1), P("Thickness", 2), P("Volume", 1), P("Cost", 0), P("Mass", 0), P("EmbodiedCarbon", 0), P("EmbodiedEnergy", 0)};
  const std::vector<Record> recs4 = TakeoffRecords({w1, w2}, {brick, ins});
  Check(Export(d4, recs4, semi) == "W1;Wall;8.0;0.10;0.8;160;1440;288;4320\nW1;Wall;8.0;0.05;0.4;40;12;18;480\nW2;Wall;5.0;0.20;1.0;200;1800;360;5400\n",
        "t4: area, thickness, volume, cost, mass, embodied carbon and energy of every layer row");
  // A layer of a material that is not in the list has no cost, mass or indicators: those cells show the schedule's not-evaluated text, the geometry columns stay.
  LayeredElement w4 = w2;
  w4.id = "W4";
  w4.layers = {{"Mystery", 0.3}};
  for (Field& f : d4.fields) f.notEvaluated = "n/a";
  Check(Export(d4, TakeoffRecords({w4}, {brick, ins}), semi) == "W4;Wall;5.0;0.30;1.5;n/a;n/a;n/a;n/a\n",
        "t4: a layer of an unknown material keeps its geometry and shows the chosen not-evaluated text for cost, mass and indicators");
}
