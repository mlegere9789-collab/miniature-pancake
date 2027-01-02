// SQ12 interop squad: IFC georeference on export (IfcProjectedCRS, IfcMapConversion, IfcSite position) written by dino8::kernel::WriteIfc4.
//
// Rows: D8-ARCHICAD-IFC-0017 (georeference from the survey point)  -> Sq12InteropIfcGeorefMapConversion, Sq12InteropIfcGeorefSitePosition
//       D8-REVIT-CENSUS-2407 (IFC export: geographic reference)   -> Sq12InteropIfcGeorefMapConversion, Sq12InteropIfcGeorefSitePosition
//
// ORACLE. The IFC4 schema (ISO 16739-1:2018, EXPRESS):
//   IfcProjectedCRS(Name, Description, GeodeticDatum, VerticalDatum, MapProjection, MapZone, MapUnit)      7 attributes, Name mandatory;
//   IfcMapConversion(SourceCRS, TargetCRS, Eastings, Northings, OrthogonalHeight, XAxisAbscissa, XAxisOrdinate, Scale)   8 attributes; SourceCRS is the
//     IfcGeometricRepresentationContext of the project, TargetCRS the IfcProjectedCRS; a model point (x,y,z) is at the map point
//     (E + s (a x - b y), N + s (b x + a y), H + s z) where (a,b) is the direction of the model x axis in the map (the schema's definition of the
//     conversion: rotation then scale then translation), so the survey point must land on the map point it was given;
//   IfcSite(GlobalId, OwnerHistory, Name, Description, ObjectType, ObjectPlacement, Representation, LongName, CompositionType, RefLatitude, RefLongitude,
//     RefElevation, LandTitleNumber, SiteAddress) 14 attributes; RefLatitude and RefLongitude are IfcCompoundPlaneAngleMeasure = a list of 3 or 4
//     integers (degrees, minutes, seconds and, as the optional fourth, millionths of a second), latitude within +-90 and longitude within +-180
//     degrees; the components of one angle all carry its sign (value = sign (|d| + |m|/60 + |s|/3600 + |mu|/3.6e9)).
//   IFC2x3 has neither IfcProjectedCRS nor IfcMapConversion (they were added in IFC4); its IfcSite has the same RefLatitude/RefLongitude/RefElevation.
// Expected numbers are worked out below by hand from these definitions: 48.8566 deg = 48 deg + 0.8566 * 60 = 51.396 min = 51 min + 0.396 * 60 = 23.76 s;
// 2.3522 deg = 2 deg 21.132 min = 21 min 7.92 s; -73.9857 deg = -(73 deg 59.142 min = 59 min 8.52 s); the file is read back by the STEP scanner in
// sq8_interop_step.h and the survey point is run through the decoded conversion by the formula above, not through the library.
//
// Clauses of Sq12InteropIfcGeorefMapConversion:
//  m1 IFC4 with a georeference writes exactly one IfcProjectedCRS (7 attributes: Name, Description, GeodeticDatum, VerticalDatum, MapProjection, MapZone as
//     the given texts, $ for an empty text, MapUnit = the metre IfcSiUnit of the project) and one IfcMapConversion (8 attributes);
//  m2 SourceCRS is the project's representation context, TargetCRS the CRS entity;
//  m3 the survey point put through the conversion lands on its map point (rotation 30 degrees, scale 1) within 1e-6, the model origin lands on
//     (Eastings, Northings, OrthogonalHeight) and the x axis direction in the map is 30 degrees;
//  m4 the conversion from a survey point with a scale (millimetre model, metre map, scale 0.001) and rotation 90 degrees has the closed-form values
//     Eastings = 99, Northings = 198, OrthogonalHeight = 49.5 and abscissa 0, ordinate 1;
//  m5 the file without a georeference (default) and with enabled = false has no IfcProjectedCRS and no IfcMapConversion (negative control);
//  m6 refusals, each reported and writing neither entity: no CRS name, scale 0, scale negative, and each of the six numbers (easting, northing, height, axis abscissa, axis ordinate, scale) non-finite on its own;
//  m7 IFC2x3 writes neither entity and says so in the report;
//  m9 the six numbers of the conversion read back as exactly the doubles that were set (not rounded to 12 digits: 5.4e6 m needs more);
//  m8 the output keeps the entity count of the writer elsewhere: with the georeference the file has exactly two more entities than without.
// Clauses of Sq12InteropIfcGeorefSitePosition:
//  p1 IfcCompoundAngle gives the hand-worked values (48.8566, 2.3522, -73.9857, 0, 90, -0.5, a rounding-up case, a rounding-down case, a carry case);
//  p2 the IfcSite of the file carries latitude, longitude (4-integer lists) and elevation of the georeference, in IFC4 and IFC2x3;
//  p3 decoding the lists gives the degrees given within 1e-9;
//  p4 without has_site_position, or without a georeference, the site position attributes are $ (negative control);
//  p5 latitude 90.5 or longitude -180.5 or a non-finite elevation: the three attributes stay $ and the report says so; latitude 90 and longitude -180
//     (the inclusive limits) are written.
// ============================================================================================================================================
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "sq12_interop_ifc_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq12i;
using sq8i::SplitArgs;

