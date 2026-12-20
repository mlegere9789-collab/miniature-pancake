// SQ11 drafting: spirals and helixes, 3D arrays, polyline offset with gap types, MIRRTEXT, DIMASSOC and POLYSIDES of
// include/dino8/kernel/cad2d_sq11_geom.h. Expected numbers come from closed forms (polar coordinates, the right-hand rule, a cyclic permutation
// of axes, a reflection, trigonometry of a corner) written in the comment above each test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_geom.h"
#include "sq9_drafting_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq11;
using sq9::Near;

bool NearV(V3 a, V3 b, double tol = 1e-9) { return Near(a.x, b.x, tol) && Near(a.y, b.y, tol) && Near(a.z, b.z, tol); }
bool NearP(P2 a, P2 b, double tol = 1e-9) { return Near(a.x, b.x, tol) && Near(a.y, b.y, tol); }
const double kTwoPi = 6.283185307179586;

// D8-AUTOCAD-DRAW-0020: "Create a 2D spiral or 3D helix from base and top radius or diameter, height or axis endpoint, number of turns (max 500)
// or turn height, and clockwise or counterclockwise twist."
// Point at parameter t (0..1, 32 steps per turn, so 32 x turns + 1 points): radius r0 + (r1 - r0) t, angle +- 2 pi turns t (counter-clockwise
// positive about the axis, the right-hand rule), height h t along the axis; for a Z axis the point is (r cos a, r sin a, h t).
//  A: radius 2 -> 2, height 6, 3 turns, CCW: 97 points, point i at t = i/96, start (2,0,0), quarter turn (i = 8, t = 1/12, angle pi/2) = (0,2,0.5), end (2,0,6)
//     CW: the same with sin negated: point 8 = (0,-2,0.5).
//  B: 2D spiral radius 1 -> 4, height 0, 2 turns: 65 points, r = 1 + 3 t, angle 4 pi t: midpoint (i = 32, t = 0.5) r 2.5 angle 2 pi = (2.5,0,0), end (4,0,0).
//  C: diameters 4 and 8 are radii 2 and 4: start (2,0,0); one turn -> end (4,0,h).
//  D: axis along +Y from the centre (0,0,0) to (0,3,0): the axis w = (0,1,0), u = X = (1,0,0), v = w x u = (0,0,-1): a quarter turn of radius 2 CCW (right-hand
//     rule about +Y takes X to -Z) at t = 0.25 (i = 8 of 33 for one turn) = (0, 0.75, -2). An axis end equal to the centre is a flat spiral about Z.
//  E: turn height: height 6 with turn height 2 = 3 turns (the `turns` field, 99, is ignored): the same 97 points as A; turn height 4 = 1.5 turns: 49 points, end angle 3 pi =
//     (-2,0,6); a downward height -6 gives z = -6 at the end.
//  F: 500 turns accepted (16001 points); 501, 0, -1 turns refused; turn height 0 refused; turns from a turn height beyond 500 (height 501, turn height 1)
//     refused, 500 accepted; radius 0 or negative (base or top) refused; a turn height with height 0 refused.
D8_EXTRA_TEST(Sq11DraftingSpiralAndHelix) {
  HelixSpec h;
  h.base_size = 2;
  h.top_size = 2;
  h.height = 6;
  h.turns = 3;
  std::vector<V3> p = HelixPoints(h);
  d8test::Check(p.size() == 97, "helix A: 3 turns have 97 points");
  bool all = p.size() == 97;
  for (size_t i = 0; all && i < p.size(); ++i) {
    const double t = static_cast<double>(i) / 96.0;
    all = NearV(p[i], {2 * std::cos(kTwoPi * 3 * t), 2 * std::sin(kTwoPi * 3 * t), 6 * t}, 1e-9);
  }
  d8test::Check(all, "helix A: every point on the closed form");
  d8test::Check(NearV(p[0], {2, 0, 0}) && NearV(p[8], {0, 2, 0.5}) && NearV(p[96], {2, 0, 6}), "helix A: start, quarter turn and end");
  h.clockwise = true;
  p = HelixPoints(h);
  d8test::Check(p.size() == 97 && NearV(p[8], {0, -2, 0.5}) && NearV(p[96], {2, 0, 6}), "helix A clockwise: the quarter turn is at -Y");
  all = p.size() == 97;
  for (size_t i = 0; all && i < p.size(); ++i) {
    const double t = static_cast<double>(i) / 96.0;
    all = NearV(p[i], {2 * std::cos(kTwoPi * 3 * t), -2 * std::sin(kTwoPi * 3 * t), 6 * t}, 1e-9);
  }
  d8test::Check(all, "helix A clockwise: every point on the closed form");

  HelixSpec b;
  b.base_size = 1;
  b.top_size = 4;
  b.height = 0;
  b.turns = 2;
  p = HelixPoints(b);
  d8test::Check(p.size() == 65, "spiral B: 2 turns have 65 points");
  all = p.size() == 65;
  for (size_t i = 0; all && i < p.size(); ++i) {
    const double t = static_cast<double>(i) / 64.0;
    const double r = 1 + 3 * t;
    all = NearV(p[i], {r * std::cos(2 * kTwoPi * t), r * std::sin(2 * kTwoPi * t), 0}, 1e-9);
  }
  d8test::Check(all, "spiral B: radius grows linearly, flat in the plane");
  d8test::Check(NearV(p[32], {2.5, 0, 0}) && NearV(p[64], {4, 0, 0}) && NearV(p[0], {1, 0, 0}), "spiral B: radii at start, middle and end");

  HelixSpec c;
  c.base_size = 4;
  c.top_size = 8;
  c.sizes_are_diameters = true;
  c.height = 5;
  c.turns = 1;
  p = HelixPoints(c);
  d8test::Check(p.size() == 33 && NearV(p[0], {2, 0, 0}) && NearV(p[32], {4, 0, 5}), "diameters 4 and 8 are radii 2 and 4");
  c.sizes_are_diameters = false;
  p = HelixPoints(c);
  d8test::Check(NearV(p[0], {4, 0, 0}) && NearV(p[32], {8, 0, 5}), "the same sizes as radii are twice as large");

  HelixSpec d;
  d.centre = {0, 0, 0};
  d.base_size = 2;
  d.top_size = 2;
  d.has_axis_end = true;
  d.axis_end = {0, 3, 0};
  d.turns = 1;
  p = HelixPoints(d);
  d8test::Check(p.size() == 33 && NearV(p[0], {2, 0, 0}) && NearV(p[8], {0, 0.75, -2}) && NearV(p[32], {2, 3, 0}), "helix D: axis along +Y, right-hand twist takes X to -Z");
  d.centre = {1, 1, 1};
  d.axis_end = {1, 1, 5};
  p = HelixPoints(d);
  d8test::Check(p.size() == 33 && NearV(p[0], {3, 1, 1}) && NearV(p[32], {3, 1, 5}) && NearV(p[8], {1, 3, 2}), "helix D: axis end above the centre is the Z axis, height 4");
  d.axis_end = {1, 1, 1};
  p = HelixPoints(d);
  d8test::Check(p.size() == 33 && NearV(p[32], {3, 1, 1}) && NearV(p[8], {1, 3, 1}), "an axis end equal to the centre gives a flat spiral");

  // Axes from the centre (1,2,3): slanted to (3,4,5) (direction (1,1,1)/sqrt 3, height sqrt 12), along +X to (6,2,3) (height 5) and along -X to (-4,2,3) (height 5; the two X axes need another
  // reference direction than X itself). Whatever the reference direction, every point of a 2-turn helix of radius 1 (1 to 3) lies at the distance r(t) = 1 + 2 t from the axis line, at the
  // height H t along it, the end is at the top radius 3 around the axis end in the plane perpendicular to the axis, and the twist is right-handed about the axis direction w for counter-clockwise (the cross
  // product of two neighbouring radial vectors points along +w) and left-handed for clockwise.
  const V3 axis_ends[3] = {{3, 4, 5}, {6, 2, 3}, {-4, 2, 3}};
  const double axis_heights[3] = {2 * std::sqrt(3.0), 5.0, 5.0};
  for (int ai = 0; ai < 3; ++ai)
    for (int cw = 0; cw < 2; ++cw) {
      const V3 c0{1, 2, 3};
      const V3 w = (1.0 / axis_heights[ai]) * (axis_ends[ai] - c0);
      HelixSpec t;
      t.centre = c0;
      t.has_axis_end = true;
      t.axis_end = axis_ends[ai];
      t.base_size = 1;
      t.top_size = 3;
      t.turns = 2;
      t.clockwise = cw == 1;
      p = HelixPoints(t);
      bool on = p.size() == 65;
      for (size_t i = 0; on && i < p.size(); ++i) {
        const double tt = static_cast<double>(i) / 64.0;
        const V3 rel = p[i] - c0;
        const double along = Dot(rel, w);
        const V3 radial = rel - along * w;
        on = Near(along, axis_heights[ai] * tt, 1e-9) && Near(Len(radial), 1 + 2 * tt, 1e-9);
        if (on && i + 1 < p.size()) {
          const V3 rel2 = p[i + 1] - c0;
          const V3 radial2 = rel2 - Dot(rel2, w) * w;
          const double turn = Dot(Cross(radial, radial2), w);
          on = cw == 1 ? turn < 0 : turn > 0;
        }
      }
      d8test::Check(on && Near(Len(p[64] - axis_ends[ai]), 3.0, 1e-9) && Near(Dot(p[64] - axis_ends[ai], w), 0.0, 1e-9),
                    (std::string("axis ") + std::to_string(ai) + (cw == 1 ? ", clockwise: on the closed form, left-handed" : ", counter-clockwise: on the closed form, right-handed")).c_str());
    }

  HelixSpec e;
  e.base_size = 2;
  e.top_size = 2;
  e.height = 6;
  e.by_turn_height = true;
  e.turn_height = 2;
  e.turns = 99;
  p = HelixPoints(e);
  d8test::Check(p.size() == 97 && NearV(p[8], {0, 2, 0.5}) && NearV(p[96], {2, 0, 6}), "turn height 2 over height 6 is 3 turns");
  e.turn_height = 4;
  p = HelixPoints(e);
  d8test::Check(p.size() == 49 && NearV(p[48], {-2, 0, 6}), "turn height 4 over height 6 is 1.5 turns");
  e.by_turn_height = false;
  e.turns = 1;
  e.height = -6;
  p = HelixPoints(e);
  d8test::Check(p.size() == 33 && NearV(p[32], {2, 0, -6}), "a negative height goes down");
  e.by_turn_height = true;
  e.turn_height = 2;
  p = HelixPoints(e);
  d8test::Check(p.size() == 97, "turns from the turn height use the size of a negative height");

  HelixSpec f;
  f.base_size = 1;
  f.top_size = 1;
  f.height = 1;
  f.turns = 500;
  d8test::Check(HelixPoints(f).size() == 16001, "500 turns accepted");
  std::string err;
  f.turns = 501;
  d8test::Check(HelixPoints(f, &err).empty() && !err.empty(), "501 turns refused");
  f.turns = 0;
  d8test::Check(HelixPoints(f).empty(), "0 turns refused");
  f.turns = -1;
  d8test::Check(HelixPoints(f).empty(), "-1 turns refused");
  f.turns = 1;
  f.base_size = 0;
  d8test::Check(HelixPoints(f).empty(), "base radius 0 refused");
  f.base_size = -1;
  d8test::Check(HelixPoints(f).empty(), "negative base radius refused");
  f.base_size = 1;
  f.top_size = 0;
  d8test::Check(HelixPoints(f).empty(), "top radius 0 refused");
  f.top_size = 1;
  f.by_turn_height = true;
  f.turn_height = 0;
  std::string herr;
  d8test::Check(HelixPoints(f, &herr).empty() && herr == "the turn height must be positive", "turn height 0 refused with its reason");
  f.turn_height = 1;
  f.height = 501;
  d8test::Check(HelixPoints(f).empty(), "501 turns from a turn height refused");
  f.height = 500;
  d8test::Check(HelixPoints(f).size() == 16001, "500 turns from a turn height accepted");
  f.height = 0;
  herr.clear();
  d8test::Check(HelixPoints(f, &herr).empty() && herr == "a turn height needs a height", "a turn height needs a height, refused with its reason");
}

