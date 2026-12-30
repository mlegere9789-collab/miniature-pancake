// Shared checks of the CENSUS30 family test (one function per clause group).  Everything lives in the namespace fam_datamodel_census30.
#pragma once

#include <cstddef>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "data/fam_datamodel_census30_data.h"
#include "dino8/kernel/datamodel_census30.h"
#include "test_registry.h"

namespace fam_datamodel_census30 {

namespace dm = dino8::kernel::datamodel_census30;

constexpr int kGroupCreate = 1;
constexpr int kGroupName = 2;
constexpr int kGroupProp = 4;
constexpr int kGroupUser = 8;
constexpr int kGroupCopy = 16;
constexpr int kGroupSave = 32;

inline unsigned long long Fnv(const std::string& s) {
  unsigned long long h = 0xcbf29ce484222325ULL;
  for (char c : s) {
    h ^= static_cast<unsigned char>(c);
    h *= 0x100000001b3ULL;
  }
  return h;
}

inline void Report(const RowWant& row, const char* what, const std::string& failure) {
  const std::string name = std::string(row.id) + " " + what + (failure.empty() ? "" : " - " + failure);
  d8test::Check(failure.empty(), name.c_str());
}

inline std::string Q(const std::string& s) { return "'" + s + "'"; }

// The element type of a collection row, the type itself otherwise.
inline const char* TypeOf(const RowWant& row) { return row.type; }

inline void CheckDeclared(const RowWant& row) {
  std::string why;
  const dm::TypeSpec* t = dm::FindType(row.type);
  if (t == nullptr) why = "type " + Q(row.type) + " is not declared";
  if (why.empty() && std::string(row.kind) == "mgr") {
    const dm::ManagerSpec* m = dm::FindManager(row.name);
    if (m == nullptr) why = "collection " + Q(row.name) + " is not declared";
    else if (m->element != row.element) why = "collection element is " + Q(m->element);
    else if (m->element != row.type) why = "element type differs from the oracle's type";
  }
  if (why.empty() && (t->base != row.base)) why = "base is " + Q(t->base) + ", want " + Q(row.base);
  if (why.empty() && t->is_id != row.is_id) why = "datablock flag differs";
  if (why.empty() && (t->abstract)) why = "type is abstract";
  if (why.empty()) {
    const std::vector<const dm::PropSpec*> props = dm::AllProps(row.type);
    if (props.size() != static_cast<std::size_t>(row.n_props)) why = "property count " + std::to_string(props.size()) + ", want " + std::to_string(row.n_props);
    const dm::Instance fresh(row.type);
    for (std::size_t i = 0; why.empty() && i < props.size(); ++i) {
      const PropWant& w = row.props[i];
      if (props[i]->name != w.name) why = "property " + std::to_string(i) + " is " + Q(props[i]->name) + ", want " + Q(w.name);
      else if (std::string(dm::KindName(props[i]->kind)) != w.kind) why = "kind of " + Q(w.name) + " is " + dm::KindName(props[i]->kind) + ", want " + w.kind;
      else if (fresh.Get(w.name) != w.def) why = "default of " + Q(w.name) + " is " + Q(fresh.Get(w.name)) + ", want " + Q(w.def);
    }
  }
  if (why.empty() && std::string(row.kind) != "rec") {
    // the root datablock type is abstract and a base of every datablock type
    if (!dm::DerivesFrom(row.type, "ID")) why = "type does not derive from ID";
    const dm::TypeSpec* root = dm::FindType("ID");
    if (root == nullptr || !root->abstract) why = "ID is not declared abstract";
    else if (!root->is_id) why = "ID is not declared as a datablock type";
  }
  Report(row, "declared type, properties, kinds and defaults", why);
}

// Replays the probes on one instance; checks every answer; returns the first failure.
inline std::string ReplayProbes(const RowWant& row, dm::Instance* inst, int only_kind) {
  std::map<std::string, std::string> kinds;
  for (int i = 0; i < row.n_props; ++i) kinds[row.props[i].name] = row.props[i].kind;
  static const char* const names[] = {"bool", "int", "float", "enum", "text"};
  for (int i = 0; i < row.n_probes; ++i) {
    const ProbeWant& p = row.probes[i];
    if (only_kind >= 0 && kinds[p.prop] != names[only_kind]) continue;
    const std::string before = inst->Get(p.prop);
    const dm::Result r = inst->Set(p.prop, p.input);
    const std::string where = "probe " + std::to_string(i) + " " + Q(p.prop) + " <- " + Q(p.input) + ": ";
    if (r.ok != p.ok) return where + "accepted=" + (r.ok ? "yes" : "no");
    if (r.message != p.message) return where + "message " + Q(r.message) + ", want " + Q(p.message);
    if (inst->Get(p.prop) != p.value_after) return where + "value " + Q(inst->Get(p.prop)) + ", want " + Q(p.value_after);
    if (!p.ok && inst->Get(p.prop) != before) return where + "a refusal changed the value";
  }
  return "";
}

inline void CheckProbes(const RowWant& row) {
  dm::Instance inst(row.type);
  std::string why = ReplayProbes(row, &inst, -1);
  if (why.empty() && inst.Save() != row.save_after_probes) why = "saved text after the probes differs";
  Report(row, "typed property probes", why);
}

inline void CheckProbeKinds(const RowWant& row) {
  std::string why;
  for (int k = 0; why.empty() && k < 5; ++k) {
    dm::Instance inst(row.type);
    why = ReplayProbes(row, &inst, k);
  }
  Report(row, "probes by kind", why);
}

inline void CheckReset(const RowWant& row) {
  dm::Instance inst(row.type);
  std::string why = ReplayProbes(row, &inst, -1);
  for (int i = 0; why.empty() && i < row.n_props; ++i) {
    std::map<std::string, std::string> before;
    for (int j = 0; j < row.n_props; ++j) before[row.props[j].name] = inst.Get(row.props[j].name);
    const dm::Result r = inst.Reset(row.props[i].name);
    if (!r.ok) why = "reset of " + Q(row.props[i].name) + " refused";
    for (int j = 0; why.empty() && j < row.n_props; ++j) {
      const std::string want = j == i ? row.props[j].def : before[row.props[j].name];
      if (inst.Get(row.props[j].name) != want) why = "after resetting " + Q(row.props[i].name) + " property " + Q(row.props[j].name) + " is " + Q(inst.Get(row.props[j].name));
    }
  }
  if (why.empty() && inst.Save() != row.save_defaults) why = "saved text after resetting every property differs from the defaults";
  if (why.empty()) {
    const dm::Result r = inst.Reset("no_such_property");
    if (r.ok || r.message != std::string(row.type) + " has no property 'no_such_property'") why = "reset of an unknown property: " + Q(r.message);
  }
  Report(row, "reset restores the default", why);
}

inline void CheckInstanceRoundTrip(const RowWant& row) {
  dm::Instance inst(row.type);
  std::string why = ReplayProbes(row, &inst, -1);
  if (why.empty()) {
    const std::string text = inst.Save();
    dm::Instance fresh(row.type);
    const dm::Result r = fresh.Load(text);
    if (!r.ok) why = "load of the saved text refused: " + r.message;
    else if (fresh.Save() != text) why = "reloaded record differs";
    for (int i = 0; why.empty() && i < row.n_props; ++i)
      if (fresh.Get(row.props[i].name) != inst.Get(row.props[i].name)) why = "property " + Q(row.props[i].name) + " differs after reload";
  }
  if (why.empty()) {
    const dm::Result r = inst.Load(row.partial_text);
    if (!r.ok) why = "partial load refused: " + r.message;
    else if (inst.Save() != row.partial_save) why = "a property left out of the text did not get its default";
  }
  Report(row, "save and load round trip", why);
}

inline void CheckBadInstanceLoads(const RowWant& row) {
  std::string why;
  for (int i = 0; why.empty() && i < row.n_bad_instance; ++i) {
    dm::Instance inst(row.type);
    why = ReplayProbes(row, &inst, -1);
    const std::string before = inst.Save();
    const dm::Result r = inst.Load(row.bad_instance[i].text);
    if (r.ok) why = "malformed text " + std::to_string(i) + " accepted";
    else if (r.message != row.bad_instance[i].message) why = "malformed text " + std::to_string(i) + ": message " + Q(r.message) + ", want " + Q(row.bad_instance[i].message);
    else if (inst.Save() != before) why = "malformed text " + std::to_string(i) + " changed the record";
  }
  Report(row, "malformed saved text is refused", why);
}

inline int GroupOf(const std::string& verb) {
  if (verb == "new" || verb == "newin") return kGroupCreate;
  if (verb == "rename") return kGroupName;
  if (verb == "set") return kGroupProp;
  if (verb == "copy") return kGroupCopy;
  if (verb == "reload") return kGroupSave;
  return kGroupUser;
}

// Applies one op; returns the result and sets *handle to the new handle (0 when none).
inline dm::Result Apply(dm::Bank* bank, const OpWant& op, int* handle) {
  const std::string verb = op.verb;
  *handle = 0;
  if (verb == "new") return bank->New(op.a, op.b, handle);
  if (verb == "newin") return bank->NewIn(op.a, op.b, op.c, handle);
  if (verb == "rename") return bank->Rename(op.a, op.b);
  if (verb == "set") return bank->Set(op.a, op.b, op.c);
  if (verb == "fake") return bank->SetFake(op.a, op.b);
  if (verb == "link") return bank->Link(op.a, op.b);
  if (verb == "unlink") return bank->Unlink(op.a, op.b);
  if (verb == "copy") return bank->Copy(op.a, handle);
  if (verb == "remove") return bank->Remove(op.a);
  return dm::Fail("unknown verb");
}

// Users counted from the links and flags directly: the conservation law.
inline std::string CheckConservation(const dm::Bank& bank) {
  int fakes = 0, links = 0, users = 0;
  for (const auto& kv : bank.Blocks()) {
    if (kv.second.fake) ++fakes;
    links += static_cast<int>(kv.second.links.size());
    users += bank.Users(kv.first);
    for (int to : kv.second.links)
      if (bank.Blocks().count(to) == 0) return "a reference points at a removed datablock";
  }
  if (users != fakes + links) return "users " + std::to_string(users) + " differ from fake flags plus references " + std::to_string(fakes + links);
  return "";
}

inline void CheckScenarios(const RowWant& row, int groups) {
  std::string why;
  for (int s = 0; s < row.n_scenarios; ++s) {
    dm::Bank bank;
    const ScenarioWant& sc = row.scenarios[s];
    for (int i = 0; i < sc.n; ++i) {
      const OpWant& op = sc.ops[i];
      const int group = GroupOf(op.verb);
      int handle = 0;
      dm::Result r;
      std::string reload_why;
      if (std::string(op.verb) == "reload") {
        const std::string before = bank.Save();
        dm::Bank again;
        r = again.Load(before);
        if (r.ok && again.Save() != before) reload_why = "reloaded bank differs";
        if (r.ok) bank = again;
      } else {
        r = Apply(&bank, op, &handle);
      }
      if (!why.empty() || (group & groups) == 0) continue;
      const std::string where = "scenario " + std::to_string(s) + " op " + std::to_string(i) + " " + op.verb + " " + Q(op.a) + " " + Q(op.b) + " " + Q(op.c) + ": ";
      if (r.ok != (std::string(op.message).empty())) why = where + "accepted=" + (r.ok ? "yes" : "no") + " " + Q(r.message);
      else if (r.message != op.message) why = where + "message " + Q(r.message) + ", want " + Q(op.message);
      else if (!reload_why.empty()) why = where + reload_why;
      else if (handle != op.handle) why = where + "handle " + std::to_string(handle) + ", want " + std::to_string(op.handle);
      else if (Fnv(bank.Save()) != op.hash) why = where + "state differs from the oracle after the operation";
      else if (static_cast<int>(bank.Blocks().size()) != op.total) why = where + "block count " + std::to_string(bank.Blocks().size()) + ", want " + std::to_string(op.total);
      else if (op.in_collection >= 0 && bank.Count(row.name) != op.in_collection) why = where + "collection count " + std::to_string(bank.Count(row.name)) + ", want " + std::to_string(op.in_collection);
      else if (!CheckConservation(bank).empty()) why = where + CheckConservation(bank);
    }
  }
  if ((groups & kGroupCreate) != 0) {
    // a collection that is not declared holds nothing
    dm::Bank bank;
    int h = 0;
    bank.New(row.type, "Keep", &h);
    if (bank.Count("BlendDataNothing") != 0 || bank.Count("") != 0) why = "an undeclared collection has a count";
  }
  Report(row, groups == kGroupSave ? "scenario operations: save and load" : groups == kGroupCopy ? "scenario operations: copy" : groups == kGroupUser ? "scenario operations: users and removal"
         : groups == kGroupProp ? "scenario operations: properties" : groups == kGroupCreate ? "scenario operations: creation" : "scenario operations: names", why);
}

inline void CheckBadBankLoads(const RowWant& row) {
  std::string why;
  for (int i = 0; why.empty() && i < row.n_bad_bank; ++i) {
    dm::Bank bank;
    int h = 0;
    bank.New(row.type, "Keep", &h);
    const std::string before = bank.Save();
    const dm::Result r = bank.Load(row.bad_bank[i].text);
    if (r.ok) why = "malformed bank text " + std::to_string(i) + " accepted";
    else if (r.message != row.bad_bank[i].message) why = "malformed bank text " + std::to_string(i) + ": message " + Q(r.message) + ", want " + Q(row.bad_bank[i].message);
    else if (bank.Save() != before) why = "malformed bank text " + std::to_string(i) + " changed the bank";
  }
  Report(row, "malformed bank text is refused", why);
}

}  // namespace fam_datamodel_census30
