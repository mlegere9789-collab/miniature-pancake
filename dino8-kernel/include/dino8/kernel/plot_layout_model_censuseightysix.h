#pragma once

// Plot and layout model of the census86 rows (header only, namespace dino8::kernel::plotlayoutcensuseightysix). Three small models, each with
// checked typed input, a journal of whole-state snapshots for Undo and Redo, and a text form for Save and Load:
//   ViewportLayerStore   layers with four typed properties (colour index, line type name, line weight, transparency) and per-viewport
//                        overrides of them; the effective value of a layer in a viewport is its override or else the layer's own value.
//   LayoutList           the ordered list of layout names, the first one always "Model", one of them current.
//   PaperViewportSet     rectangles on the sheet with a scale (sheet units per model unit), a model point at their centre and a lock.
// The checking of typed text is Canonical of model_settings_table.h; this file adds the property table, the name rule, the scale text and the
// three models. Every refusal names the property or setting and leaves the whole state, the journal and the text form as they were.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::plotlayoutcensuseightysix {

namespace ms = dino8::kernel::modelsettings;

// ---------------------------------------------------------------------------------------------------------------- shared helpers
inline std::string Lc(const std::string& s) { return ms::Lower(s); }

inline std::vector<std::string> SplitOn(const std::string& s, char sep) {
  std::vector<std::string> out;
  size_t from = 0;
  for (;;) {
    const size_t at = s.find(sep, from);
    if (at == std::string::npos) { out.push_back(s.substr(from)); return out; }
    out.push_back(s.substr(from, at - from));
    from = at + 1;
  }
}

inline std::vector<std::string> TextLines(const std::string& text) {
  std::vector<std::string> out;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t nl = text.find('\n', pos);
    if (nl == std::string::npos) nl = text.size();
    std::string line = text.substr(pos, nl - pos);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    out.push_back(line);
    pos = nl + 1;
  }
  return out;
}

// A name of a layer or a layout: blanks around it removed, 1 to 255 bytes, no control characters, none of the characters < > / \ " : ; ? * | , = `
inline bool CheckName(const std::string& what, const std::string& raw, std::string& canon, std::string& msg) {
  canon = ms::TrimBlanks(raw);
  if (canon.empty()) { msg = what + ": the name must not be empty"; return false; }
  if (canon.size() > 255) { msg = what + ": the name is longer than 255 bytes"; return false; }
  for (char c : canon) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 0x20 || u == 0x7f) { msg = what + ": the name must not hold control characters"; return false; }
    if (std::strchr("<>/\\\":;?*|,=`", c) != nullptr) { msg = what + ": the name must not hold any of < > / \\ \" : ; ? * | , = `"; return false; }
  }
  return true;
}

// Specs for range checks only (no default is kept: Canonical never reads it).
inline ms::Spec WholeRange(const char* key, int lo, int hi) {
  ms::Spec s;
  s.key = key;
  s.kind = ms::Kind::Whole;
  s.lo = lo;
  s.hi = hi;
  return s;
}

inline ms::Spec RealRange(const char* key, double lo, double hi, bool lo_excl) {
  ms::Spec s;
  s.key = key;
  s.kind = ms::Kind::Real;
  s.lo = lo;
  s.hi = hi;
  s.lo_excl = lo_excl;
  return s;
}

inline std::string G10(double v) { return ms::RealText(v == 0 ? 0.0 : v); }

// ---------------------------------------------------------------------------------------------------------------- viewport layer overrides
inline std::vector<ms::Spec> BuildOverrideSpecs() {
  return {
      ms::MkWhole("layer.color", 7, 1, 255),
      ms::MkText("layer.linetype", "Continuous", 64, false),
      ms::MkChoice("layer.lineweight",
                   {"-3", "-2", "-1", "0", "5", "9", "13", "15", "18", "20", "25", "30", "35", "40", "50", "53", "60", "70", "80", "90", "100", "106", "120", "140", "158", "200", "211"},
                   "-3"),
      ms::MkWhole("layer.transparency", 0, 0, 90),
  };
}

inline const std::vector<ms::Spec>& OverrideSpecs() {
  static const std::vector<ms::Spec> r = BuildOverrideSpecs();
  return r;
}

inline const ms::Spec* FindOverrideSpec(const std::string& prop) {
  for (const ms::Spec& s : OverrideSpecs())
    if (s.key == "layer." + prop) return &s;
  return nullptr;
}