// D8-AUTOCAD-MODIFY-0042: "Create nonassociative 3D rectangular arrays (rows, columns, levels) or polar arrays about an axis through two points,
// treating the selection as one element."
// Rectangular: the selection is the segment A = (0,0,0), B = (1,0,0). 2 rows x 3 columns x 2 levels with row distance 5 (along Y), column distance 10 (along X),
// level distance 20 (along Z): 12 copies in the order level, row, column; copy (l,r,c) is the whole selection moved by (10c, 5r, 20l): copy index 11 is
// (l=1,r=1,c=2): A -> (20,5,20), B -> (21,5,20); copy 1 (c=1): (10,0,0) and (11,0,0); copy 3 (r=1): (0,5,0); copy 6 (l=1): (0,0,20). A negative distance goes the other
// way: column distance -10, copy 1: (-10,0,0). In a UCS turned 90 degrees about Z (x = (0,1,0), y = (-1,0,0)) a column distance of 10 moves along world Y: (0,10,0) and
// a row distance of 5 along world -X: (-5,0,0). The first copy is the original. Refused: rows, columns or levels below 1, an empty selection.
// Polar: the selection is the point (1,0,0), the axis through (0,0,0) and (1,1,1). A rotation of 120 degrees about (1,1,1) carries X to Y to Z (cyclic permutation of the axes):
// 3 items over 360 degrees (step 120) are (1,0,0), (0,1,0), (0,0,1); over -360 (clockwise) they are (1,0,0), (0,0,1), (0,1,0). Axis along Z through (0,0,0)-(0,0,2),
// point (2,0,0), 3 items over 180 degrees (step 180/2 = 90): (2,0,0), (0,2,0), (-2,0,0). A selection of the segment (2,0,0)-(4,0,0) with 4 items over 360 (step 90) about Z:
// rotating, item 1 is (0,2,0)-(0,4,0); not rotating, the centre of its box (3,0,0) goes to (0,3,0), so item 1 is moved by (-3,3,0): (-1,3,0)-(1,3,0). The axis
// through (1,1,0)-(1,1,5), point (3,1,0), 90 degrees step: item 1 is (1,3,0). One item with a zero angle is the original alone. Refused: count 0, two equal axis points,
// angle 0 with several items, an empty selection.
D8_EXTRA_TEST(Sq11DraftingArray3d) {
  const Selection seg{{0, 0, 0}, {1, 0, 0}};
  ArrayRect3dSpec r;
  r.rows = 2;
  r.cols = 3;
  r.levels = 2;
  r.row_distance = 5;
  r.col_distance = 10;
  r.level_distance = 20;
  std::vector<Selection> out = ArrayRect3d(seg, r);
  d8test::Check(out.size() == 12, "rectangular array: 2 x 3 x 2 = 12 copies");
  if (out.size() == 12) {
    d8test::Check(NearV(out[0][0], {0, 0, 0}) && NearV(out[0][1], {1, 0, 0}), "the first copy is the original");
    d8test::Check(NearV(out[1][0], {10, 0, 0}) && NearV(out[1][1], {11, 0, 0}), "copy 1: next column");
    d8test::Check(NearV(out[3][0], {0, 5, 0}) && NearV(out[3][1], {1, 5, 0}), "copy 3: next row");
    d8test::Check(NearV(out[6][0], {0, 0, 20}) && NearV(out[6][1], {1, 0, 20}), "copy 6: next level");
    d8test::Check(NearV(out[11][0], {20, 5, 20}) && NearV(out[11][1], {21, 5, 20}), "copy 11: last column, row and level");
    d8test::Check(NearV(out[5][0], {20, 5, 0}), "copy 5: last column and row of level 0");
    d8test::Check(NearV(out[8][0], {20, 0, 20}), "copy 8: last column of level 1, first row");
  }
  r.col_distance = -10;
  out = ArrayRect3d(seg, r);
  d8test::Check(out.size() == 12 && NearV(out[1][0], {-10, 0, 0}), "a negative column distance goes the other way");
  ArrayRect3dSpec u;
  u.rows = 2;
  u.cols = 2;
  u.levels = 1;
  u.row_distance = 5;
  u.col_distance = 10;
  u.ucs.x = {0, 1, 0};
  u.ucs.y = {-1, 0, 0};
  out = ArrayRect3d(seg, u);
  d8test::Check(out.size() == 4 && NearV(out[1][0], {0, 10, 0}) && NearV(out[2][0], {-5, 0, 0}) && NearV(out[3][1], {-4, 10, 0}), "rows and columns follow the UCS axes");
  ArrayRect3dSpec bad;
  bad.rows = 0;
  std::string err;
  d8test::Check(ArrayRect3d(seg, bad, &err).empty() && !err.empty(), "0 rows refused");
  bad.rows = 1;
  bad.cols = 0;
  err.clear();
  d8test::Check(ArrayRect3d(seg, bad, &err).empty() && !err.empty(), "0 columns refused with a message");
  bad.cols = 1;
  bad.levels = -1;
  err.clear();
  d8test::Check(ArrayRect3d(seg, bad, &err).empty() && !err.empty(), "-1 levels refused with a message");
  bad.levels = 1;
  err.clear();
  d8test::Check(ArrayRect3d(Selection{}, bad, &err).empty() && err == "nothing selected", "an empty selection is refused with its reason");
  d8test::Check(ArrayRect3d(seg, bad).size() == 1, "1 x 1 x 1 is the original alone");

  ArrayPolar3dSpec p;
  p.a = {0, 0, 0};
  p.b = {1, 1, 1};
  p.count = 3;
  p.angle_deg = 360;
  const Selection pt{{1, 0, 0}};
  std::vector<Selection> q = ArrayPolar3d(pt, p);
  d8test::Check(q.size() == 3 && NearV(q[0][0], {1, 0, 0}) && NearV(q[1][0], {0, 1, 0}) && NearV(q[2][0], {0, 0, 1}), "polar about (1,1,1): X to Y to Z");
  p.angle_deg = -360;
  q = ArrayPolar3d(pt, p);
  d8test::Check(q.size() == 3 && NearV(q[1][0], {0, 0, 1}) && NearV(q[2][0], {0, 1, 0}), "polar clockwise: X to Z to Y");
  ArrayPolar3dSpec z;
  z.a = {0, 0, 0};
  z.b = {0, 0, 2};
  z.count = 3;
  z.angle_deg = 180;
  q = ArrayPolar3d(Selection{{2, 0, 0}}, z);
  d8test::Check(q.size() == 3 && NearV(q[0][0], {2, 0, 0}) && NearV(q[1][0], {0, 2, 0}) && NearV(q[2][0], {-2, 0, 0}), "3 items over 180 degrees: step 90");
  z.count = 4;
  z.angle_deg = 360;
  const Selection s2{{2, 0, 0}, {4, 0, 0}};
  q = ArrayPolar3d(s2, z);
  d8test::Check(q.size() == 4 && NearV(q[1][0], {0, 2, 0}) && NearV(q[1][1], {0, 4, 0}) && NearV(q[2][0], {-2, 0, 0}), "rotating items turn with the array");
  z.rotate = false;
  q = ArrayPolar3d(s2, z);
  d8test::Check(q.size() == 4 && NearV(q[1][0], {-1, 3, 0}) && NearV(q[1][1], {1, 3, 0}) && NearV(q[2][0], {-4, 0, 0}) && NearV(q[2][1], {-2, 0, 0}), "non-rotating items keep their orientation");
  ArrayPolar3dSpec off;
  off.a = {1, 1, 0};
  off.b = {1, 1, 5};
  off.count = 4;
  q = ArrayPolar3d(Selection{{3, 1, 0}}, off);
  d8test::Check(q.size() == 4 && NearV(q[1][0], {1, 3, 0}) && NearV(q[2][0], {-1, 1, 0}) && NearV(q[3][0], {1, -1, 0}), "axis away from the origin");
  off.count = 1;
  off.angle_deg = 0;
  q = ArrayPolar3d(Selection{{3, 1, 0}}, off);
  d8test::Check(q.size() == 1 && NearV(q[0][0], {3, 1, 0}), "one item with angle 0 is the original");
  ArrayPolar3dSpec e;
  e.a = {0, 0, 0};
  e.b = {0, 0, 1};
  e.count = 0;
  err.clear();
  d8test::Check(ArrayPolar3d(pt, e, &err).empty() && err == "the item count must be at least 1", "count 0 refused with its reason");
  e.count = 3;
  e.angle_deg = 0;
  err.clear();
  d8test::Check(ArrayPolar3d(pt, e, &err).empty() && err == "the angle is zero", "angle 0 with 3 items refused with its reason");
  e.angle_deg = 90;
  e.b = e.a;
  err.clear();
  d8test::Check(ArrayPolar3d(pt, e, &err).empty() && err == "the two axis points coincide", "equal axis points refused with their reason");
  e.b = {0, 0, 1};
  err.clear();
  d8test::Check(ArrayPolar3d(Selection{}, e, &err).empty() && err == "nothing selected", "an empty polar selection is refused with its reason");
  // A selection whose first point is not the lowest corner of its box: S = (2,1,1), (0,3,-1), box centre (1,2,0), 2 items over 360 degrees (step 180) about the Z axis through
  // the origin: the centre goes to (-1,-2,0), so a non-rotating copy is S moved by (-2,-4,0): (0,-3,1), (-2,-1,-1); a rotating copy is S turned 180 degrees about Z: (-2,-1,1), (0,-3,-1).
  ArrayPolar3dSpec h;
  h.a = {0, 0, 0};
  h.b = {0, 0, 1};
  h.count = 2;
  h.angle_deg = 360;
  const Selection s3{{2, 1, 1}, {0, 3, -1}};
  h.rotate = false;
  q = ArrayPolar3d(s3, h);
  d8test::Check(q.size() == 2 && NearV(q[0][0], {2, 1, 1}) && NearV(q[1][0], {0, -3, 1}) && NearV(q[1][1], {-2, -1, -1}), "non-rotating copy of a selection whose first point is not the box corner");
  h.rotate = true;
  q = ArrayPolar3d(s3, h);
  d8test::Check(q.size() == 2 && NearV(q[1][0], {-2, -1, 1}) && NearV(q[1][1], {0, -3, -1}), "rotating copy of the same selection");
}

