// SQ24 bim: wind (include/dino8/kernel/sq24_bim_wind.h, src/sq24_bim_wind.cpp):
//   D8-GH-EDDY3D-5554 external wind pressure on a facade opening by EN 1991-1-4 and the airflow it drives,
//   D8-GH-EDDY3D-5522 atmospheric boundary layer inlet profile and unit flow vector per wind direction,
//   D8-GH-EDDY3D-5521 direction sectors (frequency, mean speed, histogram, Weibull fit) and terrain speed adjustment,
//   D8-GH-EDDY3D-5511 per-sector and per-season Weibull statistics with sector probability and calm share (from sample arrays).
// Expected values were worked out outside the program from the published closed forms (EN 1991-1-4 section 4: kr = 0.19 (z0/0.05)^0.07,
// cr = kr ln(z/z0), vm = cr vb, Iv = 1/ln(z/z0), qp = (1 + 7 Iv) rho/2 vm^2, rho 1.25; Q = Cd A sqrt(2 dp / rho); log-law inlet
// u* = kappa Uref / ln((zref + z0)/z0)) with a separate calculation and entered here as decimal literals. Weibull fits are checked against the
// likelihood equations evaluated by loops in this file and against samples drawn at the quantiles of a known Weibull distribution.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq24_bim_wind.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Rel(double a, double b, double rel = 1e-9) { return std::fabs(a - b) <= rel * std::fmax(std::fabs(b), 1e-300); }
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// Clauses (5554): terrain categories 0..IV (z0 0.003 0.01 0.05 0.3 1.0; zmin 1 1 2 5 10); kr; cr; heights below zmin use zmin; above 200 m refused; cdir and
// cseason scale vb; mean velocity; turbulence intensity; peak pressure qp; we = qp cpe; wi = qp cpi; airflow sign (inward positive) and zero at dp = 0; refusals.
// Values: cat II, z = 10: cr 0.19 ln 200 = 1.0066803; vm (vb 26) 26.173688; Iv 0.18873917; qp 993.84254. Cat III z = 20: kr 0.21538933, cr 0.90457167, qp 921.93536.
// Cat IV z = 1 (below zmin 10): cr at 10 m = 0.53956204, qp (vb 30) 661.59661. Cat 0, z = 50, vb 24: qp 1424.7406. Cat I, z = 200, vb 22: qp 1459.2888.
// Opening: cpe 0.8, cpi -0.3, A 0.5 m2: dp = 1.1 qp = 1093.22679 Pa, Q = 0.61 x 0.5 x sqrt(2 dp / 1.25) = 12.756013 m3/s; cpe -0.5, cpi 0.2: dp -695.68977, Q -10.175778.
D8_EXTRA_TEST(Sq24WindEn1991FacadeOpening) {
  double z0 = 0, zmin = 0;
  const double z0s[5] = {0.003, 0.01, 0.05, 0.3, 1.0};
  const double zms[5] = {1, 1, 2, 5, 10};
  bool cats = true;
  for (int c = 0; c < 5; ++c) cats = cats && TerrainCategoryParams(c, z0, zmin) && z0 == z0s[c] && zmin == zms[c];
  d8test::Check(cats && !TerrainCategoryParams(5, z0, zmin) && !TerrainCategoryParams(-1, z0, zmin), "wind: terrain categories 0, I, II, III, IV have z0 0.003 .. 1.0 and zmin 1 .. 10; 5 and -1 are refused");
  d8test::Check(Rel(TerrainFactorKr(0.003), 0.1560357772010514) && Rel(TerrainFactorKr(0.01), 0.169756221765776) && Rel(TerrainFactorKr(0.05), 0.19) && Rel(TerrainFactorKr(0.3), 0.21538933156341294) && Rel(TerrainFactorKr(1.0), 0.23432881734391497), "wind: kr = 0.19 (z0 / 0.05)^0.07 for the five categories");
  d8test::Check(Rel(RoughnessFactorCr(10, 0.05, 2), 1.0066802996441269) && Rel(RoughnessFactorCr(20, 0.3, 5), 0.9045716694880286) && Rel(RoughnessFactorCr(50, 0.003, 1), 1.516849691446063), "wind: cr(10 m, cat II) 1.00668, cr(20 m, cat III) 0.90457, cr(50 m, cat 0) 1.51685");
  d8test::Check(Rel(RoughnessFactorCr(1, 1.0, 10), 0.5395620416750233) && Rel(RoughnessFactorCr(1, 1.0, 10), RoughnessFactorCr(10, 1.0, 10)) && RoughnessFactorCr(1, 1.0, 10) != RoughnessFactorCr(2, 1.0, 1), "wind: below zmin the roughness factor is that at zmin (cat IV, 1 m = 10 m: 0.53956)");
  d8test::Check(std::isnan(RoughnessFactorCr(200.01, 0.05, 2)) && !std::isnan(RoughnessFactorCr(200.0, 0.05, 2)) && std::isnan(RoughnessFactorCr(0.0, 0.05, 2)) && std::isnan(RoughnessFactorCr(-3.0, 0.05, 2)) && std::isnan(RoughnessFactorCr(10.0, 0.0, 2)), "wind: heights above 200 m, zero or negative, and z0 = 0 are refused (NaN)");
  d8test::Check(Rel(BasicWindVelocity(26.0, 0.85, 0.9), 19.89) && Rel(BasicWindVelocity(26.0), 26.0) && Rel(BasicWindVelocity(26.0, 1.0, 0.5), 13.0) && Rel(BasicWindVelocity(26.0, 0.5, 1.0), 13.0), "wind: vb = cdir cseason vb0 (26 x 0.85 x 0.9 = 19.89)");
  d8test::Check(Rel(MeanWindVelocity(26, 10, 0.05, 2), 26.173687790747298) && Rel(MeanWindVelocity(26, 10, 0.05, 2, 1.1), 1.1 * 26.173687790747298), "wind: vm = cr co vb (26.17369; with co 1.1 it scales)");
  d8test::Check(Rel(TurbulenceIntensity(10, 0.05, 2), 0.18873916581775485) && Rel(TurbulenceIntensity(1, 1.0, 10), 0.43429448190325176) && Rel(TurbulenceIntensity(10, 0.05, 2, 1.0, 2.0), 2.0 * 0.18873916581775485) && Rel(TurbulenceIntensity(10, 0.05, 2, 2.0, 1.0), 0.18873916581775485 / 2.0), "wind: Iv = ki / (co ln(z / z0)) (0.188739; 0.434294 below zmin of cat IV)");
  d8test::Check(Rel(PeakVelocityPressure(26, 10, 0.05, 2), 993.8425352322222) && Rel(PeakVelocityPressure(26, 20, 0.3, 5), 921.935355482938) && Rel(PeakVelocityPressure(30, 1, 1.0, 10), 661.596605202462) && Rel(PeakVelocityPressure(24, 50, 0.003, 1), 1424.7405827833488) && Rel(PeakVelocityPressure(22, 200, 0.01, 1), 1459.2888309203568), "wind: qp 993.84 / 921.94 / 661.60 / 1424.74 / 1459.29 Pa for the five reference cases");
  d8test::Check(Rel(PeakVelocityPressure(26, 10, 0.05, 2, 1.0), 993.8425352322222 * 0.8) && Rel(PeakVelocityPressure(19.89, 10, 0.05, 2), 581.6214976812771), "wind: qp is proportional to the air density (1.0 gives 0.8 of the 1.25 value) and to vb squared (19.89 gives 581.62)");
  d8test::Check(Rel(SurfacePressure(993.8425352322222, 0.8), 795.0740281857778) && Rel(SurfacePressure(993.8425352322222, -0.3), -298.15276056966667), "wind: pressure is qp times the coefficient (we 795.07, wi -298.15)");
  const FacadeOpeningWind f = FacadeOpeningWindLoad(26.0, 2, 10.0, 0.8, -0.3, 0.5);
  d8test::Check(f.ok && Rel(f.vb, 26.0) && Rel(f.cr, 1.0066802996441269) && Rel(f.vm, 26.173687790747298) && Rel(f.iv, 0.18873916581775485) && Rel(f.qp, 993.8425352322222), "wind: the facade chain gives vb 26, cr 1.00668, vm 26.1737, Iv 0.18874, qp 993.84");
  d8test::Check(Rel(f.we, 795.0740281857778) && Rel(f.wi, -298.15276056966667) && Rel(f.dp, 1093.2267887554444) && Rel(f.flow, 12.756013297200672), "wind: we 795.07 Pa, wi -298.15 Pa, dp 1093.23 Pa, inward flow 12.756 m3/s");
  const FacadeOpeningWind o = FacadeOpeningWindLoad(26.0, 2, 10.0, -0.5, 0.2, 0.5);
  d8test::Check(o.ok && Rel(o.dp, -695.6897746625555) && Rel(o.flow, -10.175778400730568), "wind: suction on the opening (cpe -0.5, cpi 0.2) drives the air outward: dp -695.69 Pa, flow -10.1758 m3/s");
  const FacadeOpeningWind e = FacadeOpeningWindLoad(26.0, 2, 10.0, 0.3, 0.3, 0.5);
  d8test::Check(e.ok && e.flow == 0.0 && e.dp == 0.0, "wind: equal external and internal pressure gives no flow");
  const FacadeOpeningWind d = FacadeOpeningWindLoad(26.0, 2, 10.0, 0.8, -0.3, 0.5, 0.85, 0.9);
  d8test::Check(d.ok && Rel(d.vb, 19.89) && Rel(d.qp, 581.6214976812771), "wind: direction and season factors reduce vb to 19.89 and qp to 581.62");
  d8test::Check(!FacadeOpeningWindLoad(26.0, 5, 10.0, 0.8, 0.0, 0.5).ok && !FacadeOpeningWindLoad(26.0, -1, 10.0, 0.8, 0.0, 0.5).ok && !FacadeOpeningWindLoad(26.0, 2, 0.0, 0.8, 0.0, 0.5).ok && !FacadeOpeningWindLoad(26.0, 2, 200.5, 0.8, 0.0, 0.5).ok && !FacadeOpeningWindLoad(26.0, 2, 10.0, 0.8, 0.0, -0.5).ok && FacadeOpeningWindLoad(26.0, 2, 200.0, 0.8, 0.0, 0.5).ok, "wind: category 5 or -1, height 0 or above 200 m and a negative opening area are refused; 200 m is allowed");
  d8test::Check(Rel(OpeningAirflow(100.0, 2.0, 0.61, 1.25), 0.61 * 2.0 * std::sqrt(160.0)) && Rel(OpeningAirflow(-100.0, 2.0), -0.61 * 2.0 * std::sqrt(160.0)) && OpeningAirflow(0.0, 1.0) == 0.0 && Rel(OpeningAirflow(100.0, 2.0, 1.0, 1.25), 2.0 * std::sqrt(160.0)) && Rel(OpeningAirflow(100.0, 2.0, 0.61, 1.0), 0.61 * 2.0 * std::sqrt(200.0)) && std::isnan(OpeningAirflow(1.0, 1.0, 0.0)) && std::isnan(OpeningAirflow(1.0, 1.0, 0.61, 0.0)) && std::isnan(OpeningAirflow(1.0, -1.0)) && OpeningAirflow(5.0, 0.0) == 0.0, "wind: Q = Cd A sqrt(2 |dp| / rho) signed like dp; Cd and rho enter; zero area gives 0; Cd 0, rho 0 and a negative area give NaN");
  // speed carried between terrains: 10 m/s at 10 m in cat II is 9.8532228 at 30 m in cat III and 6.0195740 at 3 m in cat III (zmin 5 applies)
  d8test::Check(Rel(AdjustSpeedToTerrain(10.0, 10, 2, 30, 3), 9.853222800191707) && Rel(AdjustSpeedToTerrain(10.0, 10, 2, 3, 3), 6.019573979052806) && Rel(AdjustSpeedToTerrain(10.0, 10, 2, 10, 2), 10.0) && std::isnan(AdjustSpeedToTerrain(10.0, 10, 2, 30, 7)) && std::isnan(AdjustSpeedToTerrain(10.0, 10, -1, 30, 3)), "wind: 10 m/s at 10 m in cat II is 9.85322 m/s at 30 m in cat III and 6.01957 m/s at 3 m in cat III; the same site gives the same speed; bad categories give NaN");
}

