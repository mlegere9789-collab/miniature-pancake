#pragma once

// Workspaces and attribute editing (header only, namespace dino8::kernel::cad2d):
//  * workspaces that store the state of every palette (size, location, docked, anchored or floating, transparency) and are created, saved, set current, edited, renamed, deleted and listed;
//  * editing the attributes of block references one at a time or globally with wildcard filters, with text options and properties.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_text.h"

namespace dino8::kernel::cad2d {

// ===========================================================================================================================
// Workspaces.
enum class DockState { Floating, DockLeft, DockRight, DockTop, DockBottom, AnchorLeft, AnchorRight };
struct PaletteState {
  double width = 300, height = 400;
  double x = 0, y = 0;  // location of the top-left corner on the screen
  DockState dock = DockState::Floating;
  int transparency = 0;  // percent, 0 opaque
  bool operator==(const PaletteState& o) const { return width == o.width && height == o.height && x == o.x && y == o.y && dock == o.dock && transparency == o.transparency; }
};
inline bool PaletteStateValid(const PaletteState& p) {
  return std::isfinite(p.width) && std::isfinite(p.height) && std::isfinite(p.x) && std::isfinite(p.y) && p.width >= 50 && p.height >= 50 && p.transparency >= 0 && p.transparency <= 90;
}
using InterfaceLayout = std::map<std::string, PaletteState>;  // by palette name
struct Workspace {
  std::string name;
  InterfaceLayout layout;
  std::map<std::string, std::string> settings;
};

class WorkspaceManager {
 public:
  WorkspaceManager() {
    ui_["Properties"] = {320, 600, 1500, 80, DockState::DockRight, 0};
    ui_["Layers"] = {320, 400, 1500, 700, DockState::DockRight, 0};
    ui_["ToolPalettes"] = {260, 600, 20, 80, DockState::DockLeft, 0};
    ui_["CommandLine"] = {900, 120, 300, 900, DockState::DockBottom, 0};
    Workspace w;
    w.name = "Drafting";
    w.layout = ui_;
    spaces_["DRAFTING"] = w;
    current_ = "Drafting";
  }
  // The live interface the user arranges.
  InterfaceLayout& ui() { return ui_; }
  const std::string& current() const { return current_; }
  static bool ValidName(const std::string& n) {
    if (n.empty() || n.size() > 255) return false;
    for (char c : n) if (std::string("<>/\\\":;?*|,=`").find(c) != std::string::npos) return false;
    return true;
  }
  // WSSAVE: the live interface is saved under a name; an existing name is replaced only when asked to.
  bool Save(const std::string& name, bool overwrite = false) {
    if (!ValidName(name)) return false;
    const std::string k = Key(name);
    if (spaces_.count(k) && !overwrite) return false;
    for (const auto& kv : ui_) if (!PaletteStateValid(kv.second)) return false;
    Workspace w;
    w.name = spaces_.count(k) ? spaces_[k].name : name;
    w.layout = ui_;
    if (spaces_.count(k)) w.settings = spaces_[k].settings;
    spaces_[k] = w;
    return true;
  }
  // Setting a workspace current puts its saved layout on the screen; changes made in the live interface since are not kept unless they were saved.
  bool SetCurrent(const std::string& name) {
    const auto it = spaces_.find(Key(name));
    if (it == spaces_.end()) return false;
    ui_ = it->second.layout;
    current_ = it->second.name;
    return true;
  }
  // Edit: one palette's saved state changes in the workspace (and on the screen when it is the current one).
  bool Edit(const std::string& name, const std::string& palette, const PaletteState& st) {
    const auto it = spaces_.find(Key(name));
    if (it == spaces_.end() || !PaletteStateValid(st) || !it->second.layout.count(palette)) return false;
    it->second.layout[palette] = st;
    if (Key(current_) == Key(name)) ui_[palette] = st;
    return true;
  }
  bool Rename(const std::string& name, const std::string& to) {
    const std::string k = Key(name), k2 = Key(to);
    if (!ValidName(to) || !spaces_.count(k) || (k != k2 && spaces_.count(k2))) return false;
    Workspace w = spaces_[k];
    w.name = to;
    spaces_.erase(k);
    spaces_[k2] = w;
    if (Key(current_) == k) current_ = to;
    return true;
  }
  // The current workspace cannot be deleted.
  bool Delete(const std::string& name) {
    const std::string k = Key(name);
    if (!spaces_.count(k) || k == Key(current_)) return false;
    spaces_.erase(k);
    return true;
  }
  bool Has(const std::string& name) const { return spaces_.count(Key(name)) != 0; }
  std::vector<std::string> List() const { std::vector<std::string> v; for (const auto& kv : spaces_) v.push_back(kv.second.name); return v; }
  bool SetSetting(const std::string& name, const std::string& key, const std::string& value) {
    const auto it = spaces_.find(Key(name));
    if (it == spaces_.end() || key.empty()) return false;
    it->second.settings[key] = value;
    return true;
  }
  bool GetSetting(const std::string& name, const std::string& key, std::string& value) const {
    const auto it = spaces_.find(Key(name));
    if (it == spaces_.end()) return false;
    const auto s = it->second.settings.find(key);
    if (s == it->second.settings.end()) return false;
    value = s->second;
    return true;
  }
  const InterfaceLayout* Layout(const std::string& name) const { const auto it = spaces_.find(Key(name)); return it == spaces_.end() ? nullptr : &it->second.layout; }

