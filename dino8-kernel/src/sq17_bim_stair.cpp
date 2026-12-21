#include "dino8/kernel/sq17_bim_stair.h"

#include <cmath>

namespace dino8::kernel::sq17 {

RiserLayout LayoutRisers(const StairType& type, double total_rise) {
  RiserLayout r;
  if (!(total_rise > 0.0) || !(type.max_riser_height > 0.0)) { r.error = "the total rise and the maximum riser height must be positive"; return r; }
  const double q = total_rise / type.max_riser_height;
  const double nearest = std::floor(q + 0.5);
  r.risers = static_cast<int>(std::fabs(q - nearest) < 1e-9 ? nearest : std::ceil(q));
  r.riser_height = total_rise / r.risers;
  r.ok = true;
  return r;
}

std::vector<int> RunsBelowMinimumWidth(const StairType& type, const std::vector<double>& run_widths) {
  std::vector<int> out;
  for (size_t i = 0; i < run_widths.size(); ++i)
    if (!(run_widths[i] >= type.min_run_width - 1e-9)) out.push_back(static_cast<int>(i));
  return out;
}

}  // namespace dino8::kernel::sq17