// D8-GH-EDDY3D-5522. Uref 8 m/s at zref 10 m, z0 0.1: u* = 0.41 x 8 / ln(1001) = 0.7107073; U(z) = u*/0.41 ln((z + 0.1)/0.1): 5.277474 (2 m), 8.0 (10 m), 9.192921
// (20 m), 10.776067 (50 m); k = u*^2 / sqrt(0.09) = 1.683683 at every height; eps = u*^3 / (0.41 (z + 0.1)): 0.416936 (2 m), 0.0866896 (10 m), 0.0435605 (20 m), 0.0174764 (50 m).
// With turbulence intensity 0.1 the energy is 1.5 (0.1 U)^2: 0.417776 (2 m), 0.96 (10 m), 1.267647 (20 m), 1.741854 (50 m).
// Flow vector from the direction the wind comes from (degrees clockwise from north): 0 -> (0, -1), 90 -> (-1, 0), 180 -> (0, 1), 270 -> (1, 0), 45 -> (-0.70711, -0.70711).
D8_EXTRA_TEST(Sq24WindAtmosphericInlet) {
  const AblInlet a = AtmosphericInlet(0.0, 8.0, 10.0, 0.1, {2, 10, 20, 50});
  d8test::Check(a.ok && Rel(a.ustar, 0.7107073343005439) && a.z.size() == 4 && a.speed.size() == 4 && a.k.size() == 4 && a.epsilon.size() == 4, "inlet: u* = 0.41 x 8 / ln(1001) = 0.71071 and four heights give four values each");
  if (a.speed.size() == 4 && a.k.size() == 4 && a.epsilon.size() == 4) {
    d8test::Check(Rel(a.speed[0], 5.277474209591726) && Rel(a.speed[1], 8.0) && Rel(a.speed[2], 9.192921205340626) && Rel(a.speed[3], 10.77606719633786), "inlet: speeds 5.27747 / 8.0 / 9.19292 / 10.77607 m/s (the reference speed at the reference height)");
    d8test::Check(Rel(a.k[0], 1.6836830500952835) && Rel(a.k[3], 1.6836830500952835) && Rel(a.k[1], a.k[2]), "inlet: k = u*^2 / sqrt(0.09) = 1.68368 at every height");
    d8test::Check(Rel(a.epsilon[0], 0.4169358509896265) && Rel(a.epsilon[1], 0.08668963238398175) && Rel(a.epsilon[2], 0.04356046204369232) && Rel(a.epsilon[3], 0.017476353035493327), "inlet: epsilon = u*^3 / (0.41 (z + z0)): 0.41694 / 0.08669 / 0.04356 / 0.01748");
    d8test::Check(a.z[0] == 2.0 && a.z[3] == 50.0, "inlet: the heights are returned as given");
  }
  const AblInlet t = AtmosphericInlet(0.0, 8.0, 10.0, 0.1, {2, 10, 20, 50}, 0.1);
  d8test::Check(t.ok && t.k.size() == 4 && Rel(t.k[0], 0.41777601049358715) && Rel(t.k[1], 0.96) && Rel(t.k[2], 1.2676470043140204) && Rel(t.k[3], 1.7418543632998333) && Rel(t.speed[1], 8.0), "inlet: a turbulence intensity of 0.1 sets k = 1.5 (0.1 U)^2 (0.4178 / 0.96 / 1.2676 / 1.7419); the speed is unchanged");
  d8test::Check(AtmosphericInlet(0.0, 8.0, 10.0, 0.1, {10}, 0.0).k[0] == a.k[1], "inlet: a turbulence intensity of 0 keeps the u* based energy");
  const double r = 1.0 / std::sqrt(2.0);
  const AblInlet n = AtmosphericInlet(0.0, 8.0, 10.0, 0.1, {10}), e = AtmosphericInlet(90.0, 8.0, 10.0, 0.1, {10}), s = AtmosphericInlet(180.0, 8.0, 10.0, 0.1, {10}),
                 w = AtmosphericInlet(270.0, 8.0, 10.0, 0.1, {10}), ne = AtmosphericInlet(45.0, 8.0, 10.0, 0.1, {10}), wrap = AtmosphericInlet(-90.0, 8.0, 10.0, 0.1, {10});
  d8test::Check(Near(n.flow_x, 0.0) && Near(n.flow_y, -1.0) && Near(e.flow_x, -1.0) && Near(e.flow_y, 0.0) && Near(s.flow_x, 0.0) && Near(s.flow_y, 1.0) && Near(w.flow_x, 1.0) && Near(w.flow_y, 0.0), "inlet: wind from north blows to (0,-1), from east to (-1,0), from south to (0,1), from west to (1,0)");
  d8test::Check(Near(ne.flow_x, -r) && Near(ne.flow_y, -r) && Near(wrap.flow_x, 1.0) && Near(wrap.flow_y, 0.0) && Near(std::hypot(ne.flow_x, ne.flow_y), 1.0), "inlet: wind from 45 degrees blows to (-0.7071, -0.7071); -90 is the same as 270; the vector has unit length");
  d8test::Check(!AtmosphericInlet(0.0, 8.0, 0.0, 0.1, {10}).ok && !AtmosphericInlet(0.0, 8.0, 10.0, 0.0, {10}).ok && !AtmosphericInlet(0.0, -1.0, 10.0, 0.1, {10}).ok && !AtmosphericInlet(0.0, 8.0, 10.0, 0.1, {10, 0}).ok && AtmosphericInlet(0.0, 0.0, 10.0, 0.1, {10}).ok && AtmosphericInlet(0.0, 8.0, 10.0, 0.1, {}).ok, "inlet: zref 0, z0 0, a negative reference speed and a height of 0 are refused; a zero speed and no heights are allowed");
  d8test::Check(Near(AtmosphericInlet(0.0, 0.0, 10.0, 0.1, {10}).speed[0], 0.0) && Near(AtmosphericInlet(0.0, 16.0, 10.0, 0.1, {10}).speed[0], 16.0) && Near(AtmosphericInlet(0.0, 8.0, 10.0, 0.1, {10}).ustar * 2.0, AtmosphericInlet(0.0, 16.0, 10.0, 0.1, {10}).ustar), "inlet: the profile scales with the reference speed");
}