IfcModelSpec BaseModel() {
  IfcModelSpec m;
  IfcStoreySpec st;
  st.name = "L1";
  st.elements.push_back(Elem(IfcElementKind::Wall, "W1", 4, 0.2, 3));
  m.storeys.push_back(st);
  return m;
}

IfcGeoreference Crs(IfcGeoreference g) {
  g.crs_name = "EPSG:25832";
  g.crs_description = "ETRS89 / UTM zone 32N";
  g.geodetic_datum = "EPSG:6258";
  g.vertical_datum = "";
  g.map_projection = "UTM";
  g.map_zone = "32N";
  return g;
}

// The map point of a model point by the IfcMapConversion definition, from the attributes decoded out of the file.
struct Conv {
  double e = 0, n = 0, h = 0, a = 0, b = 0, s = 0;
  std::array<double, 3> Map(double x, double y, double z) const { return {e + s * (a * x - b * y), n + s * (b * x + a * y), h + s * z}; }
};

bool DecodeConv(const File& f, Conv& c, int& src, int& tgt) {
  const std::vector<int> ids = IdsOf(f.ents, "IFCMAPCONVERSION");
  if (ids.size() != 1) return false;
  const sq8i::Entity& m = f.ents.at(ids[0]);
  if (m.args.size() != 8) return false;
  src = RefId(m.args[0]);
  tgt = RefId(m.args[1]);
  c = {Real(m.args[2]), Real(m.args[3]), Real(m.args[4]), Real(m.args[5]), Real(m.args[6]), Real(m.args[7])};
  return true;
}

std::vector<std::string> SiteArgs(const File& f) {
  const std::vector<int> ids = IdsOf(f.ents, "IFCSITE");
  return ids.size() == 1 ? f.ents.at(ids[0]).args : std::vector<std::string>();
}

// "(48,51,23,760000)" -> degrees by sign (|d| + |m|/60 + |s|/3600 + |mu|/3.6e9); `ok` false unless the list has 4 integers of one sign.
double DecodeAngle(const std::string& s, bool& ok) {
  ok = false;
  if (s.size() < 2 || s.front() != '(' || s.back() != ')') return 0;
  const std::vector<std::string> p = SplitArgs(s.substr(1, s.size() - 2));
  if (p.size() != 4) return 0;
  long v[4];
  for (int i = 0; i < 4; ++i) v[i] = std::strtol(p[i].c_str(), nullptr, 10);
  const bool neg = v[0] < 0 || v[1] < 0 || v[2] < 0 || v[3] < 0;
  for (int i = 0; i < 4; ++i)
    if (neg ? v[i] > 0 : v[i] < 0) return 0;
  ok = true;
  const double mag = std::labs(v[0]) + std::labs(v[1]) / 60.0 + std::labs(v[2]) / 3600.0 + std::labs(v[3]) / 3.6e9;
  return neg ? -mag : mag;
}

