// SQ19 interop squad: DXF handles and the next-handle seed (dxf_handles.h) on top of the DXF document layer (dxf_doc.h).
//
// Row D8-AUTOCAD-DWGFID-0002 (every entity's handle, group code 5, unchanged across open and save; handles unique; $HANDSEED ahead of all assigned handles)
//   -> Sq19InteropDxfHandleForms, Sq19InteropDxfHandlesAcrossSave, Sq19InteropDxfHandleSeedAssignment, Sq19InteropDxfHandleRefusals
//
// ORACLE. The public DXF reference: a handle is a hexadecimal number (group code 5 on an entity, table entry, block or object record; 105 on a DIMSTYLE entry,
// where group code 5 is a block name), unique in the drawing, and $HANDSEED holds the next handle to be assigned, so it must be larger than every handle. The expected
// handle lists below are typed out by hand next to the files that are built. Files are written with dxf::Write and decoded again by a decoder written in this
// test that reads the raw ASCII text as (group code line, value line) pairs; the handle lists are never taken from the code under test.
// Worked values: 0xA3 = 163; 0xFFFFFFFFFFFFFFFF is the largest 16-digit handle; "1f" and "1F" are one handle (31); the seed after handing out from 0x3B to 0x3B is 0x3C.
//
// Clauses:
//  d1 ParseHandle: hexadecimal of either case with 1 to 16 digits, leading zeros allowed; empty, 0, "00", a 17th digit, "g1", " 1", "0x1F" are not handles;
//     FormatHandle writes upper case without leading zeros (255 -> FF, 4096 -> 1000, 1 -> 1, 0xFFFFFFFFFFFFFFFF -> sixteen F);
//  d2 ScanHandles finds the handles of TABLES (table and entry), BLOCKS (BLOCK, ENDBLK), ENTITIES and OBJECTS in file order, reads code 105 (not code 5) in a
//     DIMSTYLE entry, keeps the text as written ("3a"), reports the greatest value and the seed, lists invalid texts and value duplicates ("1f" after "1F");
//  d3 across open and save: a file with handles written, read and written again keeps every handle text and every record's handle in place (raw text decoded
//     by the test), and $HANDSEED stays as it was;
//  d4 CheckHandles: a seed equal to the greatest handle or below it is refused, a seed above it is accepted; a missing seed, an invalid seed, an invalid handle and a
//     repeated handle are refused with the text in the message; a file without handles needs no seed;
//  d5 AssignMissingHandles: a handle-less entity gets the next value (max + 1 when the seed is behind, the seed when it is ahead), directly after its type group,
//     existing handles are untouched, $HANDSEED becomes the value after the last one (also created when missing, also a HEADER created when missing, also when a
//     seed is invalid), file order across sections (ENTITIES before BLOCKS puts the entity first), nothing missing only repairs the seed, a file without handles starts at 1;
//     the result passes CheckHandles and survives Write and Read;
//  d6 refusals: release AC1009, an invalid handle, a repeated handle (also by value, "1f" and "1F"), no value left; the file is left unchanged.
// ============================================================================================================================================
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <unistd.h>

#include "dino8/kernel/dxf_doc.h"
#include "dino8/kernel/dxf_handles.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::dxf;
using dino8::kernel::Result;

std::string TempPath(const char* leaf) { return "/tmp/d8_sq19_dxfh_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf; }

Record Rec(const std::string& type, const std::string& handle, const std::vector<Group>& rest = {}) {
  Record r;
  r.push_back({0, type});
  if (!handle.empty()) r.push_back({5, handle});
  for (const Group& g : rest) r.push_back(g);
  return r;
}

Record Line(const std::string& handle) { return Rec("LINE", handle, {{330, "1F"}, {100, "AcDbEntity"}, {8, "0"}, {100, "AcDbLine"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "1"}, {31, "0"}}); }

// A complete AC1015 drawing with the handles: tables 1 (LAYER table) 10 (layer) 2 (DIMSTYLE table) 11 (dim style, group 105), block 20 / 21, entities 30 3a and none, object C.
File Drawing(const std::string& seed) {
  File f;
  f.version = "AC1015";
  Section header;
  header.name = "HEADER";
  if (!seed.empty()) {
    header.groups.push_back({9, "$HANDSEED"});
    header.groups.push_back({5, seed});
  }
  f.sections.push_back(header);
  std::vector<Table> tables;
  Table layer;
  layer.name = "LAYER";
  layer.header = {{5, "1"}, {330, "0"}, {100, "AcDbSymbolTable"}};
  layer.entries.push_back(Rec("LAYER", "10", {{330, "1"}, {100, "AcDbSymbolTableRecord"}, {100, "AcDbLayerTableRecord"}, {2, "0"}, {70, "0"}, {62, "7"}, {6, "CONTINUOUS"}}));
  tables.push_back(layer);
  Table dim;
  dim.name = "DIMSTYLE";
  dim.header = {{5, "2"}, {330, "0"}, {100, "AcDbSymbolTable"}};
  Record ds;
  ds.push_back({0, "DIMSTYLE"});
  ds.push_back({105, "11"});
  ds.push_back({330, "2"});
  ds.push_back({100, "AcDbSymbolTableRecord"});
  ds.push_back({100, "AcDbDimStyleTableRecord"});
  ds.push_back({2, "STANDARD"});
  ds.push_back({70, "0"});
  ds.push_back({5, "ARROW"});  // DIMBLK: a block name, not a handle
  dim.entries.push_back(ds);
  tables.push_back(dim);
  Section ts;
  ts.name = "TABLES";
  BuildTablesSection(tables, ts);
  f.sections.push_back(ts);
  BlockDef b;
  b.name = "*Model_Space";
  b.handle = "20";
  b.owner = "1F";
  b.end_handle = "21";
  Section bs;
  bs.name = "BLOCKS";
  BuildBlocksSection({b}, f.version, bs);
  f.sections.push_back(bs);
  Section es;
  es.name = "ENTITIES";
  es.groups = JoinRecords({Line("30"), Line("3a"), Line("")});
  f.sections.push_back(es);
  Section os;
  os.name = "OBJECTS";
  os.groups = JoinRecords({Rec("DICTIONARY", "C", {{330, "0"}, {100, "AcDbDictionary"}, {281, "1"}})});
  f.sections.push_back(os);
  return f;
}

// The test's own decoder: the raw ASCII text as pairs, then the handles by section in file order as (record type, handle text); also the $HANDSEED text.
struct Decoded {
  std::vector<std::pair<std::string, std::string>> handles;  // "TYPE" and text
  std::string seed;
  bool ok = false;
};

Decoded DecodeRaw(const std::string& path) {
  Decoded d;
  std::ifstream in(path, std::ios::binary);
  if (!in) return d;
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::vector<std::pair<int, std::string>> pairs;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t e = text.find('\n', pos);
    if (e == std::string::npos) return d;
    std::string a = text.substr(pos, e - pos);
    pos = e + 1;
    e = text.find('\n', pos);
    if (e == std::string::npos) return d;
    std::string b = text.substr(pos, e - pos);
    pos = e + 1;
    while (!a.empty() && (a.back() == '\r' || a.back() == ' ')) a.pop_back();
    while (!a.empty() && a[0] == ' ') a.erase(0, 1);
    while (!b.empty() && b.back() == '\r') b.pop_back();
    pairs.push_back({std::atoi(a.c_str()), b});
  }
  std::string section, type;
  for (size_t i = 0; i < pairs.size(); ++i) {
    const int code = pairs[i].first;
    const std::string& v = pairs[i].second;
    if (code == 0 && v == "SECTION" && i + 1 < pairs.size()) {
      section = pairs[i + 1].second;
      type.clear();
      continue;
    }
    if (code == 0) {
      type = v;
      continue;
    }
    if (section == "HEADER" && code == 9 && v == "$HANDSEED" && i + 1 < pairs.size()) d.seed = pairs[i + 1].second;
    const bool in_scope = section == "TABLES" || section == "BLOCKS" || section == "ENTITIES" || section == "OBJECTS";
    if (in_scope && ((code == 5 && type != "DIMSTYLE") || (code == 105 && type == "DIMSTYLE"))) d.handles.push_back({type, v});
  }
  d.ok = true;
  return d;
}

