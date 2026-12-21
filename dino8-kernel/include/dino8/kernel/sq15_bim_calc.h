#pragma once

// Closed-form BIM calculations: grid and beam-system layout rules, duct and pipe insulation and lining, drainage slope rules, the
// selectable pipe-slope list, fixture-unit flow and pipe sizing, rebar bend geometry and per-level mass floor quantities. Plain
// numbers in one consistent unit system (metres, square metres, cubic metres, kilograms, seconds, Watts) and no geometry kernel.
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::sq15 {

// ---------------------------------------------------------------------------------------------------------------------------
// Layout rules along a length (curtain grids, beam systems).
enum class GridRule { None, FixedDistance, FixedNumber, MaxSpacing };
enum class GridJustify { Beginning, Center, End };
struct GridSpec {
  GridRule rule = GridRule::None;
  double value = 0;  // FixedDistance: spacing; FixedNumber: number of equal panels (an integer >= 1); MaxSpacing: the largest panel width
  GridJustify justify = GridJustify::Beginning;  // FixedDistance only
  double offset = 0;  // FixedDistance only: shifts the pattern from its reference (beginning: towards the end, end: towards the beginning, centre: towards the end)
  double angle_deg = 0;  // lean of every line from the perpendicular, positive towards increasing length, strictly between -90 and 90
};
struct GridLine {
  double base = 0;  // station along the length where the line meets the bottom
  double top = 0;   // station at the given height: base + height * tan(angle)
};
struct GridResult {
  bool ok = false;
  std::string error;
  std::vector<GridLine> lines;  // interior lines, ascending by base; never at 0 or at the length
  std::vector<double> panels;   // widths along the bottom edge between 0, the lines and the length
};
// FixedDistance: the pattern reference + k * distance (k any integer) is kept where it falls strictly inside (0, length); the reference is the
// start plus the offset (Beginning), the end minus the offset (End), or the middle plus the offset (Center). FixedNumber: n equal panels. MaxSpacing: the
// fewest equal panels that are no wider than the value. None: no interior line.
GridResult CurtainGridLines(double length, double height, const GridSpec& spec);

enum class BeamRule { FixedDistance, FixedNumber, MaxSpacing, ClearSpacing };
struct BeamLayout {
  bool ok = false;
  std::string error;
  std::vector<double> centres;  // beam centre stations across the span, ascending, never on the boundary
  double pitch = 0;             // centre to centre distance (0 for fewer than two beams)
};
// FixedDistance: centres at d, 2d, ... strictly inside the span. FixedNumber n: n beams at span/(n+1) steps. MaxSpacing m: the fewest beams whose
// centre spacing span/(n+1) is at most m (none when span <= m). ClearSpacing g with beam width w: faces g apart and g from the boundary, the first
// centre at g + w/2, pitch g + w, every beam fully inside the span.
BeamLayout BeamSystemLayout(double span, BeamRule rule, double value, double beam_width);

// ---------------------------------------------------------------------------------------------------------------------------
// Insulation and lining of ducts and pipes.
struct LayerMaterial {
  std::string name;
  double conductivity = 0;  // W/(m K)
  double density = 0;       // kg/m3
};
enum class DuctShape { Rectangular, Round, Oval };  // Round: width is the diameter; Oval: flat oval, overall width x height, semicircular ends
enum class WrapKind { Insulation, Lining };         // Insulation on the outside, lining on the inside
struct DuctWrapInput {
  DuctShape shape = DuctShape::Rectangular;
  double width = 0, height = 0;
  WrapKind kind = WrapKind::Insulation;
  double thickness = 0;
  LayerMaterial material;
  double length = 0;
};
struct DuctWrapResult {
  bool ok = false;
  std::string error;
  double outer_width = 0, outer_height = 0;  // overall external size including insulation
  double free_width = 0, free_height = 0;    // clear air size inside, after lining
  double free_area = 0;                      // cross-section of the air space
  double layer_area = 0;                     // cross-section of the insulation or lining layer
  double volume = 0;                         // layer_area * length
  double mass = 0;                           // volume * density
  double flat_resistance = 0;                // thickness / conductivity, m2 K / W
  double round_resistance_per_m = 0;         // ln(r outer / r inner) / (2 pi conductivity), K m / W; round ducts only
};
DuctWrapResult WrapDuct(const DuctWrapInput& in);

struct PipeWrapResult {
  bool ok = false;
  std::string error;
  double outer_diameter = 0;     // pipe + 2 thickness
  double volume = 0;             // pi t (d + t) L
  double mass = 0;
  double surface_area = 0;       // outside surface of the insulation, pi (d + 2 t) L
  double resistance_per_m = 0;   // ln(r2 / r1) / (2 pi conductivity), K m / W
  double heat_loss_per_m = 0;    // delta_t / resistance_per_m, W/m
  double heat_loss = 0;          // heat_loss_per_m * length
};
// The insulation type is found by name in `types`; an unknown type is refused.
PipeWrapResult WrapPipe(double pipe_outer_diameter, double thickness, const std::string& type, const std::vector<LayerMaterial>& types, double length, double delta_t);

// ---------------------------------------------------------------------------------------------------------------------------
// Drainage slopes.
struct DrainSlopeRule {
  double below_diameter = 0;  // the rule applies to pipes smaller than this (metres); the last rule may use a very large limit
  double min_slope = 0;       // fall per run, e.g. 0.02
};
// Common model-code minimum falls for horizontal drainage: below 76.2 mm (3 in) 2 %, below 203.2 mm (8 in) 1 %, larger 0.5 %.
std::vector<DrainSlopeRule> DefaultDrainSlopeRules();
// The minimum slope for a pipe diameter: the first rule (in the given order) whose below_diameter exceeds it; -1 when no rule applies.
double MinimumDrainSlope(const std::vector<DrainSlopeRule>& rules, double diameter);
struct DrainRun {
  double diameter = 0;
  double plan_length = 0;
  double z_upstream = 0, z_downstream = 0;
};
struct DrainCheck {
  bool ok = false;     // inputs usable
  double slope = 0;    // (z_upstream - z_downstream) / plan_length, falls positive
  double minimum = 0;
  bool violates = false;  // slope below the minimum by more than 1e-9 (a rising run always violates)
};
DrainCheck CheckDrainRun(const std::vector<DrainSlopeRule>& rules, const DrainRun& run);
std::vector<int> DrainViolations(const std::vector<DrainSlopeRule>& rules, const std::vector<DrainRun>& runs);

// The project list of selectable slope values (ratios), ascending, without duplicates, always holding zero.
class SlopeList {
 public:
  SlopeList();
  const std::vector<double>& Values() const { return v_; }
  bool Add(double slope);     // false for a negative value, a value already present (within 1e-12) or a non-finite value
  bool Remove(double slope);  // false when absent; zero can never be removed
  // A slope is steep when its magnitude exceeds the limit (strictly); the default limit is 1 (45 degrees).
  static bool IsSteep(double slope, double limit = 1.0);

 private:
  std::vector<double> v_;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Fixture units and pipe sizing.
struct FixtureUnitEntry {
  std::string fixture;
  double units = 0;
};
struct DemandPoint {
  double units = 0;
  double flow = 0;  // m3/s
};
struct FixtureFlow {
  bool ok = false;
  std::string error;
  double total_units = 0;
  double flow = 0;  // m3/s
};
// total = sum of count x units per fixture type; the flow is read from the demand table (ascending in units) by linear interpolation, from the
// origin up to the first point; beyond the last point the flow is refused. Zero units give zero flow.
FixtureFlow FlowFromFixtureUnits(const std::vector<std::pair<std::string, int>>& fixtures, const std::vector<FixtureUnitEntry>& unit_table, const std::vector<DemandPoint>& demand);
// The smallest inside diameter (given ascending) whose velocity at `flow` does not exceed vmax (equal is allowed); -1 when none is large enough.
int SelectPipeSizeForFlow(double flow, double vmax, const std::vector<double>& inside_diameters);

// ---------------------------------------------------------------------------------------------------------------------------
// Rebar bends. Bend diameters are the inside (mandrel) diameters.
enum class BendKind { Standard, EndAnchorage, Stirrup };
struct RebarBendTypes {
  double bar_diameter = 0;
  double standard = 0, end_anchorage = 0, stirrup = 0;  // bend diameters
};
struct BendGeometry {
  bool ok = false;
  double diameter = 0;         // the bend diameter used
  double centreline_radius = 0;  // bend/2 + bar/2
  double arc_length = 0;         // angle x centreline radius
  double setback = 0;            // outside radius x tan(angle/2): the straight length given up on each side of the bend
  double net_change = 0;         // arc_length - 2 x setback: added to the sum of the outside-measured segments
};
BendGeometry RebarBend(const RebarBendTypes& type, BendKind kind, double angle_deg);
struct RebarLength {
  bool ok = false;
  double length = 0;
};
// segments: outside-measured straight lengths (n >= 1); bends: n - 1 bends between them as (kind, turning angle in degrees).
RebarLength RebarBarLength(const RebarBendTypes& type, const std::vector<double>& segments, const std::vector<std::pair<BendKind, double>>& bends);

// ---------------------------------------------------------------------------------------------------------------------------
// Mass floors. A mass is a stack of tiers: a plan polygon extruded between two elevations. Tiers must not overlap in elevation.
struct MassPoint {
  double x = 0, y = 0;
};
struct MassTier {
  std::vector<MassPoint> outline;
  double z0 = 0, z1 = 0;
};
struct MassLevel {
  std::string name;
  double elevation = 0;
};
struct MassLevelRow {
  std::string name;
  double elevation = 0;
  bool has_floor = false;  // a tier covers the level, so a mass floor is created there
  double floor_area = 0;  // the section of the mass at the level elevation (a tier covers z0 <= z < z1)
  double perimeter = 0;
  double volume = 0;      // of the band from this level to the next one (the last level: up to the top of the mass)
};
struct MassSchedule {
  bool ok = false;
  std::string error;
  std::vector<MassLevelRow> rows;
  double gross_floor_area = 0;  // sum of the floor areas
  double total_volume = 0;      // sum of the band volumes
};
MassSchedule ScheduleMassByLevel(const std::vector<MassTier>& tiers, const std::vector<MassLevel>& levels);

// ---------------------------------------------------------------------------------------------------------------------------
// Walls: layered structure with a core, slanted walls and tapered walls.
struct WallLayer {
  std::string name;
  std::string material;
  double thickness = 0;        // metres; ignored for a core boundary marker
  int priority = 0;            // function priority, 1 is the highest
  bool core_boundary = false;  // a marker line, no thickness; two markers enclose the core
};
struct WallStructure {
  bool ok = false;
  std::string error;
  double total = 0;                  // sum of the layer thicknesses
  std::vector<double> layer_start;   // per input layer: distance from the exterior face to its exterior side (a marker: its position)
  bool has_core = false;
  double core_face_exterior = 0;     // distance from the exterior face to the exterior core boundary
  double core_face_interior = 0;     // ... to the interior core boundary
  double core_thickness = 0;
  double core_centre = 0;
};
// Layers run from the exterior face to the interior face. Every real layer needs a positive thickness; there are either no core boundary markers (then the
// whole wall is the core) or exactly two with at least one real layer between them.
WallStructure AnalyseWallLayers(const std::vector<WallLayer>& layers);
// Indices of the real layers sorted by priority (1 first); equal priorities keep their layer order. Markers are left out.
std::vector<int> LayersByPriority(const std::vector<WallLayer>& layers);

struct SlantedWallResult {
  bool ok = false;
  std::string error;
  double top_offset = 0;    // plan shift of the top edge, height x tan(angle)
  double slant_height = 0;  // height / cos(angle): the wall face measured up the slope
  double face_area = 0;     // length x slant_height
  double volume = 0;        // face_area x total thickness (thickness measured perpendicular to the wall face)
  double plan_width = 0;    // horizontal width of the wall at one height: total thickness / cos(angle)
  std::vector<double> layer_volumes;
  std::vector<double> layer_plan_widths;
};
// A wall tilted from the vertical by angle_deg (0 <= angle < 90) with perpendicular layer thicknesses, exterior to interior; every layer follows the tilt.
SlantedWallResult SlantedWall(double length, double height, const std::vector<double>& layer_thicknesses, double angle_deg);

struct TaperedWallResult {
  bool ok = false;
  std::string error;
  double thickness_bottom = 0, thickness_top = 0;  // total thickness at the foot and at the head
  double volume = 0;                               // length x height x (fixed + (variable bottom + variable top) / 2)
  double variable_layer_volume = 0;
  double fixed_layers_volume = 0;
  double ThicknessAt(double z, double height) const;  // total thickness at height z (0..height), linear
};
// Constant layers of total thickness `fixed` plus one variable-width layer that is `variable_bottom` thick at the foot and `variable_top` at the head.
TaperedWallResult TaperedWall(double length, double height, double fixed, double variable_bottom, double variable_top);

// ---------------------------------------------------------------------------------------------------------------------------
// Pipe sizing criteria and fabric reinforcement sheets.
struct PipeSizingCriteria {
  bool use_friction = false;
  double max_friction = 0;  // metres of head per metre of pipe (Hazen-Williams gradient)
  bool use_velocity = false;
  double max_velocity = 0;  // m/s
  double tolerance = 0;     // the tolerance slider: a limit may be exceeded by this share (>= 0)
  double min_diameter = 0, max_diameter = 1e9;  // size limits on the inside diameter, inclusive
};
struct QualifyingSize {
  int index = 0;  // position in the list of sizes
  double diameter = 0, velocity = 0, friction = 0;
};
struct PipeSizingResult {
  bool ok = false;
  std::string error;
  std::vector<QualifyingSize> sizes;  // the sizes that pass every active criterion, in the order given
};
// Friction (head loss per metre) = 10.67 Q^1.852 / (C^1.852 d^4.87), velocity = 4 Q / (pi d^2). A size qualifies when it lies within the size limits and, for every
// active criterion, its value is at most limit x (1 + tolerance). With no active criterion every size inside the limits qualifies.
PipeSizingResult QualifyingPipeSizes(double flow, double hazen_williams_c, const std::vector<double>& inside_diameters, const PipeSizingCriteria& criteria);
// Applying a size: only a size of the qualifying list can be applied (by its index in the original list); false otherwise.
bool ApplyPipeSize(const PipeSizingResult& list, int index, double& diameter);

struct FabricSpec {
  double sheet_width = 0, sheet_length = 0;       // across (x) and along (y)
  double lap_across = 0, lap_along = 0;           // overlap of neighbouring sheets, 0 <= lap < sheet size
  double wire_spacing_across = 0, wire_spacing_along = 0;  // wires parallel to the sheet length are spaced across the width, and the other way round
};
struct FabricLayout {
  bool ok = false;
  std::string error;
  int sheets_across = 0, sheets_along = 0, total = 0;
  double covered_width = 0, covered_length = 0;  // what the sheets reach: sheet + (n - 1) x (sheet - lap)
  double sheet_area_total = 0, waste_area = 0;   // total sheets x sheet area, and that minus the area of the region (laps and overhang)
  std::vector<std::pair<double, double>> origins;  // lower left corner of every sheet, across first
  int wires_across_per_sheet = 0, wires_along_per_sheet = 0;  // wires at 0, s, 2s, ... within the sheet
  double wire_length_per_sheet = 0;
};
// Covers a rectangle of area_width x area_length: the fewest sheets in each direction whose lapped cover reaches the area.
FabricLayout PlaceFabric(double area_width, double area_length, const FabricSpec& spec);

}  // namespace dino8::kernel::sq15
