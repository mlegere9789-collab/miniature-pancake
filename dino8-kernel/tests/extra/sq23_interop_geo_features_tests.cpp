// SQ23 interop squad: model features written as GeoJSON and KML in WGS84, GeoJSON read back, and the district footprint form (geo_features.h).
//
// Rows:
//   D8-GH-HERON-7609    export geometry and attributes as GeoJSON and KML in WGS84 (shapefile and GML are the split row)
//   -> Sq23InteropGeoJsonExport500, Sq23InteropGeoJsonExportRefusals, Sq23InteropKmlExport500
//   D8-GH-DRAGONFL-5114 district footprints to GeoJSON with attributes and back
//   -> Sq23InteropGeoJsonImportRfcSample, Sq23InteropDistrictGeoJson
//
// ORACLE. (1) GeoJSON syntax and rules: RFC 8259 JSON read by a strict parser written for the tests (sq8_interop_json.h); RFC 7946: positions are [longitude,
// latitude(, height)], polygon rings are closed and the exterior ring is counter-clockwise, holes clockwise. KML: the OGC KML 2.2 element names, read with
// the test XML reader (sq12_interop_xml.h), coordinates "lon,lat,alt". (2) The position of every exported vertex is checked with the reference Transverse
// Mercator series of tests/extra/sq23_interop_geo_support.h: the exported longitude / latitude is projected there and must land on the easting / northing
// that the placement formula (u = u0 + s (x cos t - y sin t), v = v0 + s (x sin t + y cos t)) gives for the model vertex, within 0.01 m. (3) The RFC 7946
// section 1.5 example, and a geographic drawing whose model coordinates ARE longitude and latitude, for import.
//
// Clauses: e1 (500 features: 200 points, 150 lines, 150 polygons, a third of them with a hole, both windings, some explicitly closed) type, count, order,
//   geometry type, coordinates within 0.01 m, ring closure, ring winding (outer ccw, hole cw), attributes identical (strings with quotes, backslashes, line
//   breaks, unicode, numbers exactly, booleans), 2 numbers per position and 3 with heights (value within 1 mm), same input same bytes; e2 refusals name the
//   feature index and leave the output alone: non-finite attribute, duplicate key, ring with 2 vertices, zero-area ring, line with 1 position, point with 2,
//   no geometry, a position that cannot be carried to WGS84; k1 KML for the same 500 features: Placemark count and order, <name>, ExtendedData values,
//   coordinates, closure, winding, XML escaping; i1 import: the RFC example, single Feature, geometry types, ring closure dropped, heights, properties
//   (null skipped), refusals, projected import against the reference series; d1 district: attributes, floor area per building within 0.1 % of the
//   independently projected footprint area times stories, round trip of vertices within 1e-7 degree, detailed model link only when given, refusals, skipped.
// ============================================================================================================================================
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/geo_features.h"
#include "sq12_interop_xml.h"
#include "sq23_interop_geo_support.h"
#include "sq8_interop_json.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
namespace g = sq23g;
using Pos = std::array<double, 3>;

DrawingGis Zone32Drawing() {
  DrawingGis d;
  d.kind = GisKind::Projected;
  UtmProjection(32, true, d.projection);  // central meridian 9
  d.origin_u = 691000;
  d.origin_v = 5334000;
  d.origin_h = 500;
  d.rotation_deg = 20;
  d.scale = 1.0;
  return d;
}

// Grid (easting, northing) -> model, the inverse of the placement formula (for the oracle).
void GridToModel(const DrawingGis& d, double e, double n, double& x, double& y) {
  const double t = g::Rad(d.rotation_deg);
  const double du = (e - d.origin_u) / d.scale, dv = (n - d.origin_v) / d.scale;
  x = du * std::cos(t) + dv * std::sin(t);
  y = -du * std::sin(t) + dv * std::cos(t);
}

// Model position of an exported (lon, lat) through the reference series.
void LonLatToModel(const DrawingGis& d, double lon, double lat, double& x, double& y) {
  double ex, ny;
  g::RefTm(g::Wgs84(), d.projection.k0, d.projection.lon0, lat, lon, ex, ny);
  GridToModel(d, d.projection.false_easting + ex, d.projection.false_northing + ny, x, y);
}

unsigned Lcg(unsigned& s) { s = s * 1664525u + 1013904223u; return s >> 8; }
double Unit(unsigned& s) { return (Lcg(s) % 100000) / 100000.0; }

std::vector<GeoFeature> MakeFeatures(int count, int& reversed_rings, int& holes) {
  unsigned s = 4242;
  reversed_rings = 0;
  holes = 0;
  std::vector<GeoFeature> v;
  for (int i = 0; i < count; ++i) {
    GeoFeature f;
    const double cx = (Unit(s) - 0.5) * 4000, cy = (Unit(s) - 0.5) * 4000;
    const int slot = i % 10;
    if (slot <= 3) {
      f.kind = GeoFeature::Kind::Point;
      f.parts = {{{cx, cy, Unit(s) * 50}}};
    } else if (slot <= 6) {
      f.kind = GeoFeature::Kind::LineString;
      std::vector<Pos> line;
      const int n = 2 + static_cast<int>(Lcg(s) % 5);
      for (int k = 0; k < n; ++k) line.push_back({cx + k * 30.0 + Unit(s) * 5, cy + (Unit(s) - 0.5) * 40, Unit(s) * 50});
      f.parts = {line};
    } else {
      f.kind = GeoFeature::Kind::Polygon;
      const double w = 20 + Unit(s) * 40, h = 10 + Unit(s) * 30;
      std::vector<Pos> ring;
      if (i % 2) ring = {{cx, cy, 1}, {cx + w, cy, 1}, {cx + w, cy + h / 2, 1}, {cx + w / 2, cy + h / 2, 1}, {cx + w / 2, cy + h, 1}, {cx, cy + h, 1}};  // L shape, ccw
      else ring = {{cx, cy, 2}, {cx + w, cy, 2}, {cx + w, cy + h, 2}, {cx, cy + h, 2}};                                                                       // rectangle, ccw
      if (Lcg(s) % 2) { std::reverse(ring.begin(), ring.end()); ++reversed_rings; }
      if (Lcg(s) % 3 == 0) ring.push_back(ring.front());  // explicitly closed
      f.parts = {ring};
      if (i % 3 == 0 && i % 2 == 0) {  // a hole inside the rectangle (every rectangle's centre quarter), either winding
        std::vector<Pos> hole = {{cx + w * 0.3, cy + h * 0.3, 2}, {cx + w * 0.7, cy + h * 0.3, 2}, {cx + w * 0.7, cy + h * 0.7, 2}, {cx + w * 0.3, cy + h * 0.7, 2}};
        if (Lcg(s) % 2) std::reverse(hole.begin(), hole.end());
        f.parts.push_back(hole);
        ++holes;
      }
    }
    f.properties.push_back({"name", GeoValue::String("Feature " + std::to_string(i) + " \"q\" & <b> \\ / é日本")});
    f.properties.push_back({"id", GeoValue::Number(i)});
    f.properties.push_back({"ratio", GeoValue::Number(i * 0.1 + 1e-7)});
    f.properties.push_back({"flag", GeoValue::Boolean(i % 2 == 0)});
    f.properties.push_back({"note", GeoValue::String(i % 7 == 0 ? std::string("line1\nline2\ttab") : std::string("plain"))});
    v.push_back(f);
  }
  return v;
}

