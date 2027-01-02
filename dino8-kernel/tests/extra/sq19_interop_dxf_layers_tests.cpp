// SQ19 interop squad: removing chosen layers from an imported CAD (DXF) document (dxf_layers.h).
//
// Row D8-REVIT-CENSUS-0363 (Delete Layers: removes chosen layers from an imported CAD file) -> Sq19InteropDxfDeleteLayers, Sq19InteropDxfDeleteLayersRefusals
//
// ORACLE. The public DXF reference: an entity is on the layer named by group code 8 (layer "0" when there is none), layer names are case-insensitive, a layer
// is an entry of the LAYER table whose entry count is group 70, a POLYLINE (or an INSERT with attributes, group 66 = 1) is a sequence of records that ends
// with SEQEND, a block definition is BLOCK ... ENDBLK. The drawing below is typed out record by record; for each deletion the expected remaining records are
// listed by hand next to the call. The result is written with dxf::Write and decoded again by a decoder written in this test that reads the raw text as
// (group code line, value line) pairs; the lists are never taken from the code under test.
//
// Clauses:
//  y1 deleting "WALLS" (given in upper case for a layer written "Walls", entities on "walls") removes: its table entry (count 6 -> 5), every entity on it in ENTITIES and in
//     the block definitions, a whole polyline or insert-with-attributes group when the first record is on it (vertices, attributes, SEQEND), and keeps a polyline
//     whose first record is elsewhere even when its vertices name the removed layer; entities with no group 8 stay; the BLOCK and ENDBLK layers become "0";
//     the report counts 1 layer, 4 entities, 2 block entities; the order of the remaining records, the LTYPE table and the header are unchanged;
//  y2 several layers in one call (case-insensitive repeats count once): the counts add up, the table has 3 entries;
//  y3 refusals leave the document unchanged: an empty list, the layer 0 (any case), Defpoints (any case), a name not in the table (also when another name in the
//     list is valid), the current layer, a document without TABLES or without a LAYER table; each message names the layer;
//  y4 the written file reads back as the same document, and a layer that holds nothing is removed from the table without touching any entity.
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
#include "dino8/kernel/dxf_layers.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::dxf;
using dino8::kernel::Result;

