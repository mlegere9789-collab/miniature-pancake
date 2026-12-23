// SPLITGEO batch, surface rows: residual clauses of kernel-geometry rows against tables from the independent python oracle
// (tools/xo/family_harness/gen_splitgeo.py -> data/sq28_splitgeo_data.h): the Moebius map written out, a rational quarter cylinder
// written as its rational Bezier form, and a least-squares refit written out again with textbook algorithms.
#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "data/sq28_splitgeo_data.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {

using dino8::kernel::NurbsSurface;
using dino8::kernel::Point3d;
using dino8::kernel::Result;

Point3d P3(const sq28geo::V3& v) { return Point3d(v.v[0], v.v[1], v.v[2]); }
std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }

// Quarter of a cylinder of radius 2 about the z axis: u runs along the arc over [0.5, 2.5] (rational quadratic Bezier with the weights
// 1, sqrt(1/2), 1), v along the axis over [-1, 4].
NurbsSurface QuarterCylinder(double z_shift = 0.0, double homogeneous_scale = 1.0) {
  ON_NurbsSurface ns;
  ns.Create(3, true, 3, 2, 3, 2);
  ns.SetKnot(0, 0, 0.5);
  ns.SetKnot(0, 1, 0.5);
  ns.SetKnot(0, 2, 2.5);
  ns.SetKnot(0, 3, 2.5);
  ns.SetKnot(1, 0, -1.0);
  ns.SetKnot(1, 1, 4.0);
  const double r = 2.0, h = std::sqrt(0.5);
  const double x[3] = {r, r, 0.0}, y[3] = {0.0, r, r}, w[3] = {1.0, h, 1.0}, z[2] = {-1.0, 4.0};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 2; ++j) {
      const double zz = z[j] + z_shift;
      ns.SetCV(i, j, ON_4dPoint(homogeneous_scale * w[i] * x[i], homogeneous_scale * w[i] * y[i], homogeneous_scale * w[i] * zz, homogeneous_scale * w[i]));
    }
  NurbsSurface s;
  s.raw() = ns;
  return s;
}

NurbsSurface FlatPatch(int kind) {
  const int n = kind == 0 ? 2 : 4;
  std::vector<Point3d> grid;
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < n; ++j) grid.push_back(Point3d(10.0 * i / (n - 1), 6.0 * j / (n - 1), 0.0));
  return NurbsSurface::FromControlGrid(grid, n, n, n - 1, n - 1);
}

// Four spans of degree 3 along one direction (control abscissae at the Greville points of the knots 0,0,0,0,1,2,3,4,4,4,4, so the
// coordinate along that direction is linear in the parameter), degree 1 across.
NurbsSurface FourSpanFlat(bool along_v) {
  const double greville[7] = {0.0, 1.0 / 3.0, 1.0, 2.0, 3.0, 11.0 / 3.0, 4.0};
  std::vector<Point3d> grid;
  if (!along_v) {
    for (int i = 0; i < 7; ++i)
      for (int j = 0; j < 2; ++j) grid.push_back(Point3d(10.0 * greville[i] / 4.0, 6.0 * j, 0.0));
    return NurbsSurface::FromControlGrid(grid, 7, 2, 3, 1);
  }
  for (int i = 0; i < 2; ++i)
    for (int j = 0; j < 7; ++j) grid.push_back(Point3d(10.0 * i, 6.0 * greville[j] / 4.0, 0.0));
  return NurbsSurface::FromControlGrid(grid, 2, 7, 1, 3);
}

