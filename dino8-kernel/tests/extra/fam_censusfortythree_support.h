// Shared checks of the census43 family: one function per clause kind, each looping over the cases of one Register row.
// Expected values are in data/fam_censusfortythree_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/option_settings_census43.h"
#include "fam_censusfortythree_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusfortythree {

namespace k = dino8::kernel::optionsettings43;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

inline bool Close(double got, double want) { return std::fabs(got - want) <= 1e-12 * std::fabs(want) + 1e-15; }

inline std::vector<std::string> Lines(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == '\n') {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  return out;
}

inline bool Starts(const std::string& s, const std::string& prefix) { return s.compare(0, prefix.size(), prefix) == 0; }

// The cases of one key (declared before the data header is included by the test file).
inline const KeyCase* FindKey(const std::vector<KeyCase>& keys, const char* key) {
  for (const KeyCase& kc : keys) {
    if (std::string(kc.key) == key) return &kc;
  }
  return nullptr;
}

// c1: the entry exists with the declared kind, range, words and default, the default is itself a valid canonical value, a fresh store holds it.
inline void CheckSpec(const char* row, const std::vector<KeyCase>& keys, std::size_t table_size, const char* key) {
  const KeyCase* kc = FindKey(keys, key);
  Ck(kc != nullptr, row, key, "the oracle has the key");
  if (kc == nullptr) return;
  Ck(k::kSpecCount == table_size, row, key, "the settings table has the expected number of entries");
  Ck(k::Settings::IndexOf("no.such.entry") == -1 && k::Settings::IndexOf("") == -1 && k::Settings::IndexOf(std::string(key) + "x") == -1 &&
         k::Settings::IndexOf(std::string(key).substr(1)) == -1,
     row, key, "IndexOf gives exactly -1 for a text that is no entry");
  const int idx = k::Settings::IndexOf(key);
  Ck(idx >= 0, row, key, "the key exists in the model");
  if (idx < 0) return;
  const k::Spec& sp = k::kSpecs[idx];
  Ck(std::string(sp.key) == kc->key, row, key, "key text");
  Ck(static_cast<int>(sp.kind) == kc->kind, row, key, "kind " + std::to_string(static_cast<int>(sp.kind)) + " want " + std::to_string(kc->kind));
  Ck(sp.lo == kc->lo, row, key, "lower bound " + Num(sp.lo) + " want " + Num(kc->lo));
  Ck(sp.hi == kc->hi, row, key, "upper bound " + Num(sp.hi) + " want " + Num(kc->hi));
  Ck(sp.lo_excl == kc->lo_excl, row, key, "lower bound exclusive flag");
  Ck(sp.hi_excl == kc->hi_excl, row, key, "upper bound exclusive flag");
  Ck(std::string(sp.choices) == kc->choices, row, key, std::string("words ") + sp.choices + " want " + kc->choices);
  Ck(std::string(sp.def) == kc->def, row, key, std::string("default ") + sp.def + " want " + kc->def);
  k::Settings fresh;
  Ck(fresh.Get(key) == kc->def, row, key, "a fresh store holds the default");
  for (std::size_t i = 0; i < k::kSpecCount; ++i) Ck(fresh.Get(k::kSpecs[i].key) == k::kSpecs[i].def, row, k::kSpecs[i].key, "a fresh store holds the default of every entry");
  std::string canon, msg;
  Ck(k::Validate(sp, kc->def, canon, msg) && canon == kc->def, row, key, "the default is a valid canonical value");
  Ck(fresh.UndoDepth() == 0 && fresh.RedoDepth() == 0, row, key, "a fresh store has no history");
}

