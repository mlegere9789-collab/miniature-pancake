// SQ14 interop squad: the structure above the DXF pair stream (dxf_doc.h): the TABLES section, the OBJECTS heap order and object ownership.
//
// Row D8-AUTOCAD-DWGFID-0109 (TABLES round trip: APPID, BLOCK_RECORD, DIMSTYLE, LAYER, LTYPE, STYLE, UCS, VIEW, VPORT)
//   -> Sq14InteropDxfTablesBuildAndParse, Sq14InteropDxfTablesRoundTripThroughFiles
// Row D8-AUTOCAD-DWGFID-0179 (OBJECTS stored as a heap, every owner before the objects it owns, starting with the named object dictionary)
//   -> Sq14InteropDxfObjectsHeapOrder
// Row D8-AUTOCAD-DWGFID-0180 (object ownership preserved, class names for application-defined object types)
//   -> Sq14InteropDxfObjectOwnership
//
// ORACLE. The public DXF reference. TABLES: "0 TABLE, 2 <name>", the table's own handle / owner / subclass marker groups (5, 330, 100 AcDbSymbolTable)
// from release 13 on, "70 <number of entries>", the entries each starting with "0 <name>", "0 ENDTAB"; the nine table names; the entry groups are
// opaque to the container and keep their order and repeated codes (LTYPE dash lengths 49, 74). OBJECTS: every object has a handle (5) and a soft owner
// handle (330); the named object dictionary is the DICTIONARY whose owner is 0 and lists its entries as "3 <name>, 350 <handle>" (360 for hard
// ownership), the owned object's own 330 is the dictionary's handle; an object may be owned by an entity (the handle of an entity), a symbol table
// record or another object; objects of an application-defined type are declared in CLASSES by a CLASS record (1 = DXF record name, 2 = C++ class name,
// 3 = application name). The expected sequences below are written by hand from those rules (the derivations are in the comments), the scanners of the
// support header read the files, and the kernel's own ordering is judged by a separate property check (owners first) as well as by the hand-made order.
//
// Clauses:
//  tb1 BuildTablesSection writes TABLE, name, header groups, a 70 count equal to the number of entries (0 for an empty table), the entries and ENDTAB, per
//      table in the order given; nothing for no tables; the nine names are the only ones accepted; an entry of another type, a 70 in the header, an
//      unknown name are refused;
//  tb2 ParseTablesSection is the inverse (header without the 70, entries with all their groups in order, repeated codes kept) and refuses a missing, repeated,
//      non numeric, negative, too small or too large count, a missing ENDTAB, an entry of another type, an unknown table name, a stray group before the first
//      TABLE, a record that is not TABLE;
//  tb3 the nine tables written in a non standard order survive a file round trip in ASCII and binary for R12, 2000 and 2018 flavours (entries equal group by
//      group, doubles by value); the file lists the tables in the given order, one count each; Write refuses a TABLES section whose count is wrong;
//  ob1 OrderObjects puts the root first and every object after its owner, the other objects in input order (by hand: C, 1D, 1C, 1A, 1B, 1E for the sample);
//      an already ordered list is unchanged; an owner that is not an object (entity, table entry) constrains nothing; a 3000 object chain reverses exactly;
//  ob2 refusals: no root, two roots, a non dictionary with owner 0, duplicate handle, no handle, ownership cycle, self ownership; an empty list is fine;
//  ob3 IsObjectHeapOrdered: true for the ordered sample, false when the root is not first or an owner follows its object;
//  ob4 Write puts OBJECTS in heap order by default, keeps the given order with order_objects off, in ASCII and binary, and a file reads back in the
//      order it was written; releases without OBJECTS drop the section;
//  ow1 a valid file keeps owner and dictionary entries of every object through a round trip (ASCII and binary, four releases), CLASS records included;
//  ow2 refused: an owner handle defined nowhere, an object with no owner, a dictionary entry (350 or 360) that is not an object or is owned by another
//      object, a handle used twice (entity and object), an object type that is not standard and has no CLASS (also when the CLASS has no C++ name, an empty
//      one, or names another type); accepted: owners that are entities, table entries (also the table's own handle), objects, "0"; the standard types need no CLASS;
//  ow3 releases without OBJECTS and CLASSES (R12) accept the same content because the sections are not written.
// ============================================================================================================================================
#include <algorithm>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"
#include "sq14_interop_dxf_support.h"
#include "test_registry.h"

