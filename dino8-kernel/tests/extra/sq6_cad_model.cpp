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
  // H7 hardening. A three-segment path (0,0),(10,0),(10,10),(20,10) has two corners: offset 1 to the left the lines are y = 1, x = 9, y = 11 so the points are (0,1),(9,1),(9,11),(20,11); to the right y = -1, x = 11, y = 9: (0,-1),(11,-1),(11,9),(20,9).
  {
    const std::vector<c2::P2> z = {{0, 0}, {10, 0}, {10, 10}, {20, 10}};
    const auto zl = c2::OffsetPolyline(z, 1, false), zr = c2::OffsetPolyline(z, -1, false);
    d8test::Check(zl.size() == 4 && NearP(zl[0], 0, 1) && NearP(zl[1], 9, 1) && NearP(zl[2], 9, 11) && NearP(zl[3], 20, 11) && zr.size() == 4 && NearP(zr[0], 0, -1) && NearP(zr[1], 11, -1) && NearP(zr[2], 11, 9) && NearP(zr[3], 20, 9),
                  "parallel strokes: a stroke with two corners is mitred at both, to the left and to the right");
  }
  // Closed strokes through the several-offsets call: the square offset {1,-1} in one call is the closed inner and outer square (not an open path), and a closed stroke whose last point repeats the first gives the same four points.
  {
    const auto two = c2::ParallelStrokes(sq, {1, -1}, true);
    const std::vector<c2::P2> sq5 = {{0, 0}, {10, 0}, {10, 10}, {0, 10}, {0, 0}};
    const auto rep = c2::OffsetPolyline(sq5, 1, true);
    d8test::Check(two.size() == 2 && two[0].size() == 4 && NearP(two[0][0], 1, 1) && NearP(two[0][3], 1, 9) && two[1].size() == 4 && NearP(two[1][0], -1, -1) && NearP(two[1][2], 11, 11) && rep.size() == 4 && NearP(rep[0], 1, 1) && NearP(rep[2], 9, 9),
                  "parallel strokes: closed strokes offset several times in one call; a closing point equal to the first is not a corner");
    const std::vector<c2::P2> tri = {{0, 0}, {4, 0}, {0, 3}};
    // The 3-4-5 triangle has inradius 1 about the incentre (1,1): offsetting inwards by 0.5 scales it by 0.5 about (1,1): (0.5,0.5), (2.5,0.5), (0.5,2).
    const auto t = c2::OffsetPolyline(tri, 0.5, true);
    d8test::Check(t.size() == 3 && NearP(t[0], 0.5, 0.5) && NearP(t[1], 2.5, 0.5) && NearP(t[2], 0.5, 2), "parallel strokes: a closed triangle is offset inwards to the scaled triangle");
  }
  // The mitre limit (default 4 times the offset): an interior angle phi gives a mitre |d| / sin(phi/2) long. At phi = 40 degrees that is 2.924 (mitred): vertex (10,0), second segment towards 140 degrees, the left offset 1
  // point is on y = 1 and x = 10 - 1/tan(20 degrees) = 7.25252; the right one is (10 + 1/tan 20, -1) = (12.74748,-1). At phi = 25 degrees it is 4.62 (bevelled under the default limit 4, mitred under a limit of 5): the bevel ends are
  // the offset segment ends (10,1) and (10,0) + the left normal of the second segment (-sin155, cos155) = (10 - sin(155 deg), cos(155 deg)) = (9.57738, -0.90631).
  {
    const double a40 = 140 * c2::kPi / 180, a25 = 155 * c2::kPi / 180;
    const std::vector<c2::P2> p40 = {{0, 0}, {10, 0}, {10 + 10 * std::cos(a40), 10 * std::sin(a40)}};
    const std::vector<c2::P2> p25 = {{0, 0}, {10, 0}, {10 + 10 * std::cos(a25), 10 * std::sin(a25)}};
    const auto l40 = c2::OffsetPolyline(p40, 1, false), r40 = c2::OffsetPolyline(p40, -1, false);
    d8test::Check(l40.size() == 3 && NearP(l40[1], 10 - 1 / std::tan(20 * c2::kPi / 180), 1.0) && r40.size() == 3 && NearP(r40[1], 10 + 1 / std::tan(20 * c2::kPi / 180), -1.0), "parallel strokes: a 40 degree turn (mitre 2.92 offsets long) is mitred on both sides");
    const auto b25 = c2::OffsetPolyline(p25, 1, false), m25 = c2::OffsetPolyline(p25, 1, false, 5.0);
    d8test::Check(b25.size() == 4 && NearP(b25[1], 10, 1) && NearP(b25[2], 10 - std::sin(a25), std::cos(a25)) && m25.size() == 3 && NearP(m25[1], 10 - 1 / std::tan(12.5 * c2::kPi / 180), 1.0),
                  "parallel strokes: a 25 degree turn (mitre 4.62 offsets long) is bevelled under the default limit of 4 and mitred under a limit of 5");
    // A path that doubles back exactly: (0,0),(10,0),(0,0) offset 1 is bevelled at the tip: (0,1),(10,1),(10,-1),(0,-1).
    const auto back = c2::OffsetPolyline({{0, 0}, {10, 0}, {0, 0}}, 1, false);
    d8test::Check(back.size() == 4 && NearP(back[0], 0, 1) && NearP(back[1], 10, 1) && NearP(back[2], 10, -1) && NearP(back[3], 0, -1), "parallel strokes: a path that doubles back is bevelled at its tip");
  }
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

  // H7 hardening. End angle 60 degrees: the end of element o is at (10 + o cot60, o): (10.288675, 0.5) and (9.711325, -0.5); the end cap line joins them. Start 120 degrees: cot120 = -0.57735, so element 0.5 starts at (-0.288675, 0.5).
  {
    c2::MlStyle e60;
    e60.elements = {{0.5, 1, "A"}, {-0.5, 1, "A"}};
    e60.end.line = true;
    e60.end.angle_deg = 60;
    e60.start.angle_deg = 120;
    const c2::MlGeometry ge = c2::BuildMultiline(path, e60);
    d8test::Check(ge.elements.size() == 2 && NearP(ge.elements[0].pts[1], 10 + 0.5 / std::tan(c2::kPi / 3), 0.5) && NearP(ge.elements[1].pts[1], 10 - 0.5 / std::tan(c2::kPi / 3), -0.5) && ge.cap_lines.size() == 1 && NearP(ge.cap_lines[0].a, 10.288675134594813, 0.5) && NearP(ge.cap_lines[0].b, 9.711324865405187, -0.5) &&
                      NearP(ge.elements[0].pts[0], -0.28867513459481287, 0.5) && NearP(ge.elements[1].pts[0], 0.28867513459481287, -0.5),
                  "multiline: a 60 degree end angle slants the end to (10 +- 0.288675, +-0.5) and a 120 degree start angle slants the other way");
    // A square end cap line (default 90 degrees) at the end of the straight path joins (10,0.5) and (10,-0.5); the start has no cap unless asked.
    c2::MlStyle sq90;
    sq90.elements = {{0.5, 1, "A"}, {-0.5, 1, "A"}};
    sq90.end.line = true;
    const c2::MlGeometry g90 = c2::BuildMultiline(path, sq90);
    d8test::Check(g90.cap_lines.size() == 1 && NearP(g90.cap_lines[0].a, 10, 0.5) && NearP(g90.cap_lines[0].b, 10, -0.5) && NearP(g90.elements[0].pts[1], 10, 0.5) && NearP(g90.elements[0].pts[0], 0, 0.5), "multiline: a square cap line at the end joins (10,0.5) and (10,-0.5)");
  }
  // A path that turns: (0,0),(10,0),(10,10). The path starts going +x and ends going +y, so the end outer arc is centred on (10,10) with radius 0.5 running 0 to 180 degrees (bulging to +y), and the start arc on (0,0) runs 90 to 270.
  {
    c2::MlStyle arcs;
    arcs.elements = {{0.5, 1, "A"}, {-0.5, 1, "A"}};
    arcs.start.outer_arc = true;
    arcs.end.outer_arc = true;
    const std::vector<c2::P2> up = {{0, 0}, {10, 0}, {10, 10}};
    const c2::MlGeometry gu = c2::BuildMultiline(up, arcs);
    d8test::Check(gu.cap_arcs.size() == 2 && NearP(gu.cap_arcs[0].centre, 0, 0) && Near(gu.cap_arcs[0].a0, 90) && Near(gu.cap_arcs[0].a1, 270) && NearP(gu.cap_arcs[1].centre, 10, 10) && Near(gu.cap_arcs[1].radius, 0.5) && Near(gu.cap_arcs[1].a0, 0) && Near(gu.cap_arcs[1].a1, 180),
                  "multiline: caps follow the direction of the path at each end (start arc 90 to 270 degrees, end arc 0 to 180 centred on (10,10))");
    // A path going north has its end arc facing +y (0 to 180) and its start arc facing -y: from 180 to 360 normalised to 180 to 0.
    const c2::MlGeometry gn = c2::BuildMultiline({{0, 0}, {0, 10}}, arcs);
    d8test::Check(gn.cap_arcs.size() == 2 && NearP(gn.cap_arcs[0].centre, 0, 0) && Near(gn.cap_arcs[0].a0, 180) && Near(gn.cap_arcs[0].a1, 0) && NearP(gn.cap_arcs[1].centre, 0, 10) && Near(gn.cap_arcs[1].a0, 0) && Near(gn.cap_arcs[1].a1, 180), "multiline: a path going north has its end arc 0 to 180 and its start arc 180 to 0 degrees");
    // Joints on a path with two corners (0,0),(10,0),(10,10),(20,10): the joint at (10,0) joins (9.5,0.5) and (10.5,-0.5); the one at (10,10) joins (9.5,10.5) and (10.5,9.5).
    c2::MlStyle jn;
    jn.elements = {{0.5, 1, "A"}, {-0.5, 1, "A"}};
    jn.show_joints = true;
    const c2::MlGeometry gj = c2::BuildMultiline({{0, 0}, {10, 0}, {10, 10}, {20, 10}}, jn);
    d8test::Check(gj.joints.size() == 2 && NearP(gj.joints[0].a, 9.5, 0.5) && NearP(gj.joints[0].b, 10.5, -0.5) && NearP(gj.joints[1].a, 9.5, 10.5) && NearP(gj.joints[1].b, 10.5, 9.5), "multiline: every interior corner has a joint line, at the mitre points of the outer elements");
    // Joints at a sharp hairpin are still at the mitre points (not bevelled): (0,0),(10,0),(0,1) with elements +-0.5: the +0.5 mitre is on y = 0.5 at x = 5 - 0.5 sqrt101 = -0.0249378, the -0.5 mitre is on y = -0.5 at x = 15 + 0.5 sqrt101 = 20.0249378.
    const c2::MlGeometry gh = c2::BuildMultiline({{0, 0}, {10, 0}, {0, 1}}, jn);
    d8test::Check(gh.joints.size() == 1 && NearP(gh.joints[0].a, 5 - 0.5 * std::sqrt(101.0), 0.5) && NearP(gh.joints[0].b, 15 + 0.5 * std::sqrt(101.0), -0.5), "multiline: the joint line at a sharp turn joins the mitre points of the outer elements");
    // Fill polygon points: the left outer element forward then the right outer element backwards.
    c2::MlStyle fl;
    fl.elements = {{0.5, 1, "A"}, {0.1, 1, "A"}, {-0.5, 1, "A"}};
    fl.fill = true;
    const c2::MlGeometry gf = c2::BuildMultiline(path, fl);
    d8test::Check(gf.fill_polygon.size() == 4 && NearP(gf.fill_polygon[0], 0, 0.5) && NearP(gf.fill_polygon[1], 10, 0.5) && NearP(gf.fill_polygon[2], 10, -0.5) && NearP(gf.fill_polygon[3], 0, -0.5), "multiline: the fill polygon runs along the left outer element and back along the right one");
    // One element: an outer arc needs two elements; inner arcs of six elements have radii 0.3 and 0.1 (innermost last).
    c2::MlStyle one;
    one.elements = {{0.5, 1, "A"}};
    one.end.outer_arc = true;
    c2::MlStyle six;
    for (double o : {0.5, 0.3, 0.1, -0.1, -0.3, -0.5}) six.elements.push_back({o, 1, "A"});
    six.end.inner_arcs = true;
    const c2::MlGeometry g6 = c2::BuildMultiline(path, six);
    d8test::Check(c2::BuildMultiline(path, one).cap_arcs.empty() && g6.cap_arcs.size() == 2 && Near(g6.cap_arcs[0].radius, 0.3) && Near(g6.cap_arcs[1].radius, 0.1) && NearP(g6.cap_arcs[1].centre, 10, 0), "multiline: one element has no outer arc; six elements give inner arcs of radius 0.3 and 0.1");
  }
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
  // H7 hardening: STANDARD cannot be deleted even when it is not the current style; sixteen elements are accepted; a current style that is renamed stays current under its new name; a rename to an empty name or of an unknown style is refused; the names are listed.
  {
    c2::MlStyle sixteen;
    for (int i = 0; i < 16; ++i) sixteen.elements.push_back({i * 0.1, 1, "A"});
    c2::MlStyle wide = wall;
    wide.start.angle_deg = 179.5;
    wide.end.angle_deg = 0.5;
    c2::MlStyleTable t2;
    d8test::Check(t2.Create("SIXTEEN", sixteen) && t2.Create("WIDE", wide) && t2.SetCurrent("sixteen") && !t2.Delete("STANDARD") && t2.Find("STANDARD") && t2.Rename("sixteen", "BIGGER") && t2.current() == "BIGGER" && !t2.Rename("BIGGER", "") && !t2.Rename("NOPE", "X") && !t2.Delete("NOPE") &&
                      t2.Names() == std::vector<std::string>({"BIGGER", "STANDARD", "WIDE"}),
                  "style table: 16 elements and cap angles of 0.5 and 179.5 are accepted; STANDARD survives a delete when another style is current; the current style keeps being current after a rename; empty and unknown names are refused");
  }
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
  // H7 hardening. Matching a value uses a 1e-9 tolerance: 0.5 + 5e-10 is coloured as 0.5, 0.5 + 1e-6 and 0.5005 are not. Ranges that touch ([0,50) and [50,100)) are valid in any entry order; nested ranges ([0,100) with [10,20)) and a range
  // fully inside the one entered before it are invalid; two values 1e-6 apart are different (valid) while two within 1e-10 are the same (invalid). Legend labels of fractional ranges: "0.5 - 1.5", "-2 - 0.25".
  d8test::Check(c2::ColorOfValue(v, 0.5 + 5e-10) == 0xFF0000 && c2::ColorOfValue(v, 0.5 + 1e-6) == -1 && c2::ColorOfValue(v, 0.5005) == -1 && c2::ColorOfValue(v, 0.5 - 1e-6) == -1 && c2::ColorOfValue(v, 0.0) == -1, "colour fill by value: values within 1e-9 of an entry are coloured, 1e-6 away they are not");
  {
    c2::ColorScheme nest = r;
    nest.entries = {{0, 100, 1}, {10, 20, 2}};
    c2::ColorScheme nest2 = r;
    nest2.entries = {{10, 20, 2}, {0, 100, 1}};
    c2::ColorScheme close_v = v, apart_v = v;
    close_v.entries = {{1.0, 0, 1}, {1.0 + 1e-10, 0, 2}};
    apart_v.entries = {{1.0, 0, 1}, {1.0 + 1e-6, 0, 2}};
    c2::ColorScheme frac = r;
    frac.entries = {{0.5, 1.5, 7}, {-2, 0.25, 8}};
    const auto lf = c2::LegendRows(frac);
    d8test::Check(!c2::SchemeValid(nest) && !c2::SchemeValid(nest2) && !c2::SchemeValid(close_v) && c2::SchemeValid(apart_v) && c2::SchemeValid(frac) && lf.size() == 2 && lf[0].label == "-2 - 0.25" && lf[0].rgb == 8 && lf[1].label == "0.5 - 1.5" && lf[1].rgb == 7, "colour fill: nested ranges and values within 1e-10 are invalid, values 1e-6 apart are valid; fractional range labels");
    // A value inside a range of a scheme with gaps: [0,10) and [20,30): 15 is in the gap, 10 is not coloured, 20 is; the colour is the entry's own, not the first.
    c2::ColorScheme gap = r;
    gap.entries = {{0, 10, 5}, {20, 30, 6}};
    d8test::Check(c2::ColorOfValue(gap, 15) == -1 && c2::ColorOfValue(gap, 10) == -1 && c2::ColorOfValue(gap, 20) == 6 && c2::ColorOfValue(gap, 29.999) == 6 && c2::ColorOfValue(gap, 30) == -1 && c2::ColorOfValue(gap, 5) == 5, "colour fill by range: a gap between ranges is not coloured");
    // Without the chosen attribute no element is coloured; an element holding both attributes is coloured from the chosen one only.
    c2::ColorScheme byv = r;
    byv.attribute = "Velocity";
    d8test::Check(c2::ColorElements(byv, {{{"Flow", 75}, {"Velocity", 3}}, {{"Flow", 75}}})  == std::vector<int>({1, -1}) && c2::ColorElements(r, {}).empty(), "colour fill: only the chosen attribute counts when an element has several");
  }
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
  // H7 hardening. The four modes for a load-bearing (lb) and another wall, from the same skins: Entire shows 0,1,2,3 for both; WithoutFinishes shows 1,2 for both (the load-bearing flag does not matter); CoreOnly shows 2 for both; LoadBearingCoreOnly shows 2
  // for lb and 0,1,2,3 for the other. Each mode reads only its own flag: a skin flagged both core and finish (10 thick, in the middle of a stack of 20 + 10 + 20) is hidden without finishes (finish flag) and shown in core only (core flag).
  {
    auto idx = [](const std::vector<c2::ShownSkin>& v) { std::string o; for (const auto& x : v) o += std::to_string(x.index); return o; };
    d8test::Check(idx(c2::ShownSkins(w, true, StructureDisplay::Entire)) == "0123" && idx(c2::ShownSkins(w, true, StructureDisplay::WithoutFinishes)) == "12" && idx(c2::ShownSkins(w, true, StructureDisplay::CoreOnly)) == "2" && idx(c2::ShownSkins(w, true, StructureDisplay::LoadBearingCoreOnly)) == "2" &&
                      idx(c2::ShownSkins(w, false, StructureDisplay::Entire)) == "0123" && idx(c2::ShownSkins(w, false, StructureDisplay::WithoutFinishes)) == "12" && idx(c2::ShownSkins(w, false, StructureDisplay::CoreOnly)) == "2" && idx(c2::ShownSkins(w, false, StructureDisplay::LoadBearingCoreOnly)) == "0123",
                  "partial display: the four modes for a load-bearing and another element");
    const std::vector<c2::Skin> both = {{20, false, false}, {10, true, true}, {20, false, false}};
    d8test::Check(idx(c2::ShownSkins(both, false, StructureDisplay::WithoutFinishes)) == "02" && idx(c2::ShownSkins(both, false, StructureDisplay::CoreOnly)) == "1" && idx(c2::ShownSkins(both, true, StructureDisplay::LoadBearingCoreOnly)) == "1" && idx(c2::ShownSkins(both, false, StructureDisplay::Entire)) == "012" && Near(c2::ShownSkins(both, false, StructureDisplay::CoreOnly)[0].from, 20) && Near(c2::ShownSkins(both, false, StructureDisplay::CoreOnly)[0].to, 30),
                  "partial display: a skin flagged both core and finish is hidden without finishes and shown in the core modes; each mode reads only its own flag");
    // Skins that stay keep their place even when hidden ones come first and last: finishes 5, 5 around the core 100 (no hidden skin between): core only is 10-110; with a hidden skin after the core nothing shifts.
    const std::vector<c2::Skin> pad = {{5, false, true}, {5, false, true}, {100, true, false}, {7, false, true}};
    const auto pc = c2::ShownSkins(pad, false, StructureDisplay::CoreOnly), pn = c2::ShownSkins(pad, false, StructureDisplay::WithoutFinishes);
    d8test::Check(pc.size() == 1 && Near(pc[0].from, 10) && Near(pc[0].to, 110) && pn.size() == 1 && Near(pn[0].from, 10) && Near(pn[0].to, 110) && c2::ShownSkins(pad, false, StructureDisplay::Entire).back().index == 3 && Near(c2::ShownSkins(pad, false, StructureDisplay::Entire).back().to, 117),
                  "partial display: the remaining skin stays at 10-110 whatever hides before and after it");
  }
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
  // H7 hardening: the end that does not move stays exactly; a change point nearer the second end than the first by a small margin moves the second; a point on an end moves nothing else.
  {
    c2::ChObj l2;
    l2.kind = c2::ChObj::Line;
    l2.ax = 0; l2.ay = 0; l2.bx = 10; l2.by = 0;
    d8test::Check(c2::ChangePoint(l2, 5.01, 7) && Near(l2.bx, 5.01) && Near(l2.by, 7) && Near(l2.ax, 0) && Near(l2.ay, 0) && c2::ChangePoint(l2, 4.99, 1) && Near(l2.ax, 4.99) && Near(l2.ay, 1) && Near(l2.bx, 5.01) && Near(l2.by, 7), "CHANGE: (5.01,7) is nearer the second end by a small margin and moves it; (4.99,1) is then nearer the first end");
    c2::ChObj c3;
    c3.kind = c2::ChObj::Circle;
    c3.cx = 1; c3.cy = 1; c3.r = 2;
    d8test::Check(c2::ChangePoint(c3, 4, 5) && Near(c3.r, 5) && Near(c3.cx, 1) && Near(c3.cy, 1) && c2::ChangePoint(c3, 1, -2) && Near(c3.r, 3) && !c2::ChangePoint(c3, 1, 1) && Near(c3.r, 3), "CHANGE: a circle about (1,1) changed to (4,5) has radius 5 and keeps its centre; to (1,-2) radius 3; the centre is refused");
  }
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
  // H7 hardening: a refused text change leaves every field of the text as it was; a negative height is refused too; block rotation can be a negative angle.
  {
    const c2::ChObj before = tx;
    d8test::Check(!c2::ChangeText(tx, "Other", -1, 90, "neg") && tx.style == before.style && Near(tx.height, before.height) && Near(tx.rotation, before.rotation) && tx.text == before.text && Near(tx.ix, before.ix) && c2::ChangeBlockRotation(bl, -90) && Near(bl.rotation, -90) && Near(bl.ix, 7), "CHANGE: a refused text change leaves the text unchanged; a block rotation of -90 is accepted");
  }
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
  // H7 hardening of the property values (boundaries and every spelling): colour 1 and 255 are accepted, 0 and 256 are not; transparency 0 and 90 are accepted, 91 and 12.5 are not, ByBlock is -2; standard lineweights 0.25 = 25, 2.11 = 211,
  // 0 = 0 and 0.09 = 9 are accepted, 0.5 mm is 50 but "0.55" is not; annotative Y, y, NO, no and yes; non-finite numbers are refused.
  d8test::Check(P("Color", "1") && o.color == 1 && P("Color", "255") && o.color == 255 && !P("Color", "256") && o.color == 255 && !P("Color", "-1") && o.color == 255 && !P("Color", "nan") && !P("Elev", "inf") && !P("Thickness", "nan") && !P("ltScale", "inf"), "CHANGE properties: colour 1 to 255; 256, -1, nan and inf refused");
  d8test::Check(P("TRansparency", "0") && o.transparency == 0 && P("TRansparency", "90") && o.transparency == 90 && !P("TRansparency", "91") && !P("TRansparency", "12.5") && o.transparency == 90 && P("TRansparency", "ByBlock") && o.transparency == -2 && P("TRansparency", "byLAYER") && o.transparency == -1, "CHANGE properties: transparency 0 to 90, ByBlock and ByLayer; 91 and 12.5 refused");
  d8test::Check(P("LWeight", "0.25") && o.lineweight == 25 && P("LWeight", "2.11") && o.lineweight == 211 && P("LWeight", "0") && o.lineweight == 0 && P("LWeight", "0.09") && o.lineweight == 9 && !P("LWeight", "0.55") && o.lineweight == 9 && !P("LWeight", "bogus") && P("LWeight", "bylayer") && o.lineweight == -1 && P("LWeight", "default") && o.lineweight == -3 && P("LWeight", "byblock") && o.lineweight == -2, "CHANGE properties: standard lineweights 0, 0.09, 0.25, 2.11 mm accepted, 0.55 refused, keywords in any case");
  d8test::Check(P("ANNotative", "Y") && o.annotative && P("ANNotative", "NO") && !o.annotative && P("ANNotative", "y") && o.annotative && P("ANNotative", "no") && !o.annotative && P("ANNotative", "yes") && o.annotative && !P("ANNotative", "") && o.annotative && P("Elev", "-3") && Near(o.elevation, -3) && P("Thickness", "-1.5") && Near(o.thickness, -1.5) && P("ltScale", "1e-3") && Near(o.ltscale, 0.001),
                "CHANGE properties: annotative Y, y, NO, no, yes; negative elevation and thickness are allowed; a tiny positive linetype scale is allowed");
  const c2::ChObj before_junk = o;
  d8test::Check(!P("Elev", "12abc") && !P("Elev", "") && !P("Color", "5x") && !P("ltScale", "0.5 mm") && !P("Thickness", "2,5") && !P("LWeight", "0.5mm") && !P("TRansparency", "50%") && Near(o.elevation, before_junk.elevation) && o.color == before_junk.color && Near(o.ltscale, before_junk.ltscale) && o.lineweight == before_junk.lineweight, "CHANGE properties: a number followed by other text is refused and changes nothing");
  d8test::Check(P("Material", "Global") && o.material == "Global" && P("Material", "BYBLOCK") && o.material == "ByBlock" && P("LType", "byblock") && o.linetype == "BYBLOCK" && P("LAyer", "walls") && o.layer == "WALLS" && !P("LAyer", "") && !P("Material", "") && !P("LType", ""), "CHANGE properties: built-in material and linetype names are found in any case; empty names are refused");
  const c2::ChObj snapshot = o;
  P("Color", "999");
  P("LAyer", "NOPE");
  d8test::Check(o.color == snapshot.color && o.layer == snapshot.layer && o.lineweight == snapshot.lineweight && Near(o.ltscale, snapshot.ltscale), "CHANGE properties: refused changes leave the object as it was");
}

}  // namespace