// Half cylinder of radius 2 about the z axis from two rational quarter arcs (two spans of degree 2 along u), z from 0 to 5 along v.
NurbsSurface HalfCylinder() {
  ON_NurbsSurface ns;
  ns.Create(3, true, 3, 2, 5, 2);
  const double kn[6] = {0, 0, 1, 1, 2, 2};
  for (int i = 0; i < 6; ++i) ns.SetKnot(0, i, kn[i]);
  ns.SetKnot(1, 0, 0.0);
  ns.SetKnot(1, 1, 1.0);
  const double r = 2.0, h = std::sqrt(0.5);
  const double x[5] = {r, r, 0.0, -r, -r}, y[5] = {0.0, r, r, r, 0.0}, w[5] = {1.0, h, 1.0, h, 1.0};
  for (int i = 0; i < 5; ++i)
    for (int j = 0; j < 2; ++j) ns.SetCV(i, j, ON_4dPoint(w[i] * x[i], w[i] * y[i], w[i] * 5.0 * j, w[i]));
  NurbsSurface s;
  s.raw() = ns;
  return s;
}

Point3d At(const NurbsSurface& s, double fu, double fv) {
  const auto du = s.Domain(0), dv = s.Domain(1);
  return s.PointAt(du.min + fu * (du.max - du.min), dv.min + fv * (dv.max - dv.min));
}

}  // namespace

// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0040 c1 per direction, the point at normalised parameter s is the closed-form Moebius image k s / (1 + (k - 1) s) of the unmapped patch (flat patches and a rational cylinder)
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0040 c2 the other direction keeps its degree, control count and knots, and the geometry stays on the cylinder
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0040 c3 a shape factor of exactly 1 is a no-op, a non-positive or non-finite factor and a direction other than 0 and 1 are refused
D8_EXTRA_TEST(Sq28SplitGeoSurfaceReparameterizeRationalFollowsTheClosedFormMoebiusMapInEitherDirection) {
  for (const auto& c : sq28geo::kReparamCases) {
    const std::string tag = std::string(c.name) + ": ";
    const NurbsSurface src = c.kind == 2 ? QuarterCylinder() : c.kind == 3 ? FourSpanFlat(false) : c.kind == 4 ? HalfCylinder() : c.kind == 5 ? FourSpanFlat(true) : FlatPatch(c.kind);
    NurbsSurface out;
    const Result res = src.ReparameterizeRational(c.direction, c.k, out);
    d8test::Check(res == Result::Ok, (tag + "reparameterisation succeeds").c_str());
    if (res != Result::Ok) continue;
    double worst = 0.0, radius = 0.0;
    size_t idx = 0;
    for (const double s : c.s)
      for (const double t : {0.2, 0.8}) {
        const Point3d p = c.direction == 0 ? At(out, s, t) : At(out, t, s);
        worst = std::max(worst, p.DistanceTo(P3(c.points[idx++])));
        if (c.kind == 2 || c.kind == 4) radius = std::max(radius, std::fabs(std::hypot(p.x, p.y) - 2.0));
      }
    d8test::Check(worst < 1e-9, Msg(tag + "every sample is the oracle's point", worst).c_str());
    if (c.kind == 2 || c.kind == 4) d8test::Check(radius < 1e-9, Msg(tag + "the geometry is still the cylinder of radius 2", radius).c_str());
    const int other = 1 - c.direction;
    bool same = out.raw().Degree(other) == src.raw().Degree(other) && out.raw().CVCount(other) == src.raw().CVCount(other) && out.raw().KnotCount(other) == src.raw().KnotCount(other);
    for (int i = 0; same && i < src.raw().KnotCount(other); ++i) same = src.raw().Knot(other, i) == out.raw().Knot(other, i);
    d8test::Check(same, (tag + "the other direction is untouched").c_str());
    d8test::Check(out.raw().IsRational(), (tag + "a factor other than 1 makes the surface rational").c_str());
  }
  {
    // a periodic surface (a closed tube in u) is refused and `out` is left alone
    ON_NurbsSurface ns;
    ns.Create(3, false, 3, 2, 6, 2);
    ns.MakePeriodicUniformKnotVector(0, 1.0);
    ns.SetKnot(1, 0, 0.0);
    ns.SetKnot(1, 1, 1.0);
    for (int i = 0; i < 6; ++i)
      for (int j = 0; j < 2; ++j) ns.SetCV(i, j, ON_3dPoint(2.0 * std::cos((i % 4) * 1.5707963267948966), 2.0 * std::sin((i % 4) * 1.5707963267948966), double(j)));
    NurbsSurface tube;
    tube.raw() = ns;
    d8test::Check(tube.raw().IsPeriodic(0), "the fixture is periodic in u");
    NurbsSurface kept = FlatPatch(0);
    d8test::Check(tube.ReparameterizeRational(0, 2.0, kept) == Result::Failed, "a periodic direction is refused");
    d8test::Check(kept.raw().CVCount(0) == 2, "a refusal leaves the output untouched");
  }
  const NurbsSurface flat = FlatPatch(1);
  NurbsSurface out;
  d8test::Check(flat.ReparameterizeRational(0, 1.0, out) == Result::NoOpAlreadySatisfied, "a shape factor of exactly 1 is the no-op");
  const double bad[] = {0.0, -2.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()};
  for (const double k : bad) {
    bool threw = false;
    try {
      flat.ReparameterizeRational(0, k, out);
    } catch (const std::invalid_argument&) {
      threw = true;
    }
    d8test::Check(threw, ("a shape factor of " + std::to_string(k) + " is refused").c_str());
  }
  for (const int dir : {-1, 2}) {
    bool threw = false;
    try {
      flat.ReparameterizeRational(dir, 2.0, out);
    } catch (const std::invalid_argument&) {
      threw = true;
    }
    d8test::Check(threw, ("direction " + std::to_string(dir) + " is refused").c_str());
  }
}

// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0038 c1 the two halves of a rational quarter cylinder split in U or in V merge back into the closed-form cylinder
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0038 c2 the merged surface has the original domain in both directions
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0038 c3 a half written with every homogeneous coordinate doubled (the same arc in another weight scale) merges to the same cylinder
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0038 c4 an edge gap inside the tolerance (5e-7 against 1e-6) is accepted and one outside (3e-6) is refused with the first surface untouched, a larger tolerance accepts the second
D8_EXTRA_TEST(Sq28SplitGeoMergeSrfJoinsTheHalvesOfARationalCylinderAndHonoursTheEdgeTolerance) {
  const NurbsSurface whole = QuarterCylinder();
  for (const auto& c : sq28geo::kJoinCases) {
    const std::string tag = std::string(c.name) + ": ";
    const auto dom = whole.Domain(c.direction);
    NurbsSurface west, east;
    d8test::Check(whole.Split(c.direction, dom.min + c.fraction * (dom.max - dom.min), west, east) == Result::Ok, (tag + "split").c_str());
    for (const double scale : {1.0, 2.0}) {
      // the east half again, with every homogeneous coordinate (weights included) multiplied by `scale`
      NurbsSurface east_scaled = east;
      if (scale != 1.0) {
        ON_NurbsSurface& r = east_scaled.raw();
        for (int i = 0; i < r.CVCount(0); ++i)
          for (int j = 0; j < r.CVCount(1); ++j) {
            ON_4dPoint h;
            r.GetCV(i, j, h);
            r.SetCV(i, j, ON_4dPoint(scale * h.x, scale * h.y, scale * h.z, scale * h.w));
          }
      }
      NurbsSurface merged = west;
      const bool ok = merged.Join(east_scaled) == Result::Ok;
      d8test::Check(ok, (tag + (scale == 1.0 ? "halves join" : "weight-scaled half joins")).c_str());
      if (!ok) continue;
      double worst = 0.0;
      size_t idx = 0;
      for (int a = 0; a < 9; ++a)
        for (int b = 0; b < 9; ++b) worst = std::max(worst, At(merged, a / 8.0, b / 8.0).DistanceTo(P3(c.points[idx++])));
      d8test::Check(worst < 1e-9, Msg(tag + (scale == 1.0 ? "merged surface is the oracle's cylinder" : "weight-scaled merge is the oracle's cylinder"), worst).c_str());
      for (int d = 0; d < 2; ++d) {
        const auto m = merged.Domain(d), o = whole.Domain(d);
        d8test::Check(std::fabs(m.min - o.min) < 1e-12 && std::fabs(m.max - o.max) < 1e-12, (tag + "original domain restored").c_str());
      }
    }
  }
  // tolerance boundary on the shared edge: the east half of a split at 40 percent of U, lifted along the axis by a gap
  NurbsSurface west, east_ok, east_bad, east_big;
  const auto du = whole.Domain(0);
  const double cut = du.min + 0.4 * (du.max - du.min);
  NurbsSurface east_plain;
  d8test::Check(whole.Split(0, cut, west, east_plain) == Result::Ok, "split at 40 percent");
  const auto lifted = [&](double gap) {
    NurbsSurface e = east_plain;
    ON_NurbsSurface& r = e.raw();
    for (int i = 0; i < r.CVCount(0); ++i)
      for (int j = 0; j < r.CVCount(1); ++j) {
        ON_4dPoint h;
        r.GetCV(i, j, h);
        r.SetCV(i, j, ON_4dPoint(h.x, h.y, h.z + gap * h.w, h.w));
      }
    return e;
  };
  NurbsSurface inside = west;
  d8test::Check(inside.Join(lifted(5e-7)) == Result::Ok, "an edge gap of 5e-7 is inside the default tolerance of 1e-6");
  NurbsSurface outside = west;
  bool refused = false;
  try {
    refused = outside.Join(lifted(3e-6)) == Result::Failed;
  } catch (const std::exception&) {
    refused = true;
  }
  d8test::Check(refused, "an edge gap of 3e-6 is outside the default tolerance");
  d8test::Check(outside.raw().CVCount(0) == west.raw().CVCount(0) && outside.Domain(0).max == west.Domain(0).max && outside.Domain(1).max == west.Domain(1).max, "a refused join leaves the first surface unchanged");
  NurbsSurface wide = west;
  d8test::Check(wide.Join(lifted(3e-6), 1e-5) == Result::Ok, "the same gap is accepted with a tolerance of 1e-5");
}

// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0039 c1 the rebuilt surface has exactly the requested degrees and control counts, non-rational, over the source domain, with the clamped uniform knots
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0039 c2 its control net equals the oracle's tensor-product least-squares solution (pinned ends, 64 x 64 uniform samples)
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0039 c3 the reported deviation equals the oracle's measurement on the half-step grid of twice the sample density plus the boundary, and the four corners are kept
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0039 c4 a net that can represent the source reproduces it (deviation below 1e-9), invalid degrees, counts and sample counts are refused
D8_EXTRA_TEST(Sq28SplitGeoRebuildSurfaceGivesTheRequestedNetAndTheLeastSquaresFit) {
  for (const auto& c : sq28geo::kRebuildCases) {
    const std::string tag = std::string(c.name) + ": ";
    std::vector<Point3d> grid;
    for (const auto& g : c.grid) grid.push_back(P3(g));
    NurbsSurface src = NurbsSurface::FromControlGrid(grid, c.nu, c.nv, c.du, c.dv);
    src.raw().SetDomain(0, c.u0, c.u1);
    src.raw().SetDomain(1, c.v0, c.v1);
    NurbsSurface out;
    double dev = -1.0;
    const bool ok = src.Rebuild(c.cu, c.cv, c.pu, c.pv, out, &dev) == Result::Ok;
    d8test::Check(ok, (tag + "rebuild succeeds").c_str());
    if (!ok) continue;
    const ON_NurbsSurface& r = out.raw();
    d8test::Check(r.Degree(0) == c.pu && r.Degree(1) == c.pv && r.CVCount(0) == c.cu && r.CVCount(1) == c.cv && !r.IsRational(), (tag + "requested degrees and counts, non-rational").c_str());
    d8test::Check(std::fabs(src.Domain(0).min - c.u0) < 1e-12 && std::fabs(src.Domain(1).max - c.v1) < 1e-12, (tag + "the fixture has the moved source domain").c_str());
    d8test::Check(std::fabs(out.Domain(0).min - src.Domain(0).min) < 1e-12 && std::fabs(out.Domain(0).max - src.Domain(0).max) < 1e-12 &&
                      std::fabs(out.Domain(1).min - src.Domain(1).min) < 1e-12 && std::fabs(out.Domain(1).max - src.Domain(1).max) < 1e-12,
                  (tag + "both domains are kept").c_str());
    double wk = 0.0;
    for (int d = 0; d < 2; ++d) {
      const std::vector<double>& full = d == 0 ? c.knots_u : c.knots_v;
      d8test::Check(r.KnotCount(d) == static_cast<int>(full.size()) - 2, (tag + "knot count").c_str());
      for (int i = 0; i < r.KnotCount(d) && i + 1 < static_cast<int>(full.size()); ++i) wk = std::max(wk, std::fabs(r.Knot(d, i) - full[static_cast<size_t>(i) + 1]));
    }
    d8test::Check(wk < 1e-12, Msg(tag + "clamped uniform knots", wk).c_str());
    double wn = 0.0;
    for (int i = 0; i < c.cu; ++i)
      for (int j = 0; j < c.cv; ++j) {
        ON_3dPoint cv;
        r.GetCV(i, j, cv);
        wn = std::max(wn, cv.DistanceTo(ON_3dPoint(c.net[static_cast<size_t>(i * c.cv + j)].v[0], c.net[static_cast<size_t>(i * c.cv + j)].v[1], c.net[static_cast<size_t>(i * c.cv + j)].v[2])));
      }
    d8test::Check(wn < 1e-8, Msg(tag + "control net equals the oracle's least-squares solution", wn).c_str());
    d8test::Check(std::fabs(dev - c.deviation) < 1e-8, Msg(tag + "reported deviation equals the oracle's", std::fabs(dev - c.deviation)).c_str());
    double wc = 0.0;
    for (const double fu : {0.0, 1.0})
      for (const double fv : {0.0, 1.0}) wc = std::max(wc, At(out, fu, fv).DistanceTo(At(src, fu, fv)));
    d8test::Check(wc < 1e-9, Msg(tag + "the four corners are kept", wc).c_str());
    if (std::string(c.name).rfind("exact", 0) == 0) d8test::Check(dev < 1e-9, Msg(tag + "a net that can represent the source reproduces it", dev).c_str());
    else d8test::Check(dev > 1e-3, Msg(tag + "a lossy rebuild reports a real deviation", dev).c_str());
  }
  const NurbsSurface src = FlatPatch(1);
  NurbsSurface out;
  const auto throws = [&](int cu, int cv, int pu, int pv, int su, int sv) {
    try {
      src.Rebuild(cu, cv, pu, pv, out, nullptr, su, sv);
    } catch (const std::invalid_argument&) {
      return true;
    }
    return false;
  };
  d8test::Check(throws(5, 5, 0, 3, 64, 64), "degree 0 is refused");
  d8test::Check(throws(3, 5, 3, 3, 64, 64), "a count equal to the degree is refused");
  d8test::Check(!throws(4, 5, 3, 3, 64, 64), "a count one above the degree is accepted");
  d8test::Check(throws(5, 5, 3, 3, 4, 64), "fewer samples than control points in u is refused");
  d8test::Check(throws(5, 5, 3, 3, 64, 4), "fewer samples than control points in v is refused");
  d8test::Check(!throws(5, 5, 3, 3, 5, 5), "as many samples as control points is accepted");
}
