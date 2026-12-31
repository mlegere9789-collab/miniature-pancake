#pragma once

// Command prompt model (header only, namespace dino8::kernel::commandprompt_censuseightyeight).
// A command asks for input one typed entry at a time. This header holds the small typed pieces such a prompt is made of: a result word set
// (success, cancel, failure, nothing), the shared reading of an entry (empty line, the word cancel, or a value), getters that read one
// number, whole number, text, point or option word, and a prompt that keeps a list of named command options (switch, real number, whole
// number, colour, one of a word list) that are changed by typing "name" or "name=value", journaled for undo and redo, and saved as text.
// The text grammar is this model's own choice; it is pinned by the tests and makes no statement about any other program.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::commandprompt_censuseightyeight {

enum class Result { Cancel = 0, Success = 1, Failure = 2, Nothing = 3 };

inline const char* ResultName(Result r) {
  switch (r) {
    case Result::Cancel: return "cancel";
    case Result::Success: return "success";
    case Result::Failure: return "failure";
    default: return "nothing";
  }
}

// Reads a result from its code (0..3) or its lower-case name.
inline bool ParseResult(const std::string& t, Result* out) {
  for (int i = 0; i < 4; ++i) {
    Result r = static_cast<Result>(i);
    if (t == ResultName(r) || t == std::to_string(i)) {
      *out = r;
      return true;
    }
  }
  return false;
}

