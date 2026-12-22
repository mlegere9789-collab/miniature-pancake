#include "dino8/kernel/sq26_bim_sched.h"

namespace dino8::kernel {

bool KindAcceptsLimit(LoadKind kind, const std::string& type_limit) {
  if (kind == LoadKind::Setpoint) return type_limit == "Temperature";
  return type_limit == "Fractional" || type_limit == "OnOff";
}

namespace {
const char* KindName(LoadKind k) {
  switch (k) {
    case LoadKind::People: return "people";
    case LoadKind::Lighting: return "lighting";
    case LoadKind::Equipment: return "equipment";
    case LoadKind::Setpoint: return "setpoint";
  }
  return "";
}
}  // namespace

ScheduleAssignment AssignSchedules(const std::vector<SchedDef>& schedules, const std::vector<ProgramTypeDef>& programs, const std::vector<RoomDef>& rooms) {
  ScheduleAssignment r;
  std::map<std::string, const SchedDef*> sched;
  for (const SchedDef& s : schedules) {
    if (!sched.emplace(s.name, &s).second) {
      r.error = "the schedule " + s.name + " is defined twice";
      return r;
    }
  }
  std::map<std::string, const ProgramTypeDef*> prog;
  for (const ProgramTypeDef& p : programs) {
    if (!prog.emplace(p.name, &p).second) {
      r.error = "the program type " + p.name + " is defined twice";
      return r;
    }
    for (const auto& kv : p.schedules) {
      const auto it = sched.find(kv.second);
      if (it == sched.end()) {
        r.error = "program type " + p.name + ": unknown schedule " + kv.second;
        return r;
      }
      if (!KindAcceptsLimit(kv.first, it->second->type_limit)) {
        r.error = "program type " + p.name + ": the " + KindName(kv.first) + " load does not accept the type limit " + it->second->type_limit + " of " + kv.second;
        return r;
      }
    }
  }
  const LoadKind kinds[] = {LoadKind::People, LoadKind::Lighting, LoadKind::Equipment, LoadKind::Setpoint};
  for (const RoomDef& room : rooms) {
    const ProgramTypeDef* pt = nullptr;
    if (!room.program.empty()) {
      const auto it = prog.find(room.program);
      if (it == prog.end()) {
        r.error = "room " + room.name + ": unknown program type " + room.program;
        return r;
      }
      pt = it->second;
    }
    for (const auto& kv : room.overrides) {
      const auto it = sched.find(kv.second);
      if (it == sched.end()) {
        r.error = "room " + room.name + ": unknown schedule " + kv.second;
        return r;
      }
      if (!KindAcceptsLimit(kv.first, it->second->type_limit)) {
        r.error = "room " + room.name + ": the " + KindName(kv.first) + " load does not accept the type limit " + it->second->type_limit + " of " + kv.second;
        return r;
      }
    }
    std::map<LoadKind, std::string> eff;
    for (LoadKind k : kinds) {
      const auto ov = room.overrides.find(k);
      if (ov != room.overrides.end()) {
        eff[k] = ov->second;
      } else if (pt) {
        const auto d = pt->schedules.find(k);
        if (d != pt->schedules.end()) eff[k] = d->second;
      }
      if (!eff.count(k)) ++r.unscheduled;
    }
    r.effective.push_back(eff);
  }
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel
