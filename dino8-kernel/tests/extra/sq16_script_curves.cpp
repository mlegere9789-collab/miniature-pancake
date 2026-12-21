// SQ16 script squad: the vlax-curve-* functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary), run against a
// test host whose curves are written here in closed form. One test per Parity Register row.
//
// The host curves (the oracle, separate from the interpreter):
//   entity 1, a line from (0,0,0) to (6,8,0): parameter t in [0,2], point (3t, 4t, 0); the length is 10, so the distance from the start is 5t;
//   entity 2, a circle with centre (20,20,0) and radius 3: parameter phi in [0, 2 pi], point (20 + 3 cos phi, 20 + 3 sin phi, 0), distance 3 phi, closed;
//   entity 3, not a curve (the host refuses every operation);
//   entity 5, a vertical line from (1,1,1) to (1,1,5): parameter t in [0,4], point (1,1,1+t), length 4, distance t (a point with a z that is not zero);
//   entity 4, a line from (1,2,0) to (3,6,0) whose parameter runs from 1 to 3: point (t, 2t, 0), length 2 sqrt 5, distance sqrt 5 (t - 1).
// Parameters and distances differ on all three (5t on the line, 3 phi on the circle, sqrt 5 (t - 1) on the shifted line, whose parameter does not start
// at zero), so a function that mixes the two up or assumes a start parameter of zero is caught.
// The statements of these rows end "or nil". Today the runtime answers a refusal of the host (not a curve, parameter or distance out of range) with an
// error, which the older app section LSP4_curve_neg pins; the test pins that and the open row D8-AUTOCAD-SPLIT-8602 holds the nil answer. A point
// that is not on the curve (getParamAtPoint, getDistAtPoint) is nil, as the statements say.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cmath>