// D8-GH-EDDY3D-5521 and D8-GH-EDDY3D-5511. 17 samples (speed, direction, month); 4 sectors centred N, E, S, W with the lower edge inclusive (45 degrees is east, 315 is north); calm below 0.5 m/s.
//  (2,0,1) (4,350,1) (6,10,7) (0.3,5,1 calm) (3,45,1) (5,90,2) (7,134.9,7) (1,100,7) (8,180,7) (0.4,180,7 calm) (2,270,1) (9,314.9,12) (4,-10,3) (10,495,7) (3,225,1) (5,224.9,1) (1.5,315,1).
// All months: total 17, calm 2 (11.7647 %); N: 5 samples 29.4118 %, mean 3.5; E: 4, 23.5294 %, mean 4.0; S: 3, 17.6471 %, mean 7.6667; W: 3, 17.6471 %, mean 4.6667.
// Histogram (bins 0-2, 2-4, 4-6, 6+ of width 2): N 1 1 2 1; E 1 1 1 1; S 0 0 1 2; W 0 2 0 1. Months 1..3: total 10, calm 1; N 4 (40 %, mean 2.875), E 2, S 1, W 2. Month 7: total 6, calm 1; N 1, E 2, S 2, W 0.
// Weibull of the three-value set {1, 2, 4}: k 2.012498, c 2.649306 (maximum likelihood, computed with a separate script).
D8_EXTRA_TEST(Sq24WindSectorStatistics) {
  const std::vector<WindSample> s = {{2, 0, 1}, {4, 350, 1}, {6, 10, 7}, {0.3, 5, 1}, {3, 45, 1}, {5, 90, 2}, {7, 134.9, 7}, {1, 100, 7}, {8, 180, 7}, {0.4, 180, 7}, {2, 270, 1}, {9, 314.9, 12}, {4, -10, 3}, {10, 495, 7}, {3, 225, 1}, {5, 224.9, 1}, {1.5, 315, 1}};
  const WindStats all = AnalyseWind(s, 4, 0.5, 2.0, 4, {});
  d8test::Check(all.ok && all.total == 17 && all.calm == 2 && Rel(all.calm_percent, 100.0 * 2 / 17) && all.sectors.size() == 4, "wind sectors: 17 samples, 2 calm (11.7647 percent), four sectors");
  if (all.sectors.size() == 4) {
    const int cnt[4] = {5, 4, 3, 3};
    const double mean[4] = {3.5, 4.0, 23.0 / 3.0, 14.0 / 3.0};
    const int hist[4][4] = {{1, 1, 2, 1}, {1, 1, 1, 1}, {0, 0, 1, 2}, {0, 2, 0, 1}};
    bool ok = true;
    for (int i = 0; i < 4; ++i) {
      const WindSector& c = all.sectors[i];
      ok = ok && c.index == i && Near(c.centre_deg, 90.0 * i) && c.count == cnt[i] && Rel(c.probability_percent, 100.0 * cnt[i] / 17) && Rel(c.mean_speed, mean[i]) && c.histogram.size() == 4;
      for (int b = 0; b < 4 && c.histogram.size() == 4; ++b) ok = ok && c.histogram[b] == hist[i][b];
    }
    d8test::Check(ok, "wind sectors: counts 5 / 4 / 3 / 3, probabilities of 17, means 3.5 / 4 / 7.667 / 4.667 and the histograms (boundaries at 45 and 315 degrees lower-inclusive, -10 degrees is north, 495 is 135 = south, speeds of 6 and above in the last bin)");
    d8test::Check(Rel(all.sectors[0].probability_percent + all.sectors[1].probability_percent + all.sectors[2].probability_percent + all.sectors[3].probability_percent + all.calm_percent, 100.0), "wind sectors: sector probabilities and the calm share add up to 100 percent");
    // the Weibull fits satisfy the likelihood equations, evaluated here by loops: sum(x^k ln x)/sum(x^k) - 1/k = mean(ln x) and c^k = mean(x^k)
    const std::vector<double> north = {2, 4, 4, 6, 1.5};
    double ks = all.sectors[0].weibull_k, cs = all.sectors[0].weibull_c, a = 0, b = 0, ml = 0, mk = 0;
    for (double x : north) {
      a += std::pow(x, ks) * std::log(x);
      b += std::pow(x, ks);
      ml += std::log(x) / 5.0;
      mk += std::pow(x, ks) / 5.0;
    }
    d8test::Check(all.sectors[0].weibull_ok && Near(a / b - 1.0 / ks, ml, 1e-9) && Rel(std::pow(cs, ks), mk, 1e-9) && Rel(ks, 2.366569280525808, 1e-6) && Rel(cs, 3.9668919628927495, 1e-6), "wind sectors: the north Weibull fit solves the likelihood equations (k 2.36657, c 3.96689)");
    d8test::Check(all.sectors[1].weibull_ok && Rel(all.sectors[1].weibull_k, 1.825484640239544, 1e-6) && Rel(all.sectors[1].weibull_c, 4.495992254825471, 1e-6) && Rel(all.sectors[2].weibull_k, 4.450740700739427, 1e-6) && Rel(all.sectors[2].weibull_c, 8.447925727518538, 1e-6) && Rel(all.sectors[3].weibull_k, 1.623093537618988, 1e-6) && Rel(all.sectors[3].weibull_c, 5.2613061328468165, 1e-6), "wind sectors: the other three sectors fit k / c = 1.8255 / 4.4960, 4.4507 / 8.4479, 1.6231 / 5.2613");
  }
  // seasons: months 1, 2, 3 -> 10 samples, 1 calm (the 0.3 m/s sample)
  const WindStats win = AnalyseWind(s, 4, 0.5, 2.0, 4, {1, 2, 3});
  d8test::Check(win.ok && win.total == 10 && win.calm == 1 && Rel(win.calm_percent, 10.0) && win.sectors[0].count == 4 && Rel(win.sectors[0].probability_percent, 40.0) && Rel(win.sectors[0].mean_speed, 2.875) && win.sectors[1].count == 2 && win.sectors[2].count == 1 && win.sectors[3].count == 2, "wind seasons: months 1-3 select 10 samples (1 calm); north has 4 (40 percent, mean 2.875), east 2, south 1, west 2");
  d8test::Check(win.sectors[0].weibull_ok && Rel(win.sectors[0].weibull_k, 2.869119728632093, 1e-6) && Rel(win.sectors[0].weibull_c, 3.2459951077301388, 1e-6) && !win.sectors[2].weibull_ok && win.sectors[2].weibull_k == 0.0 && win.sectors[1].weibull_ok && Rel(win.sectors[3].weibull_k, 5.91754316841339, 1e-6), "wind seasons: the winter north fit is k 2.8691, c 3.2460; a sector with a single sample has no fit");
  const WindStats jul = AnalyseWind(s, 4, 0.5, 2.0, 4, {7});
  d8test::Check(jul.ok && jul.total == 6 && jul.calm == 1 && Rel(jul.calm_percent, 100.0 / 6) && jul.sectors[0].count == 1 && jul.sectors[1].count == 2 && jul.sectors[2].count == 2 && jul.sectors[3].count == 0 && Rel(jul.sectors[3].probability_percent, 0.0) && jul.sectors[3].mean_speed == 0.0 && !jul.sectors[3].weibull_ok && Rel(jul.sectors[2].weibull_k, 10.75252798651086, 1e-6), "wind seasons: July has 6 samples, 1 calm; the empty west sector has zero probability, mean and no fit");
  d8test::Check(Rel(jul.sectors[0].probability_percent, 100.0 / 6) && Rel(jul.sectors[1].probability_percent, 200.0 / 6), "wind seasons: probabilities are taken over all selected samples including the calm one");
  d8test::Check(!AnalyseWind(s, 4, 0.5, 2.0, 4, {5}).ok && !AnalyseWind(s, 4, 0.5, 2.0, 4, {5}).error.empty(), "wind seasons: a month with no sample is refused");
  d8test::Check(!AnalyseWind(s, 0, 0.5, 2.0, 4, {}).ok && !AnalyseWind(s, 4, 0.5, 0.0, 4, {}).ok && !AnalyseWind(s, 4, 0.5, 2.0, 0, {}).ok && !AnalyseWind({{-1, 0, 1}}, 4, 0.5, 2.0, 4, {}).ok && !AnalyseWind({{std::nan(""), 0, 1}}, 4, 0.5, 2.0, 4, {}).ok && !AnalyseWind({{1, std::nan(""), 1}}, 4, 0.5, 2.0, 4, {}).ok, "wind sectors: zero sectors, a zero bin width or count, and a negative or NaN sample are refused");
  // 8 sectors: width 45, centres 0, 45, ...: direction 22.5 belongs to sector 1 (lower edge), 22.4 to sector 0; 337.5 to sector 0 (360 = 8 wraps)
  const WindStats e8 = AnalyseWind({{3, 22.5, 1}, {3, 22.4, 1}, {3, 337.5, 1}, {3, 337.4, 1}, {3, 180, 1}}, 8, 0.5, 2.0, 4, {});
  d8test::Check(e8.ok && e8.sectors.size() == 8 && e8.sectors[1].count == 1 && e8.sectors[0].count == 2 && e8.sectors[7].count == 1 && e8.sectors[4].count == 1 && Near(e8.sectors[3].centre_deg, 135.0) && Near(e8.sectors[7].centre_deg, 315.0), "wind sectors: with 8 sectors 22.5 degrees goes to the 45 degree sector, 22.4 and 337.5 to north, 337.4 to the 315 degree sector");
  // the last histogram bin takes everything beyond; bin width and count change the bins: speeds 0.5, 1.0, 2.9, 3.0, 99
  const WindStats h = AnalyseWind({{0.5, 0, 1}, {1.0, 0, 1}, {2.9, 0, 1}, {3.0, 0, 1}, {99.0, 0, 1}}, 4, 0.5, 1.0, 3, {});
  d8test::Check(h.ok && h.calm == 0 && h.sectors[0].histogram.size() == 3 && h.sectors[0].histogram[0] == 1 && h.sectors[0].histogram[1] == 1 && h.sectors[0].histogram[2] == 3, "wind sectors: speed exactly at the calm limit (0.5) is not calm; bins of width 1: [0,1) 1, [1,2) 1, and 2.9, 3.0, 99 all in the last bin");
}

