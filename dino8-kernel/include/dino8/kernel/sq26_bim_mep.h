#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// SQ26 bim: duct cross sections and connector flow shares (metres, cubic metres per second).

// Section properties of a duct. Round: d1 = diameter (d2 ignored). Rectangular: d1 = width, d2 = height. Flat oval (two half circles joined by straight
// sides): d1 = overall major dimension, d2 = minor dimension (the diameter of the ends), d1 >= d2.
//   round        A = pi d^2 / 4, P = pi d
//   rectangular  A = w h, P = 2 (w + h)
//   flat oval    A = pi b^2 / 4 + b (a - b), P = pi b + 2 (a - b)
// Hydraulic diameter Dh = 4 A / P. Equivalent circular diameter for equal friction and flow: round = d; rectangular De = 1.30 (w h)^0.625 / (w + h)^0.25;
// flat oval De = 1.55 A^0.625 / P^0.25 (the forms published in the ASHRAE Handbook, Fundamentals).
enum class DuctShape { Round, Rectangular, FlatOval };
struct DuctSection {
  bool ok = false;
  std::string error;
  double area = 0, perimeter = 0, hydraulic_diameter = 0, equivalent_diameter = 0;
};
// Refused: a dimension that is not positive (d2 is not read for a round duct), a flat oval whose major dimension is smaller than its minor one.
DuctSection ComputeDuctSection(DuctShape shape, double d1, double d2 = 0.0);
// Mean velocity Q / A of a flow in m3/s; -1 for a flow below 0 or a section that is not ok.
double DuctVelocity(double flow, const DuctSection& s);

// Flow shares of connectors: connector i takes total x factor_i / (sum of the factors). Refused: a negative total or factor, no factor, factors that
// sum to 0.
struct FlowSplit {
  bool ok = false;
  std::string error;
  std::vector<double> flows;
};
FlowSplit SplitFlowByFactors(double total_flow, const std::vector<double>& factors);

}  // namespace dino8::kernel
