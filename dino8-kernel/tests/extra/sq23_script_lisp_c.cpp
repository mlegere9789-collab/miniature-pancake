// SQ23 script squad, batch C: the curve functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary) that work on any curve a host
// can evaluate: vlax-curve-getSecondDeriv, vlax-curve-getArea and vlax-curve-isPlanar. One test per Parity Register row. The host is a set of analytic curves whose
// derivatives, enclosed areas and planes are known in closed form; the expected values are those closed forms, never a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cmath>
#include <cstdio>

namespace {

using namespace sq12;

constexpr double kPi = 3.14159265358979323846;

// Entities of the analytic host (the parameter t and the domain of each):
//  1 line from (1,2,3) to (5,-2,9), P = A + (B - A) t / 10, t in [0, 10]; open
//  2 circle radius 2 about (1,1,0), P = (1 + 2 cos t, 1 + 2 sin t, 0), t in [0, 2 pi]; closed
//  3 helix P = (cos t, sin t, t / 2), t in [-pi, 3 pi]; open
//  4 twisted cubic P = (t, t^2, t^3), t in [-2, 3]; open
//  5 not a curve
//  6 ellipse a = 3, b = 2 in a tilted plane: P = (10 + 3 cos t, 20 + 1.2 sin t, 30 + 1.6 sin t), t in [0, 2 pi]; closed
//  7 square with side 2: (0,0) (2,0) (2,2) (0,2) back to (0,0), t in [0, 4], one side per unit; closed
//  8 planar parabola P = (t, t^2, 0), t in [-1, 2]; open
//  9 closed saddle P = (cos t, sin t, 0.3 sin 2t), t in [0, 2 pi]; closed, not planar
// 10 half circle of radius 1, P = (cos t, sin t, 0), t in [0, pi]; open
// 11 circle of radius 1.5 in the plane y = 3, P = (1.5 cos t, 3, 1.5 sin t); closed
// 12 clockwise circle of radius 1 at a far place, P = (100 + cos t, 200 - sin t, 300); closed
// 13 nearly planar P = (cos t, sin t, 1e-7 sin 2t), t in [0, 2 pi]; closed
// 14 one point (1,2,3), t in [0, 1]; open
// 16 P = (cos t, sin t, 1e-8 sin 2t), t in [0, 2 pi]: 5e-9 of its size (2) out of its plane; closed
// 17 P = (cos t, sin t, 1e-10 sin 2t): 5e-11 of its size out of its plane; closed
// 18 circle of radius 1 in the plane x = 5, P = (5, cos t, sin t); closed
// 19 circle of radius 1 in the plane through (3,-2,7) with normal (-2,1,2)/3, P = C + cos t U + sin t V, U = (2,2,1)/3, V = (-1,2,-2)/3; closed
// 20 P = (1e-3 cos t, 1e-3 sin t, 1e-10 sin 2t): 5e-8 of its size (2e-3) out of its plane; closed
// 15 a small nearly planar closed curve P = (1e-3 cos t, 1e-3 sin t, 1e-7 sin 2t), t in [0, 2 pi]: it leaves its plane by 1e-4 of its own size; closed
struct Host {
  std::vector<std::string> ops;
  bool fail_pointat = false;
  std::string Op(long long id, const std::string& op, const std::vector<double>& in, std::vector<double>& out) {
    out.clear();
    ops.push_back(op);
    if (id < 1 || id > 20 || id == 5) return "the entity is not a curve";
    double t0 = 0, t1 = 2 * kPi;
    bool closed = true;
    switch (id) {
      case 1: t1 = 10; closed = false; break;
      case 3: t0 = -kPi; t1 = 3 * kPi; closed = false; break;
      case 4: t0 = -2; t1 = 3; closed = false; break;
      case 7: t1 = 4; break;
      case 8: t0 = -1; t1 = 2; closed = false; break;
      case 10: t1 = kPi; closed = false; break;
      case 14: t1 = 1; closed = false; break;
      default: break;
    }
    if (op == "startparam") { out = {t0}; return ""; }
    if (op == "endparam") { out = {t1}; return ""; }
    if (op == "isclosed") { out = {closed ? 1.0 : 0.0}; return ""; }
    if (op != "pointat") return "unsupported";
    if (fail_pointat) return "refused";
    if (in.size() != 1 || in[0] < t0 || in[0] > t1) return "the parameter is outside the curve's domain";
    const double t = in[0];
    switch (id) {
      case 1: out = {1 + 4 * t / 10, 2 - 4 * t / 10, 3 + 6 * t / 10}; break;
      case 2: out = {1 + 2 * std::cos(t), 1 + 2 * std::sin(t), 0}; break;
      case 3: out = {std::cos(t), std::sin(t), t / 2}; break;
      case 4: out = {t, t * t, t * t * t}; break;
      case 6: out = {10 + 3 * std::cos(t), 20 + 1.2 * std::sin(t), 30 + 1.6 * std::sin(t)}; break;
      case 7: {
        const int side = std::min(3, static_cast<int>(std::floor(t)));
        const double u = 2 * (t - side);
        if (side == 0) out = {u, 0, 0};
        else if (side == 1) out = {2, u, 0};
        else if (side == 2) out = {2 - u, 2, 0};
        else out = {0, 2 - u, 0};
        break;
      }
      case 8: out = {t, t * t, 0}; break;
      case 9: out = {std::cos(t), std::sin(t), 0.3 * std::sin(2 * t)}; break;
      case 10: out = {std::cos(t), std::sin(t), 0}; break;
      case 11: out = {1.5 * std::cos(t), 3, 1.5 * std::sin(t)}; break;
      case 12: out = {100 + std::cos(t), 200 - std::sin(t), 300}; break;
      case 13: out = {std::cos(t), std::sin(t), 1e-7 * std::sin(2 * t)}; break;
      case 14: out = {1, 2, 3}; break;
      case 15: out = {1e-3 * std::cos(t), 1e-3 * std::sin(t), 1e-7 * std::sin(2 * t)}; break;
      case 16: out = {std::cos(t), std::sin(t), 1e-8 * std::sin(2 * t)}; break;
      case 17: out = {std::cos(t), std::sin(t), 1e-10 * std::sin(2 * t)}; break;
      case 18: out = {5, std::cos(t), std::sin(t)}; break;
      case 19: out = {3 + (2 * std::cos(t) - std::sin(t)) / 3, -2 + (2 * std::cos(t) + 2 * std::sin(t)) / 3, 7 + (std::cos(t) - 2 * std::sin(t)) / 3}; break;
      case 20: out = {1e-3 * std::cos(t), 1e-3 * std::sin(t), 1e-10 * std::sin(2 * t)}; break;
      default: break;
    }
    return "";
  }
  void Attach(Interp& in) {
    in.host.curve_op = [this](long long id, const std::string& op, const std::vector<double>& i, std::vector<double>& o) { return Op(id, op, i, o); };
  }
};

std::string G(double t) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", t);
  return b;
}