using Handles = std::vector<std::pair<std::string, std::string>>;

}  // namespace

D8_EXTRA_TEST(Sq19InteropDxfHandleForms) {
  using d8test::Check;
  unsigned long long v = 0;
  Check(ParseHandle("A3", v) && v == 163, "handle: A3 is 163");
  Check(ParseHandle("a3", v) && v == 163, "handle: a3 is 163");
  Check(ParseHandle("0000A3", v) && v == 163, "handle: leading zeros are fine");
  Check(ParseHandle("1", v) && v == 1, "handle: 1");
  Check(ParseHandle("FFFFFFFFFFFFFFFF", v) && v == 0xFFFFFFFFFFFFFFFFULL, "handle: sixteen F is the largest");
  Check(ParseHandle("0000000000000001", v) && v == 1, "handle: sixteen digits with leading zeros");
  const char* bad[] = {"", "0", "00", "10000000000000000", "10000000000000001", "g1", " 1", "1 ", "0x1F", "-1", "1.5", "ARROW"};
  for (const char* b : bad) {
    unsigned long long keep = 77;
    Check(!ParseHandle(b, keep) && keep == 77, (std::string("handle: not a handle: '") + b + "'").c_str());
  }
  Check(FormatHandle(255) == "FF" && FormatHandle(4096) == "1000" && FormatHandle(1) == "1" && FormatHandle(163) == "A3" && FormatHandle(0) == "0", "format: 255, 4096, 1, 163 and 0");
  Check(FormatHandle(0xFFFFFFFFFFFFFFFFULL) == "FFFFFFFFFFFFFFFF" && FormatHandle(0x10) == "10" && FormatHandle(0xABCDEF0123456789ULL) == "ABCDEF0123456789", "format: sixteen digits and a round number");

  // d2: scan of the drawing
  const File f = Drawing("2A");
  const HandleScan s = ScanHandles(f);
  Handles want = {{"TABLE", "1"}, {"LAYER", "10"}, {"TABLE", "2"}, {"DIMSTYLE", "11"}, {"BLOCK", "20"}, {"ENDBLK", "21"}, {"LINE", "30"}, {"LINE", "3a"}, {"DICTIONARY", "C"}};
  bool same = s.handles.size() == want.size();
  for (size_t i = 0; same && i < want.size(); ++i) same = s.handles[i].record_type == want[i].first && s.handles[i].text == want[i].second;
  Check(same, "scan: nine handles in file order with their record types (the DIMSTYLE one from code 105, the LINE without a handle skipped)");
  Check(s.max_handle == 0x3A && s.has_seed && s.seed_valid && s.seed == 0x2A && s.invalid.empty() && s.duplicates.empty(), "scan: greatest handle 3A, seed 2A, nothing invalid or repeated");
  Check(s.handles[3].value == 0x11 && s.handles[7].value == 0x3A && s.handles[0].section == "TABLES" && s.handles[4].section == "BLOCKS" && s.handles[6].section == "ENTITIES" && s.handles[8].section == "OBJECTS",
        "scan: values and sections");
  {
    // two code 5 groups in one record: the invalid one does not hide the valid one after it
    File two = Drawing("2A");
    Record twice = Line("zz");
    twice.push_back({5, "40"});
    two.Find("ENTITIES")->groups = JoinRecords({twice});
    const HandleScan tw = ScanHandles(two);
    bool has40 = false;
    for (const auto& h : tw.handles) has40 = has40 || (h.section == "ENTITIES" && h.text == "40");
    Check(tw.invalid.size() == 1 && tw.invalid[0] == "zz" && tw.max_handle == 0x40 && has40, "scan: an invalid code 5 group does not hide a later valid one in the same record");
    File g = Drawing("");
    HandleScan n = ScanHandles(g);
    Check(!n.has_seed && !n.seed_valid, "scan: no $HANDSEED");
    g.sections[0].groups = {{9, "$HANDSEED"}, {5, "ZZ"}};
    n = ScanHandles(g);
    Check(n.has_seed && !n.seed_valid, "scan: a seed that is not hexadecimal is present but not valid");
    g.sections[0].groups = {{9, "$HANDSEED"}, {1, "2A"}};
    Check(!ScanHandles(g).has_seed, "scan: a $HANDSEED whose next group is not code 5 is no seed");
    g.sections[0].groups = {{9, "$HANDSEED"}};
    Check(!ScanHandles(g).has_seed, "scan: $HANDSEED as the last group, without a value, is no seed");
    g.sections[0].groups = {{9, "$OTHER"}, {5, "2A"}};
    Check(!ScanHandles(g).has_seed, "scan: another variable with a code 5 value is no seed");
    File h = Drawing("2A");
    Section* ent = h.Find("ENTITIES");
    ent->groups = JoinRecords({Line("1F"), Line("1f"), Line("zz"), Line("0"), Line("")});
    const HandleScan d = ScanHandles(h);
    Check(d.duplicates.size() == 1 && d.duplicates[0] == "1f" && d.invalid.size() == 2 && d.invalid[0] == "zz" && d.invalid[1] == "0", "scan: 1f after 1F is a repeat by value; zz and 0 are invalid");
  }
}

