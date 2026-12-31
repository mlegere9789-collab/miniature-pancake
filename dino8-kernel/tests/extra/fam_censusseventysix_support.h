// Shared checks of the census76 family: one function per clause of one Register row. Expected values are in
// data/fam_censusseventysix_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/view_options_table.h"
#include "data/fam_censusseventysix_data.h"
#include "fam_censusseventysix_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusseventysix {

namespace vo = dino8::kernel::viewoptions;
namespace ms = dino8::kernel::modelsettings;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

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

inline bool Has(const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; }

inline const OptionRow& OptRow(const char* row) {
  for (const OptionRow& c : k_option_rows)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has an option row case").c_str());
  return k_option_rows.front();
}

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
  const OptionRow& r = OptRow(row);
  const std::vector<Declared>& all = k_declared;
  vo::Options m;
  Ck(vo::Registry().size() == all.size(), row, "count", "the registry holds exactly the declared options, " + std::to_string(all.size()));
  Ck(!r.keys.empty(), row, "keys", "the row names options");
  for (const KeyCase& c : r.keys) {
    const ms::Spec* sp = vo::FindSpec(c.key);
    Ck(sp != nullptr, row, c.key, "the option is declared");
    if (sp) {
      Ck(KindLetter(sp->kind) == c.kind, row, c.key, std::string("kind letter ") + c.kind);
      Ck(sp->def == c.def, row, c.key, "default " + std::string(c.def) + ", got " + sp->def);
    }
    Ck(vo::FindSpec(std::string(c.key) + "x") == nullptr, row, c.key, "a longer key is not declared");
    Ck(vo::FindSpec(std::string(c.key).substr(1)) == nullptr, row, c.key, "a shorter key is not declared");
    Ck(m.Has(c.key) && !m.Has("nosuch.key"), row, c.key, "a new model has the option and no unknown one");
    Ck(m.Get(c.key) == c.def, row, c.key, "a new model holds the default " + std::string(c.def) + ", got " + m.Get(c.key));
  }
  Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, "lists", "a new model has empty lists");
  const std::vector<std::string> lines = Lines(m.Save());
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared option");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    Ck(lines[i] == std::string(all[i].key) + "=" + all[i].def, row, all[i].key, "saved line " + std::to_string(i) + " is key=default in key order, got " + lines[i]);
    const ms::Spec* other = vo::FindSpec(all[i].key);
    Ck(other && KindLetter(other->kind) == all[i].kind && other->def == all[i].def, row, all[i].key, "kind and default of every declared option");
  }
}

inline void CheckAccepts(const char* row) {
  for (const KeyCase& c : OptRow(row).keys) {
    for (const auto& a : c.accept) {
      vo::Options m;
      std::string msg;
      const bool ok = m.Set(c.key, a.first, msg);
      Ck(ok, row, Short(a.first).c_str(), std::string(c.key) + ": the text is accepted: " + msg);
      Ck(m.Get(c.key) == a.second, row, Short(a.first).c_str(), std::string(c.key) + " stored as " + std::string(a.second) + ", got " + m.Get(c.key));
      if (c.kind == 'i' || c.kind == 'r') Ck(m.Number(c.key) == std::strtod(a.second, nullptr), row, Short(a.first).c_str(), "the number read back equals the stored text");
      Ck(Has(m.Save(), std::string(c.key) + "=" + a.second + "\n"), row, Short(a.first).c_str(), "the saved text carries the canonical line");
      const size_t depth = std::string(a.second) == c.def ? 0 : 1;
      Ck(m.UndoDepth() == depth, row, Short(a.first).c_str(), "the undo list holds " + std::to_string(depth) + " entries");
    }
  }
}