double Ring2dArea(const std::vector<std::pair<double, double>>& r) {  // signed, positive ccw, closed or not
  double a = 0;
  for (size_t i = 0; i < r.size(); ++i) {
    const auto& p = r[i];
    const auto& q = r[(i + 1) % r.size()];
    a += p.first * q.second - q.first * p.second;
  }
  return a / 2;
}

bool Close(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// Does the exported position (lon, lat) match model position (x, y) within tol metres?
bool PosMatches(const DrawingGis& d, double lon, double lat, const Pos& m, double tol) {
  double x, y;
  LonLatToModel(d, lon, lat, x, y);
  return std::hypot(x - m[0], y - m[1]) <= tol;
}

// The vertices of a model ring without a repeated closing vertex.
std::vector<Pos> Open(std::vector<Pos> r) {
  if (r.size() >= 2 && r.front() == r.back()) r.pop_back();
  return r;
}

bool PropsMatch(const sq8i::Json& props, const GeoFeature& f) {
  if (props.type != sq8i::Json::Object || props.Size() != f.properties.size()) return false;
  for (size_t k = 0; k < f.properties.size(); ++k) {
    const auto& kv = props.obj[k];  // the order is the order given
    if (kv.first != f.properties[k].key) return false;
    const GeoValue& v = f.properties[k].value;
    if (v.kind == GeoValue::Kind::String && !(kv.second.type == sq8i::Json::String && kv.second.str == v.text)) return false;
    if (v.kind == GeoValue::Kind::Number && !(kv.second.type == sq8i::Json::Number && kv.second.num == v.number)) return false;
    if (v.kind == GeoValue::Kind::Boolean && !(kv.second.type == sq8i::Json::Bool && kv.second.b == v.boolean)) return false;
  }
  return true;
}

}  // namespace

D8_EXTRA_TEST(Sq23InteropGeoJsonExport500) {
  using d8test::Check;
  const DrawingGis gis = Zone32Drawing();
  int reversed = 0, holes = 0;
  const std::vector<GeoFeature> feats = MakeFeatures(500, reversed, holes);
  int np = 0, nl = 0, nq = 0;
  for (const auto& f : feats) (f.kind == GeoFeature::Kind::Point ? np : f.kind == GeoFeature::Kind::LineString ? nl : nq)++;
  Check(np == 200 && nl == 150 && nq == 150 && reversed > 20 && holes > 10, "geojson: the fixture has 200 points, 150 lines, 150 polygons, reversed rings and holes");
  std::string text, err;
  Check(FeaturesToGeoJson(feats, gis, GeoJsonOptions(), text, &err) && err.empty(), "geojson: 500 features are written");
  sq8i::Json root;
  Check(sq8i::JsonParser(text).Parse(root), "geojson: the text is valid JSON");
  const sq8i::Json* fl = root.Get("features");
  Check(root.Str("type") == "FeatureCollection" && fl && fl->Size() == 500, "geojson: a FeatureCollection of 500 features");
  bool types = true, props = true, coords = true, closed = true, winding = true, two = true, order = true;
  if (fl && fl->Size() == 500) {
    for (size_t i = 0; i < 500; ++i) {
      const sq8i::Json& f = fl->At(i);
      const GeoFeature& m = feats[i];
      const sq8i::Json* geom = f.Get("geometry");
      const sq8i::Json* pr = f.Get("properties");
      if (f.Str("type") != "Feature" || !geom || !pr) { types = false; continue; }
      if (!PropsMatch(*pr, m)) props = false;
      const std::string gt = geom->Str("type");
      const sq8i::Json* c = geom->Get("coordinates");
      if (!c) { types = false; continue; }
      auto pos_ok = [&](const sq8i::Json& p, const Pos& mp) {
        if (p.type != sq8i::Json::Array || p.Size() != 2) return false;
        return PosMatches(gis, p.At(0).num, p.At(1).num, mp, 0.01);
      };
      if (m.kind == GeoFeature::Kind::Point) {
        if (gt != "Point") types = false;
        else if (!pos_ok(*c, m.parts[0][0])) coords = false;
      } else if (m.kind == GeoFeature::Kind::LineString) {
        if (gt != "LineString" || c->Size() != m.parts[0].size()) { types = false; continue; }
        for (size_t k = 0; k < c->Size(); ++k)
          if (!pos_ok(c->At(k), m.parts[0][k])) order = false;  // the order of a line is kept
      } else {
        if (gt != "Polygon" || c->Size() != m.parts.size()) { types = false; continue; }
        for (size_t r = 0; r < c->Size(); ++r) {
          const sq8i::Json& ring = c->At(r);
          const std::vector<Pos> mr = Open(m.parts[r]);
          if (ring.Size() != mr.size() + 1) { closed = false; continue; }
          if (!(ring.At(0).At(0).num == ring.At(mr.size()).At(0).num && ring.At(0).At(1).num == ring.At(mr.size()).At(1).num)) closed = false;
          std::vector<std::pair<double, double>> ll;
          std::vector<bool> used(mr.size(), false);
          for (size_t k = 0; k < mr.size(); ++k) {
            ll.push_back({ring.At(k).At(0).num, ring.At(k).At(1).num});
            if (ring.At(k).Size() != 2) two = false;
            // each exported vertex matches an unused model vertex
            bool found = false;
            for (size_t q = 0; q < mr.size() && !found; ++q)
              if (!used[q] && PosMatches(gis, ll.back().first, ll.back().second, mr[q], 0.01)) { used[q] = true; found = true; }
            if (!found) coords = false;
          }
          const double a = Ring2dArea(ll);
          if ((r == 0) != (a > 0)) winding = false;
        }
      }
    }
  }
  Check(types, "geojson: every feature has the geometry type of the model feature and valid coordinates");
  Check(props, "geojson: attributes are identical in value, type and order (quotes, backslashes, line breaks, unicode, exact numbers, booleans)");
  Check(coords, "geojson: every vertex is within 0.01 m of the placement of its model vertex (reference Transverse Mercator series)");
  Check(order, "geojson: the vertices of a line keep their order");
  Check(closed, "geojson: every ring is closed and has one more position than its distinct vertices");
  Check(winding, "geojson: exterior rings are counter-clockwise and holes clockwise whatever the model's winding");
  Check(two, "geojson: positions have 2 numbers without heights");
  // Heights: 3 numbers, the third = origin height + z within 1 mm.
  GeoJsonOptions hopt;
  hopt.heights = true;
  std::string with_h;
  Check(FeaturesToGeoJson(feats, gis, hopt, with_h), "geojson: the heights option writes");
  sq8i::Json r2;
  bool hok = sq8i::JsonParser(with_h).Parse(r2) && r2.Get("features") && r2.Get("features")->Size() == 500;
  if (hok) {
    // Point 0: z = feats[0].parts[0][0][2]; first line feature slot 4: z of its first vertex; first polygon slot 7: z 1 or 2 on every vertex.
    const sq8i::Json& p0 = r2.Get("features")->At(0).Get("geometry")->Get("coordinates")->At(2);
    hok = Close(p0.num, 500.0 + feats[0].parts[0][0][2], 1e-3) && r2.Get("features")->At(0).Get("geometry")->Get("coordinates")->Size() == 3;
    const sq8i::Json& pl = r2.Get("features")->At(4).Get("geometry")->Get("coordinates")->At(0).At(2);
    hok = hok && Close(pl.num, 500.0 + feats[4].parts[0][0][2], 1e-3);
    const sq8i::Json& pg = r2.Get("features")->At(7).Get("geometry")->Get("coordinates")->At(0);
    hok = hok && pg.Size() >= 4 && (Close(pg.At(0).At(2).num, 501.0, 1e-3) || Close(pg.At(0).At(2).num, 502.0, 1e-3));
  }
  Check(hok, "geojson: with heights each position has 3 numbers, the third being origin height + z");
  std::string again;
  Check(FeaturesToGeoJson(feats, gis, GeoJsonOptions(), again) && again == text, "geojson: the same features give the same bytes");
  // Control: a drawing turned by one more degree puts the vertices elsewhere, so the 0.01 m check above can fail.
  DrawingGis turned = gis;
  turned.rotation_deg = 21;
  std::string t2;
  sq8i::Json r3;
  bool differ = FeaturesToGeoJson(feats, turned, GeoJsonOptions(), t2) && sq8i::JsonParser(t2).Parse(r3);
  int mismatches = 0;
  if (differ) {
    for (size_t i = 0; i < 200 && i < r3.Get("features")->Size(); ++i) {
      const GeoFeature& m = feats[i];
      if (m.kind != GeoFeature::Kind::Point) continue;
      const sq8i::Json& p = *r3.Get("features")->At(i).Get("geometry")->Get("coordinates");
      if (!PosMatches(gis, p.At(0).num, p.At(1).num, m.parts[0][0], 0.01)) ++mismatches;
    }
  }
  Check(differ && mismatches > 50, "geojson: control: with the drawing turned by 1 degree most point positions are off by more than 0.01 m");
  // Empty collection and a single point of exact known position: a geographic drawing writes lon, lat as 9 decimals.
  std::string empty;
  Check(FeaturesToGeoJson({}, gis, GeoJsonOptions(), empty) && empty == "{\"type\":\"FeatureCollection\",\"features\":[]}", "geojson: no features is an empty collection");
  DrawingGis geo;
  geo.kind = GisKind::Geographic;
  GeoFeature pt;
  pt.kind = GeoFeature::Kind::Point;
  pt.parts = {{{12.5, -33.25, 7.0}}};
  pt.properties.push_back({"k", GeoValue::String("v")});
  std::string one;
  Check(FeaturesToGeoJson({pt}, geo, GeoJsonOptions(), one) && one == "{\"type\":\"FeatureCollection\",\"features\":[{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[12.500000000,-33.250000000]},\"properties\":{\"k\":\"v\"}}]}",
        "geojson: a geographic drawing's point is written as [12.500000000,-33.250000000] with the properties");
  geo.origin_u = 0;
  pt.parts = {{{-0.0000000004, 0.0, 0.0}}};
  Check(FeaturesToGeoJson({pt}, geo, GeoJsonOptions(), one) && one.find("[0.000000000,0.000000000]") != std::string::npos, "geojson: a tiny negative longitude is written as 0.000000000, never -0.000000000");
  // A polygon in a geographic drawing, clockwise in the model: written counter-clockwise and closed.
  GeoFeature poly;
  poly.kind = GeoFeature::Kind::Polygon;
  poly.parts = {{{0, 0, 0}, {0, 1, 0}, {1, 1, 0}, {1, 0, 0}}};  // clockwise
  Check(FeaturesToGeoJson({poly}, geo, GeoJsonOptions(), one) && one.find("\"coordinates\":[[[1.000000000,0.000000000],[1.000000000,1.000000000],[0.000000000,1.000000000],[0.000000000,0.000000000],[1.000000000,0.000000000]]]") != std::string::npos,
        "geojson: a clockwise square is written in reverse order, so counter-clockwise, and closed with its first position");
}

D8_EXTRA_TEST(Sq23InteropGeoJsonStringEscapes) {
  using d8test::Check;
  // RFC 8259 section 7: quotation mark, reverse solidus and the control characters U+0000 to U+001F must be escaped; the short forms \" \\ \n \r \t are the
  // ones to use for those five, \u00XX for the others. Anything else (DEL, UTF-8) is written as it is.
  DrawingGis geo;
  geo.kind = GisKind::Geographic;
  GeoFeature pt;
  pt.kind = GeoFeature::Kind::Point;
  pt.parts = {{{1, 2, 0}}};
  pt.properties.push_back({"k\"", GeoValue::String(std::string("q\"b\\") + "\n\r\t" + std::string("\x01\x1f\x7f") + "\xC3\xA9")});
  std::string out;
  Check(FeaturesToGeoJson({pt}, geo, GeoJsonOptions(), out), "geojson escapes: the feature is written");
  const std::string want = std::string("\"properties\":{\"k\\\"\":") + R"JSON("q\"b\\\n\r\t\u0001\u001f)JSON" + "\x7f\xC3\xA9\"}";
  Check(out.find(want) != std::string::npos, "geojson escapes: the key and value use \\\" \\\\ \\n \\r \\t and \\u0001 \\u001f, DEL and UTF-8 are copied");
  sq8i::Json j;
  Check(sq8i::JsonParser(out).Parse(j) && j.Get("features")->At(0).Get("properties")->obj[0].first == "k\"", "geojson escapes: the text is valid JSON and the key reads back");
  // The NUL byte is a control character too.
  pt.properties = {{"k", GeoValue::String(std::string("a\0b", 3))}};
  Check(FeaturesToGeoJson({pt}, geo, GeoJsonOptions(), out) && out.find("\"a\\u0000b\"") != std::string::npos, "geojson escapes: a NUL byte is written as \\u0000");
}

