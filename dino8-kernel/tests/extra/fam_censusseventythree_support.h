// Shared checks of the census73 family: one function per clause of one Register row. Expected values are in
// data/fam_censusseventythree_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/ui_preferences_table.h"
#include "data/fam_censusseventythree_data.h"
#include "fam_censusseventythree_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusseventythree {

namespace ms = dino8::kernel::modelsettings;
namespace up = dino8::kernel::uipreferences;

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
  up::PreferenceModel m;
  Ck(up::PreferenceRegistry().size() == all.size(), row, "count", "the registry holds exactly the declared settings, " + std::to_string(all.size()));
  const ms::Spec* sp = up::FindPreference(c.key);
  Ck(sp != nullptr, row, c.key, "the setting is declared");
  if (sp) {
    Ck(KindLetter(sp->kind) == c.kind, row, c.key, std::string("kind letter ") + c.kind);
    Ck(sp->def == c.def, row, c.key, "default " + std::string(c.def) + ", got " + sp->def);
  }
  Ck(up::FindPreference(std::string(c.key) + "x") == nullptr, row, c.key, "a longer key is not declared");
  Ck(up::FindPreference(std::string(c.key).substr(1)) == nullptr, row, c.key, "a shorter key is not declared");
  Ck(m.Has(c.key) && !m.Has("nosuch.key"), row, c.key, "a new model has the setting and no unknown one");
  Ck(m.Get(c.key) == c.def, row, c.key, "a new model holds the default " + std::string(c.def) + ", got " + m.Get(c.key));
  Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, c.key, "a new model has empty lists");
  const std::vector<std::string> lines = Lines(m.Save());
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    Ck(lines[i] == std::string(all[i].key) + "=" + all[i].def, row, all[i].key, "saved line " + std::to_string(i) + " is key=default in key order, got " + lines[i]);
    const ms::Spec* other = up::FindPreference(all[i].key);
    Ck(other && KindLetter(other->kind) == all[i].kind && other->def == all[i].def, row, all[i].key, "kind and default of every declared setting");
  }
}

