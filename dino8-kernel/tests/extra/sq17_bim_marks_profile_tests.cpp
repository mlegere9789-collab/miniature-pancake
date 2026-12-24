// SQ17 bim: reinforcement bar marks and operation profiles. Expected values are worked out by hand in the comments.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/sq17_bim_marks.h"
#include "dino8/kernel/sq17_bim_profile.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool Eq(const std::vector<std::string>& a, const std::vector<std::string>& b) { return a == b; }
}  // namespace

// D8-REVIT-STRUCT-0072: "Number bars by partitions and number schemes into project-level marks."
// Clauses: (1) bars of one partition that are identical (shape, diameter, cut length) share a mark, different bars get different marks; (2) numbers run in order of first
// appearance from the start of the partition's number scheme, marks read prefix + number; (3) the same bar kind in two partitions is two kinds; (4) marks are unique across
// the project, so partitions whose schemes use the same prefix continue one sequence (never below their own start); (5) the length tolerance is 1e-6 m and the diameter
// tolerance 1e-9 m; (6) a partition without a scheme uses prefix "" and start 1; (7) bad bars or schemes are refused.
// Slab 1 (prefix S, start 1) and Footing (prefix F, start 10): S1 S1 S2 S3 S4 F10 F10 F11 S1 for the bars below, 6 distinct marks.
// Partitions A and B both with prefix X, start 1: bars A.k1, B.k1, A.k2, B.k2 -> X1 X2 X3 X4; with prefixes X and Y: X1 Y1 X2 Y2. B starting at 20: A.k1 A.k2 B.k1 A.k3 -> X1 X2 X20 X21.
D8_EXTRA_TEST(Sq17BarMarksByPartitionAndScheme) {
  std::map<std::string, NumberScheme> sch = {{"Slab 1", {"S", 1}}, {"Footing", {"F", 10}}};
  const std::vector<BarKind> bars = {{"Slab 1", 0.016, 3.0, "straight"}, {"Slab 1", 0.016, 3.0, "straight"}, {"Slab 1", 0.016, 3.5, "straight"}, {"Slab 1", 0.012, 3.0, "straight"}, {"Slab 1", 0.016, 3.0, "L"},
                                      {"Footing", 0.016, 3.0, "straight"}, {"Footing", 0.016, 3.0, "straight"}, {"Footing", 0.020, 4.0, "straight"}, {"Slab 1", 0.016, 3.0, "straight"}};
  MarkResult r = NumberBars(bars, sch);
  d8test::Check(r.ok && Eq(r.marks, {"S1", "S1", "S2", "S3", "S4", "F10", "F10", "F11", "S1"}) && r.distinct == 6 && r.numbers == std::vector<int>({1, 1, 2, 3, 4, 10, 10, 11, 1}), "bar marks: identical bars share a mark, each new kind takes the next number of its scheme (S1 S1 S2 S3 S4, F10 F10 F11, S1)");
  d8test::Check(!Eq(r.marks, {"S1", "S1", "S1", "S1", "S1", "F10", "F10", "F10", "S1"}) && r.marks[0] != r.marks[2] && r.marks[2] != r.marks[3] && r.marks[3] != r.marks[4] && r.marks[7] != r.marks[5], "bar marks: a different length, diameter, shape or size gives a different mark");
  // the same dimensions in two partitions are two kinds, with one prefix they continue one sequence
  std::map<std::string, NumberScheme> same = {{"A", {"X", 1}}, {"B", {"X", 1}}};
  const BarKind ka{"A", 0.016, 3.0, "straight"}, kb{"B", 0.016, 3.0, "straight"}, ka2{"A", 0.020, 2.0, "straight"}, kb2{"B", 0.020, 2.0, "straight"};
  r = NumberBars({ka, kb, ka2, kb2}, same);
  d8test::Check(r.ok && Eq(r.marks, {"X1", "X2", "X3", "X4"}), "bar marks: partitions that share a prefix continue one sequence, so project-level marks stay unique (X1 X2 X3 X4)");
  std::map<std::string, NumberScheme> diff = {{"A", {"X", 1}}, {"B", {"Y", 1}}};
  r = NumberBars({ka, kb, ka2, kb2}, diff);
  d8test::Check(r.ok && Eq(r.marks, {"X1", "Y1", "X2", "Y2"}), "bar marks: different prefixes number independently (X1 Y1 X2 Y2)");
  std::map<std::string, NumberScheme> high = {{"A", {"X", 1}}, {"B", {"X", 20}}};
  const BarKind ka3{"A", 0.025, 5.0, "straight"};
  r = NumberBars({ka, ka2, kb, ka3}, high);
  d8test::Check(r.ok && Eq(r.marks, {"X1", "X2", "X20", "X21"}) && r.numbers == std::vector<int>({1, 2, 20, 21}), "bar marks: a scheme that starts at 20 is honoured and the shared sequence continues after it (X1 X2 X20 X21)");
  // tolerances
  r = NumberBars({{"A", 0.016, 3.0, "s"}, {"A", 0.016, 3.0000005, "s"}, {"A", 0.016, 3.000002, "s"}, {"A", 0.0160000005, 3.0, "s"}, {"A", 0.016000002, 3.0, "s"}}, {{"A", {"M", 1}}});
  d8test::Check(r.ok && Eq(r.marks, {"M1", "M1", "M2", "M1", "M3"}), "bar marks: cut lengths within 1e-6 m and diameters within 1e-9 m are identical, a 2e-6 m or 2e-9 m difference is not");
  r = NumberBars({{"A", 0.016, 3.0, "s"}, {"B", 0.016, 3.0, "s"}, {"A", 0.016, 3.0, "s"}}, {});
  d8test::Check(r.ok && Eq(r.marks, {"1", "2", "1"}) && r.distinct == 2, "bar marks: partitions without a scheme number from 1 without prefix");
  r = NumberBars({}, sch);
  d8test::Check(r.ok && r.marks.empty() && r.distinct == 0, "bar marks: no bars gives no marks");
  d8test::Check(!NumberBars({{"A", 0.0, 3.0, "s"}}, sch).ok && !NumberBars({{"A", 0.016, 0.0, "s"}}, sch).ok && !NumberBars({{"A", -0.016, 3.0, "s"}}, sch).ok && !NumberBars({{"A", 0.016, -3.0, "s"}}, sch).ok && !NumberBars({{"A", 0.0, 3.0, "s"}}, sch).error.empty() && NumberBars({{"A", 0.016, 3.0, "s"}}, sch).ok, "bar marks: a bar with no diameter or no length is refused");
  std::map<std::string, NumberScheme> zero = {{"A", {"X", 0}}};
  d8test::Check(!NumberBars({ka}, zero).ok && !NumberBars({ka}, zero).error.empty() && NumberBars({ka}, {{"A", {"X", 1}}}).ok, "bar marks: a scheme that starts below 1 is refused");
}

