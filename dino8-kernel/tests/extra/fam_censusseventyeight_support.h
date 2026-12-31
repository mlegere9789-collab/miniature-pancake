// Shared checks of the census78 family: one function per clause kind, each looping over the cases of one Register row.
// Expected values are in data/fam_censusseventyeight_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/option_settings_census78.h"
#include "fam_censusseventyeight_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusseventyeight {

namespace k = dino8::kernel::optionsettings78;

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
}

inline void CheckRoundTrip(const char* row, const std::vector<KeyCase>& keys, const char* key) {
  const KeyCase* kc = FindKey(keys, key);
  Ck(kc != nullptr && kc->valid.size() >= 2 && !kc->invalid.empty(), row, key, "the key has samples");
  if (kc == nullptr) return;
  for (const Sample& sm : kc->valid) {
    k::Settings a;
    a.Set(key, sm.in);
    const std::string text = a.Save();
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
}

inline void CheckValueSave(const char* row, const std::vector<ValueCase>& values, const char* key, const char* value) {
  const ValueCase* vc = FindValue(values, key, value);
  Ck(vc != nullptr, row, value, "the oracle has the word");
  if (vc == nullptr) return;
  k::Settings s;
  s.Set(key, value);
  const std::string text = s.Save();
  bool found = false;
  for (const std::string& line : Lines(text)) {
    if (line == std::string(key) + "=" + value) found = true;
  }
  Ck(found, row, value, "the saved text has the line key=word");
  k::Settings t;
  t.Set(key, vc->start);
  Ck(k::Settings::Load(text, t).ok && t.Get(key) == value, row, value, "the word is back after a load");
  Ck(t.Save() == text, row, value, "the whole text is reproduced");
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
inline void CheckScalar(const char* row, const char* key, const std::vector<ScalarCase>& cases, double (*fn)(double, double)) {
  Ck(!cases.empty(), row, key, "the clause has cases");
  for (const ScalarCase& c : cases) {
    k::Settings s;
    Ck(s.Set(key, c.setting_text).ok, row, c.label, "the setting is accepted");
    const double got = fn(std::strtod(s.Get(key).c_str(), nullptr), c.other);
    Ck(Close(got, c.want), row, c.label, "got " + Num(got) + ", want " + Num(c.want));
  }
}

inline std::vector<std::string> AsStrings(const std::vector<const char*>& v) { return std::vector<std::string>(v.begin(), v.end()); }

// c6 of a visibility flag: the list of visible items of the group.
inline void CheckVisible(const char* row, const std::vector<VisibleCase>& cases, const std::vector<GroupCase>& groups, const char* key) {
  const VisibleCase* vc = nullptr;
  for (const VisibleCase& c : cases) {
    if (std::string(c.key) == key) vc = &c;
  }
  Ck(vc != nullptr && !vc->members.empty() && !groups.empty(), row, key, "the oracle has the flag");
  if (vc == nullptr) return;
  const std::string group = vc->group;
  k::Settings s;
  Ck(k::VisibleKeys(s, group) == AsStrings(vc->base), row, key, "the visible list at the defaults");
  Ck(s.Set(key, vc->flipped).ok, row, key, "the flip is accepted");
  Ck(k::VisibleKeys(s, group) == AsStrings(vc->after), row, key, "the visible list after the flip");
  for (const GroupCase& g : groups) {
    if (std::string(g.group) != group) Ck(k::VisibleKeys(s, g.group) == AsStrings(g.defaults), row, g.group, "another group is unchanged");
  }
  Ck(s.Undo() && k::VisibleKeys(s, group) == AsStrings(vc->base), row, key, "undo restores the list");
  Ck(s.Redo() && k::VisibleKeys(s, group) == AsStrings(vc->after), row, key, "redo returns the list");
  for (const char* m : vc->members) s.Set(m, "off");
  Ck(k::VisibleKeys(s, group).empty(), row, key, "all hidden gives an empty list");
  Ck(s.Set(key, "on").ok, row, key, "the item is shown");
  const std::vector<std::string> only = k::VisibleKeys(s, group);
  Ck(only.size() == 1 && only[0] == key, row, key, "only this item is visible");
  Ck(k::VisibleKeys(s, "no-such-group").empty() && k::VisibleKeys(s, "").empty(), row, key, "an unknown group has no items");
}

// c6 of the numeric effects: the setting is stored, its stored text is handed to the function with the inputs, and every wanted number is compared.
using NumFn = std::vector<double> (*)(const std::string&, const std::vector<double>&);
inline void CheckNum(const char* row, const char* key, const std::vector<NumCase>& cases, NumFn fn) {
  Ck(!cases.empty(), row, key, "the clause has cases");
  for (const NumCase& c : cases) {
    k::Settings s;
    Ck(s.Set(key, c.setting_text).ok, row, c.label, "the setting is accepted");
    const std::vector<double> got = fn(s.Get(key), c.in);
    Ck(got.size() == c.want.size(), row, c.label, "number of results");
    for (std::size_t i = 0; i < got.size() && i < c.want.size(); ++i) Ck(Close(got[i], c.want[i]), row, c.label, "result " + std::to_string(i) + " got " + Num(got[i]) + ", want " + Num(c.want[i]));
  }
}

inline void CheckMatch(const char* row, const char* key, const std::vector<MatchCase>& cases) {
  Ck(!cases.empty(), row, key, "the clause has cases");
  for (const MatchCase& c : cases) {
    k::Settings s;
    Ck(s.Set(key, c.setting_text).ok, row, c.label, "the setting is accepted");
    Ck(k::LayerNameMatches(s.Get(key), c.name, c.pattern) == c.want, row, c.label, "match result");
  }
  Ck(!k::LayerNameMatches("", "a", "a") && !k::LayerNameMatches("Contains", "a", "a") && !k::LayerNameMatches("contains ", "a", "a"), row, key, "an unknown mode matches nothing");
}

// The settings manager row. c1: a full state written (every entry set to its first accepted sample) and the defaults, as oracle texts, one line per entry
// in table order.
inline void CheckManagerExport(const char* row, const std::vector<KeyCase>& keys, const char* full_text, const char* default_text) {
  Ck(!keys.empty(), row, "manager", "the clause has cases");
  k::Settings s;
  for (const KeyCase& kc : keys) Ck(s.Set(kc.key, kc.valid[0].in).ok, row, kc.key, "accepted");
  Ck(s.Save() == full_text, row, "manager", "the saved text of the full state is the oracle text, one line per entry in table order");
  k::Settings fresh;
  Ck(fresh.Save() == default_text, row, "manager", "the saved text of the defaults is the oracle text");
  Ck(Lines(full_text).size() == k::kSpecCount, row, "manager", "one line per entry");
}

// c2: importing the exported text reproduces the state, in any line order, and a later line for one entry wins.
inline void CheckManagerImport(const char* row, const std::vector<KeyCase>& keys, const char* full_text, const char* default_text) {
  Ck(!keys.empty(), row, "manager", "the clause has cases");
  k::Settings t;
  Ck(k::Settings::Load(full_text, t).ok && t.Save() == full_text, row, "manager", "importing the exported text reproduces the state");
  Ck(t.UndoDepth() == 0 && t.RedoDepth() == 0, row, "manager", "an imported document has no history");
  const std::vector<std::string> ls = Lines(full_text);
  std::string rev;
  for (std::size_t i = ls.size(); i-- > 0;) rev += ls[i] + "\n";
  k::Settings u;
  Ck(k::Settings::Load(rev, u).ok && u.Save() == full_text, row, "manager", "the order of the lines does not matter");
  k::Settings v;
  Ck(k::Settings::Load(std::string(default_text) + keys[0].key + "=" + keys[0].valid[0].in + "\n", v).ok && v.Get(keys[0].key) == keys[0].valid[0].canon, row, "manager",
     "a later line wins over an earlier one");
}

// c3: importing the defaults text resets every entry that was changed before.
inline void CheckManagerDefaults(const char* row, const std::vector<KeyCase>& keys, const char* default_text) {
  Ck(!keys.empty(), row, "manager", "the clause has cases");
  k::Settings w;
  for (const KeyCase& kc : keys) w.Set(kc.key, kc.valid[0].in);
  Ck(w.Save() != default_text, row, "manager", "the changed state differs from the defaults");
  Ck(k::Settings::Load(default_text, w).ok && w.Save() == default_text, row, "manager", "importing the defaults resets every entry");
}

// c6, groups of option switches: with every switch of the group on, the list holds exactly those switches in table order (other kinds of entry
// of the group, numbers and words, never appear), and with all of them off it is empty.
inline void CheckProbes(const char* row, const std::vector<GroupCase>& probes) {
  Ck(!probes.empty(), row, "probes", "the clause has cases");
  for (const GroupCase& g : probes) {
    k::Settings s;
    Ck(k::VisibleKeys(s, g.group).empty(), row, g.group, "no switch of the group is on at the defaults");
    for (const char* sw : g.defaults) Ck(s.Set(sw, "on").ok, row, sw, "the switch is accepted");
    Ck(k::VisibleKeys(s, g.group) == AsStrings(g.defaults), row, g.group, "every switch on: exactly the switches of the group in table order");
    s.Set(g.defaults.back(), "off");
    Ck(k::VisibleKeys(s, g.group).size() + 1 == g.defaults.size(), row, g.group, "one switch off: one fewer");
  }
}

}  // namespace fam_censusseventyeight
