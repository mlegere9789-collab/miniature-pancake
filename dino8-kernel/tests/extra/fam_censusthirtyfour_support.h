// Shared checks of the censusthirtyfour family (Revit census rows that name a setting: view template include flags, view cube, script editor, print setup and
// schedule display options). A case is a short script of steps on up to three settings tables (v, t, i); every step carries the expected answer, computed by the
// independent Python model in tools/xo/family_harness/gen_censusthirtyfour.py. Nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/sq34_setting_tables.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusthirtyfour {

namespace st = dino8::kernel::setting_tables;

struct Step {
  const char* op;    // "v.set", "t.get", "i.save", "apply", "v.sched", ...
  const char* a;     // name, text to load, batch "n=v;n=v", or the schedule title
  const char* b;     // value, or the schedule items "type:qty,type:qty"
  const char* want;  // the expected answer
};

struct Case {
  const char* label;
  const char* group;
  std::vector<Step> steps;
};

struct Tables {
  st::Table v, t, i;
};

inline std::vector<st::Spec> SpecsOf(const std::string& group) {
  if (group == "viewtemplate") return st::ViewTemplateParameters();
  if (group == "viewcube") return st::ViewCubeSettings();
  if (group == "scripting") return st::ScriptEditorSettings();
  if (group == "print") return st::PrintSetupSettings();
  return st::ScheduleDisplaySettings();
}

inline Tables MakeTables(const std::string& group) {
  const std::vector<st::Spec> none;
  if (group == "viewtemplate") return {st::Table(st::ViewTemplateParameters()), st::Table(st::ViewTemplateParameters()), st::Table(st::ViewTemplateIncludes())};
  return {st::Table(SpecsOf(group)), st::Table(none), st::Table(none)};
}

inline std::string Answer(const st::Result& r) { return r.ok ? std::string("ok") : "no:" + r.message; }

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

inline std::vector<st::ScheduleItem> ItemsOf(const std::string& text) {
  std::vector<st::ScheduleItem> out;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t end = text.find(',', pos);
    if (end == std::string::npos) end = text.size();
    const std::string item = text.substr(pos, end - pos);
    const size_t colon = item.find(':');
    st::ScheduleItem it;
    it.type = item.substr(0, colon);
    it.quantity = std::stol(item.substr(colon + 1));
    out.push_back(it);
    pos = end + 1;
  }
  return out;
}

inline std::string Run(Tables& t, const Step& s) {
  const std::string op = s.op, a = s.a, b = s.b;
  if (op == "apply") return Answer(st::ApplyViewTemplate(t.t, t.i, t.v));
  st::Table& tab = op[0] == 'v' ? t.v : (op[0] == 't' ? t.t : t.i);
  const std::string name = op.substr(2);
  if (name == "set") return Answer(tab.Set(a, b));
  if (name == "many") return Answer(tab.SetMany(Pairs(a)));
  if (name == "get") return tab.Get(a);
  if (name == "save") return tab.Save();
  if (name == "load") return Answer(tab.Load(a));
  if (name == "undo") return tab.Undo() ? "yes" : "no";
  if (name == "redo") return tab.Redo() ? "yes" : "no";
  if (name == "reset") {
    tab.Reset();
    return "ok";
  }
  std::string joined;
  const std::vector<std::string> lines = st::ScheduleLines(tab, a, ItemsOf(b));
  for (size_t k = 0; k < lines.size(); ++k) joined += (k ? "\n" : "") + lines[k];
  return joined;  // "sched"
}

inline void RunClause(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    Tables t = MakeTables(c.group);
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

}  // namespace fam_censusthirtyfour
