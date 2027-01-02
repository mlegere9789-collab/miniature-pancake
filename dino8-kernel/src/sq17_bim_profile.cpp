#include "dino8/kernel/sq17_bim_profile.h"

namespace dino8::kernel::sq17 {

namespace {
bool Weekend(int first_weekday, int d) { return (first_weekday + d) % 7 >= 5; }
}  // namespace

AnnualProfile ExpandToYear(const OperationProfile& p, int first_weekday) {
  AnnualProfile a;
  if (first_weekday < 0 || first_weekday > 6) { a.error = "the first weekday must be 0 (Monday) to 6 (Sunday)"; return a; }
  for (int c = 0; c < 5; ++c) {
    a.series[c].reserve(kHoursPerYear);
    for (int d = 0; d < 365; ++d) {
      const DaySchedule& s = p.day[c][Weekend(first_weekday, d) ? 1 : 0];
      for (int h = 0; h < 24; ++h) a.series[c].push_back(s.hour[h]);
    }
  }
  a.ok = true;
  return a;
}

int DaysOfType(DayType t, int first_weekday) {
  int n = 0;
  for (int d = 0; d < 365; ++d)
    if (Weekend(first_weekday, d) == (t == DayType::Weekend)) ++n;
  return n;
}

double AnnualSum(const AnnualProfile& a, ProfileChannel c) {
  double s = 0;
  for (double v : a.series[static_cast<int>(c)]) s += v;
  return s;
}

bool SetScheduleHour(OperationProfile& p, ProfileChannel c, DayType t, int hour, double value) {
  if (hour < 0 || hour > 23) return false;
  p.day[static_cast<int>(c)][static_cast<int>(t)].hour[hour] = value;
  return true;
}

bool ValidAnnualSeries(const std::vector<double>& values) { return static_cast<int>(values.size()) == kHoursPerYear; }

bool ProfileLibrary::Add(const OperationProfile& p) {
  if (p.name.empty()) return false;
  profiles_[p.name] = p;
  return true;
}

bool ProfileLibrary::Assign(const std::string& block, const std::string& profile) {
  if (block.empty() || profiles_.find(profile) == profiles_.end()) return false;
  assignment_[block] = profile;
  return true;
}

const OperationProfile* ProfileLibrary::ProfileOf(const std::string& block) const {
  auto a = assignment_.find(block);
  if (a == assignment_.end()) return nullptr;
  auto p = profiles_.find(a->second);
  return p == profiles_.end() ? nullptr : &p->second;
}

std::vector<std::string> ProfileLibrary::BlocksUsing(const std::string& profile) const {
  std::vector<std::string> out;
  for (const auto& kv : assignment_)
    if (kv.second == profile) out.push_back(kv.first);
  return out;
}

}  // namespace dino8::kernel::sq17
