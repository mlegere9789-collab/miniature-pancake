// SQ14 drafting: XLINE, SOLID, DIMEDIT, MREDO and FINDINCLUDE (include/dino8/kernel/cad2d_sq14_draw.h). Every expected value is worked out on paper in the
// comment above its test (directions from the angle written in the case, lengths and areas from the plain arithmetic of the shape); none is read back
// from the code under test, and every test ends with refused inputs or with a case where the answer must differ.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq14_draw.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using c2::CLine;
using c2::P2;
using c2::Ucs2;
using namespace dino8::kernel::cad2d::sq14;

constexpr double kDegRad = 3.14159265358979323846 / 180.0;
bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool NearP(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }
// The line l is the line through (px,py) at `deg` from the X axis (the sign of its direction is free).
bool IsLine(const XLine& l, double px, double py, double deg, double t = 1e-9) {
  const double dx = std::cos(deg * kDegRad), dy = std::sin(deg * kDegRad);
  return Near(l.p.x * dy - l.p.y * dx, px * dy - py * dx, t) && Near(std::fabs(l.d.x * dy - l.d.y * dx), 0, t) && Near(std::hypot(l.d.x, l.d.y), 1, t) &&
         Near(XLineDistance(l, {px, py}), 0, t);
}

// D8-AUTOCAD-DRAW-0013: "Create infinite construction lines through two points, horizontal, vertical, at an angle (optionally from a reference line), as an angle
// bisector, or offset from an object."
// Through (1,2) and (4,6): direction (3,4)/5 = (0.6,0.8); the point (7,10) is on it, so is (1 + 6e5, 2 + 8e5) (infinite: no end); (0,0) is |(-1)(0.8) - (-2)(0.6)| = 0.4 away.
// Horizontal and vertical through (3,4): along the UCS X axis and Y axis; in a UCS turned 30 degrees the directions are 30 and 120 degrees. At an angle 45 from the
// UCS X: 45 in the world, 45 + 30 = 75 in the turned UCS; -30 gives -30. From a reference line at 20 degrees by 30: 50 degrees (a reference reversed to 200 degrees gives 230,
// the same line as 50); not 30. Bisector at (0,0) of rays to (3,0) and (0,9): 45 degrees whatever the ray lengths (adding the unscaled vectors would give atan(9/3) = 71.6);
// at (10,10) between 10 and 70 degrees: 40; between 0 and 270 degrees: -45 (the smaller angle); between 0 and 180: 90 (square to the rays); two rays on the same side: that ray.
// Offset of (0,0)-(10,0) by 5 towards (3,-2): y = -5; towards (3,2): y = 5. Offset of (0,0)-(3,4) (direction (0.6,0.8)) by 5 towards (10,0), which lies on the right (normal
// (0.8,-0.6)): the line through (4,-3), 5 from the reference. Through a point: parallel through (10,0). Crossing: the horizontal through (0,5) and the vertical through (3,0) at (3,5).
D8_EXTRA_TEST(Sq14XlineOptions) {
  XLine l;
  d8test::Check(XLineThrough({1, 2}, {4, 6}, l) && NearP(l.d, 0.6, 0.8) && NearP(l.p, 1, 2) && XLineDistance(l, {7, 10}) < 1e-9 && XLineDistance(l, {1 + 6e5, 2 + 8e5}) < 1e-4 && Near(XLineDistance(l, {0, 0}), 0.4),
                "through two points: direction (0.6,0.8), the line has no end, (0,0) is 0.4 away");
  d8test::Check(XLineThrough({4, 6}, {1, 2}, l) && NearP(l.d, -0.6, -0.8) && XLineDistance(l, {7, 10}) < 1e-9, "the other order is the same line");
  d8test::Check(!XLineThrough({2, 2}, {2, 2}, l), "two coincident points give no line");
  const Ucs2 w, t30{{0, 0}, 30.0};
  d8test::Check(IsLine(XLineHorizontal({3, 4}, w), 3, 4, 0) && IsLine(XLineVertical({3, 4}, w), 3, 4, 90), "horizontal and vertical in the world UCS");
  d8test::Check(IsLine(XLineHorizontal({3, 4}, t30), 3, 4, 30) && IsLine(XLineVertical({3, 4}, t30), 3, 4, 120), "horizontal and vertical along the axes of a UCS turned 30 degrees");
  d8test::Check(!IsLine(XLineHorizontal({3, 4}, t30), 3, 4, 0), "negative control: not along the world X in a turned UCS");
  d8test::Check(IsLine(XLineAtAngle({0, 0}, 45, w), 0, 0, 45) && IsLine(XLineAtAngle({0, 0}, 45, t30), 0, 0, 75) && IsLine(XLineAtAngle({2, 1}, -30, w), 2, 1, -30), "at an angle from the UCS X axis");
  CLine ref{{0, 0}, {std::cos(20 * kDegRad), std::sin(20 * kDegRad)}};
  d8test::Check(XLineFromReference({5, 5}, ref, 30, l) && IsLine(l, 5, 5, 50) && !IsLine(l, 5, 5, 30), "from a reference line at 20 degrees by 30: 50 degrees, not 30");
  CLine rev{ref.b, ref.a};
  d8test::Check(XLineFromReference({5, 5}, rev, 30, l) && IsLine(l, 5, 5, 50), "a reversed reference gives the same line");
  d8test::Check(!XLineFromReference({5, 5}, {{1, 1}, {1, 1}}, 30, l), "a reference of zero length is refused");
  d8test::Check(XLineBisect({0, 0}, {3, 0}, {0, 9}, l) && IsLine(l, 0, 0, 45), "bisector of the angle between rays of lengths 3 and 9: 45 degrees");
  d8test::Check(XLineBisect({10, 10}, {10 + 5 * std::cos(10 * kDegRad), 10 + 5 * std::sin(10 * kDegRad)}, {10 + 2 * std::cos(70 * kDegRad), 10 + 2 * std::sin(70 * kDegRad)}, l) && IsLine(l, 10, 10, 40),
                "bisector between 10 and 70 degrees: 40");
  d8test::Check(XLineBisect({0, 0}, {4, 0}, {0, -4}, l) && IsLine(l, 0, 0, -45), "rays at 0 and 270 degrees: -45 (the smaller angle)");
  d8test::Check(XLineBisect({0, 0}, {4, 0}, {-2, 0}, l) && IsLine(l, 0, 0, 90), "a straight angle: the line square to the rays");
  d8test::Check(XLineBisect({0, 0}, {4, 0}, {9, 0}, l) && IsLine(l, 0, 0, 0), "two rays on the same side: that ray");
  d8test::Check(!XLineBisect({1, 1}, {1, 1}, {4, 0}, l) && !XLineBisect({1, 1}, {4, 0}, {1, 1}, l), "a ray of zero length is refused");
  const CLine hx{{0, 0}, {10, 0}};
  d8test::Check(XLineOffsetDistance(hx, 5, {3, -2}, l) && IsLine(l, 0, -5, 0) && XLineOffsetDistance(hx, 5, {3, 2}, l) && IsLine(l, 0, 5, 0), "offset of a horizontal line by 5 to either side: y = -5 and y = 5");
  d8test::Check(XLineOffsetDistance({{0, 0}, {3, 4}}, 5, {10, 0}, l) && IsLine(l, 4, -3, std::atan2(4.0, 3.0) / kDegRad) && Near(XLineDistance(l, {0, 0}), 5), "offset of a slanted line: through (4,-3), 5 from the reference");
  d8test::Check(XLineOffsetDistance({{0, 0}, {3, 4}}, 5, {-10, 0}, l) && IsLine(l, -4, 3, std::atan2(4.0, 3.0) / kDegRad), "towards the left side: through (-4,3)");
  d8test::Check(!XLineOffsetDistance(hx, 0, {3, 2}, l) && !XLineOffsetDistance(hx, -1, {3, 2}, l) && !XLineOffsetDistance(hx, 5, {3, 0}, l) && !XLineOffsetDistance({{1, 1}, {1, 1}}, 5, {3, 0}, l),
                "a distance of zero or less, a side point on the line, and a reference of zero length are refused");
  d8test::Check(XLineOffsetThrough({{0, 0}, {3, 4}}, {10, 0}, l) && IsLine(l, 10, 0, std::atan2(4.0, 3.0) / kDegRad) && !XLineOffsetThrough({{2, 2}, {2, 2}}, {10, 0}, l), "offset through a point: parallel through (10,0)");
  P2 x;
  d8test::Check(XLineIntersect(XLineHorizontal({0, 5}, w), XLineVertical({3, 0}, w), x) && NearP(x, 3, 5) && !XLineIntersect(XLineHorizontal({0, 5}, w), XLineHorizontal({0, 9}, w), x),
                "two lines cross at (3,5); parallel lines do not cross");
}

