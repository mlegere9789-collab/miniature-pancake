// Runner of the census40 family: executes the scripted steps of one clause of one Register row against the real classes of
// dino8/kernel/interop_profile.h. Expected outcomes are in data/fam_exchange_settings_data.h (separate Python reference model);
// nothing here derives an expectation from the code under test, it only compares before and after states for the "refusal changes nothing" clauses.
#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "data/fam_exchange_settings_data.h"
#include "dino8/kernel/interop_profile.h"
#include "fam_exchange_settings_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_exchange_settings {

inline std::vector<std::string> SplitBar(const char* s) {
  std::vector<std::string> r;
  const std::string t = s;
  if (t.empty()) return r;
  std::size_t at = 0;
  for (;;) {
    const std::size_t bar = t.find('|', at);
    if (bar == std::string::npos) {
      r.push_back(t.substr(at));
      break;
    }
    r.push_back(t.substr(at, bar - at));
    at = bar + 1;
  }
  return r;
}

inline dino8::kernel::interop::OptionSpec ToSpec(const SpecRow& r) {
  using dino8::kernel::interop::OptionType;
  dino8::kernel::interop::OptionSpec s;
  s.key = r.key;
  s.type = r.type == kBool ? OptionType::Bool : r.type == kEnum ? OptionType::Enum : r.type == kWhole ? OptionType::Whole : OptionType::Text;
  s.values = SplitBar(r.values);
  s.lo = r.lo;
  s.hi = r.hi;
  s.max_len = static_cast<std::size_t>(r.max_len);
  s.prefix = r.prefix;
  s.default_text = r.default_text;
  s.needs_key = r.needs_key;
  s.needs_values = SplitBar(r.needs_values);
  return s;
}

inline std::vector<dino8::kernel::interop::OptionSpec> ProfileSpecs(int profile) {
  std::vector<dino8::kernel::interop::OptionSpec> v;
  for (int i = 0; i < k_profiles[profile].count; ++i) v.push_back(ToSpec(k_profiles[profile].rows[i]));
  return v;
}

inline std::string Names(const dino8::kernel::interop::SetupList& l) {
  std::string r;
  const std::vector<std::string> n = l.Names();
  for (std::size_t i = 0; i < n.size(); ++i) r += (i ? "|" : "") + n[i];
  return r;
}

// One scripted step on an option profile; returns the first mismatch ("" when all expectations hold).
inline std::string StepOption(dino8::kernel::interop::OptionProfile& p, const Step& s) {
  std::string msg, got, before = p.ToText();
  const std::size_t u0 = p.UndoDepth(), r0 = p.RedoDepth();
  bool ok = false;
  switch (s.op) {
    case 'S': ok = p.Set(s.a, s.b, &msg); break;
    case 'G': ok = p.Get(s.a, &got); if (p.Has(s.a) != s.ok) return "Has disagrees with the expected presence"; if (ok && s.want != nullptr && got != s.want) return "value " + got + " want " + s.want; break;
    case 'T': ok = true; break;
    case 'F': ok = p.FromText(s.a, &msg); break;
    case 'U': ok = p.Undo(); break;
    case 'Y': ok = p.Redo(); break;
    default: return "bad op";
  }
  if (ok != s.ok) return std::string("ok is ") + (ok ? "true" : "false");
  if (!ok && (s.op == 'S' || s.op == 'F')) {
    if (msg != s.msg) return "message '" + msg + "' want '" + s.msg + "'";
    if (p.ToText() != before || p.UndoDepth() != u0 || p.RedoDepth() != r0) return "a refusal changed the profile";
  }
  if (s.op == 'S' && ok && s.want != nullptr) {
    std::string v;
    p.Get(s.a, &v);
    if (v != s.want) return "stored " + v + " want " + s.want;
  }
  if (s.text != nullptr && p.ToText() != s.text) return "text '" + p.ToText() + "' want '" + s.text + "'";
  if (s.text != nullptr) {
    // Values() must hold exactly the key=value pairs of the expected saved text
    std::size_t at = 0, n = 0;
    const std::string want = s.text;
    while (at < want.size()) {
      const std::size_t nl = want.find('\n', at);
      const std::string line = want.substr(at, nl - at);
      const std::size_t eq = line.find('=');
      const auto it = p.Values().find(line.substr(0, eq));
      if (it == p.Values().end() || it->second != line.substr(eq + 1)) return "Values() lacks " + line;
      ++n;
      at = nl + 1;
    }
    if (p.Values().size() != n) return "Values() has " + std::to_string(p.Values().size()) + " entries, want " + std::to_string(n);
  }
  if (s.undo >= 0 && static_cast<int>(p.UndoDepth()) != s.undo) return "undo depth " + std::to_string(p.UndoDepth());
  if (s.redo >= 0 && static_cast<int>(p.RedoDepth()) != s.redo) return "redo depth " + std::to_string(p.RedoDepth());
  return "";
}

