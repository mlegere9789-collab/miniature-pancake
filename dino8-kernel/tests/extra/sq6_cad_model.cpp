// SQ6 cad squad: drafting objects (kernel header cad2d_model.h): parallel strokes and multilines with their styles, colour fill schemes, partial display of composite structure and the legacy CHANGE
// command. The expected points are worked out on paper in the comments (offset lines, the mitre formula, the geometry of cap lines and arcs, the shoelace area).
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_model.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(c2::P2 p, double x, double y, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol); }
double Area(const std::vector<c2::P2>& p) {
  double a = 0;
  for (size_t i = 0; i < p.size(); ++i) { const c2::P2 q = p[(i + 1) % p.size()]; a += p[i].x * q.y - q.x * p[i].y; }
  return std::fabs(a) / 2;
}

// D8-RHINO-ANNOT-0047: "Rhino 9: draw walls, paths and other parallel geometry in one stroke." (Narrowed to the geometry: all parallel copies of one stroke from one call.)
// The path (0,0)-(10,0)-(10,10) offset 1 to the left (the left of the direction of travel) is (0,1)-(9,1)-(9,10): the first segment moves up, the second moves toward -x, the corner is
// their intersection (9,1). To the right: (0,-1)-(11,-1)-(11,10). A turn of 45 degrees, (0,0)-(10,0)-(20,10), offset 1: the corner lies on y = 1 and 1 away from the second segment's line:
// x = 10 - (sqrt2 - 1) = 9.58579, and in general every mitre point is exactly |d| from both original lines. The closed square (0,0),(10,0),(10,10),(0,10) offset 1 inwards is
// (1,1),(9,1),(9,9),(1,9); outwards (-1) it is (-1,-1),(11,-1),(11,11),(-1,11). Three offsets {1,-1,2} in one call give three strokes; offset 0 returns the stroke itself. A hairpin
// (0,0)-(10,0)-(0,1) has a mitre 20 offsets long: it is bevelled (4 points instead of 3) under the default limit, and with a large limit the single mitre point is still |d| from both lines.
D8_EXTRA_TEST(Sq6CadParallelStrokes) {
  const std::vector<c2::P2> l = {{0, 0}, {10, 0}, {10, 10}};
  auto left = c2::OffsetPolyline(l, 1, false);
  auto right = c2::OffsetPolyline(l, -1, false);
  d8test::Check(left.size() == 3 && NearP(left[0], 0, 1) && NearP(left[1], 9, 1) && NearP(left[2], 9, 10) && right.size() == 3 && NearP(right[0], 0, -1) && NearP(right[1], 11, -1) && NearP(right[2], 11, 10),
                "parallel strokes: an L path offset 1 to the left and 1 to the right, mitred at the corner");
  const std::vector<c2::P2> bend = {{0, 0}, {10, 0}, {20, 10}};
  const auto b = c2::OffsetPolyline(bend, 1, false);
  const double nx = -std::sin(c2::kPi / 4), ny = std::cos(c2::kPi / 4);  // left normal of the second segment
  d8test::Check(b.size() == 3 && Near(b[1].x, 10 - (std::sqrt(2.0) - 1)) && Near(b[1].y, 1) && Near((b[1].x - 10) * nx + (b[1].y - 0) * ny, 1.0),
                "parallel strokes: at a 45 degree turn the mitre point is on y = 1 and 1 from the second segment");
  const std::vector<c2::P2> sq = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  const auto in = c2::OffsetPolyline(sq, 1, true), out = c2::OffsetPolyline(sq, -1, true);
  d8test::Check(in.size() == 4 && NearP(in[0], 1, 1) && NearP(in[1], 9, 1) && NearP(in[2], 9, 9) && NearP(in[3], 1, 9) && out.size() == 4 && NearP(out[0], -1, -1) && NearP(out[1], 11, -1) && NearP(out[2], 11, 11) && NearP(out[3], -1, 11),
                "parallel strokes: a closed square offset 1 inwards and outwards");
  d8test::Check(Near(Area(in), 64) && Near(Area(out), 144), "parallel strokes: the inner square has area 8 x 8, the outer 12 x 12");
  const auto many = c2::ParallelStrokes(l, {1, -1, 2});
  d8test::Check(many.size() == 3 && NearP(many[0][1], 9, 1) && NearP(many[1][1], 11, -1) && NearP(many[2][1], 8, 2) && NearP(many[2][2], 8, 10) && c2::OffsetPolyline(l, 0, false)[1].x == 10, "parallel strokes: several offsets at once, offset 0 is the stroke itself");
  const std::vector<c2::P2> hair = {{0, 0}, {10, 0}, {0, 1}};
  const auto bev = c2::OffsetPolyline(hair, 1, false);
  const auto mit = c2::OffsetPolyline(hair, 1, false, 1e9);
  const double hl = std::hypot(-10.0, 1.0), hnx = -1.0 / hl, hny = -10.0 / hl;  // left normal of the second segment
  d8test::Check(bev.size() == 4 && mit.size() == 3 && Near(mit[1].y, 1.0, 1e-9) && Near((mit[1].x - 10) * hnx + (mit[1].y - 0) * hny, 1.0, 1e-9), "parallel strokes: a hairpin is bevelled (4 points); with a huge limit the mitre point is still 1 from both lines");
  d8test::Check(c2::OffsetPolyline({{0, 0}}, 1, false).empty() && c2::OffsetPolyline({{0, 0}, {1, 0}}, 1, true).empty() && c2::OffsetPolyline({{0, 0}, {0, 0}}, 1, false).empty() && c2::OffsetPolyline({{0, 0}, {5, 0}, {5, 0}, {5, 5}}, 1, false).size() == 3,
                "parallel strokes: one point, a two-point closed path and a zero-length stroke give nothing; a repeated point is dropped");
}

