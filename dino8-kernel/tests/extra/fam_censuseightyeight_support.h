// Shared checks of the census88 family: one function per clause kind, each looping over the cases of one Register row.
// Expected values are in data/fam_censuseightyeight_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/command_prompt_census88.h"
#include "fam_censuseightyeight_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censuseightyeight {

namespace k = dino8::kernel::commandprompt_censuseightyeight;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline std::string At(const char* what, const char* in) { return std::string(what) + " for entry \"" + in + "\""; }

inline k::OptKind KindOf(const std::string& s) {
  if (s == "switch") return k::OptKind::Switch;
  if (s == "real") return k::OptKind::Real;
  if (s == "whole") return k::OptKind::Whole;
  if (s == "colour") return k::OptKind::Colour;
  return k::OptKind::Words;
}

inline std::vector<std::string> Words(const char* joined) {
  std::vector<std::string> out;
  std::string cur;
  for (const char* c = joined; *c != '\0'; ++c) {
    if (*c == '|') {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += *c;
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

inline std::vector<k::OptSpec> MakeSpecs(const SetDecl& d) {
  std::vector<k::OptSpec> out;
  for (const OptDecl& o : d.opts) {
    k::OptSpec s;
    s.name = o.name;
    s.kind = KindOf(o.kind);
    s.def = o.def;
    s.lo = o.lo;
    s.hi = o.hi;
    s.words = Words(o.words);
    out.push_back(s);
  }
  return out;
}

inline const SetDecl* FindSet(const std::vector<SetDecl>& sets, const char* name) {
  for (const SetDecl& s : sets) {
    if (std::string(s.set) == name) return &s;
  }
  return nullptr;
}

inline std::string Joined(const k::Prompt& p) {
  std::string s;
  for (std::size_t i = 0; i < p.Count(); ++i) {
    if (i != 0) s += "|";
    s += p.Value(i);
  }
  return s;
}

// c1: the declared options of a set (from the header) equal the oracle's declaration: names, kinds, defaults, ranges, words; a fresh prompt holds the defaults.
inline void CheckDecl(const char* row, const SetDecl& want, const std::vector<k::OptSpec>& have) {
  Ck(have.size() == want.opts.size(), row, want.set, "the set has the declared number of options");
  if (have.size() != want.opts.size()) return;
  for (std::size_t i = 0; i < have.size(); ++i) {
    const OptDecl& w = want.opts[i];
    const k::OptSpec& h = have[i];
    Ck(h.name == w.name, row, w.name, "option name");
    Ck(h.kind == KindOf(w.kind), row, w.name, "option kind");
    Ck(h.def == w.def, row, w.name, "option default");
    if (h.kind == k::OptKind::Real || h.kind == k::OptKind::Whole) {
      Ck(h.lo == w.lo, row, w.name, "option lower bound");
      Ck(h.hi == w.hi, row, w.name, "option upper bound");
    }
    if (h.kind == k::OptKind::Words) Ck(h.words == Words(w.words), row, w.name, "option words");
  }
  k::Prompt fresh(have);
  for (std::size_t i = 0; i < have.size(); ++i) Ck(fresh.IndexOf(want.opts[i].name) == static_cast<int>(i), row, want.opts[i].name, "position of the option by name");
  Ck(fresh.IndexOf("no_such_option") == -1 && fresh.IndexOf("") == -1, row, want.set, "unknown names have no position");
  Ck(fresh.Count() == have.size(), row, want.set, "option count");
  std::string expect;
  for (std::size_t i = 0; i < want.opts.size(); ++i) expect += std::string(i != 0 ? "|" : "") + want.opts[i].def;
  Ck(Joined(fresh) == expect, row, want.set, "a fresh prompt holds the defaults");
  Ck(fresh.UndoDepth() == 0 && fresh.RedoDepth() == 0, row, want.set, "a fresh prompt has no history");
}

// Replays every script of the given label and set against a prompt built from specs.
inline int CheckScripts(const char* row, const std::vector<Script>& scripts, const char* set, const char* label, const std::vector<k::OptSpec>& specs) {
  int n = 0;
  for (const Script& sc : scripts) {
    if (std::string(sc.set) != set || std::string(sc.label) != label) continue;
    ++n;
    k::Prompt p(specs);
    for (std::size_t i = 0; i < sc.steps.size(); ++i) {
      const Step& st = sc.steps[i];
      std::string where = std::string(sc.label) + "/" + sc.set + "#" + std::to_string(i);
      std::string in = st.in;
      if (in == "!undo" || in == "!redo") {
        bool got = in == "!undo" ? p.Undo() : p.Redo();
        Ck((got ? 1 : 0) == st.result, row, where.c_str(), At("undo or redo outcome", st.in));
      } else if (in == "!save") {
        Ck(p.Save() == st.save_text, row, where.c_str(), "saved text");
      } else if (in.compare(0, 6, "!load:") == 0) {
        int bad = p.Load(in.substr(6));
        Ck(bad == st.result, row, where.c_str(), At("refused lines of the load", st.in));
      } else {
        std::string msg;
        k::Result r = p.Apply(in, &msg);
        Ck(static_cast<int>(r) == st.result, row, where.c_str(), At("result", st.in));
        Ck(msg == st.message, row, where.c_str(), At("message", st.in));
      }
      Ck(Joined(p) == st.values, row, where.c_str(), At("values after", st.in));
      Ck(static_cast<int>(p.UndoDepth()) == st.undo, row, where.c_str(), At("undo depth after", st.in));
      Ck(static_cast<int>(p.RedoDepth()) == st.redo, row, where.c_str(), At("redo depth after", st.in));
    }
  }
  Ck(n > 0, row, label, std::string("scripts exist for ") + set + "/" + label);
  return n;
}

inline k::NumberSpec NumSpec(const NumDecl& d) {
  k::NumberSpec s;
  s.whole = d.whole;
  s.lo = d.lo;
  s.hi = d.hi;
  s.lo_excl = d.lo_excl;
  s.has_default = d.has_def;
  s.def = d.def;
  return s;
}

inline void CheckOutcome(const char* row, const char* label, const k::Outcome& o, const GetCase& c) {
  Ck(static_cast<int>(o.result) == c.result, row, label, At("result", c.in));
  Ck(o.text == c.text, row, label, At("text", c.in));
  Ck(o.message == c.message, row, label, At("message", c.in));
  Ck(o.index == c.index, row, label, At("index", c.in));
}

inline void CheckNumbers(const char* row, const std::vector<NumDecl>& specs, const std::vector<GetCase>& cases) {
  for (const GetCase& c : cases) CheckOutcome(row, "number", k::GetNumber(NumSpec(specs[static_cast<std::size_t>(c.spec)]), c.in), c);
}

inline void CheckStrings(const char* row, const std::vector<TextDecl>& specs, const std::vector<GetCase>& cases) {
  for (const GetCase& c : cases) {
    const TextDecl& d = specs[static_cast<std::size_t>(c.spec)];
    k::TextSpec s;
    s.max_len = d.max_len;
    s.has_default = d.has_def;
    s.def = d.def;
    CheckOutcome(row, "string", k::GetString(s, c.in), c);
  }
}

inline void CheckPoints(const char* row, const std::vector<PointCase>& cases) {
  for (const PointCase& c : cases) {
    k::Outcome o = k::GetPoint(c.last, c.in);
    Ck(static_cast<int>(o.result) == c.result, row, "point", At("result", c.in));
    Ck(o.text == c.text, row, "point", At("text", c.in));
    Ck(o.message == c.message, row, "point", At("message", c.in));
  }
}

inline void CheckWords(const char* row, const std::vector<std::vector<std::string>>& lists, const std::vector<GetCase>& cases) {
  for (const GetCase& c : cases) CheckOutcome(row, "option", k::GetOption(lists[static_cast<std::size_t>(c.spec)], c.in), c);
}

inline void CheckClassify(const char* row, const std::vector<ClassCase>& cases) {
  for (const ClassCase& c : cases) {
    std::string v;
    k::Entry e = k::Classify(c.in, &v);
    Ck(static_cast<int>(e) == c.entry, row, "classify", At("entry kind", c.in));
    Ck(v == c.value, row, "classify", At("value", c.in));
  }
}

inline void CheckResults(const char* row, const std::vector<ResultCase>& cases, const char* const names[4]) {
  for (int i = 0; i < 4; ++i) Ck(std::string(k::ResultName(static_cast<k::Result>(i))) == names[i], row, "name", "result word of code " + std::to_string(i));
  for (const ResultCase& c : cases) {
    k::Result r = k::Result::Nothing;
    bool ok = k::ParseResult(c.in, &r);
    Ck(ok == c.ok, row, "parse", At("read or refused", c.in));
    if (ok && c.ok) Ck(static_cast<int>(r) == c.code, row, "parse", At("code", c.in));
  }
}

inline void CheckReads(const char* row, const std::vector<ReadCase>& real_cases, const std::vector<ReadCase>& whole_cases) {
  for (const ReadCase& c : real_cases) {
    double v = -777.0;
    bool ok = k::ParseReal(c.in, &v);
    Ck(ok == c.ok, row, "real", At("read or refused", c.in));
    if (ok && c.ok) Ck(v == c.value, row, "real", At("value", c.in));
  }
  for (const ReadCase& c : whole_cases) {
    long v = -777;
    bool ok = k::ParseWhole(c.in, &v);
    Ck(ok == c.ok, row, "whole", At("read or refused", c.in));
    if (ok && c.ok) Ck(static_cast<double>(v) == c.value, row, "whole", At("value", c.in));
  }
}

}  // namespace fam_censuseightyeight
