// SQ23 interop squad: geographic and projected coordinate systems assigned to a drawing (geo_crs.h).
//
// Row D8-AUTOCAD-CLOUD-0066: assign a geographic or a projected (UTM / Transverse Mercator) coordinate system, with its datum, to a drawing apart from the user
// and world coordinate systems, and carry model points to latitude / longitude on WGS84 including projection and datum effects.
// -> Sq23InteropGisTransverseMercator, Sq23InteropGisUtmZonesAndRefusals, Sq23InteropGisEcef, Sq23InteropGisDatumShift, Sq23InteropGisDrawingPlacement
//
// ORACLE (tests/extra/sq23_interop_geo_support.h, none of it shared with the library): the meridian arc by numerical integration; Snyder's series for the
// Transverse Mercator in powers of (lambda - lambda0) cos phi; the textbook geodetic -> geocentric formula; the position-vector Helmert formula (EPSG method
// 9606) written out component by component. Hand-worked facts: on the central meridian the easting is the false easting and the northing is the false northing
// plus k0 times the meridian arc; zone z has its central meridian at 6 z - 183 degrees; model placement is u = u0 + s (x cos t - y sin t), v = v0 + s (x sin t
// + y cos t).
//
// Clauses: t1 central meridian and off-meridian points of a zone agree with the reference series within 1 mm in both directions (forward and inverse), the
//   equator, the southern false northing, the inverse recovers the point to 1e-10 degree; u1 zone of a longitude (edges and the date line), central meridian of
//   every zone, refusals (zone 0, 61, 12 degrees from the central meridian, NaN, latitude 91); d1 a translation-only datum shift moves the geocentric position by
//   exactly the translation, a seven-parameter shift follows the spelled-out formula, the ellipsoid of the datum is used (Clarke 1866 vs WGS84 give another
//   latitude), the reverse restores the point, an identity shift of a WGS84 datum changes nothing; p1 placement: origin, rotation, scale, height, geographic
//   system, both refusals (latitude and longitude beyond range), non-positive scale, NaN, and the model -> WGS84 -> model round trip of 60 points.
// ============================================================================================================================================
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/geo_crs.h"
#include "sq23_interop_geo_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
namespace g = sq23g;

TransverseMercator Utm(int zone, bool north = true) {
  TransverseMercator p;
  UtmProjection(zone, north, p);
  return p;
}

}  // namespace

