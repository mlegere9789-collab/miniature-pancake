// Shared checks of the census37 family: one function per clause, each running the cases of one Register row from data/fam_censusthirtyseven_data.h (Python oracle).
// Nothing here computes an expectation from the code under test.
#pragma once

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"
#include "data/fam_censusthirtyseven_data.h"
#include "fam_censusthirtyseven_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusthirtyseven {

namespace sv = dino8::kernel::cad2d::sv;

inline const VarSpec& SpecOf(const char* row) {
  for (const VarSpec& s : Specs())
    if (std::string(s.row) == row) return s;
  d8test::Check(false, (std::string("no case table for ") + row).c_str());
  return Specs().front();
}

inline void Ck(bool ok, const char* row, const std::string& label, const std::string& what) { d8test::Check(ok, famh::Where(row, label.c_str(), what.c_str()).c_str()); }

inline std::string Shown(const sv::Store& st, const VarSpec& s) {
  if (s.kind == 2) return st.Str(s.name);
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", st.Num(s.name));
  return b;
}

inline int Code(sv::Res r) {
  switch (r) {
    case sv::Res::Ok: return 0;
    case sv::Res::Unknown: return 1;
    case sv::Res::ReadOnly: return 2;
    case sv::Res::BadType: return 3;
    default: return 4;
  }
}

inline void Seed(sv::Store& st, const VarSpec& s) {
  if (s.ro) st.SetInternal(s.name, s.seed);
  else st.SetText(s.name, s.seed);
}

inline void CheckDefaults(const char* row) {
  const VarSpec& s = SpecOf(row);
  sv::Store imperial(false), metric(true);
  Ck(Shown(imperial, s) == s.default_imperial, row, "imperial", std::string("imperial default of ") + s.name + " is " + Shown(imperial, s) + ", expected " + s.default_imperial);
  Ck(Shown(metric, s) == s.default_metric, row, "metric", std::string("metric default of ") + s.name + " is " + Shown(metric, s) + ", expected " + s.default_metric);
  const sv::Def* d = sv::Find(s.name);
  Ck(d != nullptr, row, "exists", std::string(s.name) + " is not in the registry");
  if (d) {
    const int kind = d->type == sv::Type::Int ? 0 : d->type == sv::Type::Real ? 1 : 2;
    Ck(kind == s.kind, row, "kind", std::string(s.name) + " has the wrong type");
    Ck((d->readonly ? 1 : 0) == s.ro, row, "readonly", std::string(s.name) + " read-only flag");
    Ck((d->drawing ? 1 : 0) == s.saved, row, "saved", std::string(s.name) + " drawing-saved flag");
  }
  std::string lower = s.name;
  for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  Ck(Shown(imperial, s) == s.default_imperial && sv::Find(lower) == d, row, "case", "the name is found in lower case");
  sv::Store probe(false);
  const std::string ghost = std::string(s.name) + "_NOSUCH37";
  Ck(probe.SetText(ghost, "1") == sv::Res::Unknown, row, "unknown text", "a name that is not a setting is reported as unknown by the text setter");
  Ck(probe.SetNumber(ghost, 1) == sv::Res::Unknown, row, "unknown number", "a name that is not a setting is reported as unknown by the number setter");
  Ck(probe.SetInternal(ghost, "1") == sv::Res::Unknown, row, "unknown internal", "a name that is not a setting is reported as unknown by the application's update");
  double dv = -5;
  std::string tv = "keep";
  Ck(!probe.GetNumber(ghost, dv) && dv == -5, row, "ghost number", "reading a number of an unknown name fails and leaves the output alone");
  Ck(!probe.GetText(ghost, tv) && tv == "keep", row, "ghost text", "reading a text of an unknown name fails and leaves the output alone");
  Ck(probe.Num(ghost) == 0 && probe.Str(ghost).empty(), row, "ghost short", "the short readers give 0 and empty for an unknown name");
  const bool number_kind = s.kind != 2;
  dv = -5;
  tv = "keep";
  const bool got_number = probe.GetNumber(s.name, dv), got_text = probe.GetText(s.name, tv);
  Ck(got_number == number_kind, row, "number read", "a number is read exactly from the settings of a number type");
  Ck(got_text == !number_kind, row, "text read", "a text is read exactly from the settings of the text type");
  if (!got_number) Ck(dv == -5, row, "number kept", "a refused number read leaves the output alone");
  if (!got_text) Ck(tv == "keep", row, "text kept", "a refused text read leaves the output alone");
  if (number_kind) Ck(probe.Str(s.name).empty(), row, "str of number", "the short text reader gives empty for a number setting");
  else Ck(probe.Num(s.name) == 0, row, "num of text", "the short number reader gives 0 for a text setting");
}