namespace {

namespace dxf = dino8::kernel::dxf;
using dino8::kernel::Result;
using dxf::Group;
using dxf::Record;
using sq14d::AsciiPairs;
using sq14d::BinaryPairs;
using sq14d::Pair;
using sq14d::SameGroups;
using sq14d::TempPath;

bool Ok(Result r) { return r == Result::Ok; }

std::vector<Pair> ToPairs(const std::vector<Group>& g) {
  std::vector<Pair> p;
  for (const Group& x : g) p.emplace_back(x.code, x.value);
  return p;
}

dxf::Section Sec(const std::string& name, const std::vector<Pair>& pairs) {
  dxf::Section s;
  s.name = name;
  for (const Pair& p : pairs) s.groups.push_back({p.first, p.second});
  return s;
}

Record R(const std::vector<Pair>& pairs) {
  Record r;
  for (const Pair& p : pairs) r.push_back({p.first, p.second});
  return r;
}

// ---- tables -------------------------------------------------------------------------------------------------------------------------------
dxf::Table MakeTable(const std::string& name, bool withHandles, const std::vector<std::vector<Pair>>& entries) {
  dxf::Table t;
  t.name = name;
  if (withHandles) {
    static int next = 1;
    t.header = {{5, std::to_string(next++ + 100)}, {330, "0"}, {100, "AcDbSymbolTable"}};
  }
  for (const auto& e : entries) {
    Record r = {{0, name}};
    for (const Pair& p : e) r.push_back({p.first, p.second});
    t.entries.push_back(r);
  }
  return t;
}

// The nine tables with entries made of the usual groups of their records (codes from the reference).
std::vector<dxf::Table> NineTables(bool withHandles) {
  std::vector<dxf::Table> t;
  t.push_back(MakeTable("VPORT", withHandles,
                        {{{2, "*ACTIVE"}, {70, "0"}, {10, "0"}, {20, "0"}, {11, "1"}, {21, "1"}, {12, "0.5"}, {22, "0.25"}, {13, "0"}, {23, "0"}, {14, "10"}, {24, "10"}, {15, "10"},
                          {25, "10"}, {16, "0"}, {26, "0"}, {36, "1"}, {17, "0"}, {27, "0"}, {37, "0"}, {40, "287.5"}, {41, "1.5"}, {42, "50"}, {43, "0"}, {44, "0"}, {50, "0"},
                          {51, "0"}, {71, "0"}, {72, "100"}, {73, "1"}, {74, "3"}, {75, "0"}, {76, "0"}, {77, "0"}, {78, "0"}}}));
  t.push_back(MakeTable("LTYPE", withHandles,
                        {{{2, "CONTINUOUS"}, {70, "0"}, {3, "Solid line"}, {72, "65"}, {73, "0"}, {40, "0"}},
                         {{2, "DASHED"}, {70, "0"}, {3, "Dashed __ __ __"}, {72, "65"}, {73, "2"}, {40, "0.75"}, {49, "0.5"}, {74, "0"}, {49, "-0.25"}, {74, "0"}}}));
  t.push_back(MakeTable("LAYER", withHandles,
                        {{{2, "0"}, {70, "0"}, {62, "7"}, {6, "CONTINUOUS"}, {290, "1"}},
                         {{2, "WALLS"}, {70, "4"}, {62, "-3"}, {6, "DASHED"}, {290, "0"}},
                         {{2, "Gr\xC3\xBC" "n"}, {70, "0"}, {62, "3"}, {6, "CONTINUOUS"}, {290, "1"}}}));
  t.push_back(MakeTable("STYLE", withHandles, {{{2, "STANDARD"}, {70, "0"}, {40, "0"}, {41, "1"}, {50, "0"}, {71, "0"}, {42, "0.2"}, {3, "txt"}, {4, ""}}}));
  t.push_back(MakeTable("VIEW", withHandles,
                        {{{2, "PLAN"}, {70, "0"}, {40, "30"}, {10, "5"}, {20, "6"}, {41, "40"}, {11, "0"}, {21, "0"}, {31, "1"}, {12, "0"}, {22, "0"}, {32, "0"}, {42, "50"}, {43, "0"},
                          {44, "0"}, {50, "0"}, {71, "0"}}}));
  t.push_back(MakeTable("UCS", withHandles, {{{2, "SITE"}, {70, "0"}, {10, "100"}, {20, "200"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}, {12, "0"}, {22, "1"}, {32, "0"}}}));
  t.push_back(MakeTable("APPID", withHandles, {{{2, "ACAD"}, {70, "0"}}, {{2, "DINO8"}, {70, "0"}}}));
  t.push_back(MakeTable("DIMSTYLE", withHandles,
                        {{{105, "27"}, {2, "STANDARD"}, {70, "0"}, {41, "0.18"}, {42, "0.0625"}, {43, "0.38"}, {44, "0.18"}, {140, "0.18"}, {141, "0.09"}, {147, "0.09"}, {77, "1"},
                          {78, "8"}, {271, "4"}, {340, "11"}}}));
  t.push_back(MakeTable("BLOCK_RECORD", withHandles, {{{5, "1F"}, {2, "*MODEL_SPACE"}, {340, "22"}}, {{5, "20"}, {2, "*PAPER_SPACE"}, {340, "1E"}}, {{5, "3A"}, {2, "DOOR"}, {340, "0"}}}));
  return t;
}

bool SameTables(const std::vector<dxf::Table>& a, const std::vector<dxf::Table>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i].name != b[i].name || !SameGroups(a[i].header, b[i].header) || a[i].entries.size() != b[i].entries.size()) return false;
    for (size_t k = 0; k < a[i].entries.size(); ++k) {
      if (!SameGroups(a[i].entries[k], b[i].entries[k])) return false;
    }
  }
  return true;
}

