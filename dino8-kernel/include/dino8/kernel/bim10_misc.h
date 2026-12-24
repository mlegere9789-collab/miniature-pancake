// Small project rules: layer intersection groups, numbered save backups with a save reminder, converting a rigid duct run to flexible duct,
// and the distance between two points in a chosen unit. Header-only, standard library only.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace dino8 {
namespace kernel {
namespace bim10 {

// Two elements connect at a junction only when their layers have the same intersection group number and that number is not 0.
// Group 0 never connects, not even to another element of group 0.
inline bool ElementsConnect(int groupA, int groupB) { return groupA == groupB && groupA != 0; }

// ------------------------------------------------------------------------------------------------------------------------------
// Numbered backups. Saving keeps the previous file state as backup 1, the earlier ones move up by one number, and a backup that would get a
// number above the maximum is deleted. `existing` lists the backup numbers present before the save. The plan lists the renames
// (from -> to, applied from the highest number down) and the numbers deleted.
struct BackupPlan {
  std::vector<std::pair<int, int>> renames;
  std::vector<int> deleted;
  std::vector<int> after;  // the numbers present after the save, ascending
};
inline BackupPlan PlanBackups(std::vector<int> existing, int maxBackups = 3) {
  BackupPlan p;
  if (maxBackups < 0) maxBackups = 0;
  std::sort(existing.begin(), existing.end());
  for (size_t k = existing.size(); k-- > 0;) {
    const int n = existing[k];
    if (n + 1 > maxBackups) p.deleted.push_back(n);
    else {
      p.renames.push_back({n, n + 1});
      p.after.insert(p.after.begin(), n + 1);
    }
  }
  if (maxBackups >= 1) p.after.insert(p.after.begin(), 1);  // the previous file state itself becomes backup 1
  return p;
}
// The reminder to save is due when a reminder interval (minutes) is set and at least that many minutes passed since the last save. An
// interval of 0 or less switches the reminder off.
inline bool SaveReminderDue(double minutesSinceSave, double intervalMinutes) { return intervalMinutes > 0 && minutesSinceSave >= intervalMinutes; }

// ------------------------------------------------------------------------------------------------------------------------------
// Rigid duct run next to an air terminal converted to flexible duct of a length the user types. The flexible part starts at the terminal
// and must be longer than 0 and no longer than the rigid run; the rest of the run stays rigid. A length above the configured maximum is
// converted but carries a warning.
struct FlexConversion {
  bool ok = false;
  double flexLength = 0, rigidRemaining = 0;
  bool warnTooLong = false;
};
inline FlexConversion ConvertRunToFlex(double rigidRun, double requested, double maxFlex) {
  FlexConversion r;
  if (!(requested > 0) || requested > rigidRun) return r;  // a run of 0 or less is covered: the length would exceed it
  r.ok = true;
  r.flexLength = requested;
  r.rigidRemaining = rigidRun - requested;
  r.warnTooLong = requested > maxFlex;
  return r;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Distance between two points in a document unit. Units by the international definitions: mm, cm, m, km, in = 25.4 mm, ft = 0.3048 m,
// yd = 0.9144 m, mi = 1609.344 m. An unknown unit gives ok = false.
struct Dist {
  bool ok = false;
  double value = 0;
};
inline double MetresPerUnit(const std::string& u) {
  if (u == "mm") return 0.001;
  if (u == "cm") return 0.01;
  if (u == "m") return 1.0;
  if (u == "km") return 1000.0;
  if (u == "in") return 0.0254;
  if (u == "ft") return 0.3048;
  if (u == "yd") return 0.9144;
  if (u == "mi") return 1609.344;
  return 0.0;
}
// Points are given in the document unit `unit`; the distance is returned in `outUnit`.
inline Dist PointDistance(double x0, double y0, double z0, double x1, double y1, double z1, const std::string& unit, const std::string& outUnit) {
  const double a = MetresPerUnit(unit), b = MetresPerUnit(outUnit);
  if (a == 0.0 || b == 0.0) return {};
  const double d = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
  return {true, d * a / b};
}

}  // namespace bim10
}  // namespace kernel
}  // namespace dino8
