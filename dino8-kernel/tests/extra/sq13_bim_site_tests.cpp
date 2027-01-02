// SQ13 bim squad: site and structure rows (project location, setback / height / coverage rules, floor area report, analytical model checks,
// photovoltaic yield).  Expected values are closed forms derived in the comments or decimal literals computed outside the code under test;
// the sun is checked against the textbook solstice noon elevation 90 - |latitude - 23.44|.  Calculation code: src/sq13_bim.cpp.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq13bim;
const double kPi = 3.14159265358979323846;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// Test-side reader of the KML 2.2 <coordinates> element (longitude,latitude[,altitude], decimal degrees): returns the numbers found in order.
std::vector<double> KmlCoordinates(const std::string& kml) {
  std::vector<double> v;
  const size_t a = kml.find("<coordinates>"), b = kml.find("</coordinates>");
  if (a == std::string::npos || b == std::string::npos) return v;
  const std::string body = kml.substr(a + 13, b - a - 13);
  size_t pos = 0;
  while (pos <= body.size()) {
    const size_t c = body.find(',', pos);
    const std::string t = body.substr(pos, c == std::string::npos ? std::string::npos : c - pos);
    v.push_back(std::strtod(t.c_str(), nullptr));
    if (c == std::string::npos) break;
    pos = c + 1;
  }
  return v;
}

double MaxElevation(const ProjectLocation& l, int y, int m, int d, double* atHour = nullptr) {
  double best = -90, bh = 0;
  for (double h = 0.0; h < 24.0; h += 1.0 / 30.0) {
    const double e = SunAtProjectLocation(l, y, m, d, h).elevationDeg;
    if (e > best) {
      best = e;
      bh = h;
    }
  }
  if (atHour) *atHour = bh;
  return best;
}

