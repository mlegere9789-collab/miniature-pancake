// Shared checks of the census92 family: one function per clause of one Register row. Expected values are in
// data/fam_censusninetytwo_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/censusninetytwo_formula.h"
#include "dino8/kernel/censusninetytwo_outline.h"
#include "data/fam_censusninetytwo_data.h"
#include "fam_censusninetytwo_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusninetytwo {

namespace fx = dino8::kernel::censusninetytwo_formula;
namespace ol = dino8::kernel::censusninetytwo_outline;

inline void Ck(bool ok, const char* row, const std::string& label, const std::string& what) { d8test::Check(ok, famh::Where(row, label.c_str(), what.c_str()).c_str()); }

inline bool StartsWith(const std::string& s, const std::string& p) { return s.compare(0, p.size(), p) == 0; }

inline fx::Value ToValue(const Arg& a) {
  switch (a.t) {
    case 't': return fx::Txt(a.s);
    case 'i': return fx::Num(std::numeric_limits<double>::infinity());
    case 'm': return fx::Num(-std::numeric_limits<double>::infinity());
    case 'a': return fx::Num(std::numeric_limits<double>::quiet_NaN());
    default: return fx::Num(a.n);
  }
}

inline std::vector<fx::Value> ToValues(const FCase& c) {
  std::vector<fx::Value> v;
  for (const Arg& a : c.args) v.push_back(ToValue(a));
  return v;
}

inline const FormulaRow& FormulaFor(const char* row) {
  for (const FormulaRow& r : k_formula_rows)
    if (std::string(r.row) == row) return r;
  d8test::Check(false, (std::string(row) + " has a formula row").c_str());
  return k_formula_rows.front();
}

inline std::string Label(const FCase& c, size_t i) {
  std::string s = std::string(c.fn) + "#" + std::to_string(i) + "(";
  for (const Arg& a : c.args) s += (a.t == 't' ? std::string("'") + a.s + "'" : std::to_string(a.n)) + ",";
  return s + ")";
}

// within 1e-12 absolute plus 1e-12 relative, texts exactly
inline void CheckAccepted(const char* row, const FCase& c, size_t i, const char* what) {
  const fx::Result r = fx::Call(c.fn, ToValues(c));
  const std::string lab = Label(c, i);
  Ck(r.ok, row, lab, std::string(what) + ": accepted");
  if (!r.ok) return;
  if (c.res.t == 't') {
    Ck(r.value.is_text && r.value.text == c.res.s, row, lab, std::string(what) + ": text result");
  } else {
    const double want = c.res.n;
    Ck(!r.value.is_text && std::fabs(r.value.number - want) <= 1e-12 + 1e-12 * std::fabs(want), row, lab,
       std::string(what) + ": value " + std::to_string(r.value.number) + " want " + std::to_string(want));
  }
}

inline void CheckRefused(const char* row, const FCase& c, size_t i, const char* what) {
  const fx::Result r = fx::Call(c.fn, ToValues(c));
  const std::string lab = Label(c, i);
  Ck(!r.ok, row, lab, std::string(what) + ": refused");
  Ck(StartsWith(r.message, std::string(c.fn) + ": "), row, lab, std::string(what) + ": message starts with the name, got '" + r.message + "'");
  if (std::string(c.msg) != "") Ck(r.message == c.msg, row, lab, std::string(what) + ": message '" + r.message + "' want '" + c.msg + "'");
}

inline void CheckValues(const char* row) {
  const FormulaRow& f = FormulaFor(row);
  Ck(fx::Names() == std::vector<std::string>(k_names.begin(), k_names.end()), row, f.fn, "declared names equal the oracle list");
  Ck(fx::Declared(f.fn), row, f.fn, "declared");
  for (size_t i = 0; i < f.values.size(); ++i) CheckAccepted(row, f.values[i], i, "value");
}

inline void CheckSpelling(const char* row) {
  const FormulaRow& f = FormulaFor(row);
  for (size_t i = 0; i < f.spell.size(); ++i) {
    Ck(fx::Declared(f.spell[i].fn), row, f.spell[i].fn, "declared under this spelling");
    CheckAccepted(row, f.spell[i], i, "spelling");
  }
  for (size_t i = 0; i + 1 < k_unknown_names.size(); i += 2) {
    const char* nm = k_unknown_names[i];
    const std::string up = k_unknown_names[i + 1];
    Ck(!fx::Declared(nm), row, nm, "unknown name is not declared");
    const fx::Result r = fx::Call(nm, {fx::Num(1.0)});
    Ck(!r.ok, row, nm, "unknown name refused");
    Ck(r.message == up + ": unknown function", row, nm, "unknown name message is the upper-case name and the reason, got '" + r.message + "'");
  }
}

inline void CheckArity(const char* row) {
  const FormulaRow& f = FormulaFor(row);
  Ck(!f.arity.empty(), row, f.fn, "arity cases exist");
  for (size_t i = 0; i < f.arity.size(); ++i) CheckRefused(row, f.arity[i], i, "argument count");
}

inline void CheckTypes(const char* row) {
  const FormulaRow& f = FormulaFor(row);
  Ck(!f.types.empty(), row, f.fn, "type cases exist");
  for (size_t i = 0; i < f.types.size(); ++i) CheckRefused(row, f.types[i], i, "argument type");
}

