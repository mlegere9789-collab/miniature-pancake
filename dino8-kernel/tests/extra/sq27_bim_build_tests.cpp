// SQ27 bim: tests of include/dino8/kernel/sq27_bim_build.h for the Register rows D8-REVIT-STRUCT-0015 (area reinforcement), D8-REVIT-ARCH-0105 (roof type layers with
// variable thickness and coarse fill) and D8-ARCHICAD-TOOLBOX-0107 (eaves overhang and roof edge angle). Expected values were worked out by hand with the formulas
// written above each test (counts by floor division, bar masses from pi d^2/4, layer thickness sums, the section of an eave by plane geometry solved a second way here).
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "dino8/kernel/sq27_bim_build.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq27;

constexpr double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
double BarMass(double d, double len, double rho = 7850.0) { return kPi * d * d / 4.0 * len * rho; }

// D8-REVIT-STRUCT-0015: "Place area reinforcement on slab or wall with direction, layers and spacing." (statement narrowed to a rectangular region with the major
// direction along an axis; arbitrary angles and openings are the split row)
// Clauses: (1) the major bars run along the major direction (0 degrees = x, 90 = y), the minor bars across; (2) count per layer = floor((span - 2 cover)/spacing + 1e-9) + 1
// where span is the region size across the bars, the first bar at the cover, the last at or inside span - cover (inclusive); (3) bar length = size along the bars - 2 cover;
// (4) mass = count x length x pi d^2/4 x 7850; (5) the layers of a face stack inwards: first centre at cover + d/2, then previous centre + d_prev/2 + d/2, the far face measured
// from the far face; (6) refusals: unusable sizes, direction other than 0 or 90, no layers, cover leaving no room, the stacks of the two faces overlapping.
// Hand values: 6 x 4 m slab, 0.2 thick, cover 0.03; major 12 mm at 0.15: across 4 m: (4 - 0.06)/0.15 = 26.27 -> 27 bars of 5.94 m; minor 10 mm at 0.2: across 6 m: 5.94/0.2 = 29.7 ->
// 30 bars of 3.94 m. Centres: 0.03 + 0.006 = 0.036 and 0.036 + 0.006 + 0.005 = 0.047 from the face. Direction 90: 40 major bars of 3.94 m and 20 minor of 5.94 m.
D8_EXTRA_TEST(Sq27BimAreaReinforcementLayers) {
  AreaRebarSpec s;
  s.width = 6.0;
  s.height = 4.0;
  s.thickness = 0.2;
  s.cover = 0.03;
  s.layers = {{true, true, 0.012, 0.15}, {true, false, 0.010, 0.20}, {false, true, 0.012, 0.15}, {false, false, 0.010, 0.20}};
  const AreaRebarResult r = PlaceAreaReinforcement(s);
  d8test::Check(r.ok && r.layers.size() == 4 && r.layers[0].count == 27 && r.layers[1].count == 30 && r.layers[2].count == 27 && r.layers[3].count == 30, "6 x 4 m slab, two faces: 27 major bars (12 mm at 150) and 30 minor bars (10 mm at 200) per face");
  d8test::Check(r.ok && Near(r.layers[0].bar_length, 5.94, 1e-12) && Near(r.layers[1].bar_length, 3.94, 1e-12) && r.layers[0].along_x && !r.layers[1].along_x && Near(r.layers[0].total_length, 27 * 5.94, 1e-9) && Near(r.layers[1].total_length, 30 * 3.94, 1e-9),
                "major bars of 5.94 m run along x, minor bars of 3.94 m along y");
  const double m0 = 27 * BarMass(0.012, 5.94), m1 = 30 * BarMass(0.010, 3.94);
  d8test::Check(r.ok && Near(r.layers[0].mass, m0, 1e-6) && Near(r.layers[1].mass, m1, 1e-6) && Near(r.total_mass, 2 * (m0 + m1), 1e-5) && Near(m0, 142.38762277, 1e-6) && Near(m1, 72.874739387, 1e-6) && Near(r.total_mass, 430.52472433, 1e-5),
                "bar masses: 27 x 5.94 m of 12 mm bar and 30 x 3.94 m of 10 mm bar per face, and their sum for the four layers");
  d8test::Check(r.ok && Near(r.layers[0].depth, 0.036, 1e-12) && Near(r.layers[1].depth, 0.047, 1e-12) && Near(r.layers[2].depth, 0.036, 1e-12) && Near(r.layers[3].depth, 0.047, 1e-12) && Near(r.layers[0].z_from_near, 0.036, 1e-12) && Near(r.layers[1].z_from_near, 0.047, 1e-12) &&
                    Near(r.layers[2].z_from_near, 0.164, 1e-12) && Near(r.layers[3].z_from_near, 0.153, 1e-12),
                "layer centres: 36 and 47 mm from each face; from the near face the far layers are at 164 and 153 mm");
  AreaRebarSpec s90 = s;
  s90.major_direction_degrees = 90;
  const AreaRebarResult q = PlaceAreaReinforcement(s90);
  d8test::Check(q.ok && q.layers[0].count == 40 && q.layers[1].count == 20 && Near(q.layers[0].bar_length, 3.94, 1e-12) && Near(q.layers[1].bar_length, 5.94, 1e-12) && !q.layers[0].along_x && q.layers[1].along_x,
                "major direction 90 degrees: 40 major bars of 3.94 m along y, 20 minor bars of 5.94 m along x");
  // inclusive end of the last bar and cover 0
  AreaRebarSpec e;
  e.width = 0.5;
  e.height = 0.5;
  e.thickness = 0.3;
  e.cover = 0.1;
  e.layers = {{true, true, 0.01, 0.1}};
  d8test::Check(PlaceAreaReinforcement(e).ok && PlaceAreaReinforcement(e).layers[0].count == 4, "span 0.5 with cover 0.1 and spacing 0.1: bars at 0.1, 0.2, 0.3, 0.4 (the last exactly at span - cover): 4 bars");
  e.layers[0].spacing = 0.14;
  AreaRebarSpec f = e;
  f.cover = 0.0;
  f.width = 1.0;
  f.height = 1.0;
  f.layers[0].spacing = 0.25;
  d8test::Check(PlaceAreaReinforcement(e).layers[0].count == 3 && PlaceAreaReinforcement(f).ok && PlaceAreaReinforcement(f).layers[0].count == 5 && Near(PlaceAreaReinforcement(f).layers[0].bar_length, 1.0, 1e-12), "spacing 0.14 gives 3 bars; cover 0 with spacing 0.25 across 1 m gives 5 bars (0, 0.25, 0.5, 0.75, 1) of full length");
  f.layers[0].spacing = 0.3;
  d8test::Check(PlaceAreaReinforcement(f).layers[0].count == 4, "spacing 0.3 across 1 m: bars at 0, 0.3, 0.6, 0.9 (floor(3.33) + 1 = 4)");
  // stacking, binary-exact numbers: cover 0.25, 0.5 + 0.25 + 0.5 mm layers
  AreaRebarSpec k;
  k.width = 10.0;
  k.height = 10.0;
  k.thickness = 4.0;
  k.cover = 0.25;
  k.layers = {{true, true, 0.5, 1.0}, {true, false, 0.25, 1.0}, {true, true, 0.5, 1.0}, {false, true, 0.5, 1.0}};
  const AreaRebarResult st = PlaceAreaReinforcement(k);
  d8test::Check(st.ok && st.layers[0].depth == 0.5 && st.layers[1].depth == 0.875 && st.layers[2].depth == 1.25 && st.layers[3].depth == 0.5 && st.layers[3].z_from_near == 3.5, "stacking inwards: centres at 0.5, 0.875 and 1.25 from the near face; a layer on the far face starts again at 0.5 from that face (3.5 from the near face)");
  // overlap: near extent 1.25 + 0.25 = 1.5 (last centre + half), far extent 0.75; thickness exactly 2.25 is allowed
  k.thickness = 2.25;
  const bool exact = PlaceAreaReinforcement(k).ok;
  k.thickness = 2.2499;
  d8test::Check(exact && !PlaceAreaReinforcement(k).ok && PlaceAreaReinforcement(k).layers.empty(), "the two stacks may just touch (extent 1.5 + 0.75 = 2.25 in a 2.25 slab) but not overlap");
  AreaRebarSpec bad = s;
  AreaRebarSpec b1 = bad, b2 = bad, b3 = bad, b4 = bad, b5 = bad, b6 = bad, b7 = bad, b8 = bad, b9 = bad, b10 = bad, b11 = bad;
  b1.width = 0;
  b2.height = -1;
  b3.thickness = 0;
  b4.cover = -0.01;
  b5.density = 0;
  b6.major_direction_degrees = 45;
  b7.layers.clear();
  b8.layers[1].diameter = 0;
  b9.layers[1].spacing = 0;
  b10.width = 0.05;
  b11.major_direction_degrees = 180;
  AreaRebarSpec b12 = bad;
  b12.height = 0.05;
  AreaRebarSpec c0 = bad;
  c0.cover = 0.0;
  AreaRebarSpec c1 = bad;
  c1.width = 0.06;
  c1.height = 0.06;
  c1.cover = 0.03;
  c1.thickness = 0.2;
  d8test::Check(!PlaceAreaReinforcement(b1).ok && !PlaceAreaReinforcement(b2).ok && !PlaceAreaReinforcement(b3).ok && !PlaceAreaReinforcement(b4).ok && !PlaceAreaReinforcement(b5).ok && !PlaceAreaReinforcement(b6).ok && !PlaceAreaReinforcement(b7).ok &&
                    !PlaceAreaReinforcement(b8).ok && !PlaceAreaReinforcement(b9).ok && !PlaceAreaReinforcement(b10).ok && !PlaceAreaReinforcement(b11).ok && !PlaceAreaReinforcement(b12).ok && PlaceAreaReinforcement(c0).ok && PlaceAreaReinforcement(c1).ok && PlaceAreaReinforcement(c1).layers[0].count == 1,
                "refused: zero width, negative height, zero thickness, negative cover, zero density, direction 45 or 180, no layers, zero diameter or spacing, a cover larger than half the size; cover 0 and a region exactly 2 x cover are fine (one bar)");
  AreaRebarSpec dens = s;
  dens.density = 7000.0;
  d8test::Check(PlaceAreaReinforcement(dens).ok && Near(PlaceAreaReinforcement(dens).total_mass, r.total_mass * 7000.0 / 7850.0, 1e-5), "the density scales the mass (7000 instead of 7850 kg/m3)");
  {
    AreaRebarSpec q = s;
    q.layers.clear();
    AreaRebarSpec q2 = s;
    q2.cover = 2.5;
    AreaRebarSpec q3 = s;
    q3.major_direction_degrees = 45;
    AreaRebarSpec q4 = s;
    q4.layers[1].spacing = 0;
    AreaRebarSpec q5 = s;
    q5.width = 0;
    d8test::Check(!PlaceAreaReinforcement(q).error.empty() && !PlaceAreaReinforcement(q2).error.empty() && !PlaceAreaReinforcement(q3).error.empty() && !PlaceAreaReinforcement(q4).error.empty() && !PlaceAreaReinforcement(q5).error.empty() && PlaceAreaReinforcement(s).error.empty() && PlaceAreaReinforcement(q).layers.empty() &&
                      PlaceAreaReinforcement(q4).layers.empty() && Near(PlaceAreaReinforcement(q4).total_mass, 0.0, 0.0),
                  "reinforcement refusals carry a message, no layers and no mass");
  }
}