// D8-AUTOCAD-LISP-0415: "(vlax-curve-getSecondDeriv curve-obj param) returning the WCS second-derivative vector of the curve at a parameter, or nil."
// Clauses: a list of three reals, the second derivative of the position with respect to the curve's own parameter: zero along a line; (-2 cos t, -2 sin t, 0) on the
// circle (so the magnitude is 2, not zero); (-cos t, -sin t, 0) on the helix whose domain starts below zero; (0, 2, 6 t) on the twisted cubic; (-3 cos t, -1.2 sin t,
// -1.6 sin t) on the tilted ellipse; right in the interior, at the start and at the end parameters and within two steps of both ends; a parameter outside the
// domain gives nil, an entity that is not a curve gives nil, a host that cannot give points gives nil; an integer parameter is a number; an argument that is not
// an entity, a parameter that is not a number, and a wrong argument count are refused.
// Oracle: calculus. Each expected vector is d2/dt2 of the parametrisation written above, evaluated in the test, tolerance 1e-6.
D8_EXTRA_TEST(Sq23ScriptLisp0415GetSecondDeriv) {
  Interp in;
  Host host;
  host.Attach(in);
  const char* row = "LISP-0415 vlax-curve-getSecondDeriv";
  const double tol = 1e-6;
  auto at = [&](int id, double t) { return "(vlax-curve-getSecondDeriv " + std::to_string(id) + " " + G(t) + ")"; };
  for (double t : {0.0, 1e-4, 0.02, 2.5, 5.0, 9.98, 9.9999, 10.0}) ExpectPoint(in, row, at(1, t), {0, 0, 0}, tol, true);
  for (double t : {0.0, 1e-4, 0.01, 0.5, kPi / 2, kPi, 4.0, 6.27, 2 * kPi - 1e-4, 2 * kPi})
    ExpectPoint(in, row, at(2, t), {-2 * std::cos(t), -2 * std::sin(t), 0}, tol, true);
  for (double t : {-kPi, -kPi + 0.01, -1.0, 0.0, 2.0, 3 * kPi - 0.02, 3 * kPi})
    ExpectPoint(in, row, at(3, t), {-std::cos(t), -std::sin(t), 0}, tol, true);
  for (double t : {-2.0, -1.999, -1.0, 0.0, 1.5, 2.995, 3.0}) ExpectPoint(in, row, at(4, t), {0, 2, 6 * t}, tol, true);
  for (double t : {0.0, 0.7, 3.0, 5.5, 2 * kPi}) ExpectPoint(in, row, at(6, t), {-3 * std::cos(t), -1.2 * std::sin(t), -1.6 * std::sin(t)}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getSecondDeriv 4 1)", {0, 2, 6}, tol, true);     // an integer parameter
  ExpectPoint(in, row, "(vlax-curve-getSecondDeriv 4 -2)", {0, 2, -12}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getSecondDeriv 4 3)", {0, 2, 18}, tol, true);
  // outside the domain, not a curve
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 1 -0.001)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 1 10.001)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 2 -1.0)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 2 6.2832)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 3 -3.2)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 4 3.001)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 4 -2.001)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 5 0.0)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 99 1.0)");
  host.fail_pointat = true;
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 1 5.0)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 1 0.0)");
  ExpectNil(in, row, "(vlax-curve-getSecondDeriv 1 10.0)");
  host.fail_pointat = false;
  ExpectT(in, row, "(= (length (vlax-curve-getSecondDeriv 4 1.0)) 3)");
  ExpectT(in, row, "(= (type (car (vlax-curve-getSecondDeriv 4 1.0))) 'REAL)");
  ExpectError(in, row, "(vlax-curve-getSecondDeriv \"e\" 1.0)");
  ExpectError(in, row, "(vlax-curve-getSecondDeriv nil 1.0)");
  ExpectError(in, row, "(vlax-curve-getSecondDeriv 1 \"1\")");
  ExpectError(in, row, "(vlax-curve-getSecondDeriv 1 nil)");
  ExpectError(in, row, "(vlax-curve-getSecondDeriv 1)");
  ExpectError(in, row, "(vlax-curve-getSecondDeriv)");
  ExpectError(in, row, "(vlax-curve-getSecondDeriv 1 1.0 2.0)");
  Interp bare;
  ExpectError(bare, row, "(vlax-curve-getSecondDeriv 1 1.0)");
}