// D8-AUTOCAD-DRAW-0025: "Create 2D solid-filled triangles and quadrilaterals from three or four points entered in zigzag order (third point opposite the second), filled
// only when FILLMODE is on and the view is orthogonal, with successive points extending the solid."
// Rectangle typed in zigzag order (0,0), (4,0), (0,3), (4,3): outline (0,0), (4,0), (4,3), (0,3), area 4 x 3 = 12. Typed round the perimeter (0,0), (4,0), (4,3), (0,3) it is a
// bow tie. Triangle (0,0), (4,0), (0,3): area 6. Trapezoid (0,0), (6,0), (1,2), (5,2): outline (0,0), (6,0), (5,2), (1,2), area (6 + 4)/2 x 2 = 10.
// Strip (0,0), (2,0), (0,1), (2,1), (0,3), (2,3): the first solid is the rectangle 2 x 1 (area 2); the second starts with the third and fourth points (0,1), (2,1):
// outline (0,1), (2,1), (2,3), (0,3), area 4. With five points the last solid is the triangle (0,1), (2,1), (0,3) of area 1/2 x 2 x 2 = 2.
// Filled: FILLMODE on and the view direction parallel to the plane's normal (either sign, any length): (0,0,-1) and (0,0,1) and (0,0,5) against the normal (0,0,1), and
// (2,0,2) against the normal (1,0,1) -> filled; view (1,0,-1) or (0,1,-1), a zero view direction, or FILLMODE off -> not filled.
D8_EXTRA_TEST(Sq14SolidZigzagAndFill) {
  auto pts = [](std::initializer_list<P2> l) { return std::vector<P2>(l); };
  std::vector<Solid2D> s = SolidStrip(pts({{0, 0}, {4, 0}, {0, 3}, {4, 3}}), true);
  d8test::Check(s.size() == 1 && s[0].outline.size() == 4 && NearP(s[0].outline[0], 0, 0) && NearP(s[0].outline[1], 4, 0) && NearP(s[0].outline[2], 4, 3) && NearP(s[0].outline[3], 0, 3) && !s[0].bowtie && Near(s[0].area, 12) &&
                    s[0].filled,
                "zigzag rectangle: outline (0,0),(4,0),(4,3),(0,3), area 12, no bow tie");
  s = SolidStrip(pts({{0, 0}, {4, 0}, {4, 3}, {0, 3}}), true);
  d8test::Check(s.size() == 1 && s[0].bowtie && Near(s[0].area, 0), "the same corners typed round the perimeter make a bow tie");
  s = SolidStrip(pts({{0, 0}, {4, 0}, {0, 3}}), false);
  d8test::Check(s.size() == 1 && s[0].outline.size() == 3 && Near(s[0].area, 6) && !s[0].bowtie && !s[0].filled, "triangle: area 6, not filled when the flag is off");
  s = SolidStrip(pts({{0, 0}, {6, 0}, {1, 2}, {5, 2}}), true);
  d8test::Check(s.size() == 1 && NearP(s[0].outline[2], 5, 2) && NearP(s[0].outline[3], 1, 2) && Near(s[0].area, 10), "trapezoid: the fourth point is diagonally opposite the first, area 10");
  s = SolidStrip(pts({{0, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 3}, {2, 3}}), true);
  d8test::Check(s.size() == 2 && Near(s[0].area, 2) && Near(s[1].area, 4) && NearP(s[1].outline[0], 0, 1) && NearP(s[1].outline[1], 2, 1) && NearP(s[1].outline[2], 2, 3) && NearP(s[1].outline[3], 0, 3),
                "a strip of six points: two rectangles, the second begins with the third and fourth points");
  s = SolidStrip(pts({{0, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 3}}), true);
  d8test::Check(s.size() == 2 && s[1].outline.size() == 3 && NearP(s[1].outline[0], 0, 1) && NearP(s[1].outline[1], 2, 1) && NearP(s[1].outline[2], 0, 3) && Near(s[1].area, 2), "five points: the strip ends in a triangle");
  d8test::Check(SolidStrip(pts({{0, 0}, {4, 0}}), true).empty() && SolidStrip({}, true).empty(), "fewer than three points make no solid");
  const double down[3] = {0, 0, -1}, up[3] = {0, 0, 1}, lng[3] = {0, 0, 5}, oblique1[3] = {1, 0, -1}, oblique2[3] = {0, 1, -1}, zero[3] = {0, 0, 0}, nz[3] = {0, 0, 1};
  d8test::Check(SolidIsFilled(true, down, nz) && SolidIsFilled(true, up, nz) && SolidIsFilled(true, lng, nz), "FILLMODE on, looking straight along the normal: filled, either sign and any length");
  const double v2[3] = {2, 0, 2}, n2[3] = {1, 0, 1};
  d8test::Check(SolidIsFilled(true, v2, n2), "a tilted plane seen along its normal: filled");
  d8test::Check(!SolidIsFilled(true, oblique1, nz) && !SolidIsFilled(true, oblique2, nz) && !SolidIsFilled(true, zero, nz) && !SolidIsFilled(true, down, zero), "an oblique view, a zero view direction, a zero normal: not filled");
  d8test::Check(!SolidIsFilled(false, down, nz) && !SolidIsFilled(false, v2, n2), "FILLMODE off: never filled");
  const double v3[3] = {1e-6, 0, 1};
  d8test::Check(!SolidIsFilled(true, v3, nz), "a view tilted by a millionth is not straight along the normal");
}

