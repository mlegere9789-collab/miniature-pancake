#include "dino8/kernel/dxf_purge.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace dino8::kernel::dxf {

namespace {

std::string Up(const std::string& s) {
  std::string o = s;
  for (char& c : o) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return o;
}

const std::string& Val(const Record& r, int code) {
  static const std::string none;
  for (const Group& g : r) {
    if (g.code == code) return g.value;
  }
  return none;
}

bool Fail(std::string* error, const std::string& m) {
  if (error) *error = m;
  return false;
}

struct Use {
  std::set<std::string> layers, linetypes, styles, blocks;
};

// The users of definitions in one entity record.
void Collect(const Record& e, Use& u) {
  const std::string type = e.empty() ? std::string() : e[0].value;
  for (size_t i = 1; i < e.size(); ++i) {
    const Group& g = e[i];
    if (g.code == 8) u.layers.insert(Up(g.value));
    if (g.code == 6) u.linetypes.insert(Up(g.value));
    if (g.code == 7) u.styles.insert(Up(g.value));
    if (g.code == 2 && (type == "INSERT" || type == "DIMENSION")) u.blocks.insert(Up(g.value));
  }
}

}  // namespace

bool PurgeUnreferenced(File& file, PurgeReport& report, std::string* error) {
  std::vector<Table> tables;
  const Section* tsec = file.Find("TABLES");
  if (tsec && !ParseTablesSection(*tsec, tables, error)) return false;
  std::vector<BlockDef> blocks;
  const Section* bsec = file.Find("BLOCKS");
  if (bsec && !ParseBlocksSection(*bsec, blocks, error)) return false;
  std::vector<Record> entities;
  if (const Section* es = file.Find("ENTITIES")) entities = SplitRecords(es->groups);

  // Fixed names and the header variables.
  std::set<std::string> keep_layers = {"0", "DEFPOINTS"}, keep_ltypes = {"BYLAYER", "BYBLOCK", "CONTINUOUS"}, keep_styles = {"STANDARD"};
  if (const Section* h = file.Find("HEADER")) {
    for (size_t i = 0; i + 1 < h->groups.size(); ++i) {
      if (h->groups[i].code != 9) continue;
      const std::string& v = h->groups[i + 1].value;
      if (h->groups[i].value == "$CLAYER") keep_layers.insert(Up(v));
      if (h->groups[i].value == "$CELTYPE") keep_ltypes.insert(Up(v));
      if (h->groups[i].value == "$TEXTSTYLE") keep_styles.insert(Up(v));
    }
  }
  // Handles named by an object or an entity.
  std::set<std::string> named;
  auto name_handles = [&](const std::vector<Record>& rs) {
    for (const Record& r : rs) {
      for (const Group& g : r) {
        if (g.code == 330 || g.code == 340 || g.code == 350 || g.code == 360) named.insert(Up(g.value));
      }
    }
  };
  if (const Section* os = file.Find("OBJECTS")) name_handles(SplitRecords(os->groups));

  PurgeReport rep;
  std::vector<bool> block_gone(blocks.size(), false);
  // Passes: blocks first (reachability), then definitions that the kept content uses.
  for (;;) {
    Use roots;
    for (const Record& e : entities) Collect(e, roots);
    std::set<std::string> reached;
    std::vector<size_t> todo;
    auto reach = [&](const std::string& name) {
      for (size_t i = 0; i < blocks.size(); ++i) {
        if (!block_gone[i] && Up(blocks[i].name) == name && reached.insert(name).second) todo.push_back(i);
      }
    };
    for (size_t i = 0; i < blocks.size(); ++i) {
      if (!block_gone[i] && !blocks[i].name.empty() && blocks[i].name[0] == '*' && reached.insert(Up(blocks[i].name)).second) todo.push_back(i);
    }
    for (const std::string& n : roots.blocks) reach(n);
    for (size_t k = 0; k < todo.size(); ++k) {
      const BlockDef& b = blocks[todo[k]];
      roots.layers.insert(Up(b.layer));
      for (const Record& e : b.entities) {
        Collect(e, roots);
        if (!e.empty() && (e[0].value == "INSERT" || e[0].value == "DIMENSION")) {
          for (const Group& g : e) {
            if (g.code == 2) reach(Up(g.value));
          }
        }
      }
    }
    bool changed = false;
    for (size_t i = 0; i < blocks.size(); ++i) {
      if (block_gone[i]) continue;
      if (reached.count(Up(blocks[i].name)) != 0) continue;
      if ((!blocks[i].handle.empty() && named.count(Up(blocks[i].handle)) != 0) || (!blocks[i].owner.empty() && named.count(Up(blocks[i].owner)) != 0)) continue;
      block_gone[i] = true;
      rep.blocks.push_back(blocks[i].name);
      changed = true;
    }
    if (!changed) break;
  }
  // Kept content decides the other definitions.
  Use use;
  for (const Record& e : entities) Collect(e, use);
  std::set<std::string> kept_block_names, defined_block_names;
  for (size_t i = 0; i < blocks.size(); ++i) {
    defined_block_names.insert(Up(blocks[i].name));
    if (block_gone[i]) continue;
    kept_block_names.insert(Up(blocks[i].name));
    use.layers.insert(Up(blocks[i].layer));
    for (const Record& e : blocks[i].entities) Collect(e, use);
  }
  auto in_use_by_handle = [&](const Record& r) {
    const std::string h = Up(Val(r, 5));
    return !h.empty() && named.count(h) != 0;
  };
  // Layers first: the linetypes that the layers which stay name are in use as well.
  for (Table& t : tables) {
    if (t.name != "LAYER") continue;
    std::vector<Record> kept;
    for (Record& r : t.entries) {
      const std::string name = Up(Val(r, 2));
      if (use.layers.count(name) == 0 && keep_layers.count(name) == 0 && !in_use_by_handle(r)) {
        rep.layers.push_back(Val(r, 2));
      } else {
        use.linetypes.insert(Up(Val(r, 6)));
        kept.push_back(std::move(r));
      }
    }
    t.entries = std::move(kept);
  }
  for (Table& t : tables) {
    if (t.name != "LTYPE" && t.name != "STYLE" && t.name != "BLOCK_RECORD") continue;
    std::vector<Record> kept;
    for (Record& r : t.entries) {
      const std::string name = Up(Val(r, 2));
      bool drop = false;
      std::vector<std::string>* sink = nullptr;
      if (t.name == "LTYPE") {
        sink = &rep.linetypes;
        drop = use.linetypes.count(name) == 0 && keep_ltypes.count(name) == 0;
      } else if (t.name == "STYLE") {
        sink = &rep.styles;
        drop = use.styles.count(name) == 0 && keep_styles.count(name) == 0;
      } else {
        // a record whose block is defined in BLOCKS but is no longer kept
        drop = defined_block_names.count(name) != 0 && kept_block_names.count(name) == 0;
      }
      if (drop && in_use_by_handle(r)) drop = false;
      if (drop) {
        if (sink) sink->push_back(Val(r, 2));
      } else {
        kept.push_back(std::move(r));
      }
    }
    t.entries = std::move(kept);
  }
  // Write back.
  Section new_tables, new_blocks;
  if (tsec && !BuildTablesSection(tables, new_tables, error)) return false;
  if (bsec) {
    std::vector<Group> out;
    size_t bi = 0;
    bool skipping = false;
    for (const Record& r : SplitRecords(bsec->groups)) {
      if (r[0].value == "BLOCK") skipping = block_gone[bi++];
      if (!skipping) out.insert(out.end(), r.begin(), r.end());
      if (r[0].value == "ENDBLK") skipping = false;
    }
    new_blocks.name = "BLOCKS";
    new_blocks.groups = std::move(out);
  }
  if (tsec) *file.Find("TABLES") = std::move(new_tables);
  if (bsec) *file.Find("BLOCKS") = std::move(new_blocks);
  report = std::move(rep);
  return true;
}

}  // namespace dino8::kernel::dxf
