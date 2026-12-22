#pragma once

#include <map>
#include <string>
#include <vector>

namespace dino8::kernel {

// SQ26 bim: assigning schedules to rooms, loads and program types for an energy model. A schedule is a named series with a type limit; a load kind (people,
// lighting, equipment, setpoint) takes one schedule; a program type holds the default schedule of each kind; a room names a program type and may override the
// schedule of any kind.
enum class LoadKind { People, Lighting, Equipment, Setpoint };
// The type limits a load kind accepts: People, Lighting and Equipment take "Fractional" and "OnOff" schedules, Setpoint takes "Temperature".
bool KindAcceptsLimit(LoadKind kind, const std::string& type_limit);

struct SchedDef {
  std::string name;
  std::string type_limit;   // "Fractional", "OnOff" or "Temperature"
};
struct ProgramTypeDef {
  std::string name;
  std::map<LoadKind, std::string> schedules;   // default schedule name per kind
};
struct RoomDef {
  std::string name;
  std::string program;                         // name of a program type, "" for none
  std::map<LoadKind, std::string> overrides;   // schedule name per kind that replaces the program default
};
struct ScheduleAssignment {
  bool ok = false;
  std::string error;
  std::vector<std::map<LoadKind, std::string>> effective;   // per room, in input order: the schedule name of every kind that has one
  int unscheduled = 0;                                      // (room, kind) pairs among the four kinds that have no schedule
};
// The effective schedule of a kind in a room is the room override when it has one, else the default of the room's program type, else none. Refused (ok false,
// error names the room, program or schedule): two schedules or two program types of one name, a room whose program type does not exist, a schedule name (in a
// program or an override) that is not defined, a schedule whose type limit the kind does not accept. A room with an empty program type name has no defaults.
ScheduleAssignment AssignSchedules(const std::vector<SchedDef>& schedules, const std::vector<ProgramTypeDef>& programs, const std::vector<RoomDef>& rooms);

}  // namespace dino8::kernel