// D8-AUTOCAD-DIM-0017: "Edit existing dimensions with Home, New (replace text), Rotate (text angle) and Oblique (extension line angle) options."
// Dimension of (1,1) to (5,2) measured along 0 degrees (horizontal), dimension line at y = 4: measurement |5 - 1| = 4 (projection on the line, not the 4.12 distance),
// text "4.00" with two decimals. Extension lines are square to the dimension line: feet (1,4) and (5,4), length 4.
//  New "<> TYP" -> "4.00 TYP"; New "ABC" -> "ABC"; an empty string is refused. Rotate 90 -> text angle 90; -90 -> 270; 450 -> 90; before any rotation the angle is that of the
//  dimension line (0, or 30 for a dimension measured along 30). Home -> the angle is the dimension line's again, any move is dropped, the new text stays.
//  Oblique 45: the extension line from (1,1) goes along (1,1)/sqrt2 to y = 4: (4,4); from (5,2): (7,4); length 3; the text still reads 4.00. Oblique 135: (1,1) -> (-2,4), (5,2) -> (3,4),
//  length 5. Oblique 0, 180 and 360 would run along the dimension line: refused, nothing changes. A dimension measured along 90 refuses Oblique 90 and 270; with a second selected
//  dimension that would accept it, the whole call is refused. Only selected dimensions change.
D8_EXTRA_TEST(Sq14DimeditOptions) {
  LinearDim d;
  d.p0 = {1, 1};
  d.p1 = {5, 2};
  d.line_pt = {0, 4};
  d.dir_deg = 0;
  LinearDim other = d;
  std::vector<LinearDim*> sel{&d};
  DimFeet f = DimExtensionFeet(d);
  d8test::Check(DimText(d, 2) == "4.00" && NearP(f.foot0, 1, 4) && NearP(f.foot1, 5, 4) && Near(f.length, 4) && Near(DimTextAngle(d), 0), "before editing: text 4.00, feet (1,4) and (5,4), text along the dimension line");
  d8test::Check(DimNewText(sel, "<> TYP") && DimText(d, 2) == "4.00 TYP" && DimText(other, 2) == "4.00", "New: '<> TYP' reads 4.00 TYP; the unselected dimension is unchanged");
  d8test::Check(DimNewText(sel, "ABC") && DimText(d, 2) == "ABC" && d.has_text, "New: a replacement without <> replaces the measurement");
  d8test::Check(!DimNewText(sel, "") && DimText(d, 2) == "ABC", "New: an empty string is refused");
  DimRotateText(sel, 90);
  d8test::Check(Near(DimTextAngle(d), 90) && d.text_rotated && Near(DimTextAngle(other), 0), "Rotate 90: the text angle is 90, the other dimension keeps 0");
  DimRotateText(sel, -90);
  d8test::Check(Near(DimTextAngle(d), 270), "Rotate -90 is stored as 270");
  DimRotateText(sel, 450);
  d8test::Check(Near(DimTextAngle(d), 90), "Rotate 450 is stored as 90");
  d.text_moved = true;
  DimHome(sel);
  d8test::Check(Near(DimTextAngle(d), 0) && !d.text_rotated && !d.text_moved && DimText(d, 2) == "ABC", "Home: the text angle is the dimension line's again, the move is dropped, the replacement text stays");
  d.dir_deg = 30;
  d8test::Check(Near(DimTextAngle(d), 30), "a dimension measured along 30 degrees has its text at 30 by default");
  d.dir_deg = 0;
  d.has_text = false;
  std::vector<LinearDim*> both{&d, &other};
  d8test::Check(DimOblique(sel, 45) && d.oblique, "Oblique 45 is accepted");
  f = DimExtensionFeet(d);
  d8test::Check(NearP(f.foot0, 4, 4) && NearP(f.foot1, 7, 4) && Near(f.length, 3) && DimText(d, 2) == "4.00", "Oblique 45: feet (4,4) and (7,4), length 3, the measurement still 4.00");
  f = DimExtensionFeet(other);
  d8test::Check(NearP(f.foot0, 1, 4) && NearP(f.foot1, 5, 4) && !other.oblique, "the dimension that was not selected keeps square extension lines");
  d8test::Check(DimOblique(sel, 135) && NearP(DimExtensionFeet(d).foot0, -2, 4) && NearP(DimExtensionFeet(d).foot1, 3, 4) && Near(DimExtensionFeet(d).length, 5), "Oblique 135: feet (-2,4) and (3,4), length 5");
  d8test::Check(!DimOblique(sel, 0) && !DimOblique(sel, 180) && !DimOblique(sel, 360) && Near(d.oblique_deg, 135), "Oblique 0, 180 and 360 run along the dimension line: refused, the angle stays 135");
  LinearDim vert = other;
  vert.dir_deg = 90;
  vert.p1 = {1, 7};
  std::vector<LinearDim*> pair{&other, &vert};
  d8test::Check(!DimOblique(pair, 90) && !other.oblique && !vert.oblique, "Oblique 90 is refused for a dimension measured along 90, and then no selected dimension changes");
  d8test::Check(DimOblique(pair, 45) && other.oblique && vert.oblique && Near(other.oblique_deg, 45) && Near(vert.oblique_deg, 45), "Oblique 45 on both is accepted and applies to both");
  d8test::Check(DimOblique(both, 60) && Near(d.oblique_deg, 60) && Near(other.oblique_deg, 60), "an angle is stored from 0 up to 360 for every selected dimension");
  DimOblique(both, -45);
  d8test::Check(Near(d.oblique_deg, 315), "Oblique -45 is stored as 315");
}

