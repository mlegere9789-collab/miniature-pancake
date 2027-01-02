// Shared checks of the census104 family: one function per clause of one Register row. Expected values are in
// data/fam_censushundredfour_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/cad2d_census104_alias.h"
#include "data/fam_censushundredfour_data.h"
#include "fam_censushundredfour_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censushundredfour {

namespace ed = dino8::kernel::cad2d::censushundredfour;
namespace sq = dino8::kernel::cad2d::sq11;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline std::string Short(const std::string& s) {
  std::string out;
  for (char ch : s.substr(0, 24)) out += (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) >= 0x7f) ? '?' : ch;
  return out + (s.size() > 24 ? "..." : "");
}

inline std::string Up(std::string s) {
  for (char& c : s) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
  return s;
}

inline bool Has(const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; }

// how many saved lines "ALIAS, *COMMAND" equal this one
inline int LineCount(const std::string& saved, const std::string& alias, const std::string& command) {
  const std::string line = "\n" + Up(alias) + ", *" + Up(command) + "\n";
  const std::string text = "\n" + saved;
  int n = 0;
  for (size_t p = text.find(line); p != std::string::npos; p = text.find(line, p + 1)) ++n;
  return n;
}

// does any saved line start with "ALIAS, *"
inline bool AliasLine(const std::string& saved, const std::string& alias) { return Has("\n" + saved, "\n" + Up(alias) + ", *"); }

inline const RowCase& RowFor(const char* row) {
  for (const RowCase& c : k_rows)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a row case").c_str());
  return k_rows.front();
}

inline void CheckShipped(const char* row) {
  const RowCase& c = RowFor(row);
  ed::AliasEditor m;
  const std::string saved = m.Save();
  for (const char* v : c.variants) {
    Ck(m.Resolve(v) == Up(c.command), row, v, "resolves to " + Up(c.command) + ", got " + m.Resolve(v));
    Ck(m.Has(v), row, v, "is an alias");
  }
  Ck(LineCount(saved, c.alias, c.command) == 1, row, c.alias, "the saved text has the line " + Up(c.alias) + ", *" + Up(c.command) + " exactly once");
  Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, c.alias, "a new editor has empty lists");
  for (const Pair& p : k_probes) {
    Ck(m.Resolve(p.alias) == p.command, row, p.alias, std::string("an earlier shipped alias still resolves to ") + p.command + ", got " + m.Resolve(p.alias));
    Ck(m.Resolve(Up(std::string(p.alias)).c_str()) == p.command, row, p.alias, "the earlier alias in capitals");
  }
  // the further list holds exactly the oracle's aliases: its own text, loaded on its own, saves to the oracle text
  sq::AliasTable t;
  Ck(t.Load(ed::FurtherAliasPgpText()) == 0, row, "further", "the further list loads without a bad line");
  Ck(t.Size() == k_further_count, row, "further", "the further list holds " + std::to_string(k_further_count) + " aliases, got " + std::to_string(t.Size()));
  Ck(t.Save() == k_further_save, row, "further", "the further list is exactly the oracle's thirty lines");
  Ck(t.Has(c.alias) == c.further, row, c.alias, c.further ? "the alias is in the further list" : "the alias is in an earlier list, not the further one");
  sq::AliasTable all;
  Ck(all.Load(ed::AllShippedPgpText()) == 0, row, "all", "the whole shipped text loads without a bad line");
  Ck(all.Resolve(c.alias) == Up(c.command), row, "all", "the whole shipped text resolves the alias");
}

inline void CheckNotAlias(const char* row) {
  const RowCase& c = RowFor(row);
  ed::AliasEditor m;
  const size_t count = m.Count();
  const std::string saved = m.Save();
  for (const char* w : c.nonalias) {
    Ck(m.Resolve(w) == Up(w), row, w, "a word that is not an alias resolves to itself in capitals, got " + m.Resolve(w));
    Ck(!m.Has(w), row, w, "is not an alias");
  }
  Ck(m.Count() == count && m.Save() == saved, row, "state", "looking words up changes nothing");
}

