// SQ16 interop squad: PURGE of unreferenced definitions in a DXF document (dino8-kernel/include/dino8/kernel/dxf_purge.h: PurgeUnreferenced).
//
// Row D8-AUTOCAD-DWGFID-0237 (purge unreferenced layers, blocks, linetypes and styles; erasing objects leaves their definitions behind)
//   -> Sq16InteropDxfPurgeUnreferenced, Sq16InteropDxfPurgeEdgeCases
//
// ORACLE. The use rules written in dxf_purge.h, applied by hand to the sample drawing below (the expectations are the lists written in this comment and in the
// test, worked out before running anything):
//   ENTITIES: LINE on layer "walls" (lower case), linetype CENTER; TEXT on WALLS, style ARIAL; INSERT "Door1" on WALLS.
//   BLOCKS:   *Model_Space and *Paper_Space (special, kept); DOOR1 (block layer BLKLAYER, LINE on DOORS, INSERT of NESTED); NESTED (CIRCLE on NESTLAYER); GHOST (block layer ONLYBLK, a TEXT with
//             style GHOSTSTYLE and linetype PHANTOM, never inserted); UNUSED (never inserted).
//   TABLES:   layers 0, WALLS, DOORS(linetype DASHED), NESTLAYER, BLKLAYER, OLD(HIDDEN), ONLYBLK(PHANTOM), CUR, Defpoints; linetypes ByBlock, ByLayer, Continuous, DASHED, HIDDEN, PHANTOM,
//             CENTER, DOT; styles Standard, ARIAL, OLDSTYLE, GHOSTSTYLE; (from AC1012: BLOCK_RECORD of every block).
//   HEADER:   $CLAYER = CUR, $CELTYPE = DOT, $TEXTSTYLE = OLDSTYLE.
//   Reachable blocks: the two special ones, DOOR1 (inserted), NESTED (inserted by DOOR1); GHOST and UNUSED are not reached.
//   In use: layers 0 (fixed), WALLS, DOORS (DOOR1's line), BLKLAYER (the layer of DOOR1's BLOCK record), NESTLAYER (NESTED's circle), CUR ($CLAYER), Defpoints (fixed);
//   not OLD, not ONLYBLK (only GHOST).
//   Linetypes: ByBlock, ByLayer, Continuous (fixed), CENTER (the LINE), DASHED (named by the kept layer DOORS), DOT ($CELTYPE); not HIDDEN (only the purged layer OLD), PHANTOM (the purged
//   layer ONLYBLK and the purged block GHOST). Styles: Standard (fixed), ARIAL (the TEXT), OLDSTYLE ($TEXTSTYLE); not GHOSTSTYLE (only GHOST).
//   Removed, in file order: blocks GHOST, UNUSED; layers OLD, ONLYBLK; linetypes HIDDEN, PHANTOM; style GHOSTSTYLE (7 in all).
//
// Clauses (Sq16InteropDxfPurgeUnreferenced):
//  u1 the report lists exactly the removed names in file order, per kind, and the tables and BLOCKS hold exactly the remaining entries in their order (AC1009 and AC1015);
//  u2 the fixed definitions stay although nothing uses them (layer 0 and Defpoints, linetypes ByBlock, ByLayer, Continuous, style Standard, *Model_Space, *Paper_Space) and so
//     do $CLAYER's layer CUR, DASHED (named by a kept layer) and NESTED (reached through another block); names compare without regard to case;
//  u3 the layers, linetypes and styles that only a purged block used go in the same call (ONLYBLK, PHANTOM, GHOSTSTYLE);
//  u4 the 70 counts of the tables equal their entries afterwards, the BLOCK_RECORD of a removed block goes with it (AC1015), the kept blocks and every other section (HEADER,
//     ENTITIES) are group for group as before, and the purged document is written and read back (CheckFile accepts it);
//  u5 a second purge removes nothing and changes nothing;
//  u6 erasing an entity alone leaves its definitions: with the TEXT erased and no purge ARIAL is still in the file, with the purge it goes (and only it of the styles in use).
// Clauses (Sq16InteropDxfPurgeEdgeCases):
//  e1 blocks that insert each other and are not reached are both purged; reached from ENTITIES both stay;
//  e2 an OBJECTS record whose owner (330) is the handle of a layer entry, or of a block's BLOCK_RECORD, keeps that definition, and so does a handle named by a 340, 350 or 360 group; without such a record they go;
//  e3 a TABLES section that does not parse (wrong 70 count) or a BLOCKS section that does not parse makes PurgeUnreferenced return false with a message and change nothing;
//  e4 a file without TABLES and BLOCKS purges nothing and returns true; empty report;
//  e7 names compare without regard to case through the whole alphabet (a and z included);
//  e6 a DIMENSION record names a block by its group 2 (any case) and keeps it; an ATTDEF record's group 2 (a tag) names nothing.
// ============================================================================================================================================
#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"
#include "dino8/kernel/dxf_purge.h"
#include "sq14_interop_dxf_support.h"
#include "test_registry.h"

