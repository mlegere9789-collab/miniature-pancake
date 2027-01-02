// SPLITGEO batch, curve rows: residual clauses of kernel-geometry rows, each checked against a table written by an independent python
// oracle (tools/xo/family_harness/gen_splitgeo.py -> data/sq28_splitgeo_data.h).  Nothing here calls the function under test to
// compute an expected value.
#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "data/sq28_splitgeo_data.h"
#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/curve_interpolate.h"
#include "dino8/kernel/pattern.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::CurveInterpolationOptions;
using dino8::kernel::CurveInterpolationReport;
using dino8::kernel::InterpolationParameter;
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Result;

Point3d P3(const sq28geo::V3& v) { return Point3d(v.v[0], v.v[1], v.v[2]); }

std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-SPLIT-0004: interpolation with chord-length and square-root (centripetal) knot spacing
// ---------------------------------------------------------------------------------------------------------------------------------
std::vector<Point3d> Points(const sq28geo::InterpCase& c) {
  std::vector<Point3d> pts;
  for (const auto& p : c.points) pts.push_back(P3(p));
  return pts;
}

CurveInterpolationOptions OptionsFor(const sq28geo::InterpCase& c) {
  CurveInterpolationOptions opt;
  opt.degree = c.degree;
  opt.parameter = c.centripetal ? InterpolationParameter::Centripetal : InterpolationParameter::Chord;
  return opt;
}

}  // namespace

// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0004 c1 data parameters are the normalised cumulative chord length (or its square roots)
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0004 c2 the clamped knot vector is the average of `degree` consecutive data parameters
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0004 c3 one control point per data point, equal to the solution of the collocation system
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0004 c4 the curve equals the oracle's evaluation of that net everywhere on a 41 point grid
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0004 c5 the curve passes through every data point at its own data parameter
D8_EXTRA_TEST(Sq28SplitGeoInterpolationChordAndSquareRootSpacingGiveTheGlobalInterpolantOfTheTextbook) {
  for (const auto& c : sq28geo::kInterpCases) {
    const std::string tag = std::string(c.name) + ": ";
    NurbsCurve k;
    CurveInterpolationReport rep;
    const std::vector<Point3d> pts = Points(c);
    const bool ok = dino8::kernel::InterpolateCurve(pts, OptionsFor(c), k, &rep) == Result::Ok;
    d8test::Check(ok, (tag + "interpolation succeeds").c_str());
    if (!ok) continue;
    // c1
    double wp = 0.0;
    d8test::Check(rep.parameters.size() == c.data_params.size(), (tag + "one data parameter per point").c_str());
    for (size_t i = 0; i < std::min(rep.parameters.size(), c.data_params.size()); ++i) wp = std::max(wp, std::fabs(rep.parameters[i] - c.data_params[i]));
    d8test::Check(wp < 1e-12, Msg(tag + "data parameters equal the oracle's", wp).c_str());
    // c2: openNURBS keeps the knot vector without its two outer duplicates (n + degree values), the oracle lists all n + degree + 2
    const ON_NurbsCurve& raw = k.raw();
    d8test::Check(raw.Degree() == c.degree, (tag + "degree is the requested one").c_str());
    d8test::Check(raw.CVCount() == static_cast<int>(c.points.size()), (tag + "one control point per data point").c_str());
    d8test::Check(raw.KnotCount() == static_cast<int>(c.knots.size()) - 2, (tag + "knot count is points + degree").c_str());
    double wk = 0.0;
    for (int i = 0; i < raw.KnotCount() && i + 1 < static_cast<int>(c.knots.size()); ++i) wk = std::max(wk, std::fabs(raw.Knot(i) - c.knots[static_cast<size_t>(i) + 1]));
    d8test::Check(wk < 1e-12, Msg(tag + "knots equal the oracle's averaged knot vector", wk).c_str());
    // c3
    double wc = 0.0;
    for (int i = 0; i < raw.CVCount() && i < static_cast<int>(c.control_points.size()); ++i) {
      ON_3dPoint cv;
      raw.GetCV(i, cv);
      wc = std::max(wc, cv.DistanceTo(ON_3dPoint(c.control_points[static_cast<size_t>(i)].v[0], c.control_points[static_cast<size_t>(i)].v[1], c.control_points[static_cast<size_t>(i)].v[2])));
    }
    d8test::Check(wc < 1e-9, Msg(tag + "control points equal the oracle's collocation solution", wc).c_str());
    // c4
    double ws = 0.0;
    for (size_t i = 0; i < c.sample_t.size(); ++i) ws = std::max(ws, k.PointAt(c.sample_t[i]).DistanceTo(P3(c.sample_points[i])));
    d8test::Check(ws < 1e-9, Msg(tag + "curve equals the oracle's evaluation at 41 parameters", ws).c_str());
    // c5
    double wi = 0.0;
    for (size_t i = 0; i < pts.size(); ++i) wi = std::max(wi, k.PointAt(c.data_params[i]).DistanceTo(pts[i]));
    d8test::Check(wi < 1e-9, Msg(tag + "every data point is hit at its own data parameter", wi).c_str());
  }
}

// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0004 c6 the highest legal degree (points - 1) is accepted and one more is refused, leaving the output untouched
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0004 c7 coincident neighbours, fewer than two points and a non-finite coordinate are refused
D8_EXTRA_TEST(Sq28SplitGeoInterpolationRefusesWhatTheCollocationSystemCannotSolve) {
  const std::vector<Point3d> four = {Point3d(0, 0, 0), Point3d(1, 3, 0), Point3d(4, 3, 0), Point3d(5, 0, 2)};
  for (const bool centripetal : {false, true}) {
    CurveInterpolationOptions opt;
    opt.parameter = centripetal ? InterpolationParameter::Centripetal : InterpolationParameter::Chord;
    opt.degree = 3;  // points - 1: the Bezier through four points
    NurbsCurve k;
    d8test::Check(dino8::kernel::InterpolateCurve(four, opt, k) == Result::Ok, "degree = points - 1 is accepted");
    d8test::Check(k.raw().CVCount() == 4 && k.raw().Degree() == 3, "and gives a single span with four control points");
    opt.degree = 4;  // points
    NurbsCurve kept = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(1, 1, 1)}, 1);
    d8test::Check(dino8::kernel::InterpolateCurve(four, opt, kept) == Result::Failed, "degree = points is refused");
    d8test::Check(kept.raw().CVCount() == 2 && kept.raw().Degree() == 1, "a refusal leaves the output untouched");
    opt.degree = 0;
    d8test::Check(dino8::kernel::InterpolateCurve(four, opt, kept) == Result::Failed, "degree 0 is refused");
    opt.degree = 1;
    const std::vector<Point3d> twin = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 0, 0), Point3d(2, 1, 0)};
    d8test::Check(dino8::kernel::InterpolateCurve(twin, opt, kept) == Result::Failed, "two coincident neighbours are refused");
    d8test::Check(dino8::kernel::InterpolateCurve({Point3d(1, 2, 3)}, opt, kept) == Result::Failed, "a single point is refused");
    const std::vector<Point3d> bad = {Point3d(0, 0, 0), Point3d(std::numeric_limits<double>::quiet_NaN(), 0, 0), Point3d(2, 1, 0)};
    d8test::Check(dino8::kernel::InterpolateCurve(bad, opt, kept) == Result::Failed, "a non-finite coordinate is refused");
    d8test::Check(kept.raw().CVCount() == 2, "every refusal left the output untouched");
  }
}

namespace {

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-SKETCHUP-SPLIT-0014: Copy Along on bent and curved paths
// ---------------------------------------------------------------------------------------------------------------------------------
NurbsCurve PathFor(const sq28geo::CopyAlongCase& c) {
  if (c.kind == 0) {
    std::vector<Point3d> pts;
    for (const auto& p : c.points) pts.push_back(P3(p));
    return NurbsCurve::FromControlPoints(pts, 1);
  }
  ON_NurbsCurve nurbs;
  ON_ArcCurve(ON_Arc(ON_Circle(ON_Plane::World_xy, c.radius), ON_Interval(c.a0, c.a1))).GetNurbForm(nurbs);
  NurbsCurve k;
  k.raw() = nurbs;
  return k;
}

std::vector<Point3d> Corners(const Brep& b) {
  std::vector<Point3d> out;
  for (const Brep::PlanarFace& f : b.PlanarFaces())
    for (const Point3d& p : f.loop) {
      bool seen = false;
      for (const Point3d& q : out) seen = seen || q.DistanceTo(p) < 1e-9;
      if (!seen) out.push_back(p);
    }
  return out;
}

// largest distance from a point of one set to the nearest point of the other, both ways
double SetDistance(const std::vector<Point3d>& a, const std::vector<Point3d>& b) {
  double worst = 0.0;
  for (int pass = 0; pass < 2; ++pass) {
    const std::vector<Point3d>& x = pass == 0 ? a : b;
    const std::vector<Point3d>& y = pass == 0 ? b : a;
    for (const Point3d& p : x) {
      double best = 1e300;
      for (const Point3d& q : y) best = std::min(best, p.DistanceTo(q));
      worst = std::max(worst, best);
    }
  }
  return worst;
}

}  // namespace