inline void CheckRefuses(const char* row) {
  for (const KeyCase& c : OptRow(row).keys) {
    for (int from_alt = 0; from_alt < 2; ++from_alt) {
      for (const char* t : c.refuse) {
        vo::Options m;
        std::string msg, msg2;
        if (from_alt) Ck(m.Set(c.key, c.alt_text, msg2), row, "alt", "the alternative value is accepted first");
        const std::string before = m.Get(c.key);
        const std::string save_before = m.Save();
        const size_t depth = m.UndoDepth();
        const bool ok = m.Set(c.key, t, msg);
        const std::string label = std::string(c.key) + " refused text #" + Short(t);
        Ck(!ok, row, label.c_str(), "the text is refused");
        Ck(Has(msg, c.key), row, label.c_str(), "the message names the option, got '" + msg + "'");
        Ck(m.Get(c.key) == before, row, label.c_str(), "the stored value is unchanged");
        Ck(m.Save() == save_before, row, label.c_str(), "the saved text is unchanged");
        Ck(m.UndoDepth() == depth && m.RedoDepth() == 0, row, label.c_str(), "the lists are unchanged");
      }
    }
    vo::Options m;
    std::string msg;
    Ck(!m.Set("nosuch.key", "1", msg) && Has(msg, "nosuch.key"), row, "unknown", "a key that is not declared is refused with a message naming it");
    Ck(!m.Set(std::string(c.key) + "x", "1", msg), row, "longer", "a longer key is refused");
  }
}

inline void CheckSaveReload(const char* row) {
  const std::vector<Declared>& all = k_declared;
  for (const KeyCase& c : OptRow(row).keys) {
    vo::Options m;
    std::string msg;
    Ck(m.Set(c.key, c.alt_text, msg), row, "alt", "the alternative value is accepted");
    const std::string text = m.Save();
    const std::vector<std::string> lines = Lines(text);
    Ck(lines.size() == all.size(), row, "lines", "one saved line per declared option");
    for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
      const std::string want = std::string(all[i].key) + "=" + (std::string(all[i].key) == c.key ? std::string(c.alt_value) : std::string(all[i].def));
      Ck(lines[i] == want, row, all[i].key, "saved line " + want + ", got " + lines[i]);
    }
    vo::Options back;
    Ck(back.Load(text) == 0, row, "load", "the saved text loads without a bad line");
    Ck(back.Get(c.key) == c.alt_value, row, "load", std::string(c.key) + " comes back as " + c.alt_value + ", got " + back.Get(c.key));
    Ck(back.UndoDepth() == 0 && back.RedoDepth() == 0, row, "load", "a loaded model starts with empty lists");
    Ck(back.Save() == text, row, "load", "the loaded model saves the same text");
  }
}

inline void CheckLoad(const char* row) {
  const std::vector<Declared>& all = k_declared;
  for (const KeyCase& c : OptRow(row).keys) {
    for (const LoadCase& l : c.loads) {
      vo::Options m;
      std::string msg;
      Ck(m.Set(c.key, c.alt_text, msg), row, "prepare", "the alternative value is set before loading");
      const int bad = m.Load(l.text);
      const std::string label = std::string(c.key) + " text " + Short(l.text);
      Ck(bad == l.bad, row, label.c_str(), "bad lines " + std::to_string(l.bad) + ", got " + std::to_string(bad));
      Ck(m.Get(c.key) == l.value, row, label.c_str(), "value " + std::string(l.value) + ", got " + m.Get(c.key));
      Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, label.c_str(), "the lists are empty after a load");
      for (const Declared& d : all)
        if (std::string(d.key) != c.key) Ck(m.Get(d.key) == d.def, row, d.key, "every other option is at its default after a load");
    }
  }
}

