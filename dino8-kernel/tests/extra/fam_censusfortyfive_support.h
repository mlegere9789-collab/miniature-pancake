// Shared checks of the censusfortyfive family (Revit census rows that name a parameter, a schedule field, a family type value or a view setting:
// parameter types, project information, level, type, room and reference plane values). A case is a short script of steps on one declared values table;
// every step carries the expected answer, computed by the independent Python model in tools/xo/family_harness/gen_censusfortyfive.py.
// Nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/sq45_declared_values.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusfortyfive {

namespace dv = dino8::kernel::declared_values;

struct Step {
  const char* op;    // "set", "many", "get", "save", "load", "undo", "redo", "reset"
  const char* a;     // name, text to load, or batch "n=v;n=v"
  const char* b;     // value
  const char* want;  // the expected answer
};

struct Case {
  const char* label;
  const char* group;
  std::vector<Step> steps;
};

inline std::vector<dv::Spec> SpecsOf(const std::string& group) {
  if (group == "paramtype") return dv::ParameterTypeValues();
  if (group == "projectinfo") return dv::ProjectInformationValues();
  if (group == "level") return dv::LevelValues();
  if (group == "typeparam") return dv::TypeParameterValues();
  if (group == "room") return dv::RoomValues();
  return dv::ReferencePlaneValues();
}

inline std::string Answer(const dv::Result& r) { return r.ok ? std::string("ok") : "no:" + r.message; }

inline std::vector<std::pair<std::string, std::string>> Pairs(const std::string& batch) {
  std::vector<std::pair<std::string, std::string>> out;
  size_t pos = 0;
  while (pos <= batch.size()) {
    size_t end = batch.find(';', pos);
    if (end == std::string::npos) end = batch.size();
    const std::string item = batch.substr(pos, end - pos);
    const size_t eq = item.find('=');
    out.push_back({item.substr(0, eq), item.substr(eq + 1)});
    pos = end + 1;
  }
  return out;
}

inline std::string Run(dv::Table& t, const Step& s) {
  const std::string op = s.op, a = s.a, b = s.b;
  if (op == "set") return Answer(t.Set(a, b));
  if (op == "many") return Answer(t.SetMany(Pairs(a)));
  if (op == "get") return t.Get(a);
  if (op == "save") return t.Save();
  if (op == "load") return Answer(t.Load(a));
  if (op == "undo") return t.Undo() ? "yes" : "no";
  if (op == "redo") return t.Redo() ? "yes" : "no";
  t.Reset();  // "reset"
  return "ok";
}

inline void RunClause(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    dv::Table t(SpecsOf(c.group));
    int n = 0, bad = 0;
    std::string first_bad;
    for (const Step& s : c.steps) {
      const std::string got = Run(t, s);
      ++n;
      if (got == s.want) continue;
      if (++bad == 1) {
        first_bad = std::string("step ") + std::to_string(n) + " " + s.op + " " + s.a + " " + s.b;
        std::fprintf(stderr, "%s [%s] %s %s: got [%s] want [%s]\n", row, c.label, clause, first_bad.c_str(), got.c_str(), s.want);
      }
    }
    const std::string what = std::string(clause) + (bad ? " " + first_bad : std::string(" all ") + std::to_string(n) + " steps answer as the model says");
    d8test::Check(bad == 0, famh::Where(row, c.label, what.c_str()).c_str());
  }
}

}  // namespace fam_censusfortyfive