namespace {

namespace dxf = dino8::kernel::dxf;
using dxf::Group;
using dxf::Record;
using sq14d::Pair;

std::vector<Group> G(const std::vector<Pair>& p) {
  std::vector<Group> out;
  for (const Pair& x : p) out.push_back({x.first, x.second});
  return out;
}

struct Sample {
  bool r13 = false;
  int next = 0x100;
  std::string H() {
    char b[16];
    std::snprintf(b, sizeof b, "%X", next++);
    return b;
  }
};

Record LayerRec(Sample& s, const std::string& name, const std::string& ltype) {
  Record r = {{0, "LAYER"}};
  if (s.r13) {
    r.push_back({5, s.H()});
    r.push_back({330, "2"});
    r.push_back({100, "AcDbSymbolTableRecord"});
    r.push_back({100, "AcDbLayerTableRecord"});
  }
  r.push_back({2, name});
  r.push_back({70, "0"});
  r.push_back({62, "7"});
  r.push_back({6, ltype});
  return r;
}
Record LtypeRec(Sample& s, const std::string& name) {
  Record r = {{0, "LTYPE"}};
  if (s.r13) {
    r.push_back({5, s.H()});
    r.push_back({330, "5"});
    r.push_back({100, "AcDbSymbolTableRecord"});
    r.push_back({100, "AcDbLinetypeTableRecord"});
  }
  r.push_back({2, name});
  r.push_back({70, "0"});
  r.push_back({3, name + " line"});
  r.push_back({72, "65"});
  r.push_back({73, "0"});
  r.push_back({40, "0"});
  return r;
}
Record StyleRec(Sample& s, const std::string& name) {
  Record r = {{0, "STYLE"}};
  if (s.r13) {
    r.push_back({5, s.H()});
    r.push_back({330, "3"});
    r.push_back({100, "AcDbSymbolTableRecord"});
    r.push_back({100, "AcDbTextStyleTableRecord"});
  }
  r.push_back({2, name});
  r.push_back({70, "0"});
  r.push_back({40, "0"});
  r.push_back({41, "1"});
  r.push_back({3, "txt"});
  return r;
}
Record BlockRecordRec(Sample& s, const std::string& name, std::string& handle_out) {
  Record r = {{0, "BLOCK_RECORD"}};
  handle_out = s.H();
  r.push_back({5, handle_out});
  r.push_back({330, "1"});
  r.push_back({100, "AcDbSymbolTableRecord"});
  r.push_back({100, "AcDbBlockTableRecord"});
  r.push_back({2, name});
  return r;
}

struct Built {
  dxf::File file;
  std::string layer_old_handle, unused_record_handle;
};

Built Build(const std::string& version) {
  Built b;
  Sample s;
  s.r13 = version != "AC1009";
  dxf::File& f = b.file;
  f.version = version;
  dxf::Section header;
  header.name = "HEADER";
  header.groups = G({{9, "$CLAYER"}, {8, "CUR"}, {9, "$CELTYPE"}, {6, "DOT"}, {9, "$TEXTSTYLE"}, {7, "OLDSTYLE"}});
  f.sections.push_back(header);
  std::vector<dxf::Table> tables;
  auto header_groups = [&](const char* handle, const char* owner, const char* marker) { return s.r13 ? G({{5, handle}, {330, owner}, {100, marker}}) : std::vector<Group>(); };
  dxf::Table layers{"LAYER", header_groups("2", "0", "AcDbSymbolTable"), {}};
  for (const auto& l : std::vector<std::pair<const char*, const char*>>{{"0", "Continuous"}, {"WALLS", "Continuous"}, {"DOORS", "DASHED"}, {"NESTLAYER", "Continuous"}, {"BLKLAYER", "Continuous"}, {"OLD", "HIDDEN"},
                                                                         {"ONLYBLK", "PHANTOM"}, {"CUR", "Continuous"}, {"Defpoints", "Continuous"}}) {
    layers.entries.push_back(LayerRec(s, l.first, l.second));
    if (std::string(l.first) == "OLD") b.layer_old_handle = layers.entries.back()[1].value;
  }
  if (!s.r13) b.layer_old_handle.clear();
  dxf::Table ltypes{"LTYPE", header_groups("5", "0", "AcDbSymbolTable"), {}};
  for (const char* n : {"ByBlock", "ByLayer", "Continuous", "DASHED", "HIDDEN", "PHANTOM", "CENTER", "DOT"}) ltypes.entries.push_back(LtypeRec(s, n));
  dxf::Table styles{"STYLE", header_groups("3", "0", "AcDbSymbolTable"), {}};
  for (const char* n : {"Standard", "ARIAL", "OLDSTYLE", "GHOSTSTYLE"}) styles.entries.push_back(StyleRec(s, n));
  tables.push_back(layers);
  tables.push_back(ltypes);
  tables.push_back(styles);
  std::vector<dxf::BlockDef> blocks;
  auto block = [&](const std::string& name, const std::string& layer, std::vector<Record> ents) {
    dxf::BlockDef d;
    d.name = name;
    d.layer = layer;
    d.entities = std::move(ents);
    if (s.r13) {
      std::string rec;
      d.owner = s.H();  // the BLOCK_RECORD handle is recorded in the table below
      d.handle = s.H();
      d.end_handle = s.H();
    }
    blocks.push_back(d);
  };
  block("*Model_Space", "0", {});
  block("*Paper_Space", "0", {});
  block("DOOR1", "BLKLAYER", {{{0, "LINE"}, {8, "DOORS"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}}, {{0, "INSERT"}, {8, "0"}, {2, "NESTED"}, {10, "0"}, {20, "0"}, {30, "0"}}});
  block("NESTED", "0", {{{0, "CIRCLE"}, {8, "NESTLAYER"}, {10, "0"}, {20, "0"}, {30, "0"}, {40, "1"}}});
  block("GHOST", "ONLYBLK", {{{0, "TEXT"}, {8, "0"}, {6, "PHANTOM"}, {7, "GHOSTSTYLE"}, {10, "0"}, {20, "0"}, {30, "0"}, {40, "1"}, {1, "boo"}}});
  block("UNUSED", "0", {});
  if (s.r13) {
    dxf::Table brs{"BLOCK_RECORD", header_groups("1", "0", "AcDbSymbolTable"), {}};
    for (const dxf::BlockDef& d : blocks) {
      Record r = {{0, "BLOCK_RECORD"}, {5, d.owner}, {330, "1"}, {100, "AcDbSymbolTableRecord"}, {100, "AcDbBlockTableRecord"}, {2, d.name}};
      brs.entries.push_back(r);
      if (d.name == "UNUSED") b.unused_record_handle = d.owner;
    }
    tables.insert(tables.begin(), brs);
  }
  dxf::Section tsec;
  dxf::BuildTablesSection(tables, tsec);
  f.sections.push_back(tsec);
  dxf::Section bsec;
  dxf::BuildBlocksSection(blocks, version, bsec);
  f.sections.push_back(bsec);
  dxf::Section ents;
  ents.name = "ENTITIES";
  ents.groups = G({{0, "LINE"}, {8, "walls"}, {6, "CENTER"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "5"}, {21, "5"}, {31, "0"},
                   {0, "TEXT"}, {8, "WALLS"}, {7, "ARIAL"}, {10, "0"}, {20, "0"}, {30, "0"}, {40, "2"}, {1, "hi"},
                   {0, "INSERT"}, {8, "WALLS"}, {2, "Door1"}, {10, "1"}, {20, "1"}, {30, "0"}});
  f.sections.push_back(ents);
  return b;
}

std::vector<std::string> Names(const dxf::File& f, const char* table) {
  std::vector<std::string> out;
  std::vector<dxf::Table> ts;
  const dxf::Section* s = f.Find("TABLES");
  if (!s || !dxf::ParseTablesSection(*s, ts)) return {"<unparsable>"};
  for (const dxf::Table& t : ts) {
    if (t.name != table) continue;
    for (const Record& r : t.entries) {
      for (const Group& g : r) {
        if (g.code == 2) {
          out.push_back(g.value);
          break;
        }
      }
    }
  }
  return out;
}

std::vector<std::string> BlockNames(const dxf::File& f) {
  std::vector<std::string> out;
  std::vector<dxf::BlockDef> bs;
  const dxf::Section* s = f.Find("BLOCKS");
  if (!s || !dxf::ParseBlocksSection(*s, bs)) return {"<unparsable>"};
  for (const dxf::BlockDef& b : bs) out.push_back(b.name);
  return out;
}

bool SameSection(const dxf::File& a, const dxf::File& b, const char* name) {
  const dxf::Section* x = a.Find(name);
  const dxf::Section* y = b.Find(name);
  if (!x || !y) return x == y;
  return x->groups == y->groups;
}

using V = std::vector<std::string>;

}  // namespace

