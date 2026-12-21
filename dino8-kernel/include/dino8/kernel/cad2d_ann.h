#pragma once

// Annotation, command and sheet rules of drafting (header only, namespace dino8::kernel::cad2d):
//  * the report on an object nested inside blocks (type, block, layer, linetype, colour after the by-layer and by-block rules);
//  * a library of named text styles that text objects use, with per-object overrides and an undeletable STANDARD style;
//  * repeating a command until Escape and the history of recent commands;
//  * view templates that keep a view's settings from drifting;
//  * replacing the view shown in a sheet viewport.
// Written from the stated behaviour of each feature; no vendor code or text.

#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"

namespace dino8::kernel::cad2d {

// ===========================================================================================================================
// Nested object report.
struct LayerDef {
  int color = 7;
  std::string linetype = "CONTINUOUS";
  int lineweight = 25;  // hundredths of a millimetre
};
struct XInsertLevel {
  std::string block;  // the block this insert refers to
  Props props;        // the insert's own layer, colour and linetype
};
struct XlistReport {
  bool ok = false;
  std::string error, type, block, layer, linetype;
  int color = 0;
  int lineweight = 0;  // hundredths of a millimetre
};
namespace xlist_detail {
struct Eff {
  std::string layer, linetype;
  int color = 7;
  int lineweight = 25;
};
inline bool Resolve(const Props& own, const Eff* parent, const std::map<std::string, LayerDef>& layers, Eff& out, std::string& error) {
  out.layer = (own.layer == "0" && parent) ? parent->layer : own.layer;
  const auto it = layers.find(out.layer);
  if (it == layers.end()) { error = "unknown layer " + out.layer; return false; }
  out.color = own.color == kColorByLayer ? it->second.color : own.color == kColorByBlock ? (parent ? parent->color : 7) : own.color;
  out.linetype = own.linetype == "BYLAYER" ? it->second.linetype : own.linetype == "BYBLOCK" ? (parent ? parent->linetype : "CONTINUOUS") : own.linetype;
  // By block outside any block, and the default weight, are 0.25 mm.
  out.lineweight = own.lineweight == kLwByLayer ? it->second.lineweight : own.lineweight == kLwByBlock ? (parent ? parent->lineweight : 25) : own.lineweight == kLwDefault ? 25 : own.lineweight;
  return true;
}
}  // namespace xlist_detail
// `chain` lists the inserts from the outermost to the one that holds the object; `entity` is the object's own properties.
inline XlistReport Xlist(const std::vector<XInsertLevel>& chain, const std::string& type, const Props& entity, const std::map<std::string, LayerDef>& layers) {
  XlistReport r;
  xlist_detail::Eff parent;
  bool have_parent = false;
  for (const XInsertLevel& lv : chain) {
    xlist_detail::Eff e;
    if (!xlist_detail::Resolve(lv.props, have_parent ? &parent : nullptr, layers, e, r.error)) return r;
    parent = e;
    have_parent = true;
  }
  xlist_detail::Eff obj;
  if (!xlist_detail::Resolve(entity, have_parent ? &parent : nullptr, layers, obj, r.error)) return r;
  r.ok = true;
  r.type = type;
  r.block = chain.empty() ? "" : chain.back().block;
  r.layer = obj.layer;
  r.linetype = obj.linetype;
  r.color = obj.color;
  r.lineweight = obj.lineweight;
  return r;
}
// The command-line counterpart prints the same facts on one line.
inline std::string XlistText(const XlistReport& r) {
  if (!r.ok) return "XLIST: " + r.error;
  return r.type + (r.block.empty() ? std::string() : " in block " + r.block) + " on layer " + r.layer + ", linetype " + r.linetype + ", color " + std::to_string(r.color);
}

// ===========================================================================================================================
// Text styles.
enum class TextUse { Note, Leader, Dimension, Table, AttributeText };
struct StyleDef {
  std::string font = "Arial";
  double line_spacing = 1.0;
  std::string justification = "left";
  int color = 7;
};
struct StyledText {
  TextUse use = TextUse::Note;
  std::string style = "STANDARD";
  std::map<std::string, std::string> overrides;  // keys: font, line_spacing, justification, color
};
class TextStyleLibrary {
 public:
  TextStyleLibrary() { styles_["STANDARD"] = {"STANDARD", StyleDef()}; }
  static bool ValidProperty(const std::string& k) { return k == "font" || k == "line_spacing" || k == "justification" || k == "color"; }
  bool Create(const std::string& name, const StyleDef& d) {
    const std::string k = Key(name);
    if (k.empty() || styles_.count(k) || !Valid(d)) return false;
    styles_[k] = {name, d};
    return true;
  }
  // Changing a style changes every text object that uses it.
  bool Modify(const std::string& name, const StyleDef& d) {
    const auto it = styles_.find(Key(name));
    if (it == styles_.end() || !Valid(d)) return false;
    it->second.second = d;
    return true;
  }
  // STANDARD cannot be deleted; text that used a deleted style falls back to STANDARD.
  bool Delete(const std::string& name) {
    const std::string k = Key(name);
    if (k == "STANDARD" || !styles_.count(k)) return false;
    styles_.erase(k);
    return true;
  }
  bool Has(const std::string& name) const { return styles_.count(Key(name)) != 0; }
  // The value in force for a text object: its own override, else its style's (STANDARD when the style is gone).
  bool Effective(const StyledText& t, const std::string& property, std::string& out) const {
    if (!ValidProperty(property)) return false;
    const auto o = t.overrides.find(property);
    if (o != t.overrides.end()) { out = o->second; return true; }
    auto it = styles_.find(Key(t.style));
    if (it == styles_.end()) it = styles_.find("STANDARD");
    const StyleDef& d = it->second.second;
    out = property == "font" ? d.font : property == "justification" ? d.justification : property == "color" ? std::to_string(d.color) : Num(d.line_spacing);
    return true;
  }
  static bool SetOverride(StyledText& t, const std::string& property, const std::string& value) {
    if (!ValidProperty(property) || value.empty()) return false;
    t.overrides[property] = value;
    return true;
  }