inline void CheckRebind(const char* row) {
  const RowCase& c = RowFor(row);
  const std::string old_cmd = Up(c.command);
  {
    ed::AliasEditor m0;
    const size_t base = m0.Count();
    for (const auto& a : c.accept) {
      ed::AliasEditor m;
      std::string msg;
      const bool ok = m.Rebind(c.alias, a.first, msg);
      Ck(ok, row, Short(a.first).c_str(), "the command text is accepted: " + msg);
      Ck(m.Resolve(c.alias) == a.second, row, Short(a.first).c_str(), std::string("resolves to ") + a.second + ", got " + m.Resolve(c.alias));
      Ck(m.Resolve(Up(c.alias)) == a.second && m.Resolve(c.variants[0]) == a.second, row, Short(a.first).c_str(), "every spelling of the alias follows");
      Ck(LineCount(m.Save(), c.alias, a.second) == 1, row, Short(a.first).c_str(), "the saved text carries the new line");
      const bool changed = old_cmd != a.second;
      Ck(LineCount(m.Save(), c.alias, c.command) == (changed ? 0 : 1), row, Short(a.first).c_str(), "the old line is gone when the command changed");
      Ck(m.UndoDepth() == (changed ? 1u : 0u) && m.RedoDepth() == 0, row, Short(a.first).c_str(), "the undo list holds an entry exactly when the command changed");
      Ck(m.Count() == base, row, Short(a.first).c_str(), "the number of aliases is unchanged");
    }
  }
  std::vector<std::string> refuse(k_refuse.begin(), k_refuse.end());
  const std::string nul(1, '\0');
  for (const std::string& w : {nul + "ZOOMX", "ZOOMX" + nul, nul + "ZOOMX" + nul, nul}) refuse.push_back(w);
  for (int altered = 0; altered < 2; ++altered) {
    for (const std::string& r : refuse) {
      ed::AliasEditor m;
      std::string msg0, msg;
      if (altered) Ck(m.Rebind(c.alias, "ZOOMA", msg0), row, "prepare", "the alias is first rebound to a command");
      const std::string saved = m.Save();
      const size_t depth = m.UndoDepth(), count = m.Count();
      const std::string label = "refused command #" + Short(r);
      Ck(!m.Rebind(c.alias, r, msg), row, label.c_str(), "the command text is refused");
      Ck(Has(msg, c.alias), row, label.c_str(), "the message names the alias, got '" + msg + "'");
      Ck(m.Save() == saved && m.Count() == count, row, label.c_str(), "the table is unchanged");
      Ck(m.UndoDepth() == depth && m.RedoDepth() == 0, row, label.c_str(), "the lists are unchanged");
      // the same text as an alias (with a valid command)
      std::string msg2;
      const std::string label2 = "refused alias #" + Short(r);
      Ck(!m.Rebind(r, "LINE", msg2), row, label2.c_str(), "the alias text is refused");
      Ck(Has(msg2, "alias") && Has(msg2, r), row, label2.c_str(), "the message names the alias text");
      Ck(m.Save() == saved && m.Count() == count && m.UndoDepth() == depth, row, label2.c_str(), "the table and the undo list are unchanged");
    }
  }
  for (const Pair& n : k_new_aliases) {
    ed::AliasEditor m;
    const size_t base = m.Count();
    std::string msg;
    Ck(m.Rebind(n.alias, "LINE", msg), row, n.alias, "a new alias is accepted: " + msg);
    Ck(m.Count() == base + 1, row, n.alias, "one more alias");
    Ck(m.Has(n.alias) && m.Resolve(n.alias) == "LINE", row, n.alias, "resolves to LINE");
    Ck(LineCount(m.Save(), n.command, "LINE") == 1, row, n.alias, std::string("saved as the line ") + n.command + ", *LINE");
    Ck(m.UndoDepth() == 1 && m.Undo() && !m.Has(n.alias) && m.Count() == base, row, n.alias, "undo removes the new alias");
  }
}

