#include "dino8/kernel/sq17_bim_comfort.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::sq17 {

double PredictedPercentDissatisfied(double pmv) { return 100.0 - 95.0 * std::exp(-0.03353 * std::pow(pmv, 4) - 0.2179 * pmv * pmv); }

ComfortResult PredictedMeanVote(const ComfortInput& in) {
  ComfortResult r;
  auto bad = [](double v, double lo, double hi) { return !(v >= lo && v <= hi); };
  if (bad(in.air_temperature, 10, 30) || bad(in.radiant_temperature, 10, 40) || bad(in.air_speed, 0, 1) || bad(in.relative_humidity, 0, 1) || bad(in.metabolic_rate, 0.8, 4) || bad(in.clothing, 0, 2)) {
    r.error = "an input is outside the range of ISO 7730";
    return r;
  }
  const double ta = in.air_temperature, tr = in.radiant_temperature;
  const double pa = in.relative_humidity * 1000.0 * std::exp(16.6536 - 4030.183 / (ta + 235.0));  // vapour pressure, Pa
  const double icl = 0.155 * in.clothing;
  const double m = in.metabolic_rate * 58.15, mw = m;
  const double fcl = icl <= 0.078 ? 1.0 + 1.29 * icl : 1.05 + 0.645 * icl;
  const double hcf = 12.1 * std::sqrt(in.air_speed);
  const double taa = ta + 273.0, tra = tr + 273.0;
  const double p1 = icl * fcl, p2 = p1 * 3.96, p3 = p1 * 100.0, p4 = p1 * taa;
  const double p5 = 308.7 - 0.028 * mw + p2 * std::pow(tra / 100.0, 4);
  double xn = (taa + (35.5 - ta) / (3.5 * icl + 0.1)) / 100.0, xf = xn * 2.0, hc = hcf;
  for (int n = 0; n < 5000 && std::fabs(xn - xf) > 1e-12; ++n) {
    xf = (xf + xn) / 2.0;
    const double hcn = 2.38 * std::pow(std::fabs(100.0 * xf - taa), 0.25);
    hc = std::max(hcf, hcn);
    xn = (p5 + p4 * hc - p2 * std::pow(xf, 4)) / (100.0 + p3 * hc);
  }
  const double tcl = 100.0 * xn - 273.0;
  const double hl1 = 3.05e-3 * (5733.0 - 6.99 * mw - pa);
  const double hl2 = mw > 58.15 ? 0.42 * (mw - 58.15) : 0.0;
  const double hl3 = 1.7e-5 * m * (5867.0 - pa);
  const double hl4 = 0.0014 * m * (34.0 - ta);
  const double hl5 = 3.96 * fcl * (std::pow(xn, 4) - std::pow(tra / 100.0, 4));
  const double hl6 = fcl * hc * (tcl - ta);
  const double ts = 0.303 * std::exp(-0.036 * m) + 0.028;
  r.pmv = ts * (mw - hl1 - hl2 - hl3 - hl4 - hl5 - hl6);
  r.ppd = PredictedPercentDissatisfied(r.pmv);
  r.clothing_surface_temperature = tcl;
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq17
