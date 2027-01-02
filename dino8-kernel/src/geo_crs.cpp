#include "dino8/kernel/geo_crs.h"

#include <cmath>

namespace dino8::kernel {
namespace {

const double kPi = 3.14159265358979323846;
const double kDeg = kPi / 180.0;

double Flattening(const Ellipsoid& e) { return e.inv_f > 0 ? 1.0 / e.inv_f : 0.0; }

// 3x3 inverse by cofactors; false for a singular matrix.
bool Invert3(const double m[9], double inv[9]) {
  const double c00 = m[4] * m[8] - m[5] * m[7], c01 = m[5] * m[6] - m[3] * m[8], c02 = m[3] * m[7] - m[4] * m[6];
  const double det = m[0] * c00 + m[1] * c01 + m[2] * c02;
  if (std::fabs(det) < 1e-30) return false;
  inv[0] = c00 / det;
  inv[1] = (m[2] * m[7] - m[1] * m[8]) / det;
  inv[2] = (m[1] * m[5] - m[2] * m[4]) / det;
  inv[3] = c01 / det;
  inv[4] = (m[0] * m[8] - m[2] * m[6]) / det;
  inv[5] = (m[2] * m[3] - m[0] * m[5]) / det;
  inv[6] = c02 / det;
  inv[7] = (m[1] * m[6] - m[0] * m[7]) / det;
  inv[8] = (m[0] * m[4] - m[1] * m[3]) / det;
  return true;
}

void HelmertMatrix(const Helmert& h, double m[9]) {
  const double as = kPi / 648000.0;  // arc-second in radians
  const double rx = h.rx * as, ry = h.ry * as, rz = h.rz * as;
  const double k = 1.0 + h.scale_ppm * 1e-6;
  const double r[9] = {1, -rz, ry, rz, 1, -rx, -ry, rx, 1};
  for (int i = 0; i < 9; ++i) m[i] = k * r[i];
}

std::array<double, 3> ApplyHelmert(const Helmert& h, const std::array<double, 3>& x) {
  double m[9];
  HelmertMatrix(h, m);
  return {h.tx + m[0] * x[0] + m[1] * x[1] + m[2] * x[2], h.ty + m[3] * x[0] + m[4] * x[1] + m[5] * x[2], h.tz + m[6] * x[0] + m[7] * x[1] + m[8] * x[2]};
}

bool UndoHelmert(const Helmert& h, const std::array<double, 3>& y, std::array<double, 3>& x) {
  double m[9], inv[9];
  HelmertMatrix(h, m);
  if (!Invert3(m, inv)) return false;
  const double d[3] = {y[0] - h.tx, y[1] - h.ty, y[2] - h.tz};
  x = {inv[0] * d[0] + inv[1] * d[1] + inv[2] * d[2], inv[3] * d[0] + inv[4] * d[1] + inv[5] * d[2], inv[6] * d[0] + inv[7] * d[1] + inv[8] * d[2]};
  return true;
}

struct TmSeries {
  double n, A;
  double alpha[7], beta[7], delta[7];
};

TmSeries MakeSeries(const Ellipsoid& e) {
  TmSeries s;
  const double f = Flattening(e);
  const double n = f / (2.0 - f);
  const double n2 = n * n, n3 = n2 * n, n4 = n3 * n, n5 = n4 * n, n6 = n5 * n;
  s.n = n;
  s.A = e.a / (1 + n) * (1 + n2 / 4 + n4 / 64 + n6 / 256);
  s.alpha[1] = n / 2 - 2 * n2 / 3 + 5 * n3 / 16 + 41 * n4 / 180 - 127 * n5 / 288 + 7891 * n6 / 37800;
  s.alpha[2] = 13 * n2 / 48 - 3 * n3 / 5 + 557 * n4 / 1440 + 281 * n5 / 630 - 1983433 * n6 / 1935360;
  s.alpha[3] = 61 * n3 / 240 - 103 * n4 / 140 + 15061 * n5 / 26880 + 167603 * n6 / 181440;
  s.alpha[4] = 49561 * n4 / 161280 - 179 * n5 / 168 + 6601661 * n6 / 7257600;
  s.alpha[5] = 34729 * n5 / 80640 - 3418889 * n6 / 1995840;
  s.alpha[6] = 212378941 * n6 / 319334400;
  s.beta[1] = n / 2 - 2 * n2 / 3 + 37 * n3 / 96 - n4 / 360 - 81 * n5 / 512 + 96199 * n6 / 604800;
  s.beta[2] = n2 / 48 + n3 / 15 - 437 * n4 / 1440 + 46 * n5 / 105 - 1118711 * n6 / 3870720;
  s.beta[3] = 17 * n3 / 480 - 37 * n4 / 840 - 209 * n5 / 4480 + 5569 * n6 / 90720;
  s.beta[4] = 4397 * n4 / 161280 - 11 * n5 / 504 - 830251 * n6 / 7257600;
  s.beta[5] = 4583 * n5 / 161280 - 108847 * n6 / 3991680;
  s.beta[6] = 20648693 * n6 / 638668800;
  s.delta[1] = 2 * n - 2 * n2 / 3 - 2 * n3 + 116 * n4 / 45 + 26 * n5 / 45 - 2854 * n6 / 675;
  s.delta[2] = 7 * n2 / 3 - 8 * n3 / 5 - 227 * n4 / 45 + 2704 * n5 / 315 + 2323 * n6 / 945;
  s.delta[3] = 56 * n3 / 15 - 136 * n4 / 35 - 1262 * n5 / 105 + 73814 * n6 / 2835;
  s.delta[4] = 4279 * n4 / 630 - 332 * n5 / 35 - 399572 * n6 / 14175;
  s.delta[5] = 4174 * n5 / 315 - 144838 * n6 / 6237;
  s.delta[6] = 601676 * n6 / 22275;
  return s;
}

// (xi', eta') of the conformal sphere for a latitude and a longitude difference (radians).
void Conformal(const TmSeries& s, double phi, double dlam, double& xi, double& eta) {
  const double q = 2 * std::sqrt(s.n) / (1 + s.n);
  const double t = std::sinh(std::atanh(std::sin(phi)) - q * std::atanh(q * std::sin(phi)));
  xi = std::atan2(t, std::cos(dlam));
  eta = std::atanh(std::sin(dlam) / std::sqrt(1 + t * t));
}

void TmRaw(const TmSeries& s, double k0, double phi, double dlam, double& x, double& y) {
  double xi, eta;
  Conformal(s, phi, dlam, xi, eta);
  double sx = xi, sy = eta;
  for (int j = 1; j <= 6; ++j) {
    sx += s.alpha[j] * std::sin(2 * j * xi) * std::cosh(2 * j * eta);
    sy += s.alpha[j] * std::cos(2 * j * xi) * std::sinh(2 * j * eta);
  }
  x = k0 * s.A * sy;  // easting offset
  y = k0 * s.A * sx;  // northing offset
}

}  // namespace

std::array<double, 3> GeodeticToEcef(const Ellipsoid& e, const Geodetic& g) {
  const double f = Flattening(e);
  const double e2 = f * (2 - f);
  const double phi = g.lat * kDeg, lam = g.lon * kDeg;
  const double sp = std::sin(phi), cp = std::cos(phi);
  const double N = e.a / std::sqrt(1 - e2 * sp * sp);
  return {(N + g.height) * cp * std::cos(lam), (N + g.height) * cp * std::sin(lam), (N * (1 - e2) + g.height) * sp};
}

Geodetic EcefToGeodetic(const Ellipsoid& e, const std::array<double, 3>& x) {
  const double f = Flattening(e);
  const double e2 = f * (2 - f);
  const double p = std::hypot(x[0], x[1]);
  Geodetic g;
  g.lon = std::atan2(x[1], x[0]) / kDeg;
  // Fixed-point iteration phi = atan2(z + e2 N sin(phi), p): well behaved on the polar axis (p = 0) and on the equator plane.
  double phi = std::atan2(x[2], p * (1 - e2));
  for (int i = 0; i < 30; ++i) {
    const double sp = std::sin(phi);
    const double N = e.a / std::sqrt(1 - e2 * sp * sp);
    const double next = std::atan2(x[2] + e2 * N * sp, p);
    const bool done = std::fabs(next - phi) < 1e-15;
    phi = next;
    if (done) break;
  }
  const double sp = std::sin(phi);
  const double N = e.a / std::sqrt(1 - e2 * sp * sp);
  g.lat = phi / kDeg;
  // Height from the better-conditioned of the two forms.
  g.height = std::fabs(std::cos(phi)) > 0.7 ? p / std::cos(phi) - N : x[2] / sp - N * (1 - e2);
  return g;
}

bool TmForward(const TransverseMercator& p, double lat, double lon, double& easting, double& northing) {
  if (!std::isfinite(lat) || !std::isfinite(lon) || std::fabs(lat) > 90) return false;
  double dl = lon - p.lon0;
  while (dl > 180) dl -= 360;
  while (dl < -180) dl += 360;
  if (std::fabs(dl) > 10) return false;
  const TmSeries s = MakeSeries(p.ellipsoid);
  double x, y, x0, y0;
  TmRaw(s, p.k0, lat * kDeg, dl * kDeg, x, y);
  TmRaw(s, p.k0, p.lat0 * kDeg, 0.0, x0, y0);
  easting = p.false_easting + x;
  northing = p.false_northing + y - y0;
  return true;
}

bool TmInverse(const TransverseMercator& p, double easting, double northing, double& lat, double& lon) {
  if (!std::isfinite(easting) || !std::isfinite(northing)) return false;
  const TmSeries s = MakeSeries(p.ellipsoid);
  double x0, y0;
  TmRaw(s, p.k0, p.lat0 * kDeg, 0.0, x0, y0);
  const double xi = (northing - p.false_northing + y0) / (p.k0 * s.A);
  const double eta = (easting - p.false_easting) / (p.k0 * s.A);
  double xp = xi, ep = eta;
  for (int j = 1; j <= 6; ++j) {
    xp -= s.beta[j] * std::sin(2 * j * xi) * std::cosh(2 * j * eta);
    ep -= s.beta[j] * std::cos(2 * j * xi) * std::sinh(2 * j * eta);
  }
  const double chi = std::asin(std::sin(xp) / std::cosh(ep));
  double phi = chi;
  for (int j = 1; j <= 6; ++j) phi += s.delta[j] * std::sin(2 * j * chi);
  const double dlam = std::atan2(std::sinh(ep), std::cos(xp));
  lat = phi / kDeg;
  lon = p.lon0 + dlam / kDeg;
  return std::isfinite(lat) && std::isfinite(lon);
}

bool UtmProjection(int zone, bool north, TransverseMercator& out, std::string* error) {
  if (zone < 1 || zone > 60) {
    if (error) *error = "UTM zone " + std::to_string(zone) + " is outside 1 to 60";
    return false;
  }
  TransverseMercator p;
  p.lon0 = -183.0 + 6.0 * zone;
  p.k0 = 0.9996;
  p.false_easting = 500000.0;
  p.false_northing = north ? 0.0 : 10000000.0;
  out = p;
  return true;
}

int UtmZoneOf(double lon) {
  int z = 1 + static_cast<int>(std::floor((lon + 180.0) / 6.0));
  if (z > 60) z = 60;
  if (z < 1) z = 1;
  return z;
}

bool ModelToWgs84(const DrawingGis& gis, double x, double y, double z, Geodetic& out, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return fail("the model point is not finite");
  if (!(gis.scale > 0) || !std::isfinite(gis.scale)) return fail("the scale must be positive");
  const double t = gis.rotation_deg * kDeg;
  const double u = gis.origin_u + gis.scale * (x * std::cos(t) - y * std::sin(t));
  const double v = gis.origin_v + gis.scale * (x * std::sin(t) + y * std::cos(t));
  Geodetic g;
  g.height = gis.origin_h + z;
  if (gis.kind == GisKind::Geographic) {
    if (std::fabs(v) > 90) return fail("the latitude " + std::to_string(v) + " is beyond 90 degrees");
    if (std::fabs(u) > 180) return fail("the longitude " + std::to_string(u) + " is beyond 180 degrees");
    g.lat = v;
    g.lon = u;
  } else {
    if (!TmInverse(gis.projection, u, v, g.lat, g.lon)) return fail("the point cannot be unprojected");
    if (std::fabs(g.lat) > 90) return fail("the point lies beyond the pole");
  }
  if (!gis.datum.to_wgs84.IsIdentity() || gis.datum.ellipsoid.a != 6378137.0 || gis.datum.ellipsoid.inv_f != 298.257223563) {
    const std::array<double, 3> src = GeodeticToEcef(gis.datum.ellipsoid, g);
    const std::array<double, 3> dst = ApplyHelmert(gis.datum.to_wgs84, src);
    g = EcefToGeodetic(Ellipsoid(), dst);
  }
  out = g;
  return true;
}

bool Wgs84ToModel(const DrawingGis& gis, const Geodetic& wgs84, double& x, double& y, double& z, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  if (!std::isfinite(wgs84.lat) || !std::isfinite(wgs84.lon) || !std::isfinite(wgs84.height)) return fail("the position is not finite");
  if (!(gis.scale > 0) || !std::isfinite(gis.scale)) return fail("the scale must be positive");
  Geodetic g = wgs84;
  if (!gis.datum.to_wgs84.IsIdentity() || gis.datum.ellipsoid.a != 6378137.0 || gis.datum.ellipsoid.inv_f != 298.257223563) {
    std::array<double, 3> src;
    if (!UndoHelmert(gis.datum.to_wgs84, GeodeticToEcef(Ellipsoid(), wgs84), src)) return fail("the datum shift cannot be undone");
    g = EcefToGeodetic(gis.datum.ellipsoid, src);
  }
  double u, v;
  if (gis.kind == GisKind::Geographic) {
    u = g.lon;
    v = g.lat;
  } else if (!TmForward(gis.projection, g.lat, g.lon, u, v)) {
    return fail("the position cannot be projected (too far from the central meridian)");
  }
  const double t = gis.rotation_deg * kDeg;
  const double du = (u - gis.origin_u) / gis.scale, dv = (v - gis.origin_v) / gis.scale;
  x = du * std::cos(t) + dv * std::sin(t);
  y = -du * std::sin(t) + dv * std::cos(t);
  z = g.height - gis.origin_h;
  return true;
}

}  // namespace dino8::kernel
