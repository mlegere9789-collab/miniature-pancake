// Shared checks of the census127 family: one function per implementation, each looping over the cases of one clause group of one Register row.
// Expected values are in data/fam_censusonehundredtwentyseven_data.h (Python oracles); nothing here computes an expectation from the code under test.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/gh_censusonehundredtwentyseven.h"
#include "fam_censusonehundredtwentyseven_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusonehundredtwentyseven {

namespace k = dino8::kernel::gh_censusonehundredtwentyseven;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }
inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}
inline double D(const std::string& s) { return std::strtod(s.c_str(), nullptr); }
inline long long L(const std::string& s) { return std::strtoll(s.c_str(), nullptr, 10); }
inline std::vector<double> Ds(const Items& v) {
  std::vector<double> r;
  for (const std::string& s : v) r.push_back(D(s));
  return r;
}
inline std::string Join(const Items& v) {
  std::string s = "[";
  for (const std::string& x : v) s += "<" + x + ">";
  return s + "]";
}
inline bool Close(double got, double want, double tol) {
  if (std::isnan(want)) return std::isnan(got);
  if (std::isinf(want)) return got == want;
  return tol < 0 ? std::fabs(got - want) <= -tol * std::fabs(want) : std::fabs(got - want) <= tol;
}
inline void CkNum(const char* row, const char* label, const std::string& name, double got, double want, double tol) {
  Ck(Close(got, want, tol), row, label, name + ": got " + Num(got) + ", want " + Num(want) + ", tolerance " + Num(tol));
}
inline void CkNums(const char* row, const char* label, const char* name, const std::vector<double>& got, const Items& want, double tol) {
  Ck(got.size() == want.size(), row, label, std::string(name) + ": number of values");
  for (size_t i = 0; i < got.size() && i < want.size(); ++i) CkNum(row, label, std::string(name) + " " + std::to_string(i), got[i], D(want[i]), tol);
}
inline void CkWords(const char* row, const char* label, const Items& got, const Items& want) {
  Ck(got == want, row, label, "words: got " + Join(got) + ", want " + Join(want));
}

#define D8_CASES(CASES, GROUP)        \
  int n = 0;                          \
  for (const Case& c : CASES) {       \
    if (std::string(c.clause) != GROUP) continue; \
    ++n;
#define D8_CASES_END(ROW, GROUP) \
  }                              \
  Ck(n > 0, ROW, GROUP, "the clause group has cases");

constexpr double kUntouched = 1234.5;

