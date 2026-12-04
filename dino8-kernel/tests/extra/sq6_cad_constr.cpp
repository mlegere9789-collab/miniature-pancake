// SQ6 cad squad: geometric constraints between 2D objects (kernel header cad2d_constr.h). Every expected point is worked out in the comment above the test (directions of lines, signed distances to a circle, the
// line of centres, mirror images), and the constraint is then also verified by its own defining relation (dot product zero, distance equal to the radius).
#include <cmath>

#include "dino8/kernel/cad2d_constr.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
using c2::CCircle;
using c2::CLine;
using c2::P2;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(P2 p, double x, double y, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol); }
double Dot(P2 a, P2 b) { return a.x * b.x + a.y * b.y; }
double LenOf(const CLine& l) { return std::hypot(l.b.x - l.a.x, l.b.y - l.a.y); }

// D8-AUTOCAD-CONSTR-0043: "apply geometric constraints (horizontal, vertical, perpendicular, parallel, tangent, smooth, coincident, concentric, collinear, symmetric, equal, fix) between objects or valid points on them,
// where selection order and pick point determine how the objects are repositioned." (Narrowed to the eleven constraints other than smooth.)
// The first object stays and the second moves; the picked (fixed) end of a line stays; a fixed object never moves.
// Vertical in the world UCS for (2,3)-(6,5) with the first end fixed: length sqrt20 = 4.47214, so the end goes to (2,7.47214); horizontal with the second end fixed: the first end goes to (6 - 4.47214, 5). In a UCS turned
// 30 degrees the vertical direction is (-0.5,0.86603): the line (0,0)-(10,0) turns the short way, to (5,-8.66025), which is square to the UCS X. Points (1,1) and (5,7): horizontal gives (5,1), vertical (1,7); in the turned UCS
// the second point moves along the UCS Y until the pair runs along the UCS X.
// Perpendicular to (0,0)-(10,0) for (3,1)-(7,5), length 5.65685: with (3,1) fixed the other end goes straight up to (3,6.65685); with (7,5) fixed the picked end swings down to (7,-0.65685). Parallel to (0,0)-(10,5) (unit (0.89443,0.44721))
// for (0,10)-(0,14) with the first end fixed: (3.57771,11.78885); the reversed line (0,14)-(0,10) keeps its sense: (-3.57771,12.21115). Collinear with the X axis for (2,3)-(6,5) (midpoint (4,4), length 4.47214): (1.76393,0)-(6.23607,0).
// Equal: (0,0)-(3,4) made as long as a line of 10 becomes (0,0)-(6,8), with the other end fixed (3,4)-(-3,-4); circles take the radius. Concentric: the centre goes to (4,5). Coincident: (0,0) goes to (3,4); (4,7) onto the line y = 2
// goes to (4,2); (6,8) onto the circle of radius 5 about the origin goes to (3,4). Tangent: the line y = 5 to the circle (0,0), 3 becomes y = 3, the line y = -6 becomes y = -3, a line through the centre moves to the upper side y = 3; the
// slanted line x + y = 10 for radius 5 becomes x + y = 5 sqrt2; a circle (10,0), 2 against (0,0), 3 goes to centre (5,0) outside or (1,0) inside; equal radii inside and equal centres are refused. Symmetric about the Y axis: (3,2) gives
// (-3,2); about y = x: (3,0) gives (0,3); a circle (2,1), 1.5 gives (-2,1), 1.5. Fix: a fixed (0,0)-(10,0) stays while the free line (3,1)-(7,5) turns to (3,1)-(8.65685,1); with both fixed and not parallel nothing is accepted, with both
// fixed and parallel it is accepted unchanged. Picking in the other order lets the other line move.
D8_EXTRA_TEST(Sq6CadGeometricConstraints) {
  const c2::Ucs2 w, t30{{0, 0}, 30.0};
  CLine l{{2, 3}, {6, 5}};
  d8test::Check(c2::Vertical(l, w, 0) && NearP(l.a, 2, 3) && NearP(l.b, 2, 3 + std::sqrt(20.0)), "vertical: the line (2,3)-(6,5) with the first end fixed becomes (2,3)-(2,7.47214)");
  l = {{2, 3}, {6, 5}};
  d8test::Check(c2::Horizontal(l, w, 1) && NearP(l.b, 6, 5) && NearP(l.a, 6 - std::sqrt(20.0), 5), "horizontal: with the second end fixed the first end goes to (1.52786,5)");
  l = {{0, 0}, {10, 0}};
  d8test::Check(c2::Vertical(l, t30, 0) && NearP(l.b, 5, -10 * std::sqrt(3.0) / 2) && Near(Dot({l.b.x - l.a.x, l.b.y - l.a.y}, c2::UcsX(t30)), 0) && Near(LenOf(l), 10), "vertical in a UCS turned 30 degrees: the line turns the short way to (5,-8.66025) and is square to the UCS X");
  P2 s{5, 7};
  c2::HorizontalPoints({1, 1}, s, w);
  P2 s2{5, 7};
  c2::VerticalPoints({1, 1}, s2, w);
  P2 s3{5, 7};
  c2::HorizontalPoints({1, 1}, s3, t30);
  d8test::Check(NearP(s, 5, 1) && NearP(s2, 1, 7) && Near(Dot({s3.x - 1, s3.y - 1}, c2::UcsY(t30)), 0) && Near(Dot({s3.x - 1, s3.y - 1}, c2::UcsX(t30)), Dot({4, 6}, c2::UcsX(t30))) && !Near(s3.y, 1, 1e-3),
                "horizontal and vertical points: (5,1) and (1,7); in the turned UCS the pair runs along the UCS X, not the world X");

  const CLine base{{0, 0}, {10, 0}};
  CLine m{{3, 1}, {7, 5}};
  const double len = std::sqrt(32.0);
  d8test::Check(c2::Perpendicular(base, m, 0) && NearP(m.a, 3, 1) && NearP(m.b, 3, 1 + len) && Near(Dot({m.b.x - m.a.x, m.b.y - m.a.y}, {10, 0}), 0) && Near(LenOf(m), len), "perpendicular: with (3,1) fixed the line stands up to (3,6.65685)");
  m = {{3, 1}, {7, 5}};
  d8test::Check(c2::Perpendicular(base, m, 1) && NearP(m.b, 7, 5) && NearP(m.a, 7, 5 - len), "perpendicular: with (7,5) fixed the picked end swings down to (7,-0.65685)");
  const CLine slope{{0, 0}, {10, 5}};
  const double ux = 10 / std::sqrt(125.0), uy = 5 / std::sqrt(125.0);
  CLine p1{{0, 10}, {0, 14}};
  d8test::Check(c2::Parallel(slope, p1, 0) && NearP(p1.a, 0, 10) && NearP(p1.b, 4 * ux, 10 + 4 * uy), "parallel: (0,10)-(0,14) turns to (0,10)-(3.57771,11.78885)");
  CLine p2{{0, 14}, {0, 10}};
  d8test::Check(c2::Parallel(slope, p2, 0) && NearP(p2.b, -4 * ux, 14 - 4 * uy), "parallel: a line pointing the other way keeps its sense (-3.57771,12.21115)");
  CLine col{{2, 3}, {6, 5}};
  const double h = std::sqrt(20.0) / 2;
  d8test::Check(c2::Collinear(base, col) && NearP(col.a, 4 - h, 0) && NearP(col.b, 4 + h, 0) && NearP(base.a, 0, 0) && NearP(base.b, 10, 0), "collinear: (2,3)-(6,5) lies on the X axis as (1.76393,0)-(6.23607,0), the reference unchanged");

  CLine e{{0, 0}, {3, 4}};
  d8test::Check(c2::EqualLength(base, e, 0) && NearP(e.b, 6, 8), "equal: (0,0)-(3,4) made as long as a line of 10 becomes (0,0)-(6,8)");
  e = {{0, 0}, {3, 4}};
  d8test::Check(c2::EqualLength(base, e, 1) && NearP(e.b, 3, 4) && NearP(e.a, -3, -4), "equal: with the other end fixed the line becomes (-3,-4)-(3,4)");
  CCircle c25{{0, 0}, 2.5}, cm{{1, 1}, 1};
  d8test::Check(c2::EqualRadius(c25, cm) && Near(cm.r, 2.5) && NearP(cm.c, 1, 1) && !c2::EqualRadius(CCircle{{0, 0}, 0}, cm), "equal: a circle takes the radius 2.5 and keeps its centre");
  CCircle con{{0, 0}, 3};
  c2::Concentric(CCircle{{4, 5}, 1}, con);
  d8test::Check(NearP(con.c, 4, 5) && Near(con.r, 3), "concentric: the centre goes to (4,5), the radius stays");
  P2 pt{0, 0};
  c2::CoincidentPoints({3, 4}, pt);
  P2 on_line{4, 7}, on_circle{6, 8};
  const bool l_ok = c2::CoincidentOnLine(CLine{{0, 2}, {10, 2}}, on_line);
  const bool c_ok = c2::CoincidentOnCircle(CCircle{{0, 0}, 5}, on_circle);
  P2 centre{0, 0};
  d8test::Check(NearP(pt, 3, 4) && l_ok && NearP(on_line, 4, 2) && c_ok && NearP(on_circle, 3, 4) && !c2::CoincidentOnCircle(CCircle{{0, 0}, 5}, centre) && !c2::CoincidentOnLine(CLine{{1, 1}, {1, 1}}, centre),
                "coincident: a point onto a point, onto the line y = 2 (4,2) and onto the circle (3,4); the circle's centre and a zero-length line are refused");

  const CCircle ref{{0, 0}, 3};
  CLine up{{-5, 5}, {5, 5}}, down{{-5, -6}, {5, -6}}, through{{-5, 0}, {5, 0}};
  d8test::Check(c2::TangentLine(ref, up) && NearP(up.a, -5, 3) && NearP(up.b, 5, 3) && c2::TangentLine(ref, down) && NearP(down.a, -5, -3) && c2::TangentLine(ref, through) && NearP(through.a, -5, 3), "tangent: the lines y = 5, y = -6 and y = 0 become y = 3, y = -3 and y = 3 for the circle of radius 3");
  CLine slanted{{0, 10}, {10, 0}};
  d8test::Check(c2::TangentLine(CCircle{{0, 0}, 5}, slanted) && Near(slanted.a.x + slanted.a.y, 5 * std::sqrt(2.0)) && Near(slanted.b.x + slanted.b.y, 5 * std::sqrt(2.0)) && NearP(slanted.a, 5 * std::sqrt(2.0) / 2 - 5, 5 * std::sqrt(2.0) / 2 + 5, 1e-9),
                "tangent: the slanted line x + y = 10 for radius 5 becomes x + y = 5 sqrt2, still parallel");
  CCircle ext{{10, 0}, 2}, inn{{10, 0}, 2}, same_centre{{0, 0}, 1};
  d8test::Check(c2::TangentCircle(ref, ext, false) && NearP(ext.c, 5, 0) && c2::TangentCircle(ref, inn, true) && NearP(inn.c, 1, 0) && !c2::TangentCircle(CCircle{{0, 0}, 2}, inn, true) && !c2::TangentCircle(ref, same_centre, false),
                "tangent: a circle (10,0), 2 goes to (5,0) outside or (1,0) inside circle (0,0), 3; equal radii inside and equal centres are refused");

  P2 img;
  const CLine yaxis{{0, -5}, {0, 5}}, diag{{0, 0}, {1, 1}};
  P2 sym1{0, 0}, sym2{0, 0};
  CCircle symc{{9, 9}, 1};
  d8test::Check(c2::SymmetricPoints(yaxis, {3, 2}, sym1) && NearP(sym1, -3, 2) && c2::SymmetricPoints(diag, {3, 0}, sym2) && NearP(sym2, 0, 3) && c2::SymmetricCircles(yaxis, CCircle{{2, 1}, 1.5}, symc) && NearP(symc.c, -2, 1) && Near(symc.r, 1.5) && !c2::MirrorPoint(CLine{{1, 1}, {1, 1}}, {0, 0}, img),
                "symmetric: (3,2) about the Y axis is (-3,2), (3,0) about y = x is (0,3), a circle (2,1), 1.5 gives (-2,1), 1.5; a zero-length axis is refused");

  // Selection order and fixed objects.
  auto par = [](const CLine& r, CLine& mv) { return c2::Parallel(r, mv, 0); };
  auto holds = [](const CLine& a, const CLine& b) { return std::fabs((a.b.x - a.a.x) * (b.b.y - b.a.y) - (a.b.y - a.a.y) * (b.b.x - b.a.x)) < 1e-9; };
  c2::Fixed<CLine> A{{{0, 0}, {10, 0}}, false}, B{{{3, 1}, {7, 5}}, false};
  c2::Fix(A);
  d8test::Check(A.fixed && !B.fixed && c2::ApplyWithFix<CLine>(B, A, par, holds) && NearP(A.v.a, 0, 0) && NearP(A.v.b, 10, 0) && NearP(B.v.b, 3 + len, 1), "fix: the fixed line stays even when picked second; the free line turns to (3,1)-(8.65685,1)");
  c2::Fixed<CLine> A2{{{0, 0}, {10, 0}}, false}, B2{{{3, 1}, {7, 5}}, false}, A3 = A2, B3 = B2;
  d8test::Check(c2::ApplyWithFix<CLine>(A2, B2, par, holds) && NearP(A2.v.b, 10, 0) && NearP(B2.v.b, 3 + len, 1) && c2::ApplyWithFix<CLine>(B3, A3, par, holds) && NearP(B3.v.b, 7, 5) && NearP(A3.v.b, 10 / std::sqrt(2.0), 10 / std::sqrt(2.0)),
                "selection order: the first picked line stays, the second turns; picked the other way round the other line turns");
  c2::Fixed<CLine> F1{{{0, 0}, {10, 0}}, true}, F2{{{3, 1}, {7, 5}}, true}, F3{{{3, 1}, {13, 1}}, true};
  d8test::Check(!c2::ApplyWithFix<CLine>(F1, F2, par, holds) && NearP(F2.v.b, 7, 5) && c2::ApplyWithFix<CLine>(F1, F3, par, holds) && NearP(F3.v.b, 13, 1), "fix: two fixed lines that are not parallel are refused unchanged; two fixed parallel lines are accepted unchanged");
  CLine zero{{1, 1}, {1, 1}};
  d8test::Check(!c2::Parallel(zero, m, 0) && !c2::Perpendicular(zero, m, 0) && !c2::Horizontal(zero, w, 0) && !c2::Horizontal(m, w, 2) && !c2::Collinear(base, zero) && !c2::EqualLength(zero, m, 0), "refused: a zero-length reference or moving line and an end other than 0 or 1");
}

}  // namespace