class ViewportLayerStore {
 public:
  ViewportLayerStore() { Reset(); }

  bool AddLayer(const std::string& name, std::string& msg) {
    std::string canon;
    if (!CheckName("layer", name, canon, msg)) return false;
    std::string same;
    if (FindLayer(s_, canon, same)) { msg = "layer: the name " + canon + " is already used"; return false; }
    State n = s_;
    for (const ms::Spec& sp : OverrideSpecs()) n.layers[canon][sp.key.substr(6)] = sp.def;
    Commit(n);
    return true;
  }

  bool AddViewport(const std::string& id_text, std::string& msg) {
    int id = 0;
    if (!ViewportId("viewport", id_text, 1, id, msg)) return false;
    if (s_.viewports.count(id)) { msg = "viewport: number " + std::to_string(id) + " is already used"; return false; }
    State n = s_;
    n.viewports.insert(id);
    Commit(n);
    return true;
  }

  // Removing a viewport removes its overrides too.
  bool RemoveViewport(const std::string& id_text, std::string& msg) {
    int id = 0;
    if (!ViewportId("viewport", id_text, 1, id, msg)) return false;
    if (!s_.viewports.count(id)) { msg = "viewport: number " + std::to_string(id) + " does not exist"; return false; }
    State n = s_;
    n.viewports.erase(id);
    for (auto it = n.overrides.begin(); it != n.overrides.end();) {
      if (it->first.first == id) it = n.overrides.erase(it); else ++it;
    }
    Commit(n);
    return true;
  }

  // Sets the layer's own value of a property (viewport text "0" stands for the layer itself) or, for a viewport number, its override.
  bool Set(const std::string& vp_text, const std::string& layer, const std::string& prop, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindOverrideSpec(prop);
    if (!sp) { msg = "layer." + prop + ": no such property"; return false; }
    int vp = 0;
    std::string lname;
    if (!Locate(vp_text, layer, *sp, vp, lname, msg)) return false;
    std::string canon;
    if (!ms::Canonical(*sp, text, canon, msg)) return false;
    State n = s_;
    if (vp == 0) n.layers[lname][prop] = canon; else n.overrides[{vp, lname}][prop] = canon;
    Commit(n);
    return true;
  }

  bool Clear(const std::string& vp_text, const std::string& layer, const std::string& prop, std::string& msg) {
    const ms::Spec* sp = FindOverrideSpec(prop);
    if (!sp) { msg = "layer." + prop + ": no such property"; return false; }
    int vp = 0;
    std::string lname;
    if (!Locate(vp_text, layer, *sp, vp, lname, msg)) return false;
    if (vp == 0) { msg = sp->key + ": the layer's own value cannot be cleared"; return false; }
    auto it = s_.overrides.find({vp, lname});
    if (it == s_.overrides.end() || !it->second.count(prop)) { msg = sp->key + ": there is no override to clear"; return false; }
    State n = s_;
    n.overrides[{vp, lname}].erase(prop);
    if (n.overrides[{vp, lname}].empty()) n.overrides.erase({vp, lname});
    Commit(n);
    return true;
  }

  // The value shown for a layer in a viewport (viewport text "0": the layer's own value).
  bool Effective(const std::string& vp_text, const std::string& layer, const std::string& prop, std::string& out, std::string& msg) const {
    const ms::Spec* sp = FindOverrideSpec(prop);
    if (!sp) { msg = "layer." + prop + ": no such property"; return false; }
    int vp = 0;
    std::string lname;
    if (!Locate(vp_text, layer, *sp, vp, lname, msg)) return false;
    auto it = s_.overrides.find({vp, lname});
    if (vp != 0 && it != s_.overrides.end() && it->second.count(prop)) { out = it->second.at(prop); return true; }
    out = s_.layers.at(lname).at(prop);
    return true;
  }

  bool HasOverride(const std::string& vp_text, const std::string& layer, const std::string& prop, bool& out, std::string& msg) const {
    const ms::Spec* sp = FindOverrideSpec(prop);
    if (!sp) { msg = "layer." + prop + ": no such property"; return false; }
    int vp = 0;
    std::string lname;
    if (!Locate(vp_text, layer, *sp, vp, lname, msg)) return false;
    auto it = s_.overrides.find({vp, lname});
    out = vp != 0 && it != s_.overrides.end() && it->second.count(prop) != 0;
    return true;
  }