inline void CheckAccept(const char* row, const std::vector<KeyCase>& keys, const char* key) {
  const KeyCase* kc = FindKey(keys, key);
  Ck(kc != nullptr && !kc->valid.empty(), row, key, "the key has accepted samples");
  if (kc == nullptr) return;
  for (const Sample& sm : kc->valid) {
    k::Settings s;
    const std::vector<std::string> before = Lines(s.Save());
    const k::Result r = s.Set(key, sm.in);
    Ck(r.ok && r.message.empty(), row, sm.in, "accepted without a message");
    Ck(s.Get(key) == sm.canon, row, sm.in, "stored as " + s.Get(key) + ", want " + sm.canon);
    const std::vector<std::string> after = Lines(s.Save());
    Ck(after.size() == before.size(), row, sm.in, "the same number of saved lines");
    int changed = 0;
    for (std::size_t i = 0; i < before.size() && i < after.size(); ++i) {
      if (before[i] != after[i]) {
        ++changed;
        Ck(Starts(after[i], std::string(key) + "="), row, sm.in, "only this key changed");
      }
    }
    Ck(changed <= 1, row, sm.in, "at most one saved line changed");
    std::string filled = "junk";
    std::string message;
    Ck(k::Validate(k::kSpecs[k::Settings::IndexOf(key)], sm.in, filled, message), row, sm.in, "Validate accepts");
    Ck(filled == sm.canon, row, sm.in, "Validate replaces a pre-filled canonical text: " + filled);
  }
  k::Settings s;
  const k::Result unknown = s.Set("no.such.key", "1");
  Ck(!unknown.ok && !unknown.message.empty(), row, key, "an unknown key is refused with a message");
  Ck(s.Get("no.such.key").empty(), row, key, "an unknown key reads as empty");
}

// The whole-number reader and the use of a pre-filled output text.
inline void CheckParse(const char* row, const std::vector<ParseCase>& cases) {
  Ck(!cases.empty(), row, "parse", "the clause has cases");
  for (const ParseCase& c : cases) {
    long v = 777;
    const bool ok = k::detail::ParseInt(c.text, v);
    Ck(ok == c.ok, row, c.text, ok ? "read" : "not read");
    if (c.ok) Ck(v == c.value, row, c.text, "value " + std::to_string(v) + ", want " + std::to_string(c.value));
  }
}

inline void CheckReject(const char* row, const std::vector<KeyCase>& keys, const char* key) {
  const KeyCase* kc = FindKey(keys, key);
  Ck(kc != nullptr && !kc->invalid.empty() && !kc->valid.empty(), row, key, "the key has refused samples");
  if (kc == nullptr) return;
  for (const char* bad : kc->invalid) {
    k::Settings s;
    s.Set(key, kc->valid[0].in);
    const std::string held = s.Get(key);
    const std::string saved = s.Save();
    const std::size_t depth = s.UndoDepth();
    const k::Result r = s.Set(key, bad);
    Ck(!r.ok, row, bad, "refused");
    Ck(Starts(r.message, std::string(key) + ": "), row, bad, "the message names the setting: " + r.message);
    Ck(s.Get(key) == held, row, bad, "the stored value is unchanged");
    Ck(s.Save() == saved, row, bad, "the saved text is unchanged");
    Ck(s.UndoDepth() == depth, row, bad, "no history entry was added");
  }
  if (kc->kind == static_cast<int>(k::Kind::Int)) {
    // two characters just outside the digits whose place values add up to a number inside the usual ranges (0 and 1) are no whole numbers
    for (const char* bad : {"/:", "/;"}) {
      k::Settings s;
      const std::string saved = s.Save();
      const k::Result r = s.Set(key, bad);
      Ck(!r.ok && Starts(r.message, std::string(key) + ": ") && s.Save() == saved, row, bad, "characters beside the digits are refused");
    }
  }
}