std::string TempPath(const char* leaf) { return "/tmp/d8_sq19_dxfl_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf; }

Record Rec(const std::string& type, const std::string& layer, const std::vector<Group>& rest = {}) {
  Record r;
  r.push_back({0, type});
  if (!layer.empty()) r.push_back({8, layer});
  for (const Group& g : rest) r.push_back(g);
  return r;
}

File Drawing() {
  File f;
  f.version = "AC1009";
  Section header;
  header.name = "HEADER";
  header.groups = {{9, "$CLAYER"}, {8, "0"}, {9, "$INSUNITS"}, {70, "4"}};
  f.sections.push_back(header);
  Table layers;
  layers.name = "LAYER";
  for (const char* n : {"0", "Walls", "Doors", "Furn", "Defpoints", "Empty"})
    layers.entries.push_back(Rec("LAYER", "", {{2, n}, {70, "0"}, {62, "7"}, {6, "CONTINUOUS"}}));
  Table ltype;
  ltype.name = "LTYPE";
  ltype.entries.push_back(Rec("LTYPE", "", {{2, "CONTINUOUS"}, {70, "0"}, {3, "Solid line"}, {72, "65"}, {73, "0"}, {40, "0.0"}}));
  Section ts;
  BuildTablesSection({ltype, layers}, ts);
  f.sections.push_back(ts);
  BlockDef b;
  b.name = "B";
  b.layer = "Walls";
  b.entities = {Rec("LINE", "Walls", {{10, "0"}, {20, "0"}, {11, "1"}, {21, "1"}}),
                Rec("LINE", "Furn", {{10, "0"}, {20, "0"}, {11, "2"}, {21, "2"}}),
                Rec("POLYLINE", "Walls", {{66, "1"}}),
                Rec("VERTEX", "Walls", {{10, "0"}, {20, "0"}}),
                Rec("SEQEND", "Walls")};
  BlockDef c;
  c.name = "C";
  c.layer = "0";
  c.entities = {Rec("LINE", "Doors", {{10, "0"}, {20, "0"}, {11, "3"}, {21, "3"}})};
  Section bs;
  BuildBlocksSection({b, c}, f.version, bs);
  f.sections.push_back(bs);
  Section es;
  es.name = "ENTITIES";
  es.groups = JoinRecords({
      Rec("LINE", "Walls", {{10, "0"}, {20, "0"}}),                       // 1 removed by Walls
      Rec("CIRCLE", "Doors", {{10, "0"}, {20, "0"}, {40, "1"}}),          // 2
      Rec("POLYLINE", "Walls", {{66, "1"}}),                              // 3 removed whole
      Rec("VERTEX", "Walls", {{10, "0"}, {20, "0"}}),
      Rec("VERTEX", "Doors", {{10, "1"}, {20, "1"}}),
      Rec("SEQEND", "Walls"),
      Rec("POLYLINE", "Doors", {{66, "1"}}),                              // 4 kept even though its vertices name Walls
      Rec("VERTEX", "Walls", {{10, "0"}, {20, "0"}}),
      Rec("VERTEX", "Walls", {{10, "1"}, {20, "1"}}),
      Rec("SEQEND", "Doors"),
      Rec("INSERT", "Walls", {{2, "B"}, {66, "1"}, {10, "0"}, {20, "0"}}),  // 5 removed whole (with its attribute)
      Rec("ATTRIB", "Doors", {{1, "x"}}),
      Rec("SEQEND", "Walls"),
      Rec("INSERT", "Furn", {{2, "B"}, {66, "0"}, {10, "5"}, {20, "5"}}), // 6 kept
      Rec("TEXT", "", {{10, "0"}, {20, "0"}, {1, "t"}}),                  // 7 no layer group: layer 0, kept
      Rec("LINE", "walls", {{10, "9"}, {20, "9"}}),                       // 8 lower-case name: removed
      Rec("LINE", "Furn", {{10, "0"}, {20, "0"}, {11, "7"}, {21, "7"}}),  // 9 kept
  });
  f.sections.push_back(es);
  return f;
}

struct Raw {
  std::vector<std::pair<std::string, std::string>> entities;  // ENTITIES: (type, layer; "-" when there is no group 8)
  std::vector<std::pair<std::string, std::string>> blocks;    // BLOCKS: same, BLOCK and ENDBLK included
  std::vector<std::string> layer_names;                       // LAYER table entries in order
  std::string layer_count;                                    // group 70 of the LAYER table
  std::string ltype_dump;                                     // all values of the LTYPE table, joined
  std::string header_dump;
  bool ok = false;
};

Raw Decode(const std::string& path) {
  Raw r;
  std::ifstream in(path, std::ios::binary);
  if (!in) return r;
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::vector<std::pair<int, std::string>> p;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t e = text.find('\n', pos);
    if (e == std::string::npos) return r;
    std::string a = text.substr(pos, e - pos);
    pos = e + 1;
    e = text.find('\n', pos);
    if (e == std::string::npos) return r;
    std::string b = text.substr(pos, e - pos);
    pos = e + 1;
    while (!a.empty() && (a.back() == '\r' || a.back() == ' ')) a.pop_back();
    while (!a.empty() && a[0] == ' ') a.erase(0, 1);
    while (!b.empty() && b.back() == '\r') b.pop_back();
    p.push_back({std::atoi(a.c_str()), b});
  }
  std::string section, type, table;
  bool seen_layer_in_record = false;
  for (size_t i = 0; i < p.size(); ++i) {
    const int code = p[i].first;
    const std::string& v = p[i].second;
    if (code == 0 && v == "SECTION") {
      section = p[i + 1].second;
      type.clear();
      continue;
    }
    if (code == 0) {
      type = v;
      seen_layer_in_record = false;
      if (v == "ENDSEC") {
        section.clear();
        continue;
      }
      if (section == "ENTITIES") r.entities.push_back({v, "-"});
      if (section == "BLOCKS") r.blocks.push_back({v, "-"});
      if (v == "ENDTAB") table.clear();
      continue;
    }
    if (section == "HEADER") r.header_dump += std::to_string(code) + "=" + v + ";";
    if (section == "TABLES") {
      if (type == "TABLE" && code == 2) table = v;
      if (table == "LAYER" && type == "TABLE" && code == 70) r.layer_count = v;
      if (table == "LAYER" && type == "LAYER" && code == 2) r.layer_names.push_back(v);
      if (table == "LTYPE") r.ltype_dump += std::to_string(code) + "=" + v + ";";
    }
    if (code == 8 && !seen_layer_in_record) {
      seen_layer_in_record = true;
      if (section == "ENTITIES" && !r.entities.empty()) r.entities.back().second = v;
      if (section == "BLOCKS" && !r.blocks.empty()) r.blocks.back().second = v;
    }
  }
  r.ok = true;
  return r;
}

