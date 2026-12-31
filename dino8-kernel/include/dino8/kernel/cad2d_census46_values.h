// Declared drafting settings of the 2D drafting kernel (header only, namespace dino8::kernel::cad2d_census46).
// A settings table holds named values, each declared with a kind (whole number in a range, real number in a range, one choice out of a list, or
// printable text of a bounded length) and a default. A value is accepted only when it is valid for its declaration and is then stored in one
// canonical text; anything else is refused with a message that names the setting and what was expected, and the table is left untouched. A table
// can be saved to text and loaded again (a backslash inside a value is written as two backslashes), and every change (one value, a batch, a
// reset, a load) is one undo step that can be redone. The registries at the end are Dino 8's own declarations of the display, visual style,
// mesh conversion, dimension style, interface and name settings of the drafting application. Plain C++17; nothing here reads a file or a clock.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::cad2d_census46 {

enum class Kind { Count, Real, Choice, Text };

struct Spec {
  std::string name;
  Kind kind = Kind::Count;
  double lo = 0, hi = 0;             // Count and Real: inclusive range; Text: shortest and longest length
  std::vector<std::string> choices;  // Choice: the declared values
  std::string def;                   // the default, in canonical text
};

struct Result {
  bool ok = false;
  std::string message;  // refusal: names the setting and what was expected
  std::string value;    // accepted: the canonical text
};

inline std::string FormatReal(double v) {
  if (v == 0.0) v = 0.0;  // no negative zero
  char buf[40];
  std::snprintf(buf, sizeof buf, "%.9g", v);
  return buf;
}

inline Spec FlagSpec(const std::string& name, long def) { return {name, Kind::Count, 0, 1, {}, std::to_string(def)}; }
inline Spec CountSpec(const std::string& name, long lo, long hi, long def) {
  return {name, Kind::Count, static_cast<double>(lo), static_cast<double>(hi), {}, std::to_string(def)};
}
inline Spec RealSpec(const std::string& name, double lo, double hi, double def) { return {name, Kind::Real, lo, hi, {}, FormatReal(def)}; }
inline Spec ChoiceSpec(const std::string& name, const std::vector<std::string>& choices, const std::string& def) {
  Spec s;
  s.name = name;
  s.kind = Kind::Choice;
  s.choices = choices;
  s.def = def;
  return s;
}
inline Spec TextSpec(const std::string& name, long shortest, long longest, const std::string& def) {
  return {name, Kind::Text, static_cast<double>(shortest), static_cast<double>(longest), {}, def};
}

inline bool ParseWhole(const std::string& t, long* out) {
  const size_t first = (!t.empty() && t[0] == '-') ? 1 : 0;
  if (first >= t.size() || t.size() - first > 9) return false;
  for (size_t k = first; k < t.size(); ++k)
    if (t[k] < '0' || t[k] > '9') return false;
  *out = std::strtol(t.c_str(), nullptr, 10);
  return true;
}

