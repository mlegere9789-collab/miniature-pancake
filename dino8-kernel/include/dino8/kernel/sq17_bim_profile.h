#pragma once

// Operation profiles for energy evaluation: hourly annual schedules (8760 values) for the temperature band, occupant heat gain, domestic hot water
// and humidity loads, built from a weekday and a weekend day schedule, and their assignment to thermal blocks. Standard library only.
#include <map>
#include <string>
#include <vector>

namespace dino8::kernel::sq17 {

enum class ProfileChannel { TemperatureLow, TemperatureHigh, OccupantGain, HotWater, Humidity };
enum class DayType { Weekday, Weekend };
constexpr int kHoursPerYear = 8760;   // 365 days of 24 hours (a leap day is not part of a profile)

struct DaySchedule {
  double hour[24] = {};
};
struct OperationProfile {
  std::string name;
  // [channel][day type]
  DaySchedule day[5][2];
};
struct AnnualProfile {
  bool ok = false;
  std::string error;
  std::vector<double> series[5];   // each 8760 values, by channel
};
// first_weekday: weekday of 1 January, 0 = Monday ... 6 = Sunday. Day d of the year (0-based) is a weekend day when (first_weekday + d) mod 7 is 5 or 6.
AnnualProfile ExpandToYear(const OperationProfile& p, int first_weekday);
// Number of weekdays / weekend days in a non-leap year starting on first_weekday.
int DaysOfType(DayType t, int first_weekday);
double AnnualSum(const AnnualProfile& a, ProfileChannel c);
// Replaces one hour (0..23) of the schedule of a day type; false (unchanged) when the hour is outside 0..23.
bool SetScheduleHour(OperationProfile& p, ProfileChannel c, DayType t, int hour, double value);
// An explicit annual series must have exactly 8760 values.
bool ValidAnnualSeries(const std::vector<double>& values);

// Assignment of profiles to thermal blocks.
class ProfileLibrary {
 public:
  // Adds or replaces a profile by name; false for an empty name.
  bool Add(const OperationProfile& p);
  // Assigns a profile to a block; false when the block name is empty or the profile does not exist (assignment unchanged).
  bool Assign(const std::string& block, const std::string& profile);
  // The profile of a block, nullptr when none is assigned.
  const OperationProfile* ProfileOf(const std::string& block) const;
  // Blocks that use the profile, in alphabetical order.
  std::vector<std::string> BlocksUsing(const std::string& profile) const;

 private:
  std::map<std::string, OperationProfile> profiles_;
  std::map<std::string, std::string> assignment_;
};

}  // namespace dino8::kernel::sq17