// D8-AUTOCAD-DRAW-0022: "Create, modify and manage multiline styles defining element offsets, colors and linetypes, start/end caps (line, outer arc, inner arcs, angle), background fill and joint display."
// Straight path (0,0)-(10,0), elements +0.5 (colour 1, DASHED) and -0.5 (colour 3, CONTINUOUS): the lines are y = 0.5 and y = -0.5 with their colours and linetypes. A start line cap joins
// (0,0.5) and (0,-0.5). An end outer arc is the semicircle on (10,0.5)-(10,-0.5): centre (10,0), radius 0.5, counter-clockwise from 270 to 90 degrees (bulging to +x); at the start it runs 90 to 270. With
// four elements (0.5, 0.25, -0.25, -0.5) inner arcs join the inner pair: centre (10,0), radius 0.25 (three elements have no inner pair, six have two). A 60 degree start angle slants the ends: element o ends
// at (o cot60, o), cot60 = 0.57735, so the cap line runs (0.288675,0.5)-(-0.288675,-0.5). On the L path (0,0)-(10,0)-(10,10) the elements bend at (9.5,0.5) and (10.5,-0.5) and the joint line joins
// them; the straight path has no joint. Fill is the polygon of the outer elements, area 10 x 1 = 10. The style table starts with STANDARD (two elements at +-0.5); duplicates in any case, no elements,
// 17 elements and a cap angle of 0 or 180 are refused; a style in use cannot be modified, renamed or deleted; STANDARD and the current style cannot be deleted.
D8_EXTRA_TEST(Sq6CadMultilineStyles) {
  const std::vector<c2::P2> path = {{0, 0}, {10, 0}};
  c2::MlStyle st;
  st.name = "WALL";
  st.elements = {{-0.5, 3, "CONTINUOUS"}, {0.5, 1, "DASHED"}};  // given out of order on purpose
  c2::MlGeometry g = c2::BuildMultiline(path, st);
  d8test::Check(g.elements.size() == 2 && NearP(g.elements[0].pts[0], 0, 0.5) && NearP(g.elements[0].pts[1], 10, 0.5) && g.elements[0].color == 1 && g.elements[0].linetype == "DASHED" && NearP(g.elements[1].pts[0], 0, -0.5) &&
                    g.elements[1].color == 3 && g.elements[1].linetype == "CONTINUOUS" && g.cap_lines.empty() && g.cap_arcs.empty() && g.joints.empty() && g.fill_polygon.empty(),
                "multiline: element lines at +-0.5 carry their colours and linetypes; no caps, joints or fill unless asked");
  st.start.line = true;
  st.end.outer_arc = true;
  g = c2::BuildMultiline(path, st);
  d8test::Check(g.cap_lines.size() == 1 && NearP(g.cap_lines[0].a, 0, 0.5) && NearP(g.cap_lines[0].b, 0, -0.5) && g.cap_arcs.size() == 1 && NearP(g.cap_arcs[0].centre, 10, 0) && Near(g.cap_arcs[0].radius, 0.5) && Near(g.cap_arcs[0].a0, 270) && Near(g.cap_arcs[0].a1, 90),
                "multiline: a line cap at the start, an outer arc at the end (centre (10,0), radius 0.5, 270 to 90 degrees)");
  st.start.outer_arc = true;
  st.start.line = false;
  g = c2::BuildMultiline(path, st);
  d8test::Check(g.cap_arcs.size() == 2 && NearP(g.cap_arcs[0].centre, 0, 0) && Near(g.cap_arcs[0].a0, 90) && Near(g.cap_arcs[0].a1, 270), "multiline: the start arc bulges to -x (90 to 270 degrees)");
  c2::MlStyle four;
  four.elements = {{0.5, 1, "A"}, {0.25, 2, "A"}, {-0.25, 2, "A"}, {-0.5, 1, "A"}};
  four.end.inner_arcs = true;
  g = c2::BuildMultiline(path, four);
  d8test::Check(g.cap_arcs.size() == 1 && NearP(g.cap_arcs[0].centre, 10, 0) && Near(g.cap_arcs[0].radius, 0.25), "multiline: inner arcs join the inner pair of four elements (radius 0.25)");
  four.end.outer_arc = true;
  g = c2::BuildMultiline(path, four);
  c2::MlStyle three;
  three.elements = {{0.5, 1, "A"}, {0, 1, "A"}, {-0.5, 1, "A"}};
  three.end.inner_arcs = true;
  c2::MlStyle six;
  for (double o : {0.5, 0.3, 0.1, -0.1, -0.3, -0.5}) six.elements.push_back({o, 1, "A"});
  six.end.inner_arcs = true;
  d8test::Check(g.cap_arcs.size() == 2 && c2::BuildMultiline(path, three).cap_arcs.empty() && c2::BuildMultiline(path, six).cap_arcs.size() == 2, "multiline: inner arcs: one pair for four elements, none for three, two pairs for six; outer arc adds one");
  c2::MlStyle ang;
  ang.elements = {{0.5, 1, "A"}, {-0.5, 1, "A"}};
  ang.start.line = true;
  ang.start.angle_deg = 60;
  g = c2::BuildMultiline(path, ang);
  d8test::Check(g.cap_lines.size() == 1 && NearP(g.cap_lines[0].a, 0.5 / std::tan(c2::kPi / 3), 0.5, 1e-9) && NearP(g.cap_lines[0].b, -0.5 / std::tan(c2::kPi / 3), -0.5, 1e-9) && NearP(g.elements[0].pts[0], 0.288675134, 0.5, 1e-8),
                "multiline: a 60 degree cap angle slants the ends to (+-0.288675, +-0.5)");
  c2::MlStyle joint = ang;
  joint.start.line = false;
  joint.show_joints = true;
  const std::vector<c2::P2> lpath = {{0, 0}, {10, 0}, {10, 10}};
  g = c2::BuildMultiline(lpath, joint);
  d8test::Check(g.joints.size() == 1 && NearP(g.joints[0].a, 9.5, 0.5) && NearP(g.joints[0].b, 10.5, -0.5) && c2::BuildMultiline(path, joint).joints.empty(), "multiline: the joint line joins the mitre points (9.5,0.5) and (10.5,-0.5); a straight path has none");
  c2::MlStyle fill = ang;
  fill.fill = true;
  g = c2::BuildMultiline(path, fill);
  d8test::Check(g.fill_polygon.size() == 4 && Near(Area(g.fill_polygon), 10.0) && c2::BuildMultiline(path, ang).fill_polygon.empty(), "multiline: the background fill is the polygon of the outer elements, area 10");
  d8test::Check(c2::BuildMultiline({{0, 0}}, st).elements.empty() && c2::BuildMultiline(path, c2::MlStyle()).elements.empty(), "multiline: a one-point path or a style without elements gives nothing");

  c2::MlStyleTable tab;
  const c2::MlStyle* std_style = tab.Find("standard");
  d8test::Check(std_style && std_style->elements.size() == 2 && Near(std_style->elements[0].offset, 0.5) && Near(std_style->elements[1].offset, -0.5) && tab.current() == "STANDARD", "style table: STANDARD has two elements at +-0.5 and is current");
  c2::MlStyle wall;
  wall.elements = {{0.5, 1, "A"}, {-0.5, 1, "A"}};
  c2::MlStyle too_many;
  for (int i = 0; i < 17; ++i) too_many.elements.push_back({i * 0.1, 1, "A"});
  c2::MlStyle flat = wall;
  flat.end.angle_deg = 180;
  c2::MlStyle zero = wall;
  zero.start.angle_deg = 0;
  d8test::Check(tab.Create("WALL", wall) && !tab.Create("wall", wall) && !tab.Create("", wall) && !tab.Create("EMPTY", c2::MlStyle()) && !tab.Create("BIG", too_many) && !tab.Create("FLAT", flat) && !tab.Create("ZERO", zero),
                "style table: a new style is created; duplicates in any case, empty names, no elements, 17 elements and a cap angle of 0 or 180 are refused");
  c2::MlStyle wall2 = wall;
  wall2.fill = true;
  wall2.elements.push_back({0, 2, "B"});
  d8test::Check(tab.Modify("WALL", wall2) && tab.Find("WALL")->elements.size() == 3 && tab.Find("WALL")->fill && tab.Find("WALL")->name == "WALL" && !tab.Modify("NOPE", wall2) && !tab.Modify("WALL", c2::MlStyle()), "style table: modify replaces the definition; a missing style or an invalid one is refused");
  tab.MarkUsed("WALL", 1);
  d8test::Check(!tab.Modify("WALL", wall) && !tab.Rename("WALL", "WALL2") && !tab.Delete("WALL"), "style table: a style in use cannot be modified, renamed or deleted");
  tab.MarkUsed("WALL", -1);
  d8test::Check(tab.Rename("WALL", "WALL2") && tab.Find("WALL2") && !tab.Find("WALL") && !tab.Rename("STANDARD", "S") && !tab.Rename("WALL2", "standard") && tab.SetCurrent("wall2") && tab.current() == "WALL2" && !tab.Delete("WALL2") && !tab.SetCurrent("nope"),
                "style table: rename works, STANDARD cannot be renamed, the current style cannot be deleted, an unknown style cannot become current");
  d8test::Check(tab.SetCurrent("STANDARD") && !tab.Delete("STANDARD") && tab.Delete("WALL2") && !tab.Find("WALL2") && tab.Names().size() == 1, "style table: STANDARD cannot be deleted, an unused non-current style can");
}

