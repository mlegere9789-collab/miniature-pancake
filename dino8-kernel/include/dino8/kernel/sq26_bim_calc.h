#pragma once

#include <functional>
#include <string>
#include <vector>

#include "dino8/kernel/sq24_bim_frame.h"

namespace dino8::kernel {

// SQ26 bim: building calculations in plain numbers (one consistent unit system, metres, watts, kelvin, degrees).

// ---------------------------------------------------------------------------------------------------------------------------
// Peak loads of a space by the steady-state method (the form of EN 12831 for heating; a sensible design-day balance for cooling).
// Heat flows through each envelope element at U x A x f x (temperature difference), f = 1 for an element facing the outdoors and a factor 0..1 for
// an element facing ground or an unheated space. Ventilation moves rho cp x n x V / 3600 W per kelvin (n air changes per hour, V the room volume in
// m3, rho cp = 1200 J/(m3 K) unless given).
struct EnvelopeElement {
  double area = 0;             // m2
  double u_value = 0;          // W/(m2 K)
  double temp_factor = 1.0;    // 0 .. 1
  double solar_aperture = 0;   // g value (solar heat gain coefficient) of a glazed element, 0 .. 1; 0 for an opaque one
  double solar_irradiance = 0; // W/m2 on the element at the design hour (used for cooling only)
};
struct SpaceLoadInput {
  std::vector<EnvelopeElement> elements;
  double volume = 0;                 // m3
  double air_change_rate = 0;        // 1/h
  double heating_indoor = 20.0;      // design indoor temperature for heating, C
  double heating_outdoor = -10.0;    // outdoor design temperature for heating, C
  double cooling_indoor = 24.0;      // design indoor temperature for cooling, C
  double cooling_outdoor = 32.0;     // outdoor design temperature for cooling, C
  double internal_gains = 0;         // W (people, lights and equipment at the design hour)
  double rho_cp = 1200.0;            // J/(m3 K)
};
struct SpaceLoads {
  bool ok = false;
  std::string error;
  double heat_loss_coefficient = 0;   // transmission + ventilation, W/K
  double transmission_heating = 0;    // W
  double ventilation_heating = 0;     // W
  double heating_load = 0;            // W, not below 0
  double transmission_cooling = 0;    // W, negative when the outdoor design temperature is below the indoor one
  double ventilation_cooling = 0;     // W, likewise
  double solar_gain = 0;              // W
  double cooling_load = 0;            // W, not below 0
};
// Refused (ok false): a negative area, U value, irradiance, volume, air change rate, internal gain or rho cp; a temperature factor or g value outside 0..1.
SpaceLoads ComputeSpaceLoads(const SpaceLoadInput& in);
// The loads of several spaces: the sums (ok only when every space is ok; the first failing space is named in `error` by its index).
SpaceLoads SumSpaceLoads(const std::vector<SpaceLoadInput>& spaces);

// ---------------------------------------------------------------------------------------------------------------------------
// Rotate selected elements about a vertical axis through a centre.
struct RotElement {
  int id = 0;
  std::vector<FrV3> points;   // location points of the element: a position, the ends of a line, the vertices of an outline
  double heading_deg = 0;     // the element's own orientation, counter-clockwise from +X seen from above
};
struct RotateResult {
  bool ok = false;
  std::string error;
  std::vector<RotElement> elements;   // without copy: the rotated elements (same ids, same order); with copy: the originals unchanged, then the rotated copies
  int rotated = 0;                    // number of elements that were rotated
};
// Rotates every point about the vertical line through (cx, cy) by `angle_deg` (counter-clockwise seen from above, negative is clockwise); z stays and every
// heading grows by the angle (kept in 0 .. below 360). With `copy` the originals stay and the rotated copies get the ids first_copy_id, first_copy_id + 1, ...
// in selection order. Refused: a non-finite angle or centre, or a copy id that equals an existing id.
RotateResult RotateElements(const std::vector<RotElement>& selection, double cx, double cy, double angle_deg, bool copy, int first_copy_id = 1000);

// ---------------------------------------------------------------------------------------------------------------------------
// Cutting a curve into beams. The curve is a function of a parameter in [0, 1]. The cut is the fewest equal-parameter segments whose chords stay within
// `max_deviation` of the curve; the deviation of a segment is the largest distance of its 15 inner sample points (at 1/16 .. 15/16 of the segment) from
// its chord. A curve that needs more than `max_segments` segments is refused.
struct CurveCut {
  bool ok = false;
  std::string error;
  int segments = 0;
  std::vector<FrV3> points;   // segments + 1 points, the first at parameter 0 and the last at parameter 1
};
CurveCut CutCurve(const std::function<FrV3(double)>& curve, double max_deviation, int max_segments = 1000);
// Cuts the curve and converts the pieces to beams (LinesToBeams on the cut points, with the cross section, colour, name and custom Z of `proto`).
FrameModel SplineToBeams(const std::function<FrV3(double)>& curve, double max_deviation, const BeamCurve& proto, double merge_tol, int first_id = 0, int max_segments = 1000);

// ---------------------------------------------------------------------------------------------------------------------------
// OpenStreetMap building footprints to massing numbers.
struct OsmTags {
  std::string height;          // value of the height tag, "" when absent: a number in metres, or with a unit m, ft or ' (feet): "12", "12.5 m", "40 ft", "40'"
  std::string min_height;      // base elevation, same forms
  std::string levels;          // value of building:levels, "" when absent
  std::string min_level;       // building:min_level
};
struct OsmDefaults {
  double level_height = 3.0;   // m per level
  double default_height = 6.0; // m when the footprint has neither a usable height nor a usable levels tag
};
struct OsmBuilding {
  bool ok = false;
  std::string error;
  double footprint_area = 0;   // m2: the outer ring minus the courtyards
  double base = 0;             // base elevation, m
  double height = 0;           // m, from the base up
  double volume = 0;           // footprint_area x height
  int height_source = 0;       // 1 height tag, 2 levels tag, 3 default
};
// The top is the height tag when it parses to a positive number (the base is then min_height, 0 when absent or unparsable); else levels x level_height when
// the levels tag is a positive number (the base is then min_level x level_height, 0 when absent, unparsable or negative); else default_height with base 0.
// The extruded height is top - base; a base at or above the top is refused. Rings are lists of (x, y) corners, the closing corner may repeat the first;
// the outer ring and every courtyard need three distinct corners and a non-zero area; a courtyard whose area is not smaller than the outer ring's is refused.
OsmBuilding BuildOsmMassing(const std::vector<std::pair<double, double>>& outer, const std::vector<std::vector<std::pair<double, double>>>& courtyards, const OsmTags& tags, const OsmDefaults& defaults = OsmDefaults());
// A length tag in metres: "12", "12.5", "12 m", "12.5m", "40 ft", "40'" (feet, 0.3048 m). False for anything else (a negative number, text, a second unit).
bool ParseOsmLength(const std::string& text, double& metres);

}  // namespace dino8::kernel
