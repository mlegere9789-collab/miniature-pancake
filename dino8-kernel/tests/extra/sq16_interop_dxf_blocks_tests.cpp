// SQ16 interop squad: the DXF BLOCKS section (dxf_doc.h: BlockDef, BuildBlocksSection, ParseBlocksSection and the check Write runs on it).
//
// Row D8-AUTOCAD-DWGFID-0120 (BLOCKS section: one entry per block definition, each bracketed by BLOCK and ENDBLK) -> Sq16InteropDxfBlocksWritten,
//                                                                                                                    Sq16InteropDxfBlocksReadAndRefusals
//
// ORACLE. The public DXF reference for the BLOCKS section: after `0 SECTION / 2 BLOCKS` every block definition is a `0 BLOCK` record, the entity records
// of the block, and a `0 ENDBLK` record; `0 ENDSEC` closes the section. AC1009 (R12) BLOCK record: 8 layer, 2 name, 70 flags, 10 20 30 base point,
// 3 name, optionally 1 (the path of an external reference); ENDBLK: 8 layer. From AC1012 on the records also carry 5 handle, 330 owner (the BLOCK_RECORD
// of the block, the same on ENDBLK), the subclass markers 100 AcDbEntity, and 100 AcDbBlockBegin / 100 AcDbBlockEnd. Flags 4 and 8 mark an external
// reference and then group 1 holds the file path. The files are taken apart by the scanners of sq14_interop_dxf_support.h (written from the reference's
// ASCII and binary layouts; they share no code with dxf_doc.cpp); the expected pair lists below are written by hand from the layouts above.
//
// Clauses (w = writing, r = reading, x = refusals):
//  w1 a file with three definitions has, in its BLOCKS section, exactly three BLOCK and three ENDBLK records that alternate, in the order given, and no BLOCK
//     or ENDBLK anywhere else; an empty list gives a section with no record at all;
//  w2 AC1009 pairs: 0 BLOCK, 8, 2, 70, 10, 20, 30, 3, [1], the entities of the block in order, 0 ENDBLK, 8 (no handle, owner or subclass group);
//  w3 AC1015 and AC1032 pairs: 0 BLOCK, 5, 330, 100 AcDbEntity, 8, 100 AcDbBlockBegin, 2, 70, 10, 20, 30, 3, [1], entities, 0 ENDBLK, 5 (the end handle),
//     330 (the same owner as the BLOCK), 100 AcDbEntity, 8, 100 AcDbBlockEnd;
//  w4 the name appears in both 2 and 3, the layer in both BLOCK and ENDBLK, the flags in 70, the base point as numbers (1.5, -2.25, 0), the xref path in 1
//     only for an external reference (flag 4), nowhere else;
//  w5 the same pair lists in ASCII and in binary files;
//  w6 reading the written file and parsing the section gives back every field of every definition (name, layer, flags, base point, path, handles, owner,
//     the entity records group by group);
//  r1 a foreign file (LF line ends, padded group codes, group 3 absent, groups in another order, ENDBLK without layer) parses; names are compared without
//     regard to the case of ASCII letters;
//  x1 BuildBlocksSection refuses: an unknown release, an empty name, a 256 character name (255 is fine), each of the characters < > / \ " : ; ? * | , = `
//     in a name (a * as first character is fine, a * later is not), a name used twice (also in another case), flags -1 and 128 (127 and 0 are fine), the xref
//     flag 4 or 8 without a path, a path without the flag, an empty layer, a missing handle, owner or end handle from AC1012 on (fine in AC1009), an entity
//     record that is empty, does not start with code 0, or is BLOCK, ENDBLK, SECTION, ENDSEC or EOF; nothing is changed in `out` then;
//  x2 ParseBlocksSection refuses: a group before the first record, a BLOCK inside a block, a block without ENDBLK, an ENDBLK without BLOCK, an entity record
//     outside a block, a BLOCK with no 2 or two 2 groups, a name that differs from group 3, an invalid or repeated name, flags 128 or text, a base point
//     that is not a number, an ENDBLK whose owner differs from the BLOCK's, an xref flag without path, a path without flag;
//  x3 Write refuses a file whose BLOCKS section is not valid (an unclosed block), and writes the same file once the block is closed.
// ============================================================================================================================================
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"
#include "sq14_interop_dxf_support.h"
#include "test_registry.h"

