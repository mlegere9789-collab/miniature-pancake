// D8-REVIT-SYS-0097 (duct sizing criteria). Expected values: closed forms (continuity, hydraulic diameter, Hagen-Poiseuille in the laminar
// range) and a Colebrook friction factor solved here by BISECTION on the residual (the implementation iterates a fixed point), cross-checked
// by constants from a separate Python script (rho 1.204, mu 1.825e-5, eps 9e-5 m, Q 0.5 m3/s).
#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/sq17_bim_mep.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
const double kPi = 3.14159265358979323846;

bool Rel(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol * std::fabs(b); }

// Reference friction rate (Pa/m) of a duct: Dh = 4 A / P, Re = rho v Dh / mu, f = 64 / Re below 2300, else Colebrook by bisection of
// g(x) = x + 2 log10(eps / (3.7 Dh) + 2.51 x / Re) on x = 1 / sqrt(f), which is increasing in x.
double RefFriction(double q, double w, double h, bool round, const AirProps& air) {
  const double a = round ? kPi * w * w / 4.0 : w * h;
  const double per = round ? kPi * w : 2.0 * (w + h);
  const double dh = 4.0 * a / per, v = q / a, re = air.density * v * dh / air.viscosity;
  double f;
  if (re < 2300.0) {
    f = 64.0 / re;
  } else {
    double lo = 1.0, hi = 40.0;
    for (int i = 0; i < 200; ++i) {
      const double m = 0.5 * (lo + hi);
      if (m + 2.0 * std::log10(air.roughness / (3.7 * dh) + 2.51 * m / re) > 0) hi = m;
      else lo = m;
    }
    const double x = 0.5 * (lo + hi);
    f = 1.0 / (x * x);
  }
  return f / dh * air.density * v * v / 2.0;
}

std::vector<int> Idx(const DuctSizingResult& r) {
  std::vector<int> o;
  for (const DuctCandidate& c : r.sizes) o.push_back(c.index);
  return o;
}
}  // namespace

// Row statement: Set sizing criteria for a selected duct by friction, velocity or aspect ratio with tolerance sliders and size limits,
// list the sizes that qualify and apply a chosen one.
// Clauses: (1) the three criteria, each active or not, an inactive one never excludes; (2) criteria combine with AND; (3) the tolerance
// slider lets a limit be exceeded by that share, for each of the three criteria; (4) a value exactly at the limit qualifies; (5) size limits
// on width (diameter) and height, inclusive, round ducts ignore the height limits; (6) the list keeps the input order and reports velocity,
// friction rate and aspect ratio of each size; (7) laminar range 64/Re (Hagen-Poiseuille); (8) only a listed qualifying size can be applied;
// (9) bad input is refused.
// Candidates at Q = 0.5 m3/s (numbers from continuity and the bisection reference):
//   0 round 0.315: v 6.41592, 1.46260 Pa/m   1 round 0.4: v 3.97887, 0.452021   2 rect 0.5x0.3: v 3.33333, 0.353594, aspect 5/3
//   3 rect 0.4x0.2: v 6.25, 1.707685, aspect 2   4 rect 0.2x0.8 (tall): v 3.125, 0.381751, aspect 4   5 rect 0.3x0.3: v 5.55556, 1.188566
//   6 round 0.2: v 15.9155, 14.0851   7 round 0.5: v 2.54648, 0.152239
D8_EXTRA_TEST(Sq17DuctSizingCriteriaList) {
  const std::vector<DuctSize> sz = {{0.315, 0, true}, {0.4, 0, true}, {0.5, 0.3, false}, {0.4, 0.2, false}, {0.2, 0.8, false}, {0.3, 0.3, false}, {0.2, 0, true}, {0.5, 0, true}};
  const AirProps air;
  const double q = 0.5;
  // (6) no criterion active: all eight, in order, values from continuity / hydraulic diameter / the bisection reference.
  DuctCriteria none;
  DuctSizingResult all = QualifyingDuctSizes(q, sz, none);
  d8test::Check(all.ok && Idx(all) == std::vector<int>({0, 1, 2, 3, 4, 5, 6, 7}), "duct sizing: with no active criterion every size qualifies, in the order given");
  const double v_ref[8] = {6.41592111229611, 3.97887357729738, 10.0 / 3.0, 6.25, 3.125, 50.0 / 9.0, 15.9154943091895, 2.54647908947033};
  const double f_ref[8] = {1.46259780869101, 0.452020968345082, 0.353594292104273, 1.70768547920664, 0.381751413157096, 1.18856644443521, 14.0851172475976, 0.152238534373504};
  const double a_ref[8] = {1, 1, 5.0 / 3.0, 2, 4, 1, 1, 1};
  bool values = all.sizes.size() == 8;
  for (size_t i = 0; values && i < 8; ++i) {
    const DuctCandidate& c = all.sizes[i];
    values = Rel(c.velocity, v_ref[i], 1e-12) && Rel(c.friction, f_ref[i], 1e-9) && Rel(c.aspect, a_ref[i], 1e-12) && Rel(c.friction, RefFriction(q, sz[i].width, sz[i].height, sz[i].round, air), 1e-12);
  }
  d8test::Check(values, "duct sizing: velocity Q/A, aspect ratio and the friction rate match the closed forms and the Colebrook bisection for all eight sizes");

  // (1) velocity <= 4: sizes 1, 2, 4, 7.  (4) a limit equal to a size's velocity keeps it; just below drops it.
  DuctCriteria cv;
  cv.use_velocity = true;
  cv.max_velocity = 4.0;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cv)) == std::vector<int>({1, 2, 4, 7}), "duct sizing: velocity at most 4 m/s keeps sizes 1, 2, 4 and 7");
  cv.max_velocity = q / (0.5 * 0.3);
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cv)) == std::vector<int>({2, 4, 7}), "duct sizing: a velocity limit exactly equal to a size's velocity keeps that size");
  cv.max_velocity = q / (0.5 * 0.3) * (1.0 - 1e-9);
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cv)) == std::vector<int>({4, 7}), "duct sizing: a limit a hair below drops that size");
  // friction <= 0.4 Pa/m: sizes 2, 4, 7 (size 1 has 0.4520); and the boundary against the reference value.
  DuctCriteria cf;
  cf.use_friction = true;
  cf.max_friction = 0.4;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cf)) == std::vector<int>({2, 4, 7}), "duct sizing: friction at most 0.4 Pa/m keeps sizes 2, 4 and 7");
  cf.max_friction = all.sizes[2].friction;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cf)) == std::vector<int>({2, 7}), "duct sizing: a friction limit exactly equal to a size's friction rate keeps that size");
  cf.max_friction = f_ref[2] * 1.0001;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cf)) == std::vector<int>({2, 7}), "duct sizing: a friction limit 0.01 % above size 2 keeps it (size 4, 0.38175, is above)");
  cf.max_friction = f_ref[2] * 0.9999;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cf)) == std::vector<int>({7}), "duct sizing: a friction limit 0.01 % below size 2 drops it (and size 4, 0.38175, stays out as well)");
  // aspect <= 2: all but size 4; exactly 2 keeps size 3 and 1.999 drops it.
  DuctCriteria ca;
  ca.use_aspect = true;
  ca.max_aspect = 2.0;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, ca)) == std::vector<int>({0, 1, 2, 3, 5, 6, 7}), "duct sizing: aspect ratio at most 2 drops only the 0.2 x 0.8 duct (aspect 4, taller than wide); round ducts have aspect 1");
  ca.max_aspect = 1.999;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, ca)) == std::vector<int>({0, 1, 2, 5, 6, 7}), "duct sizing: aspect ratio at most 1.999 drops the 0.4 x 0.2 duct (aspect exactly 2)");

  // (3) tolerance slider: limit x (1 + tol), separately for the three criteria.
  cv.max_velocity = 3.0;
  cv.tolerance = 0.1;  // 3.3 m/s: size 2 has 3.3333 -> out, size 4 (3.125) and 7 in
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cv)) == std::vector<int>({4, 7}), "duct sizing: velocity limit 3 with tolerance 10 % allows 3.3 m/s: sizes 4 and 7");
  cv.tolerance = 0.12;  // 3.36
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cv)) == std::vector<int>({2, 4, 7}), "duct sizing: tolerance 12 % allows 3.36 m/s and brings size 2 in");
  cv.tolerance = 0.0;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cv)) == std::vector<int>({7}), "duct sizing: velocity limit 3 without tolerance keeps only size 7 (2.546 m/s; size 4 has 3.125)");
  cf.max_friction = 0.4;
  cf.tolerance = 0.10;  // 0.44 -> size 1 (0.452) still out
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cf)) == std::vector<int>({2, 4, 7}), "duct sizing: friction tolerance 10 % (0.44 Pa/m) does not yet admit 0.452");
  cf.tolerance = 0.15;  // 0.46
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cf)) == std::vector<int>({1, 2, 4, 7}), "duct sizing: friction tolerance 15 % (0.46 Pa/m) admits size 1 (0.452)");
  ca.max_aspect = 1.5;
  ca.tolerance = 0.1;  // 1.65: size 2 (1.6667) out
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, ca)) == std::vector<int>({0, 1, 5, 6, 7}), "duct sizing: aspect limit 1.5 with tolerance 10 % (1.65) admits only the square and round sizes");
  ca.tolerance = 0.12;  // 1.68
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, ca)) == std::vector<int>({0, 1, 2, 5, 6, 7}), "duct sizing: aspect tolerance 12 % (1.68) admits the 0.5 x 0.3 duct (1.667)");

  // (2) AND of all three: v <= 4, friction <= 0.4, aspect <= 2 -> sizes 2 and 7.
  DuctCriteria cb;
  cb.use_velocity = cb.use_friction = cb.use_aspect = true;
  cb.max_velocity = 4.0;
  cb.max_friction = 0.4;
  cb.max_aspect = 2.0;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, cb)) == std::vector<int>({2, 7}), "duct sizing: all three criteria together keep only sizes 2 and 7 (size 4 fails the aspect, size 1 the friction)");
  // (1) an inactive criterion with a restrictive value never excludes
  DuctCriteria off;
  off.max_velocity = 0.001;
  off.max_friction = 0.001;
  off.max_aspect = 1.0;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, off)).size() == 8, "duct sizing: limits that are not switched on exclude nothing");

  // (5) size limits, inclusive, heights apply to rectangular ducts only.
  DuctCriteria lim;
  lim.min_width = 0.3;
  lim.max_width = 0.5;
  lim.min_height = 0.3;
  lim.max_height = 0.3;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, lim)) == std::vector<int>({0, 1, 2, 5, 7}), "duct sizing: width 0.3 to 0.5 and height exactly 0.3 keep rounds 0, 1, 7 and rectangles 2, 5 (limits inclusive, round ducts ignore the height)");
  lim.min_width = 0.3000001;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, lim)) == std::vector<int>({0, 1, 2, 7}), "duct sizing: a minimum width just above 0.3 drops the 0.3 x 0.3 duct");
  lim.min_width = 0.3;
  lim.max_width = 0.4999999;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, lim)) == std::vector<int>({0, 1, 5}), "duct sizing: a maximum width just below 0.5 drops the 0.5 wide sizes");
  lim.max_width = 0.5;
  lim.min_height = 0.3000001;
  lim.max_height = 1.0;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, lim)) == std::vector<int>({0, 1, 7}), "duct sizing: a minimum height just above 0.3 drops both rectangles, the rounds stay");
  lim.min_height = 0.0;
  lim.max_height = 0.2999999;
  d8test::Check(Idx(QualifyingDuctSizes(q, sz, lim)) == std::vector<int>({0, 1, 3, 7}), "duct sizing: a maximum height just below 0.3 drops the 0.3 high rectangles but keeps the 0.4 x 0.2 duct");

  // (8) apply
  cv.max_velocity = 4.0;
  const DuctSizingResult lst = QualifyingDuctSizes(q, sz, cv);
  DuctSize d = {9, 9, true};
  d8test::Check(ApplyDuctSize(lst, 2, d) && d.width == 0.5 && d.height == 0.3 && !d.round, "duct sizing: a listed rectangular size is applied");
  d8test::Check(ApplyDuctSize(lst, 1, d) && d.width == 0.4 && d.round, "duct sizing: a listed round size is applied");
  d = {9, 9, true};
  d8test::Check(!ApplyDuctSize(lst, 0, d) && d.width == 9 && !ApplyDuctSize(lst, 99, d) && !ApplyDuctSize(lst, -1, d) && d.height == 9 && d.round, "duct sizing: a size that does not qualify, or an index outside the list, is not applied");

  // (7) laminar range: Hagen-Poiseuille dp/L = 32 mu v / D^2 (round), 32 mu v / Dh^2 with 64/Re for any section.
  const DuctSizingResult lam = QualifyingDuctSizes(0.002, {{0.4, 0, true}, {0.4, 0.2, false}}, none);
  const double v1 = 0.002 / (kPi * 0.04), dh2 = 2.0 * 0.4 * 0.2 / 0.6, v2 = 0.002 / 0.08;
  d8test::Check(lam.ok && lam.sizes.size() == 2 && Rel(lam.sizes[0].friction, 32.0 * 1.825e-5 * v1 / 0.16, 1e-12) && Rel(lam.sizes[1].friction, 32.0 * 1.825e-5 * v2 / (dh2 * dh2), 1e-12), "duct sizing: laminar flow uses the Hagen-Poiseuille friction rate 32 mu v / D^2");
  // transition at Re = 2300: Q for Re 2250 (round 0.4) is laminar 64/Re, for 2350 turbulent Colebrook.
  const double q1 = 0.01071442261943778, q2 = 0.011190619180301684;
  const DuctSizingResult tr1 = QualifyingDuctSizes(q1, {{0.4, 0, true}}, none), tr2 = QualifyingDuctSizes(q2, {{0.4, 0, true}}, none);
  d8test::Check(Rel(tr1.sizes[0].friction, 0.0003112087313122923, 1e-9) && Rel(tr2.sizes[0].friction, 0.0005626799588387795, 1e-9), "duct sizing: Re 2250 is laminar (0.000311 Pa/m), Re 2350 is turbulent (0.000563 Pa/m)");
  // air properties are inputs: smooth duct in a thinner gas (rho 1, mu 2e-5, eps 0) and a rougher duct (eps 2e-4)
  AirProps thin{1.0, 2.0e-5, 0.0}, rough{1.204, 1.825e-5, 2.0e-4};
  const DuctSizingResult ar = QualifyingDuctSizes(q, {{0.4, 0, true}, {0.5, 0.3, false}}, none, thin);
  d8test::Check(Rel(ar.sizes[0].friction, 0.3735802745878892, 1e-9) && Rel(ar.sizes[1].friction, 0.29463308696655194, 1e-9), "duct sizing: density, viscosity and roughness are used (0.37358 and 0.29463 Pa/m for a smooth duct with rho 1, mu 2e-5)");
  d8test::Check(Rel(QualifyingDuctSizes(q, {{0.4, 0, true}}, none, rough).sizes[0].friction, 0.48126685766065785, 1e-9) && QualifyingDuctSizes(q, {{0.4, 0, true}}, none, rough).sizes[0].friction > f_ref[1], "duct sizing: a rougher wall (0.2 mm) raises the friction rate to 0.48127 Pa/m");

  // (9) refusals
  DuctCriteria bad;
  bad.tolerance = -0.1;
  d8test::Check(!QualifyingDuctSizes(q, sz, bad).ok && !QualifyingDuctSizes(q, sz, bad).error.empty() && QualifyingDuctSizes(q, sz, bad).sizes.empty(), "duct sizing: a negative tolerance is refused with a message");
  d8test::Check(!QualifyingDuctSizes(0.0, sz, none).ok && !QualifyingDuctSizes(-1.0, sz, none).ok, "duct sizing: a flow of zero or below is refused");
  DuctCriteria b2;
  b2.use_velocity = true;
  b2.max_velocity = 0.0;
  DuctCriteria b3;
  b3.use_aspect = true;
  b3.max_aspect = 0.5;
  DuctCriteria b4;
  b4.use_friction = true;
  b4.max_friction = -1.0;
  d8test::Check(!QualifyingDuctSizes(q, sz, b2).ok && !QualifyingDuctSizes(q, sz, b3).ok && !QualifyingDuctSizes(q, sz, b4).ok, "duct sizing: an active limit of zero, an aspect limit below 1 or a negative friction limit is refused");
  d8test::Check(!QualifyingDuctSizes(q, sz, b2).error.empty() && QualifyingDuctSizes(q, sz, b3).sizes.empty() && !QualifyingDuctSizes(q, sz, b4).error.empty() && QualifyingDuctSizes(q, sz, b2).sizes.empty() && !QualifyingDuctSizes(0.0, sz, none).error.empty() && QualifyingDuctSizes(0.0, sz, none).sizes.empty() && !QualifyingDuctSizes(q, {{0.0, 0, true}}, none).error.empty(), "duct sizing: every refusal carries a message and an empty list");
  d8test::Check(!QualifyingDuctSizes(q, {{0.0, 0, true}}, none).ok && !QualifyingDuctSizes(q, {{0.4, 0.0, false}}, none).ok && QualifyingDuctSizes(q, {{0.4, 0.0, true}}, none).ok, "duct sizing: a zero width, or a zero height on a rectangle, is refused; a round duct needs no height");
  d8test::Check(QualifyingDuctSizes(q, {}, none).ok && QualifyingDuctSizes(q, {}, none).sizes.empty(), "duct sizing: an empty list of sizes gives an empty result");
  AirProps badAir{0.0, 1.8e-5, 1e-4};
  d8test::Check(!QualifyingDuctSizes(q, sz, none, badAir).ok, "duct sizing: a zero air density is refused");
}