D8_EXTRA_TEST(Sq19InteropDxfHandlesAcrossSave) {
  using d8test::Check;
  const std::string p1 = TempPath("a.dxf"), p2 = TempPath("b.dxf");
  const File f = Drawing("2A");
  Check(Write(p1, f) == Result::Ok, "save: the drawing is written");
  const Decoded d1 = DecodeRaw(p1);
  const Handles want = {{"TABLE", "1"}, {"LAYER", "10"}, {"TABLE", "2"}, {"DIMSTYLE", "11"}, {"BLOCK", "20"}, {"ENDBLK", "21"}, {"LINE", "30"}, {"LINE", "3a"}, {"DICTIONARY", "C"}};
  Check(d1.ok && d1.handles == want && d1.seed == "2A", "save: the raw text carries the nine handles in order (3a stays lower case) and $HANDSEED 2A");
  File back;
  std::string err;
  Check(Read(p1, back, &err) == Result::Ok, "open: the file is read");
  const HandleScan s = ScanHandles(back);
  bool same = s.handles.size() == want.size();
  for (size_t i = 0; same && i < want.size(); ++i) same = s.handles[i].record_type == want[i].first && s.handles[i].text == want[i].second;
  Check(same && s.seed == 0x2A, "open: the handles read back are the handles written, in order");
  Check(Write(p2, back) == Result::Ok, "save again: the file read is written");
  const Decoded d2 = DecodeRaw(p2);
  Check(d2.ok && d2.handles == want && d2.seed == "2A", "save again: the raw handles and the seed are unchanged after open and save");
  // the binary form of the same drawing keeps the handles too
  WriteOptions bin;
  bin.binary = true;
  File from_bin;
  Check(Write(p2, f, bin) == Result::Ok && Read(p2, from_bin) == Result::Ok, "binary: the drawing is written as binary DXF and read back");
  const HandleScan sb = ScanHandles(from_bin);
  bool same_bin = sb.handles.size() == want.size();
  for (size_t i = 0; same_bin && i < want.size(); ++i) same_bin = sb.handles[i].record_type == want[i].first && sb.handles[i].text == want[i].second;
  Check(same_bin && sb.seed == 0x2A, "binary: the nine handles and the seed are the same after a binary save and open");
  // a changed handle in the source is a changed handle in the output (negative control for the decoder)
  File changed = f;
  changed.Find("ENTITIES")->groups = JoinRecords({Line("31"), Line("3a"), Line("")});
  Check(Write(p2, changed) == Result::Ok && DecodeRaw(p2).handles != want, "save: a different handle in the source shows in the raw text (the comparison can fail)");
  // a repeated handle cannot be saved
  File dup = f;
  dup.Find("ENTITIES")->groups = JoinRecords({Line("30"), Line("30"), Line("")});
  Check(Write(p2, dup) == Result::Failed, "save: a handle used twice is refused");
  // after the assignment of a new entity's handle the saved file keeps the old ones
  File g = f;
  int n = -1;
  Check(AssignMissingHandles(g, &n) && n == 1 && Write(p2, g) == Result::Ok, "assign then save: one handle assigned, file written");
  const Decoded d3 = DecodeRaw(p2);
  Handles want3 = want;
  want3.insert(want3.begin() + 8, {"LINE", "3B"});
  Check(d3.ok && d3.handles == want3 && d3.seed == "3C", "assign then save: the old handles in place, the new LINE has 3B after 3a, the seed is 3C");
  std::remove(p1.c_str());
  std::remove(p2.c_str());
}