namespace {

namespace dxf = dino8::kernel::dxf;
using dxf::BlockDef;
using dxf::Group;
using dxf::Record;
using sq14d::Pair;

std::vector<Pair> PairsOf(const std::vector<Group>& g) {
  std::vector<Pair> out;
  for (const Group& x : g) out.emplace_back(x.code, x.value);
  return out;
}

// Same code and, for numeric codes, the same number; for text codes the same text.
bool SamePairs(const std::vector<Pair>& a, const std::vector<Pair>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i].first != b[i].first) return false;
    const char k = sq14d::SpecKind(a[i].first);
    if (k == 's' || k == '?' || k == 'c') {
      if (a[i].second != b[i].second) return false;
    } else if (!sq14d::SameNumber(a[i].second, b[i].second)) {
      return false;
    }
  }
  return true;
}

// The pairs between `0 SECTION / 2 <name>` and the next `0 ENDSEC`; `found` is false when the file has no such section.
std::vector<Pair> SectionPairs(const std::vector<Pair>& all, const std::string& name, bool& found) {
  std::vector<Pair> out;
  found = false;
  for (size_t i = 0; i + 1 < all.size(); ++i) {
    if (all[i].first == 0 && all[i].second == "SECTION" && all[i + 1].first == 2 && all[i + 1].second == name) {
      found = true;
      for (size_t k = i + 2; k < all.size() && !(all[k].first == 0 && all[k].second == "ENDSEC"); ++k) out.push_back(all[k]);
      return out;
    }
  }
  return out;
}

Record Line(const char* layer, const char* x2) {
  return {{0, "LINE"}, {8, layer}, {10, "0"}, {20, "0"}, {30, "0"}, {11, x2}, {21, "0"}, {31, "0"}};
}

// An entity record with a group of every value type of the reference (double, int16, int32, int64, boolean, string, handle, chunk), so that the types of the
// groups inside a block survive in both encodings.
Record AttRecord() {
  return {{0, "ATTDEF"}, {8, "0"}, {1, "TAG"}, {70, "0"}, {40, "2.5"}, {90, "123456"}, {160, "5000000000"}, {290, "1"}, {300, "note"}, {310, "00FF7F"}, {330, "1F"}, {370, "-3"}, {420, "16777215"},
          {1071, "-5"}};
}

std::vector<BlockDef> Defs(bool handles) {
  BlockDef door;
  door.name = "Door_1";
  door.layer = "A-DOOR";
  door.base_x = 1.5;
  door.base_y = -2.25;
  door.entities = {Line("A-DOOR", "0.9"), {{0, "ARC"}, {8, "A-DOOR"}, {10, "0"}, {20, "0"}, {30, "0"}, {40, "0.9"}, {50, "0"}, {51, "90"}}};
  BlockDef ms;
  ms.name = "*Model_Space";
  BlockDef xr;
  xr.name = "XR_Site";
  xr.flags = 4;
  xr.xref_path = "C:\\proj\\U+site.dwg";  // a backslash before U+ is written as \U+005C so that it reads back as typed
  BlockDef sp;
  sp.name = "plan symbol";
  sp.layer = "0";
  sp.flags = 2;
  sp.entities = {AttRecord()};
  std::vector<BlockDef> v = {door, ms, xr, sp};
  if (handles) {
    const char* hs[4][3] = {{"1F", "1E", "20"}, {"22", "21", "23"}, {"25", "24", "26"}, {"28", "27", "29"}};
    for (size_t i = 0; i < v.size(); ++i) {
      v[i].handle = hs[i][0];
      v[i].owner = hs[i][1];
      v[i].end_handle = hs[i][2];
    }
  }
  return v;
}

// Hand-written expected pairs of one definition, R12 layout.
std::vector<Pair> R12Pairs(const std::string& name, const std::string& layer, const std::string& flags, const std::string& bx, const std::string& by,
                           const std::string& path, const std::vector<Pair>& ents) {
  std::vector<Pair> p = {{0, "BLOCK"}, {8, layer}, {2, name}, {70, flags}, {10, bx}, {20, by}, {30, "0"}, {3, name}};
  if (!path.empty()) p.push_back({1, path});
  p.insert(p.end(), ents.begin(), ents.end());
  p.push_back({0, "ENDBLK"});
  p.push_back({8, layer});
  return p;
}

