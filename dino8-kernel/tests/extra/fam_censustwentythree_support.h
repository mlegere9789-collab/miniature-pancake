// Shared checks of the censustwentythree family (lane census23: residual SPLIT rows of the Revit, Rhino and AutoCAD lanes whose remainder has a derivable oracle:
// sloped planes and floor boundaries, concave boundary offsets, static-regain sizing, curve interpolation and curve blends). One function per kind of table, each looping
// over the cases of one Register row's clause. Expected values are in data/fam_censustwentythree_data.h (Python oracles in tools/xo/family_harness/gen_censustwentythree.py);
// nothing here computes an expectation from the code under test. A case with an empty `want` expects the call to be refused (or to give nothing).
#pragma once

#include <cmath>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "dino8/kernel/bim3_calc.h"
#include "dino8/kernel/bim4_calc.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/curve_interpolate.h"
#include "dino8/kernel/sq17_bim_arch.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censustwentythree {

namespace k = dino8::kernel;
namespace s17 = dino8::kernel::sq17;

struct Case {
  const char* label;
  std::vector<double> in;
  std::vector<double> want;  // empty: the call is refused / gives nothing
  double tol;
};

inline std::string Key(const char* clause, const std::string& what) { return std::string(clause) + " " + what; }

inline void Compare(const char* row, const char* clause, const Case& c, const std::vector<double>& got) {
  if (c.want.empty()) {
    d8test::Check(got.empty(), famh::Where(row, c.label, Key(clause, "is refused or gives nothing").c_str()).c_str());
    return;
  }
  d8test::Check(got.size() == c.want.size(), famh::Where(row, c.label, Key(clause, "has the expected number of values").c_str()).c_str());
  if (got.size() != c.want.size()) return;
  for (std::size_t i = 0; i < got.size(); ++i) famh::CheckNumber(row, c.label, Key(clause, "value " + std::to_string(i)), got[i], c.want[i], c.tol);
}

// A refused plane always says why (the wording is not claimed); an accepted one carries no reason.
inline void CheckReason(const char* row, const Case& c, const char* clause, const s17::SlopePlane& p) {
  d8test::Check(p.ok ? p.error.empty() : !p.error.empty(), famh::Where(row, c.label, Key(clause, "carries a refusal reason exactly when refused").c_str()).c_str());
}

inline std::vector<double> PlaneValues(const s17::SlopePlane& p, double qx, double qy) {
  if (!p.ok) return {};
  return {p.a, p.b, p.c, p.HeightAt(qx, qy)};
}

// in = tail x, tail y, head x, head y, height at the tail, slope along the arrow (rise over run), query x, query y;
// out = a, b, c of z = a x + b y + c, steepest gradient, angle in degrees, surface/plan area factor, height at the query point
inline void RunArrowSlope(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const s17::SlopePlane p = s17::SlopeFromArrowSlope({c.in[0], c.in[1]}, {c.in[2], c.in[3]}, c.in[4], c.in[5]);
    CheckReason(row, c, clause, p);
    std::vector<double> got;
    if (p.ok) got = {p.a, p.b, p.c, p.Gradient(), p.AngleDeg(), p.AreaFactor(), p.HeightAt(c.in[6], c.in[7])};
    Compare(row, clause, c, got);
  }
}

// in = tail x, tail y, head x, head y, height at the tail, height at the head, query x, query y; out as RunArrowSlope
inline void RunArrowHeights(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const s17::SlopePlane p = s17::SlopeFromArrow({c.in[0], c.in[1]}, {c.in[2], c.in[3]}, c.in[4], c.in[5]);
    CheckReason(row, c, clause, p);
    std::vector<double> got;
    if (p.ok) got = {p.a, p.b, p.c, p.Gradient(), p.AngleDeg(), p.AreaFactor(), p.HeightAt(c.in[6], c.in[7])};
    Compare(row, clause, c, got);
  }
}

// in = arrow as RunArrowSlope (6 values), then the vertex count n and n x, y of a boundary; out = plan area, surface area of the boundary on the plane
inline void RunSurfaceArea(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const s17::SlopePlane p = s17::SlopeFromArrowSlope({c.in[0], c.in[1]}, {c.in[2], c.in[3]}, c.in[4], c.in[5]);
    std::vector<s17::P2> poly;
    const int n = static_cast<int>(c.in[6]);
    for (int i = 0; i < n; ++i) poly.push_back({c.in[7 + 2 * i], c.in[8 + 2 * i]});
    std::vector<double> got;
    if (p.ok) got = {s17::PolygonPlanArea(poly), s17::PolygonSurfaceArea(poly, p)};
    Compare(row, clause, c, got);
  }
}