// D8-ARCHICAD-ANALYSIS-0021: project latitude, longitude, time zone, altitude and project north are stored and validated, exchanged as XML and as KML
// location data and used by the sun.  Valid: latitude -90..90, longitude -180..180, time zone -12..+14 h; project north is the compass bearing of the project
// +y axis and is stored in [0, 360) (-30 -> 330, 390 -> 30).  XML written and read back is exact; a missing attribute, latitude 91 or a non-number is refused.
// KML 2.2 coordinates are "longitude,latitude,altitude" (the sample of the KML reference, -122.0822035425683,37.42228990140251,0, is read as lon -122.08, lat
// 37.42), with blanks tolerated, altitude optional (0) and a latitude above 90 refused; export puts longitude first and escapes the name (&amp; &lt; &gt;).
// Sun at the stored place: the highest elevation of 21 June 2026 (solstice, declination 23.4366) is 90 - |lat - 23.4366| = 66.0597 degrees at 47.3769 N and
// 90 - (33.87 + 23.4366) = 32.69 at 33.87 S (azimuth north, 0/360).  Solar noon at lon 8.5417 with time zone +2 is 12 + (30 - 8.5417)/15 + 0.028 = 13.459 h
// local: azimuth 180 (true) there, and two hours earlier (hour angle -30) 180 + atan2(sin H, cos H sin(lat) - tan(dec) cos(lat)) = 124.50; the project azimuth is the true azimuth minus the project north (north 30 -> 150, north 200 -> 340).
D8_EXTRA_TEST(Sq13ProjectLocationStoreAndSun) {
  ProjectLocation z;
  z.latDeg = 47.3769;
  z.lonDeg = 8.5417;
  z.tzHours = 2.0;
  z.altitudeM = 408.0;
  z.projectNorthDeg = 30.0;
  d8test::Check(ValidLocation(z), "location: a normal place is valid");
  ProjectLocation e = z;
  e.latDeg = 90.0;
  e.lonDeg = -180.0;
  e.tzHours = 14.0;
  d8test::Check(ValidLocation(e), "location: latitude 90, longitude -180 and time zone +14 are valid");
  e.tzHours = -12.0;
  d8test::Check(ValidLocation(e), "location: time zone -12 is valid");
  ProjectLocation lo = z;
  lo.latDeg = -90.0;
  lo.lonDeg = 180.0;
  d8test::Check(ValidLocation(lo), "location: latitude -90 and longitude 180 are valid");
  e = z; e.latDeg = 90.01;
  ProjectLocation e2 = z; e2.latDeg = -90.01;
  ProjectLocation e3 = z; e3.lonDeg = 180.01;
  ProjectLocation e4 = z; e4.lonDeg = -180.01;
  ProjectLocation e5 = z; e5.tzHours = 14.01;
  ProjectLocation e6 = z; e6.tzHours = -12.01;
  ProjectLocation e7 = z; e7.altitudeM = std::nan("");
  ProjectLocation e8 = z; e8.projectNorthDeg = INFINITY;
  d8test::Check(!ValidLocation(e) && !ValidLocation(e2) && !ValidLocation(e3) && !ValidLocation(e4) && !ValidLocation(e5) && !ValidLocation(e6) && !ValidLocation(e7) && !ValidLocation(e8),
                "location: values outside the ranges or not numbers are invalid");
  ProjectLocation n = z;
  n.projectNorthDeg = -30.0;
  d8test::Check(Near(Normalised(n).projectNorthDeg, 330.0, 1e-12), "location: project north -30 is stored as 330");
  n.projectNorthDeg = 360.0;
  ProjectLocation n2 = z;
  n2.projectNorthDeg = -360.0;
  d8test::Check(Near(Normalised(n).projectNorthDeg, 0.0, 1e-12) && Near(Normalised(n2).projectNorthDeg, 0.0, 1e-12), "location: project north 360 and -360 are stored as 0, never as 360");
  n.projectNorthDeg = 390.0;
  d8test::Check(Near(Normalised(n).projectNorthDeg, 30.0, 1e-12) && Near(Normalised(z).projectNorthDeg, 30.0, 1e-15), "location: project north 390 is stored as 30, 30 stays");

  ProjectLocation back;
  const std::string xml = LocationToXml(z);
  d8test::Check(LocationFromXml(xml, back) && back.latDeg == z.latDeg && back.lonDeg == z.lonDeg && back.tzHours == z.tzHours && back.altitudeM == z.altitudeM && back.projectNorthDeg == 30.0,
                "location xml: a written location reads back bit for bit");
  ProjectLocation neg = z;
  neg.latDeg = -33.8688;
  neg.lonDeg = 151.2093;
  neg.tzHours = 10.0;
  neg.altitudeM = -4.5;
  neg.projectNorthDeg = -30.0;
  d8test::Check(LocationFromXml(LocationToXml(neg), back) && back.latDeg == -33.8688 && back.lonDeg == 151.2093 && back.altitudeM == -4.5 && back.projectNorthDeg == 330.0 && back.tzHours == 10.0,
                "location xml: southern, eastern, below-datum places and a negative north read back, north normalised");
  std::string noTz = xml;
  noTz.replace(noTz.find("timezone"), 8, "tz");
  std::string badLat = LocationToXml(z);
  badLat.replace(badLat.find("47.3"), 4, "91.3");
  std::string notNum = xml;
  notNum.replace(notNum.find("408"), 3, "4x8");
  d8test::Check(!LocationFromXml(noTz, back) && !LocationFromXml(badLat, back) && !LocationFromXml(notNum, back) && !LocationFromXml("<place/>", back) && !LocationFromXml("", back),
                "location xml: a missing attribute, latitude 91, a non-number and foreign text are refused");
  d8test::Check(!LocationFromXml("<location latitude=\"47.3 longitude=\"8.5", back) && !LocationFromXml("<location latitude=\"47.3", back), "location xml: an attribute without its closing quote is refused");
  d8test::Check(!LocationFromXml("<location latitude=\"47.3\" longitude=\"8.5\" timezone=\"1\" altitude=\"400\" projectNorth=\"30", back) && LocationFromXml("<location latitude=\"47.3\" longitude=\"8.5\" timezone=\"1\" altitude=\"400\" projectNorth=\"30\"/>", back),
                "location xml: a last attribute without its closing quote is refused, the same text with it is read");
  ProjectLocation keep = z;
  d8test::Check(!LocationFromXml(badLat, keep) && keep.latDeg == z.latDeg, "location xml: a refused read leaves the target alone");

  ProjectLocation k = z;
  d8test::Check(LocationFromKml("<kml xmlns=\"http://www.opengis.net/kml/2.2\"><Placemark><Point><coordinates>-122.0822035425683,37.42228990140251,0</coordinates></Point></Placemark></kml>", k) &&
                    Near(k.lonDeg, -122.0822035425683, 1e-12) && Near(k.latDeg, 37.42228990140251, 1e-12) && Near(k.altitudeM, 0.0, 1e-15),
                "location kml: the KML reference sample reads as longitude -122.08, latitude 37.42");
  d8test::Check(Near(k.tzHours, 2.0) && Near(k.projectNorthDeg, 30.0), "location kml: time zone and project north, which KML does not carry, stay as they were");
  d8test::Check(LocationFromKml("<kml><Point><coordinates>\n   8.5417 , 47.3769 ,408 \n</coordinates></Point></kml>", k) && Near(k.lonDeg, 8.5417, 1e-12) && Near(k.latDeg, 47.3769, 1e-12) && Near(k.altitudeM, 408.0, 1e-12),
                "location kml: blanks and line breaks around the numbers are tolerated");
  d8test::Check(LocationFromKml("<kml><coordinates>8.5417,47.3769</coordinates></kml>", k) && Near(k.altitudeM, 0.0) && Near(k.latDeg, 47.3769, 1e-12),
                "location kml: the altitude is optional and then 0");
  ProjectLocation kk = z;
  d8test::Check(!LocationFromKml("<kml><coordinates>8.5,47.3,xx</coordinates></kml>", kk) && !LocationFromKml("<kml><coordinates>8.5,xx,100</coordinates></kml>", kk) && kk.altitudeM == z.altitudeM, "location kml: a text altitude or latitude is refused and the target stays");
  d8test::Check(!LocationFromKml("<kml><coordinates>8.5,95,0</coordinates></kml>", kk) && !LocationFromKml("<kml><coordinates>200,45,0</coordinates></kml>", kk) &&
                    !LocationFromKml("<kml><coordinates>8.5</coordinates></kml>", kk) && !LocationFromKml("<kml><coordinates>1,2,3,4</coordinates></kml>", kk) &&
                    !LocationFromKml("<kml><coordinates>a,b,c</coordinates></kml>", kk) && !LocationFromKml("<kml></kml>", kk) && !LocationFromKml("<kml><coordinates>1,2", kk) && !LocationFromKml("<kml><coordinates> , ,0</coordinates></kml>", kk) && !LocationFromKml("<kml><coordinates>  </coordinates></kml>", kk) && kk.latDeg == z.latDeg,
                "location kml: a latitude above 90, longitude above 180, one number, four numbers, text, no coordinates and an unclosed tag are refused");
  const std::string kml = LocationToKml(z, "A&B <site> x");
  const std::vector<double> kc = KmlCoordinates(kml);
  d8test::Check(kc.size() == 3 && kc[0] == z.lonDeg && kc[1] == z.latDeg && kc[2] == z.altitudeM, "location kml: the exported coordinates are longitude, latitude, altitude");
  d8test::Check(kml.find("<name>A&amp;B &lt;site&gt; x</name>") != std::string::npos && kml.find("xmlns=\"http://www.opengis.net/kml/2.2\"") != std::string::npos && kml.find("<Point>") != std::string::npos,
                "location kml: the name is escaped, the KML 2.2 namespace and a Point are written");
  ProjectLocation kb = neg;
  d8test::Check(LocationFromKml(kml, kb) && kb.lonDeg == z.lonDeg && kb.latDeg == z.latDeg && kb.altitudeM == z.altitudeM && kb.tzHours == 10.0, "location kml: export then import keeps the position");

  double hour = 0;
  const double maxZ = MaxElevation(z, 2026, 6, 21, &hour);
  d8test::Check(Near(maxZ, 90.0 - std::fabs(47.3769 - 23.4366), 0.1) && Near(hour, 13.459, 0.1), "sun: the 21 June maximum at 47.38 N is 66.06 degrees near 13.46 h local");
  ProjectLocation sydney = neg;
  sydney.projectNorthDeg = 0;
  d8test::Check(Near(MaxElevation(sydney, 2026, 6, 21, &hour), 90.0 - (33.8688 + 23.4366), 0.1) && Near(hour, 12.0 + (150.0 - 151.2093) / 15.0 + 0.028, 0.1),
                "sun: the 21 June maximum at 33.87 S is 32.69 degrees");
  const double azSyd = SunAtProjectLocation(sydney, 2026, 6, 21, hour).azimuthDeg;
  d8test::Check(azSyd < 1.0 || azSyd > 359.0, "sun: in the southern winter the noon sun is due north (azimuth 0)");
  const LocalSun noon = SunAtProjectLocation(z, 2026, 6, 21, 13.459);
  d8test::Check(Near(noon.trueAzimuthDeg, 180.0, 1.0) && Near(noon.azimuthDeg, 150.0, 1.0), "sun: at solar noon the true azimuth is 180 and the project azimuth 150 (north 30)");
  ProjectLocation n200 = z;
  n200.projectNorthDeg = 200.0;
  d8test::Check(Near(SunAtProjectLocation(n200, 2026, 6, 21, 13.459).azimuthDeg, 340.0, 1.0), "sun: north 200 turns the noon azimuth to 340 (wrapped into 0-360)");
  const LocalSun morning = SunAtProjectLocation(z, 2026, 6, 21, 11.459);
  d8test::Check(Near(morning.trueAzimuthDeg, 180.0 - 55.496155, 0.3) && Near(morning.azimuthDeg, morning.trueAzimuthDeg - 30.0, 1e-9), "sun: two hours before noon (hour angle -30) the true azimuth is 124.50, the project one 30 less");
  ProjectLocation wrongTz = z;
  wrongTz.tzHours = 1.0;
  d8test::Check(std::fabs(SunAtProjectLocation(wrongTz, 2026, 6, 21, 13.459).trueAzimuthDeg - 180.0) > 10.0, "sun: another time zone moves the sun (negative control)");
  ProjectLocation moved = z;
  moved.latDeg = 10.0;
  d8test::Check(Near(MaxElevation(moved, 2026, 6, 21), 90.0 - (23.4366 - 10.0), 0.1) && !Near(MaxElevation(moved, 2026, 6, 21), maxZ, 5.0), "sun: changing the stored latitude changes the sun (79.4 degrees at 10 N)");
}

// D8-FORMA-REQ-0009 (envelope and rule check; the live 1 s update is not covered): the buildable envelope of a convex parcel is the parcel moved inward by the
// setback on every edge, times the height from the ground elevation up to the absolute elevation limit.  Rectangle 40 x 30, setback 5 -> 30 x 20 = 600 m2; ground
// 35, limit 53 -> 18 m; volume 10800.  Right triangle 30-40-50 (area 600, inradius (30 + 40 - 50)/2 = 10): inset d gives a similar triangle with area
// 600 ((10 - d)/10)^2: d 4 -> 216, d 10 or more -> nothing.  Diamond with half-diagonal 10 (inradius 10/sqrt2): inset 2 -> side 2r, area 4 (7.0711 - 2)^2 = 102.8629.
// The area does not depend on the winding or the rotation.  A limit below the ground gives height 0.  Rules for a 30 x 20 building at (5,5)-(35,25), 6 floors of 3 m
// from ground level 35: top 53 (equal to the limit: passes), setback exactly 5 (passes), coverage 600/1200 = 0.5 (equal to the limit: passes), floor-area ratio 3.0
// (passes).  A limit of 0.49 coverage, 2.99 ratio, a 3.01 m floor height (top 53.06), a building shifted 0.1 towards an edge, or the same building on ground 40
// (top 58, but the same 18 m above ground) each break exactly the one rule.
D8_EXTRA_TEST(Sq13SiteEnvelopeAndRules) {
  const std::vector<Pt> rect = {{0, 0}, {40, 0}, {40, 30}, {0, 30}};
  SiteRules r;
  r.groundElevation = 35.0;
  r.maxTopElevation = 53.0;
  r.setback = 5.0;
  r.maxCoverage = 0.5;
  r.maxFloorAreaRatio = 3.0;
  Envelope env = BuildingEnvelope(rect, r);
  d8test::Check(Near(env.allowedHeight, 18.0, 1e-12) && Near(env.footprintArea, 600.0, 1e-9) && Near(env.volume, 10800.0, 1e-8), "envelope: 40 x 30 parcel, setback 5, 35 -> 53 m gives 600 m2 x 18 m = 10800 m3");
  const std::vector<Pt> rectCw = {{0, 30}, {40, 30}, {40, 0}, {0, 0}};
  d8test::Check(Near(BuildingEnvelope(rectCw, r).volume, 10800.0, 1e-8), "envelope: the winding of the parcel does not matter");
  const std::vector<Pt> tri = {{0, 0}, {40, 0}, {0, 30}};
  SiteRules tr = r;
  tr.setback = 4.0;
  d8test::Check(Near(BuildingEnvelope(tri, tr).footprintArea, 216.0, 1e-9), "envelope: a 30-40-50 triangle inset by 4 keeps 216 m2");
  tr.setback = 10.0;
  d8test::Check(Near(BuildingEnvelope(tri, tr).footprintArea, 0.0, 1e-9) && Near(BuildingEnvelope(tri, tr).volume, 0.0, 1e-9), "envelope: inset by the inradius 10 nothing is left");
  tr.setback = 12.0;
  d8test::Check(Near(BuildingEnvelope(tri, tr).footprintArea, 0.0, 1e-9), "envelope: inset beyond the inradius leaves nothing");
  std::vector<Pt> rot;
  for (const Pt& p : tri) {
    const double a = 30.0 * kPi / 180.0;
    rot.push_back({p.x * std::cos(a) - p.y * std::sin(a) + 7.0, p.x * std::sin(a) + p.y * std::cos(a) - 3.0});
  }
  tr.setback = 4.0;
  d8test::Check(Near(BuildingEnvelope(rot, tr).footprintArea, 216.0, 1e-9), "envelope: a rotated, moved triangle gives the same area");
  const std::vector<Pt> diamond = {{10, 0}, {0, 10}, {-10, 0}, {0, -10}};
  SiteRules dr = r;
  dr.setback = 2.0;
  const double rin = 10.0 / std::sqrt(2.0) - 2.0;
  d8test::Check(Near(BuildingEnvelope(diamond, dr).footprintArea, 4.0 * rin * rin, 1e-9) && Near(BuildingEnvelope(diamond, dr).footprintArea, 102.86291501015238, 1e-9), "envelope: the diamond inset by 2 is a square of 102.86 m2");
  SiteRules low = r;
  low.maxTopElevation = 30.0;
  d8test::Check(Near(BuildingEnvelope(rect, low).allowedHeight, 0.0) && Near(BuildingEnvelope(rect, low).volume, 0.0), "envelope: a limit below the ground gives height 0 and no volume");
  SiteRules zero = r;
  zero.setback = 0.0;
  d8test::Check(Near(BuildingEnvelope(rect, zero).footprintArea, 1200.0, 1e-9), "envelope: no setback keeps the whole parcel");

  // Small parcels (area below 1 m2) behave like large ones: a 1 x 0.5 plate with setback 0.1 keeps 0.8 x 0.3 = 0.24 m2 whichever way it is wound.
  const std::vector<Pt> tinyCcw = {{0, 0}, {1, 0}, {1, 0.5}, {0, 0.5}};
  const std::vector<Pt> tinyCw = {{0, 0}, {0, 0.5}, {1, 0.5}, {1, 0}};
  SiteRules sr;
  sr.setback = 0.1;
  sr.maxTopElevation = 10.0;
  d8test::Check(Near(BuildingEnvelope(tinyCcw, sr).footprintArea, 0.24, 1e-12) && Near(BuildingEnvelope(tinyCw, sr).footprintArea, 0.24, 1e-12) && Near(BuildingEnvelope(tinyCw, sr).volume, 2.4, 1e-12),
                "envelope: a counter-clockwise or clockwise 1 x 0.5 m plate with setback 0.1 keeps 0.24 m2 (volume 2.4)");
  Proposal tp;
  tp.footprint = {{0.1, 0.1}, {0.9, 0.1}, {0.9, 0.4}, {0.1, 0.4}};
  tp.floors = 2;
  tp.floorHeight = 3.0;
  const SiteViolations tv = CheckProposal(tinyCcw, sr, tp);
  d8test::Check(Near(tv.coverageValue, 0.24 / 0.5, 1e-12) && Near(tv.farValue, 0.96, 1e-12) && !tv.setback, "rules: coverage 0.48 and ratio 0.96 on a half-square-metre parcel");
  d8test::Check(Near(CheckProposal({{0, 0}, {1, 0}, {2, 0}}, sr, tp).coverageValue, 0.0), "rules: a parcel without area gives coverage 0 instead of a division by zero");

  Proposal p;
  p.footprint = {{5, 5}, {35, 5}, {35, 25}, {5, 25}};
  p.floors = 6;
  p.floorHeight = 3.0;
  p.baseElevation = 35.0;
  SiteViolations v = CheckProposal(rect, r, p);
  d8test::Check(!v.Any() && Near(v.topElevation, 53.0, 1e-12) && Near(v.coverageValue, 0.5, 1e-12) && Near(v.farValue, 3.0, 1e-12), "rules: a building exactly on every limit passes (top 53, coverage 0.5, ratio 3.0)");
  SiteRules c = r;
  c.maxCoverage = 0.49;
  v = CheckProposal(rect, c, p);
  d8test::Check(v.coverage && !v.height && !v.setback && !v.floorArea, "rules: coverage 0.5 against 0.49 breaks only the coverage rule");
  c = r;
  c.maxFloorAreaRatio = 2.99;
  v = CheckProposal(rect, c, p);
  d8test::Check(v.floorArea && !v.height && !v.setback && !v.coverage, "rules: ratio 3.0 against 2.99 breaks only the floor-area rule");
  Proposal raised = p;
  raised.baseElevation = 36.0;  // ground floor 1 m above the ground at 35: top 54 against the limit 53
  v = CheckProposal(rect, r, raised);
  d8test::Check(v.height && Near(v.topElevation, 54.0, 1e-12) && !v.setback && !v.coverage && !v.floorArea, "rules: the top is measured from the base elevation of the building, not from the ground elevation (raised by 1 m: 54 > 53)");
  Proposal sunk = p;
  sunk.baseElevation = 34.0;
  d8test::Check(!CheckProposal(rect, r, sunk).height && Near(CheckProposal(rect, r, sunk).topElevation, 52.0, 1e-12), "rules: a building sunk 1 m below the ground at 35 tops out at 52 and passes");
  // Triangular parcel (0,0),(40,0),(0,30) with setback 4: the line 3x + 4y = 120 is the third edge, the distance of (x,y) from it (120 - 3x - 4y)/5.
  const std::vector<Pt> triPar = {{0, 0}, {40, 0}, {0, 30}};
  SiteRules tsr = r;
  tsr.setback = 4.0;
  tsr.maxCoverage = 1.0;
  tsr.maxFloorAreaRatio = 100.0;
  Proposal tin;
  tin.footprint = {{6, 6}, {14, 6}, {6, 12}};  // distances 15.6, 10.8, 10.8 from the slanted edge, at least 6 from the legs
  tin.floors = 1;
  tin.baseElevation = 35.0;
  Proposal tout = tin;
  tout.footprint = {{3, 6}, {14, 6}, {6, 12}};  // 3 m from the leg x = 0
  Proposal tfar = tin;
  tfar.footprint = {{6, 6}, {30, 6}, {6, 12}};  // (30,6): 120 - 90 - 24 = 6 -> 1.2 m from the slanted edge
  d8test::Check(!CheckProposal(triPar, tsr, tin).setback && CheckProposal(triPar, tsr, tout).setback && CheckProposal(triPar, tsr, tfar).setback, "rules: the setback is checked on every edge of a triangular parcel, including the slanted one");
  d8test::Check(Near(CheckProposal({{0, 0}, {1, 0}, {2, 0}}, sr, tp).farValue, 0.0), "rules: a parcel without area gives a floor-area ratio of 0");
  // Unit square parcel (every edge exactly 1 m long), setback 0.1: a footprint 0.05 from the left edge breaks the setback through an edge of length 1.
  const std::vector<Pt> unitSq = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  Proposal hug;
  hug.footprint = {{0.05, 0.2}, {0.9, 0.2}, {0.9, 0.8}, {0.05, 0.8}};
  Proposal okIn = hug;
  okIn.footprint = {{0.1, 0.2}, {0.9, 0.2}, {0.9, 0.8}, {0.1, 0.8}};
  d8test::Check(CheckProposal(unitSq, sr, hug).setback && !CheckProposal(unitSq, sr, okIn).setback, "rules: a footprint 0.05 m from an edge of exactly 1 m breaks the 0.1 m setback, 0.1 m does not");
  const std::vector<Pt> twoPoints = {{0, 0}, {1, 0}};
  d8test::Check(!CheckProposal(twoPoints, sr, hug).setback && !CheckProposal({}, sr, hug).setback, "rules: a parcel of fewer than three points has no setback to check");
  // The parcel far from the origin, wound either way, with a repeated vertex, and a plate of 0.4 m2: the same areas (the signed area must not depend on where the parcel lies).
  const std::vector<Pt> farCw = {{100, 130}, {140, 130}, {140, 100}, {100, 100}};
  const std::vector<Pt> farCcw = {{100, 100}, {140, 100}, {140, 130}, {100, 130}};
  const std::vector<Pt> farTri = {{200, 300}, {240, 300}, {200, 330}};
  const std::vector<Pt> farTriCw = {{200, 300}, {200, 330}, {240, 300}};
  const std::vector<Pt> dup = {{0, 0}, {40, 0}, {40, 0}, {40, 30}, {0, 30}};
  const std::vector<Pt> tiny04 = {{0, 0}, {1, 0}, {1, 0.4}, {0, 0.4}};
  d8test::Check(Near(BuildingEnvelope(farCw, r).footprintArea, 600.0, 1e-9) && Near(BuildingEnvelope(farCcw, r).footprintArea, 600.0, 1e-9) && Near(BuildingEnvelope(farTri, tr).footprintArea, 216.0, 1e-9) && Near(BuildingEnvelope(farTriCw, tr).footprintArea, 216.0, 1e-9),
                "envelope: a parcel far from the origin, wound either way, gives the same envelope");
  d8test::Check(Near(BuildingEnvelope(dup, r).footprintArea, 600.0, 1e-9) && Near(BuildingEnvelope(tiny04, sr).footprintArea, 0.8 * 0.2, 1e-12), "envelope: a repeated vertex is ignored, a 1 x 0.4 m plate with setback 0.1 keeps 0.16 m2");
  // Tolerances are tight: a footprint 1e-7 m into the setback, or a coverage 1e-10 above the limit, is already a violation.
  Proposal hair = p;
  hair.footprint = {{4.9999999, 5}, {34.9999999, 5}, {34.9999999, 25}, {4.9999999, 25}};
  Proposal wide = p;
  wide.footprint = {{5, 5}, {35.00000001, 5}, {35.00000001, 25}, {5, 25}};  // 600.0000020 m2 -> coverage 0.5 + 1.7e-9
  Proposal wide2 = p;
  wide2.footprint = {{5, 5}, {35.0000000001, 5}, {35.0000000001, 25}, {5, 25}};  // 600.000000002 m2 -> coverage 0.5 + 1.7e-12
  d8test::Check(CheckProposal(rect, r, hair).setback && CheckProposal(rect, r, wide).coverage && CheckProposal(rect, r, wide2).coverage, "rules: 1e-7 m into the setback and a coverage 1.7e-12 above the limit are already violations");
  Proposal justOver = p;
  justOver.baseElevation = 35.0000001;
  d8test::Check(CheckProposal(rect, r, justOver).height && !CheckProposal(rect, r, p).height, "rules: a top 1e-7 m above the limit is already a height violation, exactly on it is not");
  Proposal tall = p;
  tall.floorHeight = 3.01;
  v = CheckProposal(rect, r, tall);
  d8test::Check(v.height && !v.setback && !v.coverage && !v.floorArea && Near(v.topElevation, 53.06, 1e-9), "rules: floors of 3.01 m put the top at 53.06 and break only the height rule");
  Proposal shifted = p;
  shifted.footprint = {{4.9, 5}, {34.9, 5}, {34.9, 25}, {4.9, 25}};
  v = CheckProposal(rect, r, shifted);
  d8test::Check(v.setback && !v.height && !v.coverage && !v.floorArea, "rules: 0.1 m into the setback breaks only the setback rule");
  Proposal shiftedFar = p;
  shiftedFar.footprint = {{5, 5}, {35, 5}, {35, 25.1}, {5, 25.1}};
  d8test::Check(CheckProposal(rect, r, shiftedFar).setback, "rules: 0.1 m into the setback at the far edge also counts");
  Proposal high = p;
  high.baseElevation = 40.0;
  SiteRules hr = r;
  hr.groundElevation = 40.0;
  v = CheckProposal(rect, hr, high);
  d8test::Check(v.height && Near(v.topElevation, 58.0, 1e-12) && !v.setback && !v.coverage && !v.floorArea, "rules: on ground 40 the same building tops out at 58 against the absolute limit 53");
  hr.maxTopElevation = 58.0;
  d8test::Check(!CheckProposal(rect, hr, high).height && Near(BuildingEnvelope(rect, hr).allowedHeight, 18.0, 1e-12), "rules: raising the absolute limit to 58 on ground 40 makes the 18 m building legal");
  Proposal flat = p;
  flat.footprint = {{5, 5}, {35, 5}, {35, 25}, {5, 25}};
  flat.floors = 1;
  flat.floorHeight = 3.0;
  d8test::Check(!CheckProposal(rectCw, r, flat).Any() && CheckProposal(rect, r, shifted).setback == CheckProposal(rectCw, r, shifted).setback, "rules: the winding of the parcel does not change the result");
}