std::vector<Pair> R13Pairs(const std::string& name, const std::string& layer, const std::string& flags, const std::string& bx, const std::string& by,
                           const std::string& path, const std::vector<Pair>& ents, const std::string& h, const std::string& owner, const std::string& eh) {
  std::vector<Pair> p = {{0, "BLOCK"}, {5, h}, {330, owner}, {100, "AcDbEntity"}, {8, layer}, {100, "AcDbBlockBegin"}, {2, name}, {70, flags},
                         {10, bx}, {20, by}, {30, "0"}, {3, name}};
  if (!path.empty()) p.push_back({1, path});
  p.insert(p.end(), ents.begin(), ents.end());
  for (const Pair& x : std::vector<Pair>{{0, "ENDBLK"}, {5, eh}, {330, owner}, {100, "AcDbEntity"}, {8, layer}, {100, "AcDbBlockEnd"}}) p.push_back(x);
  return p;
}

std::vector<Pair> LineEnt() { return {{0, "LINE"}, {8, "A-DOOR"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "0.9"}, {21, "0"}, {31, "0"}}; }
std::vector<Pair> ArcEnt() { return {{0, "ARC"}, {8, "A-DOOR"}, {10, "0"}, {20, "0"}, {30, "0"}, {40, "0.9"}, {50, "0"}, {51, "90"}}; }
std::vector<Pair> AttEnt() { return PairsOf(AttRecord()); }

std::vector<Pair> ExpectedR12() {
  std::vector<Pair> e;
  for (const auto& p : {R12Pairs("Door_1", "A-DOOR", "0", "1.5", "-2.25", "", [] { auto l = LineEnt(); auto a = ArcEnt(); l.insert(l.end(), a.begin(), a.end()); return l; }()),
                        R12Pairs("*Model_Space", "0", "0", "0", "0", "", {}), R12Pairs("XR_Site", "0", "4", "0", "0", "C:\\proj\\U+005CU+site.dwg", {}),
                        R12Pairs("plan symbol", "0", "2", "0", "0", "", AttEnt())}) {
    e.insert(e.end(), p.begin(), p.end());
  }
  return e;
}

std::vector<Pair> ExpectedR13() {
  std::vector<Pair> e;
  auto la = LineEnt();
  auto a = ArcEnt();
  la.insert(la.end(), a.begin(), a.end());
  for (const auto& p : {R13Pairs("Door_1", "A-DOOR", "0", "1.5", "-2.25", "", la, "1F", "1E", "20"), R13Pairs("*Model_Space", "0", "0", "0", "0", "", {}, "22", "21", "23"),
                        R13Pairs("XR_Site", "0", "4", "0", "0", "C:\\proj\\U+005CU+site.dwg", {}, "25", "24", "26"),
                        R13Pairs("plan symbol", "0", "2", "0", "0", "", AttEnt(), "28", "27", "29")}) {
    e.insert(e.end(), p.begin(), p.end());
  }
  return e;
}

dxf::File FileWith(const std::string& version, const dxf::Section& blocks) {
  dxf::File f;
  f.version = version;
  dxf::Section h;
  h.name = "HEADER";
  h.groups = {{9, "$INSUNITS"}, {70, "4"}};
  f.sections.push_back(h);
  f.sections.push_back(blocks);
  dxf::Section e;
  e.name = "ENTITIES";
  e.groups = {{0, "INSERT"}, {8, "0"}, {2, "Door_1"}, {10, "5"}, {20, "6"}, {30, "0"}};
  f.sections.push_back(e);
  return f;
}

int Count(const std::vector<Pair>& p, const char* type) {
  int n = 0;
  for (const Pair& x : p) n += (x.first == 0 && x.second == type);
  return n;
}

// 0 BLOCK and 0 ENDBLK alternate, starting with BLOCK and ending with ENDBLK.
bool Alternate(const std::vector<Pair>& p) {
  bool open = false;
  for (const Pair& x : p) {
    if (x.first != 0) continue;
    if (x.second == "BLOCK") {
      if (open) return false;
      open = true;
    } else if (x.second == "ENDBLK") {
      if (!open) return false;
      open = false;
    }
  }
  return !open;
}

bool SameDef(const BlockDef& a, const BlockDef& b) {
  if (a.name != b.name || a.layer != b.layer || a.flags != b.flags || a.xref_path != b.xref_path) return false;
  if (a.base_x != b.base_x || a.base_y != b.base_y || a.base_z != b.base_z) return false;
  if (a.entities.size() != b.entities.size()) return false;
  for (size_t i = 0; i < a.entities.size(); ++i) {
    if (!SamePairs(PairsOf(a.entities[i]), PairsOf(b.entities[i]))) return false;
  }
  return true;
}

