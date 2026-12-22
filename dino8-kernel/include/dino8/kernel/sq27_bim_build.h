#pragma once

#include <string>
#include <vector>

namespace dino8::kernel::sq27 {

// SQ27 bim: reinforcement, roof build-ups and roof edges. Plain numbers in one consistent length unit (metres in the tests).

// ---------------------------------------------------------------------------------------------------------------------------
// Area reinforcement of a rectangular slab or wall region. The region is x in [0, width], y in [0, height] (the plan of a slab, the elevation of a wall)
// and has a thickness. The major bars run parallel to the major direction (0 degrees = along x, 90 = along y; nothing else is accepted) and are spaced
// across it; the minor bars run perpendicular. A layer lies on the near or the far face. On each face the layers stack inwards in the order given: the
// first layer's bar centres lie at cover + d/2 from the face, each further layer at the previous centre + d_prev/2 + d/2.
// Bars of a layer: the first at `cover` from the region edge measured across the bars, then every `spacing` while the position stays at or below
// span - cover (a position within 1e-9 x spacing of the limit counts as inside); count = floor((span - 2 cover)/spacing + 1e-9) + 1, where span is the region
// size across the bars. Every bar is the region size along the bars minus 2 cover long. Mass of a bar = pi d^2/4 x length x density.
struct RebarLayerSpec {
  bool near_face = true;
  bool major = true;
  double diameter = 0;
  double spacing = 0;
};
struct AreaRebarSpec {
  double width = 0, height = 0, thickness = 0, cover = 0;
  int major_direction_degrees = 0;      // 0 or 90
  double density = 7850.0;
  std::vector<RebarLayerSpec> layers;
};
struct RebarLayerResult {
  int count = 0;
  double bar_length = 0;
  double total_length = 0;
  double mass = 0;
  double depth = 0;                     // distance of the bar centres from the face the layer lies on
  double z_from_near = 0;               // position of the bar centres measured from the near face
  bool along_x = true;                  // the bars run parallel to x
};
struct AreaRebarResult {
  bool ok = false;
  std::string error;
  std::vector<RebarLayerResult> layers; // in input order
  double total_mass = 0;
};
// Refused: a size, cover, thickness, diameter, spacing or density that is not positive (a cover of 0 is allowed), a major direction other than 0 or 90, a
// cover that leaves no room (span - 2 cover < 0), no layers, or the stacks of the two faces overlapping (near extent + far extent > thickness, where the
// extent of a face is the outer edge of its last layer, centre + d/2).
AreaRebarResult PlaceAreaReinforcement(const AreaRebarSpec& spec);

// ---------------------------------------------------------------------------------------------------------------------------
// Roof type structure: layers of a given thickness, each optionally of variable thickness, and the pattern drawn at the coarse detail level.
struct RoofLayerSpec {
  std::string material;
  double thickness = 0;                 // at the start of the run (the low edge), not negative
  double taper = 0;                     // extra thickness per unit of run (may be negative); 0 means constant thickness
  std::string fill;                     // pattern at medium and fine detail
};
struct RoofTypeSpec {
  std::string name;
  std::vector<RoofLayerSpec> layers;    // from the outside in
  std::string coarse_fill;              // the one pattern the whole type shows at coarse detail
};
enum class DetailLevel { Coarse, Medium, Fine };
// Thickness of a layer at distance s along the run: thickness + taper x s. NaN when s is negative or the result is negative.
double LayerThicknessAt(const RoofLayerSpec& layer, double s);
// Sum of the layer thicknesses at s; NaN when one of them is.
double RoofThicknessAt(const RoofTypeSpec& type, double s);
// Volume of a layer over a rectangle of the given width across and run along the slope direction of the taper: width x (t run + taper run^2 / 2).
// NaN for a negative width, a non-positive run, or a thickness that goes negative within the run.
double LayerVolume(const RoofLayerSpec& layer, double width, double run);
// The patterns to draw, outside in: at coarse detail one entry (the type's coarse fill), otherwise the fill of every layer.
std::vector<std::string> FillsAtDetail(const RoofTypeSpec& type, DetailLevel level);

// ---------------------------------------------------------------------------------------------------------------------------
// Roof edge: the cross section of an eave. The roof plane falls outwards at pitch alpha (degrees, 0 .. below 90) with thickness t measured perpendicular to
// the plane. In the section the top surface starts at (0, 0) at the wall line and falls to T = (overhang, -overhang tan alpha); the end face is the segment
// from T to B, B on the underside (the line parallel to the top surface t below it).
enum class EdgeCut { Vertical, Perpendicular, Horizontal, Custom };
struct EdgeSection {
  bool ok = false;
  std::string error;
  double tx = 0, tz = 0;                // top corner of the end face
  double bx = 0, bz = 0;                // bottom corner
  double face_length = 0;
  double face_angle_degrees = 0;        // angle of the end face against the horizontal, 0 .. below 180 (90 vertical)
};
// Vertical: the face is vertical. Perpendicular: it is perpendicular to the roof plane. Horizontal: it is a horizontal plane, ending
// where the underside reaches the level of T. Custom: the face line through T makes `custom_degrees` with the horizontal, counter-clockwise (90 is vertical,
// 90 - pitch perpendicular, 0 horizontal), in [0, 180). Refused: pitch outside [0, 90), thickness not positive, a negative overhang, a custom angle outside
// [0, 180), and any face parallel to the roof plane to within 1e-8 in the sine of the angle between them (it never meets the underside; a horizontal cut of
// a flat roof is one). face_angle_degrees is the angle of that line: 90 vertical, 90 - pitch perpendicular, 0 horizontal.
EdgeSection RoofEdgeSection(double pitch_degrees, double thickness, double overhang, EdgeCut cut, double custom_degrees);

// Settings of every edge of a roof: the roof-wide overhang and cut, the overhang of a whole plane (all edges of the plane) and the cut of single edges.
// Edges are numbered 0 .. n-1 and belong to planes by plane_of_edge. An edge uses its own cut if one is given, else the roof's; its overhang is its
// plane's if one is given, else the roof's.
struct EdgeChoice {
  EdgeCut cut = EdgeCut::Vertical;
  double custom_degrees = 90.0;
};
struct EdgeSetting {
  double overhang = 0;
  EdgeCut cut = EdgeCut::Vertical;
  double custom_degrees = 90.0;
};
struct PlaneOverhang {
  int plane = 0;
  double overhang = 0;
};
struct EdgeOverride {
  int edge = 0;
  EdgeChoice choice;
};
// Refused (empty result): a plane_of_edge entry that is negative, an override of a non-existing edge or of the same edge twice, a plane overhang of a
// plane that no edge uses or given twice, a negative overhang.
std::vector<EdgeSetting> ResolveEdgeSettings(const std::vector<int>& plane_of_edge, double roof_overhang, const EdgeChoice& roof_cut, const std::vector<PlaneOverhang>& plane_overhangs,
                                             const std::vector<EdgeOverride>& edge_overrides);

}  // namespace dino8::kernel::sq27
