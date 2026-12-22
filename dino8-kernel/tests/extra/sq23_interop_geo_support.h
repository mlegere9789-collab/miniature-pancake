// SQ23 interop squad: reference computations for the geographic tests, written for the tests and sharing nothing with geo_crs.cpp.
//  - RefEcef: the textbook geodetic -> geocentric formula.
//  - RefMeridian: the meridian arc length by numerical integration (Simpson) of a (1 - e^2) (1 - e^2 sin^2 phi)^(-3/2) d phi.
//  - RefTm: the classical Transverse Mercator series in powers of A = (lambda - lambda0) cos phi (J. P. Snyder, USGS Professional Paper 1395, eq. 8-9 and
//    8-10, with M from RefMeridian); accurate to a few micrometres within 3.5 degrees of the central meridian. The library uses the Krueger n-series: a different
//    expansion in a different variable, so a mistake in one does not hide in the other.
//  - RefLatFromMeridian: the latitude whose meridian arc is a given length (Newton iteration on RefMeridian).
#pragma once

#include <array>
#include <cmath>

namespace sq23g {

const double kPi = 3.14159265358979323846;
inline double Rad(double d) { return d * kPi / 180.0; }

struct Ell {
  double a, f;
  double E2() const { return f * (2 - f); }
};
inline Ell Wgs84() { return {6378137.0, 1.0 / 298.257223563}; }
inline Ell Clarke1866() { return {6378206.4, 1.0 - 6356583.8 / 6378206.4}; }

inline std::array<double, 3> RefEcef(const Ell& e, double lat, double lon, double h) {
  const double p = Rad(lat), l = Rad(lon);
  const double N = e.a / std::sqrt(1 - e.E2() * std::sin(p) * std::sin(p));
  return {(N + h) * std::cos(p) * std::cos(l), (N + h) * std::cos(p) * std::sin(l), (N * (1 - e.E2()) + h) * std::sin(p)};
}

inline double RefMeridian(const Ell& e, double phi_rad) {
  const int n = 4000;  // even
  const double h = phi_rad / n;
  auto f = [&](double p) { return e.a * (1 - e.E2()) * std::pow(1 - e.E2() * std::sin(p) * std::sin(p), -1.5); };
  double s = f(0) + f(phi_rad);
  for (int i = 1; i < n; ++i) s += f(i * h) * (i % 2 ? 4 : 2);
  return s * h / 3;
}

inline double RefLatFromMeridian(const Ell& e, double m) {
  double p = m / e.a;  // start
  for (int i = 0; i < 30; ++i) {
    const double d = (RefMeridian(e, p) - m) / (e.a * (1 - e.E2()) * std::pow(1 - e.E2() * std::sin(p) * std::sin(p), -1.5));
    p -= d;
    if (std::fabs(d) < 1e-15) break;
  }
  return p * 180.0 / kPi;
}

// Easting / northing relative to the central meridian, equator origin, scale k0 (no false origin).
inline void RefTm(const Ell& e, double k0, double lon0, double lat, double lon, double& x, double& y) {
  const double p = Rad(lat), e2 = e.E2(), ep2 = e2 / (1 - e2);
  const double N = e.a / std::sqrt(1 - e2 * std::sin(p) * std::sin(p));
  const double T = std::tan(p) * std::tan(p), C = ep2 * std::cos(p) * std::cos(p);
  const double A = Rad(lon - lon0) * std::cos(p);
  const double M = RefMeridian(e, p);
  x = k0 * N * (A + (1 - T + C) * A * A * A / 6 + (5 - 18 * T + T * T + 72 * C - 58 * ep2) * std::pow(A, 5) / 120);
  y = k0 * (M + N * std::tan(p) * (A * A / 2 + (5 - T + 9 * C + 4 * C * C) * std::pow(A, 4) / 24 + (61 - 58 * T + T * T + 600 * C - 330 * ep2) * std::pow(A, 6) / 720));
}

}  // namespace sq23g