inline void CheckRoundTrip(const char* row, const std::vector<KeyCase>& keys, const char* key) {
  const KeyCase* kc = FindKey(keys, key);
  Ck(kc != nullptr && kc->valid.size() >= 2 && !kc->invalid.empty(), row, key, "the key has samples");
  if (kc == nullptr) return;
  for (const Sample& sm : kc->valid) {
    k::Settings a;
    a.Set(key, sm.in);
    const std::string text = a.Save();
    std::size_t newlines = 0;
    for (char ch : text) newlines += ch == '\n' ? 1 : 0;
    Ck(newlines == k::kSpecCount, row, sm.in, "one saved line per entry of the table");
    for (std::size_t i = 0; i < k::kSpecCount; ++i) Ck(text.find(std::string(k::kSpecs[i].key) + "=") != std::string::npos, row, k::kSpecs[i].key, "the saved text names every entry");
    k::Settings b;
    b.Set(key, kc->valid[0].in);
    b.Set(key, kc->valid[1].in);
    const k::Result r = k::Settings::Load("\n" + text + "\n", b);
    Ck(r.ok, row, sm.in, "the saved text loads");
    Ck(b.Get(key) == sm.canon, row, sm.in, "reloaded as " + b.Get(key) + ", want " + sm.canon);
    Ck(b.Save() == text, row, sm.in, "the whole saved text is reproduced");
    Ck(b.UndoDepth() == 0 && b.RedoDepth() == 0, row, sm.in, "a loaded document has no history");
  }
  // Load refuses bad text and then leaves its target as it was.
  const std::vector<std::string> bad = {"no equals sign", "no.such.key=1", std::string(key) + "=" + kc->invalid[0],
                                        std::string(key) + "=" + kc->valid[0].in + "\nno.such.key=1"};
  const std::vector<std::string> start = {"line 1: ", "line 1: ", "line 1: ", "line 2: "};
  for (std::size_t i = 0; i < bad.size(); ++i) {
    k::Settings t;
    t.Set(key, kc->valid[0].in);
    const std::string saved = t.Save();
    const k::Result r = k::Settings::Load(bad[i], t);
    Ck(!r.ok, row, bad[i].c_str(), "a bad text is refused");
    Ck(Starts(r.message, start[i]), row, bad[i].c_str(), "the message starts with the line number: " + r.message);
    Ck(t.Save() == saved, row, bad[i].c_str(), "the target is unchanged");
    Ck(t.UndoDepth() == 1, row, bad[i].c_str(), "the target history is unchanged");
  }
  k::Settings defaults;
  k::Settings t;
  t.Set(key, kc->valid[0].in);
  Ck(k::Settings::Load("", t).ok && t.Save() == defaults.Save(), row, key, "an empty text loads the defaults");
}

inline void CheckUndo(const char* row, const std::vector<KeyCase>& keys, const char* key) {
  const KeyCase* kc = FindKey(keys, key);
  Ck(kc != nullptr && kc->valid.size() >= 2, row, key, "the key has two samples (a switch: the second is its default)");
  if (kc == nullptr) return;
  const std::string a = kc->valid[0].canon;
  const std::string b = kc->valid[1].canon;
  k::Settings s;
  Ck(!s.Undo() && !s.Redo(), row, key, "undo and redo of an empty history do nothing");
  s.Set(key, kc->valid[0].in);
  s.Set(key, kc->valid[1].in);
  Ck(s.UndoDepth() == 2 && s.RedoDepth() == 0, row, key, "two changes, two history entries");
  s.Set(key, kc->valid[1].in);
  Ck(s.UndoDepth() == 2, row, key, "setting the same value adds no entry");
  Ck(s.Undo() && s.Get(key) == a, row, key, "undo restores the first value");
  Ck(s.Undo() && s.Get(key) == kc->def, row, key, "a second undo restores the default");
  Ck(!s.Undo(), row, key, "no third undo");
  Ck(s.UndoDepth() == 0 && s.RedoDepth() == 2, row, key, "depths after two undos");
  Ck(s.Redo() && s.Get(key) == a, row, key, "redo returns the first value");
  Ck(s.Redo() && s.Get(key) == b, row, key, "redo returns the second value");
  Ck(!s.Redo(), row, key, "no third redo");
  s.Undo();
  s.Set(key, kc->valid[1].in);
  Ck(s.RedoDepth() == 0, row, key, "a new change clears the redo history");
  Ck(s.Get(key) == b, row, key, "the new change is stored");
  Ck(s.UndoDepth() == 2, row, key, "undo history after the new change");
}

// Choice words.
inline const ValueCase* FindValue(const std::vector<ValueCase>& values, const char* key, const char* value) {
  for (const ValueCase& v : values) {
    if (std::string(v.key) == key && std::string(v.value) == value) return &v;
  }
  return nullptr;
}

