// SQ26 bim: D8-GH-SPLITB-1608, "assigning a schedule to rooms, loads and program types" (include/dino8/kernel/sq26_bim_sched.h, src/sq26_bim_sched.cpp).
// Oracle: the layered rule worked by hand. Schedules: Occ (Fractional), Lit (Fractional), Eq (OnOff), Heat (Temperature), Alt (Fractional). Program Office: people Occ, lighting
// Lit, equipment Eq, setpoint Heat. Program Store: people Alt only. Rooms: R1 (Office) no overrides -> all four from Office, 0 unscheduled. R2 (Office) overrides lighting with Alt
// -> people Occ, lighting Alt, equipment Eq, setpoint Heat. R3 (Store) -> people Alt only, 3 unscheduled. R4 (no program) overrides equipment with Eq -> only equipment Eq, 3
// unscheduled. R5 (no program, no override) -> nothing, 4 unscheduled. Total unscheduled 0 + 0 + 3 + 3 + 4 = 10.
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/sq26_bim_sched.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
const LoadKind P = LoadKind::People, L = LoadKind::Lighting, E = LoadKind::Equipment, S = LoadKind::Setpoint;
std::vector<SchedDef> Library() { return {{"Occ", "Fractional"}, {"Lit", "Fractional"}, {"Eq", "OnOff"}, {"Heat", "Temperature"}, {"Alt", "Fractional"}}; }
std::vector<ProgramTypeDef> Programs() {
  ProgramTypeDef office, store;
  office.name = "Office";
  office.schedules = {{P, "Occ"}, {L, "Lit"}, {E, "Eq"}, {S, "Heat"}};
  store.name = "Store";
  store.schedules = {{P, "Alt"}};
  return {office, store};
}
RoomDef Room(const char* name, const char* program, std::map<LoadKind, std::string> ov = {}) {
  RoomDef r;
  r.name = name;
  r.program = program;
  r.overrides = std::move(ov);
  return r;
}
}  // namespace