D8_EXTRA_TEST(Sq23InteropGisTransverseMercator) {
  using d8test::Check;
  const g::Ell w = g::Wgs84();
  // t1: central meridian of zone 31 (3 degrees east): easting 500000, northing k0 * arc.
  const TransverseMercator z31 = Utm(31);
  bool cm_ok = true;
  for (double lat : {0.0, 10.0, 33.3, 45.0, 60.0, 75.0, -45.0, -80.0}) {
    double e, n;
    const bool ok = TmForward(z31, lat, 3.0, e, n);
    const double want_n = 0.9996 * (lat >= 0 ? 1 : -1) * g::RefMeridian(w, g::Rad(std::fabs(lat)));
    if (!ok || !(std::fabs(e - 500000.0) <= 1e-6) || !(std::fabs(n - want_n) <= 1e-3)) cm_ok = false;
  }
  Check(cm_ok, "tm: on the central meridian the easting is 500000 and the northing is k0 times the meridian arc (within 1 mm), 8 latitudes");
  // Off the central meridian: against the series, within 1 mm.
  bool fwd_ok = true, inv_ok = true;
  int count = 0;
  for (double lat : {0.0, 20.0, 40.0, 50.0, 65.0, -30.0})
    for (double dl : {-3.0, -1.5, 0.5, 1.5, 3.0}) {
      double e, n;
      if (!TmForward(z31, lat, 3.0 + dl, e, n)) { fwd_ok = false; continue; }
      double x, y;
      g::RefTm(w, 0.9996, 3.0, lat, 3.0 + dl, x, y);
      if (!(std::fabs(e - (500000.0 + x)) <= 1e-3) || !(std::fabs(n - y) <= 1e-3)) fwd_ok = false;
      double la, lo;
      if (!TmInverse(z31, e, n, la, lo) || !(std::fabs(la - lat) <= 1e-10) || !(std::fabs(lo - (3.0 + dl)) <= 1e-10)) inv_ok = false;
      ++count;
    }
  Check(count == 30 && fwd_ok, "tm: 30 points off the central meridian match the reference series within 1 mm");
  Check(inv_ok, "tm: the inverse recovers latitude and longitude of each of those points to 1e-10 degree");
  // Published example (Snyder, p. 269): Clarke 1866, lat 40.5, lon -73.5, central meridian -75, k0 = 0.9996, no false origin: x = 127106.5, y = 4484124.4.
  TransverseMercator sn;
  sn.ellipsoid.a = 6378206.4;
  sn.ellipsoid.inv_f = 1.0 / g::Clarke1866().f;
  sn.lon0 = -75.0;
  sn.false_easting = 0;
  double e, n;
  Check(TmForward(sn, 40.5, -73.5, e, n) && std::fabs(e - 127106.5) < 0.06 && std::fabs(n - 4484124.4) < 0.06, "tm: the Clarke 1866 worked example gives 127106.5, 4484124.4 within the printed 0.1 m");
  // Equator and the origin.
  Check(TmForward(z31, 0.0, 3.0, e, n) && std::fabs(e - 500000.0) < 1e-9 && std::fabs(n) < 1e-9, "tm: the equator on the central meridian is (500000, 0)");
  TransverseMercator s31 = Utm(31, false);
  Check(TmForward(s31, 0.0, 3.0, e, n) && std::fabs(e - 500000.0) < 1e-9 && std::fabs(n - 1e7) < 1e-9, "tm: the southern zone has a false northing of 10,000,000");
  Check(TmForward(s31, -45.0, 3.0, e, n) && std::fabs(n - (1e7 - 0.9996 * g::RefMeridian(w, g::Rad(45)))) < 1e-3, "tm: the southern northing at -45 degrees is 1e7 - k0 times the arc");
  // Symmetry: east and west of the central meridian give mirrored eastings, same northing.
  double e1, n1, e2, n2;
  Check(TmForward(z31, 52.0, 5.0, e1, n1) && TmForward(z31, 52.0, 1.0, e2, n2) && std::fabs((e1 - 500000.0) + (e2 - 500000.0)) < 1e-6 && std::fabs(n1 - n2) < 1e-6 && e1 > 500000.0, "tm: 2 degrees east and west are mirror images");
  // Origin latitude: with lat0 = 45 the northing of lat 45 on the central meridian is the false northing; north of it by the arc difference.
  TransverseMercator o45 = Utm(31);
  o45.lat0 = 45.0;
  o45.false_northing = 1000.0;
  double nn;
  Check(TmForward(o45, 45.0, 3.0, e, nn) && std::fabs(nn - 1000.0) < 1e-6, "tm: the origin latitude has the false northing");
  Check(TmForward(o45, 46.0, 3.0, e, nn) && std::fabs(nn - (1000.0 + 0.9996 * (g::RefMeridian(w, g::Rad(46)) - g::RefMeridian(w, g::Rad(45))))) < 1e-3, "tm: one degree north of the origin latitude");
  double la, lo;
  Check(TmInverse(o45, e, nn, la, lo) && std::fabs(la - 46.0) < 1e-10 && std::fabs(lo - 3.0) < 1e-10, "tm: the inverse honours the origin latitude");
  // A different ellipsoid changes the result (control): the Clarke 1866 ellipsoid in the same zone.
  TransverseMercator cl = Utm(31);
  cl.ellipsoid.a = 6378206.4;
  cl.ellipsoid.inv_f = 1.0 / g::Clarke1866().f;
  Check(TmForward(cl, 45.0, 4.0, e, n) && TmForward(z31, 45.0, 4.0, e1, n1) && std::fabs(n - n1) > 10.0, "tm: control: another ellipsoid gives a clearly different northing");
  // Sphere (inv_f = 0): on the central meridian, northing = k0 a phi.
  TransverseMercator sp = Utm(31);
  sp.ellipsoid.a = 6371000.0;
  sp.ellipsoid.inv_f = 0;
  Check(TmForward(sp, 30.0, 3.0, e, n) && std::fabs(n - 0.9996 * 6371000.0 * g::Rad(30)) < 1e-6, "tm: on a sphere the northing on the central meridian is k0 * R * phi");
  // For a sphere the forward formulas are closed: x = k0 R atanh(cos phi sin dl), y = k0 R atan2(tan phi, cos dl).
  {
    const double phi = g::Rad(40), dl = g::Rad(2);
    const double wx = 0.9996 * 6371000.0 * std::atanh(std::cos(phi) * std::sin(dl));
    const double wy = 0.9996 * 6371000.0 * std::atan2(std::tan(phi), std::cos(dl));
    Check(TmForward(sp, 40.0, 5.0, e, n) && std::fabs(e - (500000.0 + wx)) < 1e-6 && std::fabs(n - wy) < 1e-6, "tm: on a sphere the point 2 degrees off the central meridian follows the closed form");
  }
}