D8_EXTRA_TEST(Sq24WindWeibullFit) {
  double k = 0, c = 0;
  d8test::Check(FitWeibull({1, 2, 4}, k, c) && Rel(k, 2.0124980439347784, 1e-6) && Rel(c, 2.6493059014487783, 1e-6), "weibull: {1, 2, 4} fits k 2.012498, c 2.649306");
  // samples at the quantiles of a Weibull(k = 2, c = 8): v_i = 8 (-ln(1 - (i - 0.5)/n))^(1/2); the maximum-likelihood fit recovers the parameters
  const int n = 4000;
  std::vector<double> v;
  for (int i = 1; i <= n; ++i) v.push_back(8.0 * std::pow(-std::log(1.0 - (i - 0.5) / n), 0.5));
  d8test::Check(FitWeibull(v, k, c) && Rel(k, 2.0, 0.01) && Rel(c, 8.0, 0.01), "weibull: samples at the quantiles of k = 2, c = 8 are recovered within 1 percent");
  std::vector<double> w;
  for (int i = 1; i <= 2000; ++i) w.push_back(3.0 * std::pow(-std::log(1.0 - (i - 0.5) / 2000.0), 1.0 / 1.5));
  d8test::Check(FitWeibull(w, k, c) && Rel(k, 1.5, 0.01) && Rel(c, 3.0, 0.01), "weibull: samples of k = 1.5, c = 3 are recovered within 1 percent");
  // scaling the data by s scales c by s and leaves k alone
  std::vector<double> v2;
  for (double x : v) v2.push_back(3.0 * x);
  double k2 = 0, c2 = 0;
  d8test::Check(FitWeibull(v, k, c) && FitWeibull(v2, k2, c2) && Rel(k2, k, 1e-9) && Rel(c2, 3.0 * c, 1e-9), "weibull: multiplying every speed by 3 multiplies c by 3 and keeps k");
  k = c = -7.0;
  d8test::Check(!FitWeibull({3.0, 3.0, 3.0}, k, c) && !FitWeibull({5.0}, k, c) && !FitWeibull({}, k, c) && !FitWeibull({1.0, 0.0, 2.0}, k, c) && !FitWeibull({1.0, -2.0, 2.0}, k, c) && k == -7.0 && c == -7.0, "weibull: equal values, fewer than two values and a value <= 0 are refused and leave k, c alone");
}

// Further guards. Turbulence intensity needs 0 < z <= 200 and z0 > 0 (NaN otherwise); a reference speed of 0.5 m/s is fine; a calm sample of speed 0 is a valid sample; directions of -10, 350 and 710 are the
// same direction (north sector 0 for 4 sectors: 350 and -10 and 710 are all within 45 degrees of north).
D8_EXTRA_TEST(Sq24WindGuardsAndDirectionWrap) {
  d8test::Check(std::isnan(TurbulenceIntensity(200.01, 0.05, 2)) && !std::isnan(TurbulenceIntensity(200.0, 0.05, 2)) && std::isnan(TurbulenceIntensity(0.0, 0.05, 2)) && std::isnan(TurbulenceIntensity(-1.0, 0.05, 2)) && std::isnan(TurbulenceIntensity(10.0, 0.0, 2)) && std::isnan(TurbulenceIntensity(10.0, -0.05, 2)) && !std::isnan(TurbulenceIntensity(10.0, 0.001, 1)), "wind: turbulence intensity is NaN for z above 200, z <= 0 and z0 <= 0");
  d8test::Check(std::isnan(RoughnessFactorCr(10.0, -0.05, 2)) && std::isnan(RoughnessFactorCr(10.0, 0.0, 2)), "wind: a roughness length of 0 or below gives NaN");
  const AblInlet slow = AtmosphericInlet(0.0, 0.5, 10.0, 0.1, {10});
  d8test::Check(slow.ok && Near(slow.speed[0], 0.5) && Near(slow.ustar, 0.41 * 0.5 / std::log(10.1 / 0.1)), "inlet: a reference speed of 0.5 m/s is accepted (speed 0.5 at the reference height)");
  const WindStats z = AnalyseWind({{0.0, 10.0, 1}, {3.0, 10.0, 1}}, 4, 0.5, 2.0, 4, {});
  d8test::Check(z.ok && z.total == 2 && z.calm == 1 && z.sectors[0].count == 1, "wind sectors: a sample of speed 0 is valid and calm");
  const WindStats z2 = AnalyseWind({{0.0, 10.0, 1}, {3.0, 10.0, 1}}, 4, 0.0, 2.0, 4, {});
  d8test::Check(z2.ok && z2.calm == 0 && z2.sectors[0].count == 2 && !z2.sectors[0].weibull_ok, "wind sectors: with calm limit 0 the zero speed is a normal sample (histogram bin 0) but a Weibull fit needs positive speeds");
  const WindStats w = AnalyseWind({{3, -10, 1}, {3, 350, 1}, {3, 710, 1}, {3, -370, 1}, {3, 1070, 1}, {3, 80, 1}, {3, -280, 1}}, 4, 0.5, 2.0, 4, {});
  d8test::Check(w.ok && w.sectors[0].count == 5 && w.sectors[1].count == 2, "wind sectors: -10, 350, 710, -370, 1070 are all north; 80 and -280 are east");
  const WindStats e = AnalyseWind({{3, 44.9999, 1}, {3, 405.0, 1}, {3, -315.0, 1}, {3, 404.9999, 1}}, 4, 0.5, 2.0, 4, {});
  d8test::Check(e.ok && e.sectors[0].count == 2 && e.sectors[1].count == 2, "wind sectors: 45 degrees, also written 405 and -315, is the east sector; 44.9999 and 404.9999 north");
}

