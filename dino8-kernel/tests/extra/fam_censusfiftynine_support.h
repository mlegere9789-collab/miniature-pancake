// Shared checks of the census59 family: one function per clause of one Register row. Expected values are in
// data/fam_censusfiftynine_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/render_collab_settings.h"
#include "data/fam_censusfiftynine_data.h"
#include "fam_censusfiftynine_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusfiftynine {

namespace ms = dino8::kernel::modelsettings;
namespace rc = dino8::kernel::rendercollab;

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
  rc::Store m;
  Ck(rc::Registry().size() == all.size(), row, "count", "the registry holds exactly the declared settings, " + std::to_string(all.size()));
  const ms::Spec* sp = rc::FindSpec(c.key);
  Ck(sp != nullptr, row, c.key, "the setting is declared");
  if (sp) {
    Ck(KindLetter(sp->kind) == c.kind, row, c.key, std::string("kind letter ") + c.kind);
    Ck(sp->def == c.def, row, c.key, "default " + std::string(c.def) + ", got " + sp->def);
  }
  Ck(rc::FindSpec(std::string(c.key) + "x") == nullptr, row, c.key, "a longer key is not declared");
  Ck(rc::FindSpec(std::string(c.key).substr(1)) == nullptr, row, c.key, "a shorter key is not declared");
  Ck(m.Has(c.key) && !m.Has("nosuch.key"), row, c.key, "a new model has the setting and no unknown one");
  Ck(m.Get(c.key) == c.def, row, c.key, "a new model holds the default " + std::string(c.def) + ", got " + m.Get(c.key));
  Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, c.key, "a new model has empty lists");
  const std::vector<std::string> lines = Lines(m.Save());
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    Ck(lines[i] == std::string(all[i].key) + "=" + all[i].def, row, all[i].key, "saved line " + std::to_string(i) + " is key=default in key order, got " + lines[i]);
    const ms::Spec* other = rc::FindSpec(all[i].key);
    Ck(other && KindLetter(other->kind) == all[i].kind && other->def == all[i].def, row, all[i].key, "kind and default of every declared setting");
  }
}

inline void CheckAccepts(const char* row) {
  const RowCase& c = RowFor(row);
  for (const auto& a : c.accept) {
    rc::Store m;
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
      rc::Store m;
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
  rc::Store m;
  std::string msg;
  Ck(!m.Set("nosuch.key", "1", msg) && Has(msg, "nosuch.key"), row, "unknown", "a key that is not declared is refused with a message naming it");
  Ck(!m.Set(std::string(c.key) + "x", "1", msg), row, "longer", "a longer key is refused");
}

inline void CheckSaveReload(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  const auto alt = Alt(c);
  rc::Store m;
  std::string msg;
  Ck(m.Set(c.key, alt.first, msg), row, "alt", "the alternative value is accepted");
  const std::string text = m.Save();
  const std::vector<std::string> lines = Lines(text);
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    const std::string want = std::string(all[i].key) + "=" + (std::string(all[i].key) == c.key ? alt.second : std::string(all[i].def));
    Ck(lines[i] == want, row, all[i].key, "saved line " + want + ", got " + lines[i]);
  }
  rc::Store back;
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
    rc::Store m;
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
  rc::Store m;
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

inline std::string Join(const std::vector<std::string>& v) {
  std::string out;
  for (size_t i = 0; i < v.size(); ++i) out += (i ? "|" : "") + v[i];
  return out;
}

// Runs one store script and compares every step with the model's wanted result, message text, preset names, watched values and depths.
inline void RunScript(const char* row, const std::vector<StoreStep>& script) {
  rc::Store m;
  int n = 0;
  for (const StoreStep& s : script) {
    const std::string label = "step " + std::to_string(n++) + " " + std::string(1, s.op);
    bool ok = false;
    std::string msg;
    switch (s.op) {
      case 'S': ok = m.Set(s.a, s.b, msg); break;
      case 'U': ok = m.Undo(); break;
      case 'R': ok = m.Redo(); break;
      case 'g': ok = m.ResetGroup(s.a, msg); break;
      case 'a': m.ResetAll(); ok = true; break;
      case 's': ok = m.SavePreset(s.a, msg); break;
      case 'l': ok = m.LoadPreset(s.a, msg); break;
      case 'n': ok = m.RenamePreset(s.a, s.b, msg); break;
      case 'd': ok = m.DeletePreset(s.a, msg); break;
      default: Ck(false, row, label.c_str(), "a known op"); break;
    }
    Ck(ok == s.ok, row, label.c_str(), std::string("result ") + (s.ok ? "true" : "false"));
    if (!s.ok && s.op != 'U' && s.op != 'R') Ck(!msg.empty() && Has(msg, s.msg_has), row, label.c_str(), "the message contains '" + std::string(s.msg_has) + "', got '" + msg + "'");
    else Ck(msg.empty(), row, label.c_str(), "no message on success, undo or redo, got '" + msg + "'");
    Ck(Join(m.PresetNames()) == s.names, row, label.c_str(), "preset names " + std::string(s.names) + ", got " + Join(m.PresetNames()));
    std::vector<std::string> w;
    for (const char* k : k_watch) w.push_back(m.Get(k));
    Ck(Join(w) == s.watch, row, label.c_str(), "watched values " + std::string(s.watch) + ", got " + Join(w));
    int nd = 0;
    for (const ms::Spec& sp : rc::Registry()) nd += m.Get(sp.key) != sp.def ? 1 : 0;
    Ck(nd == s.nondefault, row, label.c_str(), "settings off their default " + std::to_string(s.nondefault) + ", got " + std::to_string(nd));
    Ck(m.UndoDepth() == static_cast<size_t>(s.undo_depth), row, label.c_str(), "undo depth " + std::to_string(s.undo_depth) + ", got " + std::to_string(m.UndoDepth()));
    Ck(m.RedoDepth() == static_cast<size_t>(s.redo_depth), row, label.c_str(), "redo depth " + std::to_string(s.redo_depth) + ", got " + std::to_string(m.RedoDepth()));
  }
}

inline void CheckPresets(const char* row) { RunScript(row, k_preset_script); }
inline void CheckResets(const char* row) { RunScript(row, k_reset_script); }

inline void CheckGroups(const char* row) {
  const std::vector<std::string> g = rc::Store::Groups();
  Ck(g.size() == k_groups.size(), row, "count", "the number of groups is " + std::to_string(k_groups.size()) + ", got " + std::to_string(g.size()));
  size_t total = 0;
  for (size_t i = 0; i < g.size() && i < k_groups.size(); ++i) {
    Ck(g[i] == k_groups[i].name, row, k_groups[i].name, "group " + std::to_string(i) + " is " + k_groups[i].name + ", got " + g[i]);
    std::string keys;
    for (const ms::Spec& sp : rc::Registry())
      if (rc::GroupOf(sp.key) == k_groups[i].name) {
        keys += (keys.empty() ? "" : ",") + sp.key;
        ++total;
      }
    Ck(keys == k_groups[i].keys, row, k_groups[i].name, "the keys of the group are " + std::string(k_groups[i].keys) + ", got " + keys);
  }
  Ck(total == rc::Registry().size(), row, "total", "every setting is in exactly one group");
  for (const auto& kv : k_groupof) Ck(rc::GroupOf(kv.first) == kv.second, row, kv.first, std::string("the group of the key '") + kv.first + "' is '" + kv.second + "' (the part before the first dot, or the whole text), got '" + rc::GroupOf(kv.first) + "'");
}

}  // namespace fam_censusfiftynine
