// Shared checks of the census165 family: one function per clause of one Register row. Expected values are in
// data/fam_censusonehundredsixtyfive_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/settings_reset_censusonehundredsixtyfive.h"
#include "data/fam_censusonehundredsixtyfive_data.h"
#include "fam_censusonehundredsixtyfive_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusonehundredsixtyfive {

namespace ms = dino8::kernel::settingsresetcensusonehundredsixtyfive;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

// A short printable label for an offered text (the long ones are cut).
inline std::string Short(const std::string& s) {
  std::string out;
  for (char ch : s.substr(0, 24)) out += (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) >= 0x7f) ? '?' : ch;
  return out + (s.size() > 24 ? "..." : "");
}

inline std::vector<std::string> Lines(const std::string& text) {
  std::vector<std::string> out;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t nl = text.find('\n', pos);
    if (nl == std::string::npos) nl = text.size();
    out.push_back(text.substr(pos, nl - pos));
    pos = nl + 1;
  }
  return out;
}

inline const Declared* FindDeclared(const std::string& key) {
  for (const Declared& d : k_declared)
    if (key == d.key) return &d;
  return nullptr;
}

inline const RowCase& RowFor(const char* row) {
  for (const RowCase& c : k_rows)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a row case").c_str());
  return k_rows.front();
}

// the first accepted text whose canonical spelling is not the default
inline std::pair<std::string, std::string> Alt(const RowCase& c) {
  for (const auto& a : c.accept)
    if (std::string(a.second) != c.def) return {a.first, a.second};
  return {"", ""};
}

inline bool Has(const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; }

inline char KindLetter(ms::Kind k) {
  switch (k) {
    case ms::Kind::Switch: return 'b';
    case ms::Kind::Choice: return 'c';
    case ms::Kind::Whole: return 'i';
    case ms::Kind::Real: return 'r';
    case ms::Kind::Colour: return 'k';
    case ms::Kind::Text: return 't';
  }
  return '?';
}

inline void CheckDeclared(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  ms::Model m;
  Ck(ms::Registry().size() == all.size(), row, "count", "the registry holds exactly the declared settings, " + std::to_string(all.size()));
  const ms::Spec* sp = ms::FindSpec(c.key);
  Ck(sp != nullptr, row, c.key, "the setting is declared");
  if (sp) {
    Ck(KindLetter(sp->kind) == c.kind, row, c.key, std::string("kind letter ") + c.kind);
    Ck(sp->def == c.def, row, c.key, "default " + std::string(c.def) + ", got " + sp->def);
    Ck(sp->words.size() == c.words.size(), row, c.key, "the declared word list holds " + std::to_string(c.words.size()) + " words, got " + std::to_string(sp->words.size()));
    for (size_t i = 0; i < sp->words.size() && i < c.words.size(); ++i) Ck(sp->words[i] == c.words[i], row, c.key, "declared word " + std::to_string(i) + " is " + c.words[i] + ", got " + sp->words[i]);
  }
  Ck(ms::FindSpec(std::string(c.key) + "x") == nullptr, row, c.key, "a longer key is not declared");
  Ck(ms::FindSpec(std::string(c.key).substr(1)) == nullptr, row, c.key, "a shorter key is not declared");
  Ck(m.Has(c.key) && !m.Has("nosuch.key"), row, c.key, "a new model has the setting and no unknown one");
  Ck(m.Get(c.key) == c.def, row, c.key, "a new model holds the default " + std::string(c.def) + ", got " + m.Get(c.key));
  Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, c.key, "a new model has empty lists");
  const std::vector<std::string> lines = Lines(m.Save());
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    Ck(lines[i] == std::string(all[i].key) + "=" + all[i].def, row, all[i].key, "saved line " + std::to_string(i) + " is key=default in key order, got " + lines[i]);
    const ms::Spec* other = ms::FindSpec(all[i].key);
    Ck(other && KindLetter(other->kind) == all[i].kind && other->def == all[i].def, row, all[i].key, "kind and default of every declared setting");
  }
}

inline void CheckAccepts(const char* row) {
  const RowCase& c = RowFor(row);
  for (const auto& a : c.accept) {
    ms::Model m;
    std::string msg;
    const bool ok = m.Set(c.key, a.first, msg);
    Ck(ok, row, Short(a.first).c_str(), "the text is accepted: " + msg);
    Ck(m.Get(c.key) == a.second, row, Short(a.first).c_str(), "stored as " + std::string(a.second) + ", got " + m.Get(c.key));
    if (c.kind == 'i' || c.kind == 'r') Ck(m.Number(c.key) == std::strtod(a.second, nullptr), row, Short(a.first).c_str(), "the number read back equals the stored text");
    Ck(Has(m.Save(), std::string(c.key) + "=" + a.second + "\n"), row, Short(a.first).c_str(), "the saved text carries the canonical line");
    const size_t depth = std::string(a.second) == c.def ? 0 : 1;
    Ck(m.UndoDepth() == depth, row, Short(a.first).c_str(), "the undo list holds " + std::to_string(depth) + " entries");
  }
}