D8_EXTRA_TEST(Sq14InteropDxfTablesBuildAndParse) {
  // tb1: a LAYER table with two entries, by hand.
  dxf::Table layer;
  layer.name = "LAYER";
  layer.header = {{5, "2"}, {330, "0"}, {100, "AcDbSymbolTable"}};
  layer.entries = {R({{0, "LAYER"}, {2, "0"}, {70, "0"}, {62, "7"}}), R({{0, "LAYER"}, {2, "WALLS"}, {70, "1"}, {62, "1"}})};
  dxf::Section out;
  std::string err;
  const bool built = dxf::BuildTablesSection({layer}, out, &err);
  const std::vector<Pair> want = {{0, "TABLE"}, {2, "LAYER"}, {5, "2"}, {330, "0"}, {100, "AcDbSymbolTable"}, {70, "2"}, {0, "LAYER"}, {2, "0"}, {70, "0"}, {62, "7"},
                                  {0, "LAYER"}, {2, "WALLS"}, {70, "1"}, {62, "1"}, {0, "ENDTAB"}};
  d8test::Check(built && out.name == "TABLES" && ToPairs(out.groups) == want, "tables: a LAYER table is TABLE, name, its header groups, a 70 count of 2, the entries in order and ENDTAB");
  // Empty table, no tables, two tables in the given order.
  dxf::Table empty;
  empty.name = "STYLE";
  dxf::Section out2, out3, out4;
  const bool b2 = dxf::BuildTablesSection({empty}, out2);
  const bool b3 = dxf::BuildTablesSection({}, out3);
  dxf::Table ltype;
  ltype.name = "LTYPE";
  ltype.entries = {R({{0, "LTYPE"}, {2, "CONTINUOUS"}})};
  const bool b4 = dxf::BuildTablesSection({ltype, empty}, out4);
  d8test::Check(b2 && ToPairs(out2.groups) == std::vector<Pair>({{0, "TABLE"}, {2, "STYLE"}, {70, "0"}, {0, "ENDTAB"}}) && b3 && out3.groups.empty() && out3.name == "TABLES",
                "tables: an empty table has a count of 0 and no entries, no tables make an empty TABLES section");
  d8test::Check(b4 && ToPairs(out4.groups) == std::vector<Pair>({{0, "TABLE"}, {2, "LTYPE"}, {70, "1"}, {0, "LTYPE"}, {2, "CONTINUOUS"}, {0, "ENDTAB"},
                                                                    {0, "TABLE"}, {2, "STYLE"}, {70, "0"}, {0, "ENDTAB"}}),
                "tables: several tables come out in the order given, each with its own count");
  // 10 entries give a count of 10 (not a count of digits or of groups).
  dxf::Table ten;
  ten.name = "APPID";
  for (int i = 0; i < 10; ++i) ten.entries.push_back(R({{0, "APPID"}, {2, "A" + std::to_string(i)}, {70, "0"}}));
  dxf::Section out5;
  d8test::Check(dxf::BuildTablesSection({ten}, out5) && out5.groups[2] == Group{70, "10"} && out5.groups.size() == 3 + 30 + 1, "tables: ten entries give a count of 10");
  // The nine names, and only them.
  const char* names[] = {"APPID", "BLOCK_RECORD", "DIMSTYLE", "LAYER", "LTYPE", "STYLE", "UCS", "VIEW", "VPORT"};
  bool all = true;
  for (const char* n : names) all = all && dxf::IsTableName(n);
  d8test::Check(all && !dxf::IsTableName("layer") && !dxf::IsTableName("") && !dxf::IsTableName("LAYERS") && !dxf::IsTableName("TABLE") && !dxf::IsTableName("BLOCK") && !dxf::IsTableName("VPORTS") &&
                    !dxf::IsTableName("APP"),
                "tables: the nine table names are recognised, near names are not");
  // Refusals when building.
  dxf::Table unknown = layer;
  unknown.name = "FOO";
  dxf::Table wrongEntry = layer;
  wrongEntry.entries.push_back(R({{0, "STYLE"}, {2, "X"}}));
  dxf::Table withSeventy = layer;
  withSeventy.header.push_back({70, "2"});
  dxf::Table noType = layer;
  noType.entries.push_back(R({{2, "X"}}));
  dxf::Table emptyEntry = layer;
  emptyEntry.entries.push_back(Record());
  dxf::Section sink;
  std::string e1, e2, e3;
  d8test::Check(!dxf::BuildTablesSection({unknown}, sink, &e1) && !e1.empty() && !dxf::BuildTablesSection({wrongEntry}, sink, &e2) && !e2.empty() && !dxf::BuildTablesSection({withSeventy}, sink, &e3) && !e3.empty() &&
                    !dxf::BuildTablesSection({noType}, sink) && !dxf::BuildTablesSection({emptyEntry}, sink) && !dxf::BuildTablesSection({layer, unknown}, sink),
                "tables: an unknown table, an entry of another type or without a type, an empty entry and a 70 in the header are refused with a message");

  // tb2: parse by hand.
  const dxf::Section hand = Sec("TABLES", {{0, "TABLE"}, {2, "LTYPE"}, {5, "5"}, {70, "2"}, {0, "LTYPE"}, {2, "A"}, {49, "0.5"}, {49, "-0.25"}, {0, "LTYPE"}, {2, "B"}, {0, "ENDTAB"},
                                           {0, "TABLE"}, {2, "APPID"}, {70, "0"}, {0, "ENDTAB"}});
  std::vector<dxf::Table> parsed;
  const bool pok = dxf::ParseTablesSection(hand, parsed, &err);
  d8test::Check(pok && parsed.size() == 2 && parsed[0].name == "LTYPE" && parsed[0].header == std::vector<Group>({{5, "5"}}) && parsed[0].entries.size() == 2 &&
                    parsed[0].entries[0] == R({{0, "LTYPE"}, {2, "A"}, {49, "0.5"}, {49, "-0.25"}}) && parsed[0].entries[1] == R({{0, "LTYPE"}, {2, "B"}}) && parsed[1].name == "APPID" && parsed[1].header.empty() &&
                    parsed[1].entries.empty(),
                "tables: parsing gives names, headers without the 70, entries with repeated codes in order, and empty tables");
  // The count may stand before the other header groups.
  std::vector<dxf::Table> parsed2;
  d8test::Check(dxf::ParseTablesSection(Sec("TABLES", {{0, "TABLE"}, {2, "STYLE"}, {70, "0"}, {100, "AcDbSymbolTable"}, {0, "ENDTAB"}}), parsed2) && parsed2[0].header == std::vector<Group>({{100, "AcDbSymbolTable"}}),
                "tables: the 70 count may stand anywhere among the header groups");
  std::vector<dxf::Table> none;
  d8test::Check(dxf::ParseTablesSection(Sec("TABLES", {}), none) && none.empty(), "tables: an empty TABLES section has no tables");
  // build -> parse -> build is the identity on the nine tables.
  const std::vector<dxf::Table> nine = NineTables(true);
  dxf::Section s9, s9b;
  std::vector<dxf::Table> back9;
  const bool rt = dxf::BuildTablesSection(nine, s9) && dxf::ParseTablesSection(s9, back9) && SameTables(nine, back9) && dxf::BuildTablesSection(back9, s9b) && ToPairs(s9.groups) == ToPairs(s9b.groups);
  d8test::Check(rt && back9.size() == 9, "tables: the nine tables build, parse back equal, and build to the same groups again");

  struct BadCase { const char* what; std::vector<Pair> groups; };
  const BadCase bads[] = {
      {"count missing", {{0, "TABLE"}, {2, "LAYER"}, {0, "ENDTAB"}}},
      {"count repeated", {{0, "TABLE"}, {2, "LAYER"}, {70, "0"}, {70, "0"}, {0, "ENDTAB"}}},
      {"count not numeric", {{0, "TABLE"}, {2, "LAYER"}, {70, "x"}, {0, "ENDTAB"}}},
      {"count negative", {{0, "TABLE"}, {2, "LAYER"}, {70, "-1"}, {0, "ENDTAB"}}},
      {"count too large", {{0, "TABLE"}, {2, "LAYER"}, {70, "2"}, {0, "LAYER"}, {2, "0"}, {0, "ENDTAB"}}},
      {"count too small", {{0, "TABLE"}, {2, "LAYER"}, {70, "0"}, {0, "LAYER"}, {2, "0"}, {0, "ENDTAB"}}},
      {"no ENDTAB", {{0, "TABLE"}, {2, "LAYER"}, {70, "1"}, {0, "LAYER"}, {2, "0"}}},
      {"entry of another type", {{0, "TABLE"}, {2, "LAYER"}, {70, "1"}, {0, "STYLE"}, {2, "0"}, {0, "ENDTAB"}}},
      {"unknown table", {{0, "TABLE"}, {2, "FOO"}, {70, "0"}, {0, "ENDTAB"}}},
      {"table without name", {{0, "TABLE"}, {70, "0"}, {0, "ENDTAB"}}},
      {"stray group first", {{2, "LAYER"}, {0, "TABLE"}, {2, "LAYER"}, {70, "0"}, {0, "ENDTAB"}}},
      {"record that is not TABLE", {{0, "LAYER"}, {2, "0"}}},
      {"ENDTAB without TABLE", {{0, "ENDTAB"}}},
      {"second table unterminated", {{0, "TABLE"}, {2, "LAYER"}, {70, "0"}, {0, "ENDTAB"}, {0, "TABLE"}, {2, "STYLE"}, {70, "0"}}}};
  int accepted = 0;
  for (const BadCase& b : bads) {
    std::vector<dxf::Table> t;
    std::string m;
    if (dxf::ParseTablesSection(Sec("TABLES", b.groups), t, &m) || m.empty()) ++accepted;
  }
  d8test::Check(accepted == 0, "tables: a missing, repeated, non numeric, negative, too small or too large count, a missing ENDTAB, a foreign entry, an unknown or unnamed table and stray groups are refused with a message");
  d8test::Check([&] { std::vector<dxf::Table> t; return dxf::ParseTablesSection(Sec("TABLES", {{0, "TABLE"}, {2, "LAYER"}, {70, "2147483647"}, {0, "ENDTAB"}}), t); }() == false &&
                    [&] { std::vector<dxf::Table> t; return dxf::ParseTablesSection(Sec("TABLES", {{0, "TABLE"}, {2, "LAYER"}, {70, " 0 "}, {0, "ENDTAB"}}), t); }() == true,
                "tables: a count that matches nothing is refused, a padded 0 is a 0");
}