// D8-REVIT-ANNOT-0035: "Place a duct or pipe legend in an MEP view that keys the color fill scheme, with colors assigned by value or by range of a chosen attribute such as flow."
// (Narrowed to the scheme and the legend contents; placing the legend in a view is a separate row.) By value: 0.5 red, 1.0 green, 2.0 blue; value 1.0 is green, 1.5 is not coloured, 0.5000000001
// counts as 0.5. By range [0,50) A, [50,100) B, [100,200) C: 0 and 49.999 are A, 50 is B (the lower end belongs to its range), 99.9 B, 100 C, 200 and -1 are outside. The legend lists the
// entries in ascending order whatever order they were entered in: "0.5", "1", "2" and "0 - 50", "50 - 100", "100 - 200". Overlapping ranges ([0,60) and [50,100)), a range with lo >= hi, duplicate
// values and an empty scheme are invalid. Ducts with Flow 20, 75, 150 and one with only Velocity get colours A, B, C and none.
D8_EXTRA_TEST(Sq6CadColorFillScheme) {
  c2::ColorScheme v;
  v.attribute = "Flow";
  v.entries = {{2.0, 0, 0x0000FF}, {0.5, 0, 0xFF0000}, {1.0, 0, 0x00FF00}};
  d8test::Check(c2::SchemeValid(v) && c2::ColorOfValue(v, 1.0) == 0x00FF00 && c2::ColorOfValue(v, 0.5) == 0xFF0000 && c2::ColorOfValue(v, 2.0) == 0x0000FF && c2::ColorOfValue(v, 1.5) == -1 && c2::ColorOfValue(v, 0.5000000001) == 0xFF0000,
                "colour fill by value: exact values are coloured, other values are not");
  const auto lv = c2::LegendRows(v);
  d8test::Check(lv.size() == 3 && lv[0].label == "0.5" && lv[0].rgb == 0xFF0000 && lv[1].label == "1" && lv[2].label == "2" && lv[2].rgb == 0x0000FF, "colour fill by value: the legend lists the values in ascending order");
  c2::ColorScheme r;
  r.by_range = true;
  r.attribute = "Flow";
  r.entries = {{100, 200, 3}, {0, 50, 1}, {50, 100, 2}};
  d8test::Check(c2::SchemeValid(r) && c2::ColorOfValue(r, 0) == 1 && c2::ColorOfValue(r, 49.999) == 1 && c2::ColorOfValue(r, 50) == 2 && c2::ColorOfValue(r, 99.9) == 2 && c2::ColorOfValue(r, 100) == 3 && c2::ColorOfValue(r, 200) == -1 && c2::ColorOfValue(r, -1) == -1,
                "colour fill by range: the lower end of a range belongs to it, the upper end to the next, outside values are not coloured");
  const auto lr = c2::LegendRows(r);
  d8test::Check(lr.size() == 3 && lr[0].label == "0 - 50" && lr[1].label == "50 - 100" && lr[2].label == "100 - 200" && lr[0].rgb == 1 && lr[2].rgb == 3, "colour fill by range: the legend lists the ranges in ascending order");
  const std::vector<std::map<std::string, double>> ducts = {{{"Flow", 20}}, {{"Flow", 75}}, {{"Flow", 150}}, {{"Velocity", 3}}, {{"Flow", 500}}};
  const auto col = c2::ColorElements(r, ducts);
  d8test::Check(col == std::vector<int>({1, 2, 3, -1, -1}), "colour fill: ducts are coloured by their Flow; one without Flow and one beyond the last range get none");
  r.attribute = "Velocity";
  d8test::Check(c2::ColorElements(r, ducts) == std::vector<int>({-1, -1, -1, 1, -1}) && c2::ColorElements(r, {{{"Velocity", 75}}})[0] == 2, "colour fill: the scheme follows the chosen attribute (Velocity 3 is in [0,50), the Flow ducts have none)");
  c2::ColorScheme bad = r;
  bad.entries = {{0, 60, 1}, {50, 100, 2}};
  c2::ColorScheme inverted = r;
  inverted.entries = {{10, 10, 1}};
  c2::ColorScheme dup = v;
  dup.entries = {{1.0, 0, 1}, {1.0, 0, 2}};
  d8test::Check(!c2::SchemeValid(bad) && !c2::SchemeValid(inverted) && !c2::SchemeValid(dup) && !c2::SchemeValid(c2::ColorScheme()), "colour fill: overlapping ranges, an empty range, duplicate values and an empty scheme are invalid");
}