// D8-REVIT-ARCH-0105: "Define roof type structure as layers with variable thickness and coarse fill." (statement narrowed: layers with a thickness at the low edge and a taper
// per metre of run, the coarse fill of the type)
// Clauses: (1) the thickness of a layer at run distance s is t + taper s (never negative; a negative s or a negative result is refused as NaN); (2) the roof thickness is the sum of
// its layer thicknesses; (3) the volume of a layer over width x run is width (t run + taper run^2/2), refused when the thickness would go negative inside the run; (4) at coarse
// detail the type shows its single coarse fill, at medium and fine detail the fill of each layer, outside in.
// Hand values: membrane 0.01, insulation 0.05 + 0.02 s, deck 0.18: at s = 0 total 0.24, at 2.5 0.29, at 5 0.34. Volumes over 4 m x 6 m: insulation 4 (0.3 + 0.36) = 2.64, deck 4.32.
// A layer 0.1 - 0.05 s is 0 at s = 2 and negative after: volume over a run of 2 is 4 (0.2 - 0.1) = 0.4.
D8_EXTRA_TEST(Sq27BimRoofTypeLayers) {
  RoofTypeSpec t;
  t.name = "flat roof";
  t.coarse_fill = "solid";
  t.layers = {{"membrane", 0.01, 0.0, "felt"}, {"insulation", 0.05, 0.02, "hatch"}, {"deck", 0.18, 0.0, "concrete"}};
  d8test::Check(Near(RoofThicknessAt(t, 0.0), 0.24, 1e-12) && Near(RoofThicknessAt(t, 2.5), 0.29, 1e-12) && Near(RoofThicknessAt(t, 5.0), 0.34, 1e-12), "total thickness 0.24 at the low edge, 0.29 at 2.5 m, 0.34 at 5 m");
  double sum = 0;
  for (const RoofLayerSpec& l : t.layers) sum += LayerThicknessAt(l, 3.0);
  d8test::Check(Near(sum, RoofThicknessAt(t, 3.0), 1e-15) && Near(LayerThicknessAt(t.layers[1], 3.0), 0.11, 1e-12) && Near(LayerThicknessAt(t.layers[0], 3.0), 0.01, 1e-15) && Near(LayerThicknessAt(t.layers[2], 100.0), 0.18, 1e-15), "layer thicknesses at 3 m (0.01, 0.11, 0.18) add up to the roof thickness 0.30");
  d8test::Check(Near(LayerVolume(t.layers[1], 4.0, 6.0), 2.64, 1e-12) && Near(LayerVolume(t.layers[2], 4.0, 6.0), 4.32, 1e-12) && Near(LayerVolume(t.layers[0], 4.0, 6.0), 0.24, 1e-12) && Near(LayerVolume(t.layers[1], 0.0, 6.0), 0.0, 1e-15), "volumes over 4 m x 6 m: insulation 2.64 m3, deck 4.32 m3, membrane 0.24 m3; zero width gives zero");
  const RoofLayerSpec fall{"fall", 0.1, -0.05, "x"};
  d8test::Check(Near(LayerThicknessAt(fall, 2.0), 0.0, 1e-12) && std::isnan(LayerThicknessAt(fall, 2.0001)) && Near(LayerThicknessAt(fall, 1.0), 0.05, 1e-12) && Near(LayerVolume(fall, 4.0, 2.0), 0.4, 1e-12) && std::isnan(LayerVolume(fall, 4.0, 2.5)),
                "a thinning layer 0.1 - 0.05 s reaches 0 at 2 m; beyond it the thickness and the volume are NaN, the volume over a run of 2 m is 0.4");
  d8test::Check(std::isnan(LayerThicknessAt(t.layers[0], -0.1)) && std::isnan(LayerVolume(t.layers[0], -1.0, 1.0)) && std::isnan(LayerVolume(t.layers[0], 1.0, 0.0)) && std::isnan(LayerVolume(RoofLayerSpec{"neg", -0.01, 0.1, ""}, 1.0, 1.0)) && Near(LayerThicknessAt(t.layers[0], 0.0), 0.01, 1e-15),
                "NaN for a negative distance, a negative width, a zero run and a negative starting thickness");
  RoofTypeSpec bad = t;
  bad.layers[1].taper = -0.1;
  d8test::Check(std::isnan(RoofThicknessAt(bad, 1.0)) && Near(RoofThicknessAt(bad, 0.4), 0.01 + 0.01 + 0.18, 1e-12) && Near(RoofThicknessAt(RoofTypeSpec(), 1.0), 0.0, 1e-15), "a roof with a layer gone negative has NaN thickness; no layers give 0");
  const std::vector<std::string> coarse = FillsAtDetail(t, DetailLevel::Coarse), med = FillsAtDetail(t, DetailLevel::Medium), fine = FillsAtDetail(t, DetailLevel::Fine);
  d8test::Check(coarse == std::vector<std::string>({"solid"}) && med == std::vector<std::string>({"felt", "hatch", "concrete"}) && fine == med && FillsAtDetail(RoofTypeSpec(), DetailLevel::Coarse).size() == 1 && FillsAtDetail(RoofTypeSpec(), DetailLevel::Fine).empty(),
                "coarse detail shows the one coarse fill, medium and fine the three layer fills outside in");
}

// D8-ARCHICAD-TOOLBOX-0107: "Set eaves overhang for the whole roof or per plane, and roof edge angle (vertical, perpendicular, horizontal or custom) for the whole roof or
// individual edges."
// Clauses: (1) the cross section of an eave: top surface falls at the pitch from (0, 0) to T = (overhang, -overhang tan pitch); the end face runs from T to the underside (the top
// surface t below it, measured perpendicular): vertical face = straight down t / cos; perpendicular face = t along the downward normal; horizontal face = to the level of T, t / sin
// wide; custom = the line at the given angle through T; (2) face length and angle; (3) refusals: pitch outside [0, 90), thickness <= 0, overhang < 0, custom angle outside [0, 180),
// a face parallel to the roof plane; (4) edge settings: roof-wide overhang and cut, per-plane overhang for all edges of a plane, per-edge cut; edges not named keep the roof values.
// Hand values (pitch 30, thickness 0.2, overhang 0.5): T = (0.5, -0.288675); vertical: B = (0.5, -0.519615), length 0.230940; perpendicular: B = (0.4, -0.461880), length 0.2;
// horizontal: B = (0.1, -0.288675), length 0.4.
D8_EXTRA_TEST(Sq27BimRoofEdgeAndEaves) {
  const double tan30 = std::tan(30.0 * kPi / 180.0), s30 = 0.5, c30 = std::sqrt(3.0) / 2.0;
  const EdgeSection v = RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Vertical, 0.0);
  d8test::Check(v.ok && Near(v.tx, 0.5, 1e-12) && Near(v.tz, -0.5 * tan30, 1e-12) && Near(v.bx, 0.5, 1e-12) && Near(v.bz, -0.5 * tan30 - 0.2 / c30, 1e-12) && Near(v.face_length, 0.2 / c30, 1e-12) && Near(v.face_angle_degrees, 90.0, 1e-12), "pitch 30, t 0.2, overhang 0.5, vertical cut: face straight down 0.2 / cos 30 = 0.23094 from T = (0.5, -0.28868)");
  const EdgeSection p = RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Perpendicular, 0.0);
  d8test::Check(p.ok && Near(p.bx, 0.5 - 0.2 * s30, 1e-12) && Near(p.bz, -0.5 * tan30 - 0.2 * c30, 1e-12) && Near(p.face_length, 0.2, 1e-12) && Near(p.face_angle_degrees, 60.0, 1e-12), "perpendicular cut: the face is 0.2 long along the downward normal, B = (0.4, -0.46188), at 60 degrees to the horizontal");
  const EdgeSection h = RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Horizontal, 0.0);
  d8test::Check(h.ok && Near(h.bx, 0.5 - 0.2 / s30, 1e-12) && Near(h.bz, -0.5 * tan30, 1e-12) && Near(h.face_length, 0.4, 1e-12) && Near(h.face_angle_degrees, 0.0, 1e-12), "horizontal cut: the face is 0.4 wide at the level of T, B = (0.1, -0.28868)");
  // custom angles: solved a second way (Cramer's rule on the two lines) in this test
  bool ok = true;
  const double angles[6] = {90.0, 60.0, 0.0, 45.0, 120.0, 10.0};
  for (double f : angles) {
    const EdgeSection q = RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, f);
    // line 1: points T + u (cos f, sin f); line 2: z = -x tan30 - 0.2 / cos30. Unknowns u: tz + u sin f + (tx + u cos f) tan30 + 0.2/cos30 = 0
    const double tx = 0.5, tz = -0.5 * tan30;
    const double fr = f * kPi / 180.0;
    const double u = -(tz + tx * tan30 + 0.2 / c30) / (std::sin(fr) + std::cos(fr) * tan30);
    ok = ok && q.ok && Near(q.bx, tx + u * std::cos(fr), 1e-9) && Near(q.bz, tz + u * std::sin(fr), 1e-9) && Near(q.face_length, std::fabs(u), 1e-9) && Near(q.face_angle_degrees, f, 1e-12) && Near(q.bz, -q.bx * tan30 - 0.2 / c30, 1e-9);
  }
  d8test::Check(ok, "custom face angles 90, 60, 0, 45, 120 and 10 degrees end on the underside, equal to the vertical, perpendicular and horizontal cuts for 90, 60 and 0");
  const EdgeSection c90 = RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 90.0), c60 = RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 60.0), c0 = RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 0.0);
  d8test::Check(Near(c90.bx, v.bx, 1e-9) && Near(c90.bz, v.bz, 1e-9) && Near(c60.bx, p.bx, 1e-9) && Near(c60.bz, p.bz, 1e-9) && Near(c0.bx, h.bx, 1e-9) && Near(c0.bz, h.bz, 1e-9), "custom 90, 60 and 0 degrees reproduce the vertical, perpendicular and horizontal faces");
  const EdgeSection flat = RoofEdgeSection(0.0, 0.3, 1.0, EdgeCut::Vertical, 0.0), flatp = RoofEdgeSection(0.0, 0.3, 1.0, EdgeCut::Perpendicular, 0.0), zero = RoofEdgeSection(45.0, 0.2, 0.0, EdgeCut::Vertical, 0.0);
  d8test::Check(flat.ok && Near(flat.tx, 1.0, 1e-12) && Near(flat.tz, 0.0, 1e-12) && Near(flat.bz, -0.3, 1e-12) && flatp.ok && Near(flatp.bx, 1.0, 1e-12) && Near(flatp.bz, -0.3, 1e-12) && Near(flatp.face_angle_degrees, 90.0, 1e-12) && zero.ok && Near(zero.tx, 0.0, 1e-12) && Near(zero.tz, 0.0, 1e-12) &&
                    Near(zero.face_length, 0.2 / std::sqrt(0.5), 1e-12),
                "a flat roof: vertical and perpendicular cuts both go straight down t; overhang 0 puts T at the wall line; at 45 degrees a vertical face is t / cos 45 long");
  d8test::Check(!RoofEdgeSection(-1.0, 0.2, 0.5, EdgeCut::Vertical, 0).ok && !RoofEdgeSection(90.0, 0.2, 0.5, EdgeCut::Vertical, 0).ok && RoofEdgeSection(89.0, 0.2, 0.5, EdgeCut::Vertical, 0).ok && !RoofEdgeSection(30.0, 0.0, 0.5, EdgeCut::Vertical, 0).ok && !RoofEdgeSection(30.0, -0.1, 0.5, EdgeCut::Vertical, 0).ok &&
                    !RoofEdgeSection(30.0, 0.2, -0.1, EdgeCut::Vertical, 0).ok && !RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 180.0).ok && !RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, -1.0).ok && !RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 150.0).ok &&
                    !RoofEdgeSection(0.0, 0.2, 0.5, EdgeCut::Horizontal, 0).ok && !RoofEdgeSection(0.0, 0.2, 0.5, EdgeCut::Custom, 0.0).ok && RoofEdgeSection(0.0, 0.2, 0.5, EdgeCut::Custom, 90.0).ok && RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 149.0).ok && RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 0.0).ok && !RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 149.9999999).ok && RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 149.9999).ok,
                "refused: pitch -1 or 90, zero or negative thickness, negative overhang, custom 180 or -1, a face parallel to the roof plane (custom 150 at pitch 30, horizontal or custom 0 on a flat roof)");
  // edge settings
  const std::vector<int> planes = {0, 0, 1, 1};
  const EdgeChoice roof_cut{EdgeCut::Perpendicular, 90.0};
  const std::vector<EdgeSetting> a = ResolveEdgeSettings(planes, 0.6, roof_cut, {{1, 0.9}}, {{2, {EdgeCut::Custom, 45.0}}});
  d8test::Check(a.size() == 4 && Near(a[0].overhang, 0.6) && Near(a[1].overhang, 0.6) && Near(a[2].overhang, 0.9) && Near(a[3].overhang, 0.9) && a[0].cut == EdgeCut::Perpendicular && a[1].cut == EdgeCut::Perpendicular && a[2].cut == EdgeCut::Custom && Near(a[2].custom_degrees, 45.0) && a[3].cut == EdgeCut::Perpendicular,
                "eaves: the roof overhang 0.6 holds for plane 0, plane 1 has 0.9, edge 2 has a custom 45 degree cut and the other edges keep the roof's perpendicular cut");
  const std::vector<EdgeSetting> b = ResolveEdgeSettings(planes, 0.6, {EdgeCut::Vertical, 90.0}, {}, {});
  d8test::Check(b.size() == 4 && Near(b[2].overhang, 0.6) && b[3].cut == EdgeCut::Vertical && Near(b[3].custom_degrees, 90.0) && ResolveEdgeSettings(planes, 0.0, {EdgeCut::Horizontal, 0.0}, {{0, 0.0}}, {}).size() == 4 && ResolveEdgeSettings({}, 0.6, roof_cut, {}, {}).empty(),
                "with no overrides every edge has the roof's overhang and cut; an overhang of 0 is allowed; no edges give nothing");
  d8test::Check(ResolveEdgeSettings({0, -1}, 0.6, roof_cut, {}, {}).empty() && ResolveEdgeSettings(planes, 0.6, roof_cut, {}, {{4, {EdgeCut::Vertical, 90}}}).empty() && ResolveEdgeSettings(planes, 0.6, roof_cut, {}, {{-1, {EdgeCut::Vertical, 90}}}).empty() &&
                    ResolveEdgeSettings(planes, 0.6, roof_cut, {}, {{1, {EdgeCut::Vertical, 90}}, {1, {EdgeCut::Horizontal, 0}}}).empty() && ResolveEdgeSettings(planes, 0.6, roof_cut, {{5, 1.0}}, {}).empty() && ResolveEdgeSettings(planes, 0.6, roof_cut, {{0, 1.0}, {0, 2.0}}, {}).empty() &&
                    ResolveEdgeSettings(planes, -0.1, roof_cut, {}, {}).empty() && ResolveEdgeSettings(planes, 0.6, roof_cut, {{0, -0.5}}, {}).empty() && ResolveEdgeSettings(planes, 0.6, roof_cut, {{0, 1.0}}, {{3, {EdgeCut::Vertical, 90}}}).size() == 4,
                "refused: a negative plane number, an override of an edge that does not exist, the same edge or plane given twice, an overhang for a plane no edge uses, negative overhangs");
  d8test::Check(ResolveEdgeSettings(planes, 0.6, roof_cut, {{0, 1.5}}, {})[1].overhang == 1.5 && ResolveEdgeSettings(planes, 0.6, roof_cut, {{0, 1.5}}, {})[2].overhang == 0.6 && ResolveEdgeSettings(planes, 0.6, roof_cut, {{0, 0.0}}, {})[0].overhang == 0.0, "a plane overhang applies to every edge of that plane (also a value of 0) and to no other");
  (void)s30;
  d8test::Check(!RoofEdgeSection(90.0, 0.2, 0.5, EdgeCut::Vertical, 0).error.empty() && !RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 150.0).error.empty() && !RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Custom, 180.0).error.empty() && RoofEdgeSection(30.0, 0.2, 0.5, EdgeCut::Vertical, 0).error.empty(), "edge section refusals carry a message");
}

}  // namespace