inline void CheckRefuses(const char* row) {
  const RowCase& c = RowFor(row);
  const auto alt = Alt(c);
  for (int from_alt = 0; from_alt < 2; ++from_alt) {
    for (const std::string& r : c.refuse) {
      ms::Model m;
      std::string msg, msg2;
      if (from_alt) Ck(m.Set(c.key, alt.first, msg2), row, "alt", "the alternative value is accepted first");
      const std::string before = m.Get(c.key);
      const std::string save_before = m.Save();
      const size_t depth = m.UndoDepth();
      const bool ok = m.Set(c.key, r, msg);
      const std::string label = "refused text #" + Short(r);
      Ck(!ok, row, label.c_str(), "the text is refused");
      Ck(Has(msg, c.key), row, label.c_str(), "the message names the setting, got '" + msg + "'");
      Ck(m.Get(c.key) == before, row, label.c_str(), "the stored value is unchanged");
      Ck(m.Save() == save_before, row, label.c_str(), "the saved text is unchanged");
      Ck(m.UndoDepth() == depth && m.RedoDepth() == 0, row, label.c_str(), "the lists are unchanged");
    }
  }
  // refusals made while redo entries are pending: Set alt, Set other, Undo, then the refused text; nothing may change and Redo must still work
  std::string other_text, other_canon;
  for (const auto& a : c.accept)
    if (std::string(a.second) != alt.second) { other_text = a.first; other_canon = a.second; break; }
  Ck(!other_canon.empty() || c.kind == 't', row, "pending", "a second accepted value exists for the pending-redo case");
  for (int unknown = 0; unknown < 2; ++unknown) {
    for (const std::string& r : c.refuse) {
      if (unknown && &r != &c.refuse.front()) break;
      ms::Model m;
      std::string msg, m1;
      Ck(m.Set(c.key, alt.first, m1) && m.Set(c.key, other_text, m1) && m.Undo(), row, "pending", "set alt, set other, undo");
      const std::string label = std::string(unknown ? "unknown key" : "refused text #" + Short(r)) + " with redo pending";
      const std::string save_before = m.Save();
      const bool ok = unknown ? m.Set("nosuch.key", "1", msg) : m.Set(c.key, r, msg);
      Ck(!ok, row, label.c_str(), "the text is refused");
      Ck(m.UndoDepth() == 1 && m.RedoDepth() == 1, row, label.c_str(), "the undo list holds 1 entry and the redo list holds 1 entry, got " + std::to_string(m.UndoDepth()) + " and " + std::to_string(m.RedoDepth()));
      Ck(m.Get(c.key) == alt.second, row, label.c_str(), "the stored value is still " + alt.second + ", got " + m.Get(c.key));
      Ck(m.Save() == save_before, row, label.c_str(), "the saved text is unchanged");
      Ck(m.Redo() && m.Get(c.key) == other_canon, row, label.c_str(), "redo still applies the pending change, value " + other_canon + ", got " + m.Get(c.key));
      Ck(m.UndoDepth() == 2 && m.RedoDepth() == 0, row, label.c_str(), "after the redo the undo list holds 2 entries and the redo list none");
    }
  }
  ms::Model m;
  std::string msg;
  Ck(!m.Set("nosuch.key", "1", msg) && Has(msg, "nosuch.key"), row, "unknown", "a key that is not declared is refused with a message naming it");
  Ck(!m.Set(std::string(c.key) + "x", "1", msg), row, "longer", "a longer key is refused");
}

inline void CheckSaveReload(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  const auto alt = Alt(c);
  ms::Model m;
  std::string msg;
  Ck(m.Set(c.key, alt.first, msg), row, "alt", "the alternative value is accepted");
  const std::string text = m.Save();
  const std::vector<std::string> lines = Lines(text);
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    const std::string want = std::string(all[i].key) + "=" + (std::string(all[i].key) == c.key ? alt.second : std::string(all[i].def));
    Ck(lines[i] == want, row, all[i].key, "saved line " + want + ", got " + lines[i]);
  }
  ms::Model back;
  Ck(back.Load(text) == 0, row, "load", "the saved text loads without a bad line");
  Ck(back.Get(c.key) == alt.second, row, "load", "the value comes back as " + alt.second + ", got " + back.Get(c.key));
  Ck(back.UndoDepth() == 0 && back.RedoDepth() == 0, row, "load", "a loaded model starts with empty lists");
  Ck(back.Save() == text, row, "load", "the loaded model saves the same text");
}

