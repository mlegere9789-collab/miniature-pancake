#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// Wind on buildings from the closed forms of EN 1991-1-4 (terrain roughness, mean and peak velocity pressure, external pressure),
// the flow through a facade opening, the logarithmic atmospheric boundary layer inlet, and direction-sector statistics with Weibull
// fits. SI units (m, m/s, Pa, kg/m^3). Plain numbers only.

// Terrain categories 0, I, II, III, IV (EN 1991-1-4 table 4.1): roughness length z0 and minimum height zmin. cat 0..4; false otherwise.
bool TerrainCategoryParams(int cat, double& z0, double& zmin);
// Terrain factor kr = 0.19 (z0 / 0.05)^0.07.
double TerrainFactorKr(double z0);
// Roughness factor cr(z) = kr ln(max(z, zmin) / z0); NaN for z above 200 m or z <= 0 or z0 <= 0.
double RoughnessFactorCr(double z, double z0, double zmin);
// Basic wind velocity vb = cdir cseason vb0.
double BasicWindVelocity(double vb0, double cdir = 1.0, double cseason = 1.0);
// Mean wind velocity vm = cr co vb; turbulence intensity Iv = ki / (co ln(max(z, zmin) / z0)); peak velocity pressure
// qp = (1 + 7 Iv) * 0.5 rho vm^2.
double MeanWindVelocity(double vb, double z, double z0, double zmin, double co = 1.0);
double TurbulenceIntensity(double z, double z0, double zmin, double co = 1.0, double ki = 1.0);
double PeakVelocityPressure(double vb, double z, double z0, double zmin, double rho = 1.25, double co = 1.0, double ki = 1.0);
// External pressure we = qp cpe; internal pressure wi = qp cpi.
double SurfacePressure(double qp, double coefficient);
// Flow through an opening of area A driven by the pressure difference dp (outside minus inside): Q = Cd A sqrt(2 |dp| / rho), signed like dp
// (positive inward). Cd 0.61 (sharp-edged orifice). 0 for dp = 0; NaN for a negative area, Cd <= 0 or rho <= 0.
double OpeningAirflow(double dp, double area, double cd = 0.61, double rho = 1.25);
struct FacadeOpeningWind {
  bool ok = false;
  double vb = 0, cr = 0, vm = 0, iv = 0, qp = 0;
  double we = 0, wi = 0, dp = 0, flow = 0;   // external, internal pressure, dp = we - wi, airflow (positive inward)
};
// All of the above for a facade opening at height z in terrain category cat, with the external coefficient cpe at the opening and the internal
// coefficient cpi, opening area A. Refused (ok false, the numbers are NaN): a bad category or height.
FacadeOpeningWind FacadeOpeningWindLoad(double vb0, int cat, double z, double cpe, double cpi, double area, double cdir = 1.0, double cseason = 1.0);
// Speed measured at height z_ref in category cat_ref carried to height z_site in category cat_site: v cr_site(z_site) / cr_ref(z_ref).
double AdjustSpeedToTerrain(double v, double z_ref, int cat_ref, double z_site, int cat_site);

// Logarithmic atmospheric boundary layer: u* = kappa Uref / ln((zref + z0) / z0); U(z) = u*/kappa ln((z + z0) / z0); k = u*^2 / sqrt(Cmu); eps =
// u*^3 / (kappa (z + z0)). kappa 0.41, Cmu 0.09. With a turbulence intensity ti > 0 the energy is k = 1.5 (ti U(z))^2 instead.
struct AblInlet {
  bool ok = false;
  double ustar = 0;
  double flow_x = 0, flow_y = 0;                 // unit vector the wind blows towards (x east, y north)
  std::vector<double> z, speed, k, epsilon;
};
// Wind direction in degrees clockwise from north, the direction the wind comes FROM: the flow vector is (-sin d, -cos d).
// Refused: zref <= 0, z0 <= 0, uref < 0, a height <= 0.
AblInlet AtmosphericInlet(double direction_deg, double uref, double zref, double z0, const std::vector<double>& heights, double ti = 0.0);

// Direction-sector statistics. Sector i of n is centred on i * 360 / n degrees and spans half a sector either side (lower edge inclusive); a
// direction is taken modulo 360. Samples of a month not in `months` (empty = all) are skipped. A sample with speed < calm_below is calm (counted in
// `calm`, not in a sector's mean, histogram or fit). Sector probability = samples in the sector, calm ones excluded, over all selected samples, in percent.
struct WindSample {
  double speed = 0, direction = 0;
  int month = 1;
};
struct WindSector {
  int index = 0;
  double centre_deg = 0;
  int count = 0;                 // non-calm samples
  double probability_percent = 0;
  double mean_speed = 0;
  bool weibull_ok = false;
  double weibull_k = 0, weibull_c = 0;
  std::vector<int> histogram;    // n_bins counts of width bin_width from 0; speeds beyond the last bin go to the last bin
};
struct WindStats {
  bool ok = false;
  std::string error;
  int total = 0, calm = 0;
  double calm_percent = 0;
  std::vector<WindSector> sectors;
};
WindStats AnalyseWind(const std::vector<WindSample>& samples, int n_sectors, double calm_below, double bin_width, int n_bins, const std::vector<int>& months);
// Maximum-likelihood Weibull fit (shape k, scale c) of positive speeds: false for fewer than two values, a value <= 0, or all values equal.
bool FitWeibull(const std::vector<double>& v, double& k, double& c);

}  // namespace dino8::kernel
