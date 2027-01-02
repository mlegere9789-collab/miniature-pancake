#pragma once

#include <array>
#include <string>

namespace dino8::kernel {

// Geographic and projected coordinate systems for a drawing, kept apart from the user and world coordinate systems of the drawing: the model coordinates are
// placed in a coordinate system (a position and a turn), and from there a point is carried to latitude / longitude on the WGS84 ellipsoid, through the projection
// and the datum shift.
//
// Ellipsoid: semi-major axis a (metres) and inverse flattening 1/f. Geodetic coordinates: latitude and longitude in degrees (north and east positive), height
// above the ellipsoid in metres.
struct Ellipsoid {
  double a = 6378137.0;
  double inv_f = 298.257223563;  // WGS84; 0 means a sphere
};

struct Geodetic {
  double lat = 0, lon = 0, height = 0;
};

// Geocentric (earth-centred, earth-fixed) cartesian coordinates of a geodetic position, and back (the reverse is solved to 1e-12 degree).
std::array<double, 3> GeodeticToEcef(const Ellipsoid& e, const Geodetic& g);
Geodetic EcefToGeodetic(const Ellipsoid& e, const std::array<double, 3>& x);

// Seven-parameter datum shift to WGS84 in the position vector convention: X' = T + (1 + s) R X with
//   R = [[1, -rz, ry], [rz, 1, -rx], [-ry, rx, 1]], rx, ry, rz in arc-seconds turned to radians, s in parts per million, T in metres.
struct Helmert {
  double tx = 0, ty = 0, tz = 0;
  double rx = 0, ry = 0, rz = 0;  // arc-seconds
  double scale_ppm = 0;
  bool IsIdentity() const { return tx == 0 && ty == 0 && tz == 0 && rx == 0 && ry == 0 && rz == 0 && scale_ppm == 0; }
};

// A geodetic datum: its ellipsoid and the shift of its geocentric coordinates to WGS84.
struct Datum {
  std::string name = "WGS84";
  Ellipsoid ellipsoid;
  Helmert to_wgs84;
};

// Transverse Mercator projection (the UTM family): central meridian, scale on it, false origin; the origin latitude defaults to the equator. Series of
// Krueger (sixth order in the third flattening), accurate to well under a millimetre within 5 degrees of the central meridian, and the exact reverse.
struct TransverseMercator {
  Ellipsoid ellipsoid;
  double lat0 = 0;           // degrees
  double lon0 = 0;           // degrees
  double k0 = 0.9996;
  double false_easting = 500000.0;
  double false_northing = 0.0;
};

// Projects (lat, lon) in degrees to (easting, northing) metres; false for non-finite input, a latitude outside +-90 or a point more than 10 degrees of
// longitude from the central meridian.
bool TmForward(const TransverseMercator& p, double lat, double lon, double& easting, double& northing);
bool TmInverse(const TransverseMercator& p, double easting, double northing, double& lat, double& lon);

// UTM zone 1..60 on the WGS84 ellipsoid: central meridian -183 + 6 zone degrees, scale 0.9996, false easting 500000, false northing 0 in the northern and
// 10,000,000 in the southern hemisphere. Zone numbers outside 1..60 are refused.
bool UtmProjection(int zone, bool north, TransverseMercator& out, std::string* error = nullptr);
// The zone of a longitude (-180 <= lon <= 180): 1 + floor((lon + 180) / 6), the longitude 180 belonging to zone 60.
int UtmZoneOf(double lon);

// What is assigned to a drawing: either a geographic system (the model, after placement, is longitude, latitude in degrees and height in metres) or a
// projected one (easting, northing, height in metres of the Transverse Mercator `projection`), on a datum.
// Placement of the model's coordinates (x, y, z) in that system: with t the angle in degrees from the system's east axis (the x axis of the system) to the
// model's x axis, counter-clockwise,
//   u = origin_u + scale * (x cos t - y sin t),   v = origin_v + scale * (x sin t + y cos t),   h = origin_h + z
// where (u, v) is (easting, northing) or (longitude, latitude); scale is system units per model unit (> 0).
enum class GisKind { Geographic, Projected };
struct DrawingGis {
  GisKind kind = GisKind::Projected;
  Datum datum;
  TransverseMercator projection;
  double origin_u = 0, origin_v = 0, origin_h = 0;
  double rotation_deg = 0;
  double scale = 1.0;
};

// A model point to latitude, longitude, height on WGS84 (through the projection, then the datum shift); false (out untouched) for a point that does not
// make a valid position (non-finite input, latitude beyond +-90 or longitude beyond +-180 for a geographic system, a scale that is not positive).
bool ModelToWgs84(const DrawingGis& gis, double x, double y, double z, Geodetic& out, std::string* error = nullptr);
// The reverse. The datum shift is undone exactly (the linear map is inverted, not approximated by the negated parameters).
bool Wgs84ToModel(const DrawingGis& gis, const Geodetic& wgs84, double& x, double& y, double& z, std::string* error = nullptr);

}  // namespace dino8::kernel
