// Tests of the wall functions of include/dino8/kernel/sq15_bim_calc.h for the Register rows D8-REVIT-ARCH-0005 (layered wall type with core boundaries and function
// priority), D8-REVIT-ARCH-0112 (slanted wall) and D8-REVIT-ARCH-0141 (tapered wall), and of CutAndFill of bim10_site.h for D8-REVIT-MASS-0024. Expected values come from
// sums of layer thicknesses, right-triangle trigonometry (a wall tilted by a has height / cos a up its face) and trapezoid and prism volumes, worked out by hand
// (the irrational ones with a separate python line).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/bim10_site.h"
#include "dino8/kernel/sq15_bim_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
WallLayer L(const char* name, const char* mat, double t, int prio) {
  WallLayer l;
  l.name = name;
  l.material = mat;
  l.thickness = t;
  l.priority = prio;
  return l;
}
WallLayer Core() {
  WallLayer l;
  l.name = "core boundary";
  l.core_boundary = true;
  return l;
}

// D8-REVIT-ARCH-0005: "Define a wall type as ordered layers (core boundary, finish, structure, membrane) with thickness, material and function priority."
// Exterior to interior: brick finish 0.100 (priority 5), felt membrane 0.010 (4), core boundary, concrete block structure 0.200 (1), mineral wool 0.080 (3), core boundary, plaster
// finish 0.015 (5). Total 0.405; layer starts from the exterior face 0, 0.100, 0.110, then the marker at 0.110, 0.110 (block), 0.310 (wool), the marker at 0.390, 0.390 (plaster);
// the core runs from 0.110 to 0.390 (thickness 0.280, centre 0.250). Priority order of the real layers: block (1), wool (3), felt (4), brick (5), plaster (5): indices 3, 4, 1, 0, 6
// (equal priorities keep the layer order). With no markers the whole wall is the core (0 to the total, centre total/2). Reversing the order moves every start (the plaster first: 0, 0.015, ...).
// Refused: one or three markers, markers with no layer between them, a zero or negative thickness. No layers at all: total 0, no core.
D8_EXTRA_TEST(Sq15WallTypeLayersCoreBoundaryAndPriority) {
  const std::vector<WallLayer> w = {L("finish", "brick", 0.100, 5), L("membrane", "felt", 0.010, 4), Core(), L("structure", "concrete block", 0.200, 1), L("thermal", "mineral wool", 0.080, 3), Core(), L("finish", "plaster", 0.015, 5)};
  const WallStructure s = AnalyseWallLayers(w);
  d8test::Check(s.ok && Near(s.total, 0.405) && s.layer_start.size() == 7 && Near(s.layer_start[0], 0.0) && Near(s.layer_start[1], 0.100) && Near(s.layer_start[2], 0.110) && Near(s.layer_start[3], 0.110) && Near(s.layer_start[4], 0.310) && Near(s.layer_start[5], 0.390) && Near(s.layer_start[6], 0.390), "wall type: total thickness and the start of every layer from the exterior face");
  d8test::Check(s.has_core && Near(s.core_face_exterior, 0.110) && Near(s.core_face_interior, 0.390) && Near(s.core_thickness, 0.280) && Near(s.core_centre, 0.250), "wall type: the core runs between the two boundaries");
  d8test::Check(LayersByPriority(w) == std::vector<int>({3, 4, 1, 0, 6}), "wall type: layers by function priority, ties in layer order, markers left out");
  const WallStructure plain = AnalyseWallLayers({L("a", "x", 0.1, 1), L("b", "y", 0.3, 2)});
  d8test::Check(plain.ok && plain.has_core && Near(plain.total, 0.4) && plain.core_face_exterior == 0.0 && Near(plain.core_face_interior, 0.4) && Near(plain.core_thickness, 0.4) && Near(plain.core_centre, 0.2) && Near(plain.layer_start[1], 0.1), "wall type: without markers the whole wall is the core");
  const WallStructure rev = AnalyseWallLayers({L("finish", "plaster", 0.015, 5), Core(), L("structure", "concrete block", 0.200, 1), Core(), L("finish", "brick", 0.100, 5)});
  d8test::Check(rev.ok && Near(rev.layer_start[2], 0.015) && Near(rev.core_face_exterior, 0.015) && Near(rev.core_face_interior, 0.215) && Near(rev.total, 0.315) && Near(rev.layer_start[4], 0.215), "wall type: the order of the layers decides their positions");
  d8test::Check(!AnalyseWallLayers({L("a", "x", 0.1, 1), Core(), L("b", "y", 0.1, 1)}).ok && !AnalyseWallLayers({Core(), L("a", "x", 0.1, 1), Core(), L("b", "y", 0.1, 1), Core()}).ok && !AnalyseWallLayers({L("a", "x", 0.1, 1), Core(), Core(), L("b", "y", 0.1, 1)}).ok, "wall type: one marker, three markers, empty core are refused");
  d8test::Check(!AnalyseWallLayers({L("a", "x", 0.0, 1)}).ok && !AnalyseWallLayers({L("a", "x", -0.1, 1)}).ok && !AnalyseWallLayers({L("a", "x", 0.1, 1), L("b", "y", 0.0, 1)}).ok, "wall type: a layer needs a positive thickness");
  d8test::Check(AnalyseWallLayers({L("a", "x", 0.1, 1), Core(), L("b", "y", 0.1, 1)}).error == "a wall has no or exactly two core boundaries" && AnalyseWallLayers({L("a", "x", 0.1, 1), Core(), Core(), L("b", "y", 0.1, 1)}).error == "the core must hold at least one layer" && AnalyseWallLayers({L("a", "x", 0.0, 1)}).error == "every layer needs a positive thickness" && AnalyseWallLayers({L("a", "x", 0.1, 1), Core(), L("b", "y", 0.0, 1), Core()}).error == "every layer needs a positive thickness", "wall type: a refusal says why");
  const WallStructure none = AnalyseWallLayers({});
  d8test::Check(none.ok && none.total == 0.0 && !none.has_core && none.layer_start.empty(), "wall type: no layers, no core");
  d8test::Check(AnalyseWallLayers({L("a", "x", 0.1, 1), Core(), L("b", "y", 0.1, 1), Core(), L("c", "z", 0.1, 1)}).ok && LayersByPriority({}).empty() && LayersByPriority({Core()}).empty(), "wall type: a core of one layer is fine; no layers have no priority order");
}