D8_EXTRA_TEST(Sq26ScheduleAssignmentRoomsLoadsProgramTypes) {
  const std::vector<RoomDef> rooms = {Room("R1", "Office"), Room("R2", "Office", {{L, "Alt"}}), Room("R3", "Store"), Room("R4", "", {{E, "Eq"}}), Room("R5", "")};
  const ScheduleAssignment a = AssignSchedules(Library(), Programs(), rooms);
  d8test::Check(a.ok && a.effective.size() == 5 && a.unscheduled == 10, "assign: 5 rooms, 10 (room, kind) pairs without a schedule");
  if (a.effective.size() != 5) return;
  d8test::Check(a.effective[0].size() == 4 && a.effective[0].at(P) == "Occ" && a.effective[0].at(L) == "Lit" && a.effective[0].at(E) == "Eq" && a.effective[0].at(S) == "Heat", "assign R1: a room takes all four defaults of its program type");
  d8test::Check(a.effective[1].size() == 4 && a.effective[1].at(P) == "Occ" && a.effective[1].at(L) == "Alt" && a.effective[1].at(E) == "Eq" && a.effective[1].at(S) == "Heat", "assign R2: the lighting override replaces the default, the others stay");
  d8test::Check(a.effective[2].size() == 1 && a.effective[2].at(P) == "Alt" && !a.effective[2].count(L) && !a.effective[2].count(E) && !a.effective[2].count(S), "assign R3: a program type that sets only the people schedule leaves the other kinds unscheduled");
  d8test::Check(a.effective[3].size() == 1 && a.effective[3].at(E) == "Eq" && a.effective[4].empty(), "assign R4 and R5: a room without a program type has its overrides only, or nothing");
  const ScheduleAssignment none = AssignSchedules({}, {}, {});
  d8test::Check(none.ok && none.effective.empty() && none.unscheduled == 0, "assign: nothing to assign is fine");
  const ScheduleAssignment lone = AssignSchedules({}, {}, {Room("X", "")});
  d8test::Check(lone.ok && lone.unscheduled == 4 && lone.effective.size() == 1 && lone.effective[0].empty(), "assign: a room with no program and no schedules library has 4 unscheduled kinds");
  const ScheduleAssignment onoff = AssignSchedules(Library(), Programs(), {Room("OnOffLighting", "", {{L, "Eq"}, {P, "Eq"}})});
  d8test::Check(onoff.ok && onoff.effective[0].at(L) == "Eq" && onoff.effective[0].at(P) == "Eq" && onoff.unscheduled == 2, "assign: an on/off schedule is accepted by people and lighting");
  d8test::Check(KindAcceptsLimit(S, "Temperature") && !KindAcceptsLimit(S, "Fractional") && !KindAcceptsLimit(S, "OnOff") && KindAcceptsLimit(P, "Fractional") && KindAcceptsLimit(L, "OnOff") && KindAcceptsLimit(E, "Fractional") && !KindAcceptsLimit(P, "Temperature") && !KindAcceptsLimit(E, "Temperature") && !KindAcceptsLimit(L, "fractional"), "limits: the four kinds accept Fractional and OnOff (setpoints Temperature only), names are case sensitive");
  // refusals: each with a message naming the culprit
  const ScheduleAssignment r1 = AssignSchedules({{"A", "Fractional"}, {"A", "OnOff"}}, {}, {});
  const ScheduleAssignment r2 = AssignSchedules(Library(), {Programs()[0], Programs()[0]}, {});
  const ScheduleAssignment r3 = AssignSchedules(Library(), Programs(), {Room("Rx", "Missing")});
  const ScheduleAssignment r4 = AssignSchedules(Library(), Programs(), {Room("Ry", "Office", {{L, "Nope"}})});
  ProgramTypeDef badp;
  badp.name = "BadP";
  badp.schedules = {{P, "Ghost"}};
  const ScheduleAssignment r5 = AssignSchedules(Library(), {badp}, {});
  ProgramTypeDef badt;
  badt.name = "BadT";
  badt.schedules = {{S, "Occ"}};
  const ScheduleAssignment r6 = AssignSchedules(Library(), {badt}, {});
  const ScheduleAssignment r7 = AssignSchedules(Library(), Programs(), {Room("Rz", "Office", {{P, "Heat"}})});
  d8test::Check(!r1.ok && r1.error.find("A") != std::string::npos && r1.effective.empty() && !r2.ok && r2.error.find("Office") != std::string::npos, "assign refused: a schedule or a program type defined twice");
  d8test::Check(!r3.ok && r3.error.find("Rx") != std::string::npos && r3.error.find("Missing") != std::string::npos && r3.effective.empty(), "assign refused: a room names a program type that does not exist (room and program named)");
  d8test::Check(!r4.ok && r4.error.find("Ry") != std::string::npos && r4.error.find("Nope") != std::string::npos && !r5.ok && r5.error.find("BadP") != std::string::npos && r5.error.find("Ghost") != std::string::npos, "assign refused: an override or a program default names a schedule that is not defined");
  d8test::Check(!r6.ok && r6.error.find("BadT") != std::string::npos && r6.error.find("setpoint") != std::string::npos && r6.error.find("Fractional") != std::string::npos && !r7.ok && r7.error.find("Rz") != std::string::npos && r7.error.find("people") != std::string::npos && r7.error.find("Temperature") != std::string::npos, "assign refused: a setpoint with a fractional schedule, people with a temperature schedule (kind and limit named)");
  d8test::Check(r1.error == "the schedule A is defined twice" && r2.error == "the program type Office is defined twice" && r3.error == "room Rx: unknown program type Missing" && r4.error == "room Ry: unknown schedule Nope" && r5.error == "program type BadP: unknown schedule Ghost", "assign refused: the exact messages of the five reference errors");
  d8test::Check(r6.error == "program type BadT: the setpoint load does not accept the type limit Fractional of Occ" && r7.error == "room Rz: the people load does not accept the type limit Temperature of Heat", "assign refused: the exact messages of the two type limit errors");
  d8test::Check(r1.error != r2.error && r3.error != r4.error && r5.error != r6.error && r6.error != r7.error && r4.error != r5.error, "assign refused: the messages differ");
}
