// SQ26 bim: D8-GH-SPLITB-1605, "assuming fully open shading, that is choosing the open state of every dynamic shading group before the sunlight exposure is
// computed" (include/dino8/kernel/sq26_bim_shade.h, src/sq26_bim_shade.cpp). Oracle: hand counts of the hours at or above the lux level and the area sums, worked below.
#include <string>
#include <vector>

#include "dino8/kernel/sq26_bim_shade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
bool Near(double a, double b, double tol = 1e-9) { return a - b <= tol && b - a <= tol; }
ShadeState St(double t, std::vector<std::vector<double>> lux) {
  ShadeState s;
  s.transmittance = t;
  s.direct_lux = std::move(lux);
  return s;
}
}  // namespace

// Grid of 4 sensors, areas 1, 2, 3, 4, five occupied hours, 1000 lux for more than 2 hours.
// Static row of sensor 3: 1500 1500 1500 0 0 -> 3 hours: exposed. Group A (sensors 0 and 1), states in the order partly open 0.4, open 1.0, closed 0.0: open state 1.
//   partly open: sensor 0 {1000,1000,0,0,0} (2 hours), sensor 1 {1200,1200,1200,0,0} (3 hours); open: sensor 0 {2000,2000,2000,0,0} (3 hours), sensor 1
//   {900,900,900,900,900} (0 hours); closed: zeros.
// Group B (sensor 2): closed 0.0, open 0.8, other open 0.8 (a tie: the first of them, index 1): {1000,1000,1000,1000,0} (4 hours) against the later {0,0,0,0,0}.
// Open: sensor 0 exposed (area 1), sensor 1 not, sensor 2 exposed (3), sensor 3 exposed (4): (1 + 3 + 4)/10 = 80 percent. Taking the first state of A instead gives
// sensor 0 not exposed and sensor 1 exposed: (2 + 3 + 4)/10 = 90; taking the last state of A (closed): (3 + 4)/10 = 70.
D8_EXTRA_TEST(Sq26OpenShadingChoosesTheOpenStates) {
  ShadeGroup a;
  a.name = "A";
  a.sensors = {0, 1};
  a.states = {St(0.4, {{1000, 1000, 0, 0, 0}, {1200, 1200, 1200, 0, 0}}), St(1.0, {{2000, 2000, 2000, 0, 0}, {900, 900, 900, 900, 900}}), St(0.0, {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}})};
  ShadeGroup b;
  b.name = "B";
  b.sensors = {2};
  b.states = {St(0.0, {{0, 0, 0, 0, 0}}), St(0.8, {{1000, 1000, 1000, 1000, 0}}), St(0.8, {{0, 0, 0, 0, 0}})};
  // sensors 0..2 get their rows from the groups; their static rows are not read, but must exist (one row per sensor) with the hour count of the others
  const std::vector<std::vector<double>> stat5 = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {1500, 1500, 1500, 0, 0}};
  const std::vector<int> occ(5, 1);
  const std::vector<double> area = {1, 2, 3, 4};
  d8test::Check(OpenStateOf(a) == 1 && OpenStateOf(b) == 1, "open state: the largest transmittance (1.0 at index 1), the first one on a tie (0.8 at index 1, not 2)");
  const OpenShadingResult r = AnnualSunlightExposureOpenShading({a, b}, stat5, occ, area, 1000.0, 2);
  d8test::Check(r.ok && r.open_state.size() == 2 && r.open_state[0] == 1 && r.open_state[1] == 1, "open shading: both groups are taken in state 1");
  d8test::Check(r.ok && Near(r.exposure_percent, 80.0), "open shading: sensors 0, 2 and 3 are exposed: (1 + 3 + 4) / 10 = 80 percent");
  d8test::Check(r.ok && r.direct_lux.size() == 4 && r.direct_lux[0][0] == 2000 && r.direct_lux[0][3] == 0 && r.direct_lux[1][4] == 900 && r.direct_lux[2][3] == 1000 && r.direct_lux[3][2] == 1500, "open shading: the assembled series holds the open-state rows of the grouped sensors and the static row of the others");
  // negative controls: the answer differs when another state is taken
  ShadeGroup a_first = a;
  a_first.states = {a.states[0]};
  ShadeGroup a_last = a;
  a_last.states = {a.states[2]};
  d8test::Check(Near(AnnualSunlightExposureOpenShading({a_first, b}, stat5, occ, area, 1000.0, 2).exposure_percent, 90.0) && Near(AnnualSunlightExposureOpenShading({a_last, b}, stat5, occ, area, 1000.0, 2).exposure_percent, 70.0), "open shading: the partly open state alone gives 90 percent and the closed state alone 70");
  // groups are optional
  const OpenShadingResult none = AnnualSunlightExposureOpenShading({}, stat5, occ, area, 1000.0, 2);
  d8test::Check(none.ok && none.open_state.empty() && Near(none.exposure_percent, 40.0), "open shading: with no group only the static sensor 3 is exposed (4 / 10)");
  // the order of the states does not matter, only the transmittance
  ShadeGroup a_rot = a;
  a_rot.states = {a.states[2], a.states[0], a.states[1]};
  d8test::Check(OpenStateOf(a_rot) == 2 && Near(AnnualSunlightExposureOpenShading({a_rot, b}, stat5, occ, area, 1000.0, 2).exposure_percent, 80.0), "open shading: the open state is found wherever it is listed");
  ShadeGroup one;
  one.sensors = {0};
  one.states = {St(0.0, {{1000, 1000, 1000, 1000, 1000}})};
  d8test::Check(OpenStateOf(one) == 0 && Near(AnnualSunlightExposureOpenShading({one}, stat5, occ, area, 1000.0, 2).exposure_percent, 50.0), "open shading: a group with a single state (even a closed one) uses it: sensors 0 and 3 exposed, 5 / 10");
  ShadeGroup edge = one;
  edge.states = {St(0.0, {{1000, 1000, 1000, 1000, 1000}}), St(1.0, {{0, 0, 0, 0, 0}})};
  ShadeGroup edge2 = one;
  edge2.states = {St(1.0, {{0, 0, 0, 0, 0}}), St(0.0, {{1000, 1000, 1000, 1000, 1000}})};
  d8test::Check(OpenStateOf(edge) == 1 && OpenStateOf(edge2) == 0, "open state: transmittance 0 and 1 are both inside the range");
  // refusals
  ShadeGroup empty;
  empty.sensors = {0};
  ShadeGroup badt = a;
  badt.states[1].transmittance = 1.5;
  ShadeGroup badt2 = a;
  badt2.states[0].transmittance = -0.1;
  d8test::Check(OpenStateOf(empty) == -1 && OpenStateOf(badt) == -1 && OpenStateOf(badt2) == -1, "open state: no states, a transmittance of 1.5 or -0.1 gives -1");
  ShadeGroup oob = b;
  oob.sensors = {7};
  ShadeGroup neg = b;
  neg.sensors = {-1};
  ShadeGroup dup = b;
  dup.sensors = {1};
  ShadeGroup rows = a;
  rows.states[1].direct_lux.pop_back();
  ShadeGroup hrs = b;
  hrs.states[1].direct_lux[0].pop_back();
  const OpenShadingResult e0 = AnnualSunlightExposureOpenShading({empty}, stat5, occ, area, 1000.0, 2);
  const OpenShadingResult e1 = AnnualSunlightExposureOpenShading({badt}, stat5, occ, area, 1000.0, 2);
  const OpenShadingResult e2 = AnnualSunlightExposureOpenShading({oob}, stat5, occ, area, 1000.0, 2);
  const OpenShadingResult e3 = AnnualSunlightExposureOpenShading({neg}, stat5, occ, area, 1000.0, 2);
  const OpenShadingResult e4 = AnnualSunlightExposureOpenShading({a, dup}, stat5, occ, area, 1000.0, 2);
  const OpenShadingResult e5 = AnnualSunlightExposureOpenShading({rows}, stat5, occ, area, 1000.0, 2);
  const OpenShadingResult e6 = AnnualSunlightExposureOpenShading({hrs}, stat5, occ, area, 1000.0, 2);
  const OpenShadingResult e7 = AnnualSunlightExposureOpenShading({a, b}, stat5, occ, {1, 2, 3}, 1000.0, 2);
  d8test::Check(!e0.ok && !e1.ok && !e2.ok && !e3.ok && !e4.ok && !e5.ok && !e6.ok && !e7.ok && e0.open_state.empty() && e7.open_state.empty() && e7.direct_lux.empty(), "open shading refused: no states, bad transmittance, sensor outside the grid or negative, a sensor in two groups, a wrong row count, a wrong hour count, mismatched areas");
  d8test::Check(!e0.error.empty() && e0.error == e1.error && e2.error == e3.error && e0.error != e2.error && e2.error != e4.error && e4.error != e5.error && e5.error != e6.error && e6.error != e7.error && e0.error != e7.error, "open shading: the refusals carry messages: no states and bad transmittance share one, the two sensor-index refusals share one, the rest differ");
  // static rows of different lengths: the hours of the first row are taken as the grid's hours
  const std::vector<std::vector<double>> ragged = {{0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {1500, 1500, 1500, 0, 0}};
  const OpenShadingResult e8 = AnnualSunlightExposureOpenShading({b}, ragged, occ, area, 1000.0, 2);
  d8test::Check(!e8.ok && e8.error == "group 0: the illuminance rows must have as many hours as the static rows", "open shading refused: a group state of 5 hours against a first static row of 4 hours");
  d8test::Check(e0.error == "group 0 has no states or a transmittance outside 0 to 1" && e2.error == "group 0: a sensor index is outside the grid" && e4.error == "a sensor belongs to two groups" && e5.error == "group 0: the open state needs one illuminance row per sensor" && e6.error == "group 0: the illuminance rows must have as many hours as the static rows" && e7.error == "the exposure input is inconsistent", "open shading: the exact messages");
  d8test::Check(e4.error.find("two groups") != std::string::npos && e2.error.find("outside the grid") != std::string::npos, "open shading: the messages name the problem");
}