inline std::string Trim(const std::string& s) {
  std::size_t a = s.find_first_not_of(" \t");
  std::size_t b = s.find_last_not_of(" \t");
  return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

inline std::string Lower(std::string s) {
  for (char& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return s;
}

// Position of the first character at or after i that is not a digit (the length when there is none).
inline std::size_t SkipDigits(const std::string& t, std::size_t i) {
  std::size_t j = t.find_first_not_of("0123456789", i);
  return j == std::string::npos ? t.size() : j;
}

// True when the character at j is one of the characters in set.
inline bool IsAt(const std::string& t, std::size_t j, const char* set) { return t.find_first_of(set, j) == j; }

// Whole number: optional sign and 1 to 9 digits.
inline bool ParseWhole(const std::string& t, long* out) {
  std::size_t i = IsAt(t, 0, "+-") ? 1 : 0;
  if (SkipDigits(t, i) != t.size() || t.size() == i || t.size() - i > 9) return false;
  *out = std::strtol(t.c_str(), nullptr, 10);
  return true;
}

// Real number: optional sign, digits, optional fraction of digits, optional exponent; at most 40 characters; the value must be finite.
inline bool ParseReal(const std::string& t, double* out) {
  std::size_t i = IsAt(t, 0, "+-") ? 1 : 0;
  std::size_t j = SkipDigits(t, i);
  if (j == i || t.size() > 40) return false;
  if (IsAt(t, j, ".")) {
    std::size_t f = j + 1;
    j = SkipDigits(t, f);
    if (j == f) return false;
  }
  if (IsAt(t, j, "eE")) {
    std::size_t e = IsAt(t, j + 1, "+-") ? j + 2 : j + 1;
    j = SkipDigits(t, e);
    if (j == e) return false;
  }
  double v = std::strtod(t.c_str(), nullptr);
  if (j != t.size() || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

inline std::string RealText(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.10g", v == 0 ? 0.0 : v);
  return b;
}

// What one typed entry is: an empty line, the word cancel (any letter case), or a value (the entry without blanks at both ends).
enum class Entry { Empty = 1, Cancel = 2, Value = 3 };

inline Entry Classify(const std::string& raw, std::string* value) {
  std::string t = Trim(raw);
  *value = t;
  if (t.empty()) return Entry::Empty;
  if (Lower(t) == "cancel") return Entry::Cancel;
  return Entry::Value;
}

struct Outcome {
  Result result = Result::Failure;
  std::string text;     // canonical text of the value read (empty unless Success)
  std::string message;  // starts with the getter name and a colon when Failure
  int index = -1;       // GetOption: position of the chosen word
};

inline Outcome Fail(const char* who, const std::string& why) {
  Outcome o;
  o.message = std::string(who) + ": " + why;
  return o;
}

inline Outcome Done(const std::string& text) {
  Outcome o;
  o.result = Result::Success;
  o.text = text;
  return o;
}

inline Outcome Nothing() {
  Outcome o;
  o.result = Result::Nothing;
  return o;
}

inline Outcome Stop() {
  Outcome o;
  o.result = Result::Cancel;
  return o;
}

struct NumberSpec {
  bool whole = false;
  double lo = 0, hi = 0;
  bool lo_excl = false;
  bool has_default = false;
  double def = 0;
};

// One number (or whole number). An empty line takes the default when there is one and gives Nothing otherwise.
inline Outcome GetNumber(const NumberSpec& sp, const std::string& raw) {
  std::string v;
  Entry e = Classify(raw, &v);
  if (e == Entry::Cancel) return Stop();
  if (e == Entry::Empty) {
    if (!sp.has_default) return Nothing();
    return Done(sp.whole ? std::to_string(static_cast<long>(sp.def)) : RealText(sp.def));
  }
  double x;
  if (sp.whole) {
    long w;
    if (!ParseWhole(v, &w)) return Fail("number", "not a whole number");
    x = static_cast<double>(w);
  } else if (!ParseReal(v, &x)) {
    return Fail("number", "not a number");
  }
  if (x > sp.hi || x < sp.lo || (sp.lo_excl && x == sp.lo)) return Fail("number", "outside the allowed range");
  return Done(sp.whole ? std::to_string(static_cast<long>(x)) : RealText(x));
}

struct TextSpec {
  std::size_t max_len = 0;
  bool has_default = false;
  std::string def;
};

// One text of 1 to max_len printable ASCII characters. An empty line takes the default when there is one and gives Nothing otherwise.
inline Outcome GetString(const TextSpec& sp, const std::string& raw) {
  std::string v;
  Entry e = Classify(raw, &v);
  if (e == Entry::Cancel) return Stop();
  if (e == Entry::Empty) return sp.has_default ? Done(sp.def) : Nothing();
  if (v.size() > sp.max_len) return Fail("string", "too long");
  for (char c : v) {
    if (c < 0x20 || c > 0x7e) return Fail("string", "not printable text");
  }
  return Done(v);
}

// The parts of s between separators, each without blanks at both ends (an empty s gives one empty part).
inline std::vector<std::string> SplitList(const std::string& s, char sep) {
  std::vector<std::string> parts;
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      parts.push_back(Trim(cur));
      cur.clear();
    } else {
      cur += c;
    }
  }
  parts.push_back(Trim(cur));
  return parts;
}

inline double Radians(double degrees) { return degrees * 3.14159265358979323846 / 180.0; }

// Angle in degrees reduced to [0, 360).
inline double Turn(double a) { return a - 360.0 * std::floor(a / 360.0); }

// Cosine and sine of an angle in degrees; the results that are zero are exactly zero (cosine at 90 and 270, sine at 180).
inline double CosDeg(double a) {
  double m = Turn(a);
  return (m == 90 || m == 270) ? 0.0 : std::cos(Radians(m));
}

inline double SinDeg(double a) {
  double m = Turn(a);
  return m == 180 ? 0.0 : std::sin(Radians(m));
}

inline bool Coord(const std::string& t, double* out) { return ParseReal(t, out) && std::fabs(*out) <= 1e9; }

inline bool Beyond(double x) { return std::fabs(x) > 1e9; }

// One point from "x,y" or "x,y,z" (z is 0 when missing), "r<a" (distance r, angle a in degrees counter-clockwise from the x axis, z = 0).
// A leading "@" makes it relative to the last point. Every coordinate of the result is within 1e9 of zero. Output is "x,y,z".
inline Outcome GetPoint(const double* last, const std::string& raw) {
  std::string v;
  Entry e = Classify(raw, &v);
  if (e == Entry::Cancel) return Stop();
  if (e == Entry::Empty) return Nothing();
  bool rel = IsAt(v, 0, "@");
  if (rel) v = v.substr(1);
  double p[3];
  p[2] = 0;
  std::size_t lt = v.find('<');
  if (lt != std::string::npos) {
    double r, a;
    if (!Coord(Trim(v.substr(0, lt)), &r) || !ParseReal(Trim(v.substr(lt + 1)), &a)) return Fail("point", "bad distance or angle");
    p[0] = r * CosDeg(a);
    p[1] = r * SinDeg(a);
  } else {
    std::vector<std::string> parts = SplitList(v, ',');
    if (parts.size() < 2 || parts.size() > 3) return Fail("point", "two or three coordinates are needed");
    if (!Coord(parts[0], &p[0]) || !Coord(parts[1], &p[1]) || (parts.size() == 3 && !Coord(parts[2], &p[2]))) return Fail("point", "bad coordinate");
  }
  if (rel) {
    p[0] += last[0];
    p[1] += last[1];
    p[2] += last[2];
  }
  if (Beyond(p[0]) || Beyond(p[1]) || Beyond(p[2])) return Fail("point", "coordinate out of reach");
  return Done(RealText(p[0]) + "," + RealText(p[1]) + "," + RealText(p[2]));
}

// One option word out of a list: exact match first (letter case ignored), else the one word that starts with the entry.
inline Outcome GetOption(const std::vector<std::string>& words, const std::string& raw) {
  std::string v;
  Entry e = Classify(raw, &v);
  if (e == Entry::Cancel) return Stop();
  if (e == Entry::Empty) return Nothing();
  std::string w = Lower(v);
  std::vector<int> starts;
  for (std::size_t i = 0; i < words.size(); ++i) {
    Outcome o = Done(words[i]);
    o.index = static_cast<int>(i);
    if (words[i] == w) return o;
    if (words[i].compare(0, w.size(), w) == 0) starts.push_back(o.index);
  }
  if (starts.empty()) return Fail("option", "no such word");
  if (starts.size() > 1) return Fail("option", "more than one word starts like that");
  Outcome o = Done(words[static_cast<std::size_t>(starts[0])]);
  o.index = starts[0];
  return o;
}

// ---- command options -------------------------------------------------------------------------------------------------------------------

enum class OptKind { Switch, Real, Whole, Colour, Words };

struct OptSpec {
  std::string name;  // lower-case letters, digits and underscore
  OptKind kind = OptKind::Switch;
  std::string def;   // canonical default text
  double lo = 0, hi = 0;
  std::vector<std::string> words;
};

// Value of one hexadecimal digit, or npos.
inline std::size_t HexValue(char h) { return std::string("0123456789abcdef").find(Lower(std::string(1, h))); }

// Two hexadecimal digits of t starting at pos.
inline bool HexPair(const std::string& t, std::size_t pos, int* out) {
  std::size_t hi = HexValue(t[pos]);
  std::size_t lo = HexValue(t[pos + 1]);
  if (hi == std::string::npos || lo == std::string::npos) return false;
  *out = static_cast<int>(hi * 16 + lo);
  return true;
}

// One colour channel: a whole number 0 to 255.
inline bool Channel(const std::string& t, int* out) {
  long w;
  if (!ParseWhole(t, &w) || w < 0 || w > 255) return false;
  *out = static_cast<int>(w);
  return true;
}

inline bool ParseColour(const std::string& t, std::string* canon) {
  int r, g, b;
  if (IsAt(t, 0, "#")) {
    if (t.size() != 7 || !HexPair(t, 1, &r) || !HexPair(t, 3, &g) || !HexPair(t, 5, &b)) return false;
  } else {
    std::vector<std::string> parts = SplitList(t, ',');
    if (parts.size() != 3 || !Channel(parts[0], &r) || !Channel(parts[1], &g) || !Channel(parts[2], &b)) return false;
  }
  *canon = std::to_string(r) + "," + std::to_string(g) + "," + std::to_string(b);
  return true;
}

// Canonical text of a typed value for one option, or false with the reason.
inline bool CanonOption(const OptSpec& sp, const std::string& v, std::string* canon, std::string* why) {
  if (sp.kind == OptKind::Switch) {
    std::string w = Lower(v);
    if (w == "on" || w == "true") *canon = "on";
    else if (w == "off" || w == "false") *canon = "off";
    else {
      *why = "expected on or off";
      return false;
    }
    return true;
  }
  if (sp.kind == OptKind::Real) {
    double x;
    if (!ParseReal(v, &x)) {
      *why = "not a number";
      return false;
    }
    if (x < sp.lo || x > sp.hi) {
      *why = "outside the allowed range";
      return false;
    }
    *canon = RealText(x);
    return true;
  }
  if (sp.kind == OptKind::Whole) {
    long w;
    if (!ParseWhole(v, &w)) {
      *why = "not a whole number";
      return false;
    }
    if (w < sp.lo || w > sp.hi) {
      *why = "outside the allowed range";
      return false;
    }
    *canon = std::to_string(w);
    return true;
  }
  if (sp.kind == OptKind::Colour) {
    if (!ParseColour(v, canon)) {
      *why = "not a colour";
      return false;
    }
    return true;
  }
  std::string w = Lower(v);
  if (std::find(sp.words.begin(), sp.words.end(), w) == sp.words.end()) {
    *why = "not one of the words";
    return false;
  }
  *canon = w;
  return true;
}

class Prompt {
 public:
  explicit Prompt(std::vector<OptSpec> specs) : specs_(std::move(specs)) {
    for (const OptSpec& s : specs_) values_.push_back(s.def);
  }

  std::size_t Count() const { return specs_.size(); }
  int IndexOf(const std::string& name) const {
    auto it = std::find_if(specs_.begin(), specs_.end(), [&name](const OptSpec& sp) { return sp.name == name; });
    return it == specs_.end() ? -1 : static_cast<int>(it - specs_.begin());
  }
  const std::string& Value(std::size_t i) const { return values_[i]; }
  std::size_t UndoDepth() const { return undo_.size(); }
  std::size_t RedoDepth() const { return redo_.size(); }

  // One typed entry: "name" (a switch flips, a word list steps to its next word, wrapping) or "name=value". An empty entry gives Nothing.
  // A refused entry gives Failure, fills message (it starts with the option name, or "option" when the name is unknown) and changes nothing.
  Result Apply(const std::string& raw, std::string* message) {
    std::string t = Trim(raw);
    if (t.empty()) return Result::Nothing;
    std::size_t eq = t.find('=');
    std::string name = Lower(Trim(t.substr(0, eq)));
    int found = IndexOf(name);
    if (found < 0) {
      *message = "option: unknown name";
      return Result::Failure;
    }
    std::size_t idx = static_cast<std::size_t>(found);
    const OptSpec& sp = specs_[idx];
    std::string canon, why;
    if (eq == std::string::npos) {
      if (sp.kind == OptKind::Switch) {
        canon = values_[idx] == "on" ? "off" : "on";
      } else if (sp.kind == OptKind::Words) {
        std::size_t at = static_cast<std::size_t>(std::find(sp.words.begin(), sp.words.end(), values_[idx]) - sp.words.begin());
        canon = sp.words[(at + 1) % sp.words.size()];
      } else {
        *message = name + ": a value is needed";
        return Result::Failure;
      }
    } else if (!CanonOption(sp, Trim(t.substr(eq + 1)), &canon, &why)) {
      *message = name + ": " + why;
      return Result::Failure;
    }
    if (values_[idx] != canon) {
      undo_.push_back(Change{idx, values_[idx], canon});
      redo_.clear();
      values_[idx] = canon;
    }
    return Result::Success;
  }

  bool Undo() {
    if (undo_.empty()) return false;
    Change c = undo_.back();
    undo_.pop_back();
    values_[c.index] = c.before;
    redo_.push_back(c);
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    Change c = redo_.back();
    redo_.pop_back();
    values_[c.index] = c.after;
    undo_.push_back(c);
    return true;
  }

  // One "name=value" line per option in declared order.
  std::string Save() const {
    std::string s;
    std::size_t i = 0;
    for (const OptSpec& sp : specs_) s += sp.name + "=" + values_[i++] + "\n";
    return s;
  }
  // Applies the lines of saved text; returns how many lines were refused (blank lines are skipped). Applied lines are journaled.
  int Load(const std::string& text) {
    int bad = 0;
    for (const std::string& line : SplitList(text, '\n')) {
      std::string msg;
      if (line.empty()) continue;
      if (line.find('=') == std::string::npos || Apply(line, &msg) != Result::Success) ++bad;
    }
    return bad;
  }

 private:
  struct Change {
    std::size_t index;
    std::string before, after;
  };
  std::vector<OptSpec> specs_;
  std::vector<std::string> values_;
  std::vector<Change> undo_, redo_;
};

// ---- declared option sets of three file commands ---------------------------------------------------------------------------------------

inline OptSpec Flag(const char* name, bool on) {
  OptSpec s;
  s.name = name;
  s.def = on ? "on" : "off";
  return s;
}

inline OptSpec Number(const char* name, OptKind kind, const char* def, double lo, double hi) {
  OptSpec s;
  s.name = name;
  s.kind = kind;
  s.def = def;
  s.lo = lo;
  s.hi = hi;
  return s;
}

inline OptSpec Choice(const char* name, const char* def, std::vector<std::string> words) {
  OptSpec s;
  s.name = name;
  s.kind = OptKind::Words;
  s.def = def;
  s.words = std::move(words);
  return s;
}

inline OptSpec Tint(const char* name, const char* def) {
  OptSpec s;
  s.name = name;
  s.kind = OptKind::Colour;
  s.def = def;
  return s;
}

// Options of writing a model file in this program's own format.
inline std::vector<OptSpec> ModelWriteOptions() {
  return {Number("version", OptKind::Whole, "8", 2, 8), Flag("save_small", false), Flag("save_textures", true),
          Number("unit_scale", OptKind::Real, "1", 0.0001, 1000000)};
}

// Options of reading a file into the model.
inline std::vector<OptSpec> FileReadOptions() {
  return {Flag("import_layers", true), Flag("import_hidden", false), Number("scale", OptKind::Real, "1", 0.000001, 1000000),
          Choice("up_axis", "z", {"y", "z"})};
}

// Options of writing a file of another format.
inline std::vector<OptSpec> FileWriteOptions() {
  return {Flag("overwrite", false), Number("precision", OptKind::Whole, "6", 0, 15), Choice("line_end", "lf", {"lf", "crlf"}),
          Tint("background", "255,255,255")};
}

}  // namespace dino8::kernel::commandprompt_censuseightyeight