bool Fails(const std::vector<BlockDef>& defs, const std::string& version) {
  dxf::Section out;
  out.name = "KEEP";
  out.groups = {{0, "X"}};
  std::string err;
  const bool ok = dxf::BuildBlocksSection(defs, version, out, &err);
  return !ok && out.name == "KEEP" && out.groups.size() == 1 && !err.empty();
}

bool ParseFails(const std::vector<Pair>& pairs) {
  dxf::Section s;
  s.name = "BLOCKS";
  for (const Pair& p : pairs) s.groups.push_back({p.first, p.second});
  std::vector<BlockDef> out;
  out.push_back(BlockDef());
  std::string err;
  const bool ok = dxf::ParseBlocksSection(s, out, &err);
  return !ok && out.size() == 1 && !err.empty();
}

bool ParseOk(const std::vector<Pair>& pairs, std::vector<BlockDef>& out) {
  dxf::Section s;
  s.name = "BLOCKS";
  for (const Pair& p : pairs) s.groups.push_back({p.first, p.second});
  return dxf::ParseBlocksSection(s, out, nullptr);
}

}  // namespace

D8_EXTRA_TEST(Sq16InteropDxfBlocksWritten) {
  using d8test::Check;
  for (const char* version : {"AC1009", "AC1015", "AC1032"}) {
    const bool r12 = std::string(version) == "AC1009";
    const std::vector<BlockDef> defs = Defs(!r12);
    dxf::Section blocks;
    std::string err;
    Check(dxf::BuildBlocksSection(defs, version, blocks, &err) && blocks.name == "BLOCKS", (std::string(version) + ": the builder accepts the four definitions").c_str());
    const std::vector<Pair> want = r12 ? ExpectedR12() : ExpectedR13();
    // in memory the path is as typed (the \U+005C escape is the file's)
    std::vector<Pair> want_mem = want;
    for (Pair& p : want_mem) {
      if (p.first == 1 && p.second == "C:\\proj\\U+005CU+site.dwg") p.second = "C:\\proj\\U+site.dwg";
    }
    Check(SamePairs(PairsOf(blocks.groups), want_mem), (std::string(version) + ": built groups equal the hand-written BLOCK ... ENDBLK pair lists (w2, w3, w4)").c_str());
    for (bool binary : {false, true}) {
      const std::string tag = std::string(version) + (binary ? " binary" : " ascii");
      const std::string path = sq14d::TempPath(std::string("blk_") + version + (binary ? "b" : "a") + ".dxf");
      dxf::WriteOptions opt;
      opt.binary = binary;
      Check(dxf::Write(path, FileWith(version, blocks), opt) == dino8::kernel::Result::Ok, (tag + ": Write succeeds").c_str());
      const std::string bytes = sq14d::ReadBytes(path);
      bool ok = false;
      const std::vector<Pair> all = binary ? sq14d::BinaryPairs(bytes, r12, ok) : sq14d::AsciiPairs(bytes, ok);
      Check(ok && !all.empty(), (tag + ": the scanner reads the whole file").c_str());
      bool found = false;
      const std::vector<Pair> got = SectionPairs(all, "BLOCKS", found);
      Check(found && SamePairs(got, want), (tag + ": the BLOCKS section holds exactly the expected pairs (w5)").c_str());
      Check(Count(got, "BLOCK") == 4 && Count(got, "ENDBLK") == 4 && Alternate(got), (tag + ": four BLOCK and four ENDBLK records, alternating (w1)").c_str());
      Check(Count(all, "BLOCK") == 4 && Count(all, "ENDBLK") == 4, (tag + ": no BLOCK or ENDBLK outside the BLOCKS section").c_str());
      // The names, in file order.
      std::vector<std::string> names;
      for (size_t i = 0; i + 1 < got.size(); ++i) {
        if (got[i].first == 0 && got[i].second == "BLOCK") {
          for (size_t k = i + 1; k < got.size() && got[k].second != "ENDBLK"; ++k) {
            if (got[k].first == 2) names.push_back(got[k].second);
          }
        }
      }
      Check(names == std::vector<std::string>({"Door_1", "*Model_Space", "XR_Site", "plan symbol"}), (tag + ": definitions in the order given").c_str());
      // The xref path occurs once, with the xref block.
      int ones = 0;
      for (const Pair& p : got) ones += (p.first == 1 && p.second == "C:\\proj\\U+005CU+site.dwg");
      Check(ones == 1, (tag + ": the xref path is written once (w4)").c_str());
      // w6: read back.
      dxf::File back;
      std::string rerr;
      Check(dxf::Read(path, back, &rerr) == dino8::kernel::Result::Ok && back.version == version, (tag + ": the file reads back").c_str());
      const dxf::Section* bs = back.Find("BLOCKS");
      std::vector<BlockDef> parsed;
      Check(bs && dxf::ParseBlocksSection(*bs, parsed, &rerr) && parsed.size() == defs.size(), (tag + ": the read section parses to four definitions").c_str());
      bool same = parsed.size() == defs.size();
      for (size_t i = 0; same && i < parsed.size(); ++i) {
        same = SameDef(parsed[i], defs[i]);
        if (!r12) same = same && parsed[i].handle == defs[i].handle && parsed[i].owner == defs[i].owner && parsed[i].end_handle == defs[i].end_handle;
      }
      Check(same, (tag + ": every field of every definition survives (w6)").c_str());
      std::remove(path.c_str());
    }
  }
  // w1: no definition gives an empty section.
  {
    dxf::Section empty;
    Check(dxf::BuildBlocksSection({}, "AC1015", empty) && empty.name == "BLOCKS" && empty.groups.empty(), "no definitions: an empty BLOCKS section");
    const std::string path = sq14d::TempPath("blk_empty.dxf");
    Check(dxf::Write(path, FileWith("AC1015", empty)) == dino8::kernel::Result::Ok, "the empty section is written");
    bool ok = false, found = false;
    const std::vector<Pair> all = sq14d::AsciiPairs(sq14d::ReadBytes(path), ok);
    const std::vector<Pair> got = SectionPairs(all, "BLOCKS", found);
    Check(ok && found && got.empty() && Count(all, "BLOCK") == 0, "the file has a BLOCKS section without any record");
    std::remove(path.c_str());
  }
  // w4 negative controls: the xref path is not written for an ordinary block, flags are written as given.
  {
    BlockDef b;
    b.name = "Plain";
    b.flags = 8;
    b.xref_path = "x.dwg";
    dxf::Section s;
    Check(dxf::BuildBlocksSection({b}, "AC1009", s) && SamePairs(PairsOf(s.groups), R12Pairs("Plain", "0", "8", "0", "0", "x.dwg", {})), "flag 8 (overlay) takes the path too");
    BlockDef c;
    c.name = "Plain";
    dxf::Section s2;
    Check(dxf::BuildBlocksSection({c}, "AC1009", s2) && SamePairs(PairsOf(s2.groups), R12Pairs("Plain", "0", "0", "0", "0", "", {})) && Count(PairsOf(s2.groups), "BLOCK") == 1,
          "an ordinary block has no group 1");
  }
}