inline void CheckLoad(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  const auto alt = Alt(c);
  for (const LoadCase& l : c.loads) {
    ms::Model m;
    std::string msg;
    Ck(m.Set(c.key, alt.first, msg), row, "prepare", "the alternative value is set before loading");
    const int bad = m.Load(l.text);
    const std::string label = "text " + Short(l.text);
    Ck(bad == l.bad, row, label.c_str(), "bad lines " + std::to_string(l.bad) + ", got " + std::to_string(bad));
    Ck(m.Get(c.key) == l.value, row, label.c_str(), "value " + std::string(l.value) + ", got " + m.Get(c.key));
    Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, label.c_str(), "the lists are empty after a load");
    for (const Declared& d : all)
      if (std::string(d.key) != c.key) Ck(m.Get(d.key) == d.def, row, d.key, "every other setting is at its default after a load");
  }
}

inline void CheckUndoRedo(const char* row) {
  const RowCase& c = RowFor(row);
  ms::Model m;
  int n = 0;
  for (const Step& s : c.script) {
    const std::string label = "step " + std::to_string(n++);
    bool ok = false;
    std::string msg;
    if (s.op == 'S') ok = m.Set(c.key, s.text, msg);
    else if (s.op == 'U') ok = m.Undo();
    else ok = m.Redo();
    Ck(ok == s.ok, row, label.c_str(), std::string("result ") + (s.ok ? "true" : "false"));
    Ck(m.Get(c.key) == s.value, row, label.c_str(), "value " + std::string(s.value) + ", got " + m.Get(c.key));
    Ck(m.UndoDepth() == static_cast<size_t>(s.undo_depth), row, label.c_str(), "undo depth " + std::to_string(s.undo_depth) + ", got " + std::to_string(m.UndoDepth()));
    Ck(m.RedoDepth() == static_cast<size_t>(s.redo_depth), row, label.c_str(), "redo depth " + std::to_string(s.redo_depth) + ", got " + std::to_string(m.RedoDepth()));
  }
}

inline std::string DefaultSave() {
  std::string out;
  for (const Declared& d : k_declared) out += std::string(d.key) + "=" + d.def + "\n";
  return out;
}

// the expected changed listing of a model in which the named settings hold the given non-default values (key order, as the declared table is sorted)
inline std::string ListLineOf(const Declared& d, const std::string& value) { return std::string(d.key) + " = " + value + (value == d.def ? std::string() : " (default " + std::string(d.def) + ")") + "\n"; }

inline void CheckDescribe(const char* row) {
  const RowCase& c = RowFor(row);
  Ck(ms::Model::Describe(c.key) == c.desc, row, c.key, "the rule text is '" + std::string(c.desc) + "', got '" + ms::Model::Describe(c.key) + "'");
  for (const Declared& d : k_declared) Ck(ms::Model::Describe(d.key) == d.desc, row, d.key, "the rule text is '" + std::string(d.desc) + "', got '" + ms::Model::Describe(d.key) + "'");
  Ck(ms::Model::Describe("nosuch.key").empty(), row, "unknown", "a key that is not declared has an empty rule text");
  Ck(ms::Model::Describe(std::string(c.key) + "x").empty() && ms::Model::Describe(std::string(c.key).substr(1)).empty(), row, "unknown", "neighbouring spellings of the key have an empty rule text");
}