namespace {

using namespace sq12;

constexpr double kPi = 3.14159265358979323846;

struct CurveHost {
  // The operations of LispHost::curve_op: startparam, endparam, pointat t, paramatpoint pt (param and distance from the curve), distatparam t,
  // pointatdist d, paramatdist d, closestpoint pt, isclosed. "" when done, else why not.
  static std::string Op(long long id, const std::string& op, const std::vector<double>& in, std::vector<double>& out) {
    out.clear();
    if (id != 1 && id != 2 && id != 4 && id != 5) return "not a curve";
    const bool line = id != 2;
    const double k5 = std::sqrt(5.0);
    const double t0 = id == 4 ? 1.0 : 0.0, t1 = id == 1 ? 2.0 : id == 4 ? 3.0 : id == 5 ? 4.0 : 2.0 * kPi;
    const double len = id == 1 ? 10.0 : id == 4 ? 2 * k5 : id == 5 ? 4.0 : 6.0 * kPi;
    auto at = [&](double t) -> std::vector<double> {
      if (id == 1) return {3 * t, 4 * t, 0};
      if (id == 4) return {t, 2 * t, 0};
      if (id == 5) return {1, 1, 1 + t};
      return {20 + 3 * std::cos(t), 20 + 3 * std::sin(t), 0};
    };
    auto dist = [&](double t) { return id == 1 ? 5 * t : id == 4 ? k5 * (t - 1) : id == 5 ? t : 3 * t; };
    auto param_of_dist = [&](double d) { return id == 1 ? d / 5.0 : id == 4 ? 1 + d / k5 : id == 5 ? d : d / 3.0; };
    auto param_at_point = [&](const std::vector<double>& p) {   // the parameter of the nearest point of the curve
      if (id == 1) return std::min(2.0, std::max(0.0, (3 * p[0] + 4 * p[1]) / 25.0));
      if (id == 4) return std::min(3.0, std::max(1.0, (p[0] + 2 * p[1]) / 5.0));
      if (id == 5) return std::min(4.0, std::max(0.0, p[2] - 1));
      double phi = std::atan2(p[1] - 20, p[0] - 20);
      if (phi < 0) phi += 2 * kPi;
      return phi;
    };
    if (op == "startparam") { out = {t0}; return ""; }
    if (op == "endparam") { out = {t1}; return ""; }
    if (op == "isclosed") { out = {line ? 0.0 : 1.0}; return ""; }
    if (in.empty()) return "no value";
    if (op == "pointat") {
      if (in[0] < t0 - 1e-12 || in[0] > t1 + 1e-12) return "parameter out of range";
      out = at(in[0]);
      return "";
    }
    if (op == "distatparam") {
      if (in[0] < t0 - 1e-12 || in[0] > t1 + 1e-12) return "parameter out of range";
      out = {dist(in[0])};
      return "";
    }
    if (op == "pointatdist" || op == "paramatdist") {
      if (in[0] < -1e-12 || in[0] > len + 1e-12) return "distance out of range";
      const double t = param_of_dist(in[0]);
      if (op == "paramatdist") out = {t}; else out = at(t);
      return "";
    }
    if (in.size() < 3) return "no point";
    const double t = param_at_point(in);
    const std::vector<double> q = at(t);
    if (op == "closestpoint") { out = q; return ""; }
    if (op == "paramatpoint") {
      out = {t, std::sqrt((in[0] - q[0]) * (in[0] - q[0]) + (in[1] - q[1]) * (in[1] - q[1]) + (in[2] - q[2]) * (in[2] - q[2]))};
      return "";
    }
    return "unknown operation";
  }
  void Attach(Interp& in) { in.host.curve_op = &CurveHost::Op; }
};

// A rig: the interpreter with the host and the names ln (line), ci (circle) and bad (not a curve).
struct Rig {
  Interp in;
  CurveHost host;
  Rig() {
    host.Attach(in);
    Run(in, "(setq ln 1 ci 2 bad 3 l2 4 up 5)");
  }
};

constexpr double kTol = 1e-12;

// A point value: a list of three reals within tol of want.
void ExpectP3(Interp& in, const char* row, const std::string& expr, double x, double y, double z) {
  ExpectPoint(in, row, expr, {x, y, z}, kTol, true);
}

// The expression gives a real within tol of want.
void ExpectR(Interp& in, const char* row, const std::string& expr, double want) { ExpectReal(in, row, expr, want, kTol); }

// D8-AUTOCAD-LISP-0408: "(vlax-curve-getEndParam curve-obj) returning the curve's end parameter as a real, or nil."
// Clauses: the end parameter, a real: 2.0 for the line, 2 pi for the circle; the value is not the start parameter and not the length; an object that is not a curve is refused by an error naming it; a non-object argument and a wrong argument count are refused.
D8_EXTRA_TEST(Sq16ScriptLisp0408GetEndParam) {
  Rig r;
  const char* row = "LISP-0408 vlax-curve-getEndParam";
  ExpectR(r.in, row, "(vlax-curve-getEndParam ln)", 2.0);
  ExpectR(r.in, row, "(vlax-curve-getendparam ci)", 2 * kPi);
  ExpectR(r.in, row, "(vlax-curve-getEndParam l2)", 3.0);
  ExpectErrorHas(r.in, row, "(vlax-curve-getEndParam bad)", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getEndParam \"ln\")");
  ExpectError(r.in, row, "(vlax-curve-getEndParam nil)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getEndParam)", "too few");
  ExpectErrorHas(r.in, row, "(vlax-curve-getEndParam ln ln)", "too many");
  // Without a host curve service the call is refused rather than answered.
  Interp bare;
  ExpectError(bare, row, "(vlax-curve-getEndParam 1)");
  ExpectR(r.in, row, "(vlax-curve-getEndParam up)", 4.0);
}

// D8-AUTOCAD-LISP-0414: "(vlax-curve-getPointAtParam curve-obj param) returning the WCS point at a curve parameter, or nil."
// Clauses: the 3D point of the curve at the parameter (also an integer parameter); the start and end parameters give the start and end points; a
// parameter outside the curve is refused by an error; a non-curve is refused by an error; a non-number parameter, a non-object and a wrong argument count are refused.
// Oracle (closed forms of the host curves): line (3t, 4t, 0): t = 1 gives (3,4,0), t = 0.5 gives (1.5,2,0); circle: phi = pi/2 gives (20,23,0), phi = pi
// gives (17,20,0).
D8_EXTRA_TEST(Sq16ScriptLisp0414GetPointAtParam) {
  Rig r;
  const char* row = "LISP-0414 vlax-curve-getPointAtParam";
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam ln 1.0)", 3, 4, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam ln 1)", 3, 4, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam ln 0.5)", 1.5, 2, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam ln 0.0)", 0, 0, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam ln 2.0)", 6, 8, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam ci (/ pi 2))", 20, 23, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam ci pi)", 17, 20, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam l2 2.0)", 2, 4, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam l2 1.0)", 1, 2, 0);
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtParam l2 0.5)", "parameter out of range");     // below the start parameter 1
  ExpectT(r.in, row, "(equal (vlax-curve-getPointAtParam ln (vlax-curve-getStartParam ln)) (vlax-curve-getStartPoint ln) 1e-12)");
  ExpectT(r.in, row, "(equal (vlax-curve-getPointAtParam ln (vlax-curve-getEndParam ln)) (vlax-curve-getEndPoint ln) 1e-12)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtParam ln 2.5)", "parameter out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtParam ln -0.5)", "parameter out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtParam ci 7.0)", "parameter out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtParam bad 1.0)", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getPointAtParam ln \"1\")");
  ExpectError(r.in, row, "(vlax-curve-getPointAtParam ln nil)");
  ExpectError(r.in, row, "(vlax-curve-getPointAtParam \"ln\" 1.0)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtParam ln)", "too few");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtParam ln 1.0 2.0)", "too many");
  ExpectP3(r.in, row, "(vlax-curve-getPointAtParam up 2.5)", 1, 1, 3.5);   // the z of the point is kept
}