// in = tolerance, vertex count n, number of heights left out at the end (0 normally), then n triples x, y, height; out = a, b, c of the plane through the heights, then the height of vertex 0 read back
inline void RunVertexHeights(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const int n = static_cast<int>(c.in[1]);
    std::vector<s17::P2> pts;
    std::vector<double> h;
    for (int i = 0; i < n; ++i) {
      pts.push_back({c.in[3 + 3 * i], c.in[4 + 3 * i]});
      h.push_back(c.in[5 + 3 * i]);
    }
    for (int i = 0; i < static_cast<int>(c.in[2]); ++i) h.pop_back();
    const s17::SlopePlane p = s17::SlopeFromVertexHeights(pts, h, c.in[0]);
    CheckReason(row, c, clause, p);
    std::vector<double> got;
    if (p.ok) got = {p.a, p.b, p.c, p.HeightAt(pts[0].x, pts[0].y)};
    Compare(row, clause, c, got);
  }
}

// in = axis a x, a y, b x, b y, height on the axis, pitch in degrees, query x, query y; out = a, b, c and the height at the query point
inline void RunAxisPitch(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const s17::SlopePlane p = s17::SlopeFromAxisPitch({c.in[0], c.in[1]}, {c.in[2], c.in[3]}, c.in[4], c.in[5]);
    CheckReason(row, c, clause, p);
    Compare(row, clause, c, PlaneValues(p, c.in[6], c.in[7]));
  }
}

// in = edge a x, a y, b x, b y, edge height, angle in degrees, interior point x, y, query x, query y; out = a, b, c and the height at the query point
inline void RunEdgeAngle(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const s17::SlopePlane p = s17::SlopeFromEdgeAngle({c.in[0], c.in[1]}, {c.in[2], c.in[3]}, c.in[4], c.in[5], {c.in[6], c.in[7]});
    CheckReason(row, c, clause, p);
    Compare(row, clause, c, PlaneValues(p, c.in[8], c.in[9]));
  }
}

// in = vertex count n, n x, y, distance count m, m distances; out = the offset vertices x, y in order (empty when refused)
inline void RunOffset(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    namespace b4 = dino8::kernel::bim4;
    const int n = static_cast<int>(c.in[0]);
    std::vector<b4::P2> poly;
    for (int i = 0; i < n; ++i) poly.push_back({c.in[1 + 2 * i], c.in[2 + 2 * i]});
    const int m = static_cast<int>(c.in[1 + 2 * n]);
    std::vector<double> dist;
    for (int i = 0; i < m; ++i) dist.push_back(c.in[2 + 2 * n + i]);
    std::vector<b4::P2> out = {{123.0, 456.0}};  // stale content a refusal must clear
    std::vector<double> got;
    const bool accepted = b4::OffsetPolygonInward(poly, dist, out);
    d8test::Check(accepted == !c.want.empty(), famh::Where(row, c.label, Key(clause, "returns true exactly when accepted").c_str()).c_str());
    if (accepted)
      for (const b4::P2& p : out) {
        got.push_back(p.x);
        got.push_back(p.y);
      }
    Compare(row, clause, c, got);
  }
}

// in = upstream velocity, air density, regain factor, friction loss of the downstream section, flow; out = downstream velocity, the regain between the two
// velocities, the circular duct diameter for the flow at the downstream velocity; the value -1 alone when there is no real velocity
inline void RunRegain(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    namespace b4 = dino8::kernel::bim4;
    const double v2 = b4::StaticRegainDownstreamVelocity(c.in[0], c.in[1], c.in[2], c.in[3]);
    std::vector<double> got;
    if (v2 < 0) got = {v2};
    else got = {v2, b4::StaticRegain(c.in[0], v2, c.in[1], c.in[2]), dino8::kernel::bim3::DiameterForVelocity(c.in[4], v2)};
    Compare(row, clause, c, got);
  }
}

// in = degree, parameter style (0 chord, 1 centripetal, 2 uniform, 3 explicit), point count n, n x, y, z, then (style 3 only) n parameters, then the end
// condition mode (0 none, 1 direction, 2 derivative, 3 direction at the start only is not claimed) and (modes 1, 2) the start and end vectors;
// out = the data parameters (n), the knots as the kernel stores them (count - 2 of the usual list), the control points x, y, z in order; empty when refused
inline void RunInterpolation(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    k::CurveInterpolationOptions opt;
    opt.degree = static_cast<int>(c.in[0]);
    const int style = static_cast<int>(c.in[1]);
    opt.parameter = style == 0 ? k::InterpolationParameter::Chord : style == 1 ? k::InterpolationParameter::Centripetal : k::InterpolationParameter::Uniform;
    const int n = static_cast<int>(c.in[2]);
    std::vector<k::Point3d> pts;
    for (int i = 0; i < n; ++i) pts.push_back(k::Point3d(c.in[3 + 3 * i], c.in[4 + 3 * i], c.in[5 + 3 * i]));
    std::size_t at = 3 + 3 * static_cast<std::size_t>(n);
    if (style == 3)
      for (int i = 0; i < n; ++i) opt.explicit_parameters.push_back(c.in[at++]);
    const int mode = static_cast<int>(c.in[at++]);
    if (mode > 0) {
      opt.start_tangent = k::Vector3d(c.in[at], c.in[at + 1], c.in[at + 2]);
      opt.end_tangent = k::Vector3d(c.in[at + 3], c.in[at + 4], c.in[at + 5]);
      opt.tangents_are_derivatives = mode == 2;
    }
    k::NurbsCurve curve;
    k::CurveInterpolationReport rep;
    std::vector<double> got;
    const k::Result res = k::InterpolateCurve(pts, opt, curve, &rep);
    d8test::Check(res == (c.want.empty() ? k::Result::Failed : k::Result::Ok), famh::Where(row, c.label, Key(clause, "reports Failed exactly when refused").c_str()).c_str());
    if (res == k::Result::Ok) {
      got = rep.parameters;
      for (int i = 0; i < curve.KnotCount(); ++i) got.push_back(curve.KnotAt(i));
      for (int i = 0; i < curve.ControlPointCount(); ++i) {
        const k::Point3d p = curve.ControlPointAt(i);
        got.push_back(p.x);
        got.push_back(p.y);
        got.push_back(p.z);
      }
    }
    Compare(row, clause, c, got);
  }
}