inline bool ParseReal(const std::string& t, double* out) {
  if (t.empty()) return false;
  for (char c : t)
    if (!((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E')) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end != t.c_str() + t.size() || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

// Printable ASCII only (space to tilde).
inline bool PrintableText(const std::string& t) {
  for (char c : t) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 0x20 || u > 0x7E) return false;
  }
  return true;
}

// Checks one text against one declaration; on success `value` is the canonical text.
inline Result Normalise(const Spec& s, const std::string& text) {
  Result r;
  if (s.kind == Kind::Count) {
    long v = 0;
    if (ParseWhole(text, &v) && v >= s.lo && v <= s.hi) { r.ok = true; r.value = std::to_string(v); }
    else r.message = s.name + ": expected a whole number from " + FormatReal(s.lo) + " to " + FormatReal(s.hi);
  } else if (s.kind == Kind::Real) {
    double v = 0;
    if (ParseReal(text, &v) && v >= s.lo && v <= s.hi) { r.ok = true; r.value = FormatReal(v); }
    else r.message = s.name + ": expected a number from " + FormatReal(s.lo) + " to " + FormatReal(s.hi);
  } else if (s.kind == Kind::Text) {
    if (text.size() >= s.lo && text.size() <= s.hi && PrintableText(text)) { r.ok = true; r.value = text; }
    else r.message = s.name + ": expected printable text of " + FormatReal(s.lo) + " to " + FormatReal(s.hi) + " characters";
  } else {
    if (std::find(s.choices.begin(), s.choices.end(), text) != s.choices.end()) { r.ok = true; r.value = text; }
    else {
      r.message = s.name + ": expected one of ";
      for (size_t i = 0; i < s.choices.size(); ++i) r.message += (i ? ", " : "") + s.choices[i];
    }
  }
  return r;
}

inline std::string EscapeLine(const std::string& v) {
  std::string out;
  for (char c : v) {
    if (c == '\\') out += "\\\\";
    else out += c;
  }
  return out;
}

// The inverse of EscapeLine; false for a backslash that is not followed by a backslash.
inline bool UnescapeLine(const std::string& v, std::string* out) {
  std::string res;
  for (size_t k = 0; k < v.size(); ++k) {
    if (v[k] != '\\') { res += v[k]; continue; }
    if (k + 1 >= v.size() || v[k + 1] != '\\') return false;
    res += '\\';
    ++k;
  }
  *out = res;
  return true;
}

class Table {
 public:
  explicit Table(const std::vector<Spec>& specs) : specs_(specs) {
    for (const Spec& s : specs_) values_.push_back(s.def);
  }
  const std::vector<Spec>& Specs() const { return specs_; }
  // The stored text of a value; empty for a name that is not declared.
  std::string Get(const std::string& name) const {
    const size_t i = IndexOf(name);
    return i == specs_.size() ? std::string() : values_[i];
  }
  Result Set(const std::string& name, const std::string& text) { return SetMany({{name, text}}); }
  // All changes or none: the first refused one is reported and nothing is stored. One undo step (none when no value changes).
  Result SetMany(const std::vector<std::pair<std::string, std::string>>& changes) {
    std::vector<std::string> next = values_;
    for (const auto& c : changes) {
      const size_t i = IndexOf(c.first);
      if (i == specs_.size()) return Refuse("unknown setting: " + c.first);
      const Result r = Normalise(specs_[i], c.second);
      if (!r.ok) return r;
      next[i] = r.value;
    }
    Commit(next);
    Result ok;
    ok.ok = true;
    return ok;
  }
  void Reset() {
    std::vector<std::string> next;
    for (const Spec& s : specs_) next.push_back(s.def);
    Commit(next);
  }
  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(values_);
    values_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(values_);
    values_ = redo_.back();
    redo_.pop_back();
    return true;
  }
  // One line "name=value" per value, in declaration order, each ended by a newline.
  std::string Save() const {
    std::string out;
    for (size_t i = 0; i < specs_.size(); ++i) out += specs_[i].name + "=" + EscapeLine(values_[i]) + "\n";
    return out;
  }
  // Reads the text written by Save. A value that is not named takes its default. A refused line leaves the table untouched.
  Result Load(const std::string& text) {
    std::vector<std::string> next;
    for (const Spec& s : specs_) next.push_back(s.def);
    std::vector<bool> seen(specs_.size(), false);
    size_t pos = 0;
    int line_no = 0;
    while (pos < text.size()) {
      size_t end = text.find('\n', pos);
      if (end == std::string::npos) end = text.size();
      const std::string line = text.substr(pos, end - pos);
      pos = end + 1;
      ++line_no;
      const std::string where = "line " + std::to_string(line_no) + ": ";
      const size_t eq = line.find('=');
      if (eq == std::string::npos) return Refuse(where + "expected name=value");
      const size_t i = IndexOf(line.substr(0, eq));
      if (i == specs_.size()) return Refuse(where + "unknown setting: " + line.substr(0, eq));
      if (seen[i]) return Refuse(where + "repeated setting: " + line.substr(0, eq));
      seen[i] = true;
      std::string raw;
      if (!UnescapeLine(line.substr(eq + 1), &raw)) return Refuse(where + specs_[i].name + ": bad escape");
      const Result r = Normalise(specs_[i], raw);
      if (!r.ok) return Refuse(where + r.message);
      next[i] = r.value;
    }
    Commit(next);
    Result ok;
    ok.ok = true;
    return ok;
  }

 private:
  size_t IndexOf(const std::string& name) const {
    size_t i = 0;
    while (i < specs_.size() && specs_[i].name != name) ++i;
    return i;
  }
  static Result Refuse(const std::string& message) {
    Result r;
    r.message = message;
    return r;
  }
  void Commit(const std::vector<std::string>& next) {
    if (next == values_) return;
    undo_.push_back(values_);
    redo_.clear();
    values_ = next;
  }
  std::vector<Spec> specs_;
  std::vector<std::string> values_;
  std::vector<std::vector<std::string>> undo_, redo_;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Dino 8's own declarations (names, kinds, ranges, choices and defaults are written for Dino 8).
inline std::vector<Spec> ViewSettings() {
  std::vector<Spec> v;
  v.push_back(FlagSpec("NAVBARDISPLAY", 1));
  v.push_back(CountSpec("NAVVCUBEDISPLAY", 0, 3, 3));
  v.push_back(CountSpec("NAVVCUBEOPACITY", 0, 100, 50));
  v.push_back(CountSpec("NAVSWHEELOPACITYBIG", 0, 100, 50));
  v.push_back(CountSpec("NAVSWHEELOPACITYMINI", 0, 100, 50));
  v.push_back(CountSpec("VTDURATION", 0, 5000, 750));
  v.push_back(CountSpec("VTFPS", 1, 30, 7));
  v.push_back(CountSpec("VTENABLE", 0, 7, 3));
  v.push_back(CountSpec("ZOOMFACTOR", 3, 100, 60));
  v.push_back(RealSpec("GLOBALOPACITY", 0, 100, 100));
  v.push_back(FlagSpec("WORLDVIEW", 1));
  v.push_back(FlagSpec("VPROTATEASSOC", 1));
  return v;
}

inline std::vector<Spec> VisualStyleSettings() {
  std::vector<Spec> v;
  v.push_back(CountSpec("VSEDGEJITTER", 1, 3, 2));
  v.push_back(CountSpec("VSEDGELEX", 1, 100, 6));
  v.push_back(CountSpec("VSEDGESMOOTH", 0, 180, 60));
  v.push_back(CountSpec("VSHALOGAP", 0, 100, 0));
  v.push_back(CountSpec("VSSILHWIDTH", 0, 25, 5));
  v.push_back(RealSpec("VSFACEOPACITY", -100, 100, 0));
  v.push_back(FlagSpec("VSISOONTOP", 0));
  v.push_back(ChoiceSpec("VSSHADOWS", {"off", "ground", "full"}, "off"));
  v.push_back(FlagSpec("VSSILHEDGES", 1));
  v.push_back(CountSpec("SHADEDGE", 0, 3, 3));
  v.push_back(CountSpec("SHADEDIF", 0, 100, 70));
  return v;
}

inline std::vector<Spec> MeshSettings() {
  std::vector<Spec> v;
  v.push_back(RealSpec("FACETERDEVNORMAL", 0, 180, 40));
  v.push_back(RealSpec("FACETERDEVSURFACE", 0, 1000, 0.001));
  v.push_back(RealSpec("FACETERGRIDRATIO", 0, 100, 0));
  v.push_back(RealSpec("FACETERMAXEDGELENGTH", 0, 1000000, 0));
  v.push_back(CountSpec("FACETERMAXGRID", 0, 4096, 4096));
  v.push_back(CountSpec("FACETERMINUGRID", 0, 1024, 0));
  v.push_back(CountSpec("FACETERMINVGRID", 0, 1024, 0));
  v.push_back(ChoiceSpec("FACETERMESHTYPE", {"mesh", "legacy"}, "mesh"));
  v.push_back(CountSpec("SMOOTHMESHGRID", 0, 4, 3));
  v.push_back(CountSpec("SMOOTHMESHMAXFACE", 1, 10000000, 1000000));
  v.push_back(RealSpec("LOFTANG1", 0, 360, 90));
  v.push_back(RealSpec("LOFTANG2", 0, 360, 90));
  return v;
}

inline std::vector<Spec> DimensionSettings() {
  std::vector<Spec> v;
  v.push_back(CountSpec("DIMALTTZ", 0, 15, 0));
  v.push_back(CountSpec("DIMARCSYM", 0, 2, 0));
  v.push_back(TextSpec("DIMBLK1", 0, 31, ""));
  v.push_back(TextSpec("DIMBLK2", 0, 31, ""));
  v.push_back(RealSpec("DIMDLE", 0, 1000, 0));
  v.push_back(TextSpec("DIMLDRBLK", 0, 31, ""));
  v.push_back(CountSpec("DIMLWD", -3, 211, -2));
  v.push_back(CountSpec("DIMLWE", -3, 211, -2));
  v.push_back(FlagSpec("DIMSAH", 0));
  v.push_back(FlagSpec("DIMUPT", 0));
  return v;
}

inline std::vector<Spec> InterfaceSettings() {
  std::vector<Spec> v;
  v.push_back(CountSpec("SHORTCUTMENUDURATION", 0, 10000, 250));
  v.push_back(FlagSpec("TRAYICONS", 1));
  v.push_back(FlagSpec("TRAYNOTIFY", 1));
  v.push_back(CountSpec("TRAYTIMEOUT", 0, 10, 0));
  v.push_back(FlagSpec("TOOLTIPMERGE", 0));
  v.push_back(FlagSpec("TEMPOVERRIDES", 1));
  v.push_back(CountSpec("FILETABPREVIEW", 0, 2, 1));
  v.push_back(FlagSpec("FILETABTHUMBHOVER", 1));
  v.push_back(CountSpec("DTEXTED", 0, 2, 2));
  v.push_back(ChoiceSpec("DYNPIFORMAT", {"polar", "cartesian"}, "polar"));
  v.push_back(ChoiceSpec("DYNPIVIS", {"never", "during", "always"}, "during"));
  return v;
}

inline std::vector<Spec> NameSettings() {
  std::vector<Spec> v;
  v.push_back(TextSpec("INSNAME", 0, 255, ""));
  v.push_back(TextSpec("CMATERIAL", 1, 255, "ByLayer"));
  v.push_back(TextSpec("CPLOTSTYLE", 1, 255, "ByColor"));
  v.push_back(TextSpec("QNEWTEMPLATE", 0, 255, ""));
  return v;
}

}  // namespace dino8::kernel::cad2d_census46
