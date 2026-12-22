#include "dino8/kernel/sq26_bim_shade.h"

#include "dino8/kernel/sq24_bim_climate.h"

namespace dino8::kernel {

int OpenStateOf(const ShadeGroup& g) {
  int best = -1;
  for (size_t i = 0; i < g.states.size(); ++i) {
    const double t = g.states[i].transmittance;
    if (!(t >= 0.0 && t <= 1.0)) return -1;
    if (best < 0 || t > g.states[static_cast<size_t>(best)].transmittance) best = static_cast<int>(i);
  }
  return best;
}

OpenShadingResult AnnualSunlightExposureOpenShading(const std::vector<ShadeGroup>& groups, const std::vector<std::vector<double>>& static_direct_lux, const std::vector<int>& occupied, const std::vector<double>& area, double lux, int hours) {
  OpenShadingResult r;
  const size_t n_sensors = static_direct_lux.size();
  const size_t n_hours = n_sensors ? static_direct_lux[0].size() : 0;
  std::vector<int> owner(n_sensors, -1);
  std::vector<std::vector<double>> assembled = static_direct_lux;
  for (size_t g = 0; g < groups.size(); ++g) {
    const ShadeGroup& grp = groups[g];
    const int open = OpenStateOf(grp);
    if (open < 0) {
      r.error = "group " + std::to_string(g) + " has no states or a transmittance outside 0 to 1";
      return r;
    }
    const ShadeState& st = grp.states[static_cast<size_t>(open)];
    if (st.direct_lux.size() != grp.sensors.size()) {
      r.error = "group " + std::to_string(g) + ": the open state needs one illuminance row per sensor";
      return r;
    }
    for (size_t k = 0; k < grp.sensors.size(); ++k) {
      const int s = grp.sensors[k];
      if (static_cast<size_t>(s) >= n_sensors) {  // a negative index wraps to a huge value and is refused too
        r.error = "group " + std::to_string(g) + ": a sensor index is outside the grid";
        return r;
      }
      if (owner[static_cast<size_t>(s)] >= 0) {
        r.error = "a sensor belongs to two groups";
        return r;
      }
      if (st.direct_lux[k].size() != n_hours) {
        r.error = "group " + std::to_string(g) + ": the illuminance rows must have as many hours as the static rows";
        return r;
      }
      owner[static_cast<size_t>(s)] = static_cast<int>(g);
      assembled[static_cast<size_t>(s)] = st.direct_lux[k];
    }
    r.open_state.push_back(open);
  }
  const double ase = AnnualSunlightExposure(assembled, occupied, area, lux, hours);
  if (ase < 0.0) {
    r.error = "the exposure input is inconsistent";
    r.open_state.clear();
    return r;
  }
  r.direct_lux = assembled;
  r.exposure_percent = ase;
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel
