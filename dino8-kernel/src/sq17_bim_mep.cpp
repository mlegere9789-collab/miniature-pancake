#include "dino8/kernel/sq17_bim_mep.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::sq17 {

namespace {
constexpr double kPi = 3.14159265358979323846;

// Colebrook: 1/sqrt(f) = -2 log10(eps/(3.7 Dh) + 2.51/(Re sqrt(f))), fixed-point iteration on x = 1/sqrt(f).
double DarcyFactor(double re, double rel) {
  if (re < 2300.0) return 64.0 / re;
  double x = 7.0;
  for (int i = 0; i < 200; ++i) {
    const double nx = -2.0 * std::log10(rel / 3.7 + 2.51 * x / re);
    if (std::fabs(nx - x) < 1e-14) { x = nx; break; }
    x = nx;
  }
  return 1.0 / (x * x);
}
}  // namespace

DuctSizingResult QualifyingDuctSizes(double flow, const std::vector<DuctSize>& sizes, const DuctCriteria& cr, const AirProps& air) {
  DuctSizingResult r;
  if (!(flow > 0) || !(air.density > 0) || !(air.viscosity > 0) || !(air.roughness >= 0)) { r.error = "flow, density and viscosity must be positive"; return r; }
  if (!(cr.tolerance >= 0)) { r.error = "the tolerance must not be negative"; return r; }
  for (const DuctSize& s : sizes)
    if (!(s.width > 0) || (!s.round && !(s.height > 0))) { r.error = "every size must be positive"; return r; }
  if ((cr.use_friction && !(cr.max_friction > 0)) || (cr.use_velocity && !(cr.max_velocity > 0)) || (cr.use_aspect && !(cr.max_aspect >= 1.0))) {
    r.error = "an active limit must be positive and an aspect ratio limit at least 1";
    return r;
  }
  for (size_t i = 0; i < sizes.size(); ++i) {
    const DuctSize& s = sizes[i];
    if (s.width < cr.min_width || s.width > cr.max_width) continue;
    if (!s.round && (s.height < cr.min_height || s.height > cr.max_height)) continue;
    DuctCandidate c;
    c.index = static_cast<int>(i);
    c.size = s;
    double area, dh;
    if (s.round) {
      area = kPi * s.width * s.width / 4.0;
      dh = s.width;
      c.aspect = 1.0;
    } else {
      area = s.width * s.height;
      dh = 2.0 * s.width * s.height / (s.width + s.height);
      c.aspect = std::max(s.width, s.height) / std::min(s.width, s.height);
    }
    c.velocity = flow / area;
    const double re = air.density * c.velocity * dh / air.viscosity;
    const double f = DarcyFactor(re, air.roughness / dh);
    c.friction = f / dh * air.density * c.velocity * c.velocity / 2.0;
    const double lim = 1.0 + cr.tolerance;
    if (cr.use_friction && c.friction > cr.max_friction * lim) continue;
    if (cr.use_velocity && c.velocity > cr.max_velocity * lim) continue;
    if (cr.use_aspect && c.aspect > cr.max_aspect * lim) continue;
    r.sizes.push_back(c);
  }
  r.ok = true;
  return r;
}

bool ApplyDuctSize(const DuctSizingResult& list, int index, DuctSize& duct) {
  for (const DuctCandidate& c : list.sizes)
    if (c.index == index) {
      duct = c.size;
      return true;
    }
  return false;
}

}  // namespace dino8::kernel::sq17