// D8-REVIT-ARCH-0112: "Slant a wall by an angle from vertical with its layers following the tilt."
// Length 6, height 3, layers 0.2 and 0.1 (perpendicular thickness, total 0.3), tilt 30 degrees: top shifts 3 tan 30 = 1.7320508, the face is 3 / cos 30 = 3.4641016 long up its slope, face area 6 x 3.4641016 =
// 20.7846097, layer volumes 20.7846097 x 0.2 = 4.1569219 and x 0.1 = 2.0784610 (total 6.2353829), plan widths 0.2 / cos 30 = 0.2309401 and 0.1 / cos 30 = 0.1154701 (total 0.3464102). Tilt 0: top offset 0, face 18, volume
// 5.4 (the plain 6 x 3 x 0.3), widths equal to the thicknesses. Tilt 45: slant height 3 sqrt 2 = 4.2426407, top offset 3. A larger tilt gives a larger volume (tilt 60: face 36, volume 10.8, offset 5.196152). Refused: tilt
// 90, 95 or negative; a non-positive length, height or layer thickness; no layers.
D8_EXTRA_TEST(Sq15SlantedWallLayersFollowTheTilt) {
  const SlantedWallResult w = SlantedWall(6.0, 3.0, {0.2, 0.1}, 30.0);
  d8test::Check(w.ok && Near(w.top_offset, 1.7320508075688772) && Near(w.slant_height, 3.4641016151377544) && Near(w.face_area, 20.784609690826528, 1e-11) && Near(w.volume, 6.235382907247958, 1e-11), "slanted wall: 30 degrees over 3 m");
  d8test::Check(w.layer_volumes.size() == 2 && Near(w.layer_volumes[0], 4.156921938165306, 1e-11) && Near(w.layer_volumes[1], 2.078460969082653, 1e-11) && w.layer_plan_widths.size() == 2 && Near(w.layer_plan_widths[0], 0.2309401076758503) && Near(w.layer_plan_widths[1], 0.11547005383792515) && Near(w.plan_width, 0.3464101615137754), "slanted wall: each layer follows the tilt, plan widths grow by 1 / cos");
  const SlantedWallResult v = SlantedWall(6.0, 3.0, {0.2, 0.1}, 0.0);
  d8test::Check(v.ok && v.top_offset == 0.0 && Near(v.slant_height, 3.0) && Near(v.face_area, 18.0) && Near(v.volume, 5.4) && Near(v.plan_width, 0.3) && Near(v.layer_plan_widths[0], 0.2), "slanted wall: a vertical wall is the plain prism");
  const SlantedWallResult d = SlantedWall(6.0, 3.0, {0.2, 0.1}, 45.0);
  const SlantedWallResult s60 = SlantedWall(6.0, 3.0, {0.2, 0.1}, 60.0);
  d8test::Check(d.ok && Near(d.slant_height, 4.242640687119285) && Near(d.top_offset, 3.0, 1e-12) && s60.ok && Near(s60.face_area, 36.0, 1e-11) && Near(s60.volume, 10.8, 1e-11) && Near(s60.top_offset, 5.196152422706632, 1e-11) && s60.volume > d.volume && d.volume > w.volume, "slanted wall: 45 and 60 degrees");
  d8test::Check(!SlantedWall(6, 3, {0.3}, 90.0).ok && !SlantedWall(6, 3, {0.3}, 95.0).ok && !SlantedWall(6, 3, {0.3}, -1.0).ok && SlantedWall(6, 3, {0.3}, 89.9).ok && !SlantedWall(0, 3, {0.3}, 10.0).ok && !SlantedWall(6, 0, {0.3}, 10.0).ok && !SlantedWall(6, 3, {}, 10.0).ok && !SlantedWall(6, 3, {0.3, 0.0}, 10.0).ok && !SlantedWall(6, 3, {-0.3}, 10.0).ok, "slanted wall: a tilt of 90 degrees or more, a negative tilt, empty or non-positive input are refused");
  d8test::Check(SlantedWall(0, 3, {0.3}, 10.0).error == "length and height must be positive" && SlantedWall(6, 3, {0.3}, 95.0).error == "the angle must be from 0 up to, not including, 90 degrees" && SlantedWall(6, 3, {}, 10.0).error == "a wall needs at least one layer" && SlantedWall(6, 3, {0.3, 0.0}, 10.0).error == "every layer needs a positive thickness" && !SlantedWall(6, -3, {0.3}, 10.0).ok && !SlantedWall(-6, 3, {0.3}, 10.0).ok && SlantedWall(6, 3, {0.3}, 0.0).ok, "slanted wall: a refusal says why");
  d8test::Check(Near(SlantedWall(6, 3, {0.3}, 30.0).volume, w.volume) && Near(SlantedWall(12, 3, {0.3}, 30.0).volume, 2 * w.volume, 1e-11) && Near(SlantedWall(6, 6, {0.3}, 30.0).volume, 2 * w.volume, 1e-11), "slanted wall: the layer split does not change the volume, volume scales with length and height");
}