D8_EXTRA_TEST(Sq23InteropGeoJsonExportRefusals) {
  using d8test::Check;
  DrawingGis geo;
  geo.kind = GisKind::Geographic;
  GeoFeature ok_pt;
  ok_pt.kind = GeoFeature::Kind::Point;
  ok_pt.parts = {{{1, 2, 0}}};
  GeoFeature ok_poly;
  ok_poly.kind = GeoFeature::Kind::Polygon;
  ok_poly.parts = {{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}}};
  struct Case { const char* what; GeoFeature f; const char* kw; };
  std::vector<Case> cases;
  { GeoFeature f = ok_pt; f.properties = {{"a", GeoValue::Number(std::nan(""))}}; cases.push_back({"a NaN attribute", f, "not finite"}); }
  { GeoFeature f = ok_pt; f.properties = {{"a", GeoValue::Number(INFINITY)}}; cases.push_back({"an infinite attribute", f, "not finite"}); }
  { GeoFeature f = ok_pt; f.properties = {{"a", GeoValue::String("x")}, {"a", GeoValue::Number(1)}}; cases.push_back({"a duplicate key", f, "twice"}); }
  { GeoFeature f = ok_poly; f.parts = {{{0, 0, 0}, {1, 0, 0}}}; cases.push_back({"a ring with 2 vertices", f, "at least 3"}); }
  { GeoFeature f = ok_poly; f.parts = {{{0, 0, 0}, {1, 0, 0}, {2, 0, 0}}}; cases.push_back({"a ring with no area", f, "no area"}); }
  { GeoFeature f = ok_poly; f.parts = {{{0, 0, 0}, {1, 0, 0}, {0, 0, 0}}}; cases.push_back({"a ring that closes after 2 distinct vertices", f, "at least 3"}); }
  { GeoFeature f = ok_poly; f.parts.clear(); cases.push_back({"a polygon without rings", f, "no geometry"}); }
  { GeoFeature f; f.kind = GeoFeature::Kind::LineString; f.parts = {{{0, 0, 0}}}; cases.push_back({"a line with 1 position", f, "at least 2"}); }
  { GeoFeature f = ok_pt; f.parts = {{{0, 0, 0}, {1, 1, 0}}}; cases.push_back({"a point with 2 positions", f, "exactly one"}); }
  { GeoFeature f = ok_pt; f.parts.clear(); cases.push_back({"a point without geometry", f, "no geometry"}); }
  { GeoFeature f = ok_pt; f.parts = {{{std::nan(""), 0, 0}}}; cases.push_back({"a NaN model position", f, "not finite"}); }
  { GeoFeature f = ok_pt; f.parts = {{{0, 95, 0}}}; cases.push_back({"a latitude of 95 degrees", f, "latitude"}); }
  for (const Case& c : cases) {
    std::string out = "keep", err;
    const bool failed = !FeaturesToGeoJson({ok_pt, ok_pt, c.f}, geo, GeoJsonOptions(), out, &err);
    Check(failed && out == "keep" && err.find("feature 2") != std::string::npos && err.find(c.kw) != std::string::npos, (std::string("geojson refusal: ") + c.what + " is refused, names feature 2, says \"" + c.kw + "\" and leaves the output alone").c_str());
    std::string kml = "keep", err2;
    Check(!FeaturesToKml({ok_pt, ok_pt, c.f}, geo, kml, &err2) && kml == "keep" && err2.find("feature 2") != std::string::npos && err2.find(c.kw) != std::string::npos, (std::string("kml refusal: ") + c.what + " is refused too").c_str());
  }
  std::string out;
  Check(FeaturesToGeoJson({ok_pt, ok_pt, ok_poly}, geo, GeoJsonOptions(), out), "geojson refusal: control: the good features are written");
  // A ring that repeats its first vertex at the end is the same polygon as the open ring.
  GeoFeature closed_poly = ok_poly;
  closed_poly.parts[0].push_back(closed_poly.parts[0].front());
  std::string a, b;
  Check(FeaturesToGeoJson({ok_poly}, geo, GeoJsonOptions(), a) && FeaturesToGeoJson({closed_poly}, geo, GeoJsonOptions(), b) && a == b, "geojson refusal: control: an explicitly closed ring gives the same text as an open one");
}

D8_EXTRA_TEST(Sq23InteropKmlExport500) {
  using d8test::Check;
  const DrawingGis gis = Zone32Drawing();
  int reversed = 0, holes = 0;
  const std::vector<GeoFeature> feats = MakeFeatures(500, reversed, holes);
  std::string text, err;
  Check(FeaturesToKml(feats, gis, text, &err), "kml: 500 features are written");
  sq12x::Node root;
  Check(sq12x::Parse(text, root) && root.name == "kml" && root.Attr("xmlns") == "http://www.opengis.net/kml/2.2", "kml: valid XML, root kml in the KML 2.2 namespace");
  const sq12x::Node* doc = root.Child("Document");
  Check(doc && doc->Count("Placemark") == 500, "kml: a Document with 500 Placemarks");
  bool names = true, extd = true, coords = true, closed = true, winding = true, kinds = true;
  if (doc && doc->Count("Placemark") == 500) {
    for (size_t i = 0; i < 500; ++i) {
      const sq12x::Node& pm = *doc->Child("Placemark", i);
      const GeoFeature& m = feats[i];
      const sq12x::Node* nm = pm.Child("name");
      if (!nm || nm->text != m.properties[0].value.text) names = false;
      const sq12x::Node* ed = pm.Child("ExtendedData");
      if (!ed || ed->Count("Data") != m.properties.size()) { extd = false; continue; }
      for (size_t k = 0; k < m.properties.size(); ++k) {
        const sq12x::Node* d = ed->Child("Data", k);
        const sq12x::Node* v = d ? d->Child("value") : nullptr;
        const GeoValue& gv = m.properties[k].value;
        if (!d || !v || d->Attr("name") != m.properties[k].key) { extd = false; continue; }
        if (gv.kind == GeoValue::Kind::String && v->text != gv.text) extd = false;
        if (gv.kind == GeoValue::Kind::Number && std::strtod(v->text.c_str(), nullptr) != gv.number) extd = false;
        if (gv.kind == GeoValue::Kind::Boolean && v->text != (gv.boolean ? "true" : "false")) extd = false;
      }
      auto parse_coords = [&](const sq12x::Node& node, std::vector<std::array<double, 3>>& out) {
        const sq12x::Node* c = node.Child("coordinates");
        if (!c) return false;
        out.clear();
        size_t p = 0;
        const std::string& s = c->text;
        while (p < s.size()) {
          while (p < s.size() && s[p] == ' ') ++p;
          if (p >= s.size()) break;
          size_t e = s.find(' ', p);
          if (e == std::string::npos) e = s.size();
          const std::string tup = s.substr(p, e - p);
          std::array<double, 3> v{};
          size_t q = 0;
          for (int a = 0; a < 3; ++a) {
            const size_t cm = tup.find(',', q);
            if (a < 2 && cm == std::string::npos) return false;
            v[static_cast<size_t>(a)] = std::strtod(tup.substr(q, cm == std::string::npos ? std::string::npos : cm - q).c_str(), nullptr);
            q = cm == std::string::npos ? tup.size() : cm + 1;
          }
          if (q < tup.size()) return false;
          out.push_back(v);
          p = e;
        }
        return true;
      };
      std::vector<std::array<double, 3>> cs;
      if (m.kind == GeoFeature::Kind::Point) {
        const sq12x::Node* pt = pm.Child("Point");
        if (!pt || !parse_coords(*pt, cs) || cs.size() != 1 || !PosMatches(gis, cs[0][0], cs[0][1], m.parts[0][0], 0.01) || std::fabs(cs[0][2] - (500 + m.parts[0][0][2])) > 1e-3) coords = false;
      } else if (m.kind == GeoFeature::Kind::LineString) {
        const sq12x::Node* ls = pm.Child("LineString");
        if (!ls || !parse_coords(*ls, cs) || cs.size() != m.parts[0].size()) { kinds = false; continue; }
        for (size_t k = 0; k < cs.size(); ++k)
          if (!PosMatches(gis, cs[k][0], cs[k][1], m.parts[0][k], 0.01) || std::fabs(cs[k][2] - (500 + m.parts[0][k][2])) > 1e-3) coords = false;
      } else {
        const sq12x::Node* pg = pm.Child("Polygon");
        if (!pg || pg->Count("outerBoundaryIs") != 1 || pg->Count("innerBoundaryIs") != m.parts.size() - 1) { kinds = false; continue; }
        for (size_t r = 0; r < m.parts.size(); ++r) {
          const sq12x::Node* b = r == 0 ? pg->Child("outerBoundaryIs") : pg->Child("innerBoundaryIs", r - 1);
          const sq12x::Node* lr = b ? b->Child("LinearRing") : nullptr;
          if (!lr || !parse_coords(*lr, cs)) { kinds = false; continue; }
          const std::vector<Pos> mr = Open(m.parts[r]);
          if (cs.size() != mr.size() + 1) { closed = false; continue; }
          if (cs.front()[0] != cs.back()[0] || cs.front()[1] != cs.back()[1]) closed = false;
          std::vector<std::pair<double, double>> ll;
          std::vector<bool> used(mr.size(), false);
          for (size_t k = 0; k < mr.size(); ++k) {
            ll.push_back({cs[k][0], cs[k][1]});
            bool found = false;
            for (size_t q = 0; q < mr.size() && !found; ++q)
              if (!used[q] && PosMatches(gis, cs[k][0], cs[k][1], mr[q], 0.01)) { used[q] = true; found = true; }
            if (!found) coords = false;
          }
          if ((r == 0) != (Ring2dArea(ll) > 0)) winding = false;
        }
      }
    }
  }
  Check(kinds, "kml: Point, LineString and Polygon with outerBoundaryIs / innerBoundaryIs LinearRing as the model features");
  Check(names, "kml: <name> is the \"name\" attribute, with XML escapes undone (quotes, ampersand, angle brackets, unicode)");
  Check(extd, "kml: ExtendedData holds every attribute as Data name / value in order (numbers exactly, booleans true / false, line breaks kept)");
  Check(coords, "kml: every coordinate is lon,lat,height within 0.01 m and 1 mm of the placement of the model vertex");
  Check(closed, "kml: every ring is closed");
  Check(winding, "kml: outer rings counter-clockwise, inner rings clockwise");
  // No <name> when there is no string "name" attribute; the escaping of the raw text.
  GeoFeature pt;
  pt.kind = GeoFeature::Kind::Point;
  pt.parts = {{{10, 20, 0}}};
  pt.properties = {{"name", GeoValue::Number(5)}, {"a&b", GeoValue::String("x<y>\"z'")}};
  DrawingGis geo;
  geo.kind = GisKind::Geographic;
  std::string k;
  Check(FeaturesToKml({pt}, geo, k) && k.find("<name>") == std::string::npos && k.find("<Data name=\"a&amp;b\"><value>x&lt;y&gt;&quot;z&apos;</value></Data>") != std::string::npos &&
            k.find("<coordinates>10.000000000,20.000000000,0.000</coordinates>") != std::string::npos,
        "kml: a numeric name gives no <name>; keys and values are XML-escaped; coordinates are lon,lat,height with 9 and 3 decimals");
  Check(FeaturesToKml({}, geo, k) && k.find("<Document></Document>") != std::string::npos, "kml: no features is an empty Document");
  GeoFeature bare = pt;
  bare.properties.clear();
  Check(FeaturesToKml({bare}, geo, k) && k.find("ExtendedData") == std::string::npos, "kml: no attributes, no ExtendedData");
}