// D8-AUTOCAD-CMDLINE-0058: "The program must reverse the effects of several preceding undo operations at once, supporting a count, All and Last."
// Draw L1, L2, L3, undo three times (undone: L3, L2, L1, in that order). MREDO All brings back L1, L2, L3 in drawing order. MREDO 2 brings back L1, L2 and leaves L3 undone;
// then Last brings back L3 only. Last after the three are undone brings back one: L1. A count of 0, a negative count, a count above the number undone, 2.5 and words are refused: nothing
// changes and the result is 0. Any case, and A / L for the keywords. A new action after an undo discards what was undone (MREDO then does nothing). Undo(n) with n above
// the number done takes back all there are.
D8_EXTRA_TEST(Sq14MredoCountAllLast) {
  auto fresh = []() {
    UndoLog u;
    u.Do("L1");
    u.Do("L2");
    u.Do("L3");
    u.Undo(1);
    u.Undo(1);
    u.Undo(1);
    return u;
  };
  UndoLog u = fresh();
  d8test::Check(u.DoneCount() == 0 && u.UndoneCount() == 3, "three undo operations leave nothing done");
  d8test::Check(u.MRedo("All") == 3 && u.done() == std::vector<std::string>({"L1", "L2", "L3"}) && u.UndoneCount() == 0, "MREDO All brings back L1, L2, L3 in drawing order");
  u = fresh();
  d8test::Check(u.MRedo("2") == 2 && u.done() == std::vector<std::string>({"L1", "L2"}) && u.UndoneCount() == 1, "MREDO 2 brings back L1 and L2");
  d8test::Check(u.MRedo("Last") == 1 && u.done() == std::vector<std::string>({"L1", "L2", "L3"}) && u.UndoneCount() == 0, "then Last brings back L3");
  u = fresh();
  d8test::Check(u.MRedo("last") == 1 && u.done() == std::vector<std::string>({"L1"}) && u.UndoneCount() == 2, "Last after three undos brings back one operation, L1");
  d8test::Check(u.MRedo("l") == 1 && u.done() == std::vector<std::string>({"L1", "L2"}), "L is Last");
  u = fresh();
  d8test::Check(u.MRedo("a") == 3 && u.MRedo("all") == 0 && u.MRedo("last") == 0 && u.MRedo("1") == 0, "A is All; with nothing undone MREDO does nothing");
  u = fresh();
  for (const char* bad : {"0", "-1", "4", "2.5", "x", "", "alle", "lastly"}) {
    d8test::Check(u.MRedo(bad) == 0 && u.DoneCount() == 0 && u.UndoneCount() == 3, (std::string("MREDO '") + bad + "' is refused and changes nothing").c_str());
  }
  d8test::Check(u.MRedo(" 3 ") == 3 && u.DoneCount() == 3, "a count with spaces round it is read");
  u = fresh();
  u.MRedo("1");
  u.Do("L4");
  d8test::Check(u.UndoneCount() == 0 && u.MRedo("All") == 0 && u.done() == std::vector<std::string>({"L1", "L4"}), "a new operation after an undo discards what was undone");
  UndoLog v;
  v.Do("A");
  v.Do("B");
  d8test::Check(v.Undo(5) == 2 && v.DoneCount() == 0 && v.UndoneCount() == 2 && v.Undo(1) == 0, "Undo with a count above the number done takes back every one");
}

