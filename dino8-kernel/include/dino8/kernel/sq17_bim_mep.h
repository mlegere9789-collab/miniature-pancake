#pragma once

// Duct sizing criteria (friction rate, velocity, aspect ratio, tolerance and size limits). Plain numbers in SI units (metres, seconds,
// pascals, kilograms per cubic metre), no geometry kernel.
#include <string>
#include <vector>

namespace dino8::kernel::sq17 {

struct DuctSize {
  double width = 0;    // rectangular: width; round: the diameter
  double height = 0;   // rectangular: height; ignored for a round duct
  bool round = false;
};
struct AirProps {
  double density = 1.204;          // kg/m3
  double viscosity = 1.825e-5;     // Pa s, dynamic
  double roughness = 9.0e-5;       // m, absolute wall roughness
};
struct DuctCriteria {
  bool use_friction = false;
  double max_friction = 0;         // Pa per metre of duct
  bool use_velocity = false;
  double max_velocity = 0;         // m/s
  bool use_aspect = false;
  double max_aspect = 0;           // longer side over shorter side (>= 1)
  double tolerance = 0;            // tolerance slider: a limit may be exceeded by this share (>= 0)
  double min_width = 0, max_width = 1e9;    // size limits on the width (diameter of a round duct), inclusive
  double min_height = 0, max_height = 1e9;  // size limits on the height, inclusive, rectangular ducts only
};
struct DuctCandidate {
  int index = 0;             // position in the list of sizes
  DuctSize size;
  double velocity = 0, friction = 0, aspect = 1;
};
struct DuctSizingResult {
  bool ok = false;
  std::string error;
  std::vector<DuctCandidate> sizes;  // the sizes that pass every active criterion and limit, in the order given
};
// velocity = Q / area; hydraulic diameter Dh = 4 area / perimeter; Re = rho v Dh / mu; Darcy friction factor (64/Re below Re 2300, otherwise the
// Colebrook equation solved to convergence); friction rate = f / Dh x rho v^2 / 2 (Pa/m). A size qualifies when it lies within the size limits and each
// active criterion value is at most limit x (1 + tolerance). Round ducts have aspect ratio 1 and ignore the height limits.
DuctSizingResult QualifyingDuctSizes(double flow, const std::vector<DuctSize>& sizes, const DuctCriteria& criteria, const AirProps& air = AirProps());
// Applying a size: only a listed qualifying size can be applied (by its index in the original list).
bool ApplyDuctSize(const DuctSizingResult& list, int index, DuctSize& duct);

}  // namespace dino8::kernel::sq17