D8_EXTRA_TEST(Sq23InteropGisUtmZonesAndRefusals) {
  using d8test::Check;
  // u1: the zone of a longitude: 1 + floor((lon + 180) / 6); 180 belongs to 60.
  Check(UtmZoneOf(-180) == 1 && UtmZoneOf(-174.0001) == 1 && UtmZoneOf(-174) == 2 && UtmZoneOf(0) == 31 && UtmZoneOf(-0.0001) == 30 && UtmZoneOf(3) == 31 && UtmZoneOf(5.9999) == 31 && UtmZoneOf(6) == 32 &&
            UtmZoneOf(174) == 60 && UtmZoneOf(179.9999) == 60 && UtmZoneOf(180) == 60 && UtmZoneOf(15) == 33,
        "utm: zone of a longitude at the edges, the meridian 0, the date line");
  Check(UtmZoneOf(-181) == 1 && UtmZoneOf(-1000) == 1 && UtmZoneOf(181) == 60 && UtmZoneOf(1000) == 60, "utm: longitudes beyond the date line stay in zones 1 and 60");
  bool cm = true;
  for (int z = 1; z <= 60; ++z) {
    TransverseMercator p;
    if (!UtmProjection(z, true, p) || !(std::fabs(p.lon0 - (6.0 * z - 183.0)) <= 1e-12) || p.k0 != 0.9996 || p.false_easting != 500000.0 || p.false_northing != 0.0) cm = false;
    if (!UtmProjection(z, false, p) || p.false_northing != 1e7) cm = false;
    if (UtmZoneOf(6.0 * z - 183.0) != z) cm = false;  // the centre of each zone is in that zone
  }
  Check(cm, "utm: for every zone 1..60 the central meridian is 6 z - 183, k0 0.9996, false easting 500000, false northing 0 / 1e7 south");
  TransverseMercator p;
  std::string err;
  Check(!UtmProjection(0, true, p, &err) && !err.empty() && !UtmProjection(61, true, p) && !UtmProjection(-3, false, p), "utm: zones 0, 61 and -3 are refused with a message");
  double e, n, la, lo;
  const TransverseMercator z33 = [] { TransverseMercator q; UtmProjection(33, true, q); return q; }();  // central meridian 15
  Check(TmForward(z33, 50.0, 24.9, e, n) && !TmForward(z33, 50.0, 25.1, e, n) && !TmForward(z33, 50.0, 4.9, e, n) && TmForward(z33, 50.0, 5.1, e, n), "utm: a point up to 10 degrees from the central meridian projects, beyond that it is refused");
  Check(!TmForward(z33, std::nan(""), 15, e, n) && !TmForward(z33, 50, std::nan(""), e, n) && !TmForward(z33, 91, 15, e, n) && !TmForward(z33, -90.5, 15, e, n), "utm: NaN and latitudes beyond 90 are refused");
  Check(!TmInverse(z33, std::nan(""), 5e6, la, lo) && !TmInverse(z33, 5e5, INFINITY, la, lo), "utm: the inverse refuses non-finite input");
  Check(TmForward(z33, 90.0, 15.0, e, n) && std::isfinite(n) && std::fabs(e - 500000.0) < 1e-6, "utm: the north pole is on the central meridian");
  // Dateline wrap: longitude 179 in zone 1 (central -177): 356 degrees apart = 4 degrees east of the meridian? 179 - (-177) = 356 -> -4 -> west by 4 degrees.
  const TransverseMercator z1 = [] { TransverseMercator q; UtmProjection(1, true, q); return q; }();
  double e179, n179, em, nm;
  Check(TmForward(z1, 40.0, 179.0, e179, n179) && TmForward(z1, 40.0, -177.0 - 4.0, em, nm) && std::fabs(e179 - em) < 1e-6 && std::fabs(n179 - nm) < 1e-6, "utm: a longitude 4 degrees across the date line wraps to the matching longitude");
  // The same from the other side: zone 60 (central meridian 177), longitude -179 is 4 degrees east of it (lon 181).
  const TransverseMercator z60 = [] { TransverseMercator q; UtmProjection(60, true, q); return q; }();
  double e181, n181, ew, nw;
  Check(TmForward(z60, 40.0, -179.0, ew, nw) && TmForward(z60, 40.0, 181.0, e181, n181) && std::fabs(ew - e181) < 1e-6 && std::fabs(nw - n181) < 1e-6 && ew > 500000.0 + 300000.0, "utm: longitude -179 in zone 60 wraps to 4 degrees east of its meridian (181)");
  // Control: the same point in zone 31 is refused (far from its meridian).
  Check(!TmForward(Utm(31), 40.0, 179.0, e, n), "utm: control: longitude 179 in zone 31 is too far from the central meridian");
}