// D8-AUTOCAD-LISP-0416: "(vlax-curve-getStartPoint curve-obj) returning the curve's start point as a WCS 3D point list, or nil."
// Clauses: the point at the start parameter, three reals; for the closed circle the start equals the end; for the open line it differs from the end; an error
// for a non-curve; non-object and wrong argument count refused.
D8_EXTRA_TEST(Sq16ScriptLisp0416GetStartPoint) {
  Rig r;
  const char* row = "LISP-0416 vlax-curve-getStartPoint";
  ExpectP3(r.in, row, "(vlax-curve-getStartPoint ln)", 0, 0, 0);
  ExpectP3(r.in, row, "(vlax-curve-getstartpoint ci)", 23, 20, 0);
  ExpectP3(r.in, row, "(vlax-curve-getStartPoint l2)", 1, 2, 0);   // the start parameter is 1, not 0
  ExpectInt(r.in, row, "(length (vlax-curve-getStartPoint ln))", 3);
  ExpectT(r.in, row, "(equal (vlax-curve-getStartPoint ci) (vlax-curve-getEndPoint ci) 1e-12)");
  ExpectNil(r.in, row, "(equal (vlax-curve-getStartPoint ln) (vlax-curve-getEndPoint ln) 1e-9)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getStartPoint bad)", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getStartPoint \"ln\")");
  ExpectErrorHas(r.in, row, "(vlax-curve-getStartPoint)", "too few");
  ExpectErrorHas(r.in, row, "(vlax-curve-getStartPoint ln ci)", "too many");
  ExpectP3(r.in, row, "(vlax-curve-getStartPoint up)", 1, 1, 1);
}

