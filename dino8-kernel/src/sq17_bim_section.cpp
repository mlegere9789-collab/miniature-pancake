#include "dino8/kernel/sq17_bim_section.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::sq17 {

SectionProps RouteSectionProperties(const RouteSection& s) {
  SectionProps p;
  const double pi = 3.14159265358979323846;
  if (!(s.width > 0.0) || (s.shape != RouteShape::Round && !(s.height > 0.0))) { p.error = "the section sizes must be positive"; return p; }
  if (s.shape == RouteShape::Round) {
    p.area = pi * s.width * s.width / 4.0;
    p.perimeter = pi * s.width;
  } else if (s.shape == RouteShape::Rectangular) {
    p.area = s.width * s.height;
    p.perimeter = 2.0 * (s.width + s.height);
  } else {
    const double lg = std::max(s.width, s.height), sh = std::min(s.width, s.height);
    p.area = (lg - sh) * sh + pi * sh * sh / 4.0;
    p.perimeter = 2.0 * (lg - sh) + pi * sh;
  }
  p.hydraulic_diameter = 4.0 * p.area / p.perimeter;
  p.equal_area_diameter = std::sqrt(4.0 * p.area / pi);
  p.ok = true;
  return p;
}

}  // namespace dino8::kernel::sq17
