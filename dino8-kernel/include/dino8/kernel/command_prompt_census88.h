#pragma once

// Command prompt model (header only, namespace dino8::kernel::commandprompt_censuseightyeight).
// A command asks for input one typed entry at a time. This header holds the small typed pieces such a prompt is made of: a result word set
// (success, cancel, failure, nothing), the shared reading of an entry (empty line, the word cancel, or a value), getters that read one
// number, whole number, text, point or option word, and a prompt that keeps a list of named command options (switch, real number, whole
// number, colour, one of a word list) that are changed by typing "name" or "name=value", journaled for undo and redo, and saved as text.
// The text grammar is this model's own choice; it is pinned by the tests and makes no statement about any other program.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::commandprompt_censuseightyeight {

enum class Result { Success = 0, Cancel = 1, Failure = 2, Nothing = 3 };

inline const char* ResultName(Result r) {
  switch (r) {
    case Result::Success: return "success";
    case Result::Cancel: return "cancel";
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
  std::size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
  return s.substr(a, b - a);
}

inline std::string Lower(std::string s) {
  for (char& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return s;
}

inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }

// Whole number: optional sign and 1 to 9 digits.
inline bool ParseWhole(const std::string& t, long* out) {
  std::size_t i = (!t.empty() && (t[0] == '-' || t[0] == '+')) ? 1 : 0;
  if (t.size() == i || t.size() - i > 9) return false;
  for (std::size_t j = i; j < t.size(); ++j) {
    if (!IsDigit(t[j])) return false;
  }
  *out = std::strtol(t.c_str(), nullptr, 10);
  return true;
}

// Real number: optional sign, digits, optional fraction of digits, optional exponent; at most 40 characters; the value must be finite.
inline bool ParseReal(const std::string& t, double* out) {
  std::size_t i = (!t.empty() && (t[0] == '-' || t[0] == '+')) ? 1 : 0;
  std::size_t n = t.size();
  if (n > 40) return false;
  std::size_t j = i;
  while (j < n && IsDigit(t[j])) ++j;
  if (j == i) return false;
  if (j < n && t[j] == '.') {
    std::size_t f = ++j;
    while (j < n && IsDigit(t[j])) ++j;
    if (j == f) return false;
  }
  if (j < n && (t[j] == 'e' || t[j] == 'E')) {
    ++j;
    if (j < n && (t[j] == '-' || t[j] == '+')) ++j;
    std::size_t e = j;
    while (j < n && IsDigit(t[j])) ++j;
    if (j == e) return false;
  }
  if (j != n) return false;
  double v = std::strtod(t.c_str(), nullptr);
  if (!std::isfinite(v)) return false;
  *out = v;
  return true;
}

inline std::string RealText(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.10g", v == 0 ? 0.0 : v);
  return b;
}

// What one typed entry is: an empty line, the word cancel (any letter case), or a value (the entry without blanks at both ends).
enum class Entry { Empty, Cancel, Value };

inline Entry Classify(const std::string& raw, std::string* value) {
  std::string t = Trim(raw);
  *value = t;
  if (t.empty()) return Entry::Empty;
  if (Lower(t) == "cancel") return Entry::Cancel;
  return Entry::Value;
}

struct Outcome {
  Result result = Result::Nothing;
  std::string text;     // canonical text of the value read (empty unless Success)
  std::string message;  // starts with the getter name and a colon when Failure
  int index = -1;       // GetOption: position of the chosen word
};

inline Outcome Fail(const char* who, const std::string& why) {
  Outcome o;
  o.result = Result::Failure;
  o.message = std::string(who) + ": " + why;
  return o;
}

inline Outcome Done(const std::string& text) {
  Outcome o;
  o.result = Result::Success;
  o.text = text;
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
    if (!sp.has_default) return Outcome();
    return Done(sp.whole ? std::to_string(static_cast<long>(sp.def)) : RealText(sp.def));
  }
  double x = 0;
  if (sp.whole) {
    long w = 0;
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
  if (e == Entry::Empty) return sp.has_default ? Done(sp.def) : Outcome();
  if (v.size() > sp.max_len) return Fail("string", "too long");
  for (char c : v) {
    if (c < 0x20 || c > 0x7e) return Fail("string", "not printable text");
  }
  return Done(v);
}

inline bool SplitList(const std::string& s, char sep, std::vector<std::string>* parts) {
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      parts->push_back(Trim(cur));
      cur.clear();
    } else {
      cur += c;
    }
  }
  parts->push_back(Trim(cur));
  return true;
}

// Angle in degrees reduced to [0, 360); the four axis directions give exact values.
inline double Turn(double a) {
  double m = std::fmod(a, 360.0);
  return m < 0 ? m + 360.0 : m;
}