// D8-AUTOCAD-SYSVAR-0012: "The program must keep the default offset distance in OFFSETDIST (real, not saved, initial -1 where any negative value
// means offset through a point and 0 or more is a fixed distance) and an OFFSETGAPTYPE setting that makes offset polylines close gaps with extended,
// filleted or chamfered corners."
// Polyline L = (0,0), (10,0), (10,10). To the right (side -1) by 2 the corner (10,0) is an outside corner: the offset segments are y = -2 and x = 12.
//   gap 0 (extend): (0,-2), (12,-2), (12,10).   gap 1 (fillet): (0,-2), (10,-2) with bulge tan(90/4) = 0.41421356237309503, (12,0), (12,10): an arc of
//   radius 2 about the corner counter-clockwise.   gap 2 (chamfer): (0,-2), (10,-2), (12,0), (12,10).
//   To the left (side +1) the corner is inside: the segments cross, whatever the gap type: distance 2: (0,2), (8,2), (8,10); distance 9: (0,9), (1,9), (1,10);
//   distance 11 the crossing (-1,11) is off the first segment: refused; for (0,0), (10,0), (10,3) a distance 5 puts the crossing (5,5) past the 3-long second segment's end: refused, 2 gives (0,2), (8,2), (8,3). Distance 0 gives the polyline itself.
// Right turn R = (0,0), (10,0), (10,-10) offset to the left by 2 (outside): extend (0,2), (12,2), (12,-10); fillet (0,2), (10,2) with bulge -0.41421356237309503 (clockwise),
//   (12,0), (12,-10); chamfer (0,2), (10,2), (12,0), (12,-10).
// A 60 degree turn M = (0,0), (10,0), (15,8.660254037844386) offset right by 1: the right normals are (0,-1) and (0.866,-0.5); the extended corner lies where
//   y = -1 meets the second offset line: x = 10.866025 - 0.5 x 0.5/0.866 x ... = 10.5773502691896, point (10.5773502691896, -1); fillet bulge tan(60/4) = 0.2679491924311227; chamfer
//   joins (10,-1) to (10.866025403784439, -0.5).
// S shape (0,0), (10,0), (10,10), (20,10) offset right by 2 with chamfer: (0,-2), (10,-2), (12,0), (12,8), (20,8) (the second corner is inside).
// Collinear (0,0), (5,0), (10,0) offset left by 1: (0,1), (5,1), (10,1). Refused: a reversal (0,0), (10,0), (0,0); a zero-length segment; one point; negative distance; side 0; gap 3.
// The distance and side of a through point: q = (5,-3): 3 on the right; (11,5): 1 on the right of the second segment; (9,5): 1 on the left; (5,4): 4 on the left; (5,0): 0 on the line.
// OFFSETDIST: initial -1; 2.5 is fixed whatever the through-point distance 3.5; 0 is fixed 0; -0.001 and -5 mean through the point (3.5); not saved in the drawing text.
D8_EXTRA_TEST(Sq11DraftingOffsetGapTypes) {
  const std::vector<P2> L{{0, 0}, {10, 0}, {10, 10}};
  std::vector<PlineVertex> o;
  d8test::Check(OffsetOpenPolyline(L, 2, -1, 0, o) && o.size() == 3 && NearP(o[0].p, {0, -2}) && NearP(o[1].p, {12, -2}) && NearP(o[2].p, {12, 10}) && o[1].bulge == 0, "right by 2, extended corner");
  d8test::Check(OffsetOpenPolyline(L, 2, -1, 1, o) && o.size() == 4 && NearP(o[0].p, {0, -2}) && NearP(o[1].p, {10, -2}) && Near(o[1].bulge, 0.41421356237309503, 1e-12) && NearP(o[2].p, {12, 0}) &&
                 NearP(o[3].p, {12, 10}) && o[0].bulge == 0 && o[2].bulge == 0, "right by 2, filleted corner");
  d8test::Check(OffsetOpenPolyline(L, 2, -1, 2, o) && o.size() == 4 && NearP(o[1].p, {10, -2}) && NearP(o[2].p, {12, 0}) && o[0].bulge == 0 && o[1].bulge == 0 && o[2].bulge == 0 && o[3].bulge == 0 && NearP(o[3].p, {12, 10}), "right by 2, chamfered corner, straight edges");
  for (int g = 0; g < 3; ++g) {
    d8test::Check(OffsetOpenPolyline(L, 2, 1, g, o) && o.size() == 3 && NearP(o[0].p, {0, 2}) && NearP(o[1].p, {8, 2}) && NearP(o[2].p, {8, 10}), ("left by 2, inside corner, gap type " + std::to_string(g)).c_str());
  }
  d8test::Check(OffsetOpenPolyline(L, 9, 1, 0, o) && o.size() == 3 && NearP(o[1].p, {1, 9}) && NearP(o[2].p, {1, 10}), "left by 9");
  d8test::Check(!OffsetOpenPolyline(L, 11, 1, 0, o), "left by 11 is too much for the corner");
  const std::vector<P2> shortleg{{0, 0}, {10, 0}, {10, 3}};
  d8test::Check(!OffsetOpenPolyline(shortleg, 5, 1, 0, o), "left by 5 is too much for a second segment of length 3");
  d8test::Check(OffsetOpenPolyline(shortleg, 2, 1, 0, o) && o.size() == 3 && NearP(o[1].p, {8, 2}) && NearP(o[2].p, {8, 3}), "left by 2 fits a second segment of length 3");
  d8test::Check(OffsetOpenPolyline(L, 0, 1, 0, o) && o.size() == 3 && NearP(o[1].p, {10, 0}) && NearP(o[2].p, {10, 10}), "distance 0 is the polyline");
  const std::vector<P2> R{{0, 0}, {10, 0}, {10, -10}};
  d8test::Check(OffsetOpenPolyline(R, 2, 1, 0, o) && o.size() == 3 && NearP(o[1].p, {12, 2}) && NearP(o[2].p, {12, -10}), "right turn, left by 2, extended");
  d8test::Check(OffsetOpenPolyline(R, 2, 1, 1, o) && o.size() == 4 && NearP(o[1].p, {10, 2}) && Near(o[1].bulge, -0.41421356237309503, 1e-12) && NearP(o[2].p, {12, 0}), "right turn, left by 2, filleted clockwise");
  d8test::Check(OffsetOpenPolyline(R, 2, 1, 2, o) && o.size() == 4 && NearP(o[1].p, {10, 2}) && NearP(o[2].p, {12, 0}) && o[1].bulge == 0, "right turn, left by 2, chamfered");
  const std::vector<P2> M{{0, 0}, {10, 0}, {15, 8.660254037844386}};
  d8test::Check(OffsetOpenPolyline(M, 1, -1, 0, o) && o.size() == 3 && NearP(o[1].p, {10.5773502691896, -1}, 1e-9), "60 degree turn, extended corner");
  d8test::Check(OffsetOpenPolyline(M, 1, -1, 1, o) && o.size() == 4 && Near(o[1].bulge, 0.2679491924311227, 1e-12) && NearP(o[1].p, {10, -1}) && NearP(o[2].p, {10.866025403784439, -0.5}), "60 degree turn, filleted: bulge tan(15 degrees)");
  d8test::Check(OffsetOpenPolyline(M, 1, -1, 2, o) && o.size() == 4 && o[1].bulge == 0 && NearP(o[1].p, {10, -1}) && NearP(o[2].p, {10.866025403784439, -0.5}), "60 degree turn, chamfered");
  const std::vector<P2> S{{0, 0}, {10, 0}, {10, 10}, {20, 10}};
  d8test::Check(OffsetOpenPolyline(S, 2, -1, 2, o) && o.size() == 5 && NearP(o[1].p, {10, -2}) && NearP(o[2].p, {12, 0}) && NearP(o[3].p, {12, 8}) && NearP(o[4].p, {20, 8}), "S shape: an outside and an inside corner");
  const std::vector<P2> C{{0, 0}, {5, 0}, {10, 0}};
  d8test::Check(OffsetOpenPolyline(C, 1, 1, 0, o) && o.size() == 3 && NearP(o[0].p, {0, 1}) && NearP(o[1].p, {5, 1}) && NearP(o[2].p, {10, 1}), "collinear segments");
  // A collinear corner followed by a turn: (0,0), (5,0), (10,0), (10,10) offset right by 2 with extended corners: (0,-2), (5,-2), (12,-2), (12,10).
  const std::vector<P2> CT{{0, 0}, {5, 0}, {10, 0}, {10, 10}};
  d8test::Check(OffsetOpenPolyline(CT, 2, -1, 0, o) && o.size() == 4 && NearP(o[0].p, {0, -2}) && NearP(o[1].p, {5, -2}) && NearP(o[2].p, {12, -2}) && NearP(o[3].p, {12, 10}), "a collinear corner followed by a turn");
  const std::vector<P2> Rev{{0, 0}, {10, 0}, {0, 0}};
  d8test::Check(!OffsetOpenPolyline(Rev, 1, 1, 0, o), "a reversal is refused");
  d8test::Check(!OffsetOpenPolyline({{0, 0}, {0, 0}, {5, 0}}, 1, 1, 0, o), "a zero-length segment is refused");
  d8test::Check(!OffsetOpenPolyline({{0, 0}}, 1, 1, 0, o), "one point is refused");
  d8test::Check(!OffsetOpenPolyline(L, -1, 1, 0, o), "a negative distance is refused");
  d8test::Check(!OffsetOpenPolyline(L, 1, 0, 0, o), "side 0 is refused");
  d8test::Check(!OffsetOpenPolyline(L, 1, 1, 3, o) && !OffsetOpenPolyline(L, 1, 1, -1, o), "gap type 3 and -1 are refused");
  double dist = -1;
  int side = 9;
  d8test::Check(NearestSegmentOffset(L, {5, -3}, dist, side) && Near(dist, 3) && side == -1, "through (5,-3): 3 on the right");
  d8test::Check(NearestSegmentOffset(L, {11, 5}, dist, side) && Near(dist, 1) && side == -1, "through (11,5): 1 on the right");
  d8test::Check(NearestSegmentOffset(L, {9, 5}, dist, side) && Near(dist, 1) && side == 1, "through (9,5): 1 on the left");
  d8test::Check(NearestSegmentOffset(L, {5, 4}, dist, side) && Near(dist, 4) && side == 1, "through (5,4): 4 on the left");
  d8test::Check(NearestSegmentOffset(L, {5, 0}, dist, side) && Near(dist, 0) && side == 0, "through (5,0): on the line");
  d8test::Check(NearestSegmentOffset(L, {-3, 0}, dist, side) && Near(dist, 3), "beyond the start: distance to the end point");
  d8test::Check(!NearestSegmentOffset({{0, 0}}, {1, 1}, dist, side), "one point has no segment");
  // One diagonal segment (2,3) to (6,7) lies on y = x + 1. From q = (2,7) the foot of the perpendicular is (4,5), distance sqrt 8 = 2.8284271247461903, q is on the left (+1);
  // from q = (6,3) the same distance on the right (-1); from (7,9) the nearest point is the end (6,7): distance sqrt 5 = 2.23606797749979 (the projection parameter is clamped).
  const std::vector<P2> D{{2, 3}, {6, 7}};
  d8test::Check(NearestSegmentOffset(D, {2, 7}, dist, side) && Near(dist, 2.8284271247461903) && side == 1, "a single diagonal segment, q on the left");
  d8test::Check(NearestSegmentOffset(D, {6, 3}, dist, side) && Near(dist, 2.8284271247461903) && side == -1, "a single diagonal segment, q on the right");
  d8test::Check(NearestSegmentOffset(D, {7, 9}, dist, side) && Near(dist, 2.23606797749979) && side == 1, "beyond the end of a diagonal segment");
  sv::Store s(false);
  d8test::Check(Near(s.Num("OFFSETDIST"), -1) && Near(sv::Store(true).Num("OFFSETDIST"), -1), "OFFSETDIST starts at -1");
  d8test::Check(Near(ResolveOffsetDistance(s, 3.5), 3.5), "-1: through the point");
  d8test::Check(s.SetNumber("OFFSETDIST", 2.5) == sv::Res::Ok && Near(ResolveOffsetDistance(s, 3.5), 2.5), "2.5 is a fixed distance");
  d8test::Check(s.SetNumber("OFFSETDIST", 0) == sv::Res::Ok && Near(ResolveOffsetDistance(s, 3.5), 0.0), "0 is a fixed distance");
  d8test::Check(s.SetNumber("OFFSETDIST", -0.001) == sv::Res::Ok && Near(ResolveOffsetDistance(s, 3.5), 3.5), "-0.001 means through a point");
  d8test::Check(s.SetNumber("OFFSETDIST", -5) == sv::Res::Ok && Near(ResolveOffsetDistance(s, 3.5), 3.5), "-5 means through a point");
  d8test::Check(s.SetText("OFFSETDIST", "abc") == sv::Res::BadType && Near(s.Num("OFFSETDIST"), -5), "text is refused, value kept");
  d8test::Check(s.SaveDrawing().find("OFFSETDIST") == std::string::npos && s.SaveDrawing().find("OFFSETGAPTYPE") == std::string::npos, "the offset variables are not saved in the drawing");
  sq9::ExpectDefault("OFFSETGAPTYPE", 0, 0);
  sq9::ExpectRange("OFFSETGAPTYPE", 0, 2, 1);
}

