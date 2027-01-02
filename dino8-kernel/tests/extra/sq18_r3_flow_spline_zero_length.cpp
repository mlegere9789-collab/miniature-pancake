// SQ18 r3 test repair: Spline Parameter of a spline whose total length is zero. Length and Factor are distances along the spline; with all points at one place every
// distance is 0, and Factor = Length / total has no meaning (0 / 0), so the node gives Factor 0 (not 1, not NaN) together with Length 0 and the point's index, and no warning
// (the index is inside the spline).
//
// Oracle: an arc of 5 points on a circle of radius 0 has all five points at the origin (cos and sin times 0): zero length by construction.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>

#include "sq6_splits_flow.h"

using namespace sq6s;

D8_EXTRA_TEST(Sq18R3FlowSplineParameterOfAZeroLengthSpline) {
  Graph g;
  Node* arc = g.Add("Arc (Blender)", -300, 0);
  Type(arc, 0, I(5));
  Type(arc, 1, N(0));
  Node* sp = g.Add("Spline Parameter", 0, 0);
  Type(sp, 1, I(3));
  Link(g, arc, 0, sp, 0);
  Solve(g);
  Chk(Num(*sp, 0) == 0.0 && Num(*sp, 1) == 0.0 && Num(*sp, 2) == 3.0 && sp->warning.empty() && sp->error.empty(),
      "zero-length spline, point 3: Factor 0, Length 0, Index 3, no warning and no error");
  Type(sp, 1, I(0));
  Solve(g);
  Chk(Num(*sp, 0) == 0.0 && Num(*sp, 1) == 0.0 && Num(*sp, 2) == 0.0, "zero-length spline, point 0: Factor 0, Length 0, Index 0");
  // a spline of real length still divides: the same arc at radius 2 with 3 points over a sweep of pi is half a circle of radius 2 as a chord polygon
  Node* arc2 = g.Add("Arc (Blender)", -300, 200);
  Type(arc2, 0, I(3));
  Type(arc2, 1, N(2));
  Type(arc2, 3, N(3.14159265358979323846));
  Node* sp2 = g.Add("Spline Parameter", 0, 200);
  Type(sp2, 1, I(2));
  Link(g, arc2, 0, sp2, 0);
  Solve(g);
  // points (2,0), (0,2), (-2,0): chords 2 sqrt 2 each, total 4 sqrt 2; the last point is at Length 4 sqrt 2 and Factor 1
  Chk(Near(Num(*sp2, 1), 4.0 * std::sqrt(2.0), 1e-9) && Near(Num(*sp2, 0), 1.0, 1e-12), "a spline of positive length: the last point of the 3-point half circle is at Factor 1 and Length 4 sqrt 2");
  // Point Index left at its default: the first point (Index 0, Length 0, Factor 0) of a spline of real length (the 3-point half circle of radius 2 again).
  Node* sp3 = g.Add("Spline Parameter", 0, 400);
  Link(g, arc2, 0, sp3, 0);
  Solve(g);
  Chk(Num(*sp3, 0) == 0.0 && Num(*sp3, 1) == 0.0 && Num(*sp3, 2) == 0.0 && sp3->warning.empty(), "Point Index at its default gives the first point: Factor 0, Length 0, Index 0, no warning");
  // A spline shorter than one unit still divides: radius 0.1, 3 points over pi: chords 0.1 sqrt 2 each, total 0.2 sqrt 2 = 0.28284; the last point is at Length 0.28284, Factor 1.
  Node* arc4 = g.Add("Arc (Blender)", -300, 600);
  Type(arc4, 0, I(3));
  Type(arc4, 1, N(0.1));
  Type(arc4, 3, N(3.14159265358979323846));
  Node* sp4 = g.Add("Spline Parameter", 0, 600);
  Type(sp4, 1, I(2));
  Link(g, arc4, 0, sp4, 0);
  Solve(g);
  Chk(Near(Num(*sp4, 1), 0.2 * std::sqrt(2.0), 1e-9) && Near(Num(*sp4, 0), 1.0, 1e-12), "a spline of length 0.28 (below one unit): the last point is at Factor 1, Length 0.2 sqrt 2");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
