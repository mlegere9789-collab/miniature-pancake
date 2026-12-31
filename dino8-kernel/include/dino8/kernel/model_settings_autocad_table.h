#pragma once

// Typed drawing-variable settings (header only, namespace dino8::kernel::modelsettingscad). It reuses the setting kinds, the text rules
// (Canonical) and the builders of model_settings_table.h and adds its own list of declared settings: sixty drawing variables, each with a
// key, a kind (switch, word list, whole number, real number, colour, text), a default and the values it accepts, every one defined here in
// Dino 8's own terms. Model::Set takes the text a person types, checks it against the setting's declared rules, stores the canonical
// spelling and refuses anything else with a message naming the setting; each change is journaled for Undo and Redo; Save writes one
// "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::modelsettingscad {

using modelsettings::Canonical;
using modelsettings::Kind;
using modelsettings::MkChoice;
using modelsettings::MkColour;
using modelsettings::MkReal;
using modelsettings::MkSwitch;
using modelsettings::MkText;
using modelsettings::MkWhole;
using modelsettings::Spec;
using modelsettings::TrimBlanks;

inline std::vector<Spec> BuildRegistry() {
  return {
      MkSwitch("var.actui", false),
      MkSwitch("var.bvmode", false),
      MkSwitch("var.centermt", false),
      MkSwitch("var.dimaso", true),
      MkSwitch("var.dimsho", true),
      MkSwitch("var.dimsoxd", false),
      MkSwitch("var.dyntooltips", true),
      MkSwitch("var.erhighlight", true),
      MkSwitch("var.faceterprimitivemode", false),
      MkSwitch("var.frameselection", false),
      MkSwitch("var.handles", true),
      MkSwitch("var.impliedface", false),
      MkSwitch("var.lightglyphdisplay", true),
      MkSwitch("var.nomutt", false),
      MkSwitch("var.rasterpreview", true),
      MkSwitch("var.rtdisplay", true),
      MkSwitch("var.parametercopymode", true),
      MkSwitch("var.publishcollate", true),
      MkChoice("var.3dselectionmode", {"legacy", "visual_order", "depth_order"}, "legacy"),
      MkChoice("var.constraintbardisplay", {"hidden", "shown_briefly", "shown"}, "shown_briefly"),
      MkChoice("var.constraintsolvemode", {"relaxed", "strict"}, "relaxed"),
      MkChoice("var.defaultlightingtype", {"legacy", "modern"}, "modern"),
      MkChoice("var.edgemode", {"no_extend", "extend"}, "no_extend"),
      MkChoice("var.griddisplay", {"limits_only", "adaptive", "follow_ucs"}, "adaptive"),
      MkChoice("var.gtlocation", {"selection_centre", "ucs_origin"}, "selection_centre"),
      MkChoice("var.hpbound", {"polyline", "region"}, "polyline"),
      MkChoice("var.loftnormals", {"ruled", "smooth", "first", "last", "ends", "all"}, "smooth"),
      MkChoice("var.pstylepolicy", {"named", "colour"}, "colour"),
      MkChoice("var.layoutregenctl", {"cache", "regen_each_switch", "regen_all"}, "cache"),
      MkWhole("var.bparametersize", 12, 1, 255),
      MkWhole("var.dragp1", 10, 1, 100000),
      MkWhole("var.dragp2", 25, 1, 100000),
      MkWhole("var.hideprecision", 0, 0, 1),
      MkWhole("var.mtextcolumn", 0, 0, 2),
      MkWhole("var.olequality", 1, 0, 3),
      MkWhole("var.rasterthreshold", 20, 0, 5000),
      MkWhole("var.screenboxes", 0, 0, 255),
      MkWhole("var.dimtzin", 0, 0, 15),
      MkWhole("var.dimunit", 2, 1, 8),
      MkWhole("var.demandload", 3, 0, 15),
      MkWhole("var.intelligentupdate", 20, 0, 200),
      MkWhole("var.mtextfixed", 2, 0, 2),
      MkReal("var.facetratio", 0, 0, 10, false),
      MkReal("var.msolescale", 1, 0, 1000000, true),
      MkReal("var.tracewid", 0.05, 0, 1000, true),
      MkReal("var.loftmag2", 0, -10000, 10000, false),
      MkColour("var.gripcontour", "#808080"),
      MkColour("var.gripdyncolor", "#A0A0A0"),
      MkColour("var.griphover", "#FF8000"),
      MkColour("var.vsmonocolor", "#FFFFFF"),
      MkText("var.bparameterfont", "Sans", 64, false),
      MkText("var.actpath", "", 260, true),
      MkText("var.dgnmappingpath", "", 260, true),
      MkText("var.enterprisemenu", "", 260, true),
      MkText("var.inetlocation", "", 256, true),
      MkText("var.logfilepath", "", 260, true),
      MkText("var.mtjigstring", "Abc", 10, false),
      MkText("var.mydocumentsprefix", "", 260, true),
      MkText("var.pucsbase", "", 64, true),
      MkText("var.defplstyle", "default", 64, false),
  };
}

inline const std::vector<Spec>& Registry() {
  static const std::vector<Spec> r = BuildRegistry();
  return r;
}

inline const Spec* FindSpec(const std::string& key) {
  for (const Spec& s : Registry())
    if (s.key == key) return &s;
  return nullptr;
}

class Model {
 public:
  Model() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one setting from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such setting"; return false; }
    std::string canon;
    if (!Canonical(*sp, text, canon, msg)) return false;
    std::string& cur = values_[key];
    if (canon == cur) return true;  // unchanged: accepted, nothing to undo
    journal_.resize(cursor_);
    journal_.push_back({key, cur, canon});
    cursor_ = journal_.size();
    cur = canon;
    return true;
  }

  bool Undo() {
    if (cursor_ == 0) return false;
    --cursor_;
    values_[journal_[cursor_].key] = journal_[cursor_].before;
    return true;
  }
  bool Redo() {
    if (cursor_ >= journal_.size()) return false;
    values_[journal_[cursor_].key] = journal_[cursor_].after;
    ++cursor_;
    return true;
  }
  size_t UndoDepth() const { return cursor_; }
  size_t RedoDepth() const { return journal_.size() - cursor_; }

  // One "key=value" line per setting, in key order.
  std::string Save() const {
    std::string out;
    for (const auto& kv : values_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Resets every setting to its default, clears the journal, then applies the lines of text; returns how many lines were not applied.
  int Load(const std::string& text) {
    Reset();
    int bad = 0;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      if (!line.empty() && line.back() == '\r') line.pop_back();
      const std::string t = TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const Spec* sp = FindSpec(TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
      values_[sp->key] = canon;
    }
    return bad;
  }

 private:
  struct Change {
    std::string key, before, after;
  };
  void Reset() {
    for (const Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::modelsettingscad