inline void CheckDomain(const char* row) {
  const FormulaRow& f = FormulaFor(row);
  Ck(!f.edge.empty() || !f.domain.empty(), row, f.fn, "boundary cases exist");
  for (size_t i = 0; i < f.domain.size(); ++i) CheckRefused(row, f.domain[i], i, "domain");
  for (size_t i = 0; i < f.edge.size(); ++i) CheckAccepted(row, f.edge[i], i, "edge");
}

// ---- outline model
inline const OutlineRow& OutlineFor(const char* row) {
  for (const OutlineRow& r : k_outline_rows)
    if (std::string(r.row) == row) return r;
  d8test::Check(false, (std::string(row) + " has an outline row").c_str());
  return k_outline_rows.front();
}

// Runs one script on a fresh model, checking every step; the model text before each refused step must equal the text after it.
inline void RunScript(const char* row, const OScript& sc, bool must_end_refused, std::vector<std::string>* dumps) {
  ol::Model m;
  std::string want_dump = ol::Model().Dump();   // the model text after the step before; an empty text in the table means "unchanged"
  for (size_t i = 0; i < sc.steps.size(); ++i) {
    const OStep& st = sc.steps[i];
    if (std::string(st.dump) != "") want_dump = st.dump;
    const std::string lab = std::string(sc.label) + "#" + std::to_string(i) + " " + st.cmd;
    const std::string before = m.Dump();
    const size_t ub = m.UndoDepth(), rb = m.RedoDepth();
    const ol::Reply r = m.Run(st.cmd);
    Ck(r.ok == st.ok, row, lab, "reply ok flag is " + std::string(st.ok ? "true" : "false") + ", message '" + r.message + "'");
    Ck(r.message == st.msg, row, lab, "reply message '" + r.message + "' want '" + st.msg + "'");
    Ck(m.Dump() == want_dump, row, lab, "model text\n" + m.Dump() + "want\n" + want_dump);
    Ck(m.UndoDepth() == static_cast<size_t>(st.undo) && m.RedoDepth() == static_cast<size_t>(st.redo), row, lab, "undo and redo depths");
    if (!st.ok) {
      Ck(m.Dump() == before && m.UndoDepth() == ub && m.RedoDepth() == rb, row, lab, "a refused command changes nothing");
    }
    if (dumps) dumps->push_back(want_dump);
  }
  if (must_end_refused) Ck(!sc.steps.empty() && !sc.steps.back().ok, row, sc.label, "the script ends in a refused command");
}

inline void CheckEffects(const char* row) {
  const OutlineRow& r = OutlineFor(row);
  Ck(!r.eff.empty(), row, "effects", "effect scripts exist");
  for (const OScript& sc : r.eff) RunScript(row, sc, false, nullptr);
  for (const OScript& sc : k_common_eff) RunScript(row, sc, false, nullptr);
}

inline void CheckRefusals(const char* row) {
  const OutlineRow& r = OutlineFor(row);
  Ck(!r.ref.empty(), row, "refusals", "refusal scripts exist");
  for (const OScript& sc : r.ref) RunScript(row, sc, true, nullptr);
  for (const OScript& sc : k_common_ref) RunScript(row, sc, true, nullptr);
}

inline void CheckUndo(const char* row) {
  const OutlineRow& r = OutlineFor(row);
  Ck(!r.und.empty(), row, "undo", "undo scripts exist");
  for (const OScript& sc : r.und) RunScript(row, sc, false, nullptr);
  ol::Model m;
  Ck(!m.Run("undo").ok && !m.Run("redo").ok, row, "undo", "undo and redo on a new model are refused");
}

inline void CheckSaveReload(const char* row) {
  const OutlineRow& r = OutlineFor(row);
  std::vector<const OScript*> all;
  for (const OScript& sc : r.eff) all.push_back(&sc);
  for (const OScript& sc : k_common_eff) all.push_back(&sc);
  for (const OScript* scp : all) {
    const OScript& sc = *scp;
    ol::Model m;
    std::string want = ol::Model().Dump();
    for (size_t i = 0; i < sc.steps.size(); ++i) {
      m.Run(sc.steps[i].cmd);
      if (std::string(sc.steps[i].dump) != "") want = sc.steps[i].dump;
      const std::string lab = std::string(sc.label) + "#" + std::to_string(i);
      ol::Model fresh;
      Ck(fresh.Load(m.Dump()), row, lab, "the model text loads");
      Ck(fresh.Dump() == m.Dump(), row, lab, "the loaded model writes the same text");
      Ck(fresh.Dump() == want, row, lab, "the loaded model text equals the oracle text");
    }
  }
}

inline void CheckBadLoads(const char* row) {
  const OutlineRow& r = OutlineFor(row);
  ol::Model m;
  const OScript& sc = r.eff.front();
  for (const OStep& st : sc.steps) m.Run(st.cmd);
  const std::string keep = m.Dump();
  for (size_t i = 0; i < k_bad_loads.size(); ++i) {
    Ck(!m.Load(k_bad_loads[i]), row, "bad#" + std::to_string(i), "malformed model text refused");
    Ck(m.Dump() == keep, row, "bad#" + std::to_string(i), "a refused load leaves the model unchanged");
  }
  Ck(m.Load(keep) && m.Dump() == keep, row, "good", "the model's own text loads");
  for (size_t i = 0; i < k_good_loads.size(); ++i) {
    ol::Model fresh;
    Ck(fresh.Load(k_good_loads[i].text), row, "good#" + std::to_string(i), "model text in a looser layout loads");
    Ck(fresh.Dump() == k_good_loads[i].dump, row, "good#" + std::to_string(i), "the loaded model text equals the oracle text");
  }
}

}  // namespace fam_censusninetytwo