// D8-AUTOCAD-LISP-0403: "(vlax-curve-getArea curve-obj) returning the real area enclosed by a curve object or nil on failure."
// Clauses: the area of a closed planar curve as a real: circle of radius 2 gives 4 pi, the tilted ellipse 3 x 2 gives 6 pi (the area is measured in the plane of
// the curve, not projected on the XY plane), the square of side 2 gives 4, the circle of radius 1.5 in a vertical plane gives 2.25 pi, a curve far from the origin
// (clockwise) gives its positive area pi, the orientation does not matter; an open curve (a line, a helix, a half circle, a parabola) gives nil, a closed curve that is not
// planar (the saddle, and a tiny curve that leaves its plane by 1e-4 of its own size) gives nil, an entity that is not a curve gives nil, a host that cannot give points gives nil; an argument that is not an entity and a wrong
// argument count are refused.
// Oracle: the area formulas pi r^2, pi a b and a x b of plane geometry, evaluated in the test; relative tolerance 1e-6 for the sampled curved shapes, 1e-9 for the
// square whose corners are sample points.
D8_EXTRA_TEST(Sq23ScriptLisp0403GetArea) {
  Interp in;
  Host host;
  host.Attach(in);
  const char* row = "LISP-0403 vlax-curve-getArea";
  ExpectReal(in, row, "(vlax-curve-getArea 2)", 4 * kPi, 4 * kPi * 1e-6);
  ExpectReal(in, row, "(vlax-curve-getArea 6)", 6 * kPi, 6 * kPi * 1e-6);
  ExpectReal(in, row, "(vlax-curve-getArea 7)", 4.0, 1e-9);
  ExpectReal(in, row, "(vlax-curve-getArea 11)", 2.25 * kPi, 2.25 * kPi * 1e-6);
  ExpectReal(in, row, "(vlax-curve-getArea 12)", kPi, kPi * 1e-6);
  ExpectNil(in, row, "(vlax-curve-getArea 1)");
  ExpectNil(in, row, "(vlax-curve-getArea 3)");
  ExpectNil(in, row, "(vlax-curve-getArea 4)");
  ExpectNil(in, row, "(vlax-curve-getArea 8)");
  ExpectNil(in, row, "(vlax-curve-getArea 10)");
  ExpectNil(in, row, "(vlax-curve-getArea 14)");
  ExpectNil(in, row, "(vlax-curve-getArea 9)");
  ExpectNil(in, row, "(vlax-curve-getArea 15)");   // a small closed curve that leaves its plane by 1e-4 of its size encloses no area, whatever its size
  ExpectNil(in, row, "(vlax-curve-getArea 5)");
  ExpectNil(in, row, "(vlax-curve-getArea 99)");
  ExpectT(in, row, "(= (type (vlax-curve-getArea 2)) 'REAL)");
  host.fail_pointat = true;
  ExpectNil(in, row, "(vlax-curve-getArea 2)");
  host.fail_pointat = false;
  ExpectReal(in, row, "(vlax-curve-getArea 2)", 4 * kPi, 4 * kPi * 1e-6);
  ExpectError(in, row, "(vlax-curve-getArea \"c\")");
  ExpectError(in, row, "(vlax-curve-getArea nil)");
  ExpectError(in, row, "(vlax-curve-getArea)");
  ExpectError(in, row, "(vlax-curve-getArea 2 3)");
  Interp bare;
  ExpectError(bare, row, "(vlax-curve-getArea 2)");
}

