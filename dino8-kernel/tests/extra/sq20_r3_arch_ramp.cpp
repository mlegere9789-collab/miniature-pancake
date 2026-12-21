// SQ20 r3 test repair (rows D8-REVIT-ARCH-0051 ramp slope and run limits, D8-REVIT-CENSUS-0114 max incline length): the parts of PlanRamp and CheckRamp whose results the
// earlier tests ran but never compared.
//
// Oracle, worked by hand.
//  Plan: rise 2.0 at the steepest slope 1:15 needs a run 2.0 x 15 = 30 m; with a longest run of 10 m that is exactly 3 flights of 10 m, 2 landings; with landings of 2 m the
//     footprint is 30 + 2 x 2 = 34 m and the slope is 2/30. Rise 1.0 at slope 0.08 needs 12.5 m; a 7 m limit gives ceil(12.5/7 = 1.79) = 2 flights of 6.25 m, 1 landing of 0.9 m,
//     footprint 13.4 m, slope 0.08. No landing between flights is needed for one flight: landings 0, footprint = run.
//     A flight limit shorter than one metre is a limit like any other: rise 0.1 at slope 0.1 needs 1 m of run, a 0.5 m limit gives ceil(1 / 0.5) = 2 flights of 0.5 m and 1 landing
//     (landing 0.2 m: footprint 1.2 m); a short flight is checked like a long one: 0.01 m over 0.5 m is slope 0.02, within slope 0.1 and a 9 m limit, no violation.
//  Check texts (printf %.4g, four significant digits): 0.46 m over 5.4 m is the slope 0.46/5.4 = 0.085185185 -> "0.08519" against 1/12 = 0.083333 -> "0.08333";
//     a flight of 9.01 m against 9 m -> "9.01" and "9"; 0.9 over 9.5 breaks both: slope 0.094736842 -> "0.09474" and run 9.5. A run of 0 or no flight: one violation that says so.
//  Tolerances: a slope above the limit by 5e-10 is too steep (the 1e-12 allowance is for rounding only) and one above it by 5e-13 is the limit; a flight longer than the limit
//     by 5e-10 is within the 1e-9 allowance, exactly 1e-9 longer is still within it, 2e-9 longer is too long.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/arch_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq20R3RampPlanCountsLandingsFootprintAndSlope) {
  const RampPlan a = PlanRamp(2.0, 1.0 / 15.0, 10.0, 2.0);
  d8test::Check(a.ok && a.flights == 3 && a.landings == 2 && Near(a.total_run, 30.0) && Near(a.run_per_flight, 10.0) && Near(a.total_length, 34.0) && Near(a.slope, 2.0 / 30.0, 1e-12),
                "ramp plan: rise 2 at 1:15 with a 10 m limit is 3 flights of 10 m, 2 landings of 2 m, footprint 34 m, slope 2/30");
  const RampPlan b = PlanRamp(1.0, 0.08, 7.0, 0.9);
  d8test::Check(b.ok && b.flights == 2 && b.landings == 1 && Near(b.total_run, 12.5) && Near(b.run_per_flight, 6.25) && Near(b.total_length, 13.4) && Near(b.slope, 0.08, 1e-12),
                "ramp plan: rise 1 at 0.08 with a 7 m limit is 2 flights of 6.25 m, 1 landing of 0.9 m, footprint 13.4 m, slope 0.08");
  const RampPlan c = PlanRamp(1.0, 0.08, 40.0, 3.0);
  d8test::Check(c.ok && c.flights == 1 && c.landings == 0 && Near(c.total_run, 12.5) && Near(c.total_length, 12.5) && Near(c.slope, 0.08, 1e-12), "ramp plan: one flight has no landing: footprint equals the run");
  const RampPlan shortf = PlanRamp(0.1, 0.1, 0.5, 0.2);
  d8test::Check(shortf.ok && shortf.flights == 2 && shortf.landings == 1 && Near(shortf.run_per_flight, 0.5) && Near(shortf.total_run, 1.0) && Near(shortf.total_length, 1.2) && Near(shortf.slope, 0.1, 1e-12),
                "ramp plan: a flight limit of 0.5 m is a limit: rise 0.1 at 0.1 is 2 flights of 0.5 m, 1 landing, footprint 1.2 m");
  const RampPlan bad = PlanRamp(-1.0, 0.08, 7.0, 0.9);
  d8test::Check(!bad.ok && bad.flights == 0 && bad.landings == 0 && bad.total_run == 0.0 && bad.total_length == 0.0 && bad.slope == 0.0, "ramp plan: a negative rise is no plan and leaves every figure zero");
}

