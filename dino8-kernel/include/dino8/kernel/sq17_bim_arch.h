#pragma once

// Architectural closed forms: radial arrays, sloped planes (ceiling by slope arrow or edge heights, slab by edge angle or axis pitch), exposed
// surface area, thermal transmittance with surface resistances and a manual override, space volume between an upper and a lower level,
// building height from floor count and floor height. Metres, degrees where named, square metres, no geometry kernel.
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::sq17 {

struct P2 {
  double x = 0, y = 0;
};

// ---- radial array ------------------------------------------------------------------------------------------------------
// The original plus copies placed at k x step around the centre (counter-clockwise for a positive angle). count includes the original.
// Last: the angle is the sweep to the last member: step = angle / (count - 1), except a full circle (|angle| == 360) where the last member would land on the
// original, so step = angle / count. Second: the angle is the step between neighbouring members.
enum class ArrayAngleMode { Last, Second };
struct RadialMember {
  double rotation_deg = 0;       // rotation of this member relative to the original
  std::vector<P2> points;        // the shape of this member
};
struct RadialArrayResult {
  bool ok = false;
  std::string error;
  double step_deg = 0;
  std::vector<RadialMember> members;  // members[0] is the original
};
RadialArrayResult RadialArray(const std::vector<P2>& shape, P2 centre, double angle_deg, int count, ArrayAngleMode mode);

// ---- sloped planes -----------------------------------------------------------------------------------------------------
// z = a x + b y + c over the plan.
struct SlopePlane {
  bool ok = false;
  std::string error;
  double a = 0, b = 0, c = 0;
  double HeightAt(double x, double y) const { return a * x + b * y + c; }
  double Gradient() const;            // rise per unit run, steepest direction
  double AngleDeg() const;            // atan(gradient)
  double AreaFactor() const;          // true surface area / plan area = sqrt(1 + a^2 + b^2)
};
// Slope arrow: from tail to head in plan; the height at the tail and at the head (the plane is constant across the arrow). Zero length refused.
SlopePlane SlopeFromArrow(P2 tail, P2 head, double tail_height, double head_height);
// Slope arrow given by the height at the tail and the slope (rise over run, may be negative) along the arrow.
SlopePlane SlopeFromArrowSlope(P2 tail, P2 head, double tail_height, double slope);
// Heights given at the vertices of a boundary: the plane through them; refused when fewer than 3, when all are collinear in plan, or when a vertex lies
// more than `tolerance` away vertically from the plane through the first three non-collinear ones.
SlopePlane SlopeFromVertexHeights(const std::vector<P2>& pts, const std::vector<double>& heights, double tolerance);
// A plane through a line (axis) at height z0, rising by tan(angle) per unit distance measured perpendicular to the axis, on the side the unit normal
// (left of the direction from a to b) points to; a negative angle falls on that side. |angle| must be below 90 degrees.
SlopePlane SlopeFromAxisPitch(P2 a, P2 b, double z0, double pitch_deg);
// Edge angle: the same plane with the axis along the edge and the slab rising into the side of the interior point `inside`.
SlopePlane SlopeFromEdgeAngle(P2 edge_a, P2 edge_b, double edge_height, double angle_deg, P2 inside);
double PolygonPlanArea(const std::vector<P2>& poly);
double PolygonSurfaceArea(const std::vector<P2>& poly, const SlopePlane& plane);

// ---- exposed area ------------------------------------------------------------------------------------------------------
struct Rect {
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // corners, x0 < x1 and y0 < y1
};
struct SurfaceFace {
  std::string material;
  Rect face;                  // in the face's own plane coordinates
  std::vector<Rect> covers;   // parts covered by other elements, same coordinates, may overlap each other and stick out of the face
};
// The face area minus the area of the union of the covers clipped to the face; negative inputs (a rectangle with x1 <= x0 or y1 <= y0) are refused by ok = false.
struct ExposedResult {
  bool ok = false;
  double gross = 0, covered = 0, exposed = 0;
};
ExposedResult ExposedArea(const SurfaceFace& f);
struct MaterialArea {
  std::string material;
  double gross = 0, exposed = 0;
};
// Totals per material in order of first appearance; nothing when any face is invalid.
std::vector<MaterialArea> ExposedByMaterial(const std::vector<SurfaceFace>& faces, bool* ok = nullptr);

// ---- thermal transmittance -------------------------------------------------------------------------------------------
enum class HeatFlow { Horizontal, Upward, Downward };
struct ThermalSkin {
  double thickness = 0;        // m
  double conductivity = 0;     // W/(m K)
  double density = 0;          // kg/m3
  double heat_capacity = 0;    // J/(kg K)
};
struct ThermalSpec {
  std::vector<ThermalSkin> skins;       // from outside to inside
  HeatFlow flow = HeatFlow::Horizontal;
  std::optional<double> override_u;     // manual U-value, W/(m2 K), replaces the calculation when set
  bool report_r = false;                // the headline value is R instead of U
};
struct ThermalOutput {
  bool ok = false;
  std::string error;
  double r_layers = 0, r_si = 0, r_se = 0, r_total = 0, u_value = 0;
  double headline = 0;          // R when report_r, else U
  bool overridden = false;
  double areal_heat_capacity = 0, mass_per_area = 0;   // J/(m2 K), kg/m2 (from the skin data, unaffected by the override)
};
// ISO 6946 surface resistances: R_se = 0.04; R_si = 0.13 (horizontal), 0.10 (upward), 0.17 (downward), m2 K/W.
ThermalOutput ThermalFromSkins(const ThermalSpec& spec);

// ---- space volume ------------------------------------------------------------------------------------------------------
struct SpaceExtent {
  double area = 0;
  double base_level = 0, base_offset = 0;     // elevation of the lower level, offset of the space above it
  double upper_level = 0, upper_offset = 0;   // elevation of the level the space extends up to, offset from it (may be negative)
};
// height = (upper_level + upper_offset) - (base_level + base_offset), volume = area x height; refused when the area is negative or the height not positive.
struct SpaceVolume {
  bool ok = false;
  double height = 0, volume = 0;
};
SpaceVolume ComputeSpaceVolume(const SpaceExtent& s);

// ---- building height ---------------------------------------------------------------------------------------------------
struct BuildingHeight {
  int floors = 1;
  double floor_height = 3.0;
  double height = 3.0;   // always floors x floor_height
};
BuildingHeight BuildingFromFloors(int floors, double floor_height);   // floors < 1 or floor_height <= 0: floors 0 as "invalid"
// Typing the height directly drives the floors: floors = the whole number nearest to height / floor_height (at least 1), and the floor height becomes
// height / floors so that floors x floor_height equals the typed height.
BuildingHeight BuildingFromHeight(double height, double floor_height);

}  // namespace dino8::kernel::sq17