D8_EXTRA_TEST(Sq19InteropDxfHandleSeedAssignment) {
  using d8test::Check;
  std::string err;
  // d4 CheckHandles
  Check(!CheckHandles(Drawing("2A"), &err) && err.find("2A") != std::string::npos, "check: seed 2A is below the greatest handle 3A and is refused");
  Check(!CheckHandles(Drawing("3A"), &err), "check: a seed equal to the greatest handle is refused");
  Check(CheckHandles(Drawing("3B")), "check: seed 3B, one above the greatest handle, is accepted");
  Check(CheckHandles(Drawing("00100")) && CheckHandles(Drawing("ffff")), "check: a large seed with leading zeros or lower case is accepted");
  Check(!CheckHandles(Drawing(""), &err) && err.find("missing") != std::string::npos, "check: a missing seed is refused");
  Check(!CheckHandles(Drawing("ZZ"), &err) && err.find("$HANDSEED") != std::string::npos && err.find("handle") != std::string::npos, "check: a seed that is not a handle is refused and the message says so");
  {
    File g = Drawing("100");
    g.Find("ENTITIES")->groups = JoinRecords({Line("zz")});
    Check(!CheckHandles(g, &err) && err.find("zz") != std::string::npos, "check: an invalid handle is refused and named");
    g.Find("ENTITIES")->groups = JoinRecords({Line("30"), Line("30")});
    Check(!CheckHandles(g, &err) && err.find("30") != std::string::npos, "check: a repeated handle is refused and named");
    File none;
    none.version = "AC1015";
    Section es;
    es.name = "ENTITIES";
    es.groups = JoinRecords({Line("")});
    none.sections.push_back(es);
    Check(CheckHandles(none), "check: a file without any handle needs no seed");
  }
  // d5 assignment: seed behind -> max + 1
  File a = Drawing("2A");
  int n = -1;
  Check(AssignMissingHandles(a, &n, &err) && n == 1, "assign: one handle assigned");
  {
    const std::vector<Record> recs = SplitRecords(a.Find("ENTITIES")->groups);
    const Record& r = recs[2];
    Check(r.size() >= 3 && r[0].value == "LINE" && r[1].code == 5 && r[1].value == "3B" && r[2].code == 330, "assign: the new LINE has 5 3B directly after its type group (seed 2A was behind: greatest 3A + 1)");
    const HandleScan s = ScanHandles(a);
    Check(s.seed == 0x3C && CheckHandles(a), "assign: the seed is 3C and the file passes the check");
    Check(SplitRecords(a.Find("ENTITIES")->groups)[0][1].value == "30" && SplitRecords(a.Find("ENTITIES")->groups)[1][1].value == "3a", "assign: existing handles are untouched (3a keeps its case)");
  }
  // seed ahead, two handle-less entities
  File b = Drawing("100");
  b.Find("ENTITIES")->groups = JoinRecords({Line("30"), Line(""), Line(""), Line("31")});
  Check(AssignMissingHandles(b, &n) && n == 2, "assign: two handles assigned");
  {
    const std::vector<Record> r = SplitRecords(b.Find("ENTITIES")->groups);
    Check(r[1][1].value == "100" && r[2][1].value == "101" && r[0][1].value == "30" && r[3][1].value == "31" && ScanHandles(b).seed == 0x102,
          "assign: the seed 100 is used first (100, 101), then the seed becomes 102");
  }
  // missing seed is created at the end of HEADER
  File c = Drawing("");
  Check(AssignMissingHandles(c, &n) && n == 1, "assign: a file without $HANDSEED");
  {
    const Section* h = c.Find("HEADER");
    Check(h && h->groups.size() == 2 && h->groups[0].code == 9 && h->groups[0].value == "$HANDSEED" && h->groups[1].code == 5 && h->groups[1].value == "3C", "assign: $HANDSEED 3C is created in HEADER");
  }
  // other header variables stay, the seed is replaced in place
  File d = Drawing("2A");
  d.Find("HEADER")->groups = {{9, "$INSUNITS"}, {70, "4"}, {9, "$HANDSEED"}, {5, "2A"}, {9, "$LTSCALE"}, {40, "1.0"}};
  Check(AssignMissingHandles(d, &n), "assign: header with other variables");
  {
    const std::vector<Group>& g = d.Find("HEADER")->groups;
    Check(g.size() == 6 && g[1].value == "4" && g[2].value == "$HANDSEED" && g[3].value == "3C" && g[5].value == "1.0", "assign: only the seed value changes");
  }
  // no HEADER section
  File e = Drawing("2A");
  e.sections.erase(e.sections.begin());
  Check(e.Find("HEADER") == nullptr && AssignMissingHandles(e, &n) && e.sections.front().name == "HEADER" && ScanHandles(e).seed == 0x3C, "assign: a HEADER section is created at the front");
  // invalid seed text: the start is the greatest handle + 1 and the seed is replaced
  File fz = Drawing("ZZ");
  Check(AssignMissingHandles(fz, &n) && n == 1 && ScanHandles(fz).seed == 0x3C && CheckHandles(fz), "assign: an invalid seed is replaced");
  // nothing missing: only the seed is repaired
  File g = Drawing("2A");
  g.Find("ENTITIES")->groups = JoinRecords({Line("30"), Line("3a")});
  Check(AssignMissingHandles(g, &n) && n == 0 && ScanHandles(g).seed == 0x3B, "assign: nothing missing, a seed that was behind becomes 3B");
  File g2 = Drawing("00100");
  g2.Find("ENTITIES")->groups = JoinRecords({Line("30")});
  Check(AssignMissingHandles(g2, &n) && n == 0 && g2.Find("HEADER")->groups[1].value == "100", "assign: nothing missing, a seed that was ahead stays (rewritten as 100)");
  // a file without handles starts at 1
  File h;
  h.version = "AC1015";
  Section es;
  es.name = "ENTITIES";
  es.groups = JoinRecords({Line(""), Line("")});
  h.sections.push_back(es);
  Check(AssignMissingHandles(h, &n) && n == 2 && SplitRecords(h.Find("ENTITIES")->groups)[0][1].value == "1" && SplitRecords(h.Find("ENTITIES")->groups)[1][1].value == "2" && ScanHandles(h).seed == 3,
        "assign: a file without handles gets 1 and 2 and the seed 3");
  // file order across sections: ENTITIES before BLOCKS
  File o;
  o.version = "AC1015";
  Section e2;
  e2.name = "ENTITIES";
  e2.groups = JoinRecords({Line("")});
  Section b2;
  b2.name = "BLOCKS";
  b2.groups = JoinRecords({Rec("BLOCK", "", {{2, "B"}}), Line(""), Rec("ENDBLK", "")});
  o.sections.push_back(e2);
  o.sections.push_back(b2);
  Check(AssignMissingHandles(o, &n) && n == 4, "assign: ENTITIES before BLOCKS: four handles");
  {
    const HandleScan s = ScanHandles(o);
    bool order = s.handles.size() == 4 && s.handles[0].section == "BLOCKS";  // scan order is the fixed section order; check the values by record type
    unsigned long long entity = 0, block = 0, line_in_block = 0, endblk = 0;
    for (const auto& hh : s.handles) {
      if (hh.section == "ENTITIES") entity = hh.value;
      if (hh.record_type == "BLOCK") block = hh.value;
      if (hh.section == "BLOCKS" && hh.record_type == "LINE") line_in_block = hh.value;
      if (hh.record_type == "ENDBLK") endblk = hh.value;
    }
    Check(order && entity == 1 && block == 2 && line_in_block == 3 && endblk == 4 && s.seed == 5, "assign: the entity gets 1, then BLOCK 2, its LINE 3, ENDBLK 4, and the seed is 5");
  }
  // OBJECTS and TABLES records without a handle are left alone
  File t = Drawing("100");
  t.Find("OBJECTS")->groups = JoinRecords({Rec("DICTIONARY", "", {{330, "0"}})});
  Check(AssignMissingHandles(t, &n) && n == 1 && SplitRecords(t.Find("OBJECTS")->groups)[0].size() == 2, "assign: records of OBJECTS are not given handles");
}