inline void CheckValueAccept(const char* row, const std::vector<KeyCase>& keys, std::size_t table_size, const std::vector<ValueCase>& values, const char* key,
                             const char* value) {
  const ValueCase* vc = FindValue(values, key, value);
  Ck(vc != nullptr, row, value, "the oracle has the word");
  if (vc == nullptr) return;
  CheckSpec(row, keys, table_size, key);
  k::Settings s;
  Ck(s.Set(key, vc->start).ok, row, value, "the start word is accepted");
  const k::Result r = s.Set(key, value);
  Ck(r.ok && r.message.empty(), row, value, "the word is accepted");
  Ck(s.Get(key) == value, row, value, "stored as given: " + s.Get(key));
  Ck(s.Get(key) != vc->start, row, value, "it differs from the start word");
  for (std::size_t i = 0; i < k::kSpecCount; ++i) {
    if (std::string(k::kSpecs[i].key) != key) Ck(s.Get(k::kSpecs[i].key) == k::kSpecs[i].def, row, k::kSpecs[i].key, "an entry other than the word's keeps its default");
  }
  const k::Result unknown = s.Set("no.such.setting", value);
  Ck(!unknown.ok && Starts(unknown.message, "unknown setting"), row, value, "an unknown entry is refused: " + unknown.message);
  Ck(s.Get("no.such.setting").empty() && s.Get(key) == value, row, value, "an unknown entry holds no text and the word stays");
}

inline void CheckValueSave(const char* row, const std::vector<ValueCase>& values, const char* key, const char* value) {
  const ValueCase* vc = FindValue(values, key, value);
  Ck(vc != nullptr, row, value, "the oracle has the word");
  if (vc == nullptr) return;
  k::Settings s;
  s.Set(key, value);
  Ck(s.Set("app.language", "de").ok, row, value, "another entry is given a value of its own, so that the saved text has more than defaults");
  const std::string text = s.Save();
  bool found = false;
  for (const std::string& line : Lines(text)) {
    if (line == std::string(key) + "=" + value) found = true;
  }
  Ck(found, row, value, "the saved text has the line key=word");
  k::Settings t;
  t.Set(key, vc->start);
  Ck(k::Settings::Load(text, t).ok && t.Get(key) == value, row, value, "the word is back after a load");
  Ck(t.Get("app.language") == "de", row, value, "so is the other entry");
  Ck(t.Save() == text, row, value, "the whole text is reproduced");
  for (std::size_t i = 0; i < k::kSpecCount; ++i) {
    if (std::string(k::kSpecs[i].key) == key) continue;
    bool has = false;
    const std::string want = std::string(k::kSpecs[i].key) == "app.language" ? "de" : k::kSpecs[i].def;   // the entry that was given a value of its own
    for (const std::string& line : Lines(text)) has = has || line == std::string(k::kSpecs[i].key) + "=" + want;
    Ck(has, row, k::kSpecs[i].key, "the saved text has a line for every other entry");
  }
  k::Settings u;
  u.Set(key, vc->start);
  Ck(k::Settings::Load("\n" + text + "\n\n", u).ok && u.Get(key) == value && u.Get("app.language") == "de", row, value, "blank lines before and after the lines are read");
  Ck(u.UndoDepth() == 0 && u.RedoDepth() == 0, row, value, "a loaded document has no history");
  const std::vector<std::string> bad = {"no equals sign", "no.such.key=1", std::string(key) + "=" + value + "x", std::string(key) + "=" + value + "\nno.such.key=1"};
  const std::vector<std::string> start = {"line 1: ", "line 1: ", "line 1: ", "line 2: "};
  for (std::size_t i = 0; i < bad.size(); ++i) {
    k::Settings w;
    w.Set(key, vc->start);
    const std::string saved = w.Save();
    const std::size_t depth0 = w.UndoDepth();
    const k::Result r = k::Settings::Load(bad[i], w);
    Ck(!r.ok, row, bad[i].c_str(), "a bad text is refused");
    Ck(Starts(r.message, start[i]), row, bad[i].c_str(), "the message starts with the line number: " + r.message);
    Ck(w.Save() == saved && w.UndoDepth() == depth0, row, bad[i].c_str(), "the target and its history are unchanged");
  }
}

