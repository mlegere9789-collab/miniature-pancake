#pragma once

// Stair type limits: the maximum riser height decides how many risers a stair needs for a given total rise, and the minimum run width limits the width of
// every run. Metres. Standard library only.
#include <string>
#include <vector>

namespace dino8::kernel::sq17 {

struct StairType {
  double max_riser_height = 0.19;   // m, a riser may be at most this high (inclusive)
  double min_run_width = 1.0;       // m, every run must be at least this wide (inclusive, within 1e-9)
};
struct RiserLayout {
  bool ok = false;
  std::string error;
  int risers = 0;
  double riser_height = 0;          // total rise / risers
};
// The fewest equal risers whose height does not exceed the type's maximum: risers = ceil(total_rise / max_riser_height), where a quotient within 1e-9 of a whole
// number counts as that number. Refused for a total rise or a maximum that is not positive.
RiserLayout LayoutRisers(const StairType& type, double total_rise);
// Indices of the runs narrower than the type's minimum run width (a run exactly as wide as the minimum is fine). A width that is not positive is narrower.
std::vector<int> RunsBelowMinimumWidth(const StairType& type, const std::vector<double>& run_widths);

}  // namespace dino8::kernel::sq17
