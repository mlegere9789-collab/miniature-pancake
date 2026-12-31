// Shared checks of the census83 family: one function per clause kind, each looping over the cases of one Register row.
// Expected values are in data/fam_censuseightythree_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "dino8/kernel/canvas_doc_censuseightythree.h"
#include "fam_censuseightythree_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censuseightythree {

namespace k = dino8::kernel::censuseightythree;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

// Runs the lines of a case on a fresh model of the case's mode and compares each result word and the final dump.
template <class M>
inline void RunLines(M& m, const char* row, const std::string& label, const std::vector<const char*>& lines, const std::vector<const char*>& results, const char* dump) {
  Ck(lines.size() == results.size(), row, label.c_str(), "one expected result per line");
  for (std::size_t i = 0; i < lines.size() && i < results.size(); ++i) {
    const std::string got = m.Exec(lines[i]);
    Ck(got == results[i], row, label.c_str(), "line " + std::to_string(i) + " [" + lines[i] + "] gave [" + got + "], want [" + results[i] + "]");
  }
  Ck(m.Dump() == dump, row, label.c_str(), "final state text [" + m.Dump() + "] want [" + dump + "]");
}

inline std::string CaseLabel(const Case& c, std::size_t index) { return std::string(c.tag) + "#" + std::to_string(index); }

// c1: every command word of the row is in the model's command list.
inline void CheckCommands(const char* row, int mode, const std::vector<const char*>& names) {
  const std::vector<std::string> list = mode == 0 ? k::Doc::Commands() : k::OptionSet::Commands();
  for (const char* n : names) {
    bool found = false;
    for (const std::string& c : list)
      if (c == n) found = true;
    Ck(found, row, n, "the command is in the command list");
  }
}

// c2, c3, c5: all cases of the row with this tag.
inline void CheckCases(const char* row, const char* tag, const std::vector<Case>& cases) {
  int ran = 0;
  for (std::size_t i = 0; i < cases.size(); ++i) {
    const Case& c = cases[i];
    if (std::string(c.row) != row || std::string(c.tag) != tag) continue;
    ++ran;
    if (c.mode == 0) {
      k::Doc d;
      RunLines(d, row, CaseLabel(c, i), c.lines, c.results, c.dump);
    } else {
      k::OptionSet o;
      RunLines(o, row, CaseLabel(c, i), c.lines, c.results, c.dump);
    }
  }
  Ck(ran > 0, row, tag, "the row has cases with this tag");
}

// Load texts: the count of refused lines and the state afterwards.
template <class M>
inline void LoadOne(const char* row, const std::string& label, const LoadCase& lc) {
  M m;
  for (const char* s : lc.setup) m.Exec(s);
  const int bad = m.Load(lc.text);
  Ck(bad == lc.bad, row, label.c_str(), "bad line count " + std::to_string(bad) + " want " + std::to_string(lc.bad));
  Ck(lc.after.size() == lc.after_results.size(), row, label.c_str(), "one expected result per follow-up line");
  for (std::size_t i = 0; i < lc.after.size() && i < lc.after_results.size(); ++i) {
    const std::string got = m.Exec(lc.after[i]);
    Ck(got == lc.after_results[i], row, label.c_str(), "follow-up [" + std::string(lc.after[i]) + "] gave [" + got + "], want [" + lc.after_results[i] + "]");
  }
  Ck(m.Dump() == lc.dump, row, label.c_str(), "state after Load [" + m.Dump() + "] want [" + lc.dump + "]");
}

inline void CheckLoads(const char* row, const std::vector<LoadCase>& loads) {
  int ran = 0;
  for (std::size_t i = 0; i < loads.size(); ++i) {
    if (std::string(loads[i].row) != row) continue;
    ++ran;
    const std::string label = "load#" + std::to_string(i);
    if (loads[i].mode == 0) LoadOne<k::Doc>(row, label, loads[i]);
    else LoadOne<k::OptionSet>(row, label, loads[i]);
  }
  Ck(ran > 0, row, "load", "the row has load cases");
}

// c4: the saved text of the final state of every case of the row reloads to the same text, a loaded model has no history.
template <class M>
inline void RoundTripOne(const char* row, const std::string& label, const Case& c) {
  M m;
  for (const char* s : c.lines) m.Exec(s);
  const std::string saved = m.Save();
  M back;
  const int bad = back.Load(saved);
  Ck(bad == 0, row, label.c_str(), "the saved text loads without refused lines");
  Ck(back.Save() == saved, row, label.c_str(), "the reloaded model saves the same text");
  Ck(back.Exec("undo") == "error: nothing to undo", row, label.c_str(), "a loaded model has no undo history");
  Ck(back.Exec("redo") == "error: nothing to redo", row, label.c_str(), "a loaded model has no redo history");
}

inline void CheckRoundTrip(const char* row, const std::vector<Case>& cases) {
  int ran = 0;
  for (std::size_t i = 0; i < cases.size(); ++i) {
    if (std::string(cases[i].row) != row) continue;
    ++ran;
    const std::string label = "roundtrip#" + std::to_string(i);
    if (cases[i].mode == 0) RoundTripOne<k::Doc>(row, label, cases[i]);
    else RoundTripOne<k::OptionSet>(row, label, cases[i]);
  }
  Ck(ran > 0, row, "roundtrip", "the row has cases");
}

}  // namespace fam_censuseightythree