// D8-AUTOCAD-LISP-0409: "(vlax-curve-getEndPoint curve-obj) returning the curve's end point as a WCS 3D point list, or nil."
// Clauses: the point at the end parameter, three reals ((6,8,0) for the line, (23,20,0) for the circle, which closes on its start); an error for a non-curve;
// non-object and wrong argument count refused.
D8_EXTRA_TEST(Sq16ScriptLisp0409GetEndPoint) {
  Rig r;
  const char* row = "LISP-0409 vlax-curve-getEndPoint";
  ExpectP3(r.in, row, "(vlax-curve-getEndPoint ln)", 6, 8, 0);
  ExpectP3(r.in, row, "(vlax-curve-getendpoint ci)", 23, 20, 0);
  ExpectP3(r.in, row, "(vlax-curve-getEndPoint l2)", 3, 6, 0);
  ExpectInt(r.in, row, "(length (vlax-curve-getEndPoint ci))", 3);
  ExpectNil(r.in, row, "(equal (vlax-curve-getEndPoint ln) '(0.0 0.0 0.0) 1e-9)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getEndPoint bad)", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getEndPoint 'ln)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getEndPoint)", "too few");
  ExpectErrorHas(r.in, row, "(vlax-curve-getEndPoint ln ci)", "too many");
  ExpectP3(r.in, row, "(vlax-curve-getEndPoint up)", 1, 1, 5);
}

// D8-AUTOCAD-LISP-0406: "(vlax-curve-getDistAtParam curve-obj param) returning the length along the curve from its start to the given parameter, or nil."
// Clauses: 0 at the start parameter, the whole length at the end parameter (10 for the line, 6 pi for the circle of radius 3), proportional in between
// (the line's parameter is not its distance: 5t); outside the parameter range an error; non-curve an error; wrong types and counts refused.
D8_EXTRA_TEST(Sq16ScriptLisp0406GetDistAtParam) {
  Rig r;
  const char* row = "LISP-0406 vlax-curve-getDistAtParam";
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam ln 0.0)", 0.0);
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam ln 2.0)", 10.0);
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam ln 1.5)", 7.5);
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam ln 1)", 5.0);
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam ci pi)", 3 * kPi);
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam ci (vlax-curve-getEndParam ci))", 6 * kPi);
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam l2 1.0)", 0.0);   // the start parameter of l2 is 1
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam l2 2.0)", 2.23606797749979);
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam l2 3.0)", 4.47213595499958);
  ExpectErrorHas(r.in, row, "(vlax-curve-getDistAtParam ln 2.5)", "parameter out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getDistAtParam ln -1.0)", "parameter out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getDistAtParam bad 1.0)", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getDistAtParam ln \"1\")");
  ExpectError(r.in, row, "(vlax-curve-getDistAtParam 'ln 1.0)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getDistAtParam ln)", "too few");
  ExpectErrorHas(r.in, row, "(vlax-curve-getDistAtParam ln 1.0 1.0)", "too many");
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam up 3.0)", 3.0);
}

// D8-AUTOCAD-LISP-0411: "(vlax-curve-getParamAtDist curve-obj dist) returning the curve parameter reached after travelling the given distance from the
// start, or nil."
// Clauses: 0 for distance 0; the end parameter for the full length; the parameter whose distance is the given one (line: t = d / 5; circle: phi = d / 3);
// a distance beyond the length or below zero is an error; non-curve an error; wrong types and counts refused.
D8_EXTRA_TEST(Sq16ScriptLisp0411GetParamAtDist) {
  Rig r;
  const char* row = "LISP-0411 vlax-curve-getParamAtDist";
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist ln 0.0)", 0.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist ln 10.0)", 2.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist ln 5.0)", 1.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist ln 1.25)", 0.25);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist ln 5)", 1.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist ci (* 3 (/ pi 2)))", kPi / 2);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist ci (* 6 pi))", 2 * kPi);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist l2 0.0)", 1.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist l2 2.23606797749979)", 2.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist l2 4.47213595499958)", 3.0);
  ExpectR(r.in, row, "(vlax-curve-getDistAtParam ln (vlax-curve-getParamAtDist ln 3.0))", 3.0);   // the inverse of getDistAtParam
  ExpectErrorHas(r.in, row, "(vlax-curve-getParamAtDist ln 10.5)", "distance out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getParamAtDist ln -0.5)", "distance out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getParamAtDist bad 1.0)", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getParamAtDist ln \"5\")");
  ExpectError(r.in, row, "(vlax-curve-getParamAtDist \"ln\" 5.0)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getParamAtDist ln)", "too few");
  ExpectErrorHas(r.in, row, "(vlax-curve-getParamAtDist ln 1.0 2.0)", "too many");
  ExpectR(r.in, row, "(vlax-curve-getParamAtDist up 3.0)", 3.0);
  ExpectErrorHas(r.in, row, "(vlax-curve-getParamAtDist up 4.5)", "distance out of range");
}