inline void CheckAccepts(const char* row) {
  const RowCase& c = RowFor(row);
  for (const auto& a : c.accept) {
    up::PreferenceModel m;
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
    for (const char* r : c.refuse) {
      up::PreferenceModel m;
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
  up::PreferenceModel m;
  std::string msg;
  Ck(!m.Set("nosuch.key", "1", msg) && Has(msg, "nosuch.key"), row, "unknown", "a key that is not declared is refused with a message naming it");
  Ck(!m.Set(std::string(c.key) + "x", "1", msg), row, "longer", "a longer key is refused");
}

inline void CheckSaveReload(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  const auto alt = Alt(c);
  up::PreferenceModel m;
  std::string msg;
  Ck(m.Set(c.key, alt.first, msg), row, "alt", "the alternative value is accepted");
  const std::string text = m.Save();
  const std::vector<std::string> lines = Lines(text);
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    const std::string want = std::string(all[i].key) + "=" + (std::string(all[i].key) == c.key ? alt.second : std::string(all[i].def));
    Ck(lines[i] == want, row, all[i].key, "saved line " + want + ", got " + lines[i]);
  }
  up::PreferenceModel back;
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
    up::PreferenceModel m;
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
  up::PreferenceModel m;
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


// ------------------------------------------------------------------------------------------------------------ shortcut table checks

inline const ShortRow& ShortFor(const char* row) {
  for (const ShortRow& c : k_short_rows)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a shortcut case").c_str());
  return k_short_rows.front();
}

inline std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
  return s.substr(a, b - a);
}

inline bool Same(const std::vector<std::string>& got, const std::vector<const char*>& want) {
  if (got.size() != want.size()) return false;
  for (size_t i = 0; i < got.size(); ++i)
    if (got[i] != want[i]) return false;
  return true;
}

inline std::string Join(const std::vector<std::string>& v) {
  std::string s;
  for (const std::string& x : v) s += x + ";";
  return s;
}

// which parts of a step are asserted (a script is always run in full so the state follows)
enum Part { kOk = 1, kRefusal = 2, kUndoSteps = 4, kBindOk = 8, kSaved = 16, kAll = 31 };

inline void RunSteps(const char* row, const std::vector<SStep>& steps, up::ShortcutTable& t, int parts) {
  int n = 0;
  for (const SStep& s : steps) {
    const std::string label = "step " + std::to_string(n++);
    bool ok = false;
    std::string msg;
    if (s.op == 'B') ok = t.Bind(s.chord, s.command, msg);
    else if (s.op == 'X') ok = t.Unbind(s.chord, msg);
    else if (s.op == 'U') ok = t.Undo();
    else ok = t.Redo();
    const bool undoredo = s.op == 'U' || s.op == 'R';
    const bool bind_ok = s.op == 'B' && s.ok;
    if ((parts & kOk) || ((parts & kUndoSteps) && undoredo) || ((parts & kBindOk) && bind_ok) || ((parts & kRefusal) && !s.ok && !undoredo))
      Ck(ok == s.ok, row, label.c_str(), std::string("result ") + (s.ok ? "true" : "false") + " for " + Short(s.chord) + " " + s.command);
    if ((parts & kRefusal) && !s.ok && !undoredo) {
      Ck(Has(msg, s.has1), row, label.c_str(), "the message holds '" + std::string(s.has1) + "', got '" + msg + "'");
      Ck(Has(msg, s.has2), row, label.c_str(), "the message holds '" + std::string(s.has2) + "', got '" + msg + "'");
      Ck(!msg.empty(), row, label.c_str(), "a refusal gives a message");
    }
    if ((parts & kAll) == kAll || (parts & (kUndoSteps | kBindOk))) {
      Ck(t.Count() == static_cast<size_t>(s.count), row, label.c_str(), "table size " + std::to_string(s.count) + ", got " + std::to_string(t.Count()));
      Ck(t.UndoDepth() == static_cast<size_t>(s.undo_depth), row, label.c_str(), "undo depth " + std::to_string(s.undo_depth) + ", got " + std::to_string(t.UndoDepth()));
      Ck(t.RedoDepth() == static_cast<size_t>(s.redo_depth), row, label.c_str(), "redo depth " + std::to_string(s.redo_depth) + ", got " + std::to_string(t.RedoDepth()));
      if (std::string(s.probe) != "") Ck(t.Lookup(s.probe) == s.probe_value, row, label.c_str(), "lookup of " + Short(s.probe) + " is '" + std::string(s.probe_value) + "', got '" + t.Lookup(s.probe) + "'");
    }
    if (parts & kSaved) Ck(t.Save() == s.saved, row, label.c_str(), "saved text after the step is " + std::string(s.saved) + ", got " + t.Save());
  }
}

inline void CheckDefault(const char* row) {
  const ShortRow& c = ShortFor(row);
  up::ShortcutTable t;
  Ck(t.Count() == k_default_count, row, "count", "a new table holds " + std::to_string(k_default_count) + " bindings, got " + std::to_string(t.Count()));
  Ck(t.Save() == k_default_saved, row, "saved", "a new table saves the default text, got " + t.Save());
  Ck(t.UndoDepth() == 0 && t.RedoDepth() == 0, row, "lists", "a new table has empty lists");
  Ck(t.Lookup(c.chord) == c.command, row, c.chord, "the default chord finds " + std::string(c.command));
  for (const SPair& l : c.lookups) Ck(t.Lookup(l.a) == l.b, row, Short(l.a).c_str(), "lookup finds '" + std::string(l.b) + "', got '" + t.Lookup(l.a) + "'");
  Ck(Same(t.ChordsOf(c.command), c.chords_of), row, c.command, "the chords of the command are " + Join(t.ChordsOf(c.command)));
  const std::vector<std::string>& cmds = up::ShortcutCommands();
  Ck(cmds == k_commands, row, "commands", "the declared command ids are the oracle's list");
  Ck(up::KeyNames() == k_keys, row, "keys", "the declared key names are the oracle's list");
  for (const std::string& id : k_commands) Ck(up::IsCommand(id), row, id.c_str(), "a declared command is known");
  Ck(!up::IsCommand("") && !up::IsCommand(std::string(c.command) + "x") && !up::IsCommand(std::string(c.command).substr(1)), row, "unknown", "near misses of a command id are not commands");
}

inline void CheckParse(const char* row) {
  const ShortRow& c = ShortFor(row);
  for (const SPair& a : c.accept) {
    up::Chord ch;
    std::string msg, canon;
    Ck(up::ParseChord(a.a, ch, msg), row, Short(a.a).c_str(), "the chord text is accepted: " + msg);
    Ck(up::FormatChord(ch) == a.b, row, Short(a.a).c_str(), "canonical spelling " + std::string(a.b) + ", got " + up::FormatChord(ch));
    Ck(up::CanonicalChord(a.a, canon, msg) && canon == a.b, row, Short(a.a).c_str(), "the canonical chord is " + std::string(a.b));
    up::ShortcutTable t;
    std::string m2;
    Ck(t.Bind(a.a, c.command, m2), row, Short(a.a).c_str(), "binding the held command through this spelling is accepted");
    Ck(t.UndoDepth() == 0 && t.Save() == k_default_saved, row, Short(a.a).c_str(), "no entry and no change for the existing binding");
  }
  for (const char* r : c.refuse) {
    up::Chord ch;
    std::string msg, canon;
    const std::string label = "refused #" + Short(r);
    Ck(!up::ParseChord(r, ch, msg), row, label.c_str(), "the chord text is refused");
    Ck(Has(msg, "shortcut '" + Trim(r) + "'"), row, label.c_str(), "the message names the text, got '" + msg + "'");
    Ck(!up::CanonicalChord(r, canon, msg), row, label.c_str(), "no canonical spelling");
    up::ShortcutTable t;
    std::string m2;
    Ck(!t.Bind(r, c.command, m2) && !m2.empty(), row, label.c_str(), "binding it is refused with a message");
    Ck(!t.Unbind(r, m2), row, label.c_str(), "unbinding it is refused");
    Ck(t.Lookup(r).empty() && t.Save() == k_default_saved && t.UndoDepth() == 0, row, label.c_str(), "the table is unchanged");
  }
  up::Chord ch;
  std::string msg;
  Ck(up::ParseChord(c.chord, ch, msg) && up::FormatChord(ch) == c.chord, row, c.chord, "the default chord is canonical");
}

inline void CheckConflict(const char* row) {
  const ShortRow& c = ShortFor(row);
  up::ShortcutTable t;
  RunSteps(row, c.conflict, t, kAll);
}

inline void CheckRebind(const char* row) {
  const ShortRow& c = ShortFor(row);
  up::ShortcutTable t;
  RunSteps(row, c.rebind, t, kAll);
}

inline void CheckShortSave(const char* row) {
  const ShortRow& c = ShortFor(row);
  std::string msg;
  up::ShortcutTable t;
  Ck(t.Unbind(c.chord, msg) && t.Bind(c.alt, c.other, msg) && t.Bind(c.chord, c.other, msg), row, "state", "the state is reached");
  Ck(t.Save() == c.state_saved, row, "saved", "saved text " + std::string(c.state_saved) + ", got " + t.Save());
  up::ShortcutTable back;
  Ck(back.Load(c.state_saved) == 0, row, "load", "the saved text loads without a bad line");
  Ck(back.Save() == c.state_saved, row, "load", "the loaded table saves the same text");
  Ck(back.UndoDepth() == 0 && back.RedoDepth() == 0, row, "load", "a loaded table starts with empty lists");
  Ck(back.Lookup(c.chord) == c.other && back.Lookup(c.alt) == c.other, row, "load", "the loaded bindings answer lookups");
  up::ShortcutTable t2;
  Ck(t2.Unbind(c.chord, msg) && t2.Bind(c.alt, c.command, msg) && t2.Bind(c.alt, c.command, msg), row, "state2", "the second state is reached");
  Ck(t2.Save() == c.state2_saved && t2.UndoDepth() == 2, row, "saved2", "saved text " + std::string(c.state2_saved) + ", got " + t2.Save());
  for (const SLoad& l : c.loads) {
    const std::string label = "text " + Short(l.text);
    up::ShortcutTable m;
    Ck(m.Bind(c.alt, c.other, msg) && m.Unbind(c.chord, msg), row, label.c_str(), "changes before loading");
    const int bad = m.Load(l.text);
    Ck(bad == l.bad, row, label.c_str(), "bad lines " + std::to_string(l.bad) + ", got " + std::to_string(bad));
    Ck(m.Save() == l.saved, row, label.c_str(), "saved text " + std::string(l.saved) + ", got " + m.Save());
    Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, label.c_str(), "the lists are empty after a load");
    Ck(!m.Undo() && !m.Redo(), row, label.c_str(), "nothing to undo or redo after a load");
  }
}

inline void CheckShortUndo(const char* row) {
  const ShortRow& c = ShortFor(row);
  up::ShortcutTable t;
  RunSteps(row, c.undo, t, kAll);
}

inline void CheckAddAccepted(const char* row) {
  up::ShortcutTable t;
  RunSteps(row, k_table.add, t, kBindOk);
}

inline void CheckAddRefused(const char* row) {
  up::ShortcutTable t;
  RunSteps(row, k_table.add, t, kRefusal);
}

inline void CheckAddUndo(const char* row) {
  up::ShortcutTable t;
  RunSteps(row, k_table.add, t, kUndoSteps);
}

inline void CheckAddSaved(const char* row) {
  up::ShortcutTable t;
  RunSteps(row, k_table.add, t, kSaved);
}

inline void LoadAll(const char* row, bool check_bad, bool check_saved) {
  for (const SLoad& l : k_table.loads) {
    const std::string label = "text " + Short(l.text);
    up::ShortcutTable m;
    std::string msg;
    Ck(m.Bind("Alt+Shift+Q", "orbit", msg) && m.Unbind("F9", msg), row, label.c_str(), "changes before loading");
    const int bad = m.Load(l.text);
    if (check_bad) Ck(bad == l.bad, row, label.c_str(), "bad lines " + std::to_string(l.bad) + ", got " + std::to_string(bad));
    if (check_saved) Ck(m.Save() == l.saved, row, label.c_str(), "saved text " + std::string(l.saved) + ", got " + m.Save());
  }
}

