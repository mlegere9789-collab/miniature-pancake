#include "dino8/kernel/dxf_layers.h"

#include <cctype>
#include <set>

namespace dino8::kernel::dxf {
namespace {

bool Fail(std::string* error, const std::string& m) {
  if (error) *error = m;
  return false;
}

std::string Upper(const std::string& s) {
  std::string u = s;
  for (char& c : u)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return u;
}

std::string LayerOf(const Record& r) {
  for (const Group& g : r)
    if (g.code == 8) return g.value;
  return "0";
}

bool IsComposite(const Record& r) {
  if (r[0].value == "POLYLINE") return true;
  if (r[0].value == "INSERT") {
    for (const Group& g : r)
      if (g.code == 66) return g.value != "0";
  }
  return false;
}

// Filters a list of records: composite records (with their sub-records up to SEQEND) go or stay together. Counts the removed entities.
std::vector<Record> Filter(const std::vector<Record>& in, const std::set<std::string>& gone, int& removed) {
  std::vector<Record> out;
  for (size_t i = 0; i < in.size(); ++i) {
    const Record& r = in[i];
    const bool hit = gone.count(Upper(LayerOf(r))) > 0;
    if (IsComposite(r)) {
      size_t end = i;
      while (end + 1 < in.size() && in[end].front().value != "SEQEND") ++end;
      if (hit) {
        ++removed;
      } else {
        for (size_t k = i; k <= end; ++k) out.push_back(in[k]);
      }
      i = end;
      continue;
    }
    if (hit) {
      ++removed;
      continue;
    }
    out.push_back(r);
  }
  return out;
}

}  // namespace

bool DeleteLayers(File& file, const std::vector<std::string>& layers, DeleteLayersReport* report, std::string* error) {
  if (report) *report = DeleteLayersReport();
  if (layers.empty()) return Fail(error, "no layer is named");
  std::set<std::string> gone;
  for (const std::string& l : layers) {
    const std::string u = Upper(l);
    if (u == "0" || u == "DEFPOINTS") return Fail(error, "the layer " + l + " cannot be removed");
    gone.insert(u);
  }
  File work = file;
  Section* tables = work.Find("TABLES");
  std::vector<Table> parsed;
  if (!tables || !ParseTablesSection(*tables, parsed, nullptr)) return Fail(error, "the document has no readable LAYER table");
  Table* layer_table = nullptr;
  for (Table& t : parsed)
    if (t.name == "LAYER") layer_table = &t;
  if (!layer_table) return Fail(error, "the document has no LAYER table");
  std::set<std::string> found;
  std::vector<Record> kept;
  for (const Record& e : layer_table->entries) {
    std::string name;
    for (const Group& g : e)
      if (g.code == 2) name = g.value;
    if (gone.count(Upper(name))) {
      found.insert(Upper(name));
    } else {
      kept.push_back(e);
    }
  }
  for (const std::string& l : layers)
    if (!found.count(Upper(l))) return Fail(error, "the layer " + l + " is not in the LAYER table");
  if (const Section* header = work.Find("HEADER")) {
    for (size_t i = 0; i + 1 < header->groups.size(); ++i) {
      if (header->groups[i].code == 9 && header->groups[i].value == "$CLAYER" && gone.count(Upper(header->groups[i + 1].value)))
        return Fail(error, "the layer " + header->groups[i + 1].value + " is the current layer");
    }
  }
  layer_table->entries = kept;
  BuildTablesSection(parsed, *tables, nullptr);  // cannot fail: the entries are the ones that were just parsed from the same tables
  DeleteLayersReport rep;
  rep.layers_removed = static_cast<int>(found.size());
  if (Section* ents = work.Find("ENTITIES")) {
    ents->groups = JoinRecords(Filter(SplitRecords(ents->groups), gone, rep.entities_removed));
  }
  if (Section* blocks = work.Find("BLOCKS")) {
    std::vector<Record> in = SplitRecords(blocks->groups), out;
    std::vector<Record> body;
    bool inside = false;
    auto flush = [&]() {
      for (Record& r : Filter(body, gone, rep.block_entities_removed)) out.push_back(r);
      body.clear();
    };
    for (Record& r : in) {
      const std::string& type = r[0].value;
      if (type == "BLOCK" || type == "ENDBLK") {
        if (type == "ENDBLK") flush();
        for (Group& g : r)
          if (g.code == 8 && gone.count(Upper(g.value))) g.value = "0";
        out.push_back(r);
        inside = type == "BLOCK";
        continue;
      }
      if (inside) {
        body.push_back(r);
      } else {
        out.push_back(r);
      }
    }
    flush();
    blocks->groups = JoinRecords(out);
  }
  file = work;
  if (report) *report = rep;
  return true;
}

}  // namespace dino8::kernel::dxf