bool Report(const std::vector<std::string>& r, const std::string& needle) {
  for (const std::string& l : r)
    if (l.find(needle) != std::string::npos) return true;
  return false;
}

}  // namespace

D8_EXTRA_TEST(Sq12InteropIfcGeorefMapConversion) {
  // m1, m2, m3: the 30 degree survey point case.
  IfcModelSpec m = BaseModel();
  m.georeference = Crs(IfcGeoreferenceFromSurveyPoint(12.5, -7.25, 3.0, 500123.456, 5400987.654, 412.5, 30.0));
  std::vector<std::string> rep;
  const File f = Parse(WriteIfc4(m, &rep));
  d8test::Check(f.ok && RefsResolve(f), "georef: the IFC4 file is well formed and every reference resolves");
  const std::vector<int> crs = IdsOf(f.ents, "IFCPROJECTEDCRS");
  d8test::Check(crs.size() == 1, "georef m1: exactly one IfcProjectedCRS");
  if (crs.size() == 1) {
    const sq8i::Entity& c = f.ents.at(crs[0]);
    d8test::Check(c.args.size() == 7, "georef m1: IfcProjectedCRS has the 7 attributes of the schema");
    if (c.args.size() == 7) {
      d8test::Check(Unquote(c.args[0]) == "EPSG:25832" && Unquote(c.args[1]) == "ETRS89 / UTM zone 32N", "georef m1: Name and Description are the given texts");
      d8test::Check(Unquote(c.args[2]) == "EPSG:6258", "georef m1: GeodeticDatum is the given text");
      d8test::Check(c.args[3] == "$", "georef m1: an empty VerticalDatum is written as $ (negative control against writing '')");
      d8test::Check(Unquote(c.args[4]) == "UTM" && Unquote(c.args[5]) == "32N", "georef m1: MapProjection and MapZone are the given texts");
      const auto u = f.ents.find(RefId(c.args[6]));
      d8test::Check(u != f.ents.end() && u->second.name == "IFCSIUNIT" && u->second.args.size() == 4 && u->second.args[1] == ".LENGTHUNIT." && u->second.args[3] == ".METRE.",
                    "georef m1: MapUnit is the metre length unit");
    }
  }
  Conv c;
  int src = -1, tgt = -1;
  const bool have = DecodeConv(f, c, src, tgt);
  d8test::Check(have, "georef m1: exactly one IfcMapConversion with 8 attributes");
  if (have) {
    const std::vector<int> ctx = IdsOf(f.ents, "IFCGEOMETRICREPRESENTATIONCONTEXT");
    d8test::Check(ctx.size() == 1 && src == ctx[0], "georef m2: SourceCRS is the representation context of the model");
    const std::vector<int> proj = IdsOf(f.ents, "IFCPROJECT");
    d8test::Check(proj.size() == 1 && f.ents.at(proj[0]).args.size() == 9 && RefList(f.ents.at(proj[0]).args[7]) == std::vector<int>({src}),
                  "georef m2: that context is the one the project lists");
    d8test::Check(crs.size() == 1 && tgt == crs[0], "georef m2: TargetCRS is the IfcProjectedCRS");
    const std::array<double, 3> p = c.Map(12.5, -7.25, 3.0);
    d8test::Check(std::fabs(p[0] - 500123.456) < 1e-8 && std::fabs(p[1] - 5400987.654) < 1e-8 && std::fabs(p[2] - 412.5) < 1e-9,
                  "georef m3: the survey point put through the decoded conversion lands on its map point");
    const std::array<double, 3> o = c.Map(0, 0, 0);
    d8test::Check(Near(o[0], c.e) && Near(o[1], c.n) && Near(o[2], c.h), "georef m3: the model origin lands on Eastings, Northings, OrthogonalHeight");
    // Hand worked: Eastings = 500123.456 - (cos30 * 12.5 + 0.5 * 7.25) = 500109.0056824527, Northings = 5400987.654 - (0.5 * 12.5 - cos30 * 7.25) = 5400987.682684177,
    // OrthogonalHeight = 412.5 - 3 = 409.5.
    d8test::Check(std::fabs(c.e - 500109.0056824527) < 1e-8 && std::fabs(c.n - 5400987.6826841775) < 1e-8 && std::fabs(c.h - 409.5) < 1e-9, "georef m3: Eastings, Northings and OrthogonalHeight have the hand-worked values");
    const std::array<double, 3> x1 = c.Map(1, 0, 0);
    const double ang = std::atan2(x1[1] - o[1], x1[0] - o[0]) * 180.0 / 3.14159265358979323846;
    d8test::Check(std::fabs(ang - 30.0) < 1e-6, "georef m3: the model x axis points 30 degrees from east in the map");
    d8test::Check(Near(c.a, 0.8660254037844386, 1e-12) && Near(c.b, 0.5, 1e-12) && Near(c.s, 1.0, 1e-12), "georef m3: abscissa cos 30, ordinate sin 30, scale 1");
    d8test::Check(IdsOf(f.ents, "IFCPROJECTEDCRS").size() + IdsOf(f.ents, "IFCMAPCONVERSION").size() == 2, "georef m8: one CRS and one conversion, nothing repeated");
  }
  // m8: two more entities than the file without a georeference.
  IfcModelSpec plain = BaseModel();
  const File fp = Parse(WriteIfc4(plain));
  d8test::Check(f.ents.size() == fp.ents.size() + 2, "georef m8: the georeference adds exactly two entities");
  d8test::Check(IdsOf(fp.ents, "IFCPROJECTEDCRS").empty() && IdsOf(fp.ents, "IFCMAPCONVERSION").empty(), "georef m5: no georeference, no CRS and no conversion (default)");
  IfcModelSpec off = BaseModel();
  off.georeference = Crs(IfcGeoreferenceFromSurveyPoint(1, 2, 3, 4, 5, 6, 7));
  off.georeference.enabled = false;
  const File fo = Parse(WriteIfc4(off));
  d8test::Check(IdsOf(fo.ents, "IFCPROJECTEDCRS").empty() && IdsOf(fo.ents, "IFCMAPCONVERSION").empty(), "georef m5: enabled = false writes neither entity");

  // m4: millimetre model, metre map, 90 degrees.
  IfcModelSpec mm = BaseModel();
  mm.georeference = Crs(IfcGeoreferenceFromSurveyPoint(1000, 2000, 500, 100, 200, 50, 90.0, 0.001));
  const File fm = Parse(WriteIfc4(mm));
  Conv c2;
  int s2 = -1, t2 = -1;
  if (DecodeConv(fm, c2, s2, t2)) {
    // Closed form: a = cos 90 = 0, b = 1; E = 100 - 0.001 (0 * 1000 - 1 * 2000) = 102?  The survey point maps to (E + s (a x - b y), ...) = (E - 0.001 * 2000, ...):
    // E = 100 + 2 = 102, N = 200 - 0.001 (1 * 1000 + 0) = 199, H = 50 - 0.001 * 500 = 49.5.
    d8test::Check(std::fabs(c2.e - 102.0) < 1e-9 && std::fabs(c2.n - 199.0) < 1e-9 && Near(c2.h, 49.5, 1e-12), "georef m4: Eastings 102, Northings 199, OrthogonalHeight 49.5 for the scaled 90 degree case");
    d8test::Check(std::fabs(c2.a) < 1e-12 && Near(c2.b, 1.0, 1e-12) && Near(c2.s, 0.001, 1e-12), "georef m4: abscissa 0, ordinate 1, scale 0.001");
    const std::array<double, 3> q = c2.Map(1000, 2000, 500);
    d8test::Check(Near(q[0], 100, 1e-9) && Near(q[1], 200, 1e-9) && Near(q[2], 50, 1e-9), "georef m4: the survey point of the scaled case lands on its map point");
  } else {
    d8test::Check(false, "georef m4: the scaled georeference writes one IfcMapConversion");
  }

  // m9: the numbers are written so that they read back as exactly the same doubles (not rounded to 12 digits).
  IfcModelSpec ex = BaseModel();
  ex.georeference = Crs(IfcGeoreference());
  ex.georeference.enabled = true;
  ex.georeference.eastings = 500109.00568245271;
  ex.georeference.northings = 5400987.6826841775;
  ex.georeference.orthogonal_height = 0.1 + 0.2;
  ex.georeference.x_axis_abscissa = 0.8660254037844386;
  ex.georeference.x_axis_ordinate = 0.49999999999999994;
  ex.georeference.scale = 1.0000000000000002;
  Conv cx;
  int sx = -1, tx = -1;
  const bool hx = DecodeConv(Parse(WriteIfc4(ex)), cx, sx, tx);
  d8test::Check(hx && cx.e == 500109.00568245271 && cx.n == 5400987.6826841775 && cx.h == 0.1 + 0.2 && cx.a == 0.8660254037844386 && cx.b == 0.49999999999999994 && cx.s == 1.0000000000000002,
                "georef m9: Eastings, Northings, height, abscissa, ordinate and scale read back as exactly the doubles that were set");

  // m6: refusals.
  auto refused = [&](IfcGeoreference g, const char* what) {
    IfcModelSpec r = BaseModel();
    r.georeference = g;
    std::vector<std::string> rr;
    const File fr = Parse(WriteIfc4(r, &rr));
    d8test::Check(fr.ok && IdsOf(fr.ents, "IFCPROJECTEDCRS").empty() && IdsOf(fr.ents, "IFCMAPCONVERSION").empty() && !rr.empty(), what);
  };
  IfcGeoreference good = Crs(IfcGeoreferenceFromSurveyPoint(0, 0, 0, 1, 2, 3, 0));
  IfcGeoreference g = good;
  g.crs_name = "";
  refused(g, "georef m6: a georeference without a CRS name writes no CRS and no conversion, and says so");
  g = good;
  g.scale = 0;
  refused(g, "georef m6: scale 0 is refused");
  g = good;
  g.scale = -1;
  refused(g, "georef m6: a negative scale is refused");
  g = good;
  g.eastings = std::numeric_limits<double>::quiet_NaN();
  refused(g, "georef m6: a non-finite easting is refused");
  // Every one of the six numbers of the conversion must be finite (each refused alone, the other five finite).
  const double kNaN = std::numeric_limits<double>::quiet_NaN(), kInf = std::numeric_limits<double>::infinity();
  g = good;
  g.northings = kNaN;
  refused(g, "georef m6: a non-finite northing is refused");
  g = good;
  g.orthogonal_height = kInf;
  refused(g, "georef m6: a non-finite height is refused");
  g = good;
  g.x_axis_abscissa = kNaN;
  refused(g, "georef m6: a non-finite axis abscissa is refused");
  g = good;
  g.x_axis_ordinate = -kInf;
  refused(g, "georef m6: a non-finite axis ordinate is refused");
  g = good;
  g.scale = kInf;
  refused(g, "georef m6: an infinite scale is refused");
  g = good;
  g.eastings = kInf;
  refused(g, "georef m6: an infinite easting is refused");
  // The accepted neighbour of the refusals (negative control): scale 1e-9 is positive and written.
  g = good;
  g.scale = 1e-9;
  IfcModelSpec small = BaseModel();
  small.georeference = g;
  d8test::Check(IdsOf(Parse(WriteIfc4(small)).ents, "IFCMAPCONVERSION").size() == 1, "georef m6: a tiny positive scale is accepted");

  // m7: IFC2x3.
  IfcModelSpec v23 = BaseModel();
  v23.schema = IfcSchema::Ifc2x3;
  v23.georeference = good;
  std::vector<std::string> r23;
  const File f23 = Parse(WriteIfc4(v23, &r23));
  d8test::Check(f23.ok && IdsOf(f23.ents, "IFCPROJECTEDCRS").empty() && IdsOf(f23.ents, "IFCMAPCONVERSION").empty(), "georef m7: IFC2x3 writes neither IfcProjectedCRS nor IfcMapConversion");
  d8test::Check(Report(r23, "IfcMapConversion"), "georef m7: the report says that IFC2x3 has no map conversion");
  d8test::Check(!Report(rep, "IfcMapConversion"), "georef m7: the IFC4 report does not (negative control)");
}