// D8-AUTOCAD-LISP-0419: "(vlax-curve-isPlanar curve-obj) returning T when some plane contains the whole curve and nil otherwise."
// Clauses: T for a straight line (it lies in many planes) and for a single point; T for a circle, for the ellipse in a tilted plane, for the square, the half circle,
// the circle in the vertical plane, the far circle and the planar parabola, a circle in the plane x = 5 and a circle in a plane whose normal has three non-zero components, and
// a curve that leaves its plane by 5e-11 of its size (the curve is taken as planar within 1e-9 of its size); nil for the helix, the twisted cubic, the closed saddle, and
// for curves that leave their plane by 1e-7, 5e-9 or 5e-8 of their size (the last two are a unit curve and a curve of size 2e-3); the result is exactly T or nil; an entity that is not a curve gives nil; a host that cannot give points gives nil; an argument that is not an
// entity and a wrong argument count are refused.
// Oracle: geometry. A curve is planar when all its points satisfy one plane equation: the circle and ellipse by construction (the ellipse lies in the plane
// 0.8 (y - 20) - 0.6 (z - 30) = 0), the helix and the twisted cubic have non-zero torsion, the saddle has z = 0.3 sin 2t, which is not a function of the plane through
// the circle.
D8_EXTRA_TEST(Sq23ScriptLisp0419IsPlanar) {
  Interp in;
  Host host;
  host.Attach(in);
  const char* row = "LISP-0419 vlax-curve-isPlanar";
  for (int id : {1, 2, 6, 7, 8, 10, 11, 12, 14, 17, 18, 19}) ExpectT(in, row, "(vlax-curve-isPlanar " + std::to_string(id) + ")");
  for (int id : {3, 4, 9, 13, 15, 16, 20}) ExpectNil(in, row, "(vlax-curve-isPlanar " + std::to_string(id) + ")");
  ExpectNil(in, row, "(vlax-curve-isPlanar 5)");
  ExpectNil(in, row, "(vlax-curve-isPlanar 99)");
  ExpectT(in, row, "(eq (vlax-curve-isPlanar 2) T)");
  host.fail_pointat = true;
  ExpectNil(in, row, "(vlax-curve-isPlanar 2)");
  host.fail_pointat = false;
  ExpectT(in, row, "(vlax-curve-isPlanar 2)");
  ExpectError(in, row, "(vlax-curve-isPlanar \"c\")");
  ExpectError(in, row, "(vlax-curve-isPlanar nil)");
  ExpectError(in, row, "(vlax-curve-isPlanar)");
  ExpectError(in, row, "(vlax-curve-isPlanar 2 3)");
  Interp bare;
  ExpectError(bare, row, "(vlax-curve-isPlanar 2)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
