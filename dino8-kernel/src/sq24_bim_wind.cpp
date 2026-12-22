#include "dino8/kernel/sq24_bim_wind.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace dino8::kernel {
namespace {
constexpr double kPi = 3.14159265358979323846;
double Nan() { return std::numeric_limits<double>::quiet_NaN(); }
}  // namespace

bool TerrainCategoryParams(int cat, double& z0, double& zmin) {
  static const double kZ0[5] = {0.003, 0.01, 0.05, 0.3, 1.0};
  static const double kZmin[5] = {1.0, 1.0, 2.0, 5.0, 10.0};
  if (cat < 0 || cat > 4) return false;
  z0 = kZ0[cat];
  zmin = kZmin[cat];
  return true;
}

double TerrainFactorKr(double z0) { return 0.19 * std::pow(z0 / 0.05, 0.07); }

double RoughnessFactorCr(double z, double z0, double zmin) {
  if (!(z > 0) || !(z0 > 0) || z > 200.0) return Nan();
  const double zz = z < zmin ? zmin : z;
  return TerrainFactorKr(z0) * std::log(zz / z0);
}

double BasicWindVelocity(double vb0, double cdir, double cseason) { return cdir * cseason * vb0; }

double MeanWindVelocity(double vb, double z, double z0, double zmin, double co) { return RoughnessFactorCr(z, z0, zmin) * co * vb; }

double TurbulenceIntensity(double z, double z0, double zmin, double co, double ki) {
  if (!(z > 0) || !(z0 > 0) || z > 200.0) return Nan();
  const double zz = z < zmin ? zmin : z;
  return ki / (co * std::log(zz / z0));
}

double PeakVelocityPressure(double vb, double z, double z0, double zmin, double rho, double co, double ki) {
  const double vm = MeanWindVelocity(vb, z, z0, zmin, co);
  const double iv = TurbulenceIntensity(z, z0, zmin, co, ki);
  return (1.0 + 7.0 * iv) * 0.5 * rho * vm * vm;
}

double SurfacePressure(double qp, double coefficient) { return qp * coefficient; }

double OpeningAirflow(double dp, double area, double cd, double rho) {
  if (area < 0 || !(cd > 0) || !(rho > 0)) return Nan();
  if (dp == 0) return 0.0;
  const double q = cd * area * std::sqrt(2.0 * std::fabs(dp) / rho);
  return dp > 0 ? q : -q;
}

FacadeOpeningWind FacadeOpeningWindLoad(double vb0, int cat, double z, double cpe, double cpi, double area, double cdir, double cseason) {
  FacadeOpeningWind r;
  double z0 = 0, zmin = 0;
  if (!TerrainCategoryParams(cat, z0, zmin)) return r;
  if (!(z > 0) || z > 200.0) return r;
  r.vb = BasicWindVelocity(vb0, cdir, cseason);
  r.cr = RoughnessFactorCr(z, z0, zmin);
  r.vm = r.cr * r.vb;
  r.iv = TurbulenceIntensity(z, z0, zmin);
  r.qp = PeakVelocityPressure(r.vb, z, z0, zmin);
  r.we = SurfacePressure(r.qp, cpe);
  r.wi = SurfacePressure(r.qp, cpi);
  r.dp = r.we - r.wi;
  r.flow = OpeningAirflow(r.dp, area);
  r.ok = !std::isnan(r.flow);
  return r;
}

double AdjustSpeedToTerrain(double v, double z_ref, int cat_ref, double z_site, int cat_site) {
  double z0r = 0, zminr = 0, z0s = 0, zmins = 0;
  if (!TerrainCategoryParams(cat_ref, z0r, zminr) || !TerrainCategoryParams(cat_site, z0s, zmins)) return Nan();
  return v * RoughnessFactorCr(z_site, z0s, zmins) / RoughnessFactorCr(z_ref, z0r, zminr);
}

AblInlet AtmosphericInlet(double direction_deg, double uref, double zref, double z0, const std::vector<double>& heights, double ti) {
  AblInlet a;
  const double kappa = 0.41, cmu = 0.09;
  if (!(zref > 0) || !(z0 > 0) || uref < 0) return a;
  for (double h : heights) {
    if (!(h > 0)) return a;
  }
  const double rad = direction_deg * kPi / 180.0;
  a.flow_x = -std::sin(rad);
  a.flow_y = -std::cos(rad);
  a.ustar = kappa * uref / std::log((zref + z0) / z0);
  for (double h : heights) {
    const double u = a.ustar / kappa * std::log((h + z0) / z0);
    double k = a.ustar * a.ustar / std::sqrt(cmu);
    if (ti > 0) k = 1.5 * (ti * u) * (ti * u);
    a.z.push_back(h);
    a.speed.push_back(u);
    a.k.push_back(k);
    a.epsilon.push_back(a.ustar * a.ustar * a.ustar / (kappa * (h + z0)));
  }
  a.ok = true;
  return a;
}