// The text rules called on their own: an accepted text is written to the output argument whatever it held before, and a refused one is reported by the return value.
inline bool CallRule(const VarSpec& s, const std::string& in, std::string& out) {
  namespace cs = dino8::kernel::cad2d::censusthirtyseven;
  const std::string name = s.name;
  if (name == "GFCLR1" || name == "GFCLR2") return cs::GradientColor(in, out);
  if (name == "WSCURRENT") return cs::WorkspaceName(in, out);
  return cs::LinetypeName(in, out);
}

inline void RunSets(const char* row, const char* group) {
  const VarSpec& s = SpecOf(row);
  int n = 0;
  for (const SetCase& c : s.sets) {
    if (std::string(c.group) != group) continue;
    ++n;
    sv::Store st(false);
    Seed(st, s);
    sv::Res r = sv::Res::Ok;
    const std::string label = std::string(s.name) + " via " + std::to_string(c.via) + " '" + c.input + "'";
    if (c.via == 0) r = st.SetText(s.name, c.input);
    else if (c.via == 1) r = st.SetNumber(s.name, std::strtod(c.input, nullptr));
    else r = st.SetInternal(s.name, c.input);
    Ck(Code(r) == c.result, row, label, "result code " + std::to_string(Code(r)) + ", expected " + std::to_string(c.result));
    Ck(Shown(st, s) == c.after, row, label, "value after is " + Shown(st, s) + ", expected " + c.after);
    if (s.kind == 2 && c.via == 0) {
      std::string out = "#sentinel#";
      const bool accepted = CallRule(s, c.input, out);
      Ck(accepted == (c.result == 0), row, label, "the text rule on its own gives the same verdict");
      if (accepted) Ck(out == c.after, row, label, "the text rule on its own writes " + out + ", expected " + c.after);
    }
  }
  Ck(n > 0, row, group, "the table holds cases for this clause");
}

inline void CheckAccepted(const char* row) { RunSets(row, "c2"); }
inline void CheckRefused(const char* row) { RunSets(row, "c3"); }

inline void CheckPersistence(const char* row) {
  const VarSpec& s = SpecOf(row);
  sv::Store st(false);
  Seed(st, s);
  Ck(Shown(st, s) == s.seed_after, row, "seed", std::string("the seed reads back as ") + s.seed_after);
  const std::string text = st.SaveDrawing();
  std::istringstream in(text);
  std::string line;
  bool found = false;
  int named = 0;
  const std::string key = std::string(s.name) + "=";
  while (std::getline(in, line)) {
    if (line.compare(0, key.size(), key) == 0) ++named;
    if (!std::string(s.save_line).empty() && line == s.save_line) found = true;
  }
  if (std::string(s.save_line).empty()) Ck(named == 0, row, "not saved", std::string(s.name) + " is not written to the drawing text");
  else Ck(found && named == 1, row, "saved", std::string("the drawing text holds exactly ") + s.save_line);
  sv::Store fresh(false);
  fresh.LoadDrawing(text);
  Ck(Shown(fresh, s) == s.reload_fresh, row, "fresh", "a fresh store shows " + Shown(fresh, s) + " after loading, expected " + s.reload_fresh);
  // The loader counts the lines it applies: a line without an equals sign, an unknown name, a session setting, a read-only setting and a refused value are skipped.
  {
    sv::Store loader(false);
    std::string refused;
    for (const SetCase& c : s.sets)
      if (refused.empty() && std::string(c.group) == "c3" && c.via == 0 && c.result != 0) refused = c.input;
    const bool applies = s.saved && !s.ro;
    std::string load_text = "junk without an equals sign\nNOSUCHSETTING37=1\n";
    if (!s.ro) load_text += std::string(s.name) + "=" + s.seed_after + "\n";
    else if (s.saved) load_text += std::string(s.save_line) + "\n";
    if (!s.ro && !refused.empty() && s.saved) load_text += std::string(s.name) + "=" + refused + "\n" + s.name + "=" + refused + "\n";
    const int applied = loader.LoadDrawing(load_text);
    Ck(applied == (applies ? 1 : 0), row, "applied", "the loader applied " + std::to_string(applied) + " lines, expected " + (applies ? "1" : "0"));
    Ck(Shown(loader, s) == (applies ? s.seed_after : s.default_imperial), row, "loaded", "after the load the value is " + Shown(loader, s));
  }
  sv::Store kept(false);
  Seed(kept, s);
  kept.LoadDrawing("");
  Ck(Shown(kept, s) == s.reload_kept, row, "kept", "after loading an empty text the store shows " + Shown(kept, s) + ", expected " + s.reload_kept);
}

}  // namespace fam_censusthirtyseven