inline void CheckUndoRedo(const char* row) {
  for (const KeyCase& c : OptRow(row).keys) {
    vo::Options m;
    int n = 0;
    for (const Step& s : c.script) {
      const std::string label = std::string(c.key) + " step " + std::to_string(n++);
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
}

// c7: the group reset
inline void CheckGroupReset(const char* row) {
  const OptionRow& r = OptRow(row);
  const size_t n = r.keys.size();
  // first i options changed, then the group reset: reports i, defaults again, other group untouched, one undo step
  for (size_t i = 0; i <= n; ++i) {
    vo::Options m;
    std::string msg;
    Ck(m.Set(r.other_key, r.other_alt, msg), row, "other", "an option of another group is changed first");
    for (size_t k = 0; k < i; ++k) Ck(m.Set(r.keys[k].key, r.keys[k].alt_text, msg), row, r.keys[k].key, "the alternative value is accepted");
    const size_t before = m.UndoDepth();
    Ck(before == 1 + i, row, "depth", "one undo entry per change, " + std::to_string(1 + i));
    const size_t changed = m.ResetGroup(r.group);
    const std::string label = "reset after " + std::to_string(i) + " changes";
    Ck(changed == i, row, label.c_str(), "reports " + std::to_string(i) + ", got " + std::to_string(changed));
    for (const KeyCase& c : r.keys) Ck(m.Get(c.key) == c.def, row, c.key, "back at the default after the reset");
    Ck(m.Get(r.other_key) == r.other_alt, row, label.c_str(), "the option of another group is untouched");
    Ck(m.UndoDepth() == before + (i ? 1 : 0), row, label.c_str(), "one undo step for the whole reset (none when nothing differed)");
    Ck(m.RedoDepth() == 0, row, label.c_str(), "no redo entry");
    if (i) {
      Ck(m.Undo(), row, label.c_str(), "the reset can be undone");
      for (size_t k = 0; k < n; ++k) Ck(m.Get(r.keys[k].key) == (k < i ? std::string(r.keys[k].alt_value) : std::string(r.keys[k].def)), row, r.keys[k].key, "one undo restores every option the reset changed");
      Ck(m.UndoDepth() == before && m.RedoDepth() == 1, row, label.c_str(), "lists after undoing the reset");
      Ck(m.Redo(), row, label.c_str(), "the reset can be redone");
      for (const KeyCase& c : r.keys) Ck(m.Get(c.key) == c.def, row, c.key, "one redo puts every default back");
      Ck(m.UndoDepth() == before + 1 && m.RedoDepth() == 0, row, label.c_str(), "lists after redoing the reset");
      Ck(m.ResetGroup(r.group) == 0 && m.UndoDepth() == before + 1, row, label.c_str(), "a second reset changes nothing and adds no entry");
    }
  }
  // only whole group names match
  vo::Options m;
  std::string msg;
  for (const KeyCase& c : r.keys) Ck(m.Set(c.key, c.alt_text, msg), row, c.key, "the alternative value is accepted");
  const std::string saved = m.Save();
  const size_t depth = m.UndoDepth();
  const std::string g = r.group;
  for (const std::string& bad : {g.substr(0, g.size() - 1), g + "x", g + ".", std::string(), std::string("."), g.substr(1)}) {
    Ck(m.ResetGroup(bad) == 0, row, ("group '" + bad + "'").c_str(), "a name that is not exactly the group matches no option");
    Ck(m.Save() == saved && m.UndoDepth() == depth, row, ("group '" + bad + "'").c_str(), "nothing changed");
  }
  Ck(m.ResetGroup(r.group) == n, row, "all", "the exact group name matches every option of the group");
}

// ---------------------------------------------------------------------------------------------------------------- camera
inline const ViewCase& ViewFor(const char* row) {
  for (const ViewCase& c : k_views)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a view case").c_str());
  return k_views.front();
}

inline vo::StdView StdOf(const std::string& n) {
  if (n == "Top") return vo::StdView::Top;
  if (n == "Bottom") return vo::StdView::Bottom;
  if (n == "Front") return vo::StdView::Front;
  if (n == "Back") return vo::StdView::Back;
  if (n == "Left") return vo::StdView::Left;
  if (n == "Right") return vo::StdView::Right;
  return vo::StdView::Iso;
}

inline const ViewVec& Oracle(const ViewCase& c, const char* name) {
  for (const ViewVec& v : c.all)
    if (std::string(name) == v.name) return v;
  d8test::Check(false, "the oracle names the view");
  return c.all.front();
}

inline bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

inline bool MatchesOracle(const vo::CameraView& v, const ViewVec& o, double tol) {
  return Near(v.dir.x, o.dir[0], tol) && Near(v.dir.y, o.dir[1], tol) && Near(v.dir.z, o.dir[2], tol) && Near(v.up.x, o.up[0], tol) &&
         Near(v.up.y, o.up[1], tol) && Near(v.up.z, o.up[2], tol);
}

inline void CheckViewVectors(const char* row) {
  const ViewCase& c = ViewFor(row);
  const ViewVec& o = Oracle(c, c.view);
  const double tol = std::string(c.view) == "Iso" ? 1e-12 : 0.0;
  for (int p = 0; p < 2; ++p) {
    const vo::CameraView v = vo::StandardView(StdOf(c.view), p == 1);
    Ck(MatchesOracle(v, o, tol), row, c.view, "look direction (" + std::to_string(v.dir.x) + "," + std::to_string(v.dir.y) + "," + std::to_string(v.dir.z) + ") and up (" + std::to_string(v.up.x) + "," + std::to_string(v.up.y) + "," + std::to_string(v.up.z) + ") equal the oracle's");
  }
  // a relative error of one part in a thousand in any component is not within the tolerance
  vo::CameraView w = vo::StandardView(StdOf(c.view), false);
  w.dir.x += 1e-3 * (std::fabs(o.dir[0]) + 1e-3);
  Ck(!MatchesOracle(w, o, 1e-12), row, c.view, "the comparison notices an error of one part in a thousand");
}

inline void CheckViewUnit(const char* row) {
  const ViewCase& c = ViewFor(row);
  const vo::CameraView v = vo::StandardView(StdOf(c.view), false);
  Ck(Near(vo::Dot(v.dir, v.dir), 1.0, 1e-12), row, c.view, "the look direction is a unit vector");
  Ck(Near(vo::Dot(v.up, v.up), 1.0, 1e-12), row, c.view, "the up direction is a unit vector");
  Ck(Near(vo::Dot(v.dir, v.up), 0.0, 1e-12), row, c.view, "the two directions are perpendicular");
}

inline void CheckViewProjection(const char* row) {
  const ViewCase& c = ViewFor(row);
  const ViewVec& o = Oracle(c, c.view);
  for (int p = 0; p < 2; ++p) {
    const vo::CameraView v = vo::StandardView(StdOf(c.view), p == 1);
    const bool want = o.parallel ? true : (p == 1);
    Ck(v.parallel == want, row, c.view, std::string("projection starting ") + (p ? "parallel" : "perspective") + " ends " + (want ? "parallel" : "perspective"));
  }
}

inline void CheckViewDistinct(const char* row) {
  const ViewCase& c = ViewFor(row);
  for (int p = 0; p < 2; ++p) {
    const vo::CameraView v = vo::StandardView(StdOf(c.view), p == 1);
    Ck(vo::SameView(v, vo::StandardView(StdOf(c.view), p == 1)), row, c.view, "the same request gives the same view");
    for (const ViewVec& o : c.all) {
      if (std::string(o.name) == c.view) continue;
      Ck(!vo::SameView(v, vo::StandardView(StdOf(o.name), p == 1)), row, o.name, std::string(c.view) + " differs from this view");
    }
  }
  const bool iso = std::string(c.view) == "Iso";
  Ck(vo::SameView(vo::StandardView(StdOf(c.view), false), vo::StandardView(StdOf(c.view), true)) == iso, row, c.view,
     "a different starting projection gives a different view, except for the always parallel Iso");
}

inline void CheckViewHistory(const char* row) {
  const ViewCase& c = ViewFor(row);
  const ViewVec& me = Oracle(c, c.view);
  for (const ViewVec& o : c.all) {
    if (std::string(o.name) == c.view) continue;
    vo::ViewHistory h;
    h.Visit(vo::StandardView(StdOf(o.name), false));
    h.Visit(vo::StandardView(StdOf(c.view), false));
    Ck(h.Count() == 2 && h.Position() == 1, row, o.name, "two visits give two views, the position on the later");
    Ck(MatchesOracle(h.Current(), me, 1e-12), row, o.name, "the later view is current");
    Ck(h.Previous(), row, o.name, "Previous steps back");
    Ck(MatchesOracle(h.Current(), o, 1e-12), row, o.name, "the earlier view is current after Previous");
    Ck(h.Next(), row, o.name, "Next steps forward");
    Ck(MatchesOracle(h.Current(), me, 1e-12), row, o.name, "this view is current again after Next");
  }
}

inline const HistoryCase& HistFor(const char* row) {
  for (const HistoryCase& c : k_histories)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a history case").c_str());
  return k_histories.front();
}

// runs the script; wide = false compares the answers and positions, wide = true the length and the current view
inline void RunHistory(const char* row, bool wide) {
  const HistoryCase& c = HistFor(row);
  const ViewCase& vc = k_views.front();
  vo::ViewHistory h;
  int n = 0;
  for (const HStep& s : c.steps) {
    const std::string label = "step " + std::to_string(n++);
    bool ok = true;
    if (s.op == 'V') h.Visit(vo::StandardView(StdOf(s.name), s.par));
    else if (s.op == 'P') ok = h.Previous();
    else ok = h.Next();
    if (!wide) {
      Ck(ok == s.ok, row, label.c_str(), std::string("answer ") + (s.ok ? "true" : "false"));
      Ck(h.Position() == static_cast<size_t>(s.pos) || (s.count == 0 && h.Position() == 0), row, label.c_str(), "position " + std::to_string(s.pos) + ", got " + std::to_string(h.Position()));
    } else {
      Ck(h.Count() == static_cast<size_t>(s.count), row, label.c_str(), "views " + std::to_string(s.count) + ", got " + std::to_string(h.Count()));
      const bool has = std::string(s.cur) != "";
      Ck(h.HasCurrent() == has, row, label.c_str(), "a current view exists exactly after the first visit");
      if (has) {
        const ViewVec& o = Oracle(vc, s.cur);
        Ck(MatchesOracle(h.Current(), o, 1e-12), row, label.c_str(), std::string("the current view is ") + s.cur);
        Ck(h.Current().parallel == s.curp, row, label.c_str(), "the current view's projection flag");
      }
    }
  }
}
inline void CheckHistorySteps(const char* row) { RunHistory(row, false); }
inline void CheckHistoryList(const char* row) { RunHistory(row, true); }

// ---------------------------------------------------------------------------------------------------------------- styles
inline const StyleCase& StyleFor(const char* row) {
  for (const StyleCase& c : k_styles)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a style case").c_str());
  return k_styles.front();
}

inline std::string Join(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (size_t i = 0; i < v.size(); ++i) out += (i ? sep : "") + v[i];
  return out;
}

inline void RunStyles(const char* row, bool wide) {
  const StyleCase& c = StyleFor(row);
  vo::Options m;
  vo::StyleSet set(m);
  int n = 0;
  for (const SStep& s : c.steps) {
    const std::string label = std::string("step ") + std::to_string(n++) + " " + s.op;
    bool ok = true;
    std::string msg;
    size_t count = 0;
    switch (s.op) {
      case 'O': ok = m.Set(s.a, s.b, msg); break;
      case 'C': ok = set.Create(s.a, msg); break;
      case 'U': ok = set.Update(s.a, msg); break;
      case 'S': ok = set.Select(s.a, msg); break;
      case 'M': ok = set.Mix(s.a, s.b, msg); break;
      case 'A': ok = set.AssignScene(s.a, s.b, msg); break;
      case 'P': count = set.PurgeUnused(); break;
      case 'Z': ok = m.Undo(); break;
      default: ok = m.Redo(); break;
    }
    if (!wide) {
      Ck(ok == s.ok, row, label.c_str(), std::string("answer ") + (s.ok ? "true" : "false") + " for " + Short(s.a));
      if (!ok && s.op != 'Z' && s.op != 'Y') Ck(!msg.empty(), row, label.c_str(), "a refusal carries a message");
      if (ok) Ck(msg.empty(), row, label.c_str(), "an accepted step carries no message");
      Ck(count == static_cast<size_t>(s.count), row, label.c_str(), "count " + std::to_string(s.count) + ", got " + std::to_string(count));
      Ck(Join(set.Names(), ",") == s.names, row, label.c_str(), std::string("styles ") + s.names + ", got " + Join(set.Names(), ","));
      Ck(set.Current() == s.current, row, label.c_str(), std::string("selected ") + s.current + ", got " + set.Current());
    } else {
      std::string scenes;
      for (const char* sc : k_scenes) scenes += std::string(scenes.empty() ? "" : ";") + sc + ":" + set.SceneStyle(sc);
      Ck(scenes == s.scenes, row, label.c_str(), std::string("scenes ") + s.scenes + ", got " + scenes);
      std::string probe;
      for (const char* k : k_style_keys) probe += std::string(probe.empty() ? "" : ";") + k + "=" + m.Get(k);
      Ck(probe == s.probe, row, label.c_str(), "the style options equal the oracle's");
      Ck(m.UndoDepth() == static_cast<size_t>(s.undo_depth), row, label.c_str(), "undo depth " + std::to_string(s.undo_depth) + ", got " + std::to_string(m.UndoDepth()));
    }
  }
}
inline void CheckStyleScript(const char* row) { RunStyles(row, false); }
inline void CheckStyleScriptAgain(const char* row) { RunStyles(row, true); }

}  // namespace fam_censusseventysix