D8_EXTRA_TEST(Sq14InteropDxfTablesRoundTripThroughFiles) {
  struct Flavour { const char* version; bool handles; bool binary; };
  const Flavour flavours[] = {{"AC1009", false, false}, {"AC1009", false, true}, {"AC1015", true, false}, {"AC1015", true, true}, {"AC1032", true, false}, {"AC1032", true, true}};
  int badWrite = 0, badBack = 0, badOrder = 0, badCount = 0;
  for (const Flavour& f : flavours) {
    std::vector<dxf::Table> tables = NineTables(f.handles);
    std::reverse(tables.begin(), tables.end());  // BLOCK_RECORD first ... VPORT last: not the usual order
    dxf::File file;
    file.version = f.version;
    dxf::Section ts;
    if (!dxf::BuildTablesSection(tables, ts)) {
      ++badWrite;
      continue;
    }
    file.sections.push_back(ts);
    const std::string path = TempPath("tables_file.dxf");
    dxf::WriteOptions wo;
    wo.binary = f.binary;
    if (!Ok(dxf::Write(path, file, wo))) {
      ++badWrite;
      continue;
    }
    dxf::File back;
    std::vector<dxf::Table> parsed;
    if (!Ok(dxf::Read(path, back)) || !back.Find("TABLES") || !dxf::ParseTablesSection(*back.Find("TABLES"), parsed) || !SameTables(tables, parsed)) ++badBack;
    // The scanner's view of the file.
    const std::string bytes = sq14d::ReadBytes(path);
    bool ok = false;
    const std::vector<Pair> pairs = f.binary ? BinaryPairs(bytes, std::string(f.version) == "AC1009", ok) : AsciiPairs(bytes, ok);
    if (!ok) {
      ++badOrder;
      continue;
    }
    std::vector<std::string> order;
    std::vector<int> counts;
    int endtabs = 0;
    for (size_t i = 0; i + 1 < pairs.size(); ++i) {
      if (pairs[i] == Pair(0, "TABLE") && pairs[i + 1].first == 2) order.push_back(pairs[i + 1].second);
      if (pairs[i] == Pair(0, "ENDTAB")) ++endtabs;
    }
    // The 70 that follows the TABLE record's header groups: first 70 after each TABLE.
    for (size_t i = 0; i < pairs.size(); ++i) {
      if (pairs[i] != Pair(0, "TABLE")) continue;
      for (size_t k = i + 1; k < pairs.size(); ++k) {
        if (pairs[k].first == 70) { counts.push_back(std::atoi(pairs[k].second.c_str())); break; }
      }
    }
    const std::vector<std::string> expectOrder = {"BLOCK_RECORD", "DIMSTYLE", "APPID", "UCS", "VIEW", "STYLE", "LAYER", "LTYPE", "VPORT"};
    const std::vector<int> expectCounts = {3, 1, 2, 1, 1, 1, 3, 2, 1};
    if (order != expectOrder || endtabs != 9) ++badOrder;
    if (counts != expectCounts) ++badCount;
  }
  d8test::Check(badWrite == 0, "tables file: the nine tables are written in R12, 2000 and 2018 flavours, ASCII and binary");
  d8test::Check(badBack == 0, "tables file: reading back and parsing gives the same nine tables, group by group (doubles by value)");
  d8test::Check(badOrder == 0 && badCount == 0, "tables file: the file lists the tables in the order given with one ENDTAB each and counts 3, 1, 2, 1, 1, 1, 3, 2, 1");
  // The count is by value in binary: group 70 of an entry is an int16, 290 a boolean, 105 and 340 text.
  // Write refuses a TABLES section that does not parse: wrong count, foreign entry, unknown table.
  dxf::File badFile;
  badFile.version = "AC1015";
  badFile.sections.push_back(Sec("TABLES", {{0, "TABLE"}, {2, "LAYER"}, {70, "2"}, {0, "LAYER"}, {2, "0"}, {0, "ENDTAB"}}));
  dxf::File badFile2;
  badFile2.version = "AC1015";
  badFile2.sections.push_back(Sec("TABLES", {{0, "TABLE"}, {2, "LAYER"}, {70, "1"}, {0, "STYLE"}, {2, "0"}, {0, "ENDTAB"}}));
  dxf::File badFile3;
  badFile3.version = "AC1015";
  badFile3.sections.push_back(Sec("TABLES", {{0, "TABLE"}, {2, "FOO"}, {70, "0"}, {0, "ENDTAB"}}));
  dxf::File goodFile;
  goodFile.version = "AC1015";
  goodFile.sections.push_back(Sec("TABLES", {{0, "TABLE"}, {2, "LAYER"}, {70, "1"}, {0, "LAYER"}, {2, "0"}, {0, "ENDTAB"}}));
  d8test::Check(!Ok(dxf::Write(TempPath("tables_bad.dxf"), badFile)) && !Ok(dxf::Write(TempPath("tables_bad.dxf"), badFile2)) && !Ok(dxf::Write(TempPath("tables_bad.dxf"), badFile3)) &&
                    Ok(dxf::Write(TempPath("tables_bad.dxf"), goodFile)),
                "tables file: Write refuses a TABLES section with a wrong count, a foreign entry or an unknown table and writes a good one");
  // A foreign file with a table of every kind and other sections around it (other group order inside entries kept).
  const std::string foreign = sq14d::AscText({{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1009"}, {0, "ENDSEC"}, {0, "SECTION"}, {2, "TABLES"}, {0, "TABLE"}, {2, "LTYPE"}, {70, "1"}, {0, "LTYPE"}, {2, "DASHDOT"},
                                              {70, "64"}, {3, "Dash dot"}, {72, "65"}, {73, "4"}, {40, "1.0"}, {49, "0.5"}, {49, "-0.25"}, {49, "0"}, {49, "-0.25"}, {0, "ENDTAB"}, {0, "ENDSEC"}, {0, "EOF"}});
  sq14d::WriteBytes(TempPath("tables_foreign.dxf"), foreign);
  dxf::File fg;
  std::vector<dxf::Table> fgt;
  d8test::Check(Ok(dxf::Read(TempPath("tables_foreign.dxf"), fg)) && fg.Find("TABLES") && dxf::ParseTablesSection(*fg.Find("TABLES"), fgt) && fgt.size() == 1 && fgt[0].entries.size() == 1 &&
                    ToPairs(fgt[0].entries[0]) == std::vector<Pair>({{0, "LTYPE"}, {2, "DASHDOT"}, {70, "64"}, {3, "Dash dot"}, {72, "65"}, {73, "4"}, {40, "1.0"}, {49, "0.5"}, {49, "-0.25"}, {49, "0"}, {49, "-0.25"}}),
                "tables file: a foreign LTYPE entry with four repeated 49 groups is read with every group in order");
}

// ---- objects ------------------------------------------------------------------------------------------------------------------------------
Record Obj(const std::string& type, const std::string& handle, const std::string& owner) { return R({{0, type}, {5, handle}, {330, owner}}); }

std::string HandleOf(const Record& r) {
  for (const Group& g : r) {
    if (g.code == 5) return g.value;
  }
  return "";
}

std::vector<std::string> Handles(const std::vector<Record>& v) {
  std::vector<std::string> h;
  for (const Record& r : v) h.push_back(HandleOf(r));
  return h;
}

// Independent check: first is the dictionary with owner 0, every owner that is an object comes before the object, same handles as the input.
bool HeapProperty(const std::vector<Record>& in, const std::vector<Record>& out) {
  if (in.size() != out.size() || out.empty()) return false;
  std::vector<std::string> a = Handles(in), b = Handles(out);
  std::sort(a.begin(), a.end());
  std::sort(b.begin(), b.end());
  if (a != b) return false;
  if (out[0][0].value != "DICTIONARY") return false;
  std::set<std::string> seen;
  std::set<std::string> all(b.begin(), b.end());
  for (const Record& r : out) {
    std::string owner;
    for (const Group& g : r) {
      if (g.code == 330) owner = g.value;
    }
    if (all.count(owner) != 0 && seen.count(owner) == 0) return false;
    seen.insert(HandleOf(r));
  }
  return true;
}

std::vector<Record> SampleObjects() {
  // C is the named object dictionary; 1A a dictionary in it; 1B in 1A; 1C in C; 1D owned by the entity 2F; 1E in 1B.
  return {Obj("XRECORD", "1E", "1B"), Obj("XRECORD", "1B", "1A"), Obj("XRECORD", "1D", "2F"), Obj("XRECORD", "1C", "C"), Obj("DICTIONARY", "C", "0"), Obj("DICTIONARY", "1A", "C")};
}

D8_EXTRA_TEST(Sq14InteropDxfObjectsHeapOrder) {
  const std::vector<Record> in = SampleObjects();
  std::vector<Record> out;
  std::string err;
  const bool ok = dxf::OrderObjects(in, out, &err);
  // By hand (earliest input position among the objects whose owner is placed): C; then 1D (position 2, owner is an entity), 1C (3), 1A (5); 1A frees 1B (1), then 1E (0).
  d8test::Check(ok && Handles(out) == std::vector<std::string>({"C", "1D", "1C", "1A", "1B", "1E"}), "objects: a reversed list is ordered root first, then each owner before its objects, ties by input position");
  d8test::Check(ok && HeapProperty(in, out), "objects: independent check: the root first, every owner before its objects, the same handles");
  d8test::Check(ok && out[3] == in[5] && out[0] == in[4] && out[5] == in[0], "objects: the records are carried over with all their groups");
  // An ordered input is unchanged.
  const std::vector<Record> sorted = {Obj("DICTIONARY", "C", "0"), Obj("XRECORD", "1D", "2F"), Obj("DICTIONARY", "1A", "C"), Obj("XRECORD", "1B", "1A"), Obj("XRECORD", "1E", "1B"), Obj("XRECORD", "1C", "C")};
  std::vector<Record> sortedOut;
  d8test::Check(dxf::OrderObjects(sorted, sortedOut) && sortedOut == sorted, "objects: an already ordered list comes back unchanged");
  // Where the root stands in the input does not matter, and the root with extra groups is still the root.
  std::vector<Record> rootMid = {Obj("XRECORD", "7", "6"), Obj("DICTIONARY", "6", "0")};
  rootMid[1].push_back({3, "ACAD_GROUP"});
  rootMid[1].push_back({350, "7"});
  std::vector<Record> rootMidOut;
  d8test::Check(dxf::OrderObjects(rootMid, rootMidOut) && Handles(rootMidOut) == std::vector<std::string>({"6", "7"}) && rootMidOut[0] == rootMid[1], "objects: a root at the end of the list moves to the front");
  // Owner "0" on an object that is not a dictionary is no root; an owner that is not an object (a table entry) constrains nothing.
  std::vector<Record> oneOut;
  d8test::Check(dxf::OrderObjects({Obj("DICTIONARY", "A", "0"), Obj("XRECORD", "B", "0"), Obj("XRECORD", "C1", "A")}, oneOut) && Handles(oneOut) == std::vector<std::string>({"A", "B", "C1"}), "objects: a non dictionary with owner 0 is an ordinary object");
  // A long chain: object i is owned by object i+1, the last is the root.
  std::vector<Record> chain;
  const int n = 3000;
  for (int i = 0; i < n; ++i) chain.push_back(Obj(i == n - 1 ? "DICTIONARY" : "XRECORD", "H" + std::to_string(i), i == n - 1 ? "0" : "H" + std::to_string(i + 1)));
  std::vector<Record> chainOut;
  bool reversed = dxf::OrderObjects(chain, chainOut) && chainOut.size() == chain.size();
  for (int i = 0; reversed && i < n; ++i) reversed = HandleOf(chainOut[static_cast<size_t>(i)]) == "H" + std::to_string(n - 1 - i);
  d8test::Check(reversed, "objects: a chain of 3000 owned objects comes out in exactly the reverse order");
  // A wide tree: root, 500 children in reverse input order stay in input order.
  std::vector<Record> wide;
  for (int i = 0; i < 500; ++i) wide.push_back(Obj("XRECORD", "W" + std::to_string(i), "R"));
  wide.push_back(Obj("DICTIONARY", "R", "0"));
  std::vector<Record> wideOut;
  bool stable = dxf::OrderObjects(wide, wideOut) && HandleOf(wideOut[0]) == "R";
  for (int i = 0; stable && i < 500; ++i) stable = HandleOf(wideOut[static_cast<size_t>(i + 1)]) == "W" + std::to_string(i);
  d8test::Check(stable, "objects: children of the root keep their input order");

  // ob2: refusals.
  struct Bad { const char* what; std::vector<Record> objs; };
  const Bad bads[] = {
      {"no root", {Obj("XRECORD", "1", "0"), Obj("DICTIONARY", "2", "1")}},
      {"two roots", {Obj("DICTIONARY", "1", "0"), Obj("DICTIONARY", "2", "0")}},
      {"duplicate handle", {Obj("DICTIONARY", "1", "0"), Obj("XRECORD", "2", "1"), Obj("XRECORD", "2", "1")}},
      {"no handle", {Obj("DICTIONARY", "1", "0"), R({{0, "XRECORD"}, {330, "1"}})}},
      {"cycle", {Obj("DICTIONARY", "1", "0"), Obj("XRECORD", "2", "3"), Obj("XRECORD", "3", "2")}},
      {"self owned", {Obj("DICTIONARY", "1", "0"), Obj("XRECORD", "2", "2")}},
      {"root without owner group", {R({{0, "DICTIONARY"}, {5, "1"}})}}};
  int accepted = 0, noMessage = 0;
  for (const Bad& b : bads) {
    std::vector<Record> o;
    std::string m;
    if (dxf::OrderObjects(b.objs, o, &m)) ++accepted;
    if (m.empty()) ++noMessage;
  }
  d8test::Check(accepted == 0 && noMessage == 0, "objects: no root, two roots, a duplicate or missing handle, an ownership cycle and a self owned object are refused with a message");
  std::vector<Record> none = {Obj("XRECORD", "left over", "0")};
  d8test::Check(dxf::OrderObjects({}, none) && none.empty(), "objects: an empty list orders to an empty list, replacing what the output held");

  // ob3: the heap check.
  std::string why;
  d8test::Check(dxf::IsObjectHeapOrdered(out, &why) && dxf::IsObjectHeapOrdered(sorted) && !dxf::IsObjectHeapOrdered(in, &why) && !why.empty(), "objects: the ordered list is a heap, the reversed one is not");
  std::vector<Record> rootSecond = {Obj("XRECORD", "9", "C9"), Obj("DICTIONARY", "C9", "0")};
  std::vector<Record> ownerLate = {Obj("DICTIONARY", "C9", "0"), Obj("XRECORD", "9", "8"), Obj("XRECORD", "8", "C9")};
  std::vector<Record> ownerEarly = {Obj("DICTIONARY", "C9", "0"), Obj("XRECORD", "8", "C9"), Obj("XRECORD", "9", "8")};
  d8test::Check(!dxf::IsObjectHeapOrdered(rootSecond) && !dxf::IsObjectHeapOrdered(ownerLate) && dxf::IsObjectHeapOrdered(ownerEarly) && !dxf::IsObjectHeapOrdered({}) &&
                    !dxf::IsObjectHeapOrdered({Obj("XRECORD", "1", "0")}) && dxf::IsObjectHeapOrdered({Obj("DICTIONARY", "1", "0")}),
                "objects: the root must come first and an owner must precede what it owns");

  // ob4: files.
  dxf::File file;
  file.version = "AC1015";
  file.sections.push_back(Sec("ENTITIES", {{0, "LINE"}, {5, "2F"}, {8, "0"}}));
  dxf::Section objs;
  objs.name = "OBJECTS";
  objs.groups = dxf::JoinRecords(in);
  file.sections.push_back(objs);
  struct Mode { bool binary; bool order; };
  const Mode modes[] = {{false, true}, {true, true}, {false, false}, {true, false}};
  int badFile = 0;
  for (const Mode& m : modes) {
    const std::string path = TempPath("objects_order.dxf");
    dxf::WriteOptions wo;
    wo.binary = m.binary;
    wo.order_objects = m.order;
    if (!Ok(dxf::Write(path, file, wo))) {
      ++badFile;
      continue;
    }
    const std::string bytes = sq14d::ReadBytes(path);
    bool ok2 = false;
    const std::vector<Pair> pairs = m.binary ? BinaryPairs(bytes, false, ok2) : AsciiPairs(bytes, ok2);
    std::vector<std::string> seq;
    bool inObjects = false;
    for (size_t i = 0; i + 1 < pairs.size(); ++i) {
      if (pairs[i] == Pair(0, "SECTION")) inObjects = pairs[i + 1] == Pair(2, "OBJECTS");
      if (inObjects && pairs[i].first == 5) seq.push_back(pairs[i].second);
    }
    const std::vector<std::string> expect = m.order ? std::vector<std::string>({"C", "1D", "1C", "1A", "1B", "1E"}) : std::vector<std::string>({"1E", "1B", "1D", "1C", "C", "1A"});
    if (!ok2 || seq != expect) ++badFile;
    dxf::File back;
    if (!Ok(dxf::Read(path, back)) || !back.Find("OBJECTS") || Handles(dxf::SplitRecords(back.Find("OBJECTS")->groups)) != expect) ++badFile;
  }
  d8test::Check(badFile == 0, "objects file: OBJECTS is written root first, owners before owned (ASCII and binary); with ordering off the given order is kept; reading keeps the written order");
  dxf::File r12 = file;
  r12.version = "AC1009";
  const std::string p12 = TempPath("objects_r12.dxf");
  dxf::File r12back;
  d8test::Check(Ok(dxf::Write(p12, r12)) && Ok(dxf::Read(p12, r12back)) && !r12back.Find("OBJECTS") && r12back.Find("ENTITIES"), "objects file: R12 has no OBJECTS section");
  // A root-less OBJECTS section cannot be written with ordering on, and can with ordering off.
  dxf::File rootless;
  rootless.version = "AC1015";
  rootless.sections.push_back(Sec("OBJECTS", {{0, "XRECORD"}, {5, "1"}, {330, "0"}}));
  dxf::WriteOptions off;
  off.order_objects = false;
  d8test::Check(!Ok(dxf::Write(TempPath("objects_rootless.dxf"), rootless)) && Ok(dxf::Write(TempPath("objects_rootless.dxf"), rootless, off)), "objects file: without a root dictionary the objects cannot be ordered; with ordering off they are written as given");
}

// ---- ownership ----------------------------------------------------------------------------------------------------------------------------
dxf::File OwnershipFile(const std::string& version) {
  dxf::File f;
  f.version = version;
  f.sections.push_back(Sec("CLASSES", {{0, "CLASS"}, {1, "DINO_NOTE"}, {2, "DinoNote"}, {3, "dino8"}, {90, "0"}, {91, "2"}, {280, "0"}, {281, "0"}}));
  f.sections.push_back(Sec("TABLES", {{0, "TABLE"}, {2, "LAYER"}, {5, "2"}, {330, "0"}, {100, "AcDbSymbolTable"}, {70, "1"}, {0, "LAYER"}, {5, "10"}, {330, "2"}, {2, "0"}, {70, "0"}, {0, "ENDTAB"}}));
  f.sections.push_back(Sec("ENTITIES", {{0, "LINE"}, {5, "2F"}, {330, "1F"}, {8, "0"}}));
  dxf::Section o;
  o.name = "OBJECTS";
  std::vector<Record> objs = {
      R({{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {100, "AcDbDictionary"}, {3, "ACAD_GROUP"}, {350, "D"}, {3, "NOTE"}, {360, "N"}}),
      Obj("DICTIONARY", "D", "C"),
      Obj("DINO_NOTE", "N", "C"),
      Obj("XRECORD", "E", "2F"),
      Obj("XRECORD", "F", "10"),
      Obj("XRECORD", "G", "E"),
      Obj("XRECORD", "H", "2"),
      Obj("LAYOUT", "L", "D")};
  o.groups = dxf::JoinRecords(objs);
  f.sections.push_back(o);
  return f;
}

std::vector<std::pair<std::string, std::string>> OwnerMap(const dxf::File& f) {
  std::vector<std::pair<std::string, std::string>> m;
  if (const dxf::Section* s = f.Find("OBJECTS")) {
    for (const Record& r : dxf::SplitRecords(s->groups)) {
      std::string h, o;
      for (const Group& g : r) {
        if (g.code == 5) h = g.value;
        if (g.code == 330) o = g.value;
      }
      m.emplace_back(h, o);
    }
  }
  return m;
}

D8_EXTRA_TEST(Sq14InteropDxfObjectOwnership) {
  std::string err;
  const dxf::File good = OwnershipFile("AC1015");
  d8test::Check(dxf::CheckFile(good, &err), "ownership: the sample (objects owned by the root dictionary, an entity, a table entry, the table, another object) is valid");
  // ow1: owners and dictionary entries survive round trips.
  const std::vector<std::pair<std::string, std::string>> expectedOwners = {{"C", "0"}, {"D", "C"}, {"N", "C"}, {"E", "2F"}, {"F", "10"}, {"G", "E"}, {"H", "2"}, {"L", "D"}};
  int badBack = 0;
  for (const char* v : {"AC1012", "AC1015", "AC1021", "AC1032"}) {
    for (bool binary : {false, true}) {
      const std::string path = TempPath("owner_rt.dxf");
      dxf::WriteOptions wo;
      wo.binary = binary;
      dxf::File back;
      if (!Ok(dxf::Write(path, OwnershipFile(v), wo)) || !Ok(dxf::Read(path, back))) {
        ++badBack;
        continue;
      }
      const dxf::Section* objs = back.Find("OBJECTS");
      const dxf::Section* cls = back.Find("CLASSES");
      const dxf::File orig = OwnershipFile(v);
      if (!objs || !cls || OwnerMap(back) != expectedOwners) ++badBack;
      // Heap order is applied on writing: the root first; the dictionary entries and the class record survive.
      if (objs) {
        const std::vector<Record> recs = dxf::SplitRecords(objs->groups);
        if (recs.empty() || !(recs[0] == dxf::SplitRecords(orig.Find("OBJECTS")->groups)[0])) ++badBack;
        if (!dxf::IsObjectHeapOrdered(recs)) ++badBack;
      }
      if (cls && !SameGroups(cls->groups, orig.Find("CLASSES")->groups)) ++badBack;
      if (!dxf::CheckFile(back)) ++badBack;
    }
  }
  d8test::Check(badBack == 0, "ownership: owners, dictionary entries (350, 360) and the CLASS record survive a round trip in ASCII and binary, R13 to 2018, and the written objects are a heap");

  // ow2: one change at a time.
  auto mutate = [](const std::string& handle, const std::function<void(Record&)>& change) {
    dxf::File f = OwnershipFile("AC1015");
    dxf::Section* s = f.Find("OBJECTS");
    std::vector<Record> recs = dxf::SplitRecords(s->groups);
    for (Record& r : recs) {
      for (const Group& g : r) {
        if (g.code == 5 && g.value == handle) {
          change(r);
          break;
        }
      }
    }
    s->groups = dxf::JoinRecords(recs);
    return f;
  };
  auto setOwner = [](const std::string& owner) {
    return [owner](Record& r) {
      for (Group& g : r) {
        if (g.code == 330) g.value = owner;
      }
    };
  };
  struct Case { const char* what; dxf::File file; bool valid; const char* needle; };
  std::vector<Case> cases;
  cases.push_back({"owner defined nowhere", mutate("G", setOwner("FFFF")), false, "is not defined"});
  cases.push_back({"owner is an entity", mutate("G", setOwner("2F")), true, ""});
  cases.push_back({"owner is a table entry", mutate("G", setOwner("10")), true, ""});
  cases.push_back({"owner is the table", mutate("G", setOwner("2")), true, ""});
  cases.push_back({"owner is another object", mutate("G", setOwner("F")), true, ""});
  cases.push_back({"owner is 0", mutate("G", setOwner("0")), true, ""});
  cases.push_back({"owner is empty", mutate("G", setOwner("")), false, "is not defined"});
  cases.push_back({"no owner group", mutate("G", [](Record& r) { r.erase(std::remove_if(r.begin(), r.end(), [](const Group& g) { return g.code == 330; }), r.end()); }), false, "has no owner"});
  cases.push_back({"dictionary entry owned by another object", mutate("C", [](Record& r) { r.push_back({3, "X"}); r.push_back({350, "E"}); }), false, "not owned by its dictionary"});
  cases.push_back({"dictionary entry is an entity", mutate("C", [](Record& r) { r.push_back({3, "X"}); r.push_back({350, "2F"}); }), false, "is not an object"});
  cases.push_back({"dictionary entry defined nowhere", mutate("C", [](Record& r) { r.push_back({3, "X"}); r.push_back({350, "ABCD"}); }), false, "is not an object"});
  cases.push_back({"hard entry owned by another dictionary", mutate("C", [](Record& r) { r.push_back({3, "X"}); r.push_back({360, "L"}); }), false, "not owned by its dictionary"});
  cases.push_back({"hard owned entry owned by the dictionary", mutate("D", [](Record& r) { r.push_back({3, "X"}); r.push_back({360, "L"}); }), true, ""});
  cases.push_back({"duplicate handle, entity and object", mutate("G", [](Record& r) { for (Group& g : r) { if (g.code == 5) g.value = "2F"; } }), false, "duplicate handle"});
  cases.push_back({"duplicate handle, two objects", mutate("G", [](Record& r) { for (Group& g : r) { if (g.code == 5) g.value = "F"; } }), false, "duplicate handle"});
  cases.push_back({"application type renamed, no class", mutate("N", [](Record& r) { r[0].value = "OTHER_NOTE"; }), false, "has no CLASS record"});
  cases.push_back({"near standard type name", mutate("G", [](Record& r) { r[0].value = "XRECORDS"; }), false, "has no CLASS record"});
  cases.push_back({"lower case standard type name", mutate("G", [](Record& r) { r[0].value = "xrecord"; }), false, "has no CLASS record"});
  for (const char* t : {"ACDBDICTIONARYWDFLT", "ACDBPLACEHOLDER", "DICTIONARYVAR", "GROUP", "IMAGEDEF", "LAYOUT", "MATERIAL", "MLINESTYLE", "PLOTSETTINGS", "SCALE", "SORTENTSTABLE", "VISUALSTYLE", "XRECORD"}) {
    cases.push_back({t, mutate("G", [t](Record& r) { r[0].value = t; }), true, ""});
  }
  int wrong = 0;
  std::string wrongWhat;
  for (const Case& c : cases) {
    std::string m;
    const bool got = dxf::CheckFile(c.file, &m);
    if (got != c.valid || (!got && m.empty()) || (!got && m.find(c.needle) == std::string::npos)) {
      ++wrong;
      wrongWhat += std::string(c.what) + "; ";
    }
    if (Ok(dxf::Write(TempPath("owner_case.dxf"), c.file)) != c.valid) ++wrong;
  }
  d8test::Check(wrong == 0, wrongWhat.empty() ? "ownership: every change is judged as the reference rules say (owners that are entities, table entries, the table, objects or 0 pass; dangling, missing, doubled and foreign dictionary entries fail), and Write agrees" : wrongWhat.c_str());
  // The CLASS record: names and C++ name.
  auto withClass = [](const std::vector<Pair>& cls) {
    dxf::File f = OwnershipFile("AC1015");
    f.Find("CLASSES")->groups.clear();
    for (const Pair& p : cls) f.Find("CLASSES")->groups.push_back({p.first, p.second});
    return f;
  };
  d8test::Check(dxf::CheckFile(withClass({{0, "CLASS"}, {1, "DINO_NOTE"}, {2, "DinoNote"}})) && !dxf::CheckFile(withClass({{0, "CLASS"}, {1, "DINO_NOTE"}})) && !dxf::CheckFile(withClass({{0, "CLASS"}, {1, "DINO_NOTE"}, {2, ""}})) &&
                    !dxf::CheckFile(withClass({{0, "CLASS"}, {1, "OTHER_NOTE"}, {2, "DinoNote"}})) && !dxf::CheckFile(withClass({{0, "CLASS"}, {2, "DinoNote"}})) && !dxf::CheckFile(withClass({})) &&
                    dxf::CheckFile(withClass({{0, "CLASS"}, {1, "OTHER"}, {2, "Other"}, {0, "CLASS"}, {1, "DINO_NOTE"}, {2, "DinoNote"}})) &&
                    !dxf::CheckFile(withClass({{0, "CLASS"}, {1, "OTHER"}, {2, "Other"}, {0, "NOTCLASS"}, {1, "DINO_NOTE"}, {2, "DinoNote"}})),
                "ownership: an application-defined object type needs a CLASS record with that record name and a C++ class name, found among several");
  dxf::File noClasses = OwnershipFile("AC1015");
  noClasses.sections.erase(noClasses.sections.begin());
  d8test::Check(!dxf::CheckFile(noClasses), "ownership: an application-defined object with no CLASSES section is refused");
  d8test::Check(dxf::IsStandardObjectType("XRECORD") && dxf::IsStandardObjectType("DICTIONARY") && dxf::IsStandardObjectType("LAYOUT") && !dxf::IsStandardObjectType("DINO_NOTE") && !dxf::IsStandardObjectType("") && !dxf::IsStandardObjectType("xrecord"),
                "ownership: standard object types are recognised by exact name");

  // Handles of DIMSTYLE records are group 105: a repeated 105, or one that an entity already uses, is a repeated handle too.
  auto withDim = [](const std::vector<Group>& extra) {
    dxf::File f = OwnershipFile("AC1015");
    dxf::Section* t = f.Find("TABLES");
    t->groups.insert(t->groups.end(), extra.begin(), extra.end());
    return f;
  };
  const dxf::File dimDup = withDim({{0, "TABLE"}, {2, "DIMSTYLE"}, {70, "2"}, {0, "DIMSTYLE"}, {105, "27"}, {2, "A"}, {0, "DIMSTYLE"}, {105, "27"}, {2, "B"}, {0, "ENDTAB"}});
  const dxf::File dimEntity = withDim({{0, "TABLE"}, {2, "DIMSTYLE"}, {70, "1"}, {0, "DIMSTYLE"}, {105, "2F"}, {2, "A"}, {0, "ENDTAB"}});
  const dxf::File dimOk = withDim({{0, "TABLE"}, {2, "DIMSTYLE"}, {70, "2"}, {0, "DIMSTYLE"}, {105, "27"}, {2, "A"}, {0, "DIMSTYLE"}, {105, "28"}, {2, "B"}, {0, "ENDTAB"}});
  std::string dupMsg;
  d8test::Check(!dxf::CheckFile(dimDup, &dupMsg) && dupMsg.find("duplicate handle") != std::string::npos && !dxf::CheckFile(dimEntity) && dxf::CheckFile(dimOk), "ownership: DIMSTYLE handles (group 105) count: two equal ones, or one equal to an entity's handle, are refused");

  // ow3: R12 has neither CLASSES nor OBJECTS, so nothing is checked and nothing is written.
  dxf::File r12 = OwnershipFile("AC1009");
  r12.Find("OBJECTS")->groups = dxf::JoinRecords({Obj("DINO_NOTE", "N", "ZZZ")});
  const std::string p12 = TempPath("owner_r12.dxf");
  dxf::File r12back;
  d8test::Check(Ok(dxf::Write(p12, r12)) && Ok(dxf::Read(p12, r12back)) && !r12back.Find("OBJECTS") && !r12back.Find("CLASSES") && r12back.Find("TABLES") && r12back.Find("ENTITIES"), "ownership: a release without OBJECTS drops the section, bad owners and all");
  // The same content in R13 is refused.
  dxf::File r13 = r12;
  r13.version = "AC1012";
  d8test::Check(!Ok(dxf::Write(TempPath("owner_r13.dxf"), r13)), "ownership: the same objects in release 13 are refused");
}

}  // namespace