 private:
  static std::string Key(std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; }
  static bool Valid(const StyleDef& d) { return !d.font.empty() && d.line_spacing > 0 && (d.justification == "left" || d.justification == "center" || d.justification == "right") && d.color >= 1 && d.color <= 255; }
  static std::string Num(double v) { char b[32]; std::snprintf(b, sizeof b, "%g", v); return b; }
  std::map<std::string, std::pair<std::string, StyleDef>> styles_;
};

// ===========================================================================================================================
// Repeating commands and the command history.
struct CommandDef {
  std::string name;
  bool dialog = false;  // opens a dialog
};
struct MultipleResult {
  int rounds = 0;
  std::vector<std::string> log;
  bool refused = false;
};
// MULTIPLE: the command is run again and again; every round asks for its parameters afresh and an empty answer (Escape) ends the repeat. A command that opens a dialog is run once and not repeated.
inline MultipleResult RunMultiple(const std::string& name, const std::map<std::string, CommandDef>& commands, const std::function<std::optional<std::string>(const std::string&, int)>& prompt) {
  MultipleResult r;
  const auto it = commands.find(name);
  if (it == commands.end()) { r.refused = true; r.log.push_back("unknown command " + name); return r; }
  for (int round = 0;; ++round) {
    const std::optional<std::string> params = prompt(name, round);
    if (!params) break;
    r.log.push_back(name + " " + *params);
    ++r.rounds;
    if (it->second.dialog) { r.log.push_back(name + " opens a dialog and is not repeated"); break; }
  }
  return r;
}
class CommandHistory {
 public:
  // Consecutive repeats of the same command are kept once; the browsing position goes back to the end.
  void Add(const std::string& cmd) {
    if (cmd.empty()) return;
    if (items_.empty() || items_.back() != cmd) items_.push_back(cmd);
    pos_ = items_.size();
  }
  // Up arrow: the next older command (staying at the oldest); Down arrow: the next newer one, and after the newest an empty command line.
  std::string Up() {
    if (items_.empty()) return "";
    if (pos_ > 0) --pos_;
    return items_[pos_];
  }
  std::string Down() {
    if (pos_ + 1 >= items_.size()) { pos_ = items_.size(); return ""; }
    ++pos_;
    return items_[pos_];
  }
  // The recent input list: the last `n` distinct commands, the most recent first.
  std::vector<std::string> Recent(size_t n) const {
    std::vector<std::string> out;
    for (size_t i = items_.size(); i-- > 0 && out.size() < n;)
      if (std::find(out.begin(), out.end(), items_[i]) == out.end()) out.push_back(items_[i]);
    return out;
  }