// Refusal messages and discarded results of the sector statistics; an unknown terrain category in the facade chain.
D8_EXTRA_TEST(Sq24WindRefusalMessages) {
  const std::vector<WindSample> ok = {{3, 0, 1}};
  const WindStats a = AnalyseWind(ok, 0, 0.5, 2.0, 4, {});
  const WindStats b = AnalyseWind({{-1, 0, 1}}, 4, 0.5, 2.0, 4, {});
  const WindStats c = AnalyseWind(ok, 4, 0.5, 2.0, 4, {9});
  const WindStats d = AnalyseWind(ok, 4, 0.5, 2.0, 4, {});
  d8test::Check(!a.ok && a.error.find("positive") != std::string::npos && a.sectors.empty() && !b.ok && b.error.find("negative") != std::string::npos && b.sectors.empty() && !c.ok && c.error.find("month") != std::string::npos && c.sectors.empty() && d.ok && d.error.empty() && d.sectors.size() == 4, "wind sectors: each refusal has its message and leaves no sectors; a valid run has no message");
  const FacadeOpeningWind f = FacadeOpeningWindLoad(26.0, 7, 10.0, 0.8, -0.3, 0.5);
  d8test::Check(!f.ok && std::isnan(f.qp) && std::isnan(f.cr) && std::isnan(f.flow), "wind: an unknown terrain category gives a refused result whose pressure and flow are NaN");
  // the histogram: a speed just below a bin edge stays in the lower bin, the edge itself goes to the upper one; the last bin takes the rest
  const WindStats h = AnalyseWind({{1.9999, 0, 1}, {2.0, 0, 1}, {5.9999, 0, 1}, {6.0, 0, 1}, {100.0, 0, 1}}, 4, 0.5, 2.0, 4, {});
  d8test::Check(h.ok && h.sectors[0].histogram == std::vector<int>({1, 1, 1, 2}), "wind sectors: 1.9999 | 2.0 | 5.9999 | 6.0 and 100 fall into bins 0 | 1 | 2 | 3 and 3");
  double k = 0, c2 = 0;
  const std::vector<double> big = {40.0, 55.0, 61.0, 47.0, 52.0, 58.0};
  d8test::Check(FitWeibull(big, k, c2) && k > 5.0 && k < 30.0 && c2 > 40.0 && c2 < 62.0, "weibull: a tight set of large speeds (40..61) fits a large shape and a scale between the extremes");
  double sa = 0, ma = 0, mb = 0, sb = 0;
  d8test::Check(FitWeibull({0.5, 1.5, 3.0, 4.0, 8.0}, sa, ma) && FitWeibull({5.0, 15.0, 30.0, 40.0, 80.0}, sb, mb) && Rel(sa, sb, 1e-9) && Rel(mb, 10.0 * ma, 1e-9), "weibull: speeds scaled by 10 give the same shape and a 10 times larger scale");
}
}  // namespace