// D8-AUTOCAD-WEB-0021: "In the AutoCAD web app, FINDINCLUDE must read or set the bit-coded FIND include-objects state (blocks=1, attributes=2, xrefs=4, text=8, table text=16,
// dimension/leader text=32, hidden items=64) through toggle prompts, with 0 meaning everything off."
// Seven prompts in the order of the bits; Y on, N off, empty keeps. From 0 with only the k-th answered Y the value is 2^k: 1, 2, 4, 8, 16, 32, 64. Blocks and text only -> 1 + 8 = 9
// and table text is not included. All Y -> 127; from 127 with every N -> 0 and nothing is included. Setting the number: 0..127 accepted, -1 and 128 refused. From 9 the answers
// N, Y, "", "", "", "", "" give 2 + 8 = 10 (blocks off, attributes on, text kept); a bad answer ("maybe") or six answers refuse the entry as a whole and the value stays.
D8_EXTRA_TEST(Sq14FindIncludeBits) {
  const FindBit bits[7] = {kFindBlocks, kFindAttributes, kFindXrefs, kFindText, kFindTableText, kFindDimLeaderText, kFindHidden};
  const int want[7] = {1, 2, 4, 8, 16, 32, 64};
  for (int k = 0; k < 7; ++k) {
    FindInclude f;
    std::vector<std::string> a(7, "N");
    a[static_cast<size_t>(k)] = "Y";
    d8test::Check(f.Prompts(a) && f.Value() == want[k] && f.Includes(bits[k]), ("only prompt " + std::to_string(k + 1) + " answered Y gives " + std::to_string(want[k])).c_str());
    for (int j = 0; j < 7; ++j) d8test::Check(f.Includes(bits[j]) == (j == k), ("prompt " + std::to_string(k + 1) + ": bit " + std::to_string(j + 1) + " is included only for its own").c_str());
  }
  FindInclude f;
  d8test::Check(f.Prompts({"y", "n", "n", "yes", "N", "No", "n"}) && f.Value() == 9 && f.Includes(kFindBlocks) && f.Includes(kFindText) && !f.Includes(kFindTableText) && !f.Includes(kFindHidden),
                "blocks and text only -> 9; table text is not included; any case and Yes/No are read");
  d8test::Check(f.Prompts({"N", "Y", "", "", "", "", ""}) && f.Value() == 10, "N, Y and empty answers: 9 becomes 10, text kept");
  d8test::Check(!f.Prompts({"N", "N", "N", "N", "N", "N", "maybe"}) && f.Value() == 10, "a bad answer refuses the whole entry");
  d8test::Check(!f.Prompts({"N", "N", "N", "N", "N", "N"}) && !f.Prompts({"N", "N", "N", "N", "N", "N", "N", "N"}) && f.Value() == 10, "six or eight answers are refused");
  d8test::Check(f.Prompts({"Y", "Y", "Y", "Y", "Y", "Y", "Y"}) && f.Value() == 127, "all on -> 127");
  d8test::Check(f.Prompts({"N", "N", "N", "N", "N", "N", "N"}) && f.Value() == 0 && !f.Includes(kFindBlocks) && !f.Includes(kFindAttributes) && !f.Includes(kFindXrefs) && !f.Includes(kFindText) &&
                    !f.Includes(kFindTableText) && !f.Includes(kFindDimLeaderText) && !f.Includes(kFindHidden),
                "all off -> 0 and nothing is included");
  d8test::Check(f.Set(127) && f.Value() == 127 && f.Set(0) && f.Value() == 0 && f.Set(5) && f.Includes(kFindBlocks) && f.Includes(kFindXrefs) && !f.Includes(kFindAttributes) && !f.Includes(kFindText),
                "the number 0 to 127 is read as bits: 5 is blocks and xrefs");
  d8test::Check(!f.Set(-1) && !f.Set(128) && f.Value() == 5, "-1 and 128 are refused");
}

}  // namespace
