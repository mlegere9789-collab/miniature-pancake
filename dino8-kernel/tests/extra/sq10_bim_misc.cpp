// Tests of include/dino8/kernel/bim10_misc.h: layer intersection groups, numbered backups with the save reminder, converting a rigid duct run to
// flexible duct, and the distance between two points in a chosen unit (Register rows D8-ARCHICAD-ATTRIB-0003, D8-REVIT-UI-0014, D8-REVIT-SYS-0007,
// D8-RHINO-ANALYZE-0050). Expected values are derived by hand in the comments (truth tables, worked backup rotations, the international yard
// and pound agreement 1 in = 25.4 mm, 1 ft = 0.3048 m, 1 yd = 0.9144 m, 1 mi = 1609.344 m = 5280 ft).
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/bim10_misc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim10;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-ARCHICAD-ATTRIB-0003: elements connect at junctions only when their layers share an intersection group, and two elements on group 0 never connect.
// Truth table over the groups 0, 1, 2, 255: connect exactly on the diagonal of the non-zero groups, symmetric.
D8_EXTRA_TEST(Sq10BimLayerIntersectionGroupConnect) {
  const int g[4] = {0, 1, 2, 255};
  bool ok = true;
  for (int a = 0; a < 4; ++a)
    for (int b = 0; b < 4; ++b) {
      const bool expect = (a == b) && a != 0;  // the table: 1-1, 2-2 and 255-255 connect, everything else does not
      ok = ok && ElementsConnect(g[a], g[b]) == expect && ElementsConnect(g[a], g[b]) == ElementsConnect(g[b], g[a]);
    }
  d8test::Check(ok, "groups: 16 pairs of the groups 0, 1, 2, 255: only equal non-zero groups connect, symmetric");
  d8test::Check(!ElementsConnect(0, 0), "groups: two elements on group 0 never connect");
  d8test::Check(ElementsConnect(1, 1) && ElementsConnect(7, 7), "groups: layers of the same non-zero group connect");
  d8test::Check(!ElementsConnect(1, 2) && !ElementsConnect(0, 1) && !ElementsConnect(1, 0), "groups: different groups, and group 0 against a number, do not connect");
}

// D8-REVIT-UI-0014: saving keeps numbered backups of the previous file state up to a maximum (default 3) and a reminder interval prompts to save.
// Worked rotations (max 3): none -> {1}; {1} -> 1 becomes 2, {1, 2}; {1, 2} -> {1, 2, 3}; {1, 2, 3} -> 3 deleted, 2 -> 3, 1 -> 2, {1, 2, 3}.
// Max 1: {1} -> 1 deleted, {1}. Max 0: nothing kept. Max 5: {1..5} -> 5 deleted. A gap {1, 3} with max 3: 3 deleted, 1 -> 2, {1, 2}.
D8_EXTRA_TEST(Sq10BimNumberedBackupsAndSaveReminder) {
  const BackupPlan p0 = PlanBackups({});
  d8test::Check(p0.renames.empty() && p0.deleted.empty() && p0.after == std::vector<int>{1}, "backups: the first save leaves backup 1");
  const BackupPlan p1 = PlanBackups({1});
  d8test::Check(p1.renames == std::vector<std::pair<int, int>>{{1, 2}} && p1.deleted.empty() && p1.after == std::vector<int>({1, 2}), "backups: with {1} backup 1 becomes 2, result {1, 2}");
  const BackupPlan p2 = PlanBackups({1, 2});
  d8test::Check(p2.renames == std::vector<std::pair<int, int>>({{2, 3}, {1, 2}}) && p2.deleted.empty() && p2.after == std::vector<int>({1, 2, 3}), "backups: with {1, 2} the renames run from the highest number down, result {1, 2, 3}");
  const BackupPlan p3 = PlanBackups({1, 2, 3});
  d8test::Check(p3.renames == std::vector<std::pair<int, int>>({{2, 3}, {1, 2}}) && p3.deleted == std::vector<int>{3} && p3.after == std::vector<int>({1, 2, 3}), "backups: with {1, 2, 3} the oldest, number 3, is deleted by the default maximum of 3");
  bool anyOrder = true;
  const std::vector<std::vector<int>> perms = {{1, 2, 3}, {1, 3, 2}, {2, 1, 3}, {2, 3, 1}, {3, 1, 2}, {3, 2, 1}};
  for (const std::vector<int>& perm : perms) {
    const BackupPlan q = PlanBackups(perm);
    anyOrder = anyOrder && q.renames == p3.renames && q.deleted == p3.deleted && q.after == p3.after;
  }
  d8test::Check(anyOrder, "backups: the order of the numbers given does not matter (all six orders of {1, 2, 3})");
  const BackupPlan m1 = PlanBackups({1}, 1);
  d8test::Check(m1.renames.empty() && m1.deleted == std::vector<int>{1} && m1.after == std::vector<int>{1}, "backups: maximum 1 keeps only the newest");
  const BackupPlan m0 = PlanBackups({1}, 0);
  d8test::Check(m0.renames.empty() && m0.deleted == std::vector<int>{1} && m0.after.empty(), "backups: maximum 0 keeps none");
  d8test::Check(PlanBackups({1}, -4).after.empty() && PlanBackups({1}, -4).deleted == std::vector<int>{1}, "backups: a negative maximum is treated as 0");
  const BackupPlan m5 = PlanBackups({1, 2, 3, 4, 5}, 5);
  d8test::Check(m5.deleted == std::vector<int>{5} && m5.renames.size() == 4 && m5.after == std::vector<int>({1, 2, 3, 4, 5}), "backups: maximum 5 deletes number 5 and shifts four");
  const BackupPlan m7 = PlanBackups({1, 2}, 7);
  d8test::Check(m7.deleted.empty() && m7.after == std::vector<int>({1, 2, 3}), "backups: a larger maximum deletes nothing");
  const BackupPlan gap = PlanBackups({1, 3});
  d8test::Check(gap.deleted == std::vector<int>{3} && gap.renames == std::vector<std::pair<int, int>>{{1, 2}} && gap.after == std::vector<int>({1, 2}), "backups: with a gap {1, 3} the number 3 is deleted and 1 becomes 2");
  // Reminder: due when at least the interval has passed; an interval of 0 or less is off.
  d8test::Check(!SaveReminderDue(29.9, 30.0) && SaveReminderDue(30.0, 30.0) && SaveReminderDue(31.0, 30.0), "reminder: due at the interval and after it, not before");
  d8test::Check(SaveReminderDue(0.5, 0.5) && SaveReminderDue(1.0, 1.0) && !SaveReminderDue(0.4, 0.5) && SaveReminderDue(0.75, 0.5), "reminder: an interval of half a minute or of one minute works like any other");
  d8test::Check(!SaveReminderDue(0.0, 5.0) && !SaveReminderDue(1000.0, 0.0) && !SaveReminderDue(1000.0, -5.0), "reminder: nothing at zero minutes, and an interval of 0 or less is off");
}

// D8-REVIT-SYS-0007: converting the rigid run next to an air terminal into flexible duct of a length the user enters, with a warning above the
// configured maximum. Run 3.0 m, maximum 1.5 m: 1.2 -> flexible 1.2, rigid 1.8 left, no warning; 1.5 (equal to the maximum) no warning; 1.6 warns;
// 3.0 converts the whole run (0 left, warns); 3.01 and 0 and negative lengths are refused, as is an empty run.
D8_EXTRA_TEST(Sq10BimRigidRunToFlexibleDuct) {
  const FlexConversion a = ConvertRunToFlex(3.0, 1.2, 1.5);
  d8test::Check(a.ok && Near(a.flexLength, 1.2, 1e-12) && Near(a.rigidRemaining, 1.8, 1e-12) && !a.warnTooLong, "flex: 1.2 m of a 3 m run becomes flexible, 1.8 m stays rigid, no warning");
  d8test::Check(ConvertRunToFlex(3.0, 1.5, 1.5).ok && !ConvertRunToFlex(3.0, 1.5, 1.5).warnTooLong, "flex: a length equal to the maximum does not warn");
  const FlexConversion b = ConvertRunToFlex(3.0, 1.6, 1.5);
  d8test::Check(b.ok && b.warnTooLong && Near(b.flexLength, 1.6, 1e-12) && Near(b.rigidRemaining, 1.4, 1e-12), "flex: 1.6 m above the maximum of 1.5 m converts and warns");
  const FlexConversion all = ConvertRunToFlex(3.0, 3.0, 1.5);
  d8test::Check(all.ok && all.rigidRemaining == 0.0 && all.warnTooLong, "flex: the whole run can be converted, nothing stays rigid");
  d8test::Check(!ConvertRunToFlex(3.0, 3.01, 1.5).ok && !ConvertRunToFlex(3.0, 0.0, 1.5).ok && !ConvertRunToFlex(3.0, -1.0, 1.5).ok && !ConvertRunToFlex(0.0, 1.0, 1.5).ok && !ConvertRunToFlex(-2.0, 1.0, 1.5).ok, "flex refused: longer than the run, zero or negative length, no run");
  const FlexConversion r = ConvertRunToFlex(3.0, 3.01, 1.5);
  d8test::Check(r.flexLength == 0.0 && r.rigidRemaining == 0.0 && !r.warnTooLong, "flex: a refused conversion changes nothing");
  d8test::Check(!ConvertRunToFlex(3.0, 1.0, 1.5).warnTooLong && ConvertRunToFlex(3.0, 1.0, 0.5).warnTooLong, "flex: the warning follows the configured maximum");
}

