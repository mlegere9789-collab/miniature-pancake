#include "dino8/kernel/sq26_bim_mep.h"

#include <cmath>

namespace dino8::kernel {

DuctSection ComputeDuctSection(DuctShape shape, double d1, double d2) {
  DuctSection s;
  const double pi = 3.14159265358979323846;
  if (!(d1 > 0.0)) {
    s.error = "the first dimension must be positive";
    return s;
  }
  if (shape == DuctShape::Round) {
    s.area = pi * d1 * d1 / 4.0;
    s.perimeter = pi * d1;
    s.equivalent_diameter = d1;
  } else {
    if (!(d2 > 0.0)) {
      s.error = "the second dimension must be positive";
      return s;
    }
    if (shape == DuctShape::Rectangular) {
      s.area = d1 * d2;
      s.perimeter = 2.0 * (d1 + d2);
      s.equivalent_diameter = 1.30 * std::pow(d1 * d2, 0.625) / std::pow(d1 + d2, 0.25);
    } else {
      if (d1 < d2) {
        s.error = "the major dimension of a flat oval must not be smaller than its minor dimension";
        return s;
      }
      s.area = pi * d2 * d2 / 4.0 + d2 * (d1 - d2);
      s.perimeter = pi * d2 + 2.0 * (d1 - d2);
      s.equivalent_diameter = 1.55 * std::pow(s.area, 0.625) / std::pow(s.perimeter, 0.25);
    }
  }
  s.hydraulic_diameter = 4.0 * s.area / s.perimeter;
  s.ok = true;
  return s;
}

double DuctVelocity(double flow, const DuctSection& s) {
  if (!s.ok || !(flow >= 0.0)) return -1.0;
  return flow / s.area;
}

FlowSplit SplitFlowByFactors(double total_flow, const std::vector<double>& factors) {
  FlowSplit r;
  if (!(total_flow >= 0.0)) {
    r.error = "the total flow must not be negative";
    return r;
  }
  if (factors.empty()) {
    r.error = "no connector";
    return r;
  }
  double sum = 0.0;
  for (double f : factors) {
    if (!(f >= 0.0)) {
      r.error = "a flow factor is negative";
      return r;
    }
    sum += f;
  }
  if (!(sum > 0.0)) {
    r.error = "the flow factors sum to zero";
    return r;
  }
  for (double f : factors) r.flows.push_back(total_flow * f / sum);
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel
