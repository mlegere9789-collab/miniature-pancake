// SQ21 bim, services rows: the elbow arc length refusal and the pressure loss report of duct and pipe systems. Expected values come from the
// Darcy-Weisbach equation with a separate friction-factor solver written in this file (bisection on the Colebrook-White equation, not the
// fixed-point loop of the kernel) and from the Hagen-Poiseuille closed form for laminar flow.
#include <cmath>
#include <limits>
#include <vector>

#include "dino8/kernel/sq13_bim.h"
#include "dino8/kernel/sq21_bim_mep.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace dino8::kernel::sq21;
using namespace dino8::kernel::sq13bim;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool NearRel(double a, double b, double rel) { return std::fabs(a - b) <= rel * std::max(std::fabs(a), std::fabs(b)); }

// Colebrook-White: 1/sqrt(f) + 2 log10(eps/(3.7 D) + 2.51/(Re sqrt(f))) = 0. The left side falls as f grows, so bisect.
double ReferenceFriction(double re, double rel_rough) {
  double lo = 1e-4, hi = 1.0;
  for (int i = 0; i < 200; ++i) {
    const double mid = 0.5 * (lo + hi);
    const double g = 1.0 / std::sqrt(mid) + 2.0 * std::log10(rel_rough / 3.7 + 2.51 / (re * std::sqrt(mid)));
    (g > 0 ? lo : hi) = mid;
  }
  return 0.5 * (lo + hi);
}

struct Ref {
  double v, re, f, friction, fitting;
};
Ref ReferenceSection(const LossSection& s, double rho, double mu) {
  const double pi = 3.14159265358979323846;
  const bool rect = s.width > 0;
  const double area = rect ? s.width * s.height : pi * s.diameter * s.diameter / 4.0;
  const double dh = rect ? 2.0 * s.width * s.height / (s.width + s.height) : s.diameter;
  Ref r;
  r.v = s.flow / area;
  r.re = rho * r.v * dh / mu;
  r.f = r.re < 2300.0 ? 64.0 / r.re : ReferenceFriction(r.re, s.roughness / dh);
  const double dyn = 0.5 * rho * r.v * r.v;
  r.friction = r.f * s.length / dh * dyn;
  r.fitting = s.sum_k * dyn;
  return r;
}

LossSection Round(int parent, double q, double d, double len, double k, double rough) {
  LossSection s;
  s.parent = parent; s.flow = q; s.diameter = d; s.length = len; s.sum_k = k; s.roughness = rough;
  return s;
}
LossSection Rect(int parent, double q, double w, double h, double len, double k, double rough) {
  LossSection s;
  s.parent = parent; s.flow = q; s.width = w; s.height = h; s.length = len; s.sum_k = k; s.roughness = rough;
  return s;
}

// Checks every section of a report against the reference and every path against the sums of its sections.
int CheckReport(const std::vector<LossSection>& sec, const bim3::Fluid& fl, const PressureLossReport& rep, const std::vector<std::vector<int>>& want_paths, int want_critical) {
  int bad = 0;
  if (!rep.ok || rep.sections.size() != sec.size()) return 1000;
  std::vector<double> total(sec.size());
  for (size_t i = 0; i < sec.size(); ++i) {
    const Ref r = ReferenceSection(sec[i], fl.rho, fl.mu);
    const SectionLossBreakdown& b = rep.sections[i];
    total[i] = r.friction + r.fitting;
    if (!NearRel(b.velocity, r.v, 1e-12) || !NearRel(b.reynolds, r.re, 1e-12) || !NearRel(b.friction_factor, r.f, 1e-9)) ++bad;
    if (!NearRel(b.friction_loss, r.friction, 1e-9) || !NearRel(b.fitting_loss, r.fitting, 1e-12) || !NearRel(b.total, r.friction + r.fitting, 1e-9)) ++bad;
  }
  if (rep.paths.size() != want_paths.size()) return bad + 1000;
  for (size_t p = 0; p < want_paths.size(); ++p) {
    if (rep.paths[p].sections != want_paths[p]) ++bad;
    double fr = 0, fi = 0;
    for (int k : want_paths[p]) {
      const Ref r = ReferenceSection(sec[static_cast<size_t>(k)], fl.rho, fl.mu);
      fr += r.friction;
      fi += r.fitting;
    }
    if (!NearRel(rep.paths[p].friction, fr, 1e-9) || !NearRel(rep.paths[p].fittings, fi, 1e-12) || !NearRel(rep.paths[p].total, fr + fi, 1e-9)) ++bad;
  }
  if (rep.critical != want_critical) ++bad;
  return bad;
}

}  // namespace