// D8-AUTOCAD-LISP-0413: "(vlax-curve-getPointAtDist curve-obj dist) returning the WCS point found at the given distance along the curve from its start, or
// nil."
// Clauses: distance 0 is the start point and the full length the end point; in between the point at that arc length (line: (0.6 d, 0.8 d, 0); circle of
// radius 3: angle d / 3); beyond the length or below zero an error; non-curve an error; wrong types and counts refused.
D8_EXTRA_TEST(Sq16ScriptLisp0413GetPointAtDist) {
  Rig r;
  const char* row = "LISP-0413 vlax-curve-getPointAtDist";
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist ln 0.0)", 0, 0, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist ln 10.0)", 6, 8, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist ln 5.0)", 3, 4, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist ln 1.25)", 0.75, 1.0, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist ln 5)", 3, 4, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist ci (* 3 (/ pi 2)))", 20, 23, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist ci (* 3 pi))", 17, 20, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist l2 0.0)", 1, 2, 0);
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist l2 2.23606797749979)", 2, 4, 0);
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtDist ln 10.5)", "distance out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtDist ln -1.0)", "distance out of range");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtDist bad 1.0)", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getPointAtDist ln \"5\")");
  ExpectError(r.in, row, "(vlax-curve-getPointAtDist \"ln\" 5.0)");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtDist ln)", "too few");
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtDist ln 1.0 2.0)", "too many");
  ExpectP3(r.in, row, "(vlax-curve-getPointAtDist up 1.5)", 1, 1, 2.5);   // the z of the point is kept
  ExpectErrorHas(r.in, row, "(vlax-curve-getPointAtDist up 4.5)", "distance out of range");
}

// D8-AUTOCAD-LISP-0412: "(vlax-curve-getParamAtPoint curve-obj point) returning the parameter at a WCS point on the curve, or nil."
// Clauses: the parameter of a point on the curve (line: t with (3t, 4t, 0); circle: the angle, in [0, 2 pi)); the start point gives the start parameter; a
// point off the curve gives nil (here 0.8 and 1 from the nearest curve point); a non-curve is an error; a point that is not a list of
// numbers, a non-object and wrong counts are refused.
// Oracle: (3,4,0) is t = 1; (1.5,2,0) is t = 0.5; (20,23,0) is pi/2; (20,17,0) is 3 pi / 2; (3,5,0) is 1 unit... off the line (distance 0.8).
D8_EXTRA_TEST(Sq16ScriptLisp0412GetParamAtPoint) {
  Rig r;
  const char* row = "LISP-0412 vlax-curve-getParamAtPoint";
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint ln '(3.0 4.0 0.0))", 1.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint ln '(1.5 2.0 0.0))", 0.5);
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint ln (vlax-curve-getStartPoint ln))", 0.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint ln (vlax-curve-getEndPoint ln))", 2.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint ci '(20.0 23.0 0.0))", kPi / 2);
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint l2 '(2.0 4.0 0.0))", 2.0);
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint l2 '(1.0 2.0 0.0))", 1.0);
  ExpectNil(r.in, row, "(vlax-curve-getParamAtPoint l2 '(0.0 0.0 0.0))");   // nearest is the start, 2.2 away
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint ci '(20.0 17.0 0.0))", 3 * kPi / 2);
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint ci '(17.0 20.0 0.0))", kPi);
  ExpectNil(r.in, row, "(vlax-curve-getParamAtPoint ln '(3.0 5.0 0.0))");      // 0.8 off the line
  ExpectNil(r.in, row, "(vlax-curve-getParamAtPoint ln '(9.0 9.0 0.0))");
  ExpectNil(r.in, row, "(vlax-curve-getParamAtPoint ci '(20.0 24.0 0.0))");     // 1 outside the circle
  ExpectNil(r.in, row, "(vlax-curve-getParamAtPoint ci '(20.0 20.0 0.0))");     // the centre
  ExpectErrorHas(r.in, row, "(vlax-curve-getParamAtPoint bad '(3.0 4.0 0.0))", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getParamAtPoint ln 5)");
  ExpectError(r.in, row, "(vlax-curve-getParamAtPoint ln '(\"a\" 1 2))");
  ExpectError(r.in, row, "(vlax-curve-getParamAtPoint \"ln\" '(3.0 4.0 0.0))");
  ExpectErrorHas(r.in, row, "(vlax-curve-getParamAtPoint ln)", "too few");
  ExpectError(r.in, row, "(vlax-curve-getParamAtPoint ln '(3.0 4.0 0.0) 1)");
  ExpectR(r.in, row, "(vlax-curve-getParamAtPoint up '(1.0 1.0 3.0))", 2.0);
  ExpectNil(r.in, row, "(vlax-curve-getParamAtPoint up '(1.0 2.0 3.0))");   // 1 off the vertical line
  // The point must lie on the curve to a small tolerance: 8e-5 off the line (3t, 4t) is off, 8e-10 off is on (t = (3x + 4y) / 25 = 1.00000000012).
  ExpectNil(r.in, row, "(vlax-curve-getParamAtPoint ln '(3.0001 4.0 0.0))");
  ExpectReal(r.in, row, "(vlax-curve-getParamAtPoint ln '(3.000000001 4.0 0.0))", 1.00000000012, 1e-10);
}