  // How opaque the layer is drawn in a viewport: 1 - transparency / 100.
  bool Opacity(const std::string& vp_text, const std::string& layer, double& out, std::string& msg) const {
    std::string t;
    if (!Effective(vp_text, layer, "transparency", t, msg)) return false;
    out = 1.0 - std::strtod(t.c_str(), nullptr) / 100.0;
    return true;
  }

  std::vector<std::string> LayerNames() const {
    std::vector<std::string> out;
    for (const auto& kv : s_.layers) out.push_back(kv.first);
    return out;
  }
  std::vector<int> ViewportNumbers() const { return std::vector<int>(s_.viewports.begin(), s_.viewports.end()); }

  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(s_);
    s_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(s_);
    s_ = redo_.back();
    redo_.pop_back();
    return true;
  }
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }

  // L lines (name and the four layer values), V lines (viewport numbers), O lines (override of one property), in key order; fields separated by a tab.
  std::string Save() const {
    std::string out;
    for (const auto& kv : s_.layers) {
      out += "L\t" + kv.first;
      for (const ms::Spec& sp : OverrideSpecs()) out += "\t" + kv.second.at(sp.key.substr(6));
      out += "\n";
    }
    for (int v : s_.viewports) out += "V\t" + std::to_string(v) + "\n";
    for (const auto& kv : s_.overrides)
      for (const auto& p : kv.second) out += "O\t" + std::to_string(kv.first.first) + "\t" + kv.first.second + "\t" + p.first + "\t" + p.second + "\n";
    return out;
  }

  // Starts from the fresh state, applies the lines in order and returns how many lines could not be applied; the journal is empty afterwards.
  // An L line sets the values of its layer (the layer 0 of the fresh state included); a second L line for the same layer is refused.
  int Load(const std::string& text) {
    Reset();
    int bad = 0;
    std::set<std::string> listed;
    for (const std::string& line : TextLines(text)) {
      const std::vector<std::string> f = SplitOn(line, '\t');
      std::string msg;
      bool ok = false;
      if (f[0] == "L" && f.size() == 2 + OverrideSpecs().size()) {
        State n = s_;
        std::string name;
        ok = CheckName("layer", f[1], name, msg) && name == f[1] && !listed.count(Lc(name));
        for (size_t i = 0; ok && i < OverrideSpecs().size(); ++i) {
          std::string canon;
          ok = ms::Canonical(OverrideSpecs()[i], f[2 + i], canon, msg) && canon == f[2 + i];
          if (ok) n.layers[name][OverrideSpecs()[i].key.substr(6)] = canon;
        }
        if (ok) { s_ = n; listed.insert(Lc(name)); }
      } else if (f[0] == "V" && f.size() == 2) {
        int id = 0;
        ok = ViewportId("viewport", f[1], 1, id, msg) && std::to_string(id) == f[1] && s_.viewports.insert(id).second;
      } else if (f[0] == "O" && f.size() == 5) {
        int vp = 0;
        const ms::Spec* sp = FindOverrideSpec(f[3]);
        std::string canon, lname;
        ok = sp && ViewportId("viewport", f[1], 1, vp, msg) && s_.viewports.count(vp) && FindLayer(s_, f[2], lname) && lname == f[2] && ms::Canonical(*sp, f[4], canon, msg) && canon == f[4];
        if (ok) s_.overrides[{vp, lname}][f[3]] = canon;
      }
      if (!ok) ++bad;
    }
    return bad;
  }

 private:
  struct State {
    std::map<std::string, std::map<std::string, std::string>> layers;
    std::set<int> viewports;
    std::map<std::pair<int, std::string>, std::map<std::string, std::string>> overrides;
    bool operator==(const State& o) const { return layers == o.layers && viewports == o.viewports && overrides == o.overrides; }
  };

  // The layer of that name, found without regard to letter case, as spelled in the store.
  static bool FindLayer(const State& s, const std::string& name, std::string& spelled) {
    const std::string k = Lc(name);
    for (const auto& kv : s.layers) {
      if (Lc(kv.first) == k) { spelled = kv.first; return true; }
    }
    return false;
  }

  // A viewport number is a whole number from lo to 9999; where a property is set or read 0 stands for the layer itself.
  static bool ViewportId(const std::string& what, const std::string& text, int lo, int& id, std::string& msg) {
    const ms::Spec sp = WholeRange(what.c_str(), lo, 9999);
    std::string canon;
    if (!ms::Canonical(sp, text, canon, msg)) return false;
    id = std::atoi(canon.c_str());
    return true;
  }

  bool Locate(const std::string& vp_text, const std::string& layer, const ms::Spec& sp, int& vp, std::string& lname, std::string& msg) const {
    std::string m2;
    if (!ViewportId(sp.key.c_str(), vp_text, 0, vp, m2)) { msg = sp.key + ": bad viewport number: " + m2; return false; }
    if (vp != 0 && !s_.viewports.count(vp)) { msg = sp.key + ": viewport " + std::to_string(vp) + " does not exist"; return false; }
    if (!FindLayer(s_, ms::TrimBlanks(layer), lname)) { msg = sp.key + ": layer " + ms::TrimBlanks(layer) + " does not exist"; return false; }
    return true;
  }

  void Commit(const State& n) {
    if (n == s_) return;
    undo_.push_back(s_);
    redo_.clear();
    s_ = n;
  }

  void Reset() {
    s_ = State();
    for (const ms::Spec& sp : OverrideSpecs()) s_.layers["0"][sp.key.substr(6)] = sp.def;
    undo_.clear();
    redo_.clear();
  }

  State s_;
  std::vector<State> undo_, redo_;
};

// ---------------------------------------------------------------------------------------------------------------- the list of layouts
class LayoutList {
 public:
  LayoutList() { Reset(); }

  size_t Count() const { return s_.names.size(); }
  const std::vector<std::string>& Names() const { return s_.names; }
  const std::string& Current() const { return s_.names[s_.current]; }

  // Appends a layout; the name follows CheckName, differs from every other name in capitals or small letters, and is not Model.
  bool Add(const std::string& name, std::string& msg) {
    std::string canon;
    if (!NameFree("layout", name, "", canon, msg)) return false;
    State n = s_;
    n.names.push_back(canon);
    Commit(n);
    return true;
  }

  bool Rename(const std::string& name, const std::string& to, std::string& msg) {
    size_t at = 0;
    if (!IndexOf(name, at)) { msg = "layout: " + ms::TrimBlanks(name) + " does not exist"; return false; }
    if (at == 0) { msg = "layout: Model cannot be renamed"; return false; }
    std::string canon;
    if (!NameFree("layout", to, s_.names[at], canon, msg)) return false;
    State n = s_;
    n.names[at] = canon;
    Commit(n);
    return true;
  }

  // Removing the current layout makes Model current.
  bool Remove(const std::string& name, std::string& msg) {
    size_t at = 0;
    if (!IndexOf(name, at)) { msg = "layout: " + ms::TrimBlanks(name) + " does not exist"; return false; }
    if (at == 0) { msg = "layout: Model cannot be removed"; return false; }
    State n = s_;
    n.names.erase(n.names.begin() + static_cast<std::ptrdiff_t>(at));
    if (n.current == at) n.current = 0;
    else if (n.current > at) --n.current;
    Commit(n);
    return true;
  }

  // Puts the layout at a position of 1 to Count()-1; the layouts between move by one place; Model stays first.
  bool Move(const std::string& name, const std::string& pos_text, std::string& msg) {
    size_t at = 0;
    if (!IndexOf(name, at)) { msg = "layout: " + ms::TrimBlanks(name) + " does not exist"; return false; }
    if (at == 0) { msg = "layout: Model cannot be moved"; return false; }
    const ms::Spec sp = WholeRange("layout.position", 1, static_cast<int>(s_.names.size()) - 1);
    std::string canon;
    if (!ms::Canonical(sp, pos_text, canon, msg)) return false;
    const size_t to = static_cast<size_t>(std::atoi(canon.c_str()));
    State n = s_;
    const std::string moved = n.names[at];
    n.names.erase(n.names.begin() + static_cast<std::ptrdiff_t>(at));
    n.names.insert(n.names.begin() + static_cast<std::ptrdiff_t>(to), moved);
    // the layouts between the old and the new place shift by one place; the moved one is at its new place
    size_t c = n.current;
    if (c == at) c = to;
    else if (at < to && c > at && c <= to) --c;
    else if (at > to && c >= to && c < at) ++c;
    n.current = c;
    Commit(n);
    return true;
  }