// D8-ARCHICAD-SPLIT-9601: the elbow arc length for a turn outside (0, 180) degrees is refused (no length, the value -1) in the same way as the
// elbow tangent length and the transition length.
// Diameter 0.2, bend factor 1.5: centre radius R = 0.3; arc = R x turn x pi / 180: 90 deg -> 0.4712389, 179 deg -> 0.9372418, 0.001 deg ->
// 5.2359878e-6. Diameter 0.5 x factor 2: R = 1, 60 deg -> pi / 3 = 1.0471976. Refused: 0, any negative turn, 180 and anything above,
// not-a-number, infinity. The refused set equals the refused set of the tangent length on a grid from -90 to 360 degrees.
D8_EXTRA_TEST(Sq21ElbowArcLengthRefusesTurnsOutsideZeroTo180) {
  d8test::Check(Near(ElbowArcLength(0.2, 1.5, 90.0), 0.47123889803846897) && Near(ElbowArcLength(0.2, 1.5, 45.0), 0.23561944901923448), "arc of 90 and 45 degree turns: R x angle");
  d8test::Check(Near(ElbowArcLength(0.2, 1.5, 179.0), 0.9372418083209548, 1e-12), "179 degrees is the longest turn still given: 0.93724181");
  d8test::Check(Near(ElbowArcLength(0.2, 1.5, 179.999), 0.9424725600891819, 1e-12) && ElbowArcLength(0.2, 1.5, 179.999) > 0.94, "179.999 degrees is still given");
  d8test::Check(Near(ElbowArcLength(0.2, 1.5, 0.001), 5.235987755982988e-6, 1e-18) && ElbowArcLength(0.2, 1.5, 0.001) > 0.0, "0.001 degrees is given and positive");
  d8test::Check(Near(ElbowArcLength(0.5, 2.0, 60.0), 1.0471975511965976), "diameter 0.5, factor 2, 60 degrees: pi / 3");
  const double refused[] = {0.0, -0.001, -10.0, -180.0, 180.0, 180.001, 270.0, 360.0, 720.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
  bool all = true;
  for (double t : refused) all = all && ElbowArcLength(0.2, 1.5, t) == -1.0;
  d8test::Check(all, "turns of 0, negative, 180 or more, NaN and infinity all give -1");
  d8test::Check(ElbowArcLength(0.5, 2.0, 0.0) == -1.0 && ElbowArcLength(0.5, 2.0, 180.0) == -1.0, "the refusal does not depend on the diameter and the bend factor");
  int mismatch = 0, inside = 0;
  for (int k = -360; k <= 1440; ++k) {
    const double t = k * 0.25;
    const bool want = t > 0.0 && t < 180.0;
    inside += want ? 1 : 0;
    if ((ElbowArcLength(0.2, 1.5, t) != -1.0) != want) ++mismatch;
    if ((ElbowArcLength(0.2, 1.5, t) != -1.0) != (ElbowTangentLength(0.2, 1.5, t) != -1.0)) ++mismatch;
    if (want && !Near(ElbowArcLength(0.2, 1.5, t), 0.3 * t * 3.14159265358979323846 / 180.0, 1e-12)) ++mismatch;
  }
  d8test::Check(mismatch == 0 && inside == 719, "grid of turns -90 to 360 in steps of 0.25: refused exactly outside (0, 180), same set as the tangent length");
  d8test::Check(ElbowTangentLength(0.2, 1.5, 180.0) == -1.0 && TransitionLength(0.2, 0.3, 180.0) == -1.0, "the tangent length and the transition length keep refusing 180 degrees");
}

// D8-REVIT-ANALYZE-0016: report duct pressure loss per path with per-section and fitting breakdown.
// Air rho 1.2, mu 1.8e-5, roughness 9e-5 m. Sections: S0 round 0.4 m, 0.5 m3/s, 10 m, K 0.3 (first); S1 rectangular 0.3 x 0.2 m (area 0.06,
// hydraulic diameter 2 w h / (w + h) = 0.24), 0.2 m3/s, 6 m, K 1.2 after S0; S2 round 0.25 m, 0.3 m3/s, 8 m, K 0.5 after S0; S3 round 0.2 m,
// 0.15 m3/s, 4 m, K 0.8 after S2; S4 a separate system, round 0.05 m, 1e-5 m3/s, 2 m, K 1. Per section: v = Q / A, Re = rho v D / mu,
// friction loss f L / D x rho v^2 / 2 with f from Colebrook-White (64 / Re when Re < 2300), fitting loss K rho v^2 / 2. S0: v = 3.97887,
// dynamic pressure 9.49886 Pa, fitting loss 0.3 x 9.49886 = 2.84966 Pa. S4 is laminar (Re 16.98): the loss over 2 m is the Hagen-Poiseuille
// value 128 mu L Q / (pi D^4) = 0.0023468351 Pa. Paths: S0-S1, S0-S2-S3 and S4; the critical path is the largest total (S0-S2-S3).
D8_EXTRA_TEST(Sq21DuctPressureLossReportPerPathWithFittingBreakdown) {
  bim3::Fluid air;
  air.rho = 1.2; air.mu = 1.8e-5;
  const double rough = 9e-5;
  const std::vector<LossSection> sec = {Round(-1, 0.5, 0.4, 10, 0.3, rough), Rect(0, 0.2, 0.3, 0.2, 6, 1.2, rough), Round(0, 0.3, 0.25, 8, 0.5, rough),
                                        Round(2, 0.15, 0.2, 4, 0.8, rough), Round(-1, 1e-5, 0.05, 2, 1.0, rough)};
  const PressureLossReport rep = BuildPressureLossReport(sec, air);
  d8test::Check(rep.ok && rep.sections.size() == 5 && rep.paths.size() == 3, "five sections, three paths");
  d8test::Check(CheckReport(sec, air, rep, {{0, 1}, {0, 2, 3}, {4}}, 1) == 0, "every section and path equals the reference; the critical path is the second");
  d8test::Check(rep.ok && Near(rep.sections[0].velocity, 3.9788735772973833, 1e-9) && Near(rep.sections[0].fitting_loss, 2.8496582899407494, 1e-9), "S0: velocity 3.97887 m/s, fitting loss 2.84966 Pa");
  d8test::Check(rep.ok && Near(rep.sections[1].velocity, 0.2 / 0.06, 1e-12) && Near(rep.sections[1].fitting_loss, 8.0, 1e-9), "S1: rectangular, velocity from the free area 0.06, fitting loss 1.2 x 0.6 x 3.3333^2 = 8.0 Pa");
  d8test::Check(rep.ok && Near(rep.sections[4].friction_loss, 0.002346835128855852, 1e-14) && Near(rep.sections[4].friction_factor, 64.0 / rep.sections[4].reynolds, 1e-12), "S4 laminar: the Hagen-Poiseuille loss 0.0023468 Pa");
  d8test::Check(rep.ok && rep.paths[0].total > 18.9 && rep.paths[0].total < 19.1 && rep.paths[1].total > 49.4 && rep.paths[1].total < 49.6 && rep.paths[2].total < 0.01, "path totals about 19.0, 49.5 and 0.0024 Pa");
  d8test::Check(rep.ok && Near(rep.paths[0].total, rep.paths[0].friction + rep.paths[0].fittings, 1e-12) && Near(rep.paths[1].fittings, 2.8496582899407494 + 11.205312341373418 + 10.942687833372478, 1e-8), "a path total is its friction plus its fitting loss; S0, S2 and S3 give 25.0 Pa of fittings");
  // two identical branches: the first path is the critical one
  const std::vector<LossSection> twin = {Round(-1, 0.4, 0.3, 5, 0.2, rough), Round(0, 0.2, 0.2, 7, 0.9, rough), Round(0, 0.2, 0.2, 7, 0.9, rough)};
  const PressureLossReport tr = BuildPressureLossReport(twin, air);
  d8test::Check(tr.ok && tr.paths.size() == 2 && Near(tr.paths[0].total, tr.paths[1].total, 1e-12) && tr.critical == 0, "equal totals: the first path is the critical one");
  // one section alone, K 0: no fitting loss, the path is that section
  const PressureLossReport one = BuildPressureLossReport({Round(-1, 0.5, 0.4, 10, 0.0, rough)}, air);
  d8test::Check(one.ok && one.paths.size() == 1 && one.critical == 0 && one.paths[0].sections == std::vector<int>({0}) && one.paths[0].fittings == 0.0 && one.sections[0].fitting_loss == 0.0 && Near(one.paths[0].total, 4.497536246611871, 1e-8), "one section without fittings: loss 4.4975 Pa");
  d8test::Check(Near(BuildPressureLossReport({Round(-1, 0.5, 0.4, 0.0, 0.3, rough)}, air).paths[0].friction, 0.0, 0.0), "a section of no length has no friction loss");
  // refusals, one defect each
  const std::vector<LossSection> ok2 = {Round(-1, 0.5, 0.4, 10, 0.3, rough), Round(0, 0.2, 0.2, 5, 0.5, rough)};
  d8test::Check(BuildPressureLossReport(ok2, air).ok, "reference system is valid");
  std::vector<LossSection> bad;
  bad = ok2; bad[1].parent = 1;
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "a section upstream of itself is refused");
  bad = ok2; bad[0].parent = 1;
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "a section upstream of a later one is refused");
  bad = ok2; bad[1].parent = -2;
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "a parent index below -1 is refused");
  bad = ok2; bad[1].flow = 0;
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "no flow: refused");
  bad = ok2; bad[1].length = -1;
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "a negative length: refused");
  bad = ok2; bad[1].roughness = -1e-5;
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "a negative roughness: refused");
  bad = ok2; bad[1].sum_k = -0.1;
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "a negative loss coefficient: refused");
  bad = ok2; bad[1].diameter = 0;
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "a round section without diameter: refused");
  bad = ok2; bad[1] = Rect(0, 0.2, 0.3, 0.0, 5, 0.5, rough);
  d8test::Check(!BuildPressureLossReport(bad, air).ok, "a rectangular section without height: refused");
  bim3::Fluid f0 = air; f0.rho = 0;
  bim3::Fluid f1 = air; f1.mu = 0;
  d8test::Check(!BuildPressureLossReport(ok2, f0).ok && !BuildPressureLossReport(ok2, f1).ok && !BuildPressureLossReport({}, air).ok, "no density, no viscosity, no sections: refused");
}