 private:
  static std::string Key(std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; }
  InterfaceLayout ui_;
  std::map<std::string, Workspace> spaces_;
  std::string current_;
};

// ===========================================================================================================================
// Attribute editing. A block reference carries attributes (tag, value and text options and properties); they are edited one block at a time or globally for every attribute that passes the filters.
struct AttributeRec {
  std::string tag, value;
  double height = 0.2, rotation = 0, width_factor = 1;
  std::string justification = "left";
  std::string layer = "0";
  int color = 256;
  std::string linetype = "BYLAYER";
};
struct BlockRefAttrs {
  std::string block;
  std::vector<AttributeRec> attrs;
};
// Wildcard filters on block name, tag and current value (empty means any); ATTEDIT's "*" and "?" and the other wildcards of WildMatch apply. Not case sensitive.
struct AttFilter {
  std::string block, tag, value;
};
inline bool AttMatches(const BlockRefAttrs& b, const AttributeRec& a, const AttFilter& f) {
  return (f.block.empty() || WildMatch(b.block, f.block)) && (f.tag.empty() || WildMatch(a.tag, f.tag)) && (f.value.empty() || WildMatch(a.value, f.value));
}
// Edit one block reference's attribute by tag; false for an unknown tag.
inline bool EditAttributeValue(BlockRefAttrs& b, const std::string& tag, const std::string& value) {
  auto up = [](std::string t) { for (char& c : t) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return t; };
  for (AttributeRec& a : b.attrs) if (up(a.tag) == up(tag)) { a.value = value; return true; }
  return false;
}
// Global edit: every attribute that passes the filters gets the new value; returns how many changed.
inline int EditAttributesGlobally(std::vector<BlockRefAttrs>& blocks, const AttFilter& f, const std::string& value) {
  int n = 0;
  for (BlockRefAttrs& b : blocks) for (AttributeRec& a : b.attrs) if (AttMatches(b, a, f)) { a.value = value; ++n; }
  return n;
}
// Text options: height (> 0), rotation, width factor (0.01 to 100) and justification.
struct TextOptions {
  double height = 0.2, rotation = 0, width_factor = 1;
  std::string justification = "left";
};
inline bool ValidJustification(const std::string& j) {
  static const char* const ok[] = {"left", "center", "middle", "right", "aligned", "fit", "topleft", "topcenter", "topright", "middleleft", "middlecenter", "middleright", "bottomleft", "bottomcenter", "bottomright"};
  for (const char* o : ok) if (j == o) return true;
  return false;
}
inline int EditTextOptions(std::vector<BlockRefAttrs>& blocks, const AttFilter& f, const TextOptions& t) {
  if (!(t.height > 0) || !(t.width_factor >= 0.01 && t.width_factor <= 100) || !ValidJustification(t.justification)) return -1;
  int n = 0;
  for (BlockRefAttrs& b : blocks) for (AttributeRec& a : b.attrs) if (AttMatches(b, a, f)) { a.height = t.height; a.rotation = t.rotation; a.width_factor = t.width_factor; a.justification = t.justification; ++n; }
  return n;
}
// Properties: layer, colour (1 to 255, 256 by layer, 0 by block) and linetype.
inline int EditProperties(std::vector<BlockRefAttrs>& blocks, const AttFilter& f, const std::string& layer, int color, const std::string& linetype) {
  if (layer.empty() || color < 0 || color > 256 || linetype.empty()) return -1;
  int n = 0;
  for (BlockRefAttrs& b : blocks) for (AttributeRec& a : b.attrs) if (AttMatches(b, a, f)) { a.layer = layer; a.color = color; a.linetype = linetype; ++n; }
  return n;
}

}  // namespace dino8::kernel::cad2d
