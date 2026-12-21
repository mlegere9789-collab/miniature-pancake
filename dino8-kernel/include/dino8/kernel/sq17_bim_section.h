#pragma once

// Cross sections of a duct or pipe route: round, rectangular or oval (flat oval with semicircular ends). Metres. Standard library only.
#include <string>

namespace dino8::kernel::sq17 {

enum class RouteShape { Round, Rectangular, Oval };
struct RouteSection {
  RouteShape shape = RouteShape::Round;
  double width = 0;    // round: the diameter; otherwise the overall width
  double height = 0;   // ignored for a round section; otherwise the overall height
};
struct SectionProps {
  bool ok = false;
  std::string error;
  double area = 0;                 // m2
  double perimeter = 0;            // m
  double hydraulic_diameter = 0;   // 4 area / perimeter
  double equal_area_diameter = 0;  // diameter of the round section with the same area
};
// Round: area pi d^2/4, perimeter pi d. Rectangular: area w h, perimeter 2 (w + h). Oval: with L the longer and S the shorter overall side, area (L - S) S + pi S^2/4 and perimeter
// 2 (L - S) + pi S (a straight part of length L - S between two half circles of diameter S; a square oval is a circle), whichever way it lies. A size that is not positive is refused.
SectionProps RouteSectionProperties(const RouteSection& s);

}  // namespace dino8::kernel::sq17
