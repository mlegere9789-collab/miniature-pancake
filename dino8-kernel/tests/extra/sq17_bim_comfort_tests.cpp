// SQ17 bim: thermal comfort (PMV / PPD). See the comment of the test for the oracle.
#include <cmath>

#include "dino8/kernel/sq17_bim_comfort.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
// Reference: clothing surface temperature by bisection of the clothing heat balance, then the thermal load of ISO 7730.
void RefPmv(double ta, double tr, double v, double rh, double met, double clo, double& pmv, double& tcl) {
  const double M = met * 58.15, icl = 0.155 * clo;
  const double pa = rh * 1000.0 * std::exp(16.6536 - 4030.183 / (ta + 235.0));
  const double fcl = icl <= 0.078 ? 1.0 + 1.29 * icl : 1.05 + 0.645 * icl;
  const double hcf = 12.1 * std::sqrt(v);
  auto resid = [&](double t) {
    const double hc = std::fmax(hcf, 2.38 * std::pow(std::fabs(t - ta), 0.25));
    const double R = 3.96e-8 * fcl * (std::pow(t + 273.0, 4) - std::pow(tr + 273.0, 4)), C = fcl * hc * (t - ta);
    return t - (35.7 - 0.028 * M - icl * (R + C));
  };
  double lo = 0, hi = 60;
  for (int i = 0; i < 200; ++i) {
    const double mid = 0.5 * (lo + hi);
    (resid(mid) > 0 ? hi : lo) = mid;
  }
  tcl = 0.5 * (lo + hi);
  const double hc = std::fmax(hcf, 2.38 * std::pow(std::fabs(tcl - ta), 0.25));
  const double R = 3.96e-8 * fcl * (std::pow(tcl + 273.0, 4) - std::pow(tr + 273.0, 4)), C = fcl * hc * (tcl - ta);
  const double load = M - 3.05e-3 * (5733.0 - 6.99 * M - pa) - (M > 58.15 ? 0.42 * (M - 58.15) : 0.0) - 1.7e-5 * M * (5867.0 - pa) - 0.0014 * M * (34.0 - ta) - R - C;
  pmv = (0.303 * std::exp(-0.036 * M) + 0.028) * load;
}
double RefPpd(double pmv) { return 100.0 - 95.0 * std::exp(-0.03353 * pmv * pmv * pmv * pmv - 0.2179 * pmv * pmv); }
}  // namespace