D8_EXTRA_TEST(Sq23InteropGisEcef) {
  using d8test::Check;
  // The geocentric formulas against the textbook ones in the support header, and the reverse over latitudes from the pole to the equator.
  Ellipsoid wgs;
  Ellipsoid clarke;
  clarke.a = 6378206.4;
  clarke.inv_f = 1.0 / g::Clarke1866().f;
  bool fwd = true, rev = true;
  int n = 0;
  for (const Ellipsoid* e : {&wgs, &clarke})
    for (double lat : {-89.9, -60.0, -1e-3, 0.0, 1e-3, 30.0, 45.0, 89.9, 90.0, -90.0})
      for (double lon : {-179.5, -90.0, 0.0, 12.25, 180.0})
        for (double h : {-100.0, 0.0, 8000.0}) {
          const g::Ell ref{e->a, 1.0 / e->inv_f};
          const auto want = g::RefEcef(ref, lat, lon, h);
          const auto got = GeodeticToEcef(*e, Geodetic{lat, lon, h});
          for (int k = 0; k < 3; ++k)
            if (!(std::fabs(got[static_cast<size_t>(k)] - want[static_cast<size_t>(k)]) <= 1e-6)) fwd = false;
          const Geodetic back = EcefToGeodetic(*e, got);
          const bool pole = std::fabs(lat) == 90.0;
          double dlon = std::fabs(back.lon - lon);
          if (dlon > 180) dlon = 360 - dlon;
          if (!(std::fabs(back.lat - lat) <= 1e-9) || !(std::fabs(back.height - h) <= 1e-6) || (!pole && !(dlon <= 1e-9))) rev = false;
          ++n;
        }
  Check(n == 300, "ecef: 300 positions on two ellipsoids");
  Check(fwd, "ecef: geodetic -> geocentric equals the textbook formula within 1 micrometre (poles, equator, +-60, +-0.001, heights -100, 0, 8000)");
  Check(rev, "ecef: geocentric -> geodetic returns latitude (1e-9 degree), longitude and height (1 micrometre) at every one of them");
  // Closed forms: on the equator at longitude 0 the point is (a + h, 0, 0); at the pole (0, 0, b + h) with b = a (1 - f).
  auto eq = GeodeticToEcef(wgs, Geodetic{0, 0, 10});
  Check(std::fabs(eq[0] - 6378147.0) < 1e-9 && std::fabs(eq[1]) < 1e-9 && std::fabs(eq[2]) < 1e-9, "ecef: the equator point at longitude 0, height 10 is (a + 10, 0, 0)");
  auto pole = GeodeticToEcef(wgs, Geodetic{90, 0, 10});
  const double b = 6378137.0 * (1 - 1 / 298.257223563);
  Check(std::fabs(pole[0]) < 1e-6 && std::fabs(pole[2] - (b + 10)) < 1e-9, "ecef: the pole at height 10 is (0, 0, b + 10), b = 6356752.314245");
  {
    // Points exactly on the polar axis (x = y = 0) have no longitude; latitude is +-90 and the height is the distance beyond b.
    const Geodetic np = EcefToGeodetic(wgs, {0.0, 0.0, b + 10});
    const Geodetic sp2 = EcefToGeodetic(wgs, {0.0, 0.0, -(b + 10)});
    Check(std::fabs(np.lat - 90.0) <= 1e-9 && std::fabs(np.height - 10.0) <= 1e-6 && std::fabs(sp2.lat + 90.0) <= 1e-9 && std::fabs(sp2.height - 10.0) <= 1e-6, "ecef: points on the polar axis are latitude +-90 with height = distance beyond b");
    const Geodetic inside = EcefToGeodetic(wgs, {0.0, 0.0, b - 100});
    Check(std::fabs(inside.lat - 90.0) <= 1e-9 && std::fabs(inside.height + 100.0) <= 1e-6, "ecef: a point 100 m below the pole on the axis has height -100");
    const Geodetic eq = EcefToGeodetic(wgs, {6378137.0 + 50.0, 0.0, 0.0});
    Check(std::fabs(eq.lat) <= 1e-12 && std::fabs(eq.lon) <= 1e-12 && std::fabs(eq.height - 50.0) <= 1e-6, "ecef: a point on the equator plane at (a + 50, 0, 0) has height 50");
  }
  auto east = GeodeticToEcef(wgs, Geodetic{0, 90, 0});
  Check(std::fabs(east[0]) < 1e-6 && std::fabs(east[1] - 6378137.0) < 1e-9, "ecef: the equator at longitude 90 is (0, a, 0)");
  // A sphere: the geocentric radius is R + h everywhere.
  Ellipsoid sph;
  sph.a = 6371000.0;
  sph.inv_f = 0;
  const auto sp = GeodeticToEcef(sph, Geodetic{37.5, -122.25, 1000});
  Check(std::fabs(std::sqrt(sp[0] * sp[0] + sp[1] * sp[1] + sp[2] * sp[2]) - 6372000.0) < 1e-6, "ecef: on a sphere the geocentric distance is R + h");
  const Geodetic sb = EcefToGeodetic(sph, sp);
  Check(std::fabs(sb.lat - 37.5) < 1e-9 && std::fabs(sb.lon + 122.25) < 1e-9 && std::fabs(sb.height - 1000) < 1e-6, "ecef: and the reverse on a sphere");
}

D8_EXTRA_TEST(Sq23InteropGisDatumShift) {
  using d8test::Check;
  const g::Ell w = g::Wgs84(), cl = g::Clarke1866();
  // d1: translation only, geographic drawing on a Clarke 1866 datum with T = (-8, 160, 176): the geocentric position moves by exactly T.
  DrawingGis gis;
  gis.kind = GisKind::Geographic;
  gis.datum.name = "Clarke 1866 test datum";
  gis.datum.ellipsoid.a = 6378206.4;
  gis.datum.ellipsoid.inv_f = 1.0 / cl.f;
  gis.datum.to_wgs84.tx = -8;
  gis.datum.to_wgs84.ty = 160;
  gis.datum.to_wgs84.tz = 176;
  Geodetic out;
  Check(ModelToWgs84(gis, -100.0, 40.0, 25.0, out), "datum: a geographic point on the shifted datum converts");
  const auto src = g::RefEcef(cl, 40.0, -100.0, 25.0);
  const auto dst = g::RefEcef(w, out.lat, out.lon, out.height);
  Check(std::fabs(dst[0] - (src[0] - 8)) < 1e-6 && std::fabs(dst[1] - (src[1] + 160)) < 1e-6 && std::fabs(dst[2] - (src[2] + 176)) < 1e-6, "datum: the geocentric position moved by exactly (-8, 160, 176) m");
  // The ellipsoid change and the translation nearly cancel in latitude here (about 1 m), in longitude they add to about 35 m: a clearly non-zero, small shift.
  Check(std::fabs(out.lon + 100.0) > 1e-4 && std::fabs(out.lon + 100.0) < 1e-3 && std::fabs(out.lat - 40.0) < 1e-3, "datum: the shift is of the size of tens of metres in longitude, not zero and not degrees");
  // The ellipsoid matters: with no translation, Clarke 1866 coordinates are still different on WGS84 (different axes).
  DrawingGis only_ell = gis;
  only_ell.datum.to_wgs84 = Helmert();
  Check(ModelToWgs84(only_ell, -100.0, 40.0, 25.0, out) && std::fabs(out.lat - 40.0) > 1e-6, "datum: a datum with another ellipsoid and no translation still moves the point");
  const auto dst2 = g::RefEcef(w, out.lat, out.lon, out.height);
  Check(std::fabs(dst2[0] - src[0]) < 1e-6 && std::fabs(dst2[1] - src[1]) < 1e-6 && std::fabs(dst2[2] - src[2]) < 1e-6, "datum: with no translation the geocentric position is unchanged");
  // Same semi-major axis as WGS84 but another flattening (a sphere of radius a) is another datum: the point at latitude 45 moves by kilometres.
  DrawingGis sphere;
  sphere.kind = GisKind::Geographic;
  sphere.datum.ellipsoid.a = 6378137.0;
  sphere.datum.ellipsoid.inv_f = 0;
  Check(ModelToWgs84(sphere, 10.0, 45.0, 0.0, out) && std::fabs(out.lat - 45.0) > 0.05 && std::fabs(out.height) > 5000.0, "datum: an ellipsoid with the semi-major axis of WGS84 and another flattening still moves the point (about 0.19 degrees, 21 km)");
  // Seven parameters: rx = 0.5", ry = -0.3", rz = 0.8", s = 2 ppm, T = (10, -20, 30). X' = T + (1+s)(R X), R from EPSG 9606, written out.
  gis.datum.to_wgs84 = Helmert{10, -20, 30, 0.5, -0.3, 0.8, 2.0};
  Check(ModelToWgs84(gis, -100.0, 40.0, 25.0, out), "datum: seven parameters convert");
  const double as = g::kPi / 648000.0, rx = 0.5 * as, ry = -0.3 * as, rz = 0.8 * as, k = 1 + 2e-6;
  const double X = src[0], Y = src[1], Z = src[2];
  const std::array<double, 3> want = {10 + k * (X - rz * Y + ry * Z), -20 + k * (rz * X + Y - rx * Z), 30 + k * (-ry * X + rx * Y + Z)};
  const auto got = g::RefEcef(w, out.lat, out.lon, out.height);
  Check(std::fabs(got[0] - want[0]) < 1e-6 && std::fabs(got[1] - want[1]) < 1e-6 && std::fabs(got[2] - want[2]) < 1e-6, "datum: the seven-parameter result follows the position vector formula");
  // Each parameter matters (controls): without the rotation the result differs by more than a metre at this size (rz 0.8" is 25 m on the ground at the radius).
  DrawingGis no_rot = gis;
  no_rot.datum.to_wgs84.rx = no_rot.datum.to_wgs84.ry = no_rot.datum.to_wgs84.rz = 0;
  Geodetic o2;
  Check(ModelToWgs84(no_rot, -100.0, 40.0, 25.0, o2) && std::fabs(g::RefEcef(w, o2.lat, o2.lon, o2.height)[1] - got[1]) > 1.0, "datum: control: dropping the rotations changes the position by more than a metre");
  DrawingGis no_scale = gis;
  no_scale.datum.to_wgs84.scale_ppm = 0;
  Check(ModelToWgs84(no_scale, -100.0, 40.0, 25.0, o2) && std::fabs(g::RefEcef(w, o2.lat, o2.lon, o2.height)[1] - got[1]) > 5.0, "datum: control: dropping the 2 ppm scale moves the geocentric Y by more than 5 m (2 ppm of 4.9e6 m)");
  // Reverse: the point comes back within 1e-6 m (the linear map is inverted exactly).
  double x, y, z;
  Check(Wgs84ToModel(gis, out, x, y, z) && std::fabs(x + 100.0) < 1e-9 && std::fabs(y - 40.0) < 1e-9 && std::fabs(z - 25.0) < 1e-6, "datum: the reverse of the seven-parameter shift restores the point (1e-9 degree, 1e-6 m)");
  // A shift whose linear part is singular (scale of -1,000,000 ppm makes 1 + s = 0) cannot be undone: refused with a message, outputs untouched.
  {
    DrawingGis sing = gis;
    sing.datum.to_wgs84 = Helmert{1, 2, 3, 0, 0, 0, -1e6};
    double bx = 7, by = 8, bz = 9;
    std::string serr;
    Geodetic any;
    any.lat = 10;
    any.lon = 20;
    Check(!Wgs84ToModel(sing, any, bx, by, bz, &serr) && serr.find("cannot be undone") != std::string::npos && bx == 7 && by == 8 && bz == 9, "datum: a singular shift cannot be undone: refused with a message, the outputs are untouched");
    sing.datum.to_wgs84.scale_ppm = -999999.0;
    Check(Wgs84ToModel(sing, any, bx, by, bz), "datum: control: a shift with 1 + s = 0.000001 is invertible");
  }
  // Identity on WGS84: nothing changes.
  DrawingGis plain;
  plain.kind = GisKind::Geographic;
  Check(ModelToWgs84(plain, 12.5, -33.25, 7.0, out) && out.lon == 12.5 && out.lat == -33.25 && out.height == 7.0, "datum: WGS84 with no shift leaves longitude, latitude and height exactly as given");
  // Large rotation parameters of the size used between old datums (a few arc-seconds) stay consistent in the round trip over many points.
  gis.datum.to_wgs84 = Helmert{-446.448, 125.157, -542.06, -0.1502, -0.247, -0.8421, 20.4894};
  bool all = true;
  for (int i = 0; i < 40; ++i) {
    const double lo2 = -8.0 + i * 0.4, la2 = -60.0 + i * 3.0;
    if (!ModelToWgs84(gis, lo2, la2, 100.0 + i, out) || !Wgs84ToModel(gis, out, x, y, z) || !(std::fabs(x - lo2) <= 1e-9) || !(std::fabs(y - la2) <= 1e-9) || !(std::fabs(z - (100.0 + i)) <= 1e-5)) all = false;
  }
  Check(all, "datum: a shift with arc-second rotations and 20 ppm round-trips 40 positions across the globe");
}

D8_EXTRA_TEST(Sq23InteropGisDrawingPlacement) {
  using d8test::Check;
  const g::Ell w = g::Wgs84();
  // p1: projected drawing on UTM 33 N (central meridian 15), the model origin at (500000, 5000000), rotation 0, scale 1.
  DrawingGis gis;
  gis.kind = GisKind::Projected;
  UtmProjection(33, true, gis.projection);
  gis.origin_u = 500000;
  gis.origin_v = 5000000;
  gis.origin_h = 100;
  Geodetic out;
  Check(ModelToWgs84(gis, 0, 0, 12.5, out), "place: the model origin converts");
  // Hand: longitude is the central meridian 15; the latitude has meridian arc 5000000 / 0.9996.
  const double lat0 = g::RefLatFromMeridian(w, 5000000.0 / 0.9996);
  Check(std::fabs(out.lon - 15.0) < 1e-10 && std::fabs(out.lat - lat0) < 1e-9 && std::fabs(out.height - 112.5) < 1e-9, "place: the origin is on the central meridian at the latitude of the arc, height 100 + 12.5");
  // Rotation 90 degrees: the model's +x points north (t = 90: u = u0 - y, v = v0 + x). Point (100, 0) -> (500000, 5000100).
  gis.rotation_deg = 90;
  Check(ModelToWgs84(gis, 100, 0, 0, out) && std::fabs(out.lon - 15.0) < 1e-10 && std::fabs(out.lat - g::RefLatFromMeridian(w, 5000100.0 / 0.9996)) < 1e-9, "place: rotation 90: model +x runs north");
  // Model (0, 100) with rotation 90: u = 500000 - 100, v = 5000000: the forward series of the result gives (499900, 5000000).
  Check(ModelToWgs84(gis, 0, 100, 0, out), "place: rotation 90, point (0,100)");
  {
    double x, y;
    g::RefTm(w, 0.9996, 15.0, out.lat, out.lon, x, y);
    Check(std::fabs(500000.0 + x - 499900.0) < 1e-3 && std::fabs(y - 5000000.0) < 1e-3, "place: rotation 90: model +y runs west (499900, 5000000)");
  }
  // Scale 2 with rotation 30: model (10, 20): u = 500000 + 2 (10 cos30 - 20 sin30) = 500000 + 2 (8.660254 - 10) ; v = 5000000 + 2 (10 sin30 + 20 cos30).
  gis.rotation_deg = 30;
  gis.scale = 2.0;
  Check(ModelToWgs84(gis, 10, 20, 0, out), "place: rotation 30, scale 2");
  {
    const double u = 500000.0 + 2 * (10 * std::cos(g::Rad(30)) - 20 * std::sin(g::Rad(30)));
    const double v = 5000000.0 + 2 * (10 * std::sin(g::Rad(30)) + 20 * std::cos(g::Rad(30)));
    double x, y;
    g::RefTm(w, 0.9996, 15.0, out.lat, out.lon, x, y);
    Check(std::fabs(500000.0 + x - u) < 1e-3 && std::fabs(y - v) < 1e-3, "place: rotation 30 and scale 2 give the hand-computed easting and northing (1 mm)");
  }
  // Round trip of 60 points with rotation, scale and a datum shift.
  gis.datum.name = "shifted";
  gis.datum.to_wgs84 = Helmert{-8, 160, 176, 0.1, -0.2, 0.3, 1.5};
  gis.datum.ellipsoid.a = 6378206.4;
  gis.datum.ellipsoid.inv_f = 1.0 / g::Clarke1866().f;
  gis.rotation_deg = 33;
  gis.scale = 1.5;
  bool rt = true;
  double maxe = 0;
  for (int i = 0; i < 60; ++i) {
    const double x = -1000 + 33.3 * i, y = 700 - 17.1 * i, z = -5 + i;
    double bx, by, bz;
    if (!ModelToWgs84(gis, x, y, z, out) || !Wgs84ToModel(gis, out, bx, by, bz)) { rt = false; continue; }
    maxe = std::fmax(maxe, std::fmax(std::fabs(bx - x), std::fmax(std::fabs(by - y), std::fabs(bz - z))));
  }
  Check(rt && maxe < 1e-6, "place: 60 model points go to WGS84 and back within 1 micrometre");
  // Geographic drawing: the model is longitude, latitude. Origin (10, 50), model (0.5, -1) -> (10.5, 49).
  DrawingGis geo;
  geo.kind = GisKind::Geographic;
  geo.origin_u = 10;
  geo.origin_v = 50;
  Check(ModelToWgs84(geo, 0.5, -1.0, 3.0, out) && std::fabs(out.lon - 10.5) < 1e-12 && std::fabs(out.lat - 49.0) < 1e-12 && std::fabs(out.height - 3.0) < 1e-12, "place: a geographic drawing adds the model offset to longitude and latitude");
  geo.rotation_deg = 90;
  Check(ModelToWgs84(geo, 1.0, 0.0, 0, out) && std::fabs(out.lon - 10.0) < 1e-12 && std::fabs(out.lat - 51.0) < 1e-12, "place: a geographic drawing rotated 90 degrees sends +x to latitude");
  geo.rotation_deg = 0;
  geo.scale = 0.001;
  Check(ModelToWgs84(geo, 1000, 2000, 0, out) && std::fabs(out.lon - 11.0) < 1e-12 && std::fabs(out.lat - 52.0) < 1e-12, "place: a geographic drawing with scale 0.001 degree per unit");
  // Refusals leave `out` alone: latitude and longitude beyond range, scale, NaN.
  std::string err;
  Geodetic keep;
  keep.lat = 7;
  out = keep;
  geo.scale = 1;
  geo.origin_v = 89.9;
  Check(!ModelToWgs84(geo, 0, 0.2, 0, out, &err) && out.lat == 7 && !err.empty(), "place: a latitude of 90.1 is refused with a message");
  Check(ModelToWgs84(geo, 0, 0.1, 0, out) && std::fabs(out.lat - 90.0) < 1e-12, "place: control: a latitude of exactly 90 is allowed");
  geo.origin_v = 0;
  geo.origin_u = 179.9;
  Check(!ModelToWgs84(geo, 0.2, 0, 0, out) && ModelToWgs84(geo, 0.1, 0, 0, out), "place: a longitude beyond 180 is refused, 180 itself is allowed");
  geo.origin_u = -179.9;
  Check(!ModelToWgs84(geo, -0.2, 0, 0, out), "place: a longitude below -180 is refused");
  geo.origin_u = 0;
  geo.scale = 0;
  {
    double bx, by, bz;
    Check(!ModelToWgs84(geo, 1, 1, 0, out) && !Wgs84ToModel(geo, keep, bx, by, bz), "place: a scale of 0 is refused both ways");
  }
  geo.scale = -1;
  Check(!ModelToWgs84(geo, 1, 1, 0, out), "place: a negative scale is refused");
  geo.scale = 1;
  Check(!ModelToWgs84(geo, std::nan(""), 1, 0, out) && !ModelToWgs84(geo, 1, INFINITY, 0, out), "place: a non-finite model point is refused");
  {
    DrawingGis proj;
    proj.kind = GisKind::Projected;
    UtmProjection(33, true, proj.projection);
    proj.origin_u = 500000;
    proj.origin_v = 5000000;
    int refused = 0, total = 0;
    for (const DrawingGis* d : {&geo, &proj})
      for (int field = 0; field < 3; ++field)
        for (double bad : {std::nan(""), HUGE_VAL, -HUGE_VAL}) {
          double c[3] = {1, 1, 1};
          c[field] = bad;
          Geodetic o3;
          ++total;
          if (!ModelToWgs84(*d, c[0], c[1], c[2], o3)) ++refused;
        }
    Check(total == 18 && refused == 18, "place: NaN and +-infinity in x, y or z are refused for a geographic and for a projected drawing");
  }
}