D8_EXTRA_TEST(Sq23InteropGeoJsonImportRfcSample) {
  using d8test::Check;
  // RFC 7946 section 1.5 example (with the nested property replaced by a number: nested values are refused, tested below).
  const std::string rfc =
      "{ \"type\": \"FeatureCollection\", \"features\": [\n"
      "{ \"type\": \"Feature\", \"geometry\": {\"type\": \"Point\", \"coordinates\": [102.0, 0.5]}, \"properties\": {\"prop0\": \"value0\"} },\n"
      "{ \"type\": \"Feature\", \"geometry\": { \"type\": \"LineString\", \"coordinates\": [ [102.0, 0.0], [103.0, 1.0], [104.0, 0.0], [105.0, 1.0] ] },\n"
      "  \"properties\": { \"prop0\": \"value0\", \"prop1\": 0.0 } },\n"
      "{ \"type\": \"Feature\", \"geometry\": { \"type\": \"Polygon\", \"coordinates\": [ [ [100.0, 0.0], [101.0, 0.0], [101.0, 1.0], [100.0, 1.0], [100.0, 0.0] ] ] },\n"
      "  \"properties\": { \"prop0\": \"value0\", \"prop1\": 5 } }\n"
      "] }";
  DrawingGis geo;
  geo.kind = GisKind::Geographic;  // model x = longitude, y = latitude
  std::vector<GeoFeature> f;
  std::string err;
  Check(GeoJsonToFeatures(rfc, geo, f, &err) && f.size() == 3, "import: the RFC 7946 example reads as 3 features");
  if (f.size() == 3) {
    Check(f[0].kind == GeoFeature::Kind::Point && f[0].parts.size() == 1 && f[0].parts[0].size() == 1 && f[0].parts[0][0] == (Pos{102.0, 0.5, 0.0}), "import: the point is (102, 0.5, 0)");
    Check(f[1].kind == GeoFeature::Kind::LineString && f[1].parts[0].size() == 4 && f[1].parts[0][1] == (Pos{103.0, 1.0, 0.0}) && f[1].parts[0][3] == (Pos{105.0, 1.0, 0.0}), "import: the line has 4 positions in order");
    Check(f[2].kind == GeoFeature::Kind::Polygon && f[2].parts.size() == 1 && f[2].parts[0].size() == 4 && f[2].parts[0][0] == (Pos{100, 0, 0}) && f[2].parts[0][2] == (Pos{101, 1, 0}), "import: the polygon ring loses its closing position (4 vertices)");
    Check(f[0].properties.size() == 1 && f[0].properties[0].key == "prop0" && f[0].properties[0].value == GeoValue::String("value0"), "import: a string property");
    Check(f[1].properties.size() == 2 && f[1].properties[1].key == "prop1" && f[1].properties[1].value == GeoValue::Number(0.0), "import: a number property, in order");
    Check(f[2].properties[1].value == GeoValue::Number(5), "import: the polygon's number property");
  }
  // The nested property of the RFC example is refused, naming feature 2.
  std::string nested = rfc;
  nested.replace(nested.find("\"prop1\": 5"), 10, "\"prop1\": {\"this\": \"that\"}");
  std::vector<GeoFeature> keep(1);
  err.clear();
  Check(!GeoJsonToFeatures(nested, geo, keep, &err) && keep.size() == 1 && err.find("feature 2") != std::string::npos && err.find("prop1") != std::string::npos, "import: a nested property is refused naming feature 2 and prop1");
  // A single Feature, heights, null properties, escapes (BMP and surrogate pair), booleans.
  const std::string single =
      "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[8.5,47.25,430.5]},\"properties\":{\"a\":null,\"b\":true,\"c\":\"\\u00e9\\ud83d\\ude00\\n\",\"d\":-1.5e2}}";
  Check(GeoJsonToFeatures(single, geo, f, &err) && f.size() == 1 && f[0].parts[0][0] == (Pos{8.5, 47.25, 430.5}), "import: a single Feature with a height");
  if (f.size() == 1) {
    Check(f[0].properties.size() == 3 && f[0].properties[0].key == "b" && f[0].properties[0].value == GeoValue::Boolean(true), "import: null is skipped, true is a boolean");
    Check(f[0].properties[1].value == GeoValue::String("\xC3\xA9\xF0\x9F\x98\x80\n"), "import: \\u00e9, a surrogate pair and \\n decode to UTF-8");
    Check(f[0].properties[2].value == GeoValue::Number(-150.0), "import: -1.5e2 is -150");
  }
  Check(GeoJsonToFeatures("{\"type\":\"FeatureCollection\",\"features\":[]}", geo, f) && f.empty(), "import: an empty collection gives no features");
  Check(GeoJsonToFeatures(" \n\t\r{ \"type\" : \"FeatureCollection\" ,\n \"features\" : [ ] }\r\n  ", geo, f) && f.empty(), "import: white space around the text and between its tokens is allowed");
  Check(!GeoJsonToFeatures("{\"type\":\"FeatureCollection\",\"features\":[]} \n x", geo, f) && !GeoJsonToFeatures("\n", geo, f), "import: text after white space, and only white space, are refused");
  const std::string three = "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\u65e5\\u0800\\uffff\"}}";
  Check(GeoJsonToFeatures(three, geo, f) && f.size() == 1 && f[0].properties[0].value == GeoValue::String("\xE6\x97\xA5\xE0\xA0\x80\xEF\xBF\xBF"), "import: \\u65e5 \\u0800 \\uffff decode to the 3-byte UTF-8 sequences E6 97 A5, E0 A0 80, EF BF BF");
  const std::string two = "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\u0080\\u07ff\\u007f\\u0000\"}}";
  Check(GeoJsonToFeatures(two, geo, f) && f.size() == 1 && f[0].properties[0].value == GeoValue::String(std::string("\xC2\x80\xDF\xBF\x7f\0", 6)), "import: \\u0080 \\u07ff \\u007f \\u0000 decode to C2 80, DF BF, 7F and a NUL");
  const std::string four = "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\ud800\\udc00\\ud840\\udc00\\udbff\\udfff\"}}";
  Check(GeoJsonToFeatures(four, geo, f) && f.size() == 1 && f[0].properties[0].value == GeoValue::String("\xF0\x90\x80\x80\xF0\xA0\x80\x80\xF4\x8F\xBF\xBF"), "import: surrogate pairs for U+10000, U+20000 and U+10FFFF decode to F0 90 80 80, F0 A0 80 80, F4 8F BF BF");
  const std::string nums = "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1E+0,2e-0]},\"properties\":{\"a\":1E+2,\"b\":5e-1,\"c\":-2.5E-1,\"d\":0e0,\"e\":7E3}}";
  Check(GeoJsonToFeatures(nums, geo, f) && f.size() == 1 && f[0].properties.size() == 5 && f[0].properties[0].value == GeoValue::Number(100.0) && f[0].properties[1].value == GeoValue::Number(0.5) &&
            f[0].properties[2].value == GeoValue::Number(-0.25) && f[0].properties[3].value == GeoValue::Number(0.0) && f[0].properties[4].value == GeoValue::Number(7000.0) && f[0].parts[0][0][0] == 1.0 && f[0].parts[0][0][1] == 2.0,
        "import: numbers with exponents 1E+2, 5e-1, -2.5E-1, 0e0, 7E3 and coordinates 1E+0, 2e-0 are read");
  Check(!GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1e,2]},\"properties\":{}}", geo, f) && !GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1e+,2]},\"properties\":{}}", geo, f) &&
            !GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1.,2]},\"properties\":{}}", geo, f) && !GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[+1,2]},\"properties\":{}}", geo, f),
        "import: an exponent without digits, a point without decimals and a plus sign are refused");
  Check(GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\uD83D\\uDE00\\u00E9\"}}", geo, f) && f[0].properties[0].value == GeoValue::String("\xF0\x9F\x98\x80\xC3\xA9"), "import: upper-case hex digits are read");
  // Refusals; `f` keeps its content on failure.
  f.assign(2, GeoFeature());
  struct Bad { const char* what; std::string text; };
  const std::vector<Bad> bad = {
      {"invalid JSON", "{\"type\":"},
      {"trailing text", "{\"type\":\"FeatureCollection\",\"features\":[]} x"},
      {"a geometry type that is not a collection or feature", "{\"type\":\"Point\",\"coordinates\":[1,2]}"},
      {"a MultiPolygon", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"MultiPolygon\",\"coordinates\":[]},\"properties\":{}}"},
      {"a feature without geometry", "{\"type\":\"Feature\",\"geometry\":null,\"properties\":{}}"},
      {"a position with one number", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1]},\"properties\":{}}"},
      {"a latitude of 91", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,91]},\"properties\":{}}"},
      {"a longitude of 181", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[181,1]},\"properties\":{}}"},
      {"a string coordinate", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[\"1\",2]},\"properties\":{}}"},
      {"a ring of 3 positions", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Polygon\",\"coordinates\":[[[0,0],[1,0],[0,0]]]},\"properties\":{}}"},
      {"a line of 1 position", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"LineString\",\"coordinates\":[[0,0]]},\"properties\":{}}"},
      {"a high surrogate followed by an ordinary escape", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\ud83d\\u0041\"}}"},
      {"a bad hex digit in a low surrogate", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\ud83d\\ude0g\"}}"},
      {"a bad hex digit in a basic escape", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\u00g9\"}}"},
      {"a truncated escape", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\u00"},
      {"a lone low surrogate", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\ude00\"}}"},
      {"a raw tab inside a string", std::string("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"x\ty\"}}")},
      {"a raw line feed inside a string", std::string("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"x\ny\"}}")},
      {"nesting 70 levels deep in a foreign member", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{},\"extra\":" + std::string(70, '[') + std::string(70, ']') + "}"},
      {"a lone surrogate", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":\"\\ud83d\"}}"},
      {"an unquoted key", "{type:\"Feature\"}"},
      {"a leading zero number", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[01,2]},\"properties\":{}}"},
      {"an array property", "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{\"a\":[1]}}"},
  };
  for (const Bad& b : bad) {
    err.clear();
    Check(!GeoJsonToFeatures(b.text, geo, f, &err) && f.size() == 2 && !err.empty(), (std::string("import refusal: ") + b.what + " is refused with a message and the features are untouched").c_str());
  }
  Check(GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[1,2]},\"properties\":{},\"extra\":" + std::string(55, '[') + std::string(55, ']') + "}", geo, f) && f.size() == 1,
        "import refusal: control: a foreign member nested 55 levels deep is read (and ignored), 70 levels is refused");
  // Control: the good minimal feature is read.
  Check(GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[181,1]},\"properties\":{}}", geo, f) == false &&
            GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[180,1]},\"properties\":{}}", geo, f) && f.size() == 1,
        "import refusal: control: longitude 180 is read, 181 is not");
  Check(GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[10,90]},\"properties\":{}}", geo, f) && GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[-180,-90]},\"properties\":{}}", geo, f) && f.size() == 1 &&
            !GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[10,-90.0001]},\"properties\":{}}", geo, f) && !GeoJsonToFeatures("{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[-180.0001,0]},\"properties\":{}}", geo, f),
        "import refusal: control: latitude +-90 and longitude -180 are read, just beyond them is not");
  // Projected import against the reference series: a position (lon 10.5, lat 48.2) of a zone-32 drawing is the model point whose placement is the series' (E, N).
  const DrawingGis gis = Zone32Drawing();
  const std::string proj = "{\"type\":\"FeatureCollection\",\"features\":[{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[10.5,48.2,520.0]},\"properties\":{}}]}";
  Check(GeoJsonToFeatures(proj, gis, f) && f.size() == 1, "import: a position is read into a projected drawing");
  if (f.size() == 1) {
    double x, y;
    LonLatToModel(gis, 10.5, 48.2, x, y);
    Check(std::hypot(f[0].parts[0][0][0] - x, f[0].parts[0][0][1] - y) < 0.01 && std::fabs(f[0].parts[0][0][2] - 20.0) < 1e-9, "import: the model position equals the inverse placement of the reference series within 0.01 m; height 520 - 500 = 20");
  }
}

