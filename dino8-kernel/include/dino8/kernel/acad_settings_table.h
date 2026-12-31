#pragma once

// Typed drafting-settings table (header only, namespace dino8::kernel::acadsettings). It declares the drafting system settings taken up by
// the census53 rows as typed model settings (a switch, one of a fixed list of words, a whole number, a real number, a colour or text) with
// a default and the values each accepts, and a Store that holds their values. The checking of typed text (Canonical) and the Spec builders
// are the ones of model_settings_table.h; this file adds the drafting registry and a Store over it. Store::Set checks the text against the
// setting's declared rules, keeps the canonical spelling, and refuses anything else with a message that names the setting and leaves the
// stored value as it was. A change that alters a value is journaled so Undo and Redo walk it back and forth; Save writes one "key=value" line
// per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::acadsettings {

using modelsettings::Canonical;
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
      MkSwitch("acad.adcstate", false),
      MkSwitch("acad.apstate", false),
      MkSwitch("acad.arrayeditstate", false),
      MkSwitch("acad.blocktestwindow", false),
      MkSwitch("acad.capturethumbnails", true),
      MkSwitch("acad.drstate", false),
      MkSwitch("acad.erhighlight", true),
      MkSwitch("acad.extnames", true),
      MkSwitch("acad.geomarkervisibility", true),
      MkSwitch("acad.gripblock", false),
      MkSwitch("acad.layermanagerstate", false),
      MkSwitch("acad.lightliststate", false),
      MkSwitch("acad.logfilemode", false),
      MkSwitch("acad.matstate", false),
      MkSwitch("acad.olestartup", false),
      MkSwitch("acad.parametersstatus", false),
      MkSwitch("acad.plinereversewidths", true),
      MkSwitch("acad.publishallsheets", false),
      MkSwitch("acad.qvdrawingpin", false),
      MkSwitch("acad.renderuserlights", true),
      MkSwitch("acad.reporterror", true),
      MkSwitch("acad.showlayerusage", true),
      MkSwitch("acad.sslocate", true),
      MkSwitch("acad.ssmstate", false),
      MkSwitch("acad.sunpropertiesstate", false),
      MkSwitch("acad.ucsview", true),
      MkSwitch("acad.vsstate", false),
      MkSwitch("acad.whipthread", true),
      MkSwitch("acad.xedit", true),
      MkSwitch("acad.ucsdetect", true),
      MkSwitch("acad.ucsselectmode", true),
      MkSwitch("acad.standardsviolation", true),
      MkSwitch("acad.proxywebsearch", false),
      MkSwitch("acad.paperupdate", false),
      MkSwitch("acad.vsobscurededges", true),
      MkChoice("acad.actrecorderstate", {"idle", "recording"}, "idle"),
      MkChoice("acad.bindtype", {"bind", "insert"}, "bind"),
      MkChoice("acad.mbuttonpan", {"pan", "menu"}, "pan"),
      MkChoice("acad.measureinit", {"imperial", "metric"}, "metric"),
      MkChoice("acad.selectioneffect", {"none", "dash", "glow"}, "dash"),
      MkChoice("acad.zoomwheel", {"forward_in", "forward_out"}, "forward_in"),
      MkChoice("acad.projmode", {"none", "ucs", "view"}, "ucs"),
      MkChoice("acad.vsedges", {"none", "isolines", "facet"}, "isolines"),
      MkChoice("acad.screenmode", {"text", "graphics"}, "graphics"),
      MkChoice("acad.snapisopair", {"left", "top", "right"}, "left"),
      MkChoice("acad.surftype", {"quadratic", "cubic", "bezier"}, "cubic"),
      MkChoice("acad.plineconvertmode", {"linear", "arc"}, "linear"),
      MkWhole("acad.navswheelsizebig", 40, 16, 64),
      MkWhole("acad.navswheelsizemini", 20, 16, 64),
      MkWhole("acad.selectionpreviewlimit", 2000, 0, 100000),
      MkWhole("acad.selectionareaopacity", 25, 0, 100),
      MkWhole("acad.tooltipsize", 0, -3, 3),
      MkReal("acad.loftmag1", 0, -100, 100, false),
      MkReal("acad.tracewid", 0.05, 0, 1000000, true),
      MkReal("acad.psvpscale", 1, 0, 1000000, true),
      MkColour("acad.selectioneffectcolor", "#1F6FD6"),
      MkColour("acad.vsintersectioncolor", "#FF0000"),
      MkColour("acad.vsobscuredcolor", "#808080"),
      MkText("acad.shpname", "", 64, true),
      MkText("acad.ucsname", "World", 64, false),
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

class Store {
 public:
  Store() { Reset(); }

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

}  // namespace dino8::kernel::acadsettings
