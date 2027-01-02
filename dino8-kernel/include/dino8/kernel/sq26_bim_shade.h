#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// SQ26 bim: dynamic shading groups and the fully open assumption for annual sunlight exposure. A group is a set of sensors behind one movable shading device; the
// device has states (for example closed, partly open, open), each with a visible transmittance and the hourly direct-sun illuminance the group's sensors then receive.
struct ShadeState {
  double transmittance = 1.0;                       // 0 .. 1
  std::vector<std::vector<double>> direct_lux;      // [index in ShadeGroup::sensors][hour]
};
struct ShadeGroup {
  std::string name;
  std::vector<int> sensors;                         // indices into the sensor list of the grid
  std::vector<ShadeState> states;
};
// The open state of a group: the state of the largest transmittance, the first one on a tie. -1 for a group without states or a transmittance outside 0..1.
int OpenStateOf(const ShadeGroup& g);

struct OpenShadingResult {
  bool ok = false;
  std::string error;
  std::vector<int> open_state;                      // per group
  std::vector<std::vector<double>> direct_lux;      // [sensor][hour] with every group in its open state
  double exposure_percent = 0;                      // annual sunlight exposure of that series
};
// Chooses the open state of every group, takes the direct illuminance of the group's sensors from that state (the other sensors keep their row of `static_direct_lux`),
// and computes the annual sunlight exposure (AnnualSunlightExposure of sq24_bim_climate.h) of the assembled series. `static_direct_lux` has one row per sensor.
// Refused: a group without states or with a transmittance outside 0..1, a sensor index outside the grid or in two groups, a state whose illuminance table does not have one
// row per group sensor with as many hours as the static rows have, inconsistent exposure input.
OpenShadingResult AnnualSunlightExposureOpenShading(const std::vector<ShadeGroup>& groups, const std::vector<std::vector<double>>& static_direct_lux, const std::vector<int>& occupied, const std::vector<double>& area, double lux, int hours);

}  // namespace dino8::kernel