  // Makes a layout current; the name is matched without regard to letter case and kept as spelled in the list.
  bool SetCurrent(const std::string& name, std::string& msg) {
    size_t at = 0;
    if (!IndexOf(name, at)) { msg = "layout.current_tab: " + ms::TrimBlanks(name) + " does not exist"; return false; }
    State n = s_;
    n.current = at;
    Commit(n);
    return true;
  }

  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(s_);
    s_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(s_);
    s_ = redo_.back();
    redo_.pop_back();
    return true;
  }
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }

  // One "layout=name" line per layout in order, then "current=name".
  std::string Save() const {
    std::string out;
    for (const std::string& n : s_.names) out += "layout=" + n + "\n";
    return out + "current=" + s_.names[s_.current] + "\n";
  }

  int Load(const std::string& text) {
    Reset();
    int bad = 0;
    bool seen_model = false;
    for (const std::string& raw : TextLines(text)) {
      const std::string line = ms::TrimBlanks(raw);
      if (line.empty() || line[0] == '#') continue;
      const size_t eq = line.find('=');
      const std::string key = eq == std::string::npos ? "" : ms::TrimBlanks(line.substr(0, eq));
      const std::string val = eq == std::string::npos ? "" : line.substr(eq + 1);
      std::string msg;
      bool ok = false;
      if (key == "layout") {
        if (!seen_model && Lc(ms::TrimBlanks(val)) == "model") { seen_model = true; ok = true; }
        else if (seen_model) ok = Add(val, msg);
      } else if (key == "current") {
        ok = SetCurrent(val, msg);
      }
      if (!ok) ++bad;
    }
    undo_.clear();
    redo_.clear();
    return bad;
  }

 private:
  struct State {
    std::vector<std::string> names;
    size_t current = 0;
    bool operator==(const State& o) const { return names == o.names && current == o.current; }
  };

  bool IndexOf(const std::string& name, size_t& at) const {
    const std::string k = Lc(ms::TrimBlanks(name));
    for (size_t i = 0; i < s_.names.size(); ++i) {
      if (Lc(s_.names[i]) == k) { at = i; return true; }
    }
    return false;
  }

  bool NameFree(const std::string& what, const std::string& name, const std::string& own, std::string& canon, std::string& msg) const {
    if (!CheckName(what, name, canon, msg)) return false;
    if (Lc(canon) == "model") { msg = what + ": the name Model is kept for the first layout"; return false; }
    for (const std::string& n : s_.names)
      if (Lc(n) == Lc(canon) && n != own) { msg = what + ": the name " + canon + " is already used"; return false; }
    return true;
  }

  void Commit(const State& n) {
    if (n == s_) return;
    undo_.push_back(s_);
    redo_.clear();
    s_ = n;
  }

  void Reset() {
    s_ = State();
    s_.names.push_back("Model");
  }

  State s_;
  std::vector<State> undo_, redo_;
};

// ---------------------------------------------------------------------------------------------------------------- viewports on the sheet
// A scale text is two positive decimal numbers A:B (A sheet units for B model units) or one positive decimal number A (A for 1); each number is
// above 0 and at most 1000000. The canonical text is the two numbers in ten significant digits joined by a colon.
inline bool CanonScale(const std::string& raw, std::string& canon, double& scale, std::string& msg) {
  const std::string t = ms::TrimBlanks(raw);
  const size_t colon = t.find(':');
  const ms::Spec sp = RealRange("viewport.scale", 0, 1000000, true);
  std::string a, b;
  if (colon == std::string::npos) {
    if (!ms::Canonical(sp, t, a, msg)) return false;
    b = "1";
  } else {
    if (!ms::Canonical(sp, t.substr(0, colon), a, msg) || !ms::Canonical(sp, t.substr(colon + 1), b, msg)) return false;
  }
  canon = a + ":" + b;
  scale = std::strtod(a.c_str(), nullptr) / std::strtod(b.c_str(), nullptr);
  return true;
}

inline ms::Spec CenterSpec() { return RealRange("viewport.center", -1000000, 1000000, false); }
inline ms::Spec SizeSpec() { return RealRange("viewport.size", 0, 1000000, true); }
inline ms::Spec ViewSpec() { return RealRange("viewport.view", -1000000, 1000000, false); }
inline ms::Spec IdSpec() { return WholeRange("viewport", 1, 1000000); }