// clause: D8-SKETCHUP-SPLIT-0014 c1 count copies, the first one the body itself
// clause: D8-SKETCHUP-SPLIT-0014 c2 copy k lands where the oracle puts it for equal arc-length stations on a bent or curved path (translated or turned with the path frame)
// clause: D8-SKETCHUP-SPLIT-0014 c4 the frame at each station is the unit tangent, the unit normal up x tangent (world z, then world y when up is parallel to the path) and their cross product
// clause: D8-SKETCHUP-SPLIT-0014 c3 a count below two is refused, count two gives both ends of the path
D8_EXTRA_TEST(Sq28SplitGeoCopyAlongBentAndCurvedPathsPutCopiesAtEqualArcLengthStationsInThePathFrame) {
  const Brep body = Brep::BoxWelded(2, 1, 0, 3, 2, 1);
  for (const auto& c : sq28geo::kCopyAlongCases) {
    const std::string tag = std::string(c.name) + ": ";
    const NurbsCurve path = PathFor(c);
    std::vector<Brep> copies;
    bool threw = false;
    try {
      copies = dino8::kernel::ArrayBrepAlongCurve(body, path, c.count, c.orient, dino8::kernel::Vector3d(c.up.v[0], c.up.v[1], c.up.v[2]));
    } catch (const std::exception&) {
      threw = true;
    }
    d8test::Check(!threw && static_cast<int>(copies.size()) == c.count, (tag + "count copies").c_str());
    if (threw || static_cast<int>(copies.size()) != c.count) continue;
    double worst = 0.0;
    for (int k = 0; k < c.count; ++k) {
      std::vector<Point3d> want;
      for (int j = 0; j < 8; ++j) want.push_back(P3(c.corners[static_cast<size_t>(k * 8 + j)]));
      const std::vector<Point3d> got = Corners(copies[static_cast<size_t>(k)]);
      d8test::Check(got.size() == 8, (tag + "every copy keeps its eight corners").c_str());
      worst = std::max(worst, SetDistance(got, want));
      if (k == 0) d8test::Check(SetDistance(got, Corners(body)) < 1e-12, (tag + "copy 0 is the body itself").c_str());
    }
    d8test::Check(worst < 1e-9, Msg(tag + "every copy corner is where the oracle puts it", worst).c_str());
    // c4: the frame the copies are carried by, at each station (origin, unit tangent, unit normal up x tangent or its fallback, binormal tangent x normal)
    const std::vector<double> params = path.DivideByCount(c.count - 1, 1e-9);
    const dino8::kernel::Vector3d up(c.up.v[0], c.up.v[1], c.up.v[2]);
    double wf = 0.0;
    for (int k = 0; k < c.count && static_cast<int>(params.size()) == c.count; ++k) {
      const dino8::kernel::CurveArrayFrame f = dino8::kernel::ArrayFrameOnCurve(path, params[static_cast<size_t>(k)], up);
      const auto at = [&](int i) { return c.frames[static_cast<size_t>(k * 4 + i)]; };
      wf = std::max({wf, f.origin.DistanceTo(P3(at(0))), (f.tangent - dino8::kernel::Vector3d(at(1).v[0], at(1).v[1], at(1).v[2])).Length(),
                     (f.normal - dino8::kernel::Vector3d(at(2).v[0], at(2).v[1], at(2).v[2])).Length(), (f.binormal - dino8::kernel::Vector3d(at(3).v[0], at(3).v[1], at(3).v[2])).Length()});
    }
    d8test::Check(wf < 1e-9, Msg(tag + "frames at the stations equal the oracle's orthonormal frames", wf).c_str());
  }
  const NurbsCurve line = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(10, 0, 0)}, 1);
  for (const int bad : {1, 0, -3}) {
    bool threw = false;
    try {
      dino8::kernel::ArrayBrepAlongCurve(body, line, bad, false);
    } catch (const std::invalid_argument&) {
      threw = true;
    }
    d8test::Check(threw, ("count " + std::to_string(bad) + " is refused").c_str());
  }
  const std::vector<Brep> two = dino8::kernel::ArrayBrepAlongCurve(body, line, 2, false);
  d8test::Check(two.size() == 2 && SetDistance(Corners(two[1]), [&] { std::vector<Point3d> w; for (const Point3d& p : Corners(body)) w.push_back(p + dino8::kernel::Vector3d(10, 0, 0)); return w; }()) < 1e-9,
                "count two puts the second copy at the far end of the path");
}