// D8-ARCHICAD-ATTRIB-0022 (narrowed to the profile structure; the DIN 18599 default values are open row ...-SPLIT): "Define operation profiles as attributes holding an 8760-value hourly
// annual schedule for temperature band, occupant heat gain, domestic hot water and humidity loads ... assignable per thermal block."
// Clauses: (1) each of the five series (lower and upper temperature, occupant gain, hot water, humidity) has 8760 values built from a weekday and a weekend 24 hour schedule;
// (2) which days are weekend follows the weekday of 1 January; (3) a profile year has 365 days: weekend days are 104 (starting Monday to Friday) or 105 (starting Saturday
// or Sunday); (4) editing one hour of a day schedule changes the annual total by occurrences x delta (the acceptance sketch of the row); (5) an explicit annual series must have exactly 8760 values;
// (6) profiles are assigned to thermal blocks by name, only existing profiles can be assigned, and blocks can be listed per profile.
// Occupant gain weekday 10 W/m2 from 8:00 to 17:00 (10 hours, 100 per day), weekend 5 at 12:00 only; hot water 3 at 7:00 (weekday) or 9:00 (weekend); temperature 20 / 24 weekdays, 18 / 26
// weekends. First weekday Monday: weekdays 261, weekend 104: occupant 261 x 100 + 104 x 5 = 26620; lower temperature 261 x 24 x 20 + 104 x 24 x 18 = 125280 + 44928 = 170208; hot water 365 x 3 = 1095.
// First weekday Saturday: 260 weekdays and 105 weekend days: occupant 26000 + 525 = 26525. Raising the weekday 8:00 gain to 20 adds 10 x 261 = 2610 (Monday start) or 2600 (Saturday start);
// zeroing the weekend 12:00 gain removes 5 x 104 = 520. Hour index of day d, hour h is 24 d + h: with a Monday start day 5 is Saturday (index 5 x 24 + 12 = 132 holds the weekend 5, index 5 x 24 + 8 holds 0).
D8_EXTRA_TEST(Sq17OperationProfileHourlyYear) {
  OperationProfile p;
  p.name = "Office";
  for (int h = 0; h < 24; ++h) {
    p.day[static_cast<int>(ProfileChannel::TemperatureLow)][0].hour[h] = 20;
    p.day[static_cast<int>(ProfileChannel::TemperatureLow)][1].hour[h] = 18;
    p.day[static_cast<int>(ProfileChannel::TemperatureHigh)][0].hour[h] = 24;
    p.day[static_cast<int>(ProfileChannel::TemperatureHigh)][1].hour[h] = 26;
    p.day[static_cast<int>(ProfileChannel::Humidity)][0].hour[h] = 0.5;
    p.day[static_cast<int>(ProfileChannel::Humidity)][1].hour[h] = 0.25;
  }
  for (int h = 8; h < 18; ++h) p.day[static_cast<int>(ProfileChannel::OccupantGain)][0].hour[h] = 10;
  p.day[static_cast<int>(ProfileChannel::OccupantGain)][1].hour[12] = 5;
  p.day[static_cast<int>(ProfileChannel::HotWater)][0].hour[7] = 3;
  p.day[static_cast<int>(ProfileChannel::HotWater)][1].hour[9] = 3;
  AnnualProfile a = ExpandToYear(p, 0);
  bool lens = a.ok;
  for (int c = 0; c < 5; ++c) lens = lens && a.series[c].size() == 8760;
  d8test::Check(lens && kHoursPerYear == 8760, "operation profile: all five series have 8760 hourly values");
  d8test::Check(Near(AnnualSum(a, ProfileChannel::OccupantGain), 26620.0) && Near(AnnualSum(a, ProfileChannel::TemperatureLow), 170208.0) && Near(AnnualSum(a, ProfileChannel::HotWater), 1095.0), "operation profile: a Monday start gives occupant 26620, lower temperature 170208 and hot water 1095");
  d8test::Check(Near(AnnualSum(a, ProfileChannel::TemperatureHigh), 261 * 24 * 24.0 + 104 * 24 * 26.0) && Near(AnnualSum(a, ProfileChannel::Humidity), 261 * 24 * 0.5 + 104 * 24 * 0.25), "operation profile: upper temperature and humidity sums follow the weekday/weekend split (261 / 104)");
  const std::vector<double>& occ = a.series[static_cast<int>(ProfileChannel::OccupantGain)];
  d8test::Check(occ[8] == 10 && occ[17] == 10 && occ[18] == 0 && occ[7] == 0 && occ[5 * 24 + 12] == 5 && occ[5 * 24 + 8] == 0 && occ[6 * 24 + 12] == 5 && occ[7 * 24 + 9] == 10 && occ[364 * 24 + 9] == 10 && occ[8759] == 0, "operation profile: hour 8 to 17 of a weekday, day 5 (Saturday) and 6 (Sunday) are weekend, day 7 (Monday) and the last day (a Monday) are weekdays");
  AnnualProfile sat = ExpandToYear(p, 5);
  d8test::Check(Near(AnnualSum(sat, ProfileChannel::OccupantGain), 26525.0) && sat.series[static_cast<int>(ProfileChannel::OccupantGain)][12] == 5 && sat.series[static_cast<int>(ProfileChannel::OccupantGain)][24 + 12] == 5 && sat.series[static_cast<int>(ProfileChannel::OccupantGain)][2 * 24 + 12] == 10, "operation profile: a Saturday start gives 260 weekdays and 105 weekend days (26525), days 0 and 1 are weekend");
  AnnualProfile sun = ExpandToYear(p, 6);
  d8test::Check(sun.series[static_cast<int>(ProfileChannel::OccupantGain)][12] == 5 && sun.series[static_cast<int>(ProfileChannel::OccupantGain)][24 + 12] == 10 && Near(AnnualSum(sun, ProfileChannel::OccupantGain), 26525.0), "operation profile: a Sunday start has a weekend day 0 and a weekday day 1");
  const int weekend[7] = {104, 104, 104, 104, 104, 105, 105};
  bool counts = true;
  for (int f = 0; f < 7; ++f) counts = counts && DaysOfType(DayType::Weekend, f) == weekend[f] && DaysOfType(DayType::Weekday, f) == 365 - weekend[f];
  d8test::Check(counts, "operation profile: 104 weekend days for a start Monday to Friday, 105 for Saturday or Sunday");
  d8test::Check(!ExpandToYear(p, 7).ok && !ExpandToYear(p, -1).ok && !ExpandToYear(p, 7).error.empty(), "operation profile: a first weekday outside 0..6 is refused");
  OperationProfile q = p;
  d8test::Check(SetScheduleHour(q, ProfileChannel::OccupantGain, DayType::Weekday, 8, 20), "operation profile: an hour can be edited");
  d8test::Check(Near(AnnualSum(ExpandToYear(q, 0), ProfileChannel::OccupantGain), 26620.0 + 2610.0) && Near(AnnualSum(ExpandToYear(q, 5), ProfileChannel::OccupantGain), 26525.0 + 2600.0), "operation profile: raising the weekday 8:00 gain by 10 changes the year by +2610 (Monday start) or +2600 (Saturday start)");
  OperationProfile w = p;
  d8test::Check(SetScheduleHour(w, ProfileChannel::OccupantGain, DayType::Weekend, 12, 0.0) && Near(AnnualSum(ExpandToYear(w, 0), ProfileChannel::OccupantGain), 26620.0 - 520.0), "operation profile: zeroing the weekend noon gain removes 5 x 104 = 520");
  OperationProfile u = p;
  d8test::Check(SetScheduleHour(u, ProfileChannel::Humidity, DayType::Weekday, 0, 2.0) && u.day[static_cast<int>(ProfileChannel::Humidity)][0].hour[0] == 2.0, "operation profile: hour 0 can be edited");
  d8test::Check(!SetScheduleHour(u, ProfileChannel::HotWater, DayType::Weekday, 24, 9) && !SetScheduleHour(u, ProfileChannel::HotWater, DayType::Weekday, -1, 9) && Near(AnnualSum(ExpandToYear(u, 0), ProfileChannel::HotWater), 1095.0) && SetScheduleHour(u, ProfileChannel::HotWater, DayType::Weekend, 23, 1), "operation profile: hours outside 0..23 are refused and change nothing; hour 23 is valid");
  d8test::Check(ValidAnnualSeries(std::vector<double>(8760, 1.0)) && !ValidAnnualSeries(std::vector<double>(8784, 1.0)) && !ValidAnnualSeries(std::vector<double>(8759, 1.0)) && !ValidAnnualSeries({}), "operation profile: an explicit annual series needs exactly 8760 values");
  ProfileLibrary lib;
  OperationProfile res = p;
  res.name = "Residential";
  d8test::Check(lib.Add(p) && lib.Add(res) && !lib.Add(OperationProfile()), "profile library: profiles are added by name, an empty name is refused");
  d8test::Check(lib.Assign("Block A", "Office") && lib.Assign("Block B", "Office") && lib.Assign("Block C", "Residential"), "profile library: profiles are assigned to thermal blocks");
  d8test::Check(lib.ProfileOf("Block A") && lib.ProfileOf("Block A")->name == "Office" && lib.ProfileOf("Block C")->name == "Residential" && lib.ProfileOf("Block D") == nullptr, "profile library: a block reads its profile, an unassigned block has none");
  d8test::Check(lib.BlocksUsing("Office") == std::vector<std::string>({"Block A", "Block B"}) && lib.BlocksUsing("Residential") == std::vector<std::string>({"Block C"}) && lib.BlocksUsing("Nothing").empty(), "profile library: the blocks of a profile are listed alphabetically");
  d8test::Check(!lib.Assign("Block A", "Missing") && lib.ProfileOf("Block A")->name == "Office" && !lib.Assign("", "Office"), "profile library: a missing profile or an empty block name is refused and the assignment stays");
  d8test::Check(lib.Assign("Block B", "Residential") && lib.BlocksUsing("Office") == std::vector<std::string>({"Block A"}) && lib.BlocksUsing("Residential") == std::vector<std::string>({"Block B", "Block C"}), "profile library: re-assigning a block moves it to the other profile");
  OperationProfile office2 = p;
  office2.day[static_cast<int>(ProfileChannel::HotWater)][0].hour[7] = 7;
  d8test::Check(lib.Add(office2) && lib.ProfileOf("Block A")->day[static_cast<int>(ProfileChannel::HotWater)][0].hour[7] == 7, "profile library: replacing a profile by name updates the blocks that use it");
}