inline void CheckValueUndo(const char* row, const std::vector<ValueCase>& values, const char* key, const char* value) {
  const ValueCase* vc = FindValue(values, key, value);
  Ck(vc != nullptr, row, value, "the oracle has the word");
  if (vc == nullptr) return;
  k::Settings s;
  s.Set(key, vc->start);
  s.Set(key, value);
  Ck(s.Undo() && s.Get(key) == vc->start, row, value, "undo restores the start word");
  Ck(s.Redo() && s.Get(key) == value, row, value, "redo returns the word");
  Ck(!s.Redo(), row, value, "nothing left to redo");
  Ck(s.Undo() && s.Get(key) == vc->start && s.RedoDepth() == 1, row, value, "undo again and one redo is held");
  Ck(s.Set(key, value).ok && s.RedoDepth() == 0 && !s.Redo(), row, value, "a new change clears what was left to redo");
  const std::size_t depth_now = s.UndoDepth();
  Ck(s.Set(key, value).ok && s.UndoDepth() == depth_now, row, value, "setting the same word again adds no history");
}

inline void CheckValueNear(const char* row, const std::vector<ValueCase>& values, const char* key, const char* value) {
  const ValueCase* vc = FindValue(values, key, value);
  Ck(vc != nullptr && !vc->near_miss.empty(), row, value, "the oracle has near misses");
  if (vc == nullptr) return;
  for (const char* bad : vc->near_miss) {
    k::Settings s;
    s.Set(key, value);
    const std::size_t depth = s.UndoDepth();
    const k::Result r = s.Set(key, bad);
    Ck(!r.ok, row, bad, "the near miss is refused");
    Ck(Starts(r.message, std::string(key) + ": "), row, bad, "the message names the setting: " + r.message);
    Ck(s.Get(key) == value, row, bad, "the stored word is unchanged");
    Ck(s.UndoDepth() == depth, row, bad, "no history entry was added");
  }
}

// Effects.
inline void CheckDist(const char* row, const std::vector<DistCase>& cases, const char* only_mode) {
  int n = 0;
  for (const DistCase& c : cases) {
    if (only_mode != nullptr && std::string(c.mode) != only_mode) continue;
    ++n;
    k::Settings s;
    Ck(s.Set("distance.display", c.mode).ok && s.Set("distance.precision", c.precision).ok, row, c.label, "the settings are accepted");
    const std::string got = k::FormatDistance(c.inches, s.Get("distance.display"), std::atoi(s.Get("distance.precision").c_str()));
    Ck(got == c.want, row, c.label, "formatted as <" + got + ">, want <" + c.want + ">");
  }
  Ck(n > 0, row, "dist", "the clause has cases");
  // the refusals and the two ends of the precision range, in the run's own mode (decimal and fractional when every mode is run)
  const std::string m = only_mode == nullptr ? std::string("decimal") : std::string(only_mode);
  const std::string m2 = only_mode == nullptr ? std::string("fractional") : std::string(only_mode);
  Ck(k::FormatDistance(1.0, "metric", 2).empty(), row, "dist", "an unknown mode gives no text");
  Ck(!k::FormatDistance(1.0, "fractional", 2).empty() && !k::FormatDistance(1.0, "feet-inches", 2).empty(), row, "dist", "the other two declared modes give text");
  Ck(k::FormatDistance(1.0, m, 9).empty(), row, "dist", "precision 9 gives no text");
  Ck(k::FormatDistance(1.0, m2, -1).empty(), row, "dist", "precision -1 gives no text");
  Ck(!k::FormatDistance(1.0, m, 8).empty(), row, "dist", "precision 8 is the largest that gives text");
  Ck(!k::FormatDistance(1.0, m2, 0).empty(), row, "dist", "precision 0 is the smallest that gives text");
  if (only_mode == nullptr) {
    Ck(k::FormatDistance(1.0, "decimal", 8) == "1.00000000", row, "dist", "precision 8 is the largest");
    Ck(k::FormatDistance(1.0, "decimal", 0) == "1", row, "dist", "precision 0 is the smallest");
  }
}