// D8-REVIT-ARCH-0141: "Create a wall whose thickness changes along its height by choosing a tapered cross-section on a wall type that has one variable-width layer."
// Length 10, height 3, constant layers 0.06 + 0.04 = 0.10, variable layer 0.30 at the foot and 0.10 at the head: total thickness 0.40 at the foot, 0.20 at the head, 0.30 at mid height, 0.40 - 0.2/3 =
// 0.3333333 at one metre; volumes: constant layers 10 x 3 x 0.10 = 3.0, variable layer 10 x 3 x (0.30 + 0.10)/2 = 6.0, total 9.0. No taper (0.20 at both ends) gives the prism 10 x 3 x 0.30 = 9.0;
// a head wider than the foot (0.1 to 0.3) has the same volume 9.0 mirrored: thicknesses 0.2 and 0.4. Only the variable layer tapers: the constant part of the volume does not change with the taper.
// Refused: a non-positive length or height, a negative thickness, a wall with no thickness at the foot or at the head (0 constant, 0.3 and 0).
D8_EXTRA_TEST(Sq15TaperedWallOneVariableLayer) {
  const TaperedWallResult t = TaperedWall(10.0, 3.0, 0.10, 0.30, 0.10);
  d8test::Check(t.ok && Near(t.thickness_bottom, 0.40) && Near(t.thickness_top, 0.20) && Near(t.ThicknessAt(0.0, 3.0), 0.40) && Near(t.ThicknessAt(3.0, 3.0), 0.20) && Near(t.ThicknessAt(1.5, 3.0), 0.30) && Near(t.ThicknessAt(1.0, 3.0), 0.4 - 0.2 / 3.0), "tapered wall: thickness runs linearly from foot to head");
  d8test::Check(Near(t.fixed_layers_volume, 3.0) && Near(t.variable_layer_volume, 6.0) && Near(t.volume, 9.0), "tapered wall: constant layers 3.0, variable layer 6.0, total 9.0");
  const TaperedWallResult flat = TaperedWall(10.0, 3.0, 0.10, 0.20, 0.20);
  const TaperedWallResult up = TaperedWall(10.0, 3.0, 0.10, 0.10, 0.30);
  d8test::Check(flat.ok && Near(flat.volume, 9.0) && Near(flat.thickness_bottom, 0.30) && Near(flat.thickness_top, 0.30) && up.ok && Near(up.volume, 9.0) && Near(up.thickness_bottom, 0.20) && Near(up.thickness_top, 0.40) && Near(up.ThicknessAt(1.5, 3.0), 0.30), "tapered wall: no taper is a prism, a head wider than the foot works the same way");
  const TaperedWallResult wide = TaperedWall(10.0, 3.0, 0.10, 0.50, 0.00);
  d8test::Check(wide.ok && Near(wide.fixed_layers_volume, 3.0) && Near(wide.variable_layer_volume, 7.5) && Near(wide.thickness_top, 0.10), "tapered wall: the constant layers do not change with the taper, the variable layer may vanish at the head");
  d8test::Check(TaperedWall(0, 3, 0.1, 0.3, 0.1).error == "length and height must be positive" && TaperedWall(10, 3, -0.1, 0.3, 0.1).error == "thicknesses must not be negative and the wall must have thickness at both ends" && TaperedWall(10, 3, 0.0, 0.3, 0.0).error == "thicknesses must not be negative and the wall must have thickness at both ends" && TaperedWall(10, 3, 0.0, 0.0, 0.3).error == "thicknesses must not be negative and the wall must have thickness at both ends", "tapered wall: a refusal says why");
  const TaperedWallResult low = TaperedWall(0.5, 0.5, 0.1, 0.3, 0.1);
  d8test::Check(low.ok && Near(low.volume, 0.5 * 0.5 * (0.1 + 0.2)) && Near(low.ThicknessAt(0.25, 0.5), 0.3) && TaperedWall(1.0, 1.0, 0.1, 0.3, 0.1).ok, "tapered wall: walls of 1 m and less work");
  d8test::Check(!TaperedWall(0, 3, 0.1, 0.3, 0.1).ok && !TaperedWall(10, 0, 0.1, 0.3, 0.1).ok && !TaperedWall(10, 3, -0.1, 0.3, 0.1).ok && !TaperedWall(10, 3, 0.1, -0.3, 0.1).ok && !TaperedWall(10, 3, 0.1, 0.3, -0.1).ok && !TaperedWall(10, 3, 0.0, 0.3, 0.0).ok && !TaperedWall(10, 3, 0.0, 0.0, 0.3).ok && TaperedWall(10, 3, 0.0, 0.3, 0.1).ok, "tapered wall: bad sizes and a wall without thickness at an end are refused");
}