inline void CheckUnitNames(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    CkWords(row, c.label, k::UnitNames(static_cast<int>(L(c.in[0]))), c.want);
  D8_CASES_END(row, group)
}
inline void CheckUnits(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double out = kUntouched;
    const bool ok = k::ConvertUnit(D(c.in[0]), c.in[1], c.in[2], out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the conversion is refused" : "the conversion is accepted");
    if (c.refuse) {
      Ck(out == kUntouched, row, c.label, "the output is left untouched");
    } else {
      CkNum(row, c.label, "converted", out, D(c.want[0]), c.tol);
      Ck(std::signbit(out) == std::signbit(D(c.want[0])) || out == 0.0, row, c.label, "sign of zero");
    }
  D8_CASES_END(row, group)
}
inline void CheckHumidity(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    k::Humidity h{kUntouched, kUntouched, kUntouched, kUntouched};
    const bool ok = k::HumidityFromRh(D(c.in[0]), D(c.in[1]), D(c.in[2]), h);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(h.saturation_pa == kUntouched && h.vapour_pa == kUntouched && h.ratio == kUntouched && h.enthalpy_kj == kUntouched, row, c.label, "outputs untouched");
    } else {
      CkNums(row, c.label, "humidity", {h.saturation_pa, h.vapour_pa, h.ratio, h.enthalpy_kj}, c.want, c.tol);
    }
  D8_CASES_END(row, group)
}
inline void CheckDew(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double dew = kUntouched;
    const bool ok = k::DewPointFromRh(D(c.in[0]), D(c.in[1]), dew);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(dew == kUntouched, row, c.label, "output untouched"); else CkNum(row, c.label, "dew point", dew, D(c.want[0]), c.tol);
  D8_CASES_END(row, group)
}
inline void CheckRhFromDew(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double rh = kUntouched;
    const bool ok = k::RhFromDewPoint(D(c.in[0]), D(c.in[1]), rh);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(rh == kUntouched, row, c.label, "output untouched"); else CkNum(row, c.label, "relative humidity", rh, D(c.want[0]), c.tol);
  D8_CASES_END(row, group)
}
inline void CheckChill(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double v = kUntouched;
    const bool ok = k::WindChillC(D(c.in[0]), D(c.in[1]), v);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(v == kUntouched, row, c.label, "output untouched"); else CkNum(row, c.label, "wind chill", v, D(c.want[0]), c.tol);
  D8_CASES_END(row, group)
}
inline void CheckHeat(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double v = kUntouched;
    const bool ok = k::HeatIndexC(D(c.in[0]), D(c.in[1]), v);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(v == kUntouched, row, c.label, "output untouched"); else CkNum(row, c.label, "heat index", v, D(c.want[0]), c.tol);
  D8_CASES_END(row, group)
}
inline void CheckSun(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    k::SunDay s{kUntouched, kUntouched, kUntouched, kUntouched, kUntouched, 77};
    const bool ok = k::SunDayFacts(D(c.in[0]), static_cast<int>(L(c.in[1])), D(c.in[2]), s);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(s.declination_deg == kUntouched && s.day_length_h == kUntouched && s.sunrise_h == kUntouched && s.sunset_h == kUntouched && s.noon_altitude_deg == kUntouched && s.state == 77, row,
         c.label, "outputs untouched");
    } else {
      CkNums(row, c.label, "sun", {s.declination_deg, s.day_length_h, s.sunrise_h, s.sunset_h, s.noon_altitude_deg}, Items(c.want.begin(), c.want.begin() + 5), c.tol);
      Ck(s.state == static_cast<int>(L(c.want[5])), row, c.label, "state " + std::to_string(s.state) + ", want " + c.want[5]);
    }
  D8_CASES_END(row, group)
}
inline void CheckBearing(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double v = kUntouched;
    const bool ok = k::MagneticToTrue(D(c.in[0]), D(c.in[1]), v);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(v == kUntouched, row, c.label, "output untouched"); else CkNum(row, c.label, "true bearing", v, D(c.want[0]), c.tol);
  D8_CASES_END(row, group)
}
inline void CheckBackBearing(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double v = kUntouched;
    const bool ok = k::TrueToMagnetic(D(c.in[0]), D(c.in[1]), v);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(v == kUntouched, row, c.label, "output untouched"); else CkNum(row, c.label, "magnetic bearing", v, D(c.want[0]), c.tol);
  D8_CASES_END(row, group)
}
inline void CheckLonLat(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double lon = kUntouched, lat = kUntouched;
    const bool ok = k::LocalToLonLat(D(c.in[0]), D(c.in[1]), D(c.in[2]), D(c.in[3]), lon, lat);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(lon == kUntouched && lat == kUntouched, row, c.label, "outputs untouched"); else CkNums(row, c.label, "lon lat", {lon, lat}, c.want, c.tol);
  D8_CASES_END(row, group)
}
inline void CheckLocal(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double x = kUntouched, y = kUntouched;
    const bool ok = k::LonLatToLocal(D(c.in[0]), D(c.in[1]), D(c.in[2]), D(c.in[3]), x, y);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(x == kUntouched && y == kUntouched, row, c.label, "outputs untouched"); else CkNums(row, c.label, "x y", {x, y}, c.want, c.tol);
  D8_CASES_END(row, group)
}
inline void CheckOccupant(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    k::OccupantLoad o{kUntouched, kUntouched, kUntouched, kUntouched, kUntouched, kUntouched};
    const bool ok = k::OccupantLoadOf(D(c.in[0]), D(c.in[1]), D(c.in[2]), D(c.in[3]), D(c.in[4]), D(c.in[5]), o);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(o.people == kUntouched && o.total_w == kUntouched && o.latent_w == kUntouched && o.sensible_w == kUntouched && o.radiant_w == kUntouched && o.convective_w == kUntouched, row, c.label,
         "outputs untouched");
    } else {
      CkNums(row, c.label, "load", {o.people, o.total_w, o.latent_w, o.sensible_w, o.radiant_w, o.convective_w}, c.want, c.tol);
    }
  D8_CASES_END(row, group)
}
inline void CheckOaModes(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    CkWords(row, c.label, k::OutdoorAirModes(), c.want);
  D8_CASES_END(row, group)
}
inline void CheckOa(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double v = kUntouched;
    const bool ok = k::OutdoorAirFlow(D(c.in[0]), D(c.in[1]), D(c.in[2]), D(c.in[3]), D(c.in[4]), D(c.in[5]), D(c.in[6]), D(c.in[7]), c.in[8], v);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(v == kUntouched, row, c.label, "output untouched"); else CkNum(row, c.label, "flow", v, D(c.want[0]), c.tol);
  D8_CASES_END(row, group)
}
inline void CheckMass(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double r = kUntouched, cap = kUntouched;
    const bool ok = k::MassLayer(D(c.in[0]), D(c.in[1]), D(c.in[2]), D(c.in[3]), r, cap);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(r == kUntouched && cap == kUntouched, row, c.label, "outputs untouched"); else CkNums(row, c.label, "layer", {r, cap}, c.want, c.tol);
  D8_CASES_END(row, group)
}
inline void CheckStack(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double r = kUntouched, u = kUntouched, cap = kUntouched;
    const bool ok = k::LayerStack(Ds(c.in2), Ds(c.in3), D(c.in[0]), D(c.in[1]), r, u, cap);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(r == kUntouched && u == kUntouched && cap == kUntouched, row, c.label, "outputs untouched"); else CkNums(row, c.label, "stack", {r, u, cap}, c.want, c.tol);
  D8_CASES_END(row, group)
}
inline void CheckWindow(const char* row, const Case& c, bool ok, const k::Window& w) {
  Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
  if (c.refuse) Ck(w.width == kUntouched && w.height == kUntouched && w.x0 == kUntouched && w.y0 == kUntouched, row, c.label, "outputs untouched");
  else CkNums(row, c.label, "window", {w.width, w.height, w.x0, w.y0}, c.want, c.tol);
}
inline void CheckCentre(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    k::Window w{kUntouched, kUntouched, kUntouched, kUntouched};
    const bool ok = k::WindowCentred(D(c.in[0]), D(c.in[1]), D(c.in[2]), w);
    CheckWindow(row, c, ok, w);
  D8_CASES_END(row, group)
}
inline void CheckBand(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    k::Window w{kUntouched, kUntouched, kUntouched, kUntouched};
    const bool ok = k::WindowBand(D(c.in[0]), D(c.in[1]), D(c.in[2]), D(c.in[3]), D(c.in[4]), w);
    CheckWindow(row, c, ok, w);
  D8_CASES_END(row, group)
}
inline void CheckSpace(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    std::vector<std::pair<double, double>> pts;
    for (size_t i = 0; i + 1 < c.in2.size(); i += 2) pts.emplace_back(D(c.in2[i]), D(c.in2[i + 1]));
    k::SpaceFacts s{kUntouched, kUntouched, kUntouched};
    const bool ok = k::SpaceOf(pts, D(c.in[0]), s);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(s.area == kUntouched && s.perimeter == kUntouched && s.volume == kUntouched, row, c.label, "outputs untouched");
    else CkNums(row, c.label, "space", {s.area, s.perimeter, s.volume}, c.want, c.tol);
  D8_CASES_END(row, group)
}
inline void CheckDaylight(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    std::vector<double> f = {kUntouched};
    k::DaylightStats st{kUntouched, kUntouched, kUntouched, kUntouched};
    const bool ok = k::DaylightFactors(Ds(c.in2), D(c.in[0]), D(c.in[1]), f, st);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(f.size() == 1 && f[0] == kUntouched && st.average_df == kUntouched && st.minimum_df == kUntouched && st.uniformity == kUntouched && st.fraction_meeting == kUntouched, row, c.label,
         "outputs untouched");
    } else {
      CkNums(row, c.label, "stats", {st.average_df, st.minimum_df, st.uniformity, st.fraction_meeting}, c.want, c.tol);
      CkNums(row, c.label, "factors", f, c.want2, c.tol);
    }
  D8_CASES_END(row, group)
}
inline void CheckAutonomy(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    const size_t hours = static_cast<size_t>(L(c.in[2]));
    const std::vector<double> flat = Ds(c.in3);
    std::vector<std::vector<double>> rows;
    if (hours > 0 && c.in.size() > 3) {
      // rows of unequal length: the first row has `hours` values, each further entry of in[3..] is the length of the next row
      size_t at = 0;
      std::vector<size_t> lens = {hours};
      for (size_t i = 3; i < c.in.size(); ++i) lens.push_back(static_cast<size_t>(L(c.in[i])));
      for (size_t n : lens) {
        rows.emplace_back(flat.begin() + static_cast<std::ptrdiff_t>(at), flat.begin() + static_cast<std::ptrdiff_t>(std::min(flat.size(), at + n)));
        at += n;
      }
    } else if (hours > 0) {
      for (size_t at = 0; at < flat.size(); at += hours) rows.emplace_back(flat.begin() + static_cast<std::ptrdiff_t>(at), flat.begin() + static_cast<std::ptrdiff_t>(std::min(flat.size(), at + hours)));
    }
    if (hours == 0 && !c.in2.empty()) rows.assign(c.in2.size(), std::vector<double>());
    double v = kUntouched;
    const bool ok = k::SpatialDaylightAutonomy(rows, Ds(c.in2), D(c.in[0]), D(c.in[1]), v);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(v == kUntouched, row, c.label, "output untouched"); else CkNum(row, c.label, "autonomy", v, D(c.want[0]), c.tol);
  D8_CASES_END(row, group)
}
inline void CheckObjectiveWords(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    CkWords(row, c.label, k::ObjectiveWords(), c.want);
  D8_CASES_END(row, group)
}
inline void CheckObjective(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    double v = kUntouched;
    const bool ok = k::ObjectiveToMinimise(c.in[0], D(c.in[1]), D(c.in[2]), v);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(v == kUntouched, row, c.label, "output untouched");
    } else {
      CkNum(row, c.label, "objective", v, D(c.want[0]), c.tol);
      if (D(c.want[0]) == 0.0) Ck(std::signbit(v) == std::signbit(D(c.want[0])), row, c.label, "sign of zero");
    }
  D8_CASES_END(row, group)
}
inline void CheckAggregateWords(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    CkWords(row, c.label, k::AggregateWords(), c.want);
  D8_CASES_END(row, group)
}
inline void CheckAggregate(const char* row, const std::vector<Case>& cases, const char* group) {
  D8_CASES(cases, group)
    std::vector<int> sizes;
    for (const std::string& s : c.in3) sizes.push_back(static_cast<int>(L(s)));
    std::vector<double> out = {kUntouched};
    const bool ok = k::AggregateGroups(Ds(c.in2), sizes, c.in[0], out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(out.size() == 1 && out[0] == kUntouched, row, c.label, "output untouched"); else CkNums(row, c.label, "groups", out, c.want, c.tol);
  D8_CASES_END(row, group)
}

}  // namespace fam_censusonehundredtwentyseven