inline void CheckRemove(const char* row) {
  const RowCase& c = RowFor(row);
  ed::AliasEditor m;
  const std::string before = m.Save();
  const size_t base = m.Count();
  std::string msg;
  Ck(m.Remove(c.alias, msg), row, c.alias, "the alias is removed: " + msg);
  Ck(m.Resolve(c.alias) == Up(c.alias) && !m.Has(c.alias), row, c.alias, "the word resolves to itself and is no alias");
  Ck(m.Resolve(c.variants[0]) == Up(c.alias) && !m.Has(c.variants[1]), row, c.alias, "in every spelling");
  Ck(m.Count() == base - 1, row, c.alias, "one alias fewer");
  Ck(!AliasLine(m.Save(), c.alias), row, c.alias, "the line is gone from the saved text");
  Ck(m.UndoDepth() == 1 && m.RedoDepth() == 0, row, c.alias, "one entry in the undo list");
  std::string msg2;
  Ck(!m.Remove(c.alias, msg2), row, c.alias, "removing it a second time is refused");
  Ck(Has(msg2, c.alias), row, c.alias, "the message names the alias, got '" + msg2 + "'");
  Ck(m.UndoDepth() == 1 && m.Count() == base - 1, row, c.alias, "a refused removal changes nothing");
  Ck(m.Undo() && m.Resolve(c.alias) == Up(c.command) && m.Has(c.alias) && m.Count() == base, row, c.alias, "undo brings the alias back");
  Ck(m.Save() == before, row, c.alias, "the saved text is as before the removal");
  Ck(m.Redo() && !m.Has(c.alias) && m.Count() == base - 1, row, c.alias, "redo removes it again");
  std::string msg3;
  const std::string word = c.nonalias.front();
  Ck(!m.Remove(word, msg3) && Has(msg3, word), row, word.c_str(), "a word that is no alias cannot be removed, the message names it");
}

inline void CheckSaveLoad(const char* row) {
  const RowCase& c = RowFor(row);
  {
    ed::AliasEditor s;
    const std::string text = s.Save();
    ed::AliasEditor back;
    Ck(back.Load(text) == 0, row, "shipped", "the saved shipped text loads without a bad line");
    Ck(back.Save() == text && back.Count() == s.Count(), row, "shipped", "the reloaded table saves the same text");
  }
  ed::AliasEditor m;
  std::string msg;
  Ck(m.Rebind(c.alias, "ZOOMA", msg), row, "prepare", "the alias is rebound");
  const std::string text = m.Save();
  ed::AliasEditor back;
  Ck(back.Load(text) == 0, row, "load", "the saved text loads without a bad line");
  Ck(back.Resolve(c.alias) == "ZOOMA" && back.Has(c.alias), row, "load", "the rebound alias comes back");
  Ck(back.Count() == m.Count() && back.Save() == text, row, "load", "the same table and the same saved text");
  Ck(back.UndoDepth() == 0 && back.RedoDepth() == 0, row, "load", "a loaded editor starts with empty lists");
  for (const LoadCase& l : c.loads) {
    ed::AliasEditor e;
    std::string msg2;
    Ck(e.Rebind(c.alias, "ZOOMA", msg2), row, "prepare", "the alias is rebound before loading");
    const int bad = e.Load(l.text);
    const std::string label = "text " + Short(l.text);
    Ck(bad == l.bad, row, label.c_str(), "bad lines " + std::to_string(l.bad) + ", got " + std::to_string(bad));
    Ck(e.Resolve(c.alias) == l.resolved, row, label.c_str(), std::string("resolves to ") + l.resolved + ", got " + e.Resolve(c.alias));
    Ck(e.Has(c.alias) == l.has, row, label.c_str(), l.has ? "is an alias" : "is not an alias");
    Ck(e.Count() == static_cast<size_t>(l.count), row, label.c_str(), "aliases in the table " + std::to_string(l.count) + ", got " + std::to_string(e.Count()));
    Ck(e.UndoDepth() == 0 && e.RedoDepth() == 0, row, label.c_str(), "the lists are empty after a load");
  }
  // Reset restores the shipped table and empties the lists
  {
    ed::AliasEditor shipped, e;
    std::string msg3;
    Ck(e.Rebind(c.alias, "ZOOMA", msg3) && e.Remove("AL", msg3) && e.Undo(), row, "reset", "the editor is changed before the reset");
    e.Reset();
    Ck(e.Save() == shipped.Save() && e.Count() == shipped.Count(), row, "reset", "Reset brings back the shipped table");
    Ck(e.UndoDepth() == 0 && e.RedoDepth() == 0, row, "reset", "Reset empties both lists");
    ed::AliasEditor f;
    Ck(f.Load("Q, *R\n") == 0 && f.Count() == 1, row, "reset", "a loaded editor holds only the loaded alias");
    f.Reset();
    Ck(f.Save() == shipped.Save(), row, "reset", "Reset after a load brings back the shipped table");
  }
  // a NUL byte inside a word cannot be written into the generated table: the text is built here; the line is not applied
  const std::string nul(1, '\0');
  for (const std::string& t : {std::string("A") + nul + ", *C\n", std::string("A, *C") + nul + "\n", nul + "A, *C\n"}) {
    ed::AliasEditor e;
    Ck(e.Load(t) == 1 && e.Count() == 0, row, "nul", "a line with a NUL byte in a word is counted as bad and not applied");
  }
}