using Pairs = std::vector<std::pair<std::string, std::string>>;

Raw Roundtrip(const File& f, const char* leaf) {
  const std::string path = TempPath(leaf);
  Raw r;
  if (Write(path, f) == Result::Ok) r = Decode(path);
  std::remove(path.c_str());
  return r;
}

}  // namespace

D8_EXTRA_TEST(Sq19InteropDxfDeleteLayers) {
  using d8test::Check;
  // the untouched drawing as decoded (control for the decoder)
  const Raw before = Roundtrip(Drawing(), "before.dxf");
  Check(before.ok && before.entities.size() == 17 && before.layer_names.size() == 6 && before.layer_count == "6" && before.blocks.size() == 10, "layers: the drawing is written and decoded: 17 entity records, 6 layers, 10 block records");

  // y1: Walls
  File f = Drawing();
  DeleteLayersReport rep;
  std::string err;
  Check(DeleteLayers(f, {"WALLS"}, &rep, &err), "layers: WALLS is removed from the drawing");
  Check(rep.layers_removed == 1 && rep.entities_removed == 4 && rep.block_entities_removed == 2, "layers: 1 layer, 4 entities (1, 3, 5, 8), 2 block entities");
  const Raw a = Roundtrip(f, "a.dxf");
  const Pairs want_ent = {{"CIRCLE", "Doors"}, {"POLYLINE", "Doors"}, {"VERTEX", "Walls"}, {"VERTEX", "Walls"}, {"SEQEND", "Doors"}, {"INSERT", "Furn"}, {"TEXT", "-"}, {"LINE", "Furn"}};
  Check(a.ok && a.entities == want_ent, "layers: ENTITIES keeps the circle, the Doors polyline with its Walls vertices, the Furn insert, the text with no layer and the Furn line, in order");
  const Pairs want_blk = {{"BLOCK", "0"}, {"LINE", "Furn"}, {"ENDBLK", "0"}, {"BLOCK", "0"}, {"LINE", "Doors"}, {"ENDBLK", "0"}};
  Check(a.ok && a.blocks == want_blk, "layers: the block B keeps only its Furn line, its BLOCK and ENDBLK lie on layer 0 now; block C is whole");
  Check(a.layer_names == std::vector<std::string>({"0", "Doors", "Furn", "Defpoints", "Empty"}) && a.layer_count == "5", "layers: the LAYER table has five entries in the old order and the count 5");
  Check(a.ltype_dump == before.ltype_dump && a.header_dump == before.header_dump, "layers: the LTYPE table and the header are unchanged");

  // y2: several layers, repeats in other case
  File g = Drawing();
  Check(DeleteLayers(g, {"walls", "DOORS", "Walls", "doors"}, &rep, &err), "layers: Walls and Doors together");
  Check(rep.layers_removed == 2 && rep.entities_removed == 6 && rep.block_entities_removed == 3, "layers: 2 layers, 6 entities (1 2 3 4 5 8), 3 block entities");
  const Raw b = Roundtrip(g, "b.dxf");
  Check(b.ok && b.entities == Pairs({{"INSERT", "Furn"}, {"TEXT", "-"}, {"LINE", "Furn"}}), "layers: only the Furn insert, the text and the Furn line remain (the Doors polyline went with its vertices)");
  Check(b.blocks == Pairs({{"BLOCK", "0"}, {"LINE", "Furn"}, {"ENDBLK", "0"}, {"BLOCK", "0"}, {"ENDBLK", "0"}}), "layers: block C is empty, block B keeps the Furn line");
  Check(b.layer_names == std::vector<std::string>({"0", "Furn", "Defpoints", "Empty"}) && b.layer_count == "4", "layers: four table entries remain");

  // y4: a layer with nothing on it
  File h = Drawing();
  Check(DeleteLayers(h, {"Empty"}, &rep) && rep.layers_removed == 1 && rep.entities_removed == 0 && rep.block_entities_removed == 0, "layers: an empty layer is removed without touching entities");
  const Raw c = Roundtrip(h, "c.dxf");
  Check(c.ok && c.entities == before.entities && c.blocks == before.blocks && c.layer_names.size() == 5 && c.layer_names.back() == "Defpoints" && c.layer_count == "5", "layers: every entity and block record is as before; the table lost 'Empty'");
  // a layer that is named on a record that is neither entity nor block record is not an entity: the BLOCK layer of B alone does not remove block B
  File k = Drawing();
  Check(DeleteLayers(k, {"Furn"}, &rep) && rep.entities_removed == 2 && rep.block_entities_removed == 1, "layers: Furn: the insert and the line in ENTITIES, the line in block B");
  const Raw d = Roundtrip(k, "d.dxf");
  Check(d.ok && d.blocks == Pairs({{"BLOCK", "Walls"}, {"LINE", "Walls"}, {"POLYLINE", "Walls"}, {"VERTEX", "Walls"}, {"SEQEND", "Walls"}, {"ENDBLK", "Walls"}, {"BLOCK", "0"}, {"LINE", "Doors"}, {"ENDBLK", "0"}}),
        "layers: removing Furn leaves the Walls block B whole, with its own layer unchanged");
  // records of BLOCKS that lie outside a block definition are not entities of a block: they stay; an unterminated last block is still filtered
  {
    File m = Drawing();
    m.Find("BLOCKS")->groups = JoinRecords({Rec("LINE", "Walls", {{10, "7"}}), Rec("BLOCK", "0", {{2, "X"}}), Rec("LINE", "Walls", {{10, "8"}}), Rec("LINE", "Furn", {{10, "9"}}), Rec("ENDBLK", "0"),
                                            Rec("LINE", "Walls", {{10, "10"}}), Rec("BLOCK", "0", {{2, "Y"}}), Rec("LINE", "Walls", {{10, "11"}})});
    Check(DeleteLayers(m, {"Walls"}, &rep) && rep.block_entities_removed == 2 && rep.entities_removed == 4, "layers: two block entities removed (X and the unterminated Y), the entity count of ENTITIES is unaffected");
    const std::vector<Record> after = SplitRecords(m.Find("BLOCKS")->groups);
    bool shape = after.size() == 6 && after[0][0].value == "LINE" && after[0][2].value == "7" && after[1][0].value == "BLOCK" && after[2][0].value == "LINE" && after[2][2].value == "9" && after[3][0].value == "ENDBLK" &&
                 after[4][0].value == "LINE" && after[4][2].value == "10" && after[5][0].value == "BLOCK" && after[5][2].value == "Y";
    Check(shape, "layers: the stray LINE before the first block and the one between blocks stay, X keeps its Furn line, Y is left empty");
  }
  // a polyline whose SEQEND is missing at the end of ENTITIES goes with all the records after it
  {
    File m = Drawing();
    m.Find("ENTITIES")->groups = JoinRecords({Rec("LINE", "Furn", {{10, "1"}}), Rec("POLYLINE", "Walls", {{66, "1"}}), Rec("VERTEX", "Walls", {{10, "2"}}), Rec("VERTEX", "Furn", {{10, "3"}})});
    Check(DeleteLayers(m, {"Walls"}, &rep) && rep.entities_removed == 1, "layers: an unterminated polyline on Walls is one removed entity");
    const std::vector<Record> after = SplitRecords(m.Find("ENTITIES")->groups);
    Check(after.size() == 1 && after[0][0].value == "LINE", "layers: only the Furn line is left, the polyline took both vertices with it");
    File k = Drawing();
    k.Find("ENTITIES")->groups = JoinRecords({Rec("POLYLINE", "Furn", {{66, "1"}}), Rec("VERTEX", "Walls", {{10, "2"}})});
    Check(DeleteLayers(k, {"Walls"}, &rep) && rep.entities_removed == 0 && SplitRecords(k.Find("ENTITIES")->groups).size() == 2, "layers: an unterminated polyline on Furn keeps its Walls vertex");
  }
  // the written file reads back as the same document
  const std::string path = TempPath("e.dxf");
  File back;
  Check(Write(path, f) == Result::Ok && Read(path, back) == Result::Ok && back.Find("ENTITIES") && back.Find("ENTITIES")->groups == f.Find("ENTITIES")->groups && back.Find("TABLES")->groups == f.Find("TABLES")->groups,
        "layers: the changed drawing reads back as the same ENTITIES and TABLES groups");
  std::remove(path.c_str());
}