D8_EXTRA_TEST(Sq16InteropDxfPurgeUnreferenced) {
  using d8test::Check;
  for (const char* version : {"AC1009", "AC1015"}) {
    const std::string tag = version;
    Built b = Build(version);
    const dxf::File before = b.file;
    // The sample before the purge holds everything (u6 control).
    Check(Names(before, "LAYER").size() == 9 && Names(before, "LTYPE").size() == 8 && Names(before, "STYLE").size() == 4 && BlockNames(before).size() == 6, (tag + ": the sample holds 9 layers, 8 linetypes, 4 styles, 6 blocks").c_str());
    dxf::PurgeReport rep;
    std::string err;
    Check(dxf::PurgeUnreferenced(b.file, rep, &err), (tag + ": the purge runs").c_str());
    Check(rep.blocks == V({"GHOST", "UNUSED"}) && rep.layers == V({"OLD", "ONLYBLK"}) && rep.linetypes == V({"HIDDEN", "PHANTOM"}) && rep.styles == V({"GHOSTSTYLE"}) && rep.Total() == 7,
          (tag + ": removed blocks GHOST UNUSED, layers OLD ONLYBLK, linetypes HIDDEN PHANTOM, style GHOSTSTYLE (u1, u3)").c_str());
    Check(Names(b.file, "LAYER") == V({"0", "WALLS", "DOORS", "NESTLAYER", "BLKLAYER", "CUR", "Defpoints"}), (tag + ": remaining layers in order, 0 / CUR / Defpoints kept without users, BLKLAYER used by a block record (u1, u2)").c_str());
    Check(Names(b.file, "LTYPE") == V({"ByBlock", "ByLayer", "Continuous", "DASHED", "CENTER", "DOT"}), (tag + ": remaining linetypes: the fixed ones, DASHED (kept layer DOORS), CENTER (entity), DOT ($CELTYPE) (u2)").c_str());
    Check(Names(b.file, "STYLE") == V({"Standard", "ARIAL", "OLDSTYLE"}), (tag + ": remaining styles Standard, ARIAL (the TEXT) and OLDSTYLE ($TEXTSTYLE)").c_str());
    Check(BlockNames(b.file) == V({"*Model_Space", "*Paper_Space", "DOOR1", "NESTED"}), (tag + ": remaining blocks: the special ones, DOOR1 and the nested NESTED (u2)").c_str());
    if (std::string(version) != "AC1009") Check(Names(b.file, "BLOCK_RECORD") == V({"*Model_Space", "*Paper_Space", "DOOR1", "NESTED"}), (tag + ": the BLOCK_RECORD entries of GHOST and UNUSED go with their blocks (u4)").c_str());
    // u4: counts, other sections, kept blocks as they were.
    std::vector<dxf::Table> ts;
    Check(dxf::ParseTablesSection(*b.file.Find("TABLES"), ts, &err), (tag + ": the TABLES section still parses, so every 70 count equals its entries (u4)").c_str());
    Check(SameSection(before, b.file, "HEADER") && SameSection(before, b.file, "ENTITIES"), (tag + ": HEADER and ENTITIES are unchanged (u4)").c_str());
    {
      std::vector<dxf::BlockDef> old_defs, new_defs;
      dxf::ParseBlocksSection(*before.Find("BLOCKS"), old_defs);
      dxf::ParseBlocksSection(*b.file.Find("BLOCKS"), new_defs);
      bool same = new_defs.size() == 4;
      for (size_t i = 0, j = 0; same && i < old_defs.size(); ++i) {
        if (old_defs[i].name == "GHOST" || old_defs[i].name == "UNUSED") continue;
        same = j < new_defs.size() && new_defs[j].name == old_defs[i].name && new_defs[j].entities == old_defs[i].entities && new_defs[j].handle == old_defs[i].handle && new_defs[j].layer == old_defs[i].layer;
        ++j;
      }
      Check(same, (tag + ": the kept blocks are as before, entities and handles (u4)").c_str());
    }
    const std::string path = sq14d::TempPath(std::string("purge_") + version + ".dxf");
    Check(dxf::Write(path, b.file) == dino8::kernel::Result::Ok, (tag + ": the purged document is written (u4)").c_str());
    dxf::File back;
    Check(dxf::Read(path, back) == dino8::kernel::Result::Ok && Names(back, "LAYER").size() == 7 && BlockNames(back).size() == 4, (tag + ": and read back with 7 layers and 4 blocks").c_str());
    std::remove(path.c_str());
    // u5: a second purge changes nothing.
    const dxf::File once = b.file;
    dxf::PurgeReport again;
    Check(dxf::PurgeUnreferenced(b.file, again, &err) && again.Total() == 0 && SameSection(once, b.file, "TABLES") && SameSection(once, b.file, "BLOCKS"), (tag + ": a second purge removes nothing and changes nothing (u5)").c_str());
    // u6: erasing the TEXT leaves ARIAL until the purge.
    Built e = Build(version);
    dxf::Section* es = e.file.Find("ENTITIES");
    std::vector<Record> recs = dxf::SplitRecords(es->groups);
    std::vector<Record> kept;
    for (const Record& r : recs) {
      if (r[0].value != "TEXT") kept.push_back(r);
    }
    es->groups = dxf::JoinRecords(kept);
    Check(Names(e.file, "STYLE") == V({"Standard", "ARIAL", "OLDSTYLE", "GHOSTSTYLE"}), (tag + ": with the TEXT erased and no purge the styles are all still in the file (u6)").c_str());
    dxf::PurgeReport rep2;
    Check(dxf::PurgeUnreferenced(e.file, rep2, &err) && rep2.styles == V({"ARIAL", "GHOSTSTYLE"}) && rep2.layers == V({"OLD", "ONLYBLK"}) && Names(e.file, "STYLE") == V({"Standard", "OLDSTYLE"}),
          (tag + ": the purge then removes ARIAL as well (u6)").c_str());
  }
}