// D8-AUTOCAD-SYSVAR-0008: "The program must provide MIRRTEXT (default 0, saved in drawing) so MIRROR either keeps text readable and non-reversed (0)
// or mirrors text like other objects (1)."
// A text frame is its insertion point, the direction phi_t of its baseline and whether it is a mirror image. Reflecting about a line of direction phi turns
// directions into 2 phi - direction and swaps handedness. Text at (3,2), direction 0, normal:
//   about x = 5 (phi 90): point (7,2); MIRRTEXT 0: direction 0, normal; MIRRTEXT 1: direction 180, mirrored.
//   about y = 0 (phi 0): point (3,-2); 1: direction 0, mirrored (upside down); 0: unchanged direction and handedness.
//   about y = x (phi 45) with direction 30: point (2,3); 1: direction 90 - 30 = 60, mirrored.
//   about y = 4: (3,6); the line given the other way round gives the same result; direction 350 about phi 0 under 1: -350 -> 10.
//   mirroring twice with 1 returns the original direction and handedness; an already mirrored text becomes normal again.
D8_EXTRA_TEST(Sq11DraftingMirrtext) {
  const TextFrame t{{3, 2}, 0, false};
  TextFrame m = MirrorText(t, {5, 0}, {5, 1}, 0);
  d8test::Check(NearP(m.pos, {7, 2}) && Near(m.angle_deg, 0) && !m.mirrored, "MIRRTEXT 0 about x = 5: the text stays readable");
  m = MirrorText(t, {5, 0}, {5, 1}, 1);
  d8test::Check(NearP(m.pos, {7, 2}) && Near(m.angle_deg, 180) && m.mirrored, "MIRRTEXT 1 about x = 5: reversed");
  m = MirrorText(t, {0, 0}, {1, 0}, 1);
  d8test::Check(NearP(m.pos, {3, -2}) && Near(m.angle_deg, 0) && m.mirrored, "MIRRTEXT 1 about y = 0: upside down");
  m = MirrorText(t, {0, 0}, {1, 0}, 0);
  d8test::Check(NearP(m.pos, {3, -2}) && Near(m.angle_deg, 0) && !m.mirrored, "MIRRTEXT 0 about y = 0: unchanged");
  const TextFrame t30{{3, 2}, 30, false};
  m = MirrorText(t30, {0, 0}, {1, 1}, 1);
  d8test::Check(NearP(m.pos, {2, 3}) && Near(m.angle_deg, 60) && m.mirrored, "MIRRTEXT 1 about y = x: 30 becomes 60");
  m = MirrorText(t30, {0, 0}, {1, 1}, 0);
  d8test::Check(NearP(m.pos, {2, 3}) && Near(m.angle_deg, 30) && !m.mirrored, "MIRRTEXT 0 about y = x: direction 30 kept");
  m = MirrorText(t, {0, 4}, {2, 4}, 1);
  d8test::Check(NearP(m.pos, {3, 6}), "about y = 4 the point goes to (3,6)");
  const TextFrame m2 = MirrorText(t30, {1, 1}, {0, 0}, 1);
  d8test::Check(NearP(m2.pos, {2, 3}) && Near(m2.angle_deg, 60) && m2.mirrored, "the line given backwards is the same line");
  m = MirrorText({{3, 2}, 350, false}, {0, 0}, {1, 0}, 1);
  d8test::Check(Near(m.angle_deg, 10) && m.mirrored, "direction 350 about the X axis becomes 10");
  // A mirror line of direction phi = -179 degrees (through the origin and (cos 181, sin 181) = (-cos 1, -sin 1)) and a text of direction 20: 2 phi - 20 = -378, which is 342 once wrapped
  // into 0..360 (a wrap that only adds 360 once would leave -18).
  m = MirrorText({{3, 2}, 20, false}, {0, 0}, {-0.9998476951563913, -0.01745240643728351}, 1);
  d8test::Check(Near(m.angle_deg, 342, 1e-9) && m.mirrored, "direction 20 about a line at -179 degrees is 2 phi - 20 = -378, wrapped to 342");
  const TextFrame back = MirrorText(MirrorText(t30, {0, 0}, {1, 1}, 1), {0, 0}, {1, 1}, 1);
  d8test::Check(NearP(back.pos, t30.pos) && Near(back.angle_deg, 30) && !back.mirrored, "mirroring twice returns the text");
  m = MirrorText({{3, 2}, 0, true}, {0, 0}, {0, 1}, 1);
  d8test::Check(!m.mirrored, "a mirrored text mirrored again is normal");
  m = MirrorText({{3, 2}, 0, true}, {0, 0}, {0, 1}, 0);
  d8test::Check(m.mirrored, "MIRRTEXT 0 keeps a mirrored text as it is");
  sq9::ExpectDefault("MIRRTEXT", 0, 0);
  sq9::ExpectRange("MIRRTEXT", 0, 1, 1);
  sv::Store a(false);
  d8test::Check(a.SetNumber("MIRRTEXT", 1) == sv::Res::Ok && a.SaveDrawing().find("MIRRTEXT=1\n") != std::string::npos, "MIRRTEXT is written into the drawing text");
  sv::Store b(false);
  d8test::Check(b.LoadDrawing(a.SaveDrawing()) > 0 && Near(b.Num("MIRRTEXT"), 1), "MIRRTEXT is restored from the drawing text");
  sv::Store c(false);
  d8test::Check(Near(c.Num("MIRRTEXT"), 0) && c.SaveDrawing().find("MIRRTEXT=0\n") != std::string::npos, "the default 0 is written as 0");
}