inline void CheckListing(const char* row) {
  const RowCase& c = RowFor(row);
  const auto alt = Alt(c);
  ms::Model m;
  std::string expect;
  for (const Declared& d : k_declared) expect += ListLineOf(d, d.def);
  Ck(m.Listing() == expect, row, "listing", "a new model lists every setting at its default, key order");
  Ck(m.ChangedListing().empty(), row, "listing", "a new model has an empty changed listing");
  Ck(m.ListLine(c.key) == std::string(c.key) + " = " + c.def + "\n", row, c.key, "a setting at its default is listed without a default note");
  Ck(m.ListLine("nosuch.key").empty(), row, "unknown", "a key that is not declared has no line");
  std::string msg;
  Ck(m.Set(c.key, alt.first, msg) && m.Set(c.other_key, c.other_text, msg), row, "set", "both settings accept their alternative values");
  expect.clear();
  std::string changed;
  for (const Declared& d : k_declared) {
    std::string v = d.def;
    if (std::string(d.key) == c.key) v = alt.second;
    if (std::string(d.key) == c.other_key) v = c.other_canon;
    expect += ListLineOf(d, v);
    if (v != d.def) changed += ListLineOf(d, v);
  }
  Ck(m.Listing() == expect, row, "listing", "the listing shows the two changed values with their defaults");
  Ck(m.ChangedListing() == changed, row, "listing", "the changed listing holds exactly the two changed settings");
  Ck(m.ListLine(c.key) == std::string(c.key) + " = " + alt.second + " (default " + c.def + ")\n", row, c.key, "a changed setting is listed with its default");
  Ck(m.Set(c.key, c.def, msg), row, "set", "the default text is accepted");
  Ck(m.ListLine(c.key) == std::string(c.key) + " = " + c.def + "\n", row, c.key, "a setting set back to its default is listed without a note");
  Ck(m.ChangedListing() == ListLineOf(*FindDeclared(c.other_key), c.other_canon), row, "listing", "only the other setting is still changed");
}

inline void CheckResetScript(const char* row) {
  const RowCase& c = RowFor(row);
  ms::Model m;
  int n = 0;
  for (const ResetStep& s : c.reset_script) {
    const std::string label = "step " + std::to_string(n++);
    bool ok = false;
    int count = 0;
    std::string msg;
    const std::string key = s.who == 'K' ? c.key : (s.who == 'O' ? c.other_key : "nosuch.key");
    if (s.op == 'S') ok = m.Set(key, s.text, msg);
    else if (s.op == 'O') ok = m.ResetOne(key, msg);
    else if (s.op == 'A') { count = m.ResetAll(); ok = true; }
    else if (s.op == 'U') ok = m.Undo();
    else ok = m.Redo();
    Ck(ok == s.ok, row, label.c_str(), std::string("result ") + (s.ok ? "true" : "false"));
    if (s.op == 'O' && !s.ok) Ck(Has(msg, "nosuch.key"), row, label.c_str(), "the refusal names the key, got '" + msg + "'");
    if (s.op == 'A') Ck(count == s.count, row, label.c_str(), "reset of all changed " + std::to_string(s.count) + " settings, got " + std::to_string(count));
    Ck(m.Get(c.key) == s.value_key, row, label.c_str(), "value of the key " + std::string(s.value_key) + ", got " + m.Get(c.key));
    Ck(m.Get(c.other_key) == s.value_other, row, label.c_str(), "value of the other key " + std::string(s.value_other) + ", got " + m.Get(c.other_key));
    Ck(m.UndoDepth() == static_cast<size_t>(s.undo_depth), row, label.c_str(), "undo depth " + std::to_string(s.undo_depth) + ", got " + std::to_string(m.UndoDepth()));
    Ck(m.RedoDepth() == static_cast<size_t>(s.redo_depth), row, label.c_str(), "redo depth " + std::to_string(s.redo_depth) + ", got " + std::to_string(m.RedoDepth()));
    Ck(m.ChangedListing() == s.changed, row, label.c_str(), "changed listing '" + std::string(s.changed) + "', got '" + m.ChangedListing() + "'");
  }
  // every other setting stayed at its default through the whole script
  for (const Declared& d : k_declared)
    if (std::string(d.key) != c.key && std::string(d.key) != c.other_key) Ck(m.Get(d.key) == d.def, row, d.key, "a setting the script never touched is at its default");
}