// D8-ARCHICAD-GRAPHIC-0014: "Display structure as the entire model, without finishes, core only, or with load-bearing elements reduced to their cores, driven by core/finish flags on composite skins and
// veneers." (Narrowed to composite skins; veneers are a separate row.) Skins from the first face: finish 10, other 30, core 200, finish 15 (total 255). Entire shows all four. Without finishes shows
// the middle two at 10-40 and 40-240 (they keep their place). Core only shows 40-240. Load-bearing reduced to core: a load-bearing wall shows 40-240, a wall that is not load-bearing shows all four.
// With two core skins (100, an air gap 20 that is not core, 100) core only shows both, at 0-100 and 120-220. A composite without a core skin shows nothing in core only mode.
D8_EXTRA_TEST(Sq6CadPartialStructureDisplay) {
  const std::vector<c2::Skin> w = {{10, false, true}, {30, false, false}, {200, true, false}, {15, false, true}};
  using c2::StructureDisplay;
  const auto all = c2::ShownSkins(w, false, StructureDisplay::Entire);
  d8test::Check(all.size() == 4 && Near(all[3].to, 255) && Near(all[0].from, 0), "partial display: entire shows the four skins over 255");
  const auto nofin = c2::ShownSkins(w, false, StructureDisplay::WithoutFinishes);
  d8test::Check(nofin.size() == 2 && nofin[0].index == 1 && Near(nofin[0].from, 10) && Near(nofin[0].to, 40) && nofin[1].index == 2 && Near(nofin[1].from, 40) && Near(nofin[1].to, 240), "partial display: without finishes keeps the other skins in place (10-40, 40-240)");
  const auto core = c2::ShownSkins(w, false, StructureDisplay::CoreOnly);
  d8test::Check(core.size() == 1 && core[0].index == 2 && Near(core[0].from, 40) && Near(core[0].to, 240), "partial display: core only shows 40-240");
  const auto lb = c2::ShownSkins(w, true, StructureDisplay::LoadBearingCoreOnly), nlb = c2::ShownSkins(w, false, StructureDisplay::LoadBearingCoreOnly);
  d8test::Check(lb.size() == 1 && Near(lb[0].from, 40) && nlb.size() == 4 && Near(nlb[3].to, 255), "partial display: a load-bearing wall is reduced to its core, one that is not load-bearing stays whole");
  const std::vector<c2::Skin> two = {{100, true, false}, {20, false, false}, {100, true, false}};
  const auto tc = c2::ShownSkins(two, false, StructureDisplay::CoreOnly);
  d8test::Check(tc.size() == 2 && Near(tc[0].from, 0) && Near(tc[0].to, 100) && Near(tc[1].from, 120) && Near(tc[1].to, 220), "partial display: two core skins keep their positions (0-100 and 120-220)");
  const std::vector<c2::Skin> none = {{100, false, false}};
  d8test::Check(c2::ShownSkins(none, true, StructureDisplay::CoreOnly).empty() && c2::ShownSkins(none, true, StructureDisplay::LoadBearingCoreOnly).empty() && c2::ShownSkins(none, true, StructureDisplay::Entire).size() == 1 && c2::ShownSkins({}, true, StructureDisplay::Entire).empty(),
                "partial display: a composite without a core skin shows nothing in the core modes");
}

