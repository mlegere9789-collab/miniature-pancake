// SQ8 bim: ramp planning and checking of src/arch_calc.cpp (PlanRamp, CheckRamp) against closed forms and against a brute-force reference
// written in this file (the fewest equal flights that satisfy the limit are found by counting up, not by the ceiling formula of the code).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/arch_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// D8-REVIT-ARCH-0051 (narrowed): "A ramp type sets the steepest allowed slope and the longest run before a landing is required."
// Oracle by hand (slope = rise / run): rise 1.2 m at 1:12 needs run 14.4 m; with a longest run of 9 m that is 2 flights of 7.2 m and 1 landing (1.5 m): footprint
// 14.4 + 1.5 = 15.9 m and slope 1.2/14.4 = 1/12. A longest run of exactly 14.4 gives one flight (the limit is inclusive); 14.39 gives two.
// Rise 2.5 m at 1:20 needs 50 m; limit 12 m: 50/12 = 4.17 -> 5 flights of 10 m, 4 landings of 1.2 m: footprint 54.8 m. A gentler maximum gives a longer run: rise 0.9 at
// 1:20 needs 18 m (against 10.8 at 1:12). Checking a given ramp: 0.45 over 5.4 per flight (1/12) is within 1:12, 0.46 over 5.4 (0.0852) is too steep, a flight of 9 m
// is within a 9 m limit, 9.01 m is not; both limits broken give two violations. Invalid: no rise, no allowed slope, no flight limit, a negative landing, 0 flights or 0 run.
D8_EXTRA_TEST(Sq8BimRampSlopeAndRunLimits) {
  const RampPlan a = PlanRamp(1.2, 1.0 / 12.0, 9.0, 1.5);
  d8test::Check(a.ok && a.flights == 2 && a.landings == 1 && Near(a.run_per_flight, 7.2) && Near(a.total_run, 14.4) && Near(a.total_length, 15.9) && Near(a.slope, 1.0 / 12.0, 1e-12), "ramp: 1.2 m rise at 1:12 and a 9 m limit is 2 flights of 7.2 m with 1 landing, footprint 15.9 m");
  const RampPlan exact = PlanRamp(1.2, 1.0 / 12.0, 14.4, 1.5), just = PlanRamp(1.2, 1.0 / 12.0, 14.39, 1.5);
  d8test::Check(exact.ok && exact.flights == 1 && exact.landings == 0 && Near(exact.total_length, 14.4) && just.flights == 2, "ramp: a run of exactly the limit is one flight; just over the limit needs two");
  const RampPlan b = PlanRamp(2.5, 0.05, 12.0, 1.2);
  d8test::Check(b.ok && b.flights == 5 && b.landings == 4 && Near(b.run_per_flight, 10.0) && Near(b.total_length, 54.8), "ramp: 2.5 m rise at 1:20 and a 12 m limit is 5 flights of 10 m, 4 landings, footprint 54.8 m");
  const RampPlan gentle = PlanRamp(0.9, 0.05, 100.0, 1.0), steep = PlanRamp(0.9, 1.0 / 12.0, 100.0, 1.0);
  d8test::Check(Near(gentle.total_run, 18.0) && Near(steep.total_run, 10.8) && gentle.total_run > steep.total_run && gentle.flights == 1 && Near(gentle.total_length, 18.0), "ramp: a gentler maximum slope needs a longer run (18 m at 1:20, 10.8 m at 1:12); one flight has no landing");
  d8test::Check(Near(a.slope, 1.0 / 12.0, 1e-12) && Near(b.slope, 0.05, 1e-12) && a.slope <= 1.0 / 12.0 + 1e-12, "ramp: the shortest ramp uses exactly the steepest allowed slope");
  d8test::Check(!PlanRamp(0.0, 0.1, 9.0, 1.0).ok && !PlanRamp(1.0, 0.0, 9.0, 1.0).ok && !PlanRamp(1.0, 0.1, 0.0, 1.0).ok && !PlanRamp(1.0, 0.1, 9.0, -1.0).ok && PlanRamp(1.0, 0.1, 9.0, 0.0).ok, "ramp: no rise, no slope, no flight limit or a negative landing is not a plan; a zero landing is");
  const RampCheck ok = CheckRamp(0.45, 5.4, 2, 1.0 / 12.0, 9.0), steepc = CheckRamp(0.46, 5.4, 2, 1.0 / 12.0, 9.0), edge = CheckRamp(0.45, 9.0, 1, 1.0 / 12.0, 9.0), longrun = CheckRamp(0.45, 9.01, 1, 1.0 / 12.0, 9.0), both = CheckRamp(0.9, 9.5, 1, 1.0 / 12.0, 9.0);
  d8test::Check(ok.ok && ok.violations.empty() && Near(ok.slope, 1.0 / 12.0, 1e-12), "ramp check: 0.45 m over 5.4 m is exactly 1:12 and within the limits");
  d8test::Check(!steepc.ok && steepc.violations.size() == 1 && Near(steepc.slope, 0.46 / 5.4, 1e-12), "ramp check: 0.46 m over 5.4 m is steeper than 1:12");
  d8test::Check(edge.ok && !longrun.ok && longrun.violations.size() == 1, "ramp check: a 9 m flight is within a 9 m limit; 9.01 m is not");
  d8test::Check(!both.ok && both.violations.size() == 2, "ramp check: a flight breaking both limits gives two violations");
  d8test::Check(!CheckRamp(0.1, 0.0, 1, 0.1, 9.0).ok && !CheckRamp(0.1, 5.0, 0, 0.1, 9.0).ok && CheckRamp(0.0, 5.0, 1, 0.1, 9.0).ok, "ramp check: no run or no flight is refused; a level flight is fine");
}