D8_EXTRA_TEST(Sq23InteropDistrictGeoJson) {
  using d8test::Check;
  const DrawingGis gis = Zone32Drawing();
  // 20 buildings on a 5 x 4 grid, 80 m apart; footprints a x b rotated by an angle, 1..6 stories.
  std::vector<DistrictBuilding> bs;
  for (int i = 0; i < 20; ++i) {
    DistrictBuilding b;
    b.id = "b" + std::to_string(i + 1);
    b.name = "Building " + std::to_string(i + 1);
    b.stories = 1 + i % 6;
    const double cx = (i % 5) * 80.0, cy = (i / 5) * 80.0, a = 20 + i, c = 12 + (i % 4) * 3, ang = g::Rad(7.0 * i);
    const double cs = std::cos(ang), sn = std::sin(ang);
    const double px[4] = {-a / 2, a / 2, a / 2, -a / 2}, py[4] = {-c / 2, -c / 2, c / 2, c / 2};
    for (int k = 0; k < 4; ++k) b.footprint.push_back({cx + px[k] * cs - py[k] * sn, cy + px[k] * sn + py[k] * cs, 0});
    if (i % 4 == 0) b.detailed_model_filename = "detail_" + std::to_string(i + 1) + ".json";
    bs.push_back(b);
  }
  std::string text, err;
  Check(DistrictToGeoJson(bs, gis, text, &err), "district: 20 buildings are written");
  sq8i::Json root;
  Check(sq8i::JsonParser(text).Parse(root) && root.Get("features") && root.Get("features")->Size() == 20, "district: valid JSON, 20 features");
  bool props = true, area_ok = true, area_prop = true, links = true;
  double worst_area = 0;
  if (root.Get("features") && root.Get("features")->Size() == 20) {
    for (size_t i = 0; i < 20; ++i) {
      const sq8i::Json& f = root.Get("features")->At(i);
      const sq8i::Json* pr = f.Get("properties");
      const DistrictBuilding& b = bs[i];
      if (!pr || pr->Str("type") != "Building" || pr->Str("id") != b.id || pr->Str("name") != b.name || pr->Num("number_of_stories") != b.stories) props = false;
      if (b.detailed_model_filename.empty() != (pr->Get("detailed_model_filename") == nullptr)) links = false;
      if (!b.detailed_model_filename.empty() && pr->Str("detailed_model_filename") != b.detailed_model_filename) links = false;
      if (f.Get("geometry")->Str("type") != "Polygon") props = false;
      // Independent area: project the exported ring with the reference series to grid metres and take the shoelace area.
      const sq8i::Json& ring = f.Get("geometry")->Get("coordinates")->At(0);
      std::vector<std::pair<double, double>> grid;
      for (size_t k = 0; k + 1 < ring.Size(); ++k) {
        double x, y;
        g::RefTm(g::Wgs84(), gis.projection.k0, gis.projection.lon0, ring.At(k).At(1).num, ring.At(k).At(0).num, x, y);
        grid.push_back({x, y});
      }
      const double footprint = std::fabs(Ring2dArea(grid));
      const double want = footprint * b.stories;
      // The model footprint area (rectangle a x c) times scale^2 = grid area (the model is in grid metres).
      const double a = 20 + static_cast<double>(i), c = 12 + static_cast<double>(i % 4) * 3;
      if (std::fabs(footprint - a * c) > 0.001 * a * c) area_ok = false;
      const double prop_area = pr->Num("floor_area");
      worst_area = std::fmax(worst_area, std::fabs(prop_area - want) / want);
      if (std::fabs(prop_area - want) > 0.001 * want || std::fabs(prop_area - a * c * b.stories) > 0.001 * a * c * b.stories) area_prop = false;
    }
  }
  bool ccw = true;
  if (root.Get("features") && root.Get("features")->Size() == 20) {
    for (size_t i = 0; i < 20; ++i) {
      const sq8i::Json& ring = root.Get("features")->At(i).Get("geometry")->Get("coordinates")->At(0);
      std::vector<std::pair<double, double>> ll;
      for (size_t k = 0; k < ring.Size(); ++k) ll.push_back({ring.At(k).At(0).num, ring.At(k).At(1).num});
      if (!(Ring2dArea(ll) > 0) || ring.At(0).At(0).num != ring.At(ring.Size() - 1).At(0).num || ring.At(0).At(1).num != ring.At(ring.Size() - 1).At(1).num) ccw = false;
    }
  }
  Check(ccw, "district: every footprint ring is closed and counter-clockwise in longitude / latitude (RFC 7946 right-hand rule), also for rotated rectangles");
  Check(props, "district: each feature is a Polygon with type Building, id, name and number_of_stories");
  Check(area_ok, "district: the exported footprint, projected independently, has the area of the model rectangle within 0.1 %");
  Check(area_prop, "district: floor_area equals the independently projected footprint area times the stories within 0.1 %");
  Check(links, "district: detailed_model_filename is present exactly for the buildings that have one");
  // Round trip: import back; vertices within 1 mm in the model; re-export within 1e-7 degree of the first export.
  std::vector<DistrictBuilding> back;
  int skipped = -1;
  Check(GeoJsonToDistrict(text, gis, back, &skipped, &err) && back.size() == 20 && skipped == 0, "district: the text reads back as 20 buildings, none skipped");
  bool same = back.size() == 20;
  for (size_t i = 0; same && i < 20; ++i) {
    const DistrictBuilding& b = bs[i];
    const DistrictBuilding& r = back[i];
    if (r.id != b.id || r.name != b.name || r.stories != b.stories || r.detailed_model_filename != b.detailed_model_filename || r.footprint.size() != 4) { same = false; break; }
    // The imported ring may start at another vertex and wind the other way: every original vertex has a partner within 1 mm.
    for (const Pos& p : b.footprint) {
      bool found = false;
      for (const Pos& q : r.footprint)
        if (std::hypot(p[0] - q[0], p[1] - q[1]) < 1e-3) found = true;
      if (!found) same = false;
    }
  }
  Check(same, "district: id, name, stories, link and every footprint vertex (within 1 mm) come back");
  std::string again;
  sq8i::Json r1, r2;
  bool deg_ok = DistrictToGeoJson(back, gis, again) && sq8i::JsonParser(again).Parse(r2) && sq8i::JsonParser(text).Parse(r1);
  double worst_deg = 0;
  if (deg_ok) {
    for (size_t i = 0; i < 20; ++i) {
      const sq8i::Json& a = r1.Get("features")->At(i).Get("geometry")->Get("coordinates")->At(0);
      const sq8i::Json& b2 = r2.Get("features")->At(i).Get("geometry")->Get("coordinates")->At(0);
      if (a.Size() != b2.Size()) { deg_ok = false; break; }
      for (size_t k = 0; k < a.Size(); ++k)
        for (size_t c = 0; c < 2; ++c) worst_deg = std::fmax(worst_deg, std::fabs(a.At(k).At(c).num - b2.At(k).At(c).num));
    }
  }
  Check(deg_ok && worst_deg < 1e-7, "district: exporting the imported buildings reproduces every longitude and latitude within 1e-7 degree");
  // A drawing whose unit is half a coordinate-system unit (scale 2): floor_area is in the coordinate system's square metres: model area * 4 * stories.
  {
    DrawingGis scaled = gis;
    scaled.scale = 2.0;
    DistrictBuilding b;
    b.id = "s1";
    b.stories = 3;
    b.footprint = {{0, 0, 0}, {10, 0, 0}, {10, 5, 0}, {0, 5, 0}};  // 50 model units squared = 200 m^2 at scale 2
    std::string t2;
    sq8i::Json j2;
    Check(DistrictToGeoJson({b}, scaled, t2) && sq8i::JsonParser(t2).Parse(j2) && j2.Get("features")->At(0).Get("properties")->Num("floor_area") == 600.0, "district: with scale 2 a 10 x 5 footprint on 3 stories has floor_area 3 * 200 = 600");
    sq8i::Json j3;
    Check(DistrictToGeoJson({b}, gis, t2) && sq8i::JsonParser(t2).Parse(j3) && j3.Get("features")->At(0).Get("properties")->Num("floor_area") == 150.0, "district: with scale 1 the same footprint has floor_area 3 * 50 = 150");
  }
  // Skipped features and refusals.
  const std::string mixed =
      "{\"type\":\"FeatureCollection\",\"features\":["
      "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[10,48]},\"properties\":{\"type\":\"Building\",\"id\":\"p\",\"number_of_stories\":1}},"
      "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Polygon\",\"coordinates\":[[[10,48],[10.001,48],[10.001,48.001],[10,48]]]},\"properties\":{\"type\":\"District\",\"id\":\"d\"}},"
      "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Polygon\",\"coordinates\":[[[10,48],[10.001,48],[10.001,48.001],[10,48]]]},\"properties\":{\"type\":\"Building\",\"id\":\"ok\",\"number_of_stories\":3}}]}";
  DrawingGis geo;
  geo.kind = GisKind::Geographic;
  Check(GeoJsonToDistrict(mixed, geo, back, &skipped) && back.size() == 1 && skipped == 2 && back[0].id == "ok" && back[0].stories == 3 && back[0].name.empty(), "district: a point and a non-building polygon are skipped and counted; a missing name is empty");
  std::vector<DistrictBuilding> keep(2);
  auto bad_text = [&](const std::string& props_json) {
    return "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Polygon\",\"coordinates\":[[[10,48],[10.001,48],[10.001,48.001],[10,48]]]},\"properties\":" + props_json + "}";
  };
  err.clear();
  Check(!GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"number_of_stories\":2}"), geo, keep, nullptr, &err) && keep.size() == 2 && err.find("feature 0") != std::string::npos, "district refusal: a building without id is refused, naming feature 0");
  Check(!GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\",\"number_of_stories\":2.5}"), geo, keep) && !GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\",\"number_of_stories\":0}"), geo, keep) &&
            !GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\"}"), geo, keep) && !GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\",\"number_of_stories\":\"2\"}"), geo, keep),
        "district refusal: stories that are fractional, zero, missing or text are refused");
  Check(!GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"\",\"number_of_stories\":2}"), geo, keep, nullptr, &err) && err.find("id") != std::string::npos, "district refusal: a building with an empty id is refused");
  Check(GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\",\"number_of_stories\":1000}"), geo, keep) && keep.size() == 1 && keep[0].stories == 1000 &&
            !GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\",\"number_of_stories\":1001}"), geo, keep) && !GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\",\"number_of_stories\":1e300}"), geo, keep),
        "district refusal: 1000 stories are read, 1001 and 1e300 are refused");
  Check(GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\",\"number_of_stories\":1}"), geo, keep) && keep.size() == 1 && keep[0].stories == 1, "district refusal: 1 story is read");
  Check(GeoJsonToDistrict(bad_text("{\"type\":\"Building\",\"id\":\"x\",\"number_of_stories\":2}"), geo, keep) && keep.size() == 1, "district refusal: control: the same feature with 2 stories is read");
  std::vector<DistrictBuilding> one = {bs[0]};
  std::string o2 = "keep";
  one[0].id.clear();
  Check(!DistrictToGeoJson(one, gis, o2, &err) && o2 == "keep" && err.find("building 0") != std::string::npos, "district refusal: writing a building without id is refused naming building 0");
  one[0] = bs[0];
  one[0].stories = 0;
  Check(!DistrictToGeoJson(one, gis, o2, &err) && o2 == "keep", "district refusal: writing a building with 0 stories is refused");
  one[0] = bs[0];
  one[0].footprint = {{0, 0, 0}, {1, 1, 0}, {2, 2, 0}};
  err.clear();
  Check(!DistrictToGeoJson(one, gis, o2, &err) && o2 == "keep" && err.find("building") != std::string::npos, "district refusal: a footprint with no area is refused as a building");
}