inline void CheckScalar(const char* row, const char* key, const std::vector<ScalarCase>& cases, double (*fn)(double, double)) {
  Ck(!cases.empty(), row, key, "the clause has cases");
  for (const ScalarCase& c : cases) {
    k::Settings s;
    Ck(s.Set(key, c.setting_text).ok, row, c.label, "the setting is accepted");
    const double got = fn(std::strtod(s.Get(key).c_str(), nullptr), c.other);
    Ck(Close(got, c.want), row, c.label, "got " + Num(got) + ", want " + Num(c.want));
  }
}

inline void CheckGrid(const char* row, const std::vector<GridCase>& cases) {
  Ck(!cases.empty(), row, "grid", "the clause has cases");
  for (const GridCase& c : cases) {
    k::Settings s;
    Ck(s.Set("grid.minor", c.divisions).ok, row, c.label, "the setting is accepted");
    const long d = std::atol(s.Get("grid.minor").c_str());
    Ck(k::GridLineCount(c.cells, d) == c.count, row, c.label, "line count " + std::to_string(k::GridLineCount(c.cells, d)) + ", want " + std::to_string(c.count));
    for (long i : c.major) Ck(k::IsMajorLine(i, d), row, c.label, "line " + std::to_string(i) + " is a major line");
    for (long i : c.minor) Ck(!k::IsMajorLine(i, d), row, c.label, "line " + std::to_string(i) + " is a minor line");
  }
}

inline void CheckAngle(const char* row, const char* key, const std::vector<AngleCase>& cases, bool compass) {
  Ck(!cases.empty(), row, key, "the clause has cases");
  for (const AngleCase& c : cases) {
    k::Settings s;
    Ck(s.Set(key, c.setting_text).ok, row, c.label, "the setting is accepted");
    const double deg = std::strtod(s.Get(key).c_str(), nullptr);
    const double x = compass ? k::CompassX(deg) : k::AngleX(deg);
    const double y = compass ? k::CompassY(deg) : k::AngleY(deg);
    Ck(Close(x, c.x), row, c.label, "x " + Num(x) + ", want " + Num(c.x));
    Ck(Close(y, c.y), row, c.label, "y " + Num(y) + ", want " + Num(c.y));
  }
}

inline void CheckList(const char* row, const std::vector<ListCase>& cases) {
  Ck(!cases.empty(), row, "list", "the clause has cases");
  for (const ListCase& c : cases) {
    k::Settings s;
    Ck(s.Set("linetype.segments", c.setting_text).ok, row, c.label, "the setting is accepted");
    Ck(s.Get("linetype.segments") == c.canon, row, c.label, "stored as " + s.Get("linetype.segments"));
    const double got = k::PatternLength(s.Get("linetype.segments"));
    Ck(Close(got, c.want), row, c.label, "length " + Num(got) + ", want " + Num(c.want));
  }
}

inline void CheckPixels(const char* row, const std::vector<PixelCase>& cases) {
  Ck(!cases.empty(), row, "pixels", "the clause has cases");
  for (const PixelCase& c : cases) {
    k::Settings s;
    Ck(s.Set("render.resolution", c.setting_text).ok, row, c.label, "the setting is accepted");
    const std::vector<double> wh = k::Numbers(s.Get("render.resolution"));
    Ck(wh.size() == 2, row, c.label, "two numbers");
    if (wh.size() != 2) continue;
    const long got = k::PixelCount(static_cast<long>(wh[0]), static_cast<long>(wh[1]));
    Ck(got == c.pixels, row, c.label, "pixels " + std::to_string(got) + ", want " + std::to_string(c.pixels));
  }
}

inline void CheckCamera(const char* row, const std::vector<PointCase>& cases) {
  Ck(!cases.empty(), row, "camera", "the clause has cases");
  for (const PointCase& c : cases) {
    k::Settings s;
    Ck(s.Set("camera.location", c.location).ok && s.Set("camera.target", c.target).ok, row, c.label, "the settings are accepted");
    const double got = k::PointDistance(s.Get("camera.location"), s.Get("camera.target"));
    Ck(Close(got, c.want), row, c.label, "distance " + Num(got) + ", want " + Num(c.want));
  }
}

}  // namespace fam_censusfortythree