// D8-REVIT-CENSUS-0114 (narrowed): "Max Incline Length: a ramp type's limit on the length of each incline."
// Oracle: an independent search counts the flights up from 1 until the run split equally is not longer than the limit, over a grid of rises 0.15 .. 3.0 m (step 0.15),
// limits 3 .. 20 m (step 1.0) and slope 1:12 and 1:20: the code must give the same flight count, no incline longer than the limit, one fewer flight would be too long, and
// the flights add up to the whole run. A run equal to the limit (1.2 m at 1:12 with 14.4 m) is one incline. Checking a given incline: longer than the limit is reported.
D8_EXTRA_TEST(Sq8BimRampMaxInclineLength) {
  int cases = 0, bad_count = 0, bad_len = 0, bad_sum = 0, bad_min = 0;
  const double slopes[2] = {1.0 / 12.0, 1.0 / 20.0};
  for (int s = 0; s < 2; ++s)
    for (int r = 1; r <= 20; ++r)
      for (int l = 3; l <= 20; ++l) {
        const double rise = 0.15 * r, limit = static_cast<double>(l), run = rise / slopes[s];
        int ref = 1;
        while (run / ref > limit + 1e-9) ++ref;
        const RampPlan p = PlanRamp(rise, slopes[s], limit, 0.0);
        ++cases;
        if (!p.ok || p.flights != ref) ++bad_count;
        if (p.run_per_flight > limit + 1e-9) ++bad_len;
        if (std::fabs(p.run_per_flight * p.flights - run) > 1e-9) ++bad_sum;
        if (p.flights > 1 && run / (p.flights - 1) <= limit - 1e-9) ++bad_min;
      }
  d8test::Check(cases == 720 && bad_count == 0, "max incline: the flight count equals an independent search over 720 rise / limit / slope cases");
  d8test::Check(bad_len == 0 && bad_sum == 0 && bad_min == 0, "max incline: no incline is longer than the limit, the inclines add up to the run and one fewer would be too long");
  const RampPlan one = PlanRamp(1.2, 1.0 / 12.0, 14.4, 0.0), two = PlanRamp(1.2, 1.0 / 12.0, 14.0, 0.0);
  d8test::Check(one.flights == 1 && two.flights == 2 && Near(two.run_per_flight, 7.2), "max incline: a run equal to the limit is one incline; a 14 m limit gives two of 7.2 m");
  const RampPlan three_risers = PlanRamp(3 * 0.1, 0.05, 6.0, 0.0);  // three risers of 0.1 m at 1:20 is exactly 6 m of run, though 3 * 0.1 is 0.30000000000000004
  d8test::Check(three_risers.ok && three_risers.flights == 1 && Near(three_risers.run_per_flight, 6.0), "max incline: three 0.1 m risers at 1:20 make a run of exactly the 6 m limit: one incline despite rounding in the rise");
  d8test::Check(CheckRamp(0.5, 9.0, 1, 0.1, 9.0).ok && !CheckRamp(0.5, 9.2, 1, 0.1, 9.0).ok && !CheckRamp(0.5, 20.0, 1, 0.1, 9.0).violations.empty(), "max incline: a given incline of 9 m is within a 9 m limit, 9.2 m and 20 m are reported");
  d8test::Check(CheckRamp(0.5, 9.2, 1, 0.1, 9.2).ok && !CheckRamp(0.5, 9.2, 1, 0.1, 9.1).ok, "max incline: the limit itself decides: 9.2 m passes a 9.2 m limit and fails 9.1 m");
}

}  // namespace
