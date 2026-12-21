// SQ21 bim: pressure loss report of a duct or pipe system (header only). Written from the Darcy-Weisbach equation, the hydraulic diameter
// of a rectangular section and the loss coefficient form K x rho v^2 / 2; the friction factor comes from the kernel's Colebrook-White
// solver (bim3_calc.h) and is checked in the tests against a separate solver.
#pragma once

#include <cmath>
#include <vector>

#include "dino8/kernel/bim3_calc.h"

namespace dino8 {
namespace kernel {
namespace sq21 {

// The sections of a system form a forest: `parent` is the index of the upstream section (-1 for the first section of a system, and an
// index smaller than the section's own otherwise). A section is round (diameter) or, when `width` > 0, rectangular (width x height; the
// friction uses the hydraulic diameter 4 A / P = 2 w h / (w + h) and the velocity uses the free area w h).
struct LossSection {
  int parent = -1;
  double flow = 0;       // m3/s
  double diameter = 0;   // round
  double width = 0, height = 0;  // rectangular when width > 0
  double length = 0;
  double roughness = 0;  // absolute roughness, m
  double sum_k = 0;      // sum of the loss coefficients of the fittings in the section
};
struct SectionLossBreakdown {
  double velocity = 0, reynolds = 0, friction_factor = 0;
  double friction_loss = 0;  // Pa: f L / D x rho v^2 / 2
  double fitting_loss = 0;   // Pa: K x rho v^2 / 2
  double total = 0;
};
struct PathLoss {
  std::vector<int> sections;  // from the first section of the path to its end
  double friction = 0, fittings = 0, total = 0;
};
struct PressureLossReport {
  bool ok = false;
  std::vector<SectionLossBreakdown> sections;
  std::vector<PathLoss> paths;  // one per end section (a section nothing hangs on), in the order of the end sections
  int critical = -1;            // the path of the largest total loss (the first one on a tie)
};
inline PressureLossReport BuildPressureLossReport(const std::vector<LossSection>& sec, const bim3::Fluid& fl) {
  PressureLossReport rep;
  const int n = static_cast<int>(sec.size());
  if (n == 0 || !(fl.rho > 0) || !(fl.mu > 0)) return rep;
  std::vector<bool> has_child(static_cast<size_t>(n), false);
  for (int i = 0; i < n; ++i) {
    const LossSection& s = sec[static_cast<size_t>(i)];
    const bool rect = s.width > 0;
    if (s.parent < -1 || s.parent >= i) return PressureLossReport();
    if (!(s.flow > 0) || !(s.length >= 0) || !(s.roughness >= 0) || !(s.sum_k >= 0)) return PressureLossReport();
    if (rect ? !(s.height > 0) : !(s.diameter > 0)) return PressureLossReport();
    if (s.parent >= 0) has_child[static_cast<size_t>(s.parent)] = true;
    const double area = rect ? s.width * s.height : bim3::CircleArea(s.diameter);
    const double dh = rect ? 2.0 * s.width * s.height / (s.width + s.height) : s.diameter;
    SectionLossBreakdown b;
    b.velocity = s.flow / area;
    b.reynolds = fl.rho * b.velocity * dh / fl.mu;
    b.friction_factor = bim3::DarcyFriction(b.reynolds, s.roughness / dh);
    const double dyn = 0.5 * fl.rho * b.velocity * b.velocity;
    b.friction_loss = b.friction_factor * s.length / dh * dyn;
    b.fitting_loss = s.sum_k * dyn;
    b.total = b.friction_loss + b.fitting_loss;
    rep.sections.push_back(b);
  }
  for (int i = 0; i < n; ++i) {
    if (has_child[static_cast<size_t>(i)]) continue;
    PathLoss p;
    for (int k = i; k >= 0; k = sec[static_cast<size_t>(k)].parent) p.sections.insert(p.sections.begin(), k);
    for (int k : p.sections) {
      p.friction += rep.sections[static_cast<size_t>(k)].friction_loss;
      p.fittings += rep.sections[static_cast<size_t>(k)].fitting_loss;
    }
    p.total = p.friction + p.fittings;
    rep.paths.push_back(p);
    if (rep.critical < 0 || p.total > rep.paths[static_cast<size_t>(rep.critical)].total) rep.critical = static_cast<int>(rep.paths.size()) - 1;
  }
  rep.ok = true;
  return rep;
}

}  // namespace sq21
}  // namespace kernel
}  // namespace dino8
