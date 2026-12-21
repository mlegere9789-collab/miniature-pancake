// SQ19 drafting: ALIGN, AREA, hyperlinks and the plot lineweight scale (include/dino8/kernel/cad2d_sq19_edit.h, cad2d_sq19_link.h, cad2d_sq19_plot.h). Every expected value is worked out
// on paper in the comment above its test (rotations of axis vectors, the shoelace formula, the reference resolution table of RFC 3986 section 5.4, proportions); none is read back from
// the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq19_edit.h"
#include "dino8/kernel/cad2d_sq19_link.h"
#include "dino8/kernel/cad2d_sq19_plot.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using c2::V3;
using namespace dino8::kernel::cad2d::sq19;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool NearV(V3 p, double x, double y, double z, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t) && Near(p.z, z, t); }
double D3(V3 a, V3 b) { return c2::Len(a - b); }

// D8-AUTOCAD-MODIFY-0041: "Align 3D objects using one, two or three source points matched to destination points to move, rotate and tilt them."
// One pair moves: source (1,2,3) to (4,6,8) is the shift (3,4,5); (2,2,2) goes to (5,6,7). Two pairs move and turn the source edge onto the destination edge by the shortest rotation, without
// scaling: source (0,0,0),(1,0,0), destination (2,0,0),(2,4,0): the X axis turns onto Y, a quarter turn about Z; the second source point lands on the ray at (2,1,0), not on (2,4,0); (3,0,5)
// goes to (2,3,5) and (0,2,0) to (2 - 2, 0, 0) = (0,0,0). Edges already parallel only shift: (0,0,0),(1,0,0) to (2,3,4),(5,3,4) takes (0,1,2) to (2,4,6). Opposite edges turn half a circle:
// (0,0,0),(1,0,0) to (0,0,0),(-3,0,0) takes (1,0,0) to (-1,0,0) and a point (0,1,0) to a point 1 from the origin on the plane x = 0. Three pairs also tilt: the source plane is turned about the
// edge so that the third source point lies in the destination plane on the side of the third destination point.
//  - source (0,0,0),(1,0,0),(0,1,0), destination (5,5,5),(5,6,5),(4,5,5): e1 to +Y, e2 to -X, so e3 = e1 x e2 to +Z (a quarter turn about Z): (2,3,4) goes to 2(0,1,0) + 3(-1,0,0) + 4(0,0,1) +
//    (5,5,5) = (2,7,9); the third source point lands on (4,5,5), the second on (5,6,5).
//  - source (0,0,0),(2,0,0),(0,1,0), destination (1,1,1),(1,1,6),(1,3,1): e1 to +Z, e2 to +Y, e3 to -X: the second source point goes to (1,1,3) (2 along the edge, not to 6), the third to (1,2,1), and
//    (0,0,1) to (0,1,1).
//  - the third destination point on the other side, (1,-1,1) instead: e2 to -Y, e3 = +Z x -Y = +X: the third source point lands on (1,0,1) and (0,0,1) on (2,1,1).
//  - a tilt: source (0,0,0),(1,0,0),(0,1,0), destination (0,0,0),(1,0,0),(0,0,1): a quarter turn about X taking Y to Z and Z to -Y: (0,2,3) goes to (0,-3,2).
// Lengths and angles do not change: every distance between transformed points equals the original one. Refused: no pair, four pairs, different numbers of points, two coinciding source or
// destination points, three source or destination points on one line (no plane).
D8_EXTRA_TEST(Sq19AlignOneTwoThreePairs) {
  Xform3 x;
  std::string why;
  d8test::Check(AlignObjects({{1, 2, 3}}, {{4, 6, 8}}, false, x, &why) && NearV(x.Apply({2, 2, 2}), 5, 6, 7) && NearV(x.Apply({1, 2, 3}), 4, 6, 8), "one pair: the shift (3,4,5)");
  d8test::Check(AlignObjects({{0, 0, 0}, {1, 0, 0}}, {{2, 0, 0}, {2, 4, 0}}, false, x) && NearV(x.Apply({1, 0, 0}), 2, 1, 0) && NearV(x.Apply({3, 0, 5}), 2, 3, 5) && NearV(x.Apply({0, 2, 0}), 0, 0, 0),
                "two pairs: turned onto the ray, not stretched to the second point");
  d8test::Check(AlignObjects({{0, 0, 0}, {1, 0, 0}}, {{2, 3, 4}, {5, 3, 4}}, false, x) && NearV(x.Apply({0, 1, 2}), 2, 4, 6) && NearV(x.Apply({1, 0, 0}), 3, 3, 4), "parallel edges: only a shift");
  d8test::Check(AlignObjects({{0, 0, 0}, {1, 0, 0}}, {{0, 0, 0}, {-3, 0, 0}}, false, x) && NearV(x.Apply({1, 0, 0}), -1, 0, 0) && Near(c2::Len(x.Apply({0, 1, 0})), 1) && Near(x.Apply({0, 1, 0}).x, 0),
                "opposite edges: half a turn");
  d8test::Check(AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{5, 5, 5}, {5, 6, 5}, {4, 5, 5}}, false, x) && NearV(x.Apply({2, 3, 4}), 2, 7, 9) && NearV(x.Apply({0, 1, 0}), 4, 5, 5) &&
                    NearV(x.Apply({1, 0, 0}), 5, 6, 5),
                "three pairs: a quarter turn about Z, (2,3,4) to (2,7,9)");
  d8test::Check(AlignObjects({{0, 0, 0}, {2, 0, 0}, {0, 1, 0}}, {{1, 1, 1}, {1, 1, 6}, {1, 3, 1}}, false, x) && NearV(x.Apply({2, 0, 0}), 1, 1, 3) && NearV(x.Apply({0, 1, 0}), 1, 2, 1) &&
                    NearV(x.Apply({0, 0, 1}), 0, 1, 1),
                "three pairs: the second source point lands 2 along the edge, e3 goes to -X");
  d8test::Check(AlignObjects({{0, 0, 0}, {2, 0, 0}, {0, 1, 0}}, {{1, 1, 1}, {1, 1, 6}, {1, -1, 1}}, false, x) && NearV(x.Apply({0, 1, 0}), 1, 0, 1) && NearV(x.Apply({0, 0, 1}), 2, 1, 1),
                "the third destination point on the other side flips the plane");
  d8test::Check(AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, 0}, {1, 0, 0}, {0, 0, 1}}, false, x) && NearV(x.Apply({0, 2, 3}), 0, -3, 2) && NearV(x.Apply({0, 1, 0}), 0, 0, 1), "a tilt about X");
  // Opposite edges along Y: source (0,0,0),(0,2,0), destination (1,1,1),(1,-3,1): the half turn takes the second source point to (1,-1,1) on the ray towards -Y. Any axis across Y gives a half turn: the
  // map keeps handedness (the images of e1, e2, e3 have the triple product +1, as a proper rotation must) and turns Y to -Y exactly: (0,1,0) goes to (1,0,1).
  d8test::Check(AlignObjects({{0, 0, 0}, {0, 2, 0}}, {{1, 1, 1}, {1, -3, 1}}, false, x) && NearV(x.Apply({0, 2, 0}), 1, -1, 1) && NearV(x.Apply({0, 1, 0}), 1, 0, 1), "opposite edges along Y: the second point lands on the ray towards -Y");
  {
    const V3 o = x.Apply({0, 0, 0}), a = x.Apply({1, 0, 0}) - o, b = x.Apply({0, 1, 0}) - o, c = x.Apply({0, 0, 1}) - o;
    d8test::Check(Near(c2::Dot(a, c2::Cross(b, c)), 1) && Near(c2::Len(a), 1) && Near(c2::Len(b), 1) && Near(c2::Len(c), 1), "the half turn is a proper rotation (triple product +1)");
  }
  {
    AlignObjects({{0, 0, 0}, {2, 1, 0}, {0, 3, 1}}, {{3, 3, 3}, {3, 6, 9}, {-5, 2, 4}}, false, x);
    const V3 o = x.Apply({0, 0, 0}), a = x.Apply({1, 0, 0}) - o, b = x.Apply({0, 1, 0}) - o, c = x.Apply({0, 0, 1}) - o;
    d8test::Check(Near(c2::Dot(a, c2::Cross(b, c)), 1), "a general three-pair alignment is a proper rotation too");
  }
  // Scaling is not part of this alignment: with two pairs and no scaling the size stays; asked for with one or three pairs it is refused with a reason.
  d8test::Check(AlignObjects({{0, 0, 0}, {2, 0, 0}}, {{0, 0, 0}, {0, 8, 0}}, false, x) && Near(x.s, 1) && NearV(x.Apply({2, 0, 0}), 0, 2, 0), "two pairs without scaling keep the size");
  d8test::Check(AlignObjects({{0, 0, 0}, {2, 0, 0}}, {{0, 0, 0}, {0, 8, 0}}, true, x) && Near(x.s, 4) && NearV(x.Apply({2, 0, 0}), 0, 8, 0), "two pairs with scaling: factor 4, the second point lands on the second destination point");
  d8test::Check(!AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, true, x, &why) && !why.empty(), "scaling with three pairs is refused with a reason");
  // Rigid: all distances are kept.
  const V3 pts[] = {{1, 2, 3}, {-4, 0.5, 2}, {7, -3, -1}, {0, 0, 0}};
  AlignObjects({{0, 0, 0}, {2, 1, 0}, {0, 3, 1}}, {{3, 3, 3}, {3, 6, 9}, {-5, 2, 4}}, false, x);
  bool rigid = true;
  for (int i = 0; i < 4; ++i)
    for (int j = i + 1; j < 4; ++j) rigid = rigid && Near(D3(x.Apply(pts[i]), x.Apply(pts[j])), D3(pts[i], pts[j]), 1e-9);
  d8test::Check(rigid, "a general three-pair alignment keeps every distance");
  d8test::Check(NearV(x.Apply({0, 0, 0}), 3, 3, 3), "and the first source point lands on the first destination point");
  why.clear();
  d8test::Check(!AlignObjects({}, {}, false, x, &why) && !why.empty() && !AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false, x), "no pair and four pairs are refused");
  d8test::Check(!AlignObjects({{0, 0, 0}, {1, 0, 0}}, {{0, 0, 0}}, false, x), "different numbers of points are refused");
  why.clear();
  d8test::Check(!AlignObjects({{1, 1, 1}, {1, 1, 1}}, {{0, 0, 0}, {1, 0, 0}}, false, x, &why) && !why.empty() && !AlignObjects({{0, 0, 0}, {1, 0, 0}}, {{2, 2, 2}, {2, 2, 2}}, false, x), "coinciding points of an edge are refused");
  d8test::Check(!AlignObjects({{0, 0, 0}, {1, 0, 0}, {2, 0, 0}}, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, false, x, &why) && !why.empty(), "three source points on a line are refused with a reason");
  d8test::Check(!AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, 0}, {1, 0, 0}, {3, 0, 0}}, false, x), "three destination points on a line are refused");
}

