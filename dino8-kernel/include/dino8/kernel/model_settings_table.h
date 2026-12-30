#pragma once

// Typed model settings table (header only, namespace dino8::kernel::modelsettings).
// A setting has a key, a kind (switch, one of a fixed list of words, whole number, real number, colour, text), a default and the
// values it accepts. Model::Set takes the text a person types, checks it against the setting's declared rules, stores the canonical
// spelling, and refuses anything else with a message that names the setting and leaves the stored value as it was. Every change
// that alters a value is journaled so Undo and Redo walk it back and forth; Save writes one "key=value" line per setting in key
// order and Load reads such text back (counting the lines it could not apply).

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::modelsettings {

enum class Kind { Switch, Choice, Whole, Real, Colour, Text };

struct Spec {
  std::string key;
  Kind kind = Kind::Switch;
  std::string def;                  // canonical default text
  std::vector<std::string> words;   // Choice: the accepted words (lower case)
  double lo = 0, hi = 0;            // Whole and Real: bounds
  bool lo_excl = false;             // Real: lower bound is not itself accepted
  size_t max_len = 0;               // Text: longest value in bytes
  bool allow_empty = false;         // Text: an empty value is accepted
};

inline std::string TrimBlanks(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
  return s.substr(a, b - a);
}

inline std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

inline Spec MkSwitch(const char* key, bool def) {
  Spec s;
  s.key = key;
  s.kind = Kind::Switch;
  s.def = def ? "true" : "false";
  return s;
}

inline Spec MkChoice(const char* key, std::vector<std::string> words, const char* def) {
  Spec s;
  s.key = key;
  s.kind = Kind::Choice;
  s.words = std::move(words);
  s.def = def;
  return s;
}

inline Spec MkWhole(const char* key, int def, int lo, int hi) {
  Spec s;
  s.key = key;
  s.kind = Kind::Whole;
  s.def = std::to_string(def);
  s.lo = lo;
  s.hi = hi;
  return s;
}

inline std::string RealText(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.10g", v);
  return b;
}

inline Spec MkReal(const char* key, double def, double lo, double hi, bool lo_excl) {
  Spec s;
  s.key = key;
  s.kind = Kind::Real;
  s.def = RealText(def);
  s.lo = lo;
  s.hi = hi;
  s.lo_excl = lo_excl;
  return s;
}

inline Spec MkColour(const char* key, const char* def) {
  Spec s;
  s.key = key;
  s.kind = Kind::Colour;
  s.def = def;
  return s;
}

inline Spec MkText(const char* key, const char* def, size_t max_len, bool allow_empty) {
  Spec s;
  s.key = key;
  s.kind = Kind::Text;
  s.def = def;
  s.max_len = max_len;
  s.allow_empty = allow_empty;
  return s;
}

// The declared settings of the Entity Info, Model Info, Preferences and Styles groups taken up by this table.
inline std::vector<Spec> BuildRegistry() {
  return {
      MkText("entity.instance_name", "", 64, true),
      MkText("entity.definition_name", "Component", 64, false),
      MkReal("entity.radius", 1, 0, 1000000, true),
      MkWhole("entity.segments", 24, 3, 1000),
      MkSwitch("entity.hidden", false),
      MkSwitch("entity.locked", false),
      MkSwitch("entity.cast_shadows", true),
      MkSwitch("entity.receive_shadows", true),
      MkSwitch("entity.soft", false),
      MkSwitch("entity.smooth", false),
      MkSwitch("model.scene_transitions", true),
      MkText("model.dimension_font", "Sans", 64, false),
      MkText("model.description", "", 1024, true),
      MkReal("model.latitude", 0, -90, 90, false),
      MkText("model.country", "", 64, true),
      MkSwitch("model.sharp_texture_edges", false),
      MkText("model.screen_text_font", "Sans", 64, false),
      MkText("model.leader_text_font", "Sans", 64, false),
      MkChoice("model.leader_line_type", {"pushpin", "view_based"}, "view_based"),
      MkChoice("model.leader_end", {"none", "dot", "arrow"}, "dot"),
      MkSwitch("model.length_snapping", false),
      MkSwitch("model.unit_label", true),
      MkWhole("model.angle_precision", 1, 0, 5),
      MkSwitch("model.angle_snapping", true),
      MkSwitch("prefs.reverse_wheel", false),
      MkSwitch("prefs.click_drag_release", false),
      MkSwitch("prefs.crosshairs", true),
      MkSwitch("prefs.continue_line", false),
      MkWhole("prefs.autosave_minutes", 5, 1, 120),
      MkSwitch("prefs.check_on_open", true),
      MkSwitch("prefs.fix_on_open", false),
      MkSwitch("prefs.notify_updates", true),
      MkChoice("prefs.msaa", {"0", "2", "4", "8"}, "4"),
      MkSwitch("prefs.fast_feedback", false),
      MkSwitch("prefs.hardware_accel", true),
      MkSwitch("prefs.large_buttons", false),
      MkText("style.name", "Style", 64, false),
      MkText("style.description", "", 1024, true),
      MkChoice("style.edge_color_mode", {"all_same", "by_material", "by_axis"}, "by_material"),
      MkColour("style.front_color", "#D2D2D2"),
      MkSwitch("style.transparency", true),
      MkReal("style.ground_opacity", 0.2, 0, 1, false),
      MkSwitch("style.ground_from_below", false),
      MkChoice("style.watermark_placement", {"background", "overlay"}, "overlay"),
      MkReal("style.watermark_blend", 0.5, 0, 1, false),
      MkSwitch("style.watermark_mask", false),
      MkSwitch("style.watermark_lock_aspect", true),
      MkSwitch("style.watermark_tile", false),
      MkColour("style.selected_color", "#0000FF"),
      MkColour("style.locked_color", "#FF0000"),
      MkColour("style.guide_color", "#00FF00"),
      MkColour("style.section_inactive_color", "#808080"),
      MkColour("style.section_active_color", "#FFFF00"),
      MkColour("style.section_fill_color", "#C8C8C8"),
      MkWhole("style.section_line_width", 2, 1, 10),
      MkColour("style.hidden_geometry_color", "#404040"),
      MkWhole("style.section_cut_width", 3, 1, 20),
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

inline bool AllDigits(const std::string& s, size_t from) {
  if (from >= s.size()) return false;
  for (size_t i = from; i < s.size(); ++i)
    if (s[i] < '0' || s[i] > '9') return false;
  return true;
}

// Checks the text against the setting's rules. On success canon holds the canonical spelling; on refusal msg holds the reason.
inline bool Canonical(const Spec& sp, const std::string& raw, std::string& canon, std::string& msg) {
  const std::string t = TrimBlanks(raw);
  switch (sp.kind) {
    case Kind::Switch: {
      const std::string w = Lower(t);
      if (w == "true" || w == "1" || w == "on") { canon = "true"; return true; }
      if (w == "false" || w == "0" || w == "off") { canon = "false"; return true; }
      msg = sp.key + ": expected true, false, 1, 0, on or off";
      return false;
    }
    case Kind::Choice: {
      const std::string w = Lower(t);
      for (const std::string& x : sp.words)
        if (x == w) { canon = x; return true; }
      msg = sp.key + ": not one of the declared words";
      return false;
    }
    case Kind::Whole: {
      const size_t from = (!t.empty() && (t[0] == '+' || t[0] == '-')) ? 1 : 0;
      if (!AllDigits(t, from)) { msg = sp.key + ": expected a whole number"; return false; }
      // accumulate the digits; a magnitude above both bounds is refused at once, so the sum cannot overflow
      const long long lim = static_cast<long long>(std::max(std::fabs(sp.lo), std::fabs(sp.hi)));
      long long v = 0;
      for (size_t i = from; i < t.size(); ++i) {
        v = v * 10 + (t[i] - '0');
        if (v > lim) { msg = sp.key + ": outside the allowed range"; return false; }
      }
      if (t[0] == '-') v = -v;
      if (v < sp.lo || v > sp.hi) { msg = sp.key + ": outside the allowed range"; return false; }
      canon = std::to_string(v);
      return true;
    }
    case Kind::Real: {
      size_t i = 0;
      if (i < t.size() && (t[i] == '+' || t[i] == '-')) ++i;
      size_t digits = 0, dots = 0;
      while (i < t.size() && ((t[i] >= '0' && t[i] <= '9') || t[i] == '.')) {
        if (t[i] == '.') ++dots; else ++digits;
        ++i;
      }
      if (digits == 0 || dots > 1) { msg = sp.key + ": expected a decimal number"; return false; }
      if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        ++i;
        if (i < t.size() && (t[i] == '+' || t[i] == '-')) ++i;
        if (!AllDigits(t, i)) { msg = sp.key + ": expected a decimal number"; return false; }
        i = t.size();
      }
      if (i != t.size()) { msg = sp.key + ": expected a decimal number"; return false; }
      const double v = std::strtod(t.c_str(), nullptr);
      if (!std::isfinite(v)) { msg = sp.key + ": expected a finite number"; return false; }
      if (v < sp.lo || (sp.lo_excl && v == sp.lo) || v > sp.hi) { msg = sp.key + ": outside the allowed range"; return false; }
      canon = RealText(v == 0 ? 0.0 : v);  // no negative zero
      return true;
    }
    case Kind::Colour: {
      std::string h = t;
      if (!h.empty() && h[0] == '#') h = h.substr(1);
      if (h.size() != 6) { msg = sp.key + ": expected six hexadecimal digits"; return false; }
      for (char& c : h) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) { msg = sp.key + ": expected six hexadecimal digits"; return false; }
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
      }
      canon = "#" + h;
      return true;
    }
    case Kind::Text: {
      for (char c : t)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) { msg = sp.key + ": control characters are not allowed"; return false; }
      if (t.empty() && !sp.allow_empty) { msg = sp.key + ": must not be empty"; return false; }
      if (t.size() > sp.max_len) { msg = sp.key + ": too long"; return false; }
      canon = t;
      return true;
    }
  }
  return false;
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

}  // namespace dino8::kernel::modelsettings