// D8-AUTOCAD-SYSVAR-0005: "The program must support DIMASSOC (integer, default 2, saved in drawing but not in dimension styles) so that new
// dimensions are created exploded into separate objects (0), as single non-associative objects (1) or as single associative objects tied to
// geometry (2)."
// Points P0 = (0,0), P1 = (8,0), P2 = (3,3). Mode 0: six separate objects (two extension lines, the dimension line, two arrowheads, the text) and nothing kept as a
// dimension. Mode 1: one object, not tied; mode 2: one object, tied to P0 and P1. Measured value = |x1 - x0| = 8. Moving P1 to (12,0): the tied one reads 12, the plain
// one stays 8; moving it to (8,5) changes nothing (the measurement is horizontal); moving the unrelated P2 changes nothing; moving P0 to (-2,0) makes the tied one 14 (after
// P1 at (12,0): 14) while the plain one stays 8.
D8_EXTRA_TEST(Sq11DraftingDimassoc) {
  sv::Store s(false);
  d8test::Check(Near(s.Num("DIMASSOC"), 2) && Near(sv::Store(true).Num("DIMASSOC"), 2), "DIMASSOC defaults to 2");
  sq9::ExpectRange("DIMASSOC", 0, 2, 1);
  d8test::Check(s.SetNumber("DIMASSOC", 1) == sv::Res::Ok && s.SaveDrawing().find("DIMASSOC=1\n") != std::string::npos, "DIMASSOC is saved in the drawing");
  sv::Store t(false);
  d8test::Check(t.LoadDrawing(s.SaveDrawing()) > 0 && Near(t.Num("DIMASSOC"), 1), "DIMASSOC is restored from the drawing");
  d8test::Check(FindDimVar("DIMASSOC") == nullptr && DimDefaults(false).count("DIMASSOC") == 0, "DIMASSOC is not a dimension style variable");
  DimVars vars = DimDefaults(false);
  d8test::Check(!SetDimVar(vars, "DIMASSOC", 1), "a dimension style refuses DIMASSOC");
  DimDoc doc;
  doc.points = {{0, 0}, {8, 0}, {3, 3}};
  s.SetNumber("DIMASSOC", 0);
  std::vector<DimPart> parts = CreateLinearDimension(s, doc, 0, 1, 4);
  d8test::Check(parts.size() == 6 && parts[0] == DimPart::ExtensionLine && parts[1] == DimPart::ExtensionLine && parts[2] == DimPart::DimensionLine && parts[3] == DimPart::Arrowhead &&
                    parts[4] == DimPart::Arrowhead && parts[5] == DimPart::Text && doc.dims.empty(),
                "mode 0: six separate objects, no dimension object");
  s.SetNumber("DIMASSOC", 1);
  parts = CreateLinearDimension(s, doc, 0, 1, 4);
  d8test::Check(parts.size() == 1 && parts[0] == DimPart::DimensionObject && doc.dims.size() == 1 && !doc.dims[0].associative && Near(doc.dims[0].measured, 8), "mode 1: one plain object measuring 8");
  s.SetNumber("DIMASSOC", 2);
  parts = CreateLinearDimension(s, doc, 0, 1, 4);
  d8test::Check(parts.size() == 1 && doc.dims.size() == 2 && doc.dims[1].associative && Near(doc.dims[1].measured, 8) && doc.dims[1].i0 == 0 && doc.dims[1].i1 == 1, "mode 2: one associative object tied to P0 and P1");
  MoveDocPoint(doc, 1, {12, 0});
  d8test::Check(Near(doc.dims[0].measured, 8) && Near(doc.dims[1].measured, 12), "moving P1: the tied dimension follows, the plain one does not");
  MoveDocPoint(doc, 1, {12, 5});
  d8test::Check(Near(doc.dims[1].measured, 12), "a vertical move does not change a horizontal measurement");
  MoveDocPoint(doc, 2, {50, 50});
  d8test::Check(Near(doc.dims[0].measured, 8) && Near(doc.dims[1].measured, 12), "moving an unrelated point changes nothing");
  MoveDocPoint(doc, 0, {-2, 0});
  d8test::Check(Near(doc.dims[0].measured, 8) && Near(doc.dims[1].measured, 14), "moving P0: the tied dimension reads 14");
  d8test::Check(Near(doc.dims[0].line_y, 4) && Near(doc.dims[1].line_y, 4), "the dimension line height 4 is kept");
  // A dimension between P1 = (8,0) and P2 = (3,3), line height 7, measuring |3 - 8| = 5, tied to P1 and P2 only: moving P0 leaves it, P1 to (10,0) makes it 7, P2 to (1,3) makes it 9;
  // the plain one made at the same time stays 5.
  DimDoc d2;
  d2.points = {{0, 0}, {8, 0}, {3, 3}};
  s.SetNumber("DIMASSOC", 2);
  CreateLinearDimension(s, d2, 1, 2, 7);
  s.SetNumber("DIMASSOC", 1);
  CreateLinearDimension(s, d2, 1, 2, 7);
  d8test::Check(d2.dims.size() == 2 && d2.dims[0].associative && d2.dims[0].i0 == 1 && d2.dims[0].i1 == 2 && Near(d2.dims[0].measured, 5) && Near(d2.dims[0].line_y, 7) && !d2.dims[1].associative && Near(d2.dims[1].measured, 5) &&
                    Near(d2.dims[1].line_y, 7),
                "a dimension between P1 and P2 measures 5 and keeps its tie, its height and its kind");
  MoveDocPoint(d2, 0, {-5, 0});
  d8test::Check(Near(d2.dims[0].measured, 5), "moving P0 does not touch a dimension between P1 and P2");
  MoveDocPoint(d2, 1, {10, 0});
  d8test::Check(Near(d2.dims[0].measured, 7) && Near(d2.dims[1].measured, 5), "moving P1 to x = 10: the tied one reads 7, the plain one 5");
  MoveDocPoint(d2, 2, {1, 3});
  d8test::Check(Near(d2.dims[0].measured, 9) && Near(d2.dims[1].measured, 5), "moving P2 to x = 1: the tied one reads 9, the plain one 5");
}