D8_EXTRA_TEST(Sq19InteropDxfHandleRefusals) {
  using d8test::Check;
  std::string err;
  int n = 99;
  {
    File f = Drawing("2A");
    f.version = "AC1009";
    const File before = f;
    Check(!AssignMissingHandles(f, &n, &err) && !err.empty() && n == 0 && f.Find("ENTITIES")->groups == before.Find("ENTITIES")->groups && f.Find("HEADER")->groups == before.Find("HEADER")->groups,
          "refuse: release AC1009 has no handles, the file is unchanged");
    f.version = "AC1012";
    Check(AssignMissingHandles(f, &n), "refuse: AC1012 is the first release with handles (negative control)");
  }
  {
    File f = Drawing("2A");
    f.Find("ENTITIES")->groups = JoinRecords({Line("zz"), Line("")});
    const std::vector<Group> before = f.Find("ENTITIES")->groups;
    Check(!AssignMissingHandles(f, &n, &err) && err.find("zz") != std::string::npos && f.Find("ENTITIES")->groups == before, "refuse: an invalid handle, named, and the file is unchanged");
  }
  {
    File f = Drawing("2A");
    f.Find("ENTITIES")->groups = JoinRecords({Line("1F"), Line("1f"), Line("")});
    const std::vector<Group> before = f.Find("ENTITIES")->groups;
    Check(!AssignMissingHandles(f, &n, &err) && err.find("1f") != std::string::npos && f.Find("ENTITIES")->groups == before, "refuse: 1F and 1f are the same handle");
  }
  {
    File f = Drawing("2A");
    f.Find("ENTITIES")->groups = JoinRecords({Line("FFFFFFFFFFFFFFFF"), Line("")});
    const std::vector<Group> before = f.Find("ENTITIES")->groups;
    Check(!AssignMissingHandles(f, &n, &err) && f.Find("ENTITIES")->groups == before && f.Find("HEADER")->groups[1].value == "2A", "refuse: no handle value is left above FFFFFFFFFFFFFFFF");
  }
  {
    File f = Drawing("2A");
    f.Find("ENTITIES")->groups = JoinRecords({Line("FFFFFFFFFFFFFFFE"), Line(""), Line("")});
    Check(!AssignMissingHandles(f, &n, &err), "refuse: below the greatest value only FFFFFFFFFFFFFFFF is left, and the seed would have no value above it");
    f.Find("ENTITIES")->groups = JoinRecords({Line("FFFFFFFFFFFFFFFD"), Line("")});
    Check(AssignMissingHandles(f, &n) && n == 1 && SplitRecords(f.Find("ENTITIES")->groups)[1][1].value == "FFFFFFFFFFFFFFFE" && ScanHandles(f).seed == 0xFFFFFFFFFFFFFFFFULL, "refuse: with FFFFFFFFFFFFFFFD the next value FFFFFFFFFFFFFFFE is used and the seed becomes FFFFFFFFFFFFFFFF");
  }
}