inline void CheckResetAfterLoad(const char* row) {
  const RowCase& c = RowFor(row);
  for (const ResetLoad& l : c.reset_loads) {
    ms::Model m;
    std::string msg;
    const std::string label = "text " + Short(l.text);
    Ck(m.Set(c.key, Alt(c).first, msg), row, label.c_str(), "prepare: a change before the load");
    Ck(m.Load(l.text) == l.bad, row, label.c_str(), "bad lines " + std::to_string(l.bad));
    Ck(m.ChangedListing() == l.changed_loaded, row, label.c_str(), "changed listing after the load '" + std::string(l.changed_loaded) + "', got '" + m.ChangedListing() + "'");
    Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, label.c_str(), "the lists are empty after the load");
    Ck(m.ResetOne(c.key, msg), row, label.c_str(), "the reset of the key is accepted");
    Ck(m.ChangedListing() == l.changed_after_one, row, label.c_str(), "changed listing after the reset of the key '" + std::string(l.changed_after_one) + "', got '" + m.ChangedListing() + "'");
    Ck(m.UndoDepth() == static_cast<size_t>(l.depth_one) && m.RedoDepth() == 0, row, label.c_str(), "undo depth after the reset " + std::to_string(l.depth_one));
    Ck(m.ResetAll() == l.all_count, row, label.c_str(), "the reset of all changed " + std::to_string(l.all_count) + " settings");
    Ck(m.ChangedListing().empty() && m.Save() == DefaultSave(), row, label.c_str(), "after the reset of all the saved text is the all-default text");
    Ck(m.UndoDepth() == static_cast<size_t>(l.depth_all), row, label.c_str(), "undo depth after the reset of all " + std::to_string(l.depth_all));
    while (m.Undo()) {
    }
    Ck(m.ChangedListing() == l.changed_undone, row, label.c_str(), "after all undos the changed listing is the loaded one");
    Ck(m.UndoDepth() == 0 && m.RedoDepth() == static_cast<size_t>(l.depth_all), row, label.c_str(), "all steps are pending for redo after the undos");
  }
}


// Reset of all with three or more changed settings (the run of three neighbouring settings that starts at the row's key, and the sweep over every
// setting): the count, the changed listing, ONE undo step that restores every value, one redo that resets them all again. With after_load the
// changed state is first written by Load of the saved text instead of the public Set.
inline void CheckResetMany(const char* row, bool after_load) {
  const RowCase& c = RowFor(row);
  int seen = 0;
  for (const ManyCase& mc : k_many) {
    if (std::string(mc.name) != "*" && std::string(mc.name) != c.key) continue;
    ++seen;
    const std::string label = std::string(after_load ? "loaded " : "set ") + mc.name;
    const int n = static_cast<int>(mc.items.size());
    ms::Model m;
    std::string msg;
    if (after_load) {
      Ck(m.Load(mc.saved) == 0, row, label.c_str(), "the saved text of the changed state loads without a bad line");
      Ck(m.UndoDepth() == 0, row, label.c_str(), "the load leaves no undo step");
    } else {
      for (const ManyItem& it : mc.items) {
        Ck(m.Set(it.key, it.text, msg), row, label.c_str(), std::string("accepted: ") + it.key);
        Ck(m.Get(it.key) == it.canon, row, label.c_str(), std::string("stored as ") + it.canon + ", got " + m.Get(it.key));
      }
      Ck(m.UndoDepth() == static_cast<size_t>(n), row, label.c_str(), "one undo step per set");
    }
    const size_t before_depth = m.UndoDepth();
    Ck(m.ChangedListing() == mc.changed, row, label.c_str(), "the changed listing holds exactly the " + std::to_string(n) + " changed settings");
    Ck(m.Save() == mc.saved, row, label.c_str(), "the saved text of the changed state");
    const int count = m.ResetAll();
    Ck(count == n, row, label.c_str(), "reset of all reports " + std::to_string(n) + " changed settings, got " + std::to_string(count));
    Ck(m.ChangedListing().empty(), row, label.c_str(), "nothing is changed after the reset of all");
    Ck(m.Save() == DefaultSave(), row, label.c_str(), "after the reset of all the saved text is the all-default text");
    Ck(m.UndoDepth() == before_depth + 1 && m.RedoDepth() == 0, row, label.c_str(), "the reset of all is one single step");
    Ck(m.ResetAll() == 0 && m.UndoDepth() == before_depth + 1, row, label.c_str(), "a second reset of all changes nothing and adds no step");
    Ck(m.Undo(), row, label.c_str(), "one undo is possible");
    Ck(m.Save() == mc.saved && m.ChangedListing() == mc.changed, row, label.c_str(), "one undo puts every one of the " + std::to_string(n) + " values back");
    Ck(m.UndoDepth() == before_depth && m.RedoDepth() == 1, row, label.c_str(), "after the undo one step is pending for redo");
    for (const ManyItem& it : mc.items) Ck(m.Get(it.key) == it.canon, row, label.c_str(), std::string("restored value of ") + it.key);
    Ck(m.Redo(), row, label.c_str(), "one redo is possible");
    Ck(m.Save() == DefaultSave() && m.ChangedListing().empty(), row, label.c_str(), "one redo resets every value again");
    Ck(m.UndoDepth() == before_depth + 1 && m.RedoDepth() == 0, row, label.c_str(), "after the redo the lists are as after the reset");
  }
  Ck(seen == 2, row, "many", "the run of three and the sweep both exist for the row");
}

}  // namespace fam_censusonehundredsixtyfive