D8_EXTRA_TEST(Sq16InteropDxfPurgeEdgeCases) {
  using d8test::Check;
  auto def = [](const std::string& name, std::vector<Record> ents, int base) {
    dxf::BlockDef d;
    d.name = name;
    d.entities = std::move(ents);
    d.handle = std::to_string(base);
    d.owner = std::to_string(base + 1);
    d.end_handle = std::to_string(base + 2);
    return d;
  };
  auto file_of = [&](std::vector<dxf::BlockDef> blocks, const std::vector<Pair>& entities) {
    dxf::File f;
    f.version = "AC1015";
    dxf::Section bs;
    dxf::BuildBlocksSection(blocks, "AC1015", bs);
    f.sections.push_back(bs);
    dxf::Section es;
    es.name = "ENTITIES";
    es.groups = G(entities);
    f.sections.push_back(es);
    return f;
  };
  std::string err;
  // e1: a cycle.
  {
    std::vector<dxf::BlockDef> bl = {def("A", {{{0, "INSERT"}, {8, "0"}, {2, "B"}}}, 100), def("B", {{{0, "INSERT"}, {8, "0"}, {2, "A"}}}, 110), def("C", {}, 120)};
    dxf::File f = file_of(bl, {});
    dxf::PurgeReport r;
    Check(dxf::PurgeUnreferenced(f, r, &err) && r.blocks == V({"A", "B", "C"}) && BlockNames(f).empty(), "e1: blocks that insert each other and are not reached are all purged");
    dxf::File g = file_of(bl, {{0, "INSERT"}, {8, "0"}, {2, "a"}});
    dxf::PurgeReport r2;
    Check(dxf::PurgeUnreferenced(g, r2, &err) && r2.blocks == V({"C"}) && BlockNames(g) == V({"A", "B"}), "e1: reached from ENTITIES (any case) A and B both stay, C goes");
  }
  // e6: a DIMENSION names a block by its group 2 like an INSERT does; another record kind with a group 2 (an ATTDEF tag) does not.
  {
    std::vector<dxf::BlockDef> bl = {def("DIMB", {}, 200), def("OTHER", {}, 210)};
    dxf::File f = file_of(bl, {{0, "DIMENSION"}, {8, "0"}, {2, "dimb"}, {0, "ATTDEF"}, {8, "0"}, {2, "OTHER"}});
    dxf::PurgeReport r;
    Check(dxf::PurgeUnreferenced(f, r, &err) && r.blocks == V({"OTHER"}) && BlockNames(f) == V({"DIMB"}), "e6: the block named by a DIMENSION stays (any case), the one named only by an ATTDEF tag goes");
    dxf::File g = file_of(bl, {{0, "ATTDEF"}, {8, "0"}, {2, "DIMB"}});
    dxf::PurgeReport r2;
    Check(dxf::PurgeUnreferenced(g, r2, &err) && r2.blocks == V({"DIMB", "OTHER"}) && BlockNames(g).empty(), "e6: without the DIMENSION both blocks go");
  }
  // e7: names compare without regard to case over the whole alphabet (a and z included), in both directions.
  {
    std::vector<dxf::BlockDef> bl = {def("zone", {}, 300), def("AREA", {}, 310), def("Other", {}, 320)};
    dxf::File f = file_of(bl, {{0, "INSERT"}, {8, "0"}, {2, "ZONE"}, {0, "INSERT"}, {8, "0"}, {2, "area"}});
    dxf::PurgeReport r;
    Check(dxf::PurgeUnreferenced(f, r, &err) && r.blocks == V({"Other"}) && BlockNames(f) == V({"zone", "AREA"}), "e7: zone (lower) named as ZONE and AREA (upper) named as area stay, Other goes");
  }
  // e2: objects name definitions by handle.
  {
    Sample s;
    s.r13 = true;
    dxf::File f;
    f.version = "AC1015";
    dxf::Table layers{"LAYER", G({{5, "2"}, {330, "0"}, {100, "AcDbSymbolTable"}}), {}};
    Record keep = LayerRec(s, "KEPT", "Continuous");
    Record gone = LayerRec(s, "GONE", "Continuous");
    Record k340 = LayerRec(s, "K340", "Continuous"), k350 = LayerRec(s, "K350", "Continuous"), k360 = LayerRec(s, "K360", "Continuous");
    layers.entries = {keep, gone, k340, k350, k360};
    dxf::Section ts;
    dxf::BuildTablesSection({layers}, ts);
    f.sections.push_back(ts);
    dxf::BlockDef named = def("NAMED", {}, 200), plain = def("PLAIN", {}, 210);
    dxf::Section bs;
    dxf::BuildBlocksSection({named, plain}, "AC1015", bs);
    f.sections.push_back(bs);
    dxf::Section os;
    os.name = "OBJECTS";
    os.groups = G({{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {0, "XRECORD"}, {5, "D"}, {330, keep[1].value}, {0, "XRECORD"}, {5, "E"}, {330, named.owner}, {0, "XRECORD"}, {5, "F"}, {330, "C"}, {340, k340[1].value}, {0, "XRECORD"}, {5, "G"}, {330, "C"}, {350, k350[1].value},
                  {0, "XRECORD"}, {5, "H"}, {330, "C"}, {360, k360[1].value}});
    f.sections.push_back(os);
    dxf::File g = f;
    dxf::PurgeReport r;
    Check(dxf::PurgeUnreferenced(f, r, &err) && r.layers == V({"GONE"}) && Names(f, "LAYER") == V({"KEPT", "K340", "K350", "K360"}) && r.blocks == V({"PLAIN"}) && BlockNames(f) == V({"NAMED"}),
          "e2: the layers an object is owned by (330) or names with 340, 350 and 360 and the block whose record an object is owned by stay, the others go");
    g.Find("OBJECTS")->groups.clear();
    dxf::PurgeReport r2;
    Check(dxf::PurgeUnreferenced(g, r2, &err) && r2.layers == V({"KEPT", "GONE", "K340", "K350", "K360"}) && r2.blocks == V({"NAMED", "PLAIN"}), "e2: without objects naming them all seven go");
  }
  // e3: unparsable sections.
  {
    dxf::File f;
    f.version = "AC1009";
    dxf::Section ts;
    ts.name = "TABLES";
    ts.groups = G({{0, "TABLE"}, {2, "LAYER"}, {70, "5"}, {0, "LAYER"}, {2, "X"}, {0, "ENDTAB"}});
    f.sections.push_back(ts);
    const dxf::File orig = f;
    dxf::PurgeReport r;
    r.layers = {"stale"};
    err.clear();
    Check(!dxf::PurgeUnreferenced(f, r, &err) && !err.empty() && SameSection(orig, f, "TABLES") && r.layers == V({"stale"}), "e3: a TABLES section with a wrong count is refused, nothing changes, the report is untouched");
    dxf::File g;
    g.version = "AC1009";
    dxf::Section bs;
    bs.name = "BLOCKS";
    bs.groups = G({{0, "BLOCK"}, {8, "0"}, {2, "A"}, {70, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {3, "A"}});
    g.sections.push_back(bs);
    const dxf::File gorig = g;
    err.clear();
    Check(!dxf::PurgeUnreferenced(g, r, &err) && !err.empty() && SameSection(gorig, g, "BLOCKS"), "e3: a BLOCKS section without ENDBLK is refused, nothing changes");
  }
  // e5: fixed names without users, and a name used in another case.
  {
    Sample s;
    dxf::File f;
    f.version = "AC1009";
    dxf::Table layers{"LAYER", {}, {}};
    layers.entries = {LayerRec(s, "0", "ByLayer"), LayerRec(s, "WALLS", "ByLayer"), LayerRec(s, "EXTRA", "ByLayer")};
    dxf::Table ltypes{"LTYPE", {}, {}};
    for (const char* n : {"ByBlock", "ByLayer", "Continuous", "FOO"}) ltypes.entries.push_back(LtypeRec(s, n));
    dxf::Table styles{"STYLE", {}, {}};
    for (const char* n : {"Standard", "BAR"}) styles.entries.push_back(StyleRec(s, n));
    dxf::Section ts;
    dxf::BuildTablesSection({layers, ltypes, styles}, ts);
    f.sections.push_back(ts);
    dxf::Section es;
    es.name = "ENTITIES";
    es.groups = G({{0, "LINE"}, {8, "walls"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}});
    f.sections.push_back(es);
    dxf::PurgeReport r;
    Check(dxf::PurgeUnreferenced(f, r, &err) && r.layers == V({"EXTRA"}) && r.linetypes == V({"FOO"}) && r.styles == V({"BAR"}) && r.blocks.empty(),
          "e5: only EXTRA, FOO and BAR go: layer 0, a layer used in lower case, Continuous, ByLayer, ByBlock and Standard stay without any user");
    Check(Names(f, "LAYER") == V({"0", "WALLS"}) && Names(f, "LTYPE") == V({"ByBlock", "ByLayer", "Continuous"}) && Names(f, "STYLE") == V({"Standard"}), "e5: the tables hold the rest");
  }
  // e4: nothing to purge.
  {
    dxf::File f;
    f.version = "AC1009";
    dxf::Section es;
    es.name = "ENTITIES";
    es.groups = G({{0, "LINE"}, {8, "ANY"}});
    f.sections.push_back(es);
    dxf::PurgeReport r;
    r.blocks = {"x"};
    Check(dxf::PurgeUnreferenced(f, r, &err) && r.Total() == 0 && f.sections.size() == 1, "e4: a file without TABLES and BLOCKS purges nothing, the report is empty");
  }
}