// D8-RHINO-ANALYZE-0050: the distance between two points in any document unit. 3-4-12 gives 13 (a 3-4-12-13 box diagonal). Points given in the
// document unit, result in the unit asked for, from the exact length definitions: 1 in = 0.0254 m, 1 ft = 0.3048 m, 1 yd = 0.9144 m, 1 mi = 1609.344 m.
D8_EXTRA_TEST(Sq10BimDistanceBetweenPointsInUnits) {
  Dist d = PointDistance(0, 0, 0, 3, 4, 12, "m", "m");
  d8test::Check(d.ok && Near(d.value, 13.0, 1e-12), "distance: (0, 0, 0) to (3, 4, 12) is 13 m");
  d = PointDistance(0, 0, 0, 3, 4, 12, "m", "mm");
  d8test::Check(d.ok && Near(d.value, 13000.0, 1e-9), "distance: the same in millimetres is 13000");
  d = PointDistance(0, 0, 0, 3, 4, 12, "m", "cm");
  d8test::Check(d.ok && Near(d.value, 1300.0, 1e-9), "distance: 1300 cm");
  d = PointDistance(1, 1, 1, 4, 5, 13, "m", "km");
  d8test::Check(d.ok && Near(d.value, 0.013, 1e-12), "distance: points not at the origin, 13 m is 0.013 km");
  d = PointDistance(0, 0, 0, 3, 4, 0, "in", "mm");
  d8test::Check(d.ok && Near(d.value, 127.0, 1e-9), "distance: 5 in is 127 mm");
  d = PointDistance(0, 0, 0, 3, 4, 0, "in", "ft");
  d8test::Check(d.ok && Near(d.value, 5.0 / 12.0, 1e-12), "distance: 5 in is 5/12 ft");
  d = PointDistance(0, 0, 0, 36, 0, 0, "in", "yd");
  d8test::Check(d.ok && Near(d.value, 1.0, 1e-12), "distance: 36 in is 1 yd");
  d = PointDistance(0, 0, 0, 5280, 0, 0, "ft", "mi");
  d8test::Check(d.ok && Near(d.value, 1.0, 1e-12), "distance: 5280 ft is 1 mi");
  d = PointDistance(0, 0, 0, 5280, 0, 0, "ft", "km");
  d8test::Check(d.ok && Near(d.value, 1.609344, 1e-12), "distance: 5280 ft is 1.609344 km");
  d = PointDistance(2, 3, 0, 2, 3, 0, "yd", "m");
  d8test::Check(d.ok && d.value == 0.0, "distance: the same point is at distance 0");
  d = PointDistance(0, 0, 0, 0, 0, 10, "ft", "m");
  d8test::Check(d.ok && Near(d.value, 3.048, 1e-12), "distance: a vertical step counts, 10 ft is 3.048 m");
  d = PointDistance(10, 0, 0, 0, 0, 0, "m", "m");
  d8test::Check(d.ok && Near(d.value, 10.0, 1e-12), "distance: the order of the points does not matter");
  d8test::Check(!PointDistance(0, 0, 0, 1, 0, 0, "furlong", "m").ok && !PointDistance(0, 0, 0, 1, 0, 0, "m", "parsec").ok && !PointDistance(0, 0, 0, 1, 0, 0, "", "m").ok, "distance refused: an unknown unit on either side");
  d8test::Check(Near(MetresPerUnit("mm"), 0.001, 1e-15) && Near(MetresPerUnit("cm"), 0.01, 1e-15) && MetresPerUnit("m") == 1.0 && MetresPerUnit("km") == 1000.0 && Near(MetresPerUnit("in"), 0.0254, 1e-15) && Near(MetresPerUnit("ft"), 0.3048, 1e-15) && Near(MetresPerUnit("yd"), 0.9144, 1e-15) && Near(MetresPerUnit("mi"), 1609.344, 1e-12) && MetresPerUnit("x") == 0.0, "units: the length of each unit in metres");
}
}  // namespace