inline void CheckUndoRedo(const char* row) {
  const RowCase& c = RowFor(row);
  ed::AliasEditor m;
  const std::string initial = m.Save();
  const size_t base = m.Count();
  int n = 0;
  for (const Step& s : c.script) {
    const std::string label = "step " + std::to_string(n++);
    bool ok = false;
    std::string msg;
    if (s.op == 'S') ok = m.Rebind(c.alias, s.text, msg);
    else if (s.op == 'X') ok = m.Remove(c.alias, msg);
    else if (s.op == 'U') ok = m.Undo();
    else ok = m.Redo();
    Ck(ok == s.ok, row, label.c_str(), std::string("result ") + (s.ok ? "true" : "false"));
    Ck(m.Resolve(c.alias) == s.resolved, row, label.c_str(), std::string("resolves to ") + s.resolved + ", got " + m.Resolve(c.alias));
    Ck(m.Has(c.alias) == s.has, row, label.c_str(), s.has ? "is an alias" : "is not an alias");
    Ck(m.UndoDepth() == static_cast<size_t>(s.undo_depth), row, label.c_str(), "undo depth " + std::to_string(s.undo_depth) + ", got " + std::to_string(m.UndoDepth()));
    Ck(m.RedoDepth() == static_cast<size_t>(s.redo_depth), row, label.c_str(), "redo depth " + std::to_string(s.redo_depth) + ", got " + std::to_string(m.RedoDepth()));
    Ck(static_cast<long>(m.Count()) - static_cast<long>(base) == s.delta, row, label.c_str(), "aliases against the start: " + std::to_string(s.delta));
  }
  while (m.Undo()) {
  }
  Ck(m.Save() == initial && m.Count() == base, row, "all undone", "undoing every entry brings back the shipped table");
}

inline void CheckTable(const char* row) {
  for (const SetCase& s : k_table_set) {
    sq::AliasTable t;
    const bool ok = t.Set(s.alias, s.command);
    const std::string label = std::string("set ") + Short(s.alias) + "/" + Short(s.command);
    Ck(ok == s.ok, row, label.c_str(), s.ok ? "accepted" : "refused");
    Ck(t.Has(s.alias) == s.ok && t.Size() == (s.ok ? 1u : 0u), row, label.c_str(), "the table holds the pair only when accepted");
    if (s.ok) Ck(t.Resolve(s.alias) == Up(s.command), row, label.c_str(), "stored in capitals");
  }
  for (const TableLoad& l : k_table_load) {
    sq::AliasTable t;
    const std::string label = "table text " + Short(l.text);
    const int bad = t.Load(l.text);
    Ck(bad == l.bad, row, label.c_str(), "bad lines " + std::to_string(l.bad) + ", got " + std::to_string(bad));
    Ck(t.Size() == static_cast<size_t>(l.size), row, label.c_str(), "size " + std::to_string(l.size) + ", got " + std::to_string(t.Size()));
    std::string want;
    for (const auto& p : l.pairs) {
      Ck(t.Has(p.first) && t.Resolve(p.first) == p.second, row, label.c_str(), std::string("pair ") + p.first + " -> " + p.second);
      want += std::string(p.first) + ", *" + p.second + "\n";
    }
    Ck(t.Save() == want, row, label.c_str(), "the saved text lists the pairs in order");
  }
  sq::AliasTable r;
  Ck(r.Set("AB", "CD") && r.Remove("ab") && !r.Has("AB") && !r.Remove("AB") && r.Size() == 0, row, "remove", "Remove deletes an alias in any letter case and reports false when absent");
}

}  // namespace fam_censushundredfour