bool FitWeibull(const std::vector<double>& v, double& k, double& c) {
  const size_t n = v.size();
  if (n < 2) return false;
  double mean_ln = 0;
  bool all_equal = true;
  for (double x : v) {
    if (!(x > 0)) return false;
    mean_ln += std::log(x);
    if (x != v[0]) all_equal = false;
  }
  if (all_equal) return false;
  mean_ln /= static_cast<double>(n);
  // score function of the shape: sum(x^k ln x) / sum(x^k) - 1/k - mean(ln x), increasing in k; bisection on the log scale
  auto score = [&](double kk) {
    double a = 0, b = 0;
    const double scale = std::log(*std::max_element(v.begin(), v.end()));
    for (double x : v) {
      const double w = std::exp(kk * (std::log(x) - scale));
      a += w * std::log(x);
      b += w;
    }
    return a / b - 1.0 / kk - mean_ln;
  };
  double lo = 0.01, hi = 200.0;
  for (int i = 0; i < 200; ++i) {
    const double mid = 0.5 * (lo + hi);
    if (score(mid) < 0) lo = mid;
    else hi = mid;
  }
  k = 0.5 * (lo + hi);
  double sum = 0;
  for (double x : v) sum += std::pow(x, k);
  c = std::pow(sum / static_cast<double>(n), 1.0 / k);
  return true;
}

WindStats AnalyseWind(const std::vector<WindSample>& samples, int n_sectors, double calm_below, double bin_width, int n_bins, const std::vector<int>& months) {
  WindStats st;
  if (n_sectors < 1 || !(bin_width > 0) || n_bins < 1) {
    st.error = "sector count, bin width and bin count must be positive";
    return st;
  }
  const double width = 360.0 / n_sectors;
  std::vector<std::vector<double>> speeds(static_cast<size_t>(n_sectors));
  st.sectors.resize(static_cast<size_t>(n_sectors));
  for (int i = 0; i < n_sectors; ++i) {
    st.sectors[static_cast<size_t>(i)].index = i;
    st.sectors[static_cast<size_t>(i)].centre_deg = i * width;
    st.sectors[static_cast<size_t>(i)].histogram.assign(static_cast<size_t>(n_bins), 0);
  }
  for (const WindSample& s : samples) {
    if (!std::isfinite(s.speed) || !std::isfinite(s.direction) || s.speed < 0) {
      st.error = "a sample has a non-finite or negative value";
      st.sectors.clear();
      return st;
    }
    if (!months.empty() && std::find(months.begin(), months.end(), s.month) == months.end()) continue;
    ++st.total;
    if (s.speed < calm_below) {
      ++st.calm;
      continue;
    }
    double d = std::fmod(s.direction, 360.0);
    if (d < 0) d += 360.0;
    int idx = static_cast<int>(std::floor((d + width / 2.0) / width)) % n_sectors;
    speeds[static_cast<size_t>(idx)].push_back(s.speed);
    WindSector& sec = st.sectors[static_cast<size_t>(idx)];
    int bin = static_cast<int>(std::floor(s.speed / bin_width));
    if (bin > n_bins - 1) bin = n_bins - 1;
    ++sec.histogram[static_cast<size_t>(bin)];
  }
  if (st.total == 0) {
    st.error = "no sample in the selected months";
    st.sectors.clear();
    return st;
  }
  st.calm_percent = 100.0 * st.calm / st.total;
  for (int i = 0; i < n_sectors; ++i) {
    WindSector& sec = st.sectors[static_cast<size_t>(i)];
    const std::vector<double>& v = speeds[static_cast<size_t>(i)];
    sec.count = static_cast<int>(v.size());
    sec.probability_percent = 100.0 * sec.count / st.total;
    if (sec.count > 0) {
      double sum = 0;
      for (double x : v) sum += x;
      sec.mean_speed = sum / sec.count;
    }
    sec.weibull_ok = FitWeibull(v, sec.weibull_k, sec.weibull_c);
  }
  st.ok = true;
  return st;
}

}  // namespace dino8::kernel