 private:
  std::vector<std::string> items_;
  size_t pos_ = 0;
};

// ===========================================================================================================================
// View templates.
struct ViewTemplate {
  std::string name;
  std::map<std::string, std::string> settings;
  std::set<std::string> not_controlled;  // settings the template leaves to the view
};
struct ViewState {
  std::string name;
  std::string template_name;  // empty: none
  std::map<std::string, std::string> settings;
};
class ViewTemplates {
 public:
  bool Add(const ViewTemplate& t) { if (t.name.empty() || templates_.count(t.name)) return false; templates_[t.name] = t; return true; }
  // The settings the template controls are copied into the view and from then on follow the template.
  bool Assign(ViewState& v, const std::string& template_name) const {
    if (template_name.empty()) { v.template_name.clear(); return true; }
    const auto it = templates_.find(template_name);
    if (it == templates_.end()) return false;
    for (const auto& kv : it->second.settings) if (!it->second.not_controlled.count(kv.first)) v.settings[kv.first] = kv.second;
    v.template_name = template_name;
    return true;
  }
  // An edit of a setting the template controls is refused (the view cannot drift); other edits are fine.
  bool SetSetting(ViewState& v, const std::string& key, const std::string& value) const {
    if (!v.template_name.empty()) {
      const auto it = templates_.find(v.template_name);
      if (it != templates_.end() && it->second.settings.count(key) && !it->second.not_controlled.count(key)) return false;
    }
    v.settings[key] = value;
    return true;
  }
  // Changing the template changes the views that use it.
  bool UpdateTemplate(const std::string& template_name, const std::string& key, const std::string& value, std::vector<ViewState*>& views) {
    const auto it = templates_.find(template_name);
    if (it == templates_.end()) return false;
    it->second.settings[key] = value;
    for (ViewState* v : views) if (v->template_name == template_name && !it->second.not_controlled.count(key)) v->settings[key] = value;
    return true;
  }

 private:
  std::map<std::string, ViewTemplate> templates_;
};

// ===========================================================================================================================
// Replacing the view in a sheet viewport.
struct SheetViewport {
  std::string view;
  P2 centre;           // centre of the viewport on the sheet
  P2 origin_offset;    // the view origin relative to the centre
  double width = 0, height = 0;
};
struct ViewInfo {
  std::string name;
  std::string type;       // plan, section, ...
  bool placed = false;    // already on a sheet
  double width = 0, height = 0;
  P2 origin_offset;
};
// The views that can replace the one in a viewport: the same type, not placed on a sheet yet, and (when text is given) whose name contains the text, not case sensitive.
inline std::vector<std::string> CompatibleViews(const std::string& current_type, const std::vector<ViewInfo>& views, const std::string& search) {
  auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
  std::vector<std::string> out;
  const std::string q = lower(search);
  for (const ViewInfo& v : views) {
    if (v.type != current_type || v.placed) continue;
    if (!q.empty() && lower(v.name).find(q) == std::string::npos) continue;
    out.push_back(v.name);
  }
  return out;
}
// The viewport after the swap, kept at its centre or at the place of the view origin.
inline SheetViewport SwapView(const SheetViewport& vp, const ViewInfo& next, bool keep_origin) {
  SheetViewport r;
  r.view = next.name;
  r.width = next.width;
  r.height = next.height;
  r.origin_offset = next.origin_offset;
  if (keep_origin) {
    const P2 origin{vp.centre.x + vp.origin_offset.x, vp.centre.y + vp.origin_offset.y};
    r.centre = {origin.x - next.origin_offset.x, origin.y - next.origin_offset.y};
  } else {
    r.centre = vp.centre;
  }
  return r;
}

}  // namespace dino8::kernel::cad2d