D8_EXTRA_TEST(Sq12InteropIfcGeorefSitePosition) {
  // p1: the compound angle by hand.
  struct Case {
    double deg;
    std::array<int, 4> want;
    const char* what;
  };
  const Case cases[] = {
      {48.8566, {48, 51, 23, 760000}, "48.8566 = 48 deg 51 min 23.76 s"},
      {2.3522, {2, 21, 7, 920000}, "2.3522 = 2 deg 21 min 7.92 s"},
      {-73.9857, {-73, -59, -8, -520000}, "-73.9857 = -(73 deg 59 min 8.52 s), every component negative"},
      {0.0, {0, 0, 0, 0}, "0 is four zeros"},
      {90.0, {90, 0, 0, 0}, "90 is 90 0 0 0"},
      {-0.5, {0, -30, 0, 0}, "-0.5 = 0 deg -30 min"},
      {10.0000000002, {10, 0, 0, 1}, "0.72 millionth of a second rounds up to 1"},
      {10.0000000001, {10, 0, 0, 0}, "0.36 millionth of a second rounds down to 0"},
      {59.99999999, {59, 59, 59, 999964}, "59.99999999 = 59 deg 59 min 59.999964 s"},
  };
  for (const Case& cs : cases) {
    const std::array<int, 4> got = IfcCompoundAngle(cs.deg);
    d8test::Check(got == cs.want, (std::string("site p1: ") + cs.what).c_str());
  }
  d8test::Check(IfcCompoundAngle(std::numeric_limits<double>::quiet_NaN()) == std::array<int, 4>({0, 0, 0, 0}), "site p1: a non-finite angle is four zeros");

  // p2, p3: the site of a file.
  IfcGeoreference g = Crs(IfcGeoreferenceFromSurveyPoint(0, 0, 0, 500000, 5400000, 400, 0));
  g.has_site_position = true;
  g.latitude_deg = 48.8566;
  g.longitude_deg = -73.9857;
  g.elevation = 35.25;
  for (IfcSchema sc : {IfcSchema::Ifc4, IfcSchema::Ifc2x3}) {
    IfcModelSpec m = BaseModel();
    m.schema = sc;
    m.georeference = g;
    std::vector<std::string> rep;
    const File f = Parse(WriteIfc4(m, &rep));
    const std::vector<std::string> site = SiteArgs(f);
    const char* tag = sc == IfcSchema::Ifc4 ? "IFC4" : "IFC2x3";
    d8test::Check(f.ok && site.size() == 14, (std::string("site p2: the IfcSite has the 14 attributes of the schema in ") + tag).c_str());
    if (site.size() != 14) continue;
    bool ok1 = false, ok2 = false;
    const double lat = DecodeAngle(site[9], ok1), lon = DecodeAngle(site[10], ok2);
    d8test::Check(ok1 && ok2, (std::string("site p2: latitude and longitude are lists of four integers of one sign in ") + tag).c_str());
    d8test::Check(std::fabs(lat - 48.8566) < 1e-9 && std::fabs(lon + 73.9857) < 1e-9, (std::string("site p3: the lists decode to 48.8566 and -73.9857 in ") + tag).c_str());
    d8test::Check(site[9] == "(48,51,23,760000)" && site[10] == "(-73,-59,-8,-520000)", (std::string("site p2: the lists are the hand-worked integers in ") + tag).c_str());
    d8test::Check(Near(Real(site[11]), 35.25, 1e-12), (std::string("site p2: RefElevation is 35.25 in ") + tag).c_str());
    d8test::Check(site[12] == "$" && site[13] == "$", (std::string("site p2: LandTitleNumber and SiteAddress stay unset in ") + tag).c_str());
  }

  // p4: no position requested, or no georeference.
  IfcGeoreference np = g;
  np.has_site_position = false;
  IfcModelSpec a = BaseModel();
  a.georeference = np;
  const std::vector<std::string> sa = SiteArgs(Parse(WriteIfc4(a)));
  d8test::Check(sa.size() == 14 && sa[9] == "$" && sa[10] == "$" && sa[11] == "$", "site p4: has_site_position false leaves latitude, longitude and elevation $");
  IfcGeoreference ne = g;
  ne.enabled = false;
  IfcModelSpec b = BaseModel();
  b.georeference = ne;
  const std::vector<std::string> sb = SiteArgs(Parse(WriteIfc4(b)));
  d8test::Check(sb.size() == 14 && sb[9] == "$" && sb[10] == "$" && sb[11] == "$", "site p4: a disabled georeference writes no site position");
  const std::vector<std::string> sc0 = SiteArgs(Parse(WriteIfc4(BaseModel())));
  d8test::Check(sc0.size() == 14 && sc0[9] == "$" && sc0[10] == "$" && sc0[11] == "$", "site p4: the default model writes no site position");

  // p5: limits and out-of-range values.
  auto site_of = [&](double lat, double lon, double el, std::vector<std::string>& rep) {
    IfcGeoreference q = g;
    q.latitude_deg = lat;
    q.longitude_deg = lon;
    q.elevation = el;
    IfcModelSpec m = BaseModel();
    m.georeference = q;
    return SiteArgs(Parse(WriteIfc4(m, &rep)));
  };
  std::vector<std::string> r1, r2, r3, r4, r5;
  const std::vector<std::string> lim = site_of(90.0, -180.0, 0.0, r1);
  d8test::Check(lim.size() == 14 && lim[9] == "(90,0,0,0)" && lim[10] == "(-180,0,0,0)" && lim[11] == "0." && r1.empty(), "site p5: latitude 90 and longitude -180 (inclusive limits) are written with elevation 0");
  const std::vector<std::string> bl = site_of(90.5, 10.0, 1.0, r2);
  d8test::Check(bl.size() == 14 && bl[9] == "$" && bl[10] == "$" && bl[11] == "$" && !r2.empty(), "site p5: latitude 90.5 leaves the three attributes $ and is reported");
  const std::vector<std::string> bo = site_of(10.0, -180.5, 1.0, r3);
  d8test::Check(bo.size() == 14 && bo[9] == "$" && bo[10] == "$" && bo[11] == "$" && !r3.empty(), "site p5: longitude -180.5 leaves the three attributes $ and is reported");
  const std::vector<std::string> be = site_of(10.0, 10.0, std::numeric_limits<double>::infinity(), r4);
  d8test::Check(be.size() == 14 && be[9] == "$" && be[10] == "$" && be[11] == "$" && !r4.empty(), "site p5: a non-finite elevation leaves the three attributes $ and is reported");
  const std::vector<std::string> bn = site_of(-90.5, 10.0, 1.0, r5);
  d8test::Check(bn.size() == 14 && bn[9] == "$" && !r5.empty(), "site p5: latitude -90.5 is out of range too");
}