struct PaperViewport {
  int id = 0;
  std::string cx, cy, w, h;  // canonical decimal texts: centre and size on the sheet
  std::string scale = "1:1";
  std::string mx = "0", my = "0";  // the model point shown at the centre
  bool locked = false;
  bool operator==(const PaperViewport& o) const {
    return id == o.id && cx == o.cx && cy == o.cy && w == o.w && h == o.h && scale == o.scale && mx == o.mx && my == o.my && locked == o.locked;
  }
};

class PaperViewportSet {
 public:
  PaperViewportSet() { Reset(); }

  size_t Count() const { return s_.items.size(); }
  std::vector<int> Ids() const {
    std::vector<int> out;
    for (const PaperViewport& v : s_.items) out.push_back(v.id);
    return out;
  }
  const PaperViewport* Find(int id) const {
    for (const PaperViewport& v : s_.items)
      if (v.id == id) return &v;
    return nullptr;
  }

  // One viewport by its number text (a whole number from 1 up).
  bool Get(const std::string& id_text, PaperViewport& out, std::string& msg) const {
    size_t at = 0;
    if (!IndexOf(id_text, at, msg)) return false;
    out = s_.items[at];
    return true;
  }

  // Adds a viewport with a centre and a size on the sheet (width and height above 0, at most 1000000; centre within 1000000); it gets the next
  // number (1, 2, ...), shows the model origin at scale 1:1 and is not locked.
  bool Add(const std::string& cx, const std::string& cy, const std::string& w, const std::string& h, int& id, std::string& msg) {
    PaperViewport v;
    const ms::Spec pos = CenterSpec();
    const ms::Spec size = SizeSpec();
    if (!ms::Canonical(pos, cx, v.cx, msg) || !ms::Canonical(pos, cy, v.cy, msg) || !ms::Canonical(size, w, v.w, msg) || !ms::Canonical(size, h, v.h, msg)) return false;
    State n = s_;
    v.id = ++n.next_id;
    n.items.push_back(v);
    id = v.id;
    Commit(n);
    return true;
  }

  bool Remove(const std::string& id_text, std::string& msg) {
    size_t at = 0;
    if (!IndexOf(id_text, at, msg)) return false;
    State n = s_;
    n.items.erase(n.items.begin() + static_cast<std::ptrdiff_t>(at));
    Commit(n);
    return true;
  }

  bool SetScale(const std::string& id_text, const std::string& text, std::string& msg) {
    size_t at = 0;
    if (!IndexOf(id_text, at, msg)) return false;
    if (s_.items[at].locked) { msg = "viewport.scale: the viewport is locked"; return false; }
    std::string canon;
    double unused = 0;
    if (!CanonScale(text, canon, unused, msg)) return false;
    State n = s_;
    n.items[at].scale = canon;
    Commit(n);
    return true;
  }

  // Shows the model point (x, y) at the centre of the viewport.
  bool SetView(const std::string& id_text, const std::string& x, const std::string& y, std::string& msg) {
    size_t at = 0;
    if (!IndexOf(id_text, at, msg)) return false;
    if (s_.items[at].locked) { msg = "viewport.view: the viewport is locked"; return false; }
    const ms::Spec sp = ViewSpec();
    std::string cx, cy;
    if (!ms::Canonical(sp, x, cx, msg) || !ms::Canonical(sp, y, cy, msg)) return false;
    State n = s_;
    n.items[at].mx = cx;
    n.items[at].my = cy;
    Commit(n);
    return true;
  }

  bool SetLocked(const std::string& id_text, bool locked, std::string& msg) {
    size_t at = 0;
    if (!IndexOf(id_text, at, msg)) return false;
    State n = s_;
    n.items[at].locked = locked;
    Commit(n);
    return true;
  }

  // Sheet point of a model point: centre + (model point - viewed model point) * scale.
  bool ToSheet(const std::string& id_text, double x, double y, double& px, double& py, std::string& msg) const {
    size_t at = 0;
    if (!IndexOf(id_text, at, msg)) return false;
    const PaperViewport& v = s_.items[at];
    std::string canon;
    double k = 0;
    CanonScale(v.scale, canon, k, msg);
    px = std::strtod(v.cx.c_str(), nullptr) + (x - std::strtod(v.mx.c_str(), nullptr)) * k;
    py = std::strtod(v.cy.c_str(), nullptr) + (y - std::strtod(v.my.c_str(), nullptr)) * k;
    return true;
  }