inline double CosDeg(double a) {
  double m = Turn(a);
  if (m == 0) return 1;
  if (m == 90 || m == 270) return 0;
  if (m == 180) return -1;
  return std::cos(m * 3.14159265358979323846 / 180.0);
}

inline double SinDeg(double a) {
  double m = Turn(a);
  if (m == 0 || m == 180) return 0;
  if (m == 90) return 1;
  if (m == 270) return -1;
  return std::sin(m * 3.14159265358979323846 / 180.0);
}

inline bool Coord(const std::string& t, double* out) { return ParseReal(t, out) && std::fabs(*out) <= 1e9; }

// One point from "x,y" or "x,y,z" (z is 0 when missing), "r<a" (distance r, angle a in degrees counter-clockwise from the x axis, z = 0).
// A leading "@" makes it relative to the last point. Every coordinate of the result is within 1e9 of zero. Output is "x,y,z".
inline Outcome GetPoint(const double last[3], const std::string& raw) {
  std::string v;
  Entry e = Classify(raw, &v);
  if (e == Entry::Cancel) return Stop();
  if (e == Entry::Empty) return Outcome();
  bool rel = v[0] == '@';
  if (rel) v = v.substr(1);
  double p[3] = {0, 0, 0};
  std::size_t lt = v.find('<');
  if (lt != std::string::npos) {
    double r = 0, a = 0;
    if (!Coord(Trim(v.substr(0, lt)), &r) || !ParseReal(Trim(v.substr(lt + 1)), &a)) return Fail("point", "bad distance or angle");
    p[0] = r * CosDeg(a);
    p[1] = r * SinDeg(a);
  } else {
    std::vector<std::string> parts;
    SplitList(v, ',', &parts);
    if (parts.size() < 2 || parts.size() > 3) return Fail("point", "two or three coordinates are needed");
    for (std::size_t i = 0; i < parts.size(); ++i) {
      if (!Coord(parts[i], &p[i])) return Fail("point", "bad coordinate");
    }
  }
  if (rel) {
    for (int i = 0; i < 3; ++i) p[i] += last[i];
  }
  for (int i = 0; i < 3; ++i) {
    if (std::fabs(p[i]) > 1e9) return Fail("point", "coordinate out of reach");
  }
  return Done(RealText(p[0]) + "," + RealText(p[1]) + "," + RealText(p[2]));
}

// One option word out of a list: exact match first (letter case ignored), else the one word that starts with the entry.
inline Outcome GetOption(const std::vector<std::string>& words, const std::string& raw) {
  std::string v;
  Entry e = Classify(raw, &v);
  if (e == Entry::Cancel) return Stop();
  if (e == Entry::Empty) return Outcome();
  std::string w = Lower(v);
  int hit = -1, starts = 0;
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (words[i] == w) {
      Outcome o = Done(words[i]);
      o.index = static_cast<int>(i);
      return o;
    }
    if (words[i].compare(0, w.size(), w) == 0) {
      ++starts;
      hit = static_cast<int>(i);
    }
  }
  if (starts == 0) return Fail("option", "no such word");
  if (starts > 1) return Fail("option", "more than one word starts like that");
  Outcome o = Done(words[static_cast<std::size_t>(hit)]);
  o.index = hit;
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

inline bool ParseColour(const std::string& t, std::string* canon) {
  int c[3] = {0, 0, 0};
  if (!t.empty() && t[0] == '#') {
    if (t.size() != 7) return false;
    for (int i = 0; i < 3; ++i) {
      int part = 0;
      for (int k = 0; k < 2; ++k) {
        char h = t[1 + 2 * static_cast<std::size_t>(i) + static_cast<std::size_t>(k)];
        int d;
        if (IsDigit(h)) d = h - '0';
        else if (h >= 'a' && h <= 'f') d = h - 'a' + 10;
        else if (h >= 'A' && h <= 'F') d = h - 'A' + 10;
        else return false;
        part = part * 16 + d;
      }
      c[i] = part;
    }
  } else {
    std::vector<std::string> parts;
    SplitList(t, ',', &parts);
    if (parts.size() != 3) return false;
    for (std::size_t i = 0; i < 3; ++i) {
      long w = 0;
      if (!ParseWhole(parts[i], &w) || w < 0 || w > 255) return false;
      c[i] = static_cast<int>(w);
    }
  }
  *canon = std::to_string(c[0]) + "," + std::to_string(c[1]) + "," + std::to_string(c[2]);
  return true;
}