// D8-REVIT-MASS-0024 (grids of heights at cell centres; surfaces of other kinds are split off): "Report cut and fill volumes between existing and proposed surfaces."
// Grid of 4 x 2 square cells of side 2 (area 4). Existing ground 10 everywhere. Proposed row 0: 9, 9, 11, 11; row 1: 10, 10.5, 9.5, 12. Height changes: -1, -1, +1, +1 / 0, +0.5, -0.5, +2: cut = (1 + 1 + 0.5) x 4 = 10,
// fill = (1 + 1 + 0.5 + 2) x 4 = 18, net 8. Swapping existing and proposed swaps cut and fill (cut 18, fill 10, net -8). The same surface twice gives zero. An existing ground that varies (z = 10 + i) against a flat proposed
// 12: heights changes 2, 1, 0, -1 on both rows: cut 1 x 4 x 2 = 8, fill (2 + 1) x 4 x 2 = 24. A grid of a different size, a different cell size, a zero cell or a wrong number of heights is refused.
D8_EXTRA_TEST(Sq15CutAndFillBetweenExistingAndProposed) {
  using dino8::kernel::bim10::CutAndFill;
  using dino8::kernel::bim10::GroundGrid;
  GroundGrid e;
  e.nx = 4;
  e.ny = 2;
  e.cell = 2.0;
  e.z = std::vector<double>(8, 10.0);
  GroundGrid p = e;
  p.z = {9, 9, 11, 11, 10, 10.5, 9.5, 12};
  const auto r = CutAndFill(e, p);
  d8test::Check(r.ok && Near(r.cut, 10.0) && Near(r.fill, 18.0) && Near(r.net, 8.0), "cut and fill: cut 10, fill 18, net 8");
  const auto s = CutAndFill(p, e);
  d8test::Check(s.ok && Near(s.cut, 18.0) && Near(s.fill, 10.0) && Near(s.net, -8.0), "cut and fill: swapping the surfaces swaps cut and fill");
  const auto same = CutAndFill(p, p);
  d8test::Check(same.ok && same.cut == 0.0 && same.fill == 0.0 && same.net == 0.0, "cut and fill: the same surface twice moves no earth");
  GroundGrid slope = e, flat = e;
  slope.z = {10, 11, 12, 13, 10, 11, 12, 13};
  flat.z = std::vector<double>(8, 12.0);
  const auto t = CutAndFill(slope, flat);
  d8test::Check(t.ok && Near(t.cut, 8.0) && Near(t.fill, 24.0) && Near(t.net, 16.0), "cut and fill: a sloping ground levelled at 12");
  GroundGrid bigger = e;
  bigger.nx = 5;
  bigger.z = std::vector<double>(10, 10.0);
  GroundGrid cell = e;
  cell.cell = 3.0;
  GroundGrid zero = e;
  zero.cell = 0.0;
  GroundGrid zero2 = zero;
  GroundGrid few = e;
  few.z.pop_back();
  GroundGrid rows3 = e;
  rows3.ny = 3;
  GroundGrid cols = e;
  cols.nx = 2;
  cols.ny = 4;
  GroundGrid nox = e;
  nox.nx = 0;
  nox.z.clear();
  GroundGrid noy = e;
  noy.ny = 0;
  noy.z.clear();
  d8test::Check(!CutAndFill(nox, nox).ok && !CutAndFill(noy, noy).ok && !CutAndFill(GroundGrid{}, GroundGrid{}).ok, "cut and fill: a grid without columns or rows is refused");
  d8test::Check(!CutAndFill(e, rows3).ok && !CutAndFill(rows3, e).ok && !CutAndFill(e, cols).ok && CutAndFill(e, e).ok, "cut and fill: the same number of heights in a different row and column count is refused");
  d8test::Check(!CutAndFill(e, bigger).ok && !CutAndFill(e, cell).ok && !CutAndFill(zero, zero2).ok && !CutAndFill(e, few).ok && !CutAndFill(few, e).ok, "cut and fill: different sizes, cell sizes, a zero cell or missing heights are refused");
  GroundGrid half = e, halfp = e;
  half.z = {10, 10, 10, 10, 10, 10, 10, 10};
  halfp.z = {10.25, 10.25, 10.25, 10.25, 9.75, 9.75, 9.75, 9.75};
  const auto m = CutAndFill(half, halfp);
  d8test::Check(m.ok && Near(m.cut, 4.0) && Near(m.fill, 4.0) && Near(m.net, 0.0), "cut and fill: equal cut and fill give a zero net");
}

}  // namespace