// D8-GH-CENSUS-0183 (narrowed): the predicted mean vote (PMV) and percentage dissatisfied (PPD) of a person from air temperature, mean radiant temperature, air speed,
// relative humidity, metabolic rate and clothing, by Fanger's heat balance of ISO 7730. The expectations are an independent solution of the same physical balance:
// the clothing surface temperature t_cl solves  35.7 - 0.028 M - t_cl = I_cl (R + C)  with R = 3.96e-8 f_cl ((t_cl + 273)^4 - (t_r + 273)^4), C = f_cl h_c (t_cl - t_a),
// h_c = max(12.1 sqrt v, 2.38 |t_cl - t_a|^0.25), I_cl = 0.155 clo, f_cl = 1 + 1.29 I_cl (I_cl <= 0.078) or 1.05 + 0.645 I_cl; found here by BISECTION (the code iterates the
// standard's substitution); PMV = (0.303 exp(-0.036 M) + 0.028) L with the thermal load L of the standard. The constants of the table come from a separate Python script.
// Anchors: for clo = 0 the balance gives t_cl = 35.7 - 0.028 M exactly (M = 232.6 W/m2 at 4 met: 29.1872 C); PPD(0) = 5 %, PPD(+-1) = 100 - 95 exp(-0.25143) = 26.1197 %.
// Clauses: (1) PMV and PPD for ten conditions across the ISO 7730 range incl. both branches of f_cl; (2) the clothing surface temperature; (3) PPD of a vote; (4) PMV rises with
// air and radiant temperature and falls with air speed when warm; (5) a PMV of 0 gives 5 %; (6) values outside the ISO range are refused.
D8_EXTRA_TEST(Sq17PredictedMeanVoteIso7730) {
  struct Row { double ta, tr, v, rh, met, clo, pmv, ppd, tcl; };
  const Row table[] = {
      {22, 22, 0.1, 0.6, 1.2, 0.5, -0.753050649301, 16.9430730167, 28.956091618},
      {27, 27, 0.1, 0.6, 1.2, 0.5, 0.763911417615, 17.2932997842, 30.9728053622},
      {19, 19, 0.1, 0.4, 1.6, 1.0, 0.0994175948434, 5.20469114934, 24.8572059575},
      {23.5, 25.5, 0.1, 0.6, 1.2, 0.5, -0.0143736330459, 5.00427679046, 29.984046499},
      {27, 27, 0.3, 0.6, 1.2, 0.5, 0.432762135643, 8.90600836831, 30.4846457545},
      {25, 25, 0.1, 0.5, 1.2, 0.503, 0.0880324834978, 5.16047864972, 30.1525350902},
      {25, 25, 0.1, 0.5, 1.2, 0.504, 0.0902675543816, 5.16873392489, 30.1487118672},
      {10, 10, 0.0, 0.3, 0.8, 2.0, -2.82020542237, 97.9868130393, 16.2609423977},
      {30, 40, 1.0, 1.0, 4.0, 0.0, 5.94296174385, 100, 29.1872},
      {20, 20, 0.2, 0.5, 2.0, 0.9, 0.495497677108, 10.1306118256, 24.9567803038},
  };
  bool all = true;
  for (const Row& r : table) {
    ComfortInput in;
    in.air_temperature = r.ta;
    in.radiant_temperature = r.tr;
    in.air_speed = r.v;
    in.relative_humidity = r.rh;
    in.metabolic_rate = r.met;
    in.clothing = r.clo;
    const ComfortResult c = PredictedMeanVote(in);
    double pmv, tcl;
    RefPmv(r.ta, r.tr, r.v, r.rh, r.met, r.clo, pmv, tcl);
    all = all && c.ok && Near(c.pmv, r.pmv, 1e-7) && Near(c.pmv, pmv, 1e-7) && Near(c.clothing_surface_temperature, r.tcl, 1e-6) && Near(c.clothing_surface_temperature, tcl, 1e-6) && Near(c.ppd, r.ppd, 1e-6 * 100.0) && Near(c.ppd, RefPpd(pmv), 1e-6);
  }
  d8test::Check(all, "PMV: ten conditions (22 C to 30 C, 0 to 1 m/s, 0.8 to 4 met, 0 to 2 clo) agree with the bisection reference and the Python table to 1e-7");
  ComfortInput nude;
  nude.metabolic_rate = 4.0;
  nude.clothing = 0.0;
  nude.air_temperature = 30;
  nude.radiant_temperature = 40;
  nude.air_speed = 1.0;
  nude.relative_humidity = 1.0;
  d8test::Check(Near(PredictedMeanVote(nude).clothing_surface_temperature, 35.7 - 0.028 * 4.0 * 58.15, 1e-6) && Near(PredictedMeanVote(nude).clothing_surface_temperature, 29.1872, 1e-6), "PMV: without clothing the surface temperature is 35.7 - 0.028 M = 29.1872 C at 4 met");
  d8test::Check(Near(PredictedPercentDissatisfied(0.0), 5.0, 1e-12) && Near(PredictedPercentDissatisfied(1.0), 26.119650083580567, 1e-9) && Near(PredictedPercentDissatisfied(-1.0), PredictedPercentDissatisfied(1.0), 1e-12) && Near(PredictedPercentDissatisfied(2.0), 76.76181358773741, 1e-9) && Near(PredictedPercentDissatisfied(3.0), 99.11587171526925, 1e-9), "PPD: 5 % at a vote of 0, 26.1197 % at +-1, 76.7618 % at 2, 99.1159 % at 3");
  ComfortInput b;
  b.air_temperature = 22;
  b.radiant_temperature = 22;
  b.air_speed = 0.1;
  b.relative_humidity = 0.5;
  b.metabolic_rate = 1.2;
  b.clothing = 0.5;
  const double base = PredictedMeanVote(b).pmv;
  ComfortInput w = b;
  w.air_temperature = 23;
  ComfortInput rad = b;
  rad.radiant_temperature = 23;
  ComfortInput fast = b;
  fast.air_temperature = 27;
  fast.radiant_temperature = 27;
  ComfortInput faster = fast;
  faster.air_speed = 0.5;
  ComfortInput humid = b;
  humid.air_temperature = 28;
  humid.radiant_temperature = 28;
  ComfortInput humid2 = humid;
  humid2.relative_humidity = 0.9;
  ComfortInput clothed = b;
  clothed.clothing = 1.0;
  ComfortInput active = b;
  active.metabolic_rate = 1.6;
  d8test::Check(PredictedMeanVote(w).pmv > base && PredictedMeanVote(rad).pmv > base && PredictedMeanVote(w).pmv > PredictedMeanVote(rad).pmv && PredictedMeanVote(faster).pmv < PredictedMeanVote(fast).pmv && PredictedMeanVote(humid2).pmv > PredictedMeanVote(humid).pmv && PredictedMeanVote(clothed).pmv > base && PredictedMeanVote(active).pmv > base, "PMV: a warmer room, warmer walls, more clothing, higher activity and (when warm) more humidity raise the vote, more air speed lowers it, air temperature counts more than radiant");
  // a vote of exactly 0: bisect the air temperature of the reference, the code must agree
  double lo = 15, hi = 30;
  for (int i = 0; i < 100; ++i) {
    const double mid = 0.5 * (lo + hi);
    double pmv, tcl;
    RefPmv(mid, mid, 0.1, 0.5, 1.2, 0.5, pmv, tcl);
    (pmv > 0 ? hi : lo) = mid;
  }
  ComfortInput eq = b;
  eq.air_temperature = eq.radiant_temperature = 0.5 * (lo + hi);
  const ComfortResult z = PredictedMeanVote(eq);
  d8test::Check(z.ok && Near(z.pmv, 0.0, 1e-6) && Near(z.ppd, 5.0, 1e-3) && eq.air_temperature > 24.0 && eq.air_temperature < 26.0, "PMV: at the reference's neutral temperature (about 25 C) the vote is 0 and PPD 5 %");
  ComfortInput bad = b;
  bad.air_temperature = 9.9;
  ComfortInput bad2 = b;
  bad2.air_temperature = 30.1;
  ComfortInput bad3 = b;
  bad3.radiant_temperature = 40.1;
  ComfortInput bad4 = b;
  bad4.air_speed = 1.01;
  ComfortInput bad5 = b;
  bad5.relative_humidity = 1.01;
  ComfortInput bad6 = b;
  bad6.metabolic_rate = 0.79;
  ComfortInput bad7 = b;
  bad7.clothing = 2.01;
  ComfortInput bad8 = b;
  bad8.air_speed = -0.1;
  ComfortInput bad9 = b;
  bad9.clothing = std::nan("");
  d8test::Check(!PredictedMeanVote(bad).ok && !PredictedMeanVote(bad2).ok && !PredictedMeanVote(bad3).ok && !PredictedMeanVote(bad4).ok && !PredictedMeanVote(bad5).ok && !PredictedMeanVote(bad6).ok && !PredictedMeanVote(bad7).ok && !PredictedMeanVote(bad8).ok && !PredictedMeanVote(bad9).ok && !PredictedMeanVote(bad).error.empty(), "PMV: values outside the ISO 7730 range (or not a number) are refused");
  ComfortInput edge = b;
  edge.air_temperature = 10;
  edge.radiant_temperature = 10;
  edge.air_speed = 0;
  edge.relative_humidity = 0;
  edge.metabolic_rate = 0.8;
  edge.clothing = 0;
  ComfortInput edge2 = b;
  edge2.air_temperature = 30;
  edge2.radiant_temperature = 40;
  edge2.air_speed = 1;
  edge2.relative_humidity = 1;
  edge2.metabolic_rate = 4;
  edge2.clothing = 2;
  d8test::Check(PredictedMeanVote(edge).ok && PredictedMeanVote(edge2).ok, "PMV: the limits of the ISO ranges themselves are accepted");
}