inline std::string StepMap(dino8::kernel::interop::MappingTable& t, const Step& s) {
  std::string msg, got, before = t.ToText();
  const std::size_t u0 = t.UndoDepth(), r0 = t.RedoDepth();
  bool ok = false;
  switch (s.op) {
    case 'S': ok = t.Set(s.a, s.b, &msg); break;
    case 'X': ok = t.Remove(s.a, &msg); break;
    case 'L': ok = t.Lookup(s.a, &got); if (ok && s.want != nullptr && got != s.want) return "value " + got + " want " + s.want; break;
    case 'F': ok = t.FromText(s.a, &msg); break;
    case 'U': ok = t.Undo(); break;
    case 'Y': ok = t.Redo(); break;
    default: return "bad op";
  }
  if (ok != s.ok) return std::string("ok is ") + (ok ? "true" : "false");
  if (!ok && (s.op == 'S' || s.op == 'X' || s.op == 'F')) {
    if (msg != s.msg) return "message '" + msg + "' want '" + s.msg + "'";
    if (t.ToText() != before || t.UndoDepth() != u0 || t.RedoDepth() != r0) return "a refusal changed the table";
  }
  if (s.text != nullptr && t.ToText() != s.text) return "text '" + t.ToText() + "' want '" + s.text + "'";
  if (s.text != nullptr) {
    // Size() is the number of lines of the expected saved text
    std::size_t lines = 0;
    for (const char* q = s.text; *q != 0; ++q) lines += *q == '\n' ? 1 : 0;
    if (t.Size() != lines) return "Size " + std::to_string(t.Size()) + " want " + std::to_string(lines);
  }
  if (s.undo >= 0 && static_cast<int>(t.UndoDepth()) != s.undo) return "undo depth " + std::to_string(t.UndoDepth());
  if (s.redo >= 0 && static_cast<int>(t.RedoDepth()) != s.redo) return "redo depth " + std::to_string(t.RedoDepth());
  return "";
}

inline std::string StepSetup(dino8::kernel::interop::SetupList& l, const Step& s) {
  std::string msg, got;
  const std::string before = Names(l);
  const std::size_t u0 = l.UndoDepth(), r0 = l.RedoDepth();
  bool ok = false;
  switch (s.op) {
    case 'A': ok = l.Add(s.a, &msg); break;
    case 'N': ok = l.Rename(s.a, s.b, &msg); break;
    case 'D': ok = l.Delete(s.a, &msg); break;
    case 'M': ok = l.Modify(s.a, s.b, s.c, &msg); break;
    case 'G': ok = l.Get(s.a, s.b, &got); if (ok && s.want != nullptr && got != s.want) return "value " + got + " want " + s.want; break;
    case 'U': ok = l.Undo(); break;
    case 'Y': ok = l.Redo(); break;
    default: return "bad op";
  }
  if (ok != s.ok) return std::string("ok is ") + (ok ? "true" : "false");
  if (!ok && s.op != 'G' && s.op != 'U' && s.op != 'Y') {
    if (msg != s.msg) return "message '" + msg + "' want '" + s.msg + "'";
    if (Names(l) != before || l.UndoDepth() != u0 || l.RedoDepth() != r0) return "a refusal changed the list";
  }
  if (s.text != nullptr && Names(l) != s.text) return "names " + Names(l) + " want " + s.text;
  if (s.undo >= 0 && static_cast<int>(l.UndoDepth()) != s.undo) return "undo depth " + std::to_string(l.UndoDepth());
  if (s.redo >= 0 && static_cast<int>(l.RedoDepth()) != s.redo) return "redo depth " + std::to_string(l.RedoDepth());
  return "";
}

// Runs every step of (row, clause). A new object is made at the start and at every 'R' step.
inline int RunScript(const char* row, const char* clause) {
  using namespace dino8::kernel::interop;
  int n = 0;
  for (int si = 0; si < k_script_count; ++si) {
    const Script& sc = k_scripts[si];
    if (std::string(sc.row) != row || std::string(sc.clause) != clause) continue;
    std::unique_ptr<OptionProfile> prof;
    std::unique_ptr<MappingTable> tab;
    std::unique_ptr<SetupList> lst;
    auto fresh = [&]() {
      if (sc.kind == 0) prof.reset(new OptionProfile(ProfileSpecs(sc.profile)));
      if (sc.kind == 1) tab.reset(new MappingTable(ToSpec(k_maps[sc.map].key), ToSpec(k_maps[sc.map].value)));
      if (sc.kind == 2) lst.reset(new SetupList(ProfileSpecs(sc.profile)));
    };
    fresh();
    for (int i = 0; i < sc.count; ++i) {
      const Step& s = k_steps[sc.first + i];
      if (s.op == 'R') {
        fresh();
        continue;
      }
      const std::string err = sc.kind == 0 ? StepOption(*prof, s) : sc.kind == 1 ? StepMap(*tab, s) : StepSetup(*lst, s);
      const std::string label = std::string(clause) + " step " + std::to_string(i);
      d8test::Check(err.empty(), famh::Where(row, label.c_str(), err.empty() ? "as expected" : err.c_str()).c_str());
      ++n;
    }
  }
  d8test::Check(n > 0, famh::Where(row, clause, "the clause has steps").c_str());
  return n;
}

}  // namespace fam_exchange_settings