inline void CheckImportReplace(const char* row) {
  LoadAll(row, false, true);
  up::ShortcutTable t;
  std::string msg;
  Ck(t.Bind("Alt+Shift+Q", "orbit", msg) && t.Unbind("F9", msg), row, "prepare", "changes before loading");
  Ck(static_cast<int>(t.UndoDepth()) == k_table.pre_undo, row, "prepare", "the undo list holds the changes");
  Ck(t.Load(k_table.drop_text) == 0, row, "replace", "the replacing text loads");
  Ck(t.Save() == k_table.drop_saved, row, "replace", "only the loaded binding is left, got " + t.Save());
  Ck(static_cast<int>(t.UndoDepth()) == k_table.drop_undo && static_cast<int>(t.RedoDepth()) == k_table.drop_redo, row, "replace", "the undo list is empty after a load");
  Ck(t.Lookup("Alt+Shift+Q").empty() && t.Lookup("Ctrl+Z").empty() && t.Lookup("F9") == "snap_mode_toggle", row, "replace", "earlier bindings are gone");
  up::ShortcutTable fresh;
  up::ShortcutTable back;
  Ck(back.Load(fresh.Save()) == 0 && back.Save() == fresh.Save(), row, "round trip", "the default text loads back to the same table");
}

inline void CheckImportBad(const char* row) { LoadAll(row, true, false); }

inline void CheckImportTolerant(const char* row) {
  LoadAll(row, true, true);
  up::ShortcutTable t;
  Ck(t.Load("  F9 = snap_mode_toggle  \r\n# note\r\n\r\nCtrl+Z=undo") == 0, row, "tolerant", "blanks, carriage returns, comments and a missing last newline are accepted");
  Ck(t.Count() == 2 && t.Lookup("f9") == "snap_mode_toggle" && t.Lookup("control+z") == "undo", row, "tolerant", "both lines applied");
  Ck(t.Load("Ctrl+Z=undo\nCONTROL + z = undo\n") == 0 && t.Count() == 1, row, "same", "two spellings of a chord with one command are one binding");
}

inline void CheckImportSaved(const char* row) {
  for (const SLoad& l : k_table.loads) {
    const std::string label = "text " + Short(l.text);
    up::ShortcutTable m;
    m.Load(l.text);
    const std::vector<std::string> lines = Lines(m.Save());
    Ck(lines.size() == m.Count(), row, label.c_str(), "one saved line per binding");
    for (size_t i = 0; i < lines.size(); ++i) {
      const size_t eq = lines[i].find('=');
      Ck(eq != std::string::npos, row, label.c_str(), "a saved line has an equals sign");
      if (eq == std::string::npos) continue;
      std::string canon, msg;
      Ck(up::CanonicalChord(lines[i].substr(0, eq), canon, msg) && canon == lines[i].substr(0, eq), row, label.c_str(), "the saved chord is canonical");
      Ck(up::IsCommand(lines[i].substr(eq + 1)), row, label.c_str(), "the saved command is declared");
      if (i > 0) Ck(lines[i - 1] < lines[i], row, label.c_str(), "saved lines are in chord order");
    }
    up::ShortcutTable again;
    Ck(again.Load(m.Save()) == 0 && again.Save() == m.Save(), row, label.c_str(), "saving and loading again changes nothing");
  }
}

inline void FilterCheck(const char* row, const std::vector<FilterCase>& cases, bool want_empty, bool want_some, bool all, const up::ShortcutTable& t) {
  for (const FilterCase& f : cases) {
    const bool empty = f.expected.empty();
    if (all ? std::string(f.query) != "" : ((empty && !want_empty) || (!empty && !want_some))) continue;
    const std::string label = "query '" + Short(f.query) + "'";
    const auto got = t.Filter(f.query);
    Ck(got.size() == f.expected.size(), row, label.c_str(), "the list holds " + std::to_string(f.expected.size()) + " bindings, got " + std::to_string(got.size()));
    for (size_t i = 0; i < got.size() && i < f.expected.size(); ++i)
      Ck(got[i].first == f.expected[i].a && got[i].second == f.expected[i].b, row, label.c_str(), "entry " + std::to_string(i) + " is " + f.expected[i].a + "=" + f.expected[i].b + ", got " + got[i].first + "=" + got[i].second);
  }
}

inline void CheckFilterAll(const char* row) {
  up::ShortcutTable t;
  const auto got = t.Filter("");
  Ck(got.size() == t.Count() && t.Count() == k_default_count, row, "all", "an empty query lists every binding");
  for (const FilterCase& f : k_table.filters)
    if (std::string(f.query).empty()) {
      Ck(f.expected.size() == got.size(), row, "all", "the oracle's list has every binding");
      for (size_t i = 0; i < got.size() && i < f.expected.size(); ++i) Ck(got[i].first == f.expected[i].a && got[i].second == f.expected[i].b, row, "all", "entry " + std::to_string(i) + " matches in chord order");
    }
}

inline void CheckFilterMatch(const char* row) {
  up::ShortcutTable t;
  FilterCheck(row, k_table.filters, false, true, false, t);
}

inline void CheckFilterNone(const char* row) {
  up::ShortcutTable t;
  FilterCheck(row, k_table.filters, true, false, false, t);
}

inline void CheckFilterFollows(const char* row) {
  up::ShortcutTable t;
  std::string msg;
  Ck(t.Bind("Alt+Shift+Q", "zoom_extents", msg) && t.Unbind("F9", msg) && t.Bind("Ctrl+Alt+Shift+Z", "orbit", msg), row, "prepare", "binds and unbinds");
  FilterCheck(row, k_table.filters_after, true, true, false, t);
}

inline void CheckAssignedDefault(const char* row) {
  up::ShortcutTable t;
  for (const AssignedCase& a : k_table.assigned)
    if (up::IsCommand(a.command)) Ck(Same(t.ChordsOf(a.command), a.chords), row, a.command, "chords " + Join(t.ChordsOf(a.command)));
}

inline void CheckAssignedMany(const char* row) {
  up::ShortcutTable t;
  std::string msg;
  Ck(t.Bind("Alt+Shift+Q", "zoom_extents", msg) && t.Bind("Ctrl+Alt+Shift+Z", "zoom_extents", msg) && t.Bind("Ctrl+Home", "zoom_extents", msg) && t.Bind("Alt+9", "orbit", msg), row, "prepare", "binds");
  Ck(t.Unbind("F2", msg) && t.Bind("F2", "orbit", msg) && t.Unbind("Ctrl+Z", msg), row, "prepare", "moves a chord");
  for (const AssignedCase& a : k_table.assigned_after) Ck(Same(t.ChordsOf(a.command), a.chords), row, a.command, "chords " + Join(t.ChordsOf(a.command)));
}

inline void CheckAssignedUnknown(const char* row) {
  up::ShortcutTable t;
  for (const AssignedCase& a : k_table.assigned)
    if (!up::IsCommand(a.command)) Ck(t.ChordsOf(a.command).empty() && Same(t.ChordsOf(a.command), a.chords), row, Short(a.command).c_str(), "nothing is assigned to a command that is not declared");
}

}  // namespace fam_censusseventythree