// D8-AUTOCAD-MODIFY-0055: "Provide the legacy CHANGE command that edits existing objects, moving the nearest line endpoint, resizing circles, relocating text and blocks, and altering properties such as
// color, elevation, layer, linetype, linetype scale, lineweight, thickness, transparency, material and annotative."
// Line (0,0)-(10,0): a change point (2,3) is 3.61 from the first end and 8.54 from the second, so the first end moves there; (9,1) is nearer the second end; (5,5) is equally far from both, the first
// moves. A circle at the origin changed to (3,4) has radius 5 (the 3-4-5 triangle); a point at the centre is refused. Text and a block are relocated to the point; the text then takes style, height, rotation
// and contents; a height of 0 is refused; a block's rotation changes, a text's is not a block rotation. Properties: colour 5, ByLayer (256), ByBlock (0), but not 300, 1.5 or "red"; elevation 12.5 but not "x";
// layer WALLS (found in any case, stored as the layer's own spelling) but not an unknown layer; linetype DASHED if loaded; linetype scale 0.5 but not 0 or -1; lineweight 0.5 mm = 50, ByBlock, Default,
// but not 0.22 (not a standard weight); thickness 2.5; transparency 50, ByLayer, but not 95; material if loaded; annotative Yes/No/Y/N but not "maybe"; an unknown property is refused. A refused change
// leaves the object exactly as it was.
D8_EXTRA_TEST(Sq6CadChangeCommand) {
  c2::ChObj ln;
  ln.kind = c2::ChObj::Line;
  ln.ax = 0; ln.ay = 0; ln.bx = 10; ln.by = 0;
  d8test::Check(c2::ChangePoint(ln, 2, 3) && Near(ln.ax, 2) && Near(ln.ay, 3) && Near(ln.bx, 10) && Near(ln.by, 0), "CHANGE: the line end nearest the change point (2,3) moves there");
  ln.ax = 0; ln.ay = 0;
  d8test::Check(c2::ChangePoint(ln, 9, 1) && Near(ln.bx, 9) && Near(ln.by, 1) && Near(ln.ax, 0), "CHANGE: (9,1) is nearer the second end, which moves");
  ln.bx = 10; ln.by = 0;
  d8test::Check(c2::ChangePoint(ln, 5, 5) && Near(ln.ax, 5) && Near(ln.ay, 5) && Near(ln.bx, 10), "CHANGE: equally far from both ends, the first end moves");
  c2::ChObj ci;
  ci.kind = c2::ChObj::Circle;
  d8test::Check(c2::ChangePoint(ci, 3, 4) && Near(ci.r, 5) && !c2::ChangePoint(ci, 0, 0) && Near(ci.r, 5), "CHANGE: the circle is resized to pass through (3,4): radius 5; the centre is refused");
  c2::ChObj tx;
  tx.kind = c2::ChObj::Text;
  tx.ix = 1; tx.iy = 1; tx.height = 0.2; tx.text = "old";
  d8test::Check(c2::ChangePoint(tx, 5, 6) && Near(tx.ix, 5) && Near(tx.iy, 6) && c2::ChangeText(tx, "Arial", 0.5, 30, "Hello") && tx.style == "Arial" && Near(tx.height, 0.5) && Near(tx.rotation, 30) && tx.text == "Hello" && !c2::ChangeText(tx, "X", 0, 0, "bad") && tx.style == "Arial",
                "CHANGE: text is relocated, then takes style, height, rotation and contents; a height of 0 is refused");
  c2::ChObj bl;
  bl.kind = c2::ChObj::Block;
  d8test::Check(c2::ChangePoint(bl, 7, 8) && Near(bl.ix, 7) && Near(bl.iy, 8) && c2::ChangeBlockRotation(bl, 45) && Near(bl.rotation, 45) && !c2::ChangeBlockRotation(tx, 10) && !c2::ChangeText(bl, "S", 1, 0, "t"), "CHANGE: a block is relocated and rotated; text and block options do not cross over");
  c2::ChangeContext ctx;
  ctx.layers.insert("WALLS");
  ctx.linetypes.insert("DASHED");
  ctx.materials.insert("Brick");
  c2::ChObj o;
  o.kind = c2::ChObj::Line;
  auto P = [&](const char* w, const char* v) { return c2::ChangeProperty(o, w, v, ctx); };
  d8test::Check(P("Color", "5") && o.color == 5 && P("color", "ByLayer") && o.color == 256 && P("COLOR", "byblock") && o.color == 0 && !P("Color", "300") && !P("Color", "1.5") && !P("Color", "red") && !P("Color", "0") && o.color == 0, "CHANGE properties: colour 5, ByLayer, ByBlock; 300, 1.5, red and 0 are refused");
  d8test::Check(P("Elev", "12.5") && Near(o.elevation, 12.5) && !P("Elev", "x") && Near(o.elevation, 12.5), "CHANGE properties: elevation 12.5; text is refused");
  d8test::Check(P("LAyer", "walls") && o.layer == "WALLS" && !P("LAyer", "NOPE") && o.layer == "WALLS" && P("LAyer", "0") && o.layer == "0", "CHANGE properties: layer found in any case, an unknown layer refused");
  d8test::Check(P("LType", "dashed") && o.linetype == "DASHED" && !P("LType", "HIDDEN") && o.linetype == "DASHED", "CHANGE properties: linetype DASHED, an unloaded linetype refused");
  d8test::Check(P("ltScale", "0.5") && Near(o.ltscale, 0.5) && !P("ltScale", "0") && !P("ltScale", "-1") && Near(o.ltscale, 0.5), "CHANGE properties: linetype scale 0.5; 0 and -1 refused");
  d8test::Check(P("LWeight", "0.5") && o.lineweight == 50 && P("LWeight", "ByBlock") && o.lineweight == -2 && P("LWeight", "Default") && o.lineweight == -3 && P("LWeight", "ByLayer") && o.lineweight == -1 && !P("LWeight", "0.22") && o.lineweight == -1,
                "CHANGE properties: lineweight 0.5 mm = 50, ByBlock, Default, ByLayer; 0.22 refused");
  d8test::Check(P("Thickness", "2.5") && Near(o.thickness, 2.5) && P("TRansparency", "50") && o.transparency == 50 && P("TRansparency", "ByLayer") && o.transparency == -1 && !P("TRansparency", "95") && !P("TRansparency", "-5") && o.transparency == -1,
                "CHANGE properties: thickness 2.5, transparency 50 and ByLayer; 95 and -5 refused");
  d8test::Check(P("Material", "brick") && o.material == "Brick" && !P("Material", "Marble") && o.material == "Brick" && P("ANNotative", "Yes") && o.annotative && P("ANNotative", "n") && !o.annotative && !P("ANNotative", "maybe") && !P("Frobnicate", "1"),
                "CHANGE properties: material from the loaded ones, annotative Yes/No, unknown value or property refused");
  const c2::ChObj snapshot = o;
  P("Color", "999");
  P("LAyer", "NOPE");
  d8test::Check(o.color == snapshot.color && o.layer == snapshot.layer && o.lineweight == snapshot.lineweight && Near(o.ltscale, snapshot.ltscale), "CHANGE properties: refused changes leave the object as it was");
}

}  // namespace
