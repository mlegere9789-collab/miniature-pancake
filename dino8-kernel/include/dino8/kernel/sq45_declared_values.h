// Declared values tables (header only, namespace dino8::kernel::declared_values): a table holds named values, each declared with a kind (on/off flag,
// whole number in a range, real number in a range, one choice out of a list, printable text of a bounded length, web address, or calendar date) and a
// default. A value is accepted only when it is valid for its declaration and is then stored in one canonical text; anything else is refused with a
// message that names the value and what was expected, and the table is left untouched. A table can be saved to text and loaded again (a line break
// inside a text value is written as backslash n, a backslash as two backslashes), and every change (one value, a batch, a reset, a load) is one undo
// step that can be redone. The registries at the end are Dino 8's own declarations of the parameter types, project information fields, level
// parameters, type parameters, room parameters and reference plane properties of a building model. Plain C++17; nothing here reads a file or a clock.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::declared_values {

enum class Kind { Flag, Count, Real, Choice, Text, Url, Date };

struct Spec {
  std::string name;
  Kind kind = Kind::Flag;
  double lo = 0, hi = 0;             // Count and Real: inclusive range; Text: shortest and longest length; Url: lo unused, hi the longest length
  std::vector<std::string> choices;  // Choice: the declared values
  std::string def;                   // the default, in canonical text
  bool multiline = false;            // Text: a line break is allowed inside the value
};

struct Result {
  bool ok = false;
  std::string message;  // refusal: names the value and what was expected
  std::string value;    // accepted: the canonical text
};

inline std::string FormatReal(double v) {
  if (v == 0.0) v = 0.0;  // no negative zero
  char buf[40];
  std::snprintf(buf, sizeof buf, "%.9g", v);
  return buf;
}

inline Spec FlagSpec(const std::string& name, bool on) { return {name, Kind::Flag, 0, 0, {}, on ? "on" : "off", false}; }
inline Spec CountSpec(const std::string& name, long lo, long hi, long def) {
  return {name, Kind::Count, static_cast<double>(lo), static_cast<double>(hi), {}, std::to_string(def), false};
}
inline Spec RealSpec(const std::string& name, double lo, double hi, double def) { return {name, Kind::Real, lo, hi, {}, FormatReal(def), false}; }
inline Spec ChoiceSpec(const std::string& name, const std::vector<std::string>& choices, const std::string& def) {
  return {name, Kind::Choice, 0, 0, choices, def, false};
}
inline Spec TextSpec(const std::string& name, long shortest, long longest, const std::string& def, bool multiline) {
  return {name, Kind::Text, static_cast<double>(shortest), static_cast<double>(longest), {}, def, multiline};
}
inline Spec UrlSpec(const std::string& name, long longest) { return {name, Kind::Url, 0, static_cast<double>(longest), {}, "", false}; }
inline Spec DateSpec(const std::string& name) { return {name, Kind::Date, 0, 0, {}, "", false}; }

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

// Printable ASCII (space to tilde); a line break too when `multiline`.
inline bool PrintableText(const std::string& t, bool multiline) {
  for (char c : t) {
    const unsigned char u = static_cast<unsigned char>(c);
    if ((u >= 0x20 && u <= 0x7E) || (multiline && u == '\n')) continue;
    return false;
  }
  return true;
}

// A web address: http:// or https:// followed by at least one visible ASCII character, no space, at most `longest` characters in all.
inline bool WebAddress(const std::string& t, size_t longest) {
  if (t.size() > longest) return false;
  size_t head = 0;
  if (t.compare(0, 7, "http://") == 0) head = 7;
  else if (t.compare(0, 8, "https://") == 0) head = 8;
  if (head == 0 || t.size() == head) return false;
  for (size_t k = head; k < t.size(); ++k) {
    const unsigned char u = static_cast<unsigned char>(t[k]);
    if (u <= 0x20 || u >= 0x7F) return false;
  }
  return true;
}

// A calendar date written YYYY-MM-DD in the Gregorian calendar, years 1900 to 2100.
inline bool CalendarDate(const std::string& t) {
  if (t.size() != 10 || t[4] != '-' || t[7] != '-') return false;
  for (size_t k = 0; k < t.size(); ++k)
    if (k != 4 && k != 7 && (t[k] < '0' || t[k] > '9')) return false;
  const int year = std::atoi(t.substr(0, 4).c_str());
  const int month = std::atoi(t.substr(5, 2).c_str());
  const int day = std::atoi(t.substr(8, 2).c_str());
  if (year < 1900 || year > 2100 || month < 1 || month > 12) return false;
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  int last = 31;
  if (month == 4 || month == 6 || month == 9 || month == 11) last = 30;
  else if (month == 2) last = leap ? 29 : 28;
  return day >= 1 && day <= last;
}

// Checks one text against one declaration; on success `value` is the canonical text.
inline Result Normalise(const Spec& s, const std::string& text) {
  Result r;
  if (s.kind == Kind::Flag) {
    if (text == "on" || text == "off") { r.ok = true; r.value = text; }
    else r.message = s.name + ": expected on or off";
  } else if (s.kind == Kind::Count) {
    long v = 0;
    if (ParseWhole(text, &v) && v >= s.lo && v <= s.hi) { r.ok = true; r.value = std::to_string(v); }
    else r.message = s.name + ": expected a whole number from " + FormatReal(s.lo) + " to " + FormatReal(s.hi);
  } else if (s.kind == Kind::Real) {
    double v = 0;
    if (ParseReal(text, &v) && v >= s.lo && v <= s.hi) { r.ok = true; r.value = FormatReal(v); }
    else r.message = s.name + ": expected a number from " + FormatReal(s.lo) + " to " + FormatReal(s.hi);
  } else if (s.kind == Kind::Text) {
    if (text.size() >= s.lo && text.size() <= s.hi && PrintableText(text, s.multiline)) { r.ok = true; r.value = text; }
    else r.message = s.name + ": expected printable text of " + FormatReal(s.lo) + " to " + FormatReal(s.hi) + " characters" + (s.multiline ? " (line breaks allowed)" : "");
  } else if (s.kind == Kind::Url) {
    if (text.empty() || WebAddress(text, static_cast<size_t>(s.hi))) { r.ok = true; r.value = text; }
    else r.message = s.name + ": expected nothing or an http:// or https:// address of at most " + FormatReal(s.hi) + " characters without spaces";
  } else if (s.kind == Kind::Date) {
    if (text.empty() || CalendarDate(text)) { r.ok = true; r.value = text; }
    else r.message = s.name + ": expected nothing or a date written YYYY-MM-DD from 1900 to 2100";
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
    else if (c == '\n') out += "\\n";
    else out += c;
  }
  return out;
}

// The inverse of EscapeLine; false for a backslash that is not followed by a backslash or n.
inline bool UnescapeLine(const std::string& v, std::string* out) {
  std::string res;
  for (size_t k = 0; k < v.size(); ++k) {
    if (v[k] != '\\') { res += v[k]; continue; }
    if (k + 1 >= v.size()) return false;
    ++k;
    if (v[k] == '\\') res += '\\';
    else if (v[k] == 'n') res += '\n';
    else return false;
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
      if (i == specs_.size()) return Refuse("unknown value: " + c.first);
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
      if (i == specs_.size()) return Refuse(where + "unknown value: " + line.substr(0, eq));
      if (seen[i]) return Refuse(where + "repeated value: " + line.substr(0, eq));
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
inline std::vector<Spec> ParameterTypeValues() {
  return {
      RealSpec("volume", 0, 1000000, 0),
      RealSpec("angle", -360, 360, 0),
      RealSpec("number", -1000000, 1000000, 0),
      CountSpec("integer", -1000000, 1000000, 0),
      ChoiceSpec("yes_no", {"no", "yes"}, "no"),
      TextSpec("text", 0, 255, "", false),
      ChoiceSpec("material", {"none", "concrete", "steel", "timber", "glass", "brick", "aluminium"}, "none"),
      UrlSpec("url", 255),
      ChoiceSpec("family_type", {"default_type", "small", "medium", "large"}, "default_type"),
      TextSpec("multiline_text", 0, 1000, "", true),
      RealSpec("currency", 0, 100000000, 0),
      RealSpec("slope", -100, 100, 0),
      RealSpec("electrical_power", 0, 1000000, 0),
      RealSpec("hvac_airflow", 0, 100000, 0),
      RealSpec("piping_flow", 0, 100000, 0),
      RealSpec("structural_force", -10000000, 10000000, 0),
      RealSpec("energy", 0, 100000000, 0),
  };
}

inline std::vector<Spec> ProjectInformationValues() {
  return {
      TextSpec("client_name", 0, 120, "", false),
      DateSpec("project_issue_date"),
      TextSpec("building_name", 0, 120, "", false),
      TextSpec("organization_name", 0, 120, "", false),
      TextSpec("organization_description", 0, 1000, "", true),
  };
}

inline std::vector<Spec> LevelValues() {
  return {
      TextSpec("story_above", 0, 60, "", false),
      FlagSpec("building_story", true),
      RealSpec("computation_height", 0, 1000, 0),
      FlagSpec("structural", false),
  };
}

inline std::vector<Spec> TypeParameterValues() {
  return {
      TextSpec("mark", 0, 60, "", false),
      TextSpec("comments", 0, 1000, "", true),
      TextSpec("type_comments", 0, 1000, "", true),
      TextSpec("description", 0, 255, "", false),
      TextSpec("manufacturer", 0, 120, "", false),
      TextSpec("model", 0, 120, "", false),
      RealSpec("cost", 0, 100000000, 0),
      UrlSpec("url", 255),
      TextSpec("assembly_description", 0, 255, "", false),
      TextSpec("keynote", 0, 60, "", false),
      ChoiceSpec("fire_rating", {"none", "minutes_30", "minutes_60", "minutes_90", "minutes_120", "minutes_180", "minutes_240"}, "none"),
  };
}

inline std::vector<Spec> RoomValues() {
  return {
      TextSpec("department", 0, 60, "", false),
      TextSpec("occupant", 0, 60, "", false),
      CountSpec("occupancy", 0, 100000, 0),
      TextSpec("base_finish", 0, 60, "", false),
      TextSpec("ceiling_finish", 0, 60, "", false),
      TextSpec("wall_finish", 0, 60, "", false),
      TextSpec("floor_finish", 0, 60, "", false),
      TextSpec("room_name", 1, 60, "Room", false),
      ChoiceSpec("area_type", {"gross_building", "rentable", "circulation", "exterior"}, "gross_building"),
  };
}

inline std::vector<Spec> ReferencePlaneValues() {
  return {
      FlagSpec("defines_origin", false),
      ChoiceSpec("is_reference", {"not_a_reference", "weak_reference", "strong_reference", "left", "center_left_right", "right"}, "not_a_reference"),
  };
}

}  // namespace dino8::kernel::declared_values