// D8-AUTOCAD-CENSUS-0487: "Dino 8 provides the POLYSIDES system variable, which holds or controls: default number of polygon sides."
// POLYSIDES starts at 4 and takes whole numbers from 3 (a polygon needs three sides) to 1024. A polygon asked with 0 sides uses it. Inscribed in a circle of radius 1 about
// the origin starting at 0 degrees: 4 sides -> (1,0), (0,1), (-1,0), (0,-1); 7 sides: seven vertices at distance 1, neighbouring ones 2 sin(pi/7) = 0.8677674782351162
// apart; an explicit 3 overrides the variable: (1,0), (-0.5, 0.8660254037844386), (-0.5, -0.8660254037844386). Circumscribed about a circle of radius 1, 4 sides, first side
// touched at 0 degrees: the vertices are at distance 1/cos(45 degrees) in the directions 45, 135, ...: (1,1), (-1,1), (-1,-1), (1,-1); for 6 sides the distance is 1.1547005383792515
// and the midpoint of the side between the last and the first vertex is at distance 1 in direction 0, i.e. (1,0). A centre (5,5) shifts everything. Refused (empty): 2, 1025 sides,
// radius 0.
D8_EXTRA_TEST(Sq11DraftingPolysides) {
  sq9::ExpectDefault("POLYSIDES", 4, 4);
  sq9::ExpectRange("POLYSIDES", 3, 1024, 1);
  sq9::ExpectBadType("POLYSIDES", "5.5");
  sv::Store s(false);
  std::vector<P2> p = RegularPolygon(s, 0, {0, 0}, 1, true, 0);
  d8test::Check(p.size() == 4 && NearP(p[0], {1, 0}) && NearP(p[1], {0, 1}) && NearP(p[2], {-1, 0}) && NearP(p[3], {0, -1}), "default 4 sides inscribed");
  d8test::Check(s.SetNumber("POLYSIDES", 7) == sv::Res::Ok, "POLYSIDES 7");
  p = RegularPolygon(s, 0, {0, 0}, 1, true, 0);
  bool ok = p.size() == 7;
  for (size_t i = 0; ok && i < p.size(); ++i) ok = Near(std::hypot(p[i].x, p[i].y), 1.0) && Near(std::hypot(p[i].x - p[(i + 1) % 7].x, p[i].y - p[(i + 1) % 7].y), 0.8677674782351162);
  d8test::Check(ok, "POLYSIDES 7 gives a regular heptagon of circumradius 1");
  p = RegularPolygon(s, 3, {0, 0}, 1, true, 0);
  d8test::Check(p.size() == 3 && NearP(p[0], {1, 0}) && NearP(p[1], {-0.5, 0.8660254037844386}) && NearP(p[2], {-0.5, -0.8660254037844386}), "an explicit 3 overrides the variable");
  s.SetNumber("POLYSIDES", 4);
  p = RegularPolygon(s, 0, {0, 0}, 1, false, 0);
  d8test::Check(p.size() == 4 && NearP(p[0], {1, 1}) && NearP(p[1], {-1, 1}) && NearP(p[2], {-1, -1}) && NearP(p[3], {1, -1}), "circumscribed square");
  p = RegularPolygon(s, 6, {0, 0}, 1, false, 0);
  d8test::Check(p.size() == 6 && Near(std::hypot(p[0].x, p[0].y), 1.1547005383792515) && NearP({(p[5].x + p[0].x) / 2, (p[5].y + p[0].y) / 2}, {1, 0}), "circumscribed hexagon: the side between the last and first vertex touches the circle at 0 degrees");
  p = RegularPolygon(s, 0, {5, 5}, 2, true, 90);
  d8test::Check(p.size() == 4 && NearP(p[0], {5, 7}) && NearP(p[1], {3, 5}) && NearP(p[2], {5, 3}) && NearP(p[3], {7, 5}), "centre (5,5), radius 2, starting at 90 degrees");
  d8test::Check(RegularPolygon(s, 2, {0, 0}, 1, true, 0).empty() && RegularPolygon(s, 1025, {0, 0}, 1, true, 0).empty() && RegularPolygon(s, 5, {0, 0}, 0, true, 0).empty(), "2 sides, 1025 sides and radius 0 are refused");
  d8test::Check(RegularPolygon(s, 1024, {0, 0}, 1, true, 0).size() == 1024 && RegularPolygon(s, 3, {0, 0}, 1, true, 0).size() == 3, "3 and 1024 sides are accepted");
}

}  // namespace