D8_EXTRA_TEST(Sq19InteropDxfDeleteLayersRefusals) {
  using d8test::Check;
  struct Case {
    std::vector<std::string> layers;
    const char* what;
    const char* named;
  };
  const Case cases[] = {{{}, "an empty list", "no layer"},
                        {{"0"}, "layer 0", "0"},
                        {{"Walls", "0"}, "layer 0 with a valid layer", "0"},
                        {{"DEFPOINTS"}, "Defpoints in upper case", "DEFPOINTS"},
                        {{"defpoints"}, "Defpoints in lower case", "defpoints"},
                        {{"Nope"}, "a layer that is not in the table", "Nope"},
                        {{"Walls", "Nope"}, "a missing layer after a valid one", "Nope"},
                        {{"Wall"}, "a name that is only a prefix", "Wall"},
                        {{"Walls "}, "a name with a trailing blank", "Walls "}};
  for (const Case& c : cases) {
    File f = Drawing();
    const File before = f;
    DeleteLayersReport rep;
    rep.entities_removed = 55;
    std::string err;
    bool same = true;
    const bool ok = DeleteLayers(f, c.layers, &rep, &err);
    for (size_t i = 0; i < before.sections.size(); ++i) same = same && f.sections[i].groups == before.sections[i].groups;
    Check(!ok && same && err.find(c.named) != std::string::npos && rep.entities_removed == 0, (std::string("layers refused, unchanged, named: ") + c.what).c_str());
  }
  {
    File f = Drawing();
    f.Find("HEADER")->groups = {{9, "$CLAYER"}, {8, "Walls"}};
    const File before = f;
    std::string err;
    Check(!DeleteLayers(f, {"WALLS"}, nullptr, &err) && err.find("current") != std::string::npos && f.Find("ENTITIES")->groups == before.Find("ENTITIES")->groups && f.Find("TABLES")->groups == before.Find("TABLES")->groups,
          "layers: the current layer cannot be removed");
    Check(DeleteLayers(f, {"Doors"}), "layers: another layer can be removed while Walls is current");
  }
  {
    File f = Drawing();
    f.sections.erase(f.sections.begin() + 1);  // TABLES
    std::string err;
    Check(!DeleteLayers(f, {"Walls"}, nullptr, &err) && !err.empty(), "layers: a document without TABLES is refused");
    File g = Drawing();
    Table ltype;
    ltype.name = "LTYPE";
    ltype.entries.push_back(Rec("LTYPE", "", {{2, "CONTINUOUS"}, {70, "0"}, {3, "Solid line"}, {72, "65"}, {73, "0"}, {40, "0.0"}}));
    BuildTablesSection({ltype}, *g.Find("TABLES"));
    Check(!DeleteLayers(g, {"Walls"}, nullptr, &err) && err.find("LAYER") != std::string::npos, "layers: a document without a LAYER table is refused");
  }
  {
    // a document with no HEADER or no ENTITIES section still works
    File f = Drawing();
    f.sections.erase(f.sections.begin());
    DeleteLayersReport rep;
    Check(DeleteLayers(f, {"Walls"}, &rep) && rep.entities_removed == 4, "layers: a document without HEADER works");
    File g = Drawing();
    g.sections.pop_back();
    Check(DeleteLayers(g, {"Walls"}, &rep) && rep.entities_removed == 0 && rep.block_entities_removed == 2, "layers: a document without ENTITIES works");
  }
}
