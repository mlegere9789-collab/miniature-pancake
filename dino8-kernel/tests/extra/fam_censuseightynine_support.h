// Shared checks of the census89 family: the declared layout check and the script runner. Expected values are in
// data/fam_censuseightynine_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "dino8/kernel/workspace_layout_censuseightynine.h"
#include "fam_censuseightynine_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censuseightynine {

namespace k = dino8::kernel::workspacelayout_censuseightynine;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

// The lines of the layout text a step compares: the minimize line and the visible and buttons lines of the item key (none for an empty key).
inline std::string LinesOf(const k::Layout& l, const std::string& key) {
  const std::string text = l.Save();
  std::string out;
  std::size_t a = 0;
  bool first = true;
  while (a < text.size()) {
    std::size_t nl = text.find('\n', a);
    if (nl == std::string::npos) nl = text.size();
    const std::string line = text.substr(a, nl - a);
    const bool mine = !key.empty() && (line.rfind(key + ".visible=", 0) == 0 || line.rfind(key + ".buttons=", 0) == 0);
    if (first || mine) {
      if (!out.empty()) out += "\n";
      out += line;
    }
    first = false;
    a = nl + 1;
  }
  return out;
}

inline void CheckDeclared(const char* row, const std::vector<ItemDecl>& decls, const std::string& default_save, const RowDecl& r) {
  k::Layout l;
  Ck(l.Items().size() == decls.size(), row, "declared", "number of declared items");
  Ck(l.Save() == default_save, row, "declared", "text of the declared layout");
  for (std::size_t i = 0; i < decls.size() && i < l.Items().size(); ++i) {
    const k::Item& it = l.Items()[i];
    const ItemDecl& d = decls[i];
    const std::string at = " of item " + std::to_string(i);
    Ck(static_cast<int>(it.kind) == d.kind, row, "declared", "kind" + at);
    Ck(it.name == d.name, row, "declared", "name" + at);
    Ck(it.parent == d.parent, row, "declared", "parent" + at);
    Ck(it.visible, row, "declared", "shown at start" + at);
    Ck(it.buttons.size() == d.buttons.size(), row, "declared", "button count" + at);
    for (std::size_t b = 0; b < d.buttons.size() && b < it.buttons.size(); ++b) Ck(it.buttons[b] == d.buttons[b], row, "declared", "button" + at);
  }
  if (r.item >= 0) {
    const ItemDecl& d = decls[static_cast<std::size_t>(r.item)];
    const k::Item* f = l.Find(static_cast<k::Kind>(d.kind), d.name);
    Ck(f != nullptr, row, "find", "the row's item is found by kind and name");
    Ck(f == &l.Items()[static_cast<std::size_t>(r.item)], row, "find", "the row's item sits at its declared place");
    const std::vector<std::string> kids = l.Children(d.name);
    if (d.kind == 0 || d.kind == 3) {
      Ck(kids.size() == r.children.size(), row, "children", "number of panels held");
      for (std::size_t i = 0; i < r.children.size() && i < kids.size(); ++i) Ck(kids[i] == r.children[i], row, "children", "panel held, in order");
    }
    Ck(l.Find(static_cast<k::Kind>((d.kind + 1) % 4), "no such item") == nullptr, row, "find", "an unknown name is not found");
  }
}

inline void RunScript(const char* row, const std::vector<ItemDecl>& decls, const RowDecl& r) {
  k::Layout l;
  k::Kind kind = k::Kind::Tab;
  std::string name, key;
  if (r.item >= 0) {
    const ItemDecl& d = decls[static_cast<std::size_t>(r.item)];
    kind = static_cast<k::Kind>(d.kind);
    name = d.name;
    key = k::Key(kind, name);
  }
  int n = 0;
  for (const Step& s : *r.script) {
    ++n;
    const std::string at = "step " + std::to_string(n);
    bool ok = true;
    std::string msg;
    int num = 0;
    auto take = [&](const k::Outcome& o) {
      ok = o.ok;
      msg = o.message;
    };
    switch (s.op) {
      case kVis: take(l.SetVisible(kind, name, s.a)); break;
      case kAdd: take(l.AddButton(kind, name, s.a, s.b)); break;
      case kRem: take(l.RemoveButton(kind, name, s.a)); break;
      case kMov: take(l.MoveButton(kind, name, s.b, s.c)); break;
      case kMin: take(l.SetMinimize(s.a)); break;
      case kCyc: take(l.CycleMinimize()); break;
      case kReset: take(l.Reset()); break;
      case kUndo: ok = l.Undo(); break;
      case kRedo: ok = l.Redo(); break;
      case kFill: {
        const k::Item* it = l.Find(kind, name);
        int i = 0;
        while (it && it->buttons.size() < k::kMaxButtons) {
          ++i;
          Ck(l.AddButton(kind, name, "f" + std::to_string(i), -1).ok, row, "fill", at);
          it = l.Find(kind, name);
        }
        num = i;
        break;
      }
      case kLoad: num = l.Load(s.a); break;
      case kRound: {
        const std::string saved = l.Save();
        l.SetVisible(kind, name, "false");
        num = l.Load(saved);
        break;
      }
      default: Ck(false, row, "script", "unknown operation"); break;
    }
    Ck(ok == s.ok, row, "script", "ok flag at " + at);
    Ck(msg == s.message, row, "script", "message at " + at);
    Ck(static_cast<int>(l.UndoDepth()) == s.undo, row, "script", "undo depth at " + at);
    Ck(static_cast<int>(l.RedoDepth()) == s.redo, row, "script", "redo depth at " + at);
    if (s.op == kFill || s.op == kLoad || s.op == kRound) Ck(num == s.num, row, "script", "count at " + at);
    Ck(LinesOf(l, key) == s.lines, row, "script", "layout lines at " + at);
  }
}

inline void CheckRow(const char* row, const std::vector<ItemDecl>& decls, const std::string& default_save, const RowDecl& r) {
  CheckDeclared(row, decls, default_save, r);
  RunScript(row, decls, r);
}

}  // namespace fam_censuseightynine