// D8-AUTOCAD-LISP-0407: "(vlax-curve-getDistAtPoint curve-obj point) returning the length of the curve from its start to a WCS point lying on it, or nil."
// Clauses: the length from the start to a point on the curve (line: 5 t; circle: 3 phi); the start gives 0 and the end the whole length; a point off the
// curve gives nil; a non-curve is an error; a non-list point, a non-object and wrong counts are refused.
// Oracle: (4.2,5.6,0) is t = 1.4 on the line, 7.0 from the start; (3,4,0) is 5; (6,8,0) is 10; the circle point (17,20,0) is 3 pi from the start.
D8_EXTRA_TEST(Sq16ScriptLisp0407GetDistAtPoint) {
  Rig r;
  const char* row = "LISP-0407 vlax-curve-getDistAtPoint";
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint ln '(4.2 5.6 0.0))", 7.0);
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint ln '(3.0 4.0 0.0))", 5.0);
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint ln '(0.0 0.0 0.0))", 0.0);
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint ln '(6.0 8.0 0.0))", 10.0);
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint ci '(17.0 20.0 0.0))", 3 * kPi);
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint ci '(20.0 23.0 0.0))", 1.5 * kPi);
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint l2 '(2.0 4.0 0.0))", 2.23606797749979);
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint l2 '(3.0 6.0 0.0))", 4.47213595499958);
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint l2 '(1.0 2.0 0.0))", 0.0);
  ExpectNil(r.in, row, "(vlax-curve-getDistAtPoint ln '(3.0 5.0 0.0))");
  ExpectNil(r.in, row, "(vlax-curve-getDistAtPoint ci '(20.0 24.0 0.0))");
  ExpectErrorHas(r.in, row, "(vlax-curve-getDistAtPoint bad '(3.0 4.0 0.0))", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getDistAtPoint ln 5)");
  ExpectError(r.in, row, "(vlax-curve-getDistAtPoint \"ln\" '(3.0 4.0 0.0))");
  ExpectErrorHas(r.in, row, "(vlax-curve-getDistAtPoint ln)", "too few");
  ExpectError(r.in, row, "(vlax-curve-getDistAtPoint ln '(3.0 4.0 0.0) 1)");
  ExpectR(r.in, row, "(vlax-curve-getDistAtPoint up '(1.0 1.0 4.0))", 3.0);
  // The point must lie on the curve to a small tolerance: 8e-5 off the line (3t, 4t) is off, 8e-10 off is on (distance 5 t = 5.0000000006).
  ExpectNil(r.in, row, "(vlax-curve-getDistAtPoint ln '(3.0001 4.0 0.0))");
  ExpectReal(r.in, row, "(vlax-curve-getDistAtPoint ln '(3.000000001 4.0 0.0))", 5.0000000006, 1e-10);
}

