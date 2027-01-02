#pragma once

// SQ19 drafting: plotting lineweights (header only, namespace dino8::kernel::cad2d::sq19).
// A layout has the option "scale lineweights": off (the start), every line is plotted at its assigned width; on, the width is multiplied by the plot scale of the layout, the paper
// length of one drawing unit (a plot scale "p:d" is p paper units to d drawing units, so the factor is p/d: 1:2 halves and 2:1 doubles). A scale of FIT has no fixed ratio, so
// lineweights keep their width. Widths are in hundredths of a millimetre as stored and in millimetres on paper.

#include <string>

#include "dino8/kernel/cad2d_sq14_plot.h"

namespace dino8::kernel::cad2d::sq19 {

struct LayoutPlotOptions {
  std::string plot_scale = "1:1";
  bool scale_lineweights = false;
};

// The plotted width in millimetres of a line of `hundredths` (0 or more) under the layout's options. False for a negative weight (ByLayer and the like must be resolved first) or a
// plot scale that is not "p:d" or FIT.
inline bool PlottedLineWidthMm(const LayoutPlotOptions& o, int hundredths, double& mm) {
  double drawing_per_paper = 0;
  if (hundredths < 0 || !sq14::ParsePlotScale(o.plot_scale, drawing_per_paper)) return false;
  mm = hundredths / 100.0;
  if (o.scale_lineweights && drawing_per_paper > 0) mm /= drawing_per_paper;
  return true;
}

}  // namespace dino8::kernel::cad2d::sq19