// Canonical text of a typed value for one option, or false with the reason.
inline bool CanonOption(const OptSpec& sp, const std::string& v, std::string* canon, std::string* why) {
  switch (sp.kind) {
    case OptKind::Switch: {
      std::string w = Lower(v);
      if (w == "on" || w == "true") *canon = "on";
      else if (w == "off" || w == "false") *canon = "off";
      else {
        *why = "expected on or off";
        return false;
      }
      return true;
    }
    case OptKind::Real: {
      double x = 0;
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
    case OptKind::Whole: {
      long w = 0;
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
    case OptKind::Colour:
      if (!ParseColour(v, canon)) {
        *why = "not a colour";
        return false;
      }
      return true;
    default: {
      std::string w = Lower(v);
      for (const std::string& x : sp.words) {
        if (x == w) {
          *canon = x;
          return true;
        }
      }
      *why = "not one of the words";
      return false;
    }
  }
}

class Prompt {
 public:
  explicit Prompt(std::vector<OptSpec> specs) : specs_(std::move(specs)) {
    for (const OptSpec& s : specs_) values_.push_back(s.def);
  }

  std::size_t Count() const { return specs_.size(); }
  int IndexOf(const std::string& name) const {
    for (std::size_t i = 0; i < specs_.size(); ++i) {
      if (specs_[i].name == name) return static_cast<int>(i);
    }
    return -1;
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
    int idx = IndexOf(name);
    if (idx < 0) {
      *message = "option: unknown name";
      return Result::Failure;
    }
    const OptSpec& sp = specs_[static_cast<std::size_t>(idx)];
    std::string canon, why;
    if (eq == std::string::npos) {
      const std::string& cur = values_[static_cast<std::size_t>(idx)];
      if (sp.kind == OptKind::Switch) {
        canon = cur == "on" ? "off" : "on";
      } else if (sp.kind == OptKind::Words) {
        std::size_t k = 0;
        while (k < sp.words.size() && sp.words[k] != cur) ++k;
        canon = sp.words[(k + 1) % sp.words.size()];
      } else {
        *message = name + ": a value is needed";
        return Result::Failure;
      }
    } else if (!CanonOption(sp, Trim(t.substr(eq + 1)), &canon, &why)) {
      *message = name + ": " + why;
      return Result::Failure;
    }
    Set(static_cast<std::size_t>(idx), canon);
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
    for (std::size_t i = 0; i < specs_.size(); ++i) s += specs_[i].name + "=" + values_[i] + "\n";
    return s;
  }
  // Applies the lines of saved text; returns how many lines were refused (blank lines are skipped). Applied lines are journaled.
  int Load(const std::string& text) {
    int bad = 0;
    std::size_t pos = 0;
    while (pos < text.size()) {
      std::size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      if (Trim(line).empty()) continue;
      std::string msg;
      if (line.find('=') == std::string::npos || Apply(line, &msg) != Result::Success) ++bad;
    }
    return bad;
  }

 private:
  struct Change {
    std::size_t index;
    std::string before, after;
  };
  void Set(std::size_t i, const std::string& canon) {
    if (values_[i] == canon) return;
    undo_.push_back(Change{i, values_[i], canon});
    redo_.clear();
    values_[i] = canon;
  }
  std::vector<OptSpec> specs_;
  std::vector<std::string> values_;
  std::vector<Change> undo_, redo_;
};

// ---- declared option sets of three file commands ---------------------------------------------------------------------------------------

inline OptSpec Opt(const char* name, OptKind kind, const char* def, double lo, double hi, std::vector<std::string> words) {
  OptSpec s;
  s.name = name;
  s.kind = kind;
  s.def = def;
  s.lo = lo;
  s.hi = hi;
  s.words = std::move(words);
  return s;
}

// Options of writing a model file in this program's own format.
inline std::vector<OptSpec> ModelWriteOptions() {
  return {Opt("version", OptKind::Whole, "8", 2, 8, {}), Opt("save_small", OptKind::Switch, "off", 0, 0, {}),
          Opt("save_textures", OptKind::Switch, "on", 0, 0, {}), Opt("unit_scale", OptKind::Real, "1", 0.0001, 1000000, {})};
}

// Options of reading a file into the model.
inline std::vector<OptSpec> FileReadOptions() {
  return {Opt("import_layers", OptKind::Switch, "on", 0, 0, {}), Opt("import_hidden", OptKind::Switch, "off", 0, 0, {}),
          Opt("scale", OptKind::Real, "1", 0.000001, 1000000, {}), Opt("up_axis", OptKind::Words, "z", 0, 0, {"y", "z"})};
}

// Options of writing a file of another format.
inline std::vector<OptSpec> FileWriteOptions() {
  return {Opt("overwrite", OptKind::Switch, "off", 0, 0, {}), Opt("precision", OptKind::Whole, "6", 0, 15, {}),
          Opt("line_end", OptKind::Words, "lf", 0, 0, {"lf", "crlf"}), Opt("background", OptKind::Colour, "255,255,255", 0, 0, {})};
}

}  // namespace dino8::kernel::commandprompt_censuseightyeight