D8_EXTRA_TEST(Sq20R3RampCheckSaysWhatIsWrongAndKeepsItsTolerances) {
  const double ms = 1.0 / 12.0;
  const RampCheck steep = CheckRamp(0.46, 5.4, 2, ms, 9.0);
  d8test::Check(!steep.ok && steep.violations.size() == 1 && steep.violations[0] == "slope 0.08519 exceeds the maximum 0.08333", "ramp check: 0.46 over 5.4 says 'slope 0.08519 exceeds the maximum 0.08333'");
  const RampCheck lng = CheckRamp(0.45, 9.01, 1, ms, 9.0);
  d8test::Check(!lng.ok && lng.violations.size() == 1 && lng.violations[0] == "flight run 9.01 exceeds the maximum 9 before a landing", "ramp check: a 9.01 m flight says 'flight run 9.01 exceeds the maximum 9 before a landing'");
  const RampCheck both = CheckRamp(0.9, 9.5, 1, ms, 9.0);
  d8test::Check(!both.ok && both.violations.size() == 2 && both.violations[0] == "slope 0.09474 exceeds the maximum 0.08333" && both.violations[1] == "flight run 9.5 exceeds the maximum 9 before a landing",
                "ramp check: both limits broken give the slope text first and the run text second");
  const RampCheck norun = CheckRamp(0.1, 0.0, 1, ms, 9.0), noflight = CheckRamp(0.1, 5.0, 0, ms, 9.0);
  d8test::Check(!norun.ok && norun.violations.size() == 1 && norun.violations[0] == "a ramp needs a positive run and at least one flight" && !noflight.ok && noflight.violations.size() == 1 &&
                    noflight.violations[0] == "a ramp needs a positive run and at least one flight",
                "ramp check: no run and no flight give exactly the one message that says so");
  d8test::Check(CheckRamp(0.1, 0.0, 1, ms, 9.0).slope == 0.0 && Near(CheckRamp(0.45, 5.4, 2, ms, 9.0).slope, 0.45 / 5.4, 1e-15), "ramp check: the slope is rise over run; with no run it is not computed");
  const RampCheck shortrun = CheckRamp(0.01, 0.5, 1, 0.1, 9.0);
  d8test::Check(shortrun.ok && shortrun.violations.empty() && Near(shortrun.slope, 0.02, 1e-12), "ramp check: a flight of 0.5 m with slope 0.02 is within slope 0.1 and a 9 m limit: no violation");
  const double run = 5.4;
  d8test::Check(CheckRamp((ms + 5e-10) * run, run, 1, ms, 9.0).ok == false && CheckRamp((ms + 5e-13) * run, run, 1, ms, 9.0).ok == true, "ramp check: a slope 5e-10 over the limit is too steep; 5e-13 over is the limit");
  d8test::Check(CheckRamp(0.1, 9.0 + 5e-10, 1, 0.1, 9.0).ok && CheckRamp(0.1, 9.0 + 1e-9, 1, 0.1, 9.0).ok && !CheckRamp(0.1, 9.0 + 2e-9, 1, 0.1, 9.0).ok,
                "ramp check: a flight 5e-10 over the limit and one exactly 1e-9 over are within the allowance; 2e-9 over is too long");
}