// D8-REVIT-ANALYZE-0017: report pipe pressure loss per path with section breakdown including fittings.
// Water rho 998.2, mu 1.002e-3, roughness 4.5e-5 m. P0 round 0.08 m, 0.004 m3/s, 25 m, K 1.5 (first); P1 0.065 m, 0.0025 m3/s, 12 m, K 2.0 after
// P0; P2 0.05 m, 0.0015 m3/s, 30 m, K 0.9 after P0; P3 0.065 m, 0.0025 m3/s, 3 m, K 10 (a valve) after P1; P4 a separate loop, 0.01 m,
// 1e-5 m3/s, 5 m, K 0.5. P0: v = 0.795775 m/s, dynamic pressure 316.06 Pa, fittings 1.5 x 316.06 = 474.09 Pa. P4 is laminar (Re 1268):
// 128 mu L Q / (pi D^4) = 204.1258 Pa. Paths: P0-P2 (7224.9 Pa), P0-P1-P3 (7557.3 Pa, critical), P4.
D8_EXTRA_TEST(Sq21PipePressureLossReportPerPathWithFittingBreakdown) {
  bim3::Fluid water;
  water.rho = 998.2; water.mu = 1.002e-3;
  const double rough = 4.5e-5;
  const std::vector<LossSection> sec = {Round(-1, 0.004, 0.08, 25, 1.5, rough), Round(0, 0.0025, 0.065, 12, 2.0, rough), Round(0, 0.0015, 0.05, 30, 0.9, rough),
                                        Round(1, 0.0025, 0.065, 3, 10.0, rough), Round(-1, 1e-5, 0.01, 5, 0.5, rough)};
  const PressureLossReport rep = BuildPressureLossReport(sec, water);
  d8test::Check(rep.ok && rep.sections.size() == 5 && rep.paths.size() == 3, "five sections, three paths");
  d8test::Check(CheckReport(sec, water, rep, {{0, 2}, {0, 1, 3}, {4}}, 1) == 0, "every section and path equals the reference; the critical path is P0-P1-P3");
  d8test::Check(rep.ok && Near(rep.sections[0].velocity, 0.7957747154594768, 1e-9) && Near(rep.sections[0].fitting_loss, 474.0881508364762, 1e-6) && Near(rep.sections[0].friction_loss, 2164.6632733665338, 1e-4), "P0: velocity 0.79577 m/s, fittings 474.09 Pa, friction 2164.7 Pa");
  d8test::Check(rep.ok && Near(rep.sections[4].friction_loss, 204.12576381194134, 1e-9) && Near(rep.sections[4].reynolds, 1268.4108917710976, 1e-6), "P4 laminar: Re 1268.4, Hagen-Poiseuille loss 204.126 Pa");
  d8test::Check(rep.ok && Near(rep.sections[3].fitting_loss, 2832.9205703380567, 1e-6) && rep.sections[3].fitting_loss > rep.sections[3].friction_loss, "P3: the valve dominates: 2832.9 Pa of fittings against 303.8 Pa of friction");
  d8test::Check(rep.ok && Near(rep.paths[0].total, 7224.9, 0.1) && Near(rep.paths[1].total, 7557.3, 0.1) && Near(rep.paths[2].total, 208.17, 0.01), "path totals 7224.9, 7557.3 and 208.17 Pa");
  d8test::Check(rep.ok && rep.paths[1].sections == std::vector<int>({0, 1, 3}) && Near(rep.paths[1].friction, 2164.6632733665338 + 1215.2271393376457 + 303.8067848344114, 1e-4) && Near(rep.paths[1].fittings, 474.0881508364762 + 566.5841140676114 + 2832.9205703380567, 1e-5), "the critical path lists its sections root first and sums friction and fittings separately");
  // raising the valve coefficient moves the critical path; lowering the flow of the branch lowers the loss
  std::vector<LossSection> alt = sec;
  alt[2].sum_k = 40.0;  // a closed-down valve on the P2 branch
  const PressureLossReport r2 = BuildPressureLossReport(alt, water);
  d8test::Check(r2.ok && r2.critical == 0 && CheckReport(alt, water, r2, {{0, 2}, {0, 1, 3}, {4}}, 0) == 0, "K = 40 on P2 makes P0-P2 the critical path");
  alt = sec;
  alt[3].flow = 0.001;
  const PressureLossReport r3 = BuildPressureLossReport(alt, water);
  d8test::Check(r3.ok && r3.paths[1].total < rep.paths[1].total && r3.critical == 0 && CheckReport(alt, water, r3, {{0, 2}, {0, 1, 3}, {4}}, 0) == 0, "less flow in P3: its loss falls and the critical path changes");
  const bim3::Fluid hot{971.8, 3.55e-4};  // water at 80 C
  const PressureLossReport r4 = BuildPressureLossReport(sec, hot);
  d8test::Check(r4.ok && CheckReport(sec, hot, r4, {{0, 2}, {0, 1, 3}, {4}}, 1) == 0 && r4.paths[1].total != rep.paths[1].total, "hot water: another density and viscosity give another report, equal to the reference");
  d8test::Check(!BuildPressureLossReport(sec, bim3::Fluid{-1.0, 1e-3}).ok, "a negative density is refused");
  // refusals, one defect each, on a two-section pipe
  const std::vector<LossSection> ok2 = {Round(-1, 0.004, 0.08, 25, 1.5, rough), Round(0, 0.0025, 0.065, 12, 2.0, rough)};
  d8test::Check(BuildPressureLossReport(ok2, water).ok, "two sections: valid");
  std::vector<LossSection> bad = ok2;
  bad[1].parent = 1;
  d8test::Check(!BuildPressureLossReport(bad, water).ok, "a pipe section upstream of itself: refused");
  bad = ok2; bad[1].parent = 2;
  d8test::Check(!BuildPressureLossReport(bad, water).ok, "a pipe section upstream of a later one: refused");
  bad = ok2; bad[1].parent = -2;
  d8test::Check(!BuildPressureLossReport(bad, water).ok, "a parent below -1: refused");
  bad = ok2; bad[1].parent = -1;
  d8test::Check(BuildPressureLossReport(bad, water).ok && BuildPressureLossReport(bad, water).paths.size() == 2, "a second first section (parent -1) is a second system with its own path");
  bad = ok2; bad[1].flow = 0;
  d8test::Check(!BuildPressureLossReport(bad, water).ok, "no flow: refused");
  bad = ok2; bad[1].length = -1;
  d8test::Check(!BuildPressureLossReport(bad, water).ok, "a negative length: refused");
  bad = ok2; bad[1].roughness = -1e-6;
  d8test::Check(!BuildPressureLossReport(bad, water).ok, "a negative roughness: refused");
  bad = ok2; bad[1].sum_k = -0.1;
  d8test::Check(!BuildPressureLossReport(bad, water).ok, "a negative loss coefficient: refused");
  bad = ok2; bad[1].sum_k = 0.0; bad[1].roughness = 0.0; bad[1].length = 0.0;
  d8test::Check(BuildPressureLossReport(bad, water).ok && BuildPressureLossReport(bad, water).sections[1].total == 0.0, "no fittings, a smooth pipe of no length: valid, no loss");
  bad = ok2; bad[1].diameter = 0;
  d8test::Check(!BuildPressureLossReport(bad, water).ok, "a pipe without diameter: refused");
  bim3::Fluid f1 = water; f1.mu = 0;
  bim3::Fluid f0 = water; f0.rho = 0;
  d8test::Check(!BuildPressureLossReport(ok2, f0).ok && !BuildPressureLossReport(ok2, f1).ok && !BuildPressureLossReport({}, water).ok, "no density, no viscosity, no sections: refused");
  d8test::Check(BuildPressureLossReport(ok2, water).ok && BuildPressureLossReport(ok2, water).critical == 0 && BuildPressureLossReport(ok2, water).paths.size() == 1 && BuildPressureLossReport(ok2, water).paths[0].sections == std::vector<int>({0, 1}), "the valid two-section pipe: one path through both sections");
}