  // Whether a sheet point lies in the viewport, its edges included.
  bool Contains(const std::string& id_text, double px, double py, bool& inside, std::string& msg) const {
    size_t at = 0;
    if (!IndexOf(id_text, at, msg)) return false;
    const PaperViewport& v = s_.items[at];
    const double hw = std::strtod(v.w.c_str(), nullptr) / 2, hh = std::strtod(v.h.c_str(), nullptr) / 2;
    const double cx = std::strtod(v.cx.c_str(), nullptr), cy = std::strtod(v.cy.c_str(), nullptr);
    inside = px >= cx - hw && px <= cx + hw && py >= cy - hh && py <= cy + hh;
    return true;
  }

  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(s_);
    s_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(s_);
    s_ = redo_.back();
    redo_.pop_back();
    return true;
  }
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }

  // "next N" then one "P" line per viewport: number, centre x, y, width, height, scale, viewed x, y, locked (0 or 1); fields separated by a tab.
  std::string Save() const {
    std::string out = "next\t" + std::to_string(s_.next_id) + "\n";
    for (const PaperViewport& v : s_.items)
      out += "P\t" + std::to_string(v.id) + "\t" + v.cx + "\t" + v.cy + "\t" + v.w + "\t" + v.h + "\t" + v.scale + "\t" + v.mx + "\t" + v.my + "\t" + (v.locked ? "1" : "0") + "\n";
    return out;
  }

  int Load(const std::string& text) {
    Reset();
    int bad = 0;
    for (const std::string& line : TextLines(text)) {
      const std::vector<std::string> f = SplitOn(line, '\t');
      bool ok = false;
      std::string msg;
      if (f[0] == "next" && f.size() == 2) {
        const ms::Spec sp = WholeRange("next", 0, 1000000);
        std::string canon;
        ok = ms::Canonical(sp, f[1], canon, msg) && canon == f[1];
        if (ok) s_.next_id = std::atoi(canon.c_str());
      } else if (f[0] == "P" && f.size() == 10) {
        PaperViewport v;
        const ms::Spec pos = CenterSpec();
        const ms::Spec size = SizeSpec();
        const ms::Spec view = ViewSpec();
        const ms::Spec idsp = IdSpec();
        double k = 0;
        std::string idc, sc;
        ok = ms::Canonical(idsp, f[1], idc, msg) && ms::Canonical(pos, f[2], v.cx, msg) && ms::Canonical(pos, f[3], v.cy, msg) && ms::Canonical(size, f[4], v.w, msg) &&
             ms::Canonical(size, f[5], v.h, msg) && CanonScale(f[6], v.scale, k, msg) && ms::Canonical(view, f[7], v.mx, msg) && ms::Canonical(view, f[8], v.my, msg) &&
             (f[9] == "0" || f[9] == "1");
        if (ok) {
          v.id = std::atoi(idc.c_str());
          v.locked = f[9] == "1";
          ok = Find(v.id) == nullptr && v.id <= s_.next_id;
        }
        if (ok) s_.items.push_back(v);
      }
      if (!ok) ++bad;
    }
    return bad;
  }

 private:
  struct State {
    std::vector<PaperViewport> items;
    int next_id = 0;
    bool operator==(const State& o) const { return items == o.items && next_id == o.next_id; }
  };

  bool IndexOf(const std::string& id_text, size_t& at, std::string& msg) const {
    std::string canon;
    if (!ms::Canonical(IdSpec(), id_text, canon, msg)) return false;
    const int id = std::atoi(canon.c_str());
    for (size_t i = 0; i < s_.items.size(); ++i) {
      if (s_.items[i].id == id) { at = i; return true; }
    }
    msg = "viewport: number " + canon + " does not exist";
    return false;
  }

  void Commit(const State& n) {
    if (n == s_) return;
    undo_.push_back(s_);
    redo_.clear();
    s_ = n;
  }

  void Reset() {
    s_ = State();
    undo_.clear();
    redo_.clear();
  }

  State s_;
  std::vector<State> undo_, redo_;
};

}  // namespace dino8::kernel::plotlayoutcensuseightysix