// D8-FORMA-REQ-0016 (floor area report): outline 30 x 20 = 600 m2 gross; core 3 x 4 = 12; corridors 2 x 16 + 2 x 4 = 40; units of 30, 40, 45, 45, 60, 80 and 90 m2
// give net 390 and efficiency 65 %.  Size classes [20,40) [40,60) [60,80]: 30 -> first; 40 belongs to the second (lower edge inclusive), 45, 45 also; 60 and 80
// to the third (the upper edge of the last class is inclusive); 90 is in no class but counts as a unit.  Counts 1, 3, 2; shares of 7 units: 14.2857, 42.8571,
// 28.5714 %.  A floor without units has net 0 and zero counts; a plate of zero area has efficiency 0; fewer than two class edges give no classes.
D8_EXTRA_TEST(Sq13FloorAreaReport) {
  auto box = [](double x, double y, double w, double h) { return std::vector<Pt>{{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}; };
  FloorPlan f;
  f.outline = box(0, 0, 30, 20);
  f.cores = {box(1, 1, 3, 4)};
  f.corridors = {box(5, 1, 2, 16), box(8, 1, 2, 4)};
  std::vector<Pt> tri = {{0, 0}, {10, 0}, {0, 9}};  // area 45
  f.units = {box(0, 0, 5, 6), box(0, 0, 4, 10), box(0, 0, 5, 9), tri, box(0, 0, 6, 10), box(0, 0, 8, 10), box(0, 0, 9, 10)};
  const FloorAreas a = ReportFloor(f, {20, 40, 60, 80});
  d8test::Check(Near(a.gross, 600.0, 1e-9) && Near(a.core, 12.0, 1e-9) && Near(a.corridor, 40.0, 1e-9) && Near(a.net, 390.0, 1e-9) && Near(a.efficiency, 65.0, 1e-9) && a.unitCount == 7,
                "floor areas: gross 600, core 12, corridor 40, net 390, efficiency 65 %, 7 units");
  d8test::Check(a.distribution.size() == 3 && a.distribution[0].count == 1 && a.distribution[1].count == 3 && a.distribution[2].count == 2, "floor areas: size classes hold 1, 3 and 2 units");
  d8test::Check(Near(a.distribution[0].share, 100.0 / 7.0, 1e-9) && Near(a.distribution[1].share, 300.0 / 7.0, 1e-9) && Near(a.distribution[2].share, 200.0 / 7.0, 1e-9) &&
                    Near(a.distribution[0].lo, 20.0) && Near(a.distribution[2].hi, 80.0),
                "floor areas: the shares are 14.29, 42.86 and 28.57 % of the units, the classes keep their edges");
  FloorPlan rev = f;
  std::reverse(rev.outline.begin(), rev.outline.end());
  std::reverse(rev.units[0].begin(), rev.units[0].end());
  d8test::Check(Near(ReportFloor(rev, {20, 40, 60, 80}).gross, 600.0, 1e-9) && ReportFloor(rev, {20, 40, 60, 80}).distribution[0].count == 1, "floor areas: clockwise outlines give the same areas");
  FloorPlan upper;
  upper.outline = box(0, 0, 30, 20);
  upper.cores = {box(1, 1, 3, 4)};
  const FloorAreas u = ReportFloor(upper, {20, 40, 60, 80});
  d8test::Check(Near(u.gross, 600.0) && Near(u.net, 0.0) && Near(u.efficiency, 0.0) && u.unitCount == 0 && u.distribution.size() == 3 && u.distribution[1].count == 0 && Near(u.distribution[1].share, 0.0) && Near(u.core, 12.0) && Near(u.corridor, 0.0),
                "floor areas: a floor without units has net 0 and empty classes");
  FloorPlan small;
  small.outline = box(0, 0, 1, 0.5);
  small.units = {box(0, 0, 0.5, 0.5)};
  d8test::Check(Near(ReportFloor(small, {0, 1}).efficiency, 50.0, 1e-9) && Near(ReportFloor(small, {0, 1}).net, 0.25, 1e-12) && ReportFloor(small, {0, 1}).distribution[0].count == 1 && Near(ReportFloor(small, {0, 1}).distribution[0].share, 100.0, 1e-9),
                "floor areas: a plate under 1 m2 still has its efficiency (50 %) and a single unit is 100 % of its class");
  FloorPlan none;
  d8test::Check(Near(ReportFloor(none, {}).efficiency, 0.0) && ReportFloor(none, {5.0}).distribution.empty() && ReportFloor(none, {}).distribution.empty(), "floor areas: an empty plate has efficiency 0 and fewer than two edges give no classes");
  const FloorAreas two = ReportFloor(f, {0, 100});
  d8test::Check(two.distribution.size() == 1 && two.distribution[0].count == 7 && Near(two.distribution[0].share, 100.0, 1e-9), "floor areas: one class 0-100 holds all 7 units");
}

// D8-ARCHICAD-STRUCT-0022 (analytical model checks, tolerance 0.01, minimum length 0.05): the frame M0 (0,0)-(4,0), M1 (4,0)-(4,3), M2 (4,3.005)-(0,3), a stub
// M4 (0,0)-(0,0.02), M5 (1,0)-(3,0) lying inside M0, M6 (4,0)-(6,0) continuing M0, a pair M7 (20,0)-(22,0) and M8 (22.009,0)-(24,0) with a 0.009 gap, an
// isolated M3 (10,10)-(12,10) and the pair M9 (30,0)-(32,0), M10 (32.02,0)-(34,0) whose gap 0.02 is above the tolerance.  Unconnected (both ends touch
// nothing): M3, M9, M10.  Close nodes (different members, ends 0 < d < 0.01 apart): (1,2) 0.005 and (7,8) 0.009; coincident ends are not close.  Short: M4
// (0.02 < 0.05).  Overlap (collinear, shared stretch longer than the tolerance): (0,5) of length 2; M0 and M6 only share a point.
D8_EXTRA_TEST(Sq13AnalyticalModelChecks) {
  const std::vector<Member> m = {{{0, 0}, {4, 0}},      {{4, 0}, {4, 3}},         {{4, 3.005}, {0, 3}},     {{10, 10}, {12, 10}},   {{0, 0}, {0, 0.02}},  {{1, 0}, {3, 0}},
                                 {{4, 0}, {6, 0}},      {{20, 0}, {22, 0}},       {{22.009, 0}, {24, 0}},   {{30, 0}, {32, 0}},     {{32.02, 0}, {34, 0}}};
  const ModelIssues is = CheckAnalyticalModel(m, 0.01, 0.05);
  d8test::Check(is.unconnected == std::vector<int>({3, 9, 10}), "analytical model: members 3, 9 and 10 are unconnected");
  d8test::Check(is.closeNodes == std::vector<std::pair<int, int>>({{1, 2}, {7, 8}}), "analytical model: close nodes (1,2) and (7,8)");
  d8test::Check(is.shortMembers == std::vector<int>({4}), "analytical model: member 4 is shorter than 0.05");
  d8test::Check(is.overlaps == std::vector<std::pair<int, int>>({{0, 5}}), "analytical model: members 0 and 5 overlap, 0 and 6 only touch");
  const ModelIssues tight = CheckAnalyticalModel(m, 0.001, 0.05);
  d8test::Check(tight.closeNodes.empty() && tight.unconnected == std::vector<int>({2, 3, 7, 8, 9, 10}),
                "analytical model: with tolerance 0.001 the 5 mm and 9 mm gaps are open: members 2, 7 and 8 become unconnected and no node is close");
  const ModelIssues wide = CheckAnalyticalModel(m, 0.03, 0.05);
  d8test::Check(wide.unconnected == std::vector<int>({3}) && std::find(wide.closeNodes.begin(), wide.closeNodes.end(), std::make_pair(9, 10)) != wide.closeNodes.end() &&
                    std::find(wide.closeNodes.begin(), wide.closeNodes.end(), std::make_pair(0, 4)) != wide.closeNodes.end(),
                "analytical model: with tolerance 0.03 the 0.02 gap joins M9 and M10 and the stub end of M4 is a close node of M0");
  const std::vector<Member> one = {{{0, 0}, {1, 0}}};
  d8test::Check(CheckAnalyticalModel(one, 0.01, 1.0).shortMembers.empty() && CheckAnalyticalModel(one, 0.01, 1.0000001).shortMembers == std::vector<int>({0}), "analytical model: a member of exactly the minimum length is not short");
  const std::vector<Member> par = {{{0, 0}, {4, 0}}, {{0, 0.5}, {4, 0.5}}, {{2, 0}, {6, 0}}};
  d8test::Check(CheckAnalyticalModel(par, 0.01, 0.05).overlaps == std::vector<std::pair<int, int>>({{0, 2}}), "analytical model: a parallel member 0.5 away does not overlap, a partly shared stretch does");
  const std::vector<Member> diag = {{{0, 0}, {6, 8}}, {{3, 4}, {9, 12}}, {{1, 0}, {7, 8}}, {{20, 0}, {20, 10}}, {{20, 20}, {20, 4}}};
  d8test::Check(CheckAnalyticalModel(diag, 0.01, 0.05).overlaps == std::vector<std::pair<int, int>>({{0, 1}, {3, 4}}), "analytical model: overlaps along a 3-4-5 diagonal (5 long) and a vertical line (6 long); a parallel member 0.8 away is not one");
  const std::vector<Member> edgeTol = {{{0, 0}, {4, 0}}, {{1, 0.01}, {3, 0.01}}};
  d8test::Check(CheckAnalyticalModel(edgeTol, 0.01, 0.05).overlaps == std::vector<std::pair<int, int>>({{0, 1}}) && CheckAnalyticalModel(edgeTol, 0.009, 0.05).overlaps.empty(), "analytical model: a member exactly one tolerance away from the line still overlaps, one beyond it does not");
  const std::vector<Member> shortTouch = {{{0, 0}, {0, 0.5}}, {{0, 0.5}, {5, 0.5}}};
  d8test::Check(CheckAnalyticalModel(shortTouch, 0.01, 0.05).unconnected.empty() && CheckAnalyticalModel(shortTouch, 0.01, 0.05).closeNodes.empty(), "analytical model: members joined at the far end of a short member are connected");
  const std::vector<Member> touchDiag = {{{0, 0}, {6, 8}}, {{6, 8}, {12, 16}}};
  d8test::Check(CheckAnalyticalModel(touchDiag, 0.01, 0.05).overlaps.empty() && CheckAnalyticalModel(touchDiag, 0.01, 0.05).unconnected.empty(), "analytical model: two collinear diagonal members that only share an end point do not overlap and are connected");
  const std::vector<Member> cross = {{{0, 0}, {4, 0}}, {{1, 0}, {3, 2}}};
  d8test::Check(CheckAnalyticalModel(cross, 0.01, 0.05).overlaps.empty(), "analytical model: a member that starts on another but leaves its line by 2 m is no overlap");
  const std::vector<Member> onTol = {{{0, 0}, {4, 0}}, {{4, 0.01}, {4, 5}}};
  d8test::Check(CheckAnalyticalModel(onTol, 0.01, 0.05).unconnected.empty() && CheckAnalyticalModel(onTol, 0.0099, 0.05).unconnected == std::vector<int>({0, 1}), "analytical model: an end exactly one tolerance from another member touches it, a hair beyond it does not");
  d8test::Check(CheckAnalyticalModel(onTol, 0.01, 0.05).closeNodes.empty() && CheckAnalyticalModel(onTol, 0.011, 0.05).closeNodes == std::vector<std::pair<int, int>>({{0, 1}}), "analytical model: ends exactly one tolerance apart are not close nodes, a hair closer are");
  const std::vector<Member> shifted = {{{10, 5}, {14, 5}}, {{12, 5}, {16, 5}}, {{30, 2}, {30, 8}}, {{30, 6}, {30, 12}}, {{-5, -5}, {-1, -2}}, {{-3, -3.4}, {1, 0.6}}};
  d8test::Check(CheckAnalyticalModel(shifted, 0.01, 0.05).overlaps == std::vector<std::pair<int, int>>({{0, 1}, {2, 3}}), "analytical model: overlaps of 2 m and 2 m away from the origin, a 3-4-5 member offset from another is none");
  const std::vector<Member> unit = {{{0, 0}, {1, 0}}, {{0.5, 0}, {1.5, 0}}};
  d8test::Check(CheckAnalyticalModel(unit, 0.01, 0.05).overlaps == std::vector<std::pair<int, int>>({{0, 1}}), "analytical model: two unit-length members overlapping by 0.5 are found");
  // Members away from the origin: an end on the interior of a 3-4-5 member at (10,10)-(14,13) (the point (12, 11.5) lies on it) connects; a short member far from the origin is short; a
  // member shorter than the tolerance is no close-node pair with itself; a zero-length member listed first does not stop the overlap search.
  const std::vector<Member> branchFirst = {{{20, 3}, {20, 8}}, {{15, 8}, {25, 8}}};
  d8test::Check(CheckAnalyticalModel(branchFirst, 0.01, 0.05).unconnected.empty(), "analytical model: a member listed first whose end lies on the side of the second one is connected to it");
  // Boundaries with exactly representable numbers (tolerance 0.25): an end exactly one tolerance from the side of another member joins them, whichever member is listed first; a
  // shared stretch of exactly one tolerance is no overlap, twice that is one.
  const std::vector<Member> tolFirst = {{{20, 3}, {20, 7.75}}, {{15, 8}, {25, 8}}};
  const std::vector<Member> tolSecond = {{{15, 8}, {25, 8}}, {{20, 3}, {20, 7.75}}};
  d8test::Check(CheckAnalyticalModel(tolFirst, 0.25, 0.05).unconnected.empty() && CheckAnalyticalModel(tolSecond, 0.25, 0.05).unconnected.empty() &&
                    CheckAnalyticalModel(tolFirst, 0.2499, 0.05).unconnected == std::vector<int>({0, 1}) && CheckAnalyticalModel(tolSecond, 0.2499, 0.05).unconnected == std::vector<int>({0, 1}),
                "analytical model: an end exactly one tolerance from the side of the other member joins them in either listing order, a hair beyond does not");
  const std::vector<Member> stretch1 = {{{0, 0}, {4, 0}}, {{3.75, 0}, {8, 0}}};
  const std::vector<Member> stretch2 = {{{0, 0}, {4, 0}}, {{3.5, 0}, {8, 0}}};
  d8test::Check(CheckAnalyticalModel(stretch1, 0.25, 0.05).overlaps.empty() && CheckAnalyticalModel(stretch2, 0.25, 0.05).overlaps == std::vector<std::pair<int, int>>({{0, 1}}), "analytical model: a shared stretch of exactly one tolerance is no overlap, twice that is");
  const std::vector<Member> farTee = {{{10, 10}, {14, 13}}, {{12, 11.5}, {12, 20}}};
  d8test::Check(CheckAnalyticalModel(farTee, 0.01, 0.05).unconnected.empty() && CheckAnalyticalModel(farTee, 0.01, 0.05).closeNodes.empty(), "analytical model: an end on the interior of a diagonal member away from the origin connects");
  const std::vector<Member> farShort = {{{10, 10}, {10.02, 10}}, {{10, 10}, {10, 15}}};
  d8test::Check(CheckAnalyticalModel(farShort, 0.01, 0.05).shortMembers == std::vector<int>({0}), "analytical model: a 0.02 m member at (10,10) is short");
  const std::vector<Member> tinyOne = {{{0, 0}, {0.005, 0}}, {{30, 30}, {35, 30}}};
  d8test::Check(CheckAnalyticalModel(tinyOne, 0.01, 0.05).closeNodes.empty() && CheckAnalyticalModel(tinyOne, 0.01, 0.05).shortMembers == std::vector<int>({0}), "analytical model: the two ends of one short member are not a pair of close nodes");
  const std::vector<Member> zeroFirst = {{{50, 50}, {50, 50}}, {{0, 0}, {4, 0}}, {{1, 0}, {3, 0}}};
  d8test::Check(CheckAnalyticalModel(zeroFirst, 0.01, 0.05).overlaps == std::vector<std::pair<int, int>>({{1, 2}}), "analytical model: a zero-length member listed first does not hide the overlap of the others");
  const std::vector<Member> zeroLen = {{{0, 0}, {0, 0}}, {{0, 0}, {4, 0}}};
  const ModelIssues zi = CheckAnalyticalModel(zeroLen, 0.01, 0.05);
  d8test::Check(zi.unconnected.empty() && zi.shortMembers == std::vector<int>({0}) && zi.overlaps.empty(), "analytical model: a zero-length member is short and touches the member through its point");
  const std::vector<Member> reversed = {{{4, 0}, {0, 0}}, {{3, 0}, {1, 0}}};
  d8test::Check(CheckAnalyticalModel(reversed, 0.01, 0.05).overlaps == std::vector<std::pair<int, int>>({{0, 1}}), "analytical model: the direction of the members does not matter for overlaps");
  d8test::Check(CheckAnalyticalModel({}, 0.01, 0.05).unconnected.empty(), "analytical model: no members, no issues");
}

// D8-ARCHICAD-STRUCT-0009 (membership flag): an analytical member exists exactly when the element has a load-bearing function AND the structural member option AND a
// core: of the 8 combinations only (true, true, true) qualifies.
D8_EXTRA_TEST(Sq13AnalyticalMemberFlag) {
  int yes = 0;
  bool onlyAll = true;
  for (int bits = 0; bits < 8; ++bits) {
    const bool lb = bits & 1, opt = bits & 2, core = bits & 4;
    const bool g = GeneratesAnalyticalMember(lb, opt, core);
    if (g) ++yes;
    if (g != (bits == 7)) onlyAll = false;
  }
  d8test::Check(yes == 1 && onlyAll, "analytical member: only load-bearing + option + core generates a member");
  d8test::Check(!GeneratesAnalyticalMember(true, true, false) && !GeneratesAnalyticalMember(true, false, true) && !GeneratesAnalyticalMember(false, true, true), "analytical member: each missing condition alone removes it");
}

// D8-FORMA-ANALYSIS-0023 (photovoltaic yield): E = sum(A H) eta (1 - loss).  Roof 100 m2 at 1200 kWh/m2 and facade 50 m2 at 700: (120000 + 35000) x 0.20 x 0.86 =
// 26660 kWh/a; the roof alone 20640; zero loss 31000; loss 1 gives 0; efficiency or loss outside [0, 1] and negative areas are refused (-1); no surface gives 0.
D8_EXTRA_TEST(Sq13PhotovoltaicYield) {
  const std::vector<PvSurface> s = {{100.0, 1200.0}, {50.0, 700.0}};
  d8test::Check(Near(PvYield(s, 0.20, 0.14), 26660.0, 1e-8), "pv yield: roof and facade give 26660 kWh/a");
  d8test::Check(Near(PvYield({s[0]}, 0.20, 0.14), 20640.0, 1e-8) && Near(PvYield({s[1]}, 0.20, 0.14), 6020.0, 1e-8), "pv yield: the roof alone gives 20640 and the facade alone 6020 (sum 26660)");
  d8test::Check(Near(PvYield(s, 0.20, 0.0), 31000.0, 1e-8) && Near(PvYield(s, 0.20, 1.0), 0.0, 1e-12) && Near(PvYield(s, 0.0, 0.1), 0.0, 1e-12), "pv yield: no loss 31000, total loss 0, zero efficiency 0");
  d8test::Check(PvYield(s, 1.2, 0.1) == -1.0 && PvYield(s, -0.1, 0.1) == -1.0 && PvYield(s, 0.2, 1.1) == -1.0 && PvYield(s, 0.2, -0.1) == -1.0 && PvYield({{-1.0, 100.0}}, 0.2, 0.1) == -1.0 && PvYield({{1.0, -100.0}}, 0.2, 0.1) == -1.0, "pv yield: out-of-range inputs are refused with -1");
  d8test::Check(PvYield({{10.0, 100.0}, {-1.0, 100.0}}, 0.2, 0.1) == -1.0 && PvYield({{10.0, 100.0}, {1.0, -100.0}}, 0.2, 0.1) == -1.0, "pv yield: one negative surface among good ones still refuses the whole estimate");
  d8test::Check(Near(PvYield({{0.5, 100.0}}, 1.0, 0.0), 50.0, 1e-12) && Near(PvYield({{0.0, 100.0}, {1.0, 10.0}}, 1.0, 0.0), 10.0, 1e-12) && Near(PvYield({{2.0, 0.0}}, 1.0, 0.0), 0.0, 1e-12), "pv yield: areas under 1 m2, a zero area and a zero irradiation are accepted");
  d8test::Check(Near(PvYield({}, 0.2, 0.1), 0.0), "pv yield: no surfaces give 0");
}

}  // namespace