// D8-AUTOCAD-WEB-0002: "The AutoCAD web app must provide ALIGN to move, rotate, scale or tilt objects in 2D and 3D using between one and three pairs of source and destination points, with scaling offered only when two pairs are given."
// Scaling is a question with two pairs only (AlignOffersScaling is true for 2, false for 0, 1, 3 and 4), and asking for it with one or three pairs is refused with a reason. With two pairs the scale factor is the
// destination edge length over the source edge length and the second source point lands exactly on the second destination point. A rectangle (0,0),(4,0),(4,2),(0,2) with source (0,0),(4,0) and destination
// (10,10),(10,18): edge 4 to 8 so the factor 2, the X axis turns onto Y (a quarter turn), (x,y) goes to (10 - 2y, 10 + 2x): the corners land on (10,10), (10,18) (exactly the second destination point), (6,18), (6,10),
// and the area is 4 times 8 = 32 by the shoelace sum 1/2 |sum (x_i y_(i+1) - x_(i+1) y_i)|: (10*18-10*10) + (10*18-6*18) + (6*10-6*18) + (6*10-10*10) = 80 + 72 - 48 - 40 = 64, half is 32. Without scaling
// the second point lands on (10,14) and the corner (4,2) on (10 - 2, 10 + 4) = (8,14). Shrinking: source (0,0,0),(10,0,0), destination (0,0,0),(0,0,5) is a factor 0.5 and the turn of X onto Z: (10,4,0)
// goes to (0,2,5). In space, away from the origin: source (1,1,1),(3,1,1) (edge 2 along X), destination (4,5,6),(5,6,7) (edge (1,1,1), length sqrt 3): the factor is sqrt 3 / 2 = 0.8660, the second source point lands
// on (5,6,7); the direction (0,-1,1), across both edges (it is the cross product of X and (1,1,1)), is the axis of the shortest turn and keeps its direction: (1,0,2) goes to (4,5,6) + 0.8660 (0,-1,1) =
// (4,4.1340,6.8660); every distance is multiplied by the factor (|(1,1,1) to (2,3,0)| = sqrt 6 becomes 0.8660 sqrt 6) and handedness is kept (the triple product of the images of the axes is the factor cubed).
// No pair and four pairs are refused. One pair moves (scaling refused); three pairs tilt and keep the size: the quarter turn about Z (2,3,4) to (2,7,9) of source (0,0,0),(1,0,0),(0,1,0) and destination (5,5,5),(5,6,5),(4,5,5); the tilt about X
// (0,2,3) to (0,-3,2); source (0,0,0),(2,0,0),(0,1,0) to (1,1,1),(1,1,6),(1,3,1) lands the second point on (1,1,3) and the third on (1,2,1); every distance of a general three-pair alignment is kept.
D8_EXTRA_TEST(Sq19AlignScalingOnlyWithTwoPairs) {
  d8test::Check(AlignOffersScaling(2) && !AlignOffersScaling(0) && !AlignOffersScaling(1) && !AlignOffersScaling(3) && !AlignOffersScaling(4), "scaling is offered with two pairs only");
  Xform3 x;
  std::string why;
  d8test::Check(!AlignObjects({{0, 0, 0}}, {{1, 1, 1}}, true, x, &why) && !why.empty(), "scaling with one pair is refused with a reason");
  why.clear();
  d8test::Check(!AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, true, x, &why) && !why.empty(), "scaling with three pairs is refused with a reason");
  why.clear();
  d8test::Check(!AlignObjects({}, {}, false, x, &why) && !why.empty() && !AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false, x), "no pair and four pairs are refused");
  d8test::Check(AlignObjects({{1, 2, 3}}, {{4, 6, 8}}, false, x) && Near(x.s, 1) && NearV(x.Apply({2, 2, 2}), 5, 6, 7), "one pair moves, no scale");
  d8test::Check(AlignObjects({{0, 0, 0}, {4, 0, 0}}, {{10, 10, 0}, {10, 18, 0}}, true, x) && Near(x.s, 2), "two pairs with scaling: the factor is 8 / 4 = 2");
  d8test::Check(NearV(x.Apply({0, 0, 0}), 10, 10, 0) && NearV(x.Apply({4, 0, 0}), 10, 18, 0) && NearV(x.Apply({4, 2, 0}), 6, 18, 0) && NearV(x.Apply({0, 2, 0}), 6, 10, 0), "the rectangle lands on (10,10), (10,18), (6,18), (6,10)");
  const V3 after[4] = {x.Apply({0, 0, 0}), x.Apply({4, 0, 0}), x.Apply({4, 2, 0}), x.Apply({0, 2, 0})};
  double a2 = 0;
  for (int i = 0; i < 4; ++i) a2 += after[i].x * after[(i + 1) % 4].y - after[(i + 1) % 4].x * after[i].y;
  d8test::Check(Near(std::fabs(a2) / 2, 32), "its area is 32, four times the 8 before");
  d8test::Check(AlignObjects({{0, 0, 0}, {4, 0, 0}}, {{10, 10, 0}, {10, 18, 0}}, false, x) && Near(x.s, 1) && NearV(x.Apply({4, 0, 0}), 10, 14, 0) && NearV(x.Apply({4, 2, 0}), 8, 14, 0), "without scaling: the second point lands on (10,14), the corner on (8,14)");
  d8test::Check(AlignObjects({{0, 0, 0}, {10, 0, 0}}, {{0, 0, 0}, {0, 0, 5}}, true, x) && Near(x.s, 0.5) && NearV(x.Apply({10, 4, 0}), 0, 2, 5), "shrinking by 0.5 and turning X onto Z: (10,4,0) to (0,2,5)");
  // In space, away from the origin.
  const double f = std::sqrt(3.0) / 2;
  d8test::Check(AlignObjects({{1, 1, 1}, {3, 1, 1}}, {{4, 5, 6}, {5, 6, 7}}, true, x) && Near(x.s, f), "space: the factor is sqrt 3 / 2");
  d8test::Check(NearV(x.Apply({3, 1, 1}), 5, 6, 7) && NearV(x.Apply({1, 1, 1}), 4, 5, 6), "space: the source points land on the destination points");
  d8test::Check(NearV(x.Apply({1, 0, 2}), 4, 5 - f, 6 + f), "space: the axis direction (0,-1,1) keeps its direction and is scaled");
  const V3 p{1, 1, 1}, q{2, 3, 0};
  d8test::Check(Near(D3(x.Apply(p), x.Apply(q)), f * std::sqrt(6.0)), "space: distances are multiplied by the factor");
  {
    const V3 o = x.Apply({0, 0, 0}), a = x.Apply({1, 0, 0}) - o, b = x.Apply({0, 1, 0}) - o, c = x.Apply({0, 0, 1}) - o;
    d8test::Check(Near(c2::Dot(a, c2::Cross(b, c)), f * f * f) && Near(c2::Len(a), f), "space: handedness kept, the triple product is the factor cubed");
  }
  // Three pairs tilt and keep the size.
  d8test::Check(AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{5, 5, 5}, {5, 6, 5}, {4, 5, 5}}, false, x) && Near(x.s, 1) && NearV(x.Apply({2, 3, 4}), 2, 7, 9), "three pairs: a quarter turn about Z, (2,3,4) to (2,7,9)");
  d8test::Check(AlignObjects({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, 0}, {1, 0, 0}, {0, 0, 1}}, false, x) && Near(x.s, 1) && NearV(x.Apply({0, 2, 3}), 0, -3, 2), "a tilt about X");
  d8test::Check(AlignObjects({{0, 0, 0}, {2, 0, 0}, {0, 1, 0}}, {{1, 1, 1}, {1, 1, 6}, {1, 3, 1}}, false, x) && NearV(x.Apply({2, 0, 0}), 1, 1, 3) && NearV(x.Apply({0, 1, 0}), 1, 2, 1), "three pairs: (1,1,3) and (1,2,1)");
  const V3 pts[] = {{1, 2, 3}, {-4, 0.5, 2}, {7, -3, -1}, {0, 0, 0}};
  AlignObjects({{0, 0, 0}, {2, 1, 0}, {0, 3, 1}}, {{3, 3, 3}, {3, 6, 9}, {-5, 2, 4}}, false, x);
  bool rigid = true;
  for (int i = 0; i < 4; ++i)
    for (int j = i + 1; j < 4; ++j) rigid = rigid && Near(D3(x.Apply(pts[i]), x.Apply(pts[j])), D3(pts[i], pts[j]), 1e-9);
  d8test::Check(rigid && NearV(x.Apply({0, 0, 0}), 3, 3, 3), "a general three-pair alignment keeps every distance");
  d8test::Check(AlignObjects({{0, 0, 0}, {3, 0, 0}}, {{1, 1, 1}, {1, 1, 1}}, true, x) == false, "a destination edge of no length is refused with scaling too");
}

// D8-AUTOCAD-MODIFY-0072 (narrowed): "AREA gives the area, perimeter and centroid of a point sequence, a circle and a region whose outer loop has interior islands (their areas are taken off and their boundaries are counted
// in the perimeter), and a running total that figures are added to and subtracted from."
// By hand: a 10 x 5 rectangle (0,0),(10,0),(10,5),(0,5): area 50, perimeter 30 (the closing side counts), centroid (5,2.5); in the opposite order the area is still 50. A triangle (0,0),(4,0),(0,3): area 6,
// perimeter 4+3+5 = 12, centroid (4/3,1). An L of the rectangles (0,0)-(2,1) and (0,1)-(1,2): points (0,0),(2,0),(2,1),(1,1),(1,2),(0,2), area 3, perimeter 2+1+1+1+1+2 = 8, centroid ((2*1+1*0.5)/3,
// (2*0.5+1*1.5)/3) = (5/6,5/6). A circle of radius 3 at (1,1): area 9 pi, perimeter 6 pi, centroid (1,1). Fewer than 3 points or points on a line have no area. The 10 x 5 rectangle with a 2 x 2 island
// (1,1)-(3,3): area 46, perimeter 30 + 8 = 38, centroid x (50*5 - 4*2)/46 = 242/46, y (50*2.5 - 4*2)/46 = 117/46; with a second island (6,1)-(8,2) (area 2, centroid (7,1.5), perimeter 6): area 44,
// perimeter 44, centroid x (250 - 8 - 14)/44 = 228/44, y (125 - 8 - 3)/44 = 114/44. An island larger than the outer loop, or as big as it, is refused, and so is an outer loop or an island that is not a polygon (two points, three points on a line). The total: add 50, subtract 4, gives 46; subtract 100 gives -54;
// adding the circle 9 pi to a fresh total gives 9 pi.
D8_EXTRA_TEST(Sq19AreaPerimeterIslandsAndTotals) {
  AreaFigure f;
  const std::vector<P2> rect{{0, 0}, {10, 0}, {10, 5}, {0, 5}};
  d8test::Check(PolygonMeasure(rect, f) && Near(f.area, 50) && Near(f.perimeter, 30) && Near(f.centroid.x, 5) && Near(f.centroid.y, 2.5), "10 x 5: area 50, perimeter 30, centroid (5,2.5)");
  const std::vector<P2> rev{{0, 5}, {10, 5}, {10, 0}, {0, 0}};
  d8test::Check(PolygonMeasure(rev, f) && Near(f.area, 50) && Near(f.perimeter, 30) && Near(f.centroid.x, 5) && Near(f.centroid.y, 2.5), "the opposite order gives the same figures");
  const std::vector<P2> tri{{0, 0}, {4, 0}, {0, 3}};
  d8test::Check(PolygonMeasure(tri, f) && Near(f.area, 6) && Near(f.perimeter, 12) && Near(f.centroid.x, 4.0 / 3) && Near(f.centroid.y, 1), "triangle: area 6, perimeter 12, centroid (4/3,1)");
  const std::vector<P2> el{{0, 0}, {2, 0}, {2, 1}, {1, 1}, {1, 2}, {0, 2}};
  d8test::Check(PolygonMeasure(el, f) && Near(f.area, 3) && Near(f.perimeter, 8) && Near(f.centroid.x, 5.0 / 6) && Near(f.centroid.y, 5.0 / 6), "L shape: area 3, perimeter 8, centroid (5/6,5/6)");
  const double pi = 3.14159265358979323846;
  const AreaFigure c = CircleMeasure({1, 1}, 3);
  d8test::Check(Near(c.area, 9 * pi) && Near(c.perimeter, 6 * pi) && Near(c.centroid.x, 1) && Near(c.centroid.y, 1), "circle of radius 3: 9 pi, 6 pi, centre (1,1)");
  d8test::Check(!PolygonMeasure({{0, 0}, {1, 1}}, f) && !PolygonMeasure({{0, 0}, {1, 1}, {2, 2}}, f), "two points and three points on a line have no area");
  const std::vector<P2> isl1{{1, 1}, {3, 1}, {3, 3}, {1, 3}};
  d8test::Check(RegionMeasure(rect, {isl1}, f) && Near(f.area, 46) && Near(f.perimeter, 38) && Near(f.centroid.x, 242.0 / 46) && Near(f.centroid.y, 117.0 / 46), "with an island: area 46, perimeter 38, centroid (242/46,117/46)");
  const std::vector<P2> isl2{{6, 1}, {8, 1}, {8, 2}, {6, 2}};
  d8test::Check(RegionMeasure(rect, {isl1, isl2}, f) && Near(f.area, 44) && Near(f.perimeter, 44) && Near(f.centroid.x, 228.0 / 44) && Near(f.centroid.y, 114.0 / 44), "two islands: area 44, perimeter 44, centroid (228/44,114/44)");
  d8test::Check(RegionMeasure(rect, {}, f) && Near(f.area, 50) && Near(f.perimeter, 30), "no island: the plain figure");
  d8test::Check(!RegionMeasure(isl1, {rect}, f), "an island bigger than the outer loop is refused");
  d8test::Check(!RegionMeasure(rect, {rect}, f), "an island as big as the outer loop leaves no area and is refused");
  d8test::Check(!RegionMeasure({{0, 0}, {1, 1}}, {}, f) && !RegionMeasure({{0, 0}, {1, 1}, {2, 2}}, {}, f), "an outer loop that is not a polygon is refused");
  d8test::Check(!RegionMeasure(rect, {{{1, 1}, {2, 2}, {3, 3}}}, f) && !RegionMeasure(rect, {isl1, {{6, 1}, {7, 1}}}, f), "an island that is not a polygon is refused, whatever the others are");
  AreaTotal t;
  t.Add(50);
  t.Subtract(4);
  d8test::Check(Near(t.Total(), 46), "add 50, subtract 4: 46");
  t.Subtract(100);
  d8test::Check(Near(t.Total(), -54), "subtract 100: -54");
  AreaTotal u;
  u.Add(c.area);
  d8test::Check(Near(u.Total(), 9 * pi), "a fresh total with the circle: 9 pi");
}