// D8-AUTOCAD-LISP-0417: "(vlax-curve-isClosed curve-obj) returning T when the curve's start and end points coincide and nil otherwise."
// Clauses: T for the circle, nil for the line; an error for a non-curve; the value follows the host's answer for each curve (both truth values occur); a
// non-object and a wrong argument count are refused.
D8_EXTRA_TEST(Sq16ScriptLisp0417IsClosed) {
  Rig r;
  const char* row = "LISP-0417 vlax-curve-isClosed";
  ExpectT(r.in, row, "(vlax-curve-isClosed ci)");
  ExpectNil(r.in, row, "(vlax-curve-isClosed ln)");
  ExpectNil(r.in, row, "(vlax-curve-isClosed l2)");
  ExpectT(r.in, row, "(vlax-curve-isclosed ci)");
  ExpectErrorHas(r.in, row, "(vlax-curve-isClosed bad)", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-isClosed \"ci\")");
  ExpectErrorHas(r.in, row, "(vlax-curve-isClosed)", "too few");
  ExpectError(r.in, row, "(vlax-curve-isClosed ci ln)");
  ExpectNil(r.in, row, "(vlax-curve-isClosed up)");
}

// D8-AUTOCAD-LISP-0404: "vlax-curve-getClosestPointTo, taking a curve object and a given point, that returns the point in WCS on the curve closest to the
// given WCS point, or nil."
// Clauses: the nearest point of the curve to the given point (inside the curve's range; beyond an end it is that end point); a point on the curve is
// its own closest point; the optional extend flag is accepted (extending the curve itself is the open row D8-AUTOCAD-SPLIT-8601); a non-curve is an error; a non-list point, a non-object and wrong counts are refused.
// Oracle (projection): line (3t, 4t): the closest point to (5,0,0) is t = (3*5)/25 = 0.6, i.e. (1.8, 2.4, 0); to (-5,0,0) the projection is behind the start,
// so the start (0,0,0); to (9,12,0) beyond the end, (6,8,0). Circle: the nearest point to (30,20,0) is (23,20,0); to (20,10,0) it is (20,17,0).
D8_EXTRA_TEST(Sq16ScriptLisp0404GetClosestPointTo) {
  Rig r;
  const char* row = "LISP-0404 vlax-curve-getClosestPointTo";
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo ln '(5.0 0.0 0.0))", 1.8, 2.4, 0);
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo ln '(-5.0 0.0 0.0))", 0, 0, 0);
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo ln '(9.0 12.0 0.0))", 6, 8, 0);
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo ln '(3.0 4.0 0.0))", 3, 4, 0);
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo ln '(5.0 0.0 0.0) nil)", 1.8, 2.4, 0);   // the optional extend flag is accepted
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo ln '(5.0 0.0 0.0) T)", 1.8, 2.4, 0);    // (a projection inside the curve does not need the extension)
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo ci '(30.0 20.0 0.0))", 23, 20, 0);
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo ci '(20.0 10.0 0.0))", 20, 17, 0);
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo l2 '(4.0 3.0 0.0))", 2, 4, 0);
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo l2 '(0.0 0.0 0.0))", 1, 2, 0);   // before the start: the start
  ExpectErrorHas(r.in, row, "(vlax-curve-getClosestPointTo bad '(1.0 1.0 0.0))", "not a curve");
  ExpectError(r.in, row, "(vlax-curve-getClosestPointTo ln 5)");
  ExpectError(r.in, row, "(vlax-curve-getClosestPointTo ln '(\"a\" 1 2))");
  ExpectError(r.in, row, "(vlax-curve-getClosestPointTo \"ln\" '(1.0 1.0 0.0))");
  ExpectErrorHas(r.in, row, "(vlax-curve-getClosestPointTo ln)", "too few");
  ExpectError(r.in, row, "(vlax-curve-getClosestPointTo ln '(1.0 1.0 0.0) T 1)");
  ExpectP3(r.in, row, "(vlax-curve-getClosestPointTo up '(4.0 5.0 3.0))", 1, 1, 3);
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