D8_EXTRA_TEST(Sq16InteropDxfBlocksReadAndRefusals) {
  using d8test::Check;
  // r1: a foreign AC1015 file: LF line ends, padded codes, shuffled order, no group 3, no ENDBLK layer, a BLOCK name in another case in a second file.
  {
    const std::string text =
        "  0\nSECTION\n  2\nHEADER\n  9\n$ACADVER\n  1\nAC1015\n  0\nENDSEC\n"
        "  0\nSECTION\n  2\nBLOCKS\n"
        "  0\nBLOCK\n  2\nStair\n  8\nA-STAIR\n330\n3A\n  5\n3B\n 70\n  2  \n 30\n0.0\n 20\n-7.5\n 10\n3\n100\nAcDbBlockBegin\n"
        "  0\nLINE\n  8\nA-STAIR\n 10\n0\n 20\n0\n 30\n0\n 11\n1\n 21\n1\n 31\n0\n"
        "  0\nENDBLK\n  5\n3C\n330\n3A\n"
        "  0\nBLOCK\n  8\n0\n  2\nSecond\n 70\n0\n 10\n0\n 20\n0\n 30\n0\n  3\nSecond\n  0\nENDBLK\n  8\n0\n"
        "  0\nENDSEC\n  0\nSECTION\n  2\nENTITIES\n  0\nENDSEC\n  0\nEOF\n";
    const std::string path = sq14d::TempPath("blk_foreign.dxf");
    sq14d::WriteBytes(path, text);
    dxf::File f;
    std::string err;
    Check(dxf::Read(path, f, &err) == dino8::kernel::Result::Ok && f.version == "AC1015", "the foreign file reads");
    const dxf::Section* s = f.Find("BLOCKS");
    std::vector<BlockDef> defs;
    Check(s && dxf::ParseBlocksSection(*s, defs, &err) && defs.size() == 2, "it holds two definitions");
    bool trimmed = false;
    if (s) {
      for (const Group& g : s->groups) trimmed = trimmed || (g.code == 70 && g.value == "2");
    }
    Check(trimmed, "the padded flags value '  2  ' is read as 2 (r1)");
    if (defs.size() == 2) {
      Check(defs[0].name == "Stair" && defs[0].layer == "A-STAIR" && defs[0].flags == 2 && defs[0].base_x == 3 && defs[0].base_y == -7.5 && defs[0].base_z == 0, "the first definition's fields, whatever the order of the groups");
      Check(defs[0].handle == "3B" && defs[0].owner == "3A" && defs[0].end_handle == "3C" && defs[0].xref_path.empty(), "its handles and owner");
      Check(defs[0].entities.size() == 1 && defs[0].entities[0][0].value == "LINE" && defs[0].entities[0].size() == 8, "its one LINE entity with all eight groups");
      Check(defs[1].name == "Second" && defs[1].layer == "0" && defs[1].entities.empty() && defs[1].handle.empty(), "the second definition (R12 style records) is empty");
    }
    std::remove(path.c_str());
    // Names are compared without regard to the case of ASCII letters.
    std::vector<Pair> dup = {{0, "BLOCK"}, {2, "Door"}, {0, "ENDBLK"}, {0, "BLOCK"}, {2, "DOOR"}, {0, "ENDBLK"}};
    Check(ParseFails(dup), "Door and DOOR are one name: parse refused");
    std::vector<Pair> dup2 = {{0, "BLOCK"}, {2, "Door"}, {0, "ENDBLK"}, {0, "BLOCK"}, {2, "Door2"}, {0, "ENDBLK"}};
    std::vector<BlockDef> two;
    Check(ParseOk(dup2, two) && two.size() == 2, "Door and Door2 are two names");
    Check(dxf::Read(sq14d::TempPath("blk_missing_file.dxf"), f, &err) == dino8::kernel::Result::Failed, "a missing file is refused by Read");
  }
  // x1: builder refusals.
  {
    const std::vector<BlockDef> ok1 = Defs(true);
    Check(!Fails(ok1, "AC1015"), "x1: the sample definitions are accepted");
    Check(Fails(ok1, "AC1099") && Fails(ok1, ""), "x1: an unknown release is refused");
    auto with = [&](auto mutate, const std::string& v) {
      std::vector<BlockDef> d = Defs(v != "AC1009");
      mutate(d[0]);
      return Fails(d, v);
    };
    Check(with([](BlockDef& b) { b.name = ""; }, "AC1009"), "x1: an empty name");
    Check(!with([](BlockDef& b) { b.name = std::string(255, 'a'); }, "AC1009") && with([](BlockDef& b) { b.name = std::string(256, 'a'); }, "AC1009"), "x1: 255 characters are fine, 256 are not");
    for (char c : std::string("<>/\\\":;?*|,=`")) {
      Check(with([c](BlockDef& b) { b.name = std::string("a") + c + "b"; }, "AC1009"), (std::string("x1: the character ") + c + " in a name is refused").c_str());
      Check(with([c](BlockDef& b) { b.name = std::string("ab") + c; }, "AC1009"), (std::string("x1: the character ") + c + " at the end of a name is refused").c_str());
      if (c != '*') Check(with([c](BlockDef& b) { b.name = std::string(1, c) + "ab"; }, "AC1009"), (std::string("x1: the character ") + c + " at the start of a name is refused").c_str());
    }
    Check(!with([](BlockDef& b) { b.name = "*U12"; }, "AC1009"), "x1: a leading * is fine");
    Check(with([](BlockDef& b) { b.name = "**U12"; }, "AC1009"), "x1: a second * is not");
    Check(!with([](BlockDef& b) { b.name = "ms"; }, "AC1009"), "x1: ordinary names are fine");
    {
      std::vector<BlockDef> d = Defs(false);
      d[1].name = "DOOR_1";
      Check(Fails(d, "AC1009"), "x1: a name repeated in another case is refused");
      d[0].name = "DOOR_1";
      d[1].name = "door_1";
      Check(Fails(d, "AC1009"), "x1: a name repeated in lower case after an upper case one is refused as well");
      d[0].name = "door_1";
      d[1].name = "DOOR_1";
      Check(Fails(d, "AC1009"), "x1: and upper case after lower case");
      d[1].name = "Door_2";
      Check(!Fails(d, "AC1009"), "x1: a different name is fine");
      d[0].name = "A_door";
      d[1].name = "B_door";
      Check(!Fails(d, "AC1009"), "x1: names that differ only in the first character are different");
    }
    Check(with([](BlockDef& b) { b.flags = -1; }, "AC1009") && with([](BlockDef& b) { b.flags = 128; }, "AC1009"), "x1: flags -1 and 128 are refused");
    Check(!with([](BlockDef& b) { b.flags = 127 & ~12; }, "AC1009") && !with([](BlockDef& b) { b.flags = 0; }, "AC1009"), "x1: flags 115 and 0 are fine");
    Check(with([](BlockDef& b) { b.flags = 4; }, "AC1009") && with([](BlockDef& b) { b.flags = 8; }, "AC1009"), "x1: the xref flag 4 or 8 without a path is refused");
    Check(with([](BlockDef& b) { b.xref_path = "a.dwg"; }, "AC1009"), "x1: a path without the xref flag is refused");
    Check(!with([](BlockDef& b) { b.flags = 4 | 16; b.xref_path = "a.dwg"; }, "AC1009"), "x1: flag 4 with a path is fine");
    Check(with([](BlockDef& b) { b.layer = ""; }, "AC1009"), "x1: an empty layer is refused");
    Check(with([](BlockDef& b) { b.handle = ""; }, "AC1015") && with([](BlockDef& b) { b.owner = ""; }, "AC1015") && with([](BlockDef& b) { b.end_handle = ""; }, "AC1015"),
          "x1: a missing handle, owner or end handle is refused from AC1012 on");
    Check(with([](BlockDef& b) { b.handle = ""; }, "AC1012") && with([](BlockDef& b) { b.handle = ""; }, "AC1032"), "x1: also in AC1012 and AC1032");
    {
      std::vector<BlockDef> d = Defs(false);
      d[0].handle = d[0].owner = d[0].end_handle = "";
      Check(!Fails(d, "AC1009"), "x1: the handles are not needed in AC1009");
    }
    for (const char* bad : {"BLOCK", "ENDBLK", "SECTION", "ENDSEC", "EOF"}) {
      Check(with([bad](BlockDef& b) { b.entities.push_back({{0, bad}}); }, "AC1009"), (std::string("x1: an entity record of type ") + bad + " is refused").c_str());
    }
    Check(with([](BlockDef& b) { b.entities.push_back({}); }, "AC1009"), "x1: an empty entity record is refused");
    Check(with([](BlockDef& b) { b.entities.push_back({{8, "0"}, {0, "LINE"}}); }, "AC1009"), "x1: an entity record that does not start with code 0 is refused");
  }
  // x2: parse refusals, each from a good list with one fault.
  {
    const std::vector<Pair> good = {{0, "BLOCK"}, {8, "0"}, {2, "A"}, {70, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {3, "A"}, {0, "ENDBLK"}, {8, "0"}};
    std::vector<BlockDef> d;
    Check(ParseOk(good, d) && d.size() == 1 && d[0].name == "A", "x2: the good list parses");
    auto cat = [&](std::vector<Pair> a, const std::vector<Pair>& b) {
      a.insert(a.end(), b.begin(), b.end());
      return a;
    };
    Check(ParseFails(cat({{8, "0"}}, good)), "x2: a group before the first record");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {0, "BLOCK"}, {2, "B"}, {0, "ENDBLK"}, {0, "ENDBLK"}}), "x2: a BLOCK inside a block");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {0, "BLOCK"}, {2, "B"}, {0, "ENDBLK"}}), "x2: two BLOCK records closed by one ENDBLK");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {0, "LINE"}, {8, "0"}}), "x2: a block without ENDBLK");
    Check(ParseFails(cat(good, {{0, "ENDBLK"}})), "x2: an ENDBLK without BLOCK");
    Check(ParseFails(cat(good, {{0, "LINE"}, {8, "0"}})), "x2: an entity outside a block");
    Check(ParseFails({{0, "LINE"}, {0, "BLOCK"}, {2, "A"}, {0, "ENDBLK"}}), "x2: an entity before the first block");
    Check(ParseFails({{0, "BLOCK"}, {8, "0"}, {0, "ENDBLK"}}), "x2: a BLOCK without a name");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {2, "B"}, {0, "ENDBLK"}}), "x2: a BLOCK with two names");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {3, "B"}, {0, "ENDBLK"}}), "x2: a group 3 that differs from the name");
    Check(ParseFails({{0, "BLOCK"}, {2, "A<B"}, {0, "ENDBLK"}}) && ParseFails({{0, "BLOCK"}, {2, ""}, {0, "ENDBLK"}}), "x2: an invalid name");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {70, "128"}, {0, "ENDBLK"}}) && ParseFails({{0, "BLOCK"}, {2, "A"}, {70, "x"}, {0, "ENDBLK"}}) &&
              ParseFails({{0, "BLOCK"}, {2, "A"}, {70, "-1"}, {0, "ENDBLK"}}),
          "x2: flags 128, text and -1");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {70, "1"}, {70, "1"}, {0, "ENDBLK"}}), "x2: two flags groups");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {10, "abc"}, {0, "ENDBLK"}}), "x2: a base point that is not a number");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {330, "1E"}, {0, "ENDBLK"}, {330, "1F"}}), "x2: an ENDBLK whose owner differs");
    Check(ParseOk({{0, "BLOCK"}, {2, "A"}, {330, "1E"}, {0, "ENDBLK"}, {330, "1E"}}, d) && d.size() == 1, "x2: an ENDBLK with the same owner is fine");
    Check(ParseOk({{0, "BLOCK"}, {2, "A"}, {330, "1E"}, {0, "ENDBLK"}}, d) && d.size() == 1, "x2: an ENDBLK without owner is fine");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {70, "4"}, {0, "ENDBLK"}}), "x2: the xref flag without a path");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {1, "p.dwg"}, {0, "ENDBLK"}}), "x2: a path without the xref flag");
    Check(ParseOk({{0, "BLOCK"}, {2, "A"}, {70, "4"}, {1, "p.dwg"}, {0, "ENDBLK"}}, d) && d.size() == 1 && d[0].xref_path == "p.dwg" && d[0].flags == 4, "x2: flag 4 with a path is fine");
    Check(ParseFails({{0, "BLOCK"}, {2, "A"}, {0, "SECTION"}, {0, "ENDBLK"}}), "x2: a SECTION record inside a block");
    Check(ParseOk({}, d) && d.empty(), "x2: no groups at all parse to no definitions");
  }
  // x3: Write refuses an unclosed block and accepts the closed one.
  {
    dxf::Section s;
    s.name = "BLOCKS";
    s.groups = {{0, "BLOCK"}, {8, "0"}, {2, "A"}, {70, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {3, "A"}};
    const std::string path = sq14d::TempPath("blk_unclosed.dxf");
    Check(dxf::Write(path, FileWith("AC1009", s)) == dino8::kernel::Result::Failed, "x3: Write refuses a BLOCKS section with an unclosed block");
    s.groups.push_back({0, "ENDBLK"});
    s.groups.push_back({8, "0"});
    Check(dxf::Write(path, FileWith("AC1009", s)) == dino8::kernel::Result::Ok, "x3: the same section closed is written");
    std::remove(path.c_str());
    // x3: an entity group of the wrong type inside a block, and two blocks with the same handle, are refused by Write.
    BlockDef bad;
    bad.name = "Bad";
    bad.entities = {{{0, "LINE"}, {8, "0"}, {10, "abc"}}};
    dxf::Section bs;
    Check(dxf::BuildBlocksSection({bad}, "AC1009", bs) && dxf::Write(path, FileWith("AC1009", bs)) == dino8::kernel::Result::Failed, "x3: a coordinate that is text inside a block is refused by Write");
    std::vector<BlockDef> twins = Defs(true);
    twins[1].handle = twins[0].handle;
    dxf::Section ts;
    Check(dxf::BuildBlocksSection(twins, "AC1015", ts) && dxf::Write(path, FileWith("AC1015", ts)) == dino8::kernel::Result::Failed, "x3: two blocks with the same handle are refused by Write");
    twins[1].handle = "99";
    dxf::Section ts2;
    Check(dxf::BuildBlocksSection(twins, "AC1015", ts2) && dxf::Write(path, FileWith("AC1015", ts2)) == dino8::kernel::Result::Ok, "x3: with different handles the same blocks are written");
    std::remove(path.c_str());
  }
}