// in = continuity, reverse flag of the first curve, reverse flag of the second, then for each of the two host curves: degree g (a Bezier curve of g + 1 control
// points on the parameter interval [0, 1]), the parameter of the blend end, and the control points x, y, z; out = the control points x, y, z of the blend in order;
// the value -1 alone when the call throws an invalid-argument error; empty when it fails without throwing
inline k::NurbsCurve HostCurve(const std::vector<double>& in, std::size_t& at, double& param) {
  const int g = static_cast<int>(in[at++]);
  param = in[at++];
  std::vector<k::Point3d> cps;
  for (int i = 0; i <= g; ++i) {
    cps.push_back(k::Point3d(in[at], in[at + 1], in[at + 2]));
    at += 3;
  }
  return k::NurbsCurve::FromControlPoints(cps, g);
}

inline void RunBlend(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::size_t at = 3;
    double t0 = 0, t1 = 0;
    const k::NurbsCurve a = HostCurve(c.in, at, t0);
    const k::NurbsCurve b = HostCurve(c.in, at, t1);
    d8test::Check(a.Domain().min == 0.0 && a.Domain().max == 1.0 && b.Domain().min == 0.0 && b.Domain().max == 1.0, famh::Where(row, c.label, "host curves are on [0, 1]").c_str());
    k::NurbsCurve out;
    std::vector<double> got;
    try {
      const k::Result res = k::NurbsCurve::BlendCurves(a, t0, c.in[1] != 0.0, b, t1, c.in[2] != 0.0, static_cast<int>(c.in[0]), out);
      d8test::Check(res == (c.want.empty() ? k::Result::Failed : k::Result::Ok), famh::Where(row, c.label, Key(clause, "reports Failed exactly when it fails").c_str()).c_str());
      if (res == k::Result::Ok)
        for (int i = 0; i < out.ControlPointCount(); ++i) {
          const k::Point3d p = out.ControlPointAt(i);
          got.push_back(p.x);
          got.push_back(p.y);
          got.push_back(p.z);
        }
    } catch (const std::invalid_argument&) {
      got = {-1.0};
    }
    Compare(row, clause, c, got);
  }
}

// in = maximum post spacing, baluster width, maximum clear gap, vertex count n, n x, y of the railing path (horizontal distance, elevation of a host profile);
// out = path length, bay count, post count, the post stations, baluster count, the baluster centre stations
inline void RunRailingPath(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    namespace b3 = dino8::kernel::bim3;
    std::vector<b3::P2> path;
    const int n = static_cast<int>(c.in[3]);
    for (int i = 0; i < n; ++i) path.push_back({c.in[4 + 2 * i], c.in[5 + 2 * i]});
    const b3::RailingPlan r = b3::PlanRailing(path, c.in[0], c.in[1], c.in[2]);
    std::vector<double> got = {r.length, static_cast<double>(r.bays), static_cast<double>(r.posts.size())};
    got.insert(got.end(), r.posts.begin(), r.posts.end());
    got.push_back(static_cast<double>(r.balusters.size()));
    got.insert(got.end(), r.balusters.begin(), r.balusters.end());
    Compare(row, clause, c, got);
  }
}

// in = rail height, follow-host flag, station, vertex count n, n x, y of the host profile (distance, elevation); out = the top rail elevation
inline void RunTopRail(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    namespace b3 = dino8::kernel::bim3;
    std::vector<b3::P2> profile;
    const int n = static_cast<int>(c.in[3]);
    for (int i = 0; i < n; ++i) profile.push_back({c.in[4 + 2 * i], c.in[5 + 2 * i]});
    Compare(row, clause, c, {b3::TopRailElevation(profile, c.in[2], c.in[0], c.in[1] != 0.0)});
  }
}

}  // namespace fam_censustwentythree