// D8-AUTOCAD-CMDLINE-0199: "Dino 8 must attach hyperlinks to drawing objects pointing to files or URLs, stored as full paths or relative to a base path system variable."
// Reference resolution is that of RFC 3986 section 5.4, whose table is the oracle: base "http://a/b/c/d;p?q": "g:h" is "g:h"; "g" is "http://a/b/c/g"; "./g" the same; "g/" "http://a/b/c/g/";
// "/g" "http://a/g"; "//g" "http://g"; "?y" "http://a/b/c/d;p?y"; "g?y" "http://a/b/c/g?y"; "#s" "http://a/b/c/d;p?q#s"; "g#s" "http://a/b/c/g#s"; "g?y#s" "http://a/b/c/g?y#s"; ";x" "http://a/b/c/;x";
// "g;x" "http://a/b/c/g;x"; "g;x?y#s" "http://a/b/c/g;x?y#s"; "" "http://a/b/c/d;p?q"; "." "http://a/b/c/"; "./" the same; ".." "http://a/b/"; "../" the same; "../g" "http://a/b/g"; "../.." "http://a/";
// "../../" the same; "../../g" "http://a/g"; and the abnormal ones: "../../../g" "http://a/g"; "../../../../g" "http://a/g"; "/./g" "http://a/g"; "/../g" "http://a/g"; "g." "http://a/b/c/g.";
// ".g" "http://a/b/c/.g"; "g.." "http://a/b/c/g.."; "..g" "http://a/b/c/..g"; "./../g" "http://a/b/g"; "./g/." "http://a/b/c/g/"; "g/./h" "http://a/b/c/g/h"; "g/../h" "http://a/b/c/h";
// "g;x=1/./y" "http://a/b/c/g;x=1/y"; "g;x=1/../y" "http://a/b/c/y"; "g?y/./x" "http://a/b/c/g?y/./x"; "g?y/../x" "http://a/b/c/g?y/../x"; "g#s/./x" "http://a/b/c/g#s/./x"; "g#s/../x" "http://a/b/c/g#s/../x";
// "http:g" "http:g". Objects: each object keeps its own links (an object may have two); an empty target is refused; a backslash path is stored with slashes. Following a link: a full path or URL is
// opened as it is whatever HYPERLINKBASE says; a relative one is resolved against HYPERLINKBASE as a folder (a missing closing slash does not matter), else against the drawing's folder. With base
// "C:/projects/site/drawings": "../docs/spec.pdf" is "C:/projects/site/docs/spec.pdf"; "sub/plan.dwg" is "C:/projects/site/drawings/sub/plan.dwg"; "D:\data\x.pdf" stays "D:/data/x.pdf";
// "https://example.org/a/b?x=1#top" stays. Base "/home/u/proj": "/srv/files/x.pdf" stays and "notes/a.txt" is "/home/u/proj/notes/a.txt". Empty base and drawing folder "/home/u/proj/dwg":
// "../spec.pdf" is "/home/u/proj/spec.pdf". A URL as base "https://example.org/docs": "spec.pdf" is "https://example.org/docs/spec.pdf". The variable is text, empty at the start, any text is
// accepted, and it is written into the drawing and read back.
D8_EXTRA_TEST(Sq19HyperlinksFullAndRelativeToBase) {
  const std::string base = "http://a/b/c/d;p?q";
  struct R { const char* ref; const char* want; };
  const R table[] = {{"g:h", "g:h"}, {"g", "http://a/b/c/g"}, {"./g", "http://a/b/c/g"}, {"g/", "http://a/b/c/g/"}, {"/g", "http://a/g"}, {"//g", "http://g"}, {"?y", "http://a/b/c/d;p?y"},
                     {"g?y", "http://a/b/c/g?y"}, {"#s", "http://a/b/c/d;p?q#s"}, {"g#s", "http://a/b/c/g#s"}, {"g?y#s", "http://a/b/c/g?y#s"}, {";x", "http://a/b/c/;x"},
                     {"g;x", "http://a/b/c/g;x"}, {"g;x?y#s", "http://a/b/c/g;x?y#s"}, {"", "http://a/b/c/d;p?q"}, {".", "http://a/b/c/"}, {"./", "http://a/b/c/"}, {"..", "http://a/b/"},
                     {"../", "http://a/b/"}, {"../g", "http://a/b/g"}, {"../..", "http://a/"}, {"../../", "http://a/"}, {"../../g", "http://a/g"}, {"../../../g", "http://a/g"},
                     {"../../../../g", "http://a/g"}, {"/./g", "http://a/g"}, {"/../g", "http://a/g"}, {"g.", "http://a/b/c/g."}, {".g", "http://a/b/c/.g"}, {"g..", "http://a/b/c/g.."},
                     {"..g", "http://a/b/c/..g"}, {"./../g", "http://a/b/g"}, {"./g/.", "http://a/b/c/g/"}, {"g/./h", "http://a/b/c/g/h"}, {"g/../h", "http://a/b/c/h"},
                     {"g;x=1/./y", "http://a/b/c/g;x=1/y"}, {"g;x=1/../y", "http://a/b/c/y"}, {"g?y/./x", "http://a/b/c/g?y/./x"}, {"g?y/../x", "http://a/b/c/g?y/../x"},
                     {"g#s/./x", "http://a/b/c/g#s/./x"}, {"g#s/../x", "http://a/b/c/g#s/../x"}, {"http:g", "http:g"}};
  for (const R& r : table) d8test::Check(ResolveReference(base, r.ref) == r.want, (std::string("RFC 3986: \"") + r.ref + "\" is " + r.want).c_str());
  // Further cases worked from the same algorithm (section 5.2.2 and 5.2.4): a reference with its own scheme or authority is cleaned of dot segments too; schemes may hold + - and a full stop; a base with no
  // slash merges to the reference alone (so a leading ./ or ../ is dropped), a relative base a/b with ./g gives a/g.
  d8test::Check(ResolveReference(base, "https://h/a/./b/../c") == "https://h/a/c", "own scheme and authority: the dot segments go, https://h/a/c");
  d8test::Check(ResolveReference(base, "//h/x/../y") == "http://h/y", "own authority: //h/x/../y is http://h/y");
  d8test::Check(ResolveReference(base, "svn+ssh://h/p") == "svn+ssh://h/p" && ResolveReference(base, "a-b.c+d:x/y") == "a-b.c+d:x/y", "schemes with + - and a full stop are schemes");
  d8test::Check(ResolveReference("x", "./g") == "g" && ResolveReference("x", "../g") == "g" && ResolveReference("x", "g") == "g", "a base with no slash: ./g, ../g and g are g");
  d8test::Check(ResolveReference("a/b", "./g") == "a/g" && ResolveReference("a/b/", "g/./h") == "a/b/g/h", "a relative base: a/b with ./g is a/g, a/b/ with g/./h is a/b/g/h");
  HyperlinkTable t;
  d8test::Check(t.Attach(1, "docs/spec.pdf", "the spec") && t.Attach(1, "https://example.org/x") && t.Attach(2, "D:\\data\\x.pdf"), "links attached to two objects");
  d8test::Check(t.Links(1).size() == 2 && t.Links(1)[0].target == "docs/spec.pdf" && t.Links(1)[0].description == "the spec" && t.Links(1)[1].target == "https://example.org/x", "object 1 has its two links, relative as typed");
  d8test::Check(t.Links(2).size() == 1 && t.Links(2)[0].target == "D:/data/x.pdf" && t.Links(3).empty(), "object 2 has one link with slashes; object 3 has none");
  d8test::Check(!t.Attach(3, "") && t.Links(3).empty(), "an empty target is refused");
  d8test::Check(t.Remove(1) && t.Links(1).empty() && !t.Remove(1) && t.Links(2).size() == 1, "links of one object removed, the other kept");
  sv::Store s(false);
  d8test::Check(s.Str("HYPERLINKBASE").empty(), "HYPERLINKBASE is empty at the start");
  d8test::Check(s.SetText("HYPERLINKBASE", "C:/projects/site/drawings") == sv::Res::Ok, "the base is set");
  d8test::Check(FollowHyperlink(s, {"../docs/spec.pdf", ""}, "Z:/elsewhere") == "C:/projects/site/docs/spec.pdf", "relative with a base: ../docs/spec.pdf");
  d8test::Check(FollowHyperlink(s, {"sub/plan.dwg", ""}, "Z:/elsewhere") == "C:/projects/site/drawings/sub/plan.dwg", "relative with a base: sub/plan.dwg");
  d8test::Check(FollowHyperlink(s, t.Links(2)[0], "Z:/elsewhere") == "D:/data/x.pdf", "a full path is opened as it is");
  d8test::Check(FollowHyperlink(s, {"https://example.org/a/b?x=1#top", ""}, "Z:/elsewhere") == "https://example.org/a/b?x=1#top", "a URL is opened as it is");
  s.SetText("HYPERLINKBASE", "/home/u/proj");
  d8test::Check(FollowHyperlink(s, {"/srv/files/x.pdf", ""}, "/d") == "/srv/files/x.pdf" && FollowHyperlink(s, {"notes/a.txt", ""}, "/d") == "/home/u/proj/notes/a.txt", "unix: full path kept, relative resolved");
  s.SetText("HYPERLINKBASE", "https://example.org/docs");
  d8test::Check(FollowHyperlink(s, {"spec.pdf", ""}, "/d") == "https://example.org/docs/spec.pdf", "a URL base");
  s.SetText("HYPERLINKBASE", "");
  d8test::Check(FollowHyperlink(s, {"../spec.pdf", ""}, "/home/u/proj/dwg") == "/home/u/proj/spec.pdf", "empty base: the drawing's folder");
  s.SetText("HYPERLINKBASE", "C:/base/");
  const std::string saved = s.SaveDrawing();
  sv::Store back(false);
  d8test::Check(saved.find("HYPERLINKBASE=C:/base/\n") != std::string::npos && back.LoadDrawing(saved) > 0 && back.Str("HYPERLINKBASE") == "C:/base/", "the base is written into the drawing and read back");
}

// D8-AUTOCAD-PLOT-0050: "Dino 8 must offer an option to scale plotted lineweights in proportion to the plot scale of a layout, instead of plotting them at a fixed width."
// The option is off at the start: every line plots at its assigned width (a weight of 50 hundredths is 0.5 mm at any scale). On, the width is multiplied by the plot scale p:d, the paper length of one
// drawing unit, p/d: at 1:2 a 0.50 mm line plots 0.25 mm; at 2:1 1.00 mm; at 1:1 0.50 mm; at 1:10 a 0.25 mm line plots 0.025 mm; a weight of 0 stays 0. Off with 1:2: still 0.5 mm. FIT has no ratio, so
// the width is kept with the option on. A negative weight (ByLayer is -1) and a scale such as "abc", "0:1" or "1:0" are refused. Lower case and blanks in the scale are read ("1 : 2" as 1:2).
D8_EXTRA_TEST(Sq19PlotLineweightScaleOption) {
  LayoutPlotOptions o;
  double mm = -1;
  d8test::Check(!o.scale_lineweights && o.plot_scale == "1:1", "the option is off at the start, scale 1:1");
  o.plot_scale = "1:2";
  d8test::Check(PlottedLineWidthMm(o, 50, mm) && Near(mm, 0.5), "off at 1:2: 0.5 mm");
  o.scale_lineweights = true;
  d8test::Check(PlottedLineWidthMm(o, 50, mm) && Near(mm, 0.25), "on at 1:2: 0.25 mm");
  o.plot_scale = "2:1";
  d8test::Check(PlottedLineWidthMm(o, 50, mm) && Near(mm, 1.0), "on at 2:1: 1.00 mm");
  o.plot_scale = "1:1";
  d8test::Check(PlottedLineWidthMm(o, 50, mm) && Near(mm, 0.5), "on at 1:1: 0.50 mm");
  o.plot_scale = "1:10";
  d8test::Check(PlottedLineWidthMm(o, 25, mm) && Near(mm, 0.025), "on at 1:10: 0.25 mm gives 0.025 mm");
  d8test::Check(PlottedLineWidthMm(o, 0, mm) && Near(mm, 0), "a weight of 0 stays 0");
  o.scale_lineweights = false;
  d8test::Check(PlottedLineWidthMm(o, 25, mm) && Near(mm, 0.25), "off at 1:10: 0.25 mm");
  o.scale_lineweights = true;
  o.plot_scale = "fit";
  d8test::Check(PlottedLineWidthMm(o, 50, mm) && Near(mm, 0.5), "FIT: the width is kept");
  o.plot_scale = "1 : 2";
  d8test::Check(PlottedLineWidthMm(o, 50, mm) && Near(mm, 0.25), "\"1 : 2\" is read as 1:2");
  o.plot_scale = "1:2";
  d8test::Check(!PlottedLineWidthMm(o, -1, mm), "a negative weight is refused");
  for (const char* bad : {"abc", "0:1", "1:0", ""}) {
    o.plot_scale = bad;
    d8test::Check(!PlottedLineWidthMm(o, 50, mm), (std::string("scale \"") + bad + "\" is refused").c_str());
  }
}

}  // namespace
