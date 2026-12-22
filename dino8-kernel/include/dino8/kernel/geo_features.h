#pragma once

#include <array>
#include <string>
#include <vector>

#include "dino8/kernel/geo_crs.h"

namespace dino8::kernel {

// Features (points, lines, polygons with attributes) of a model written as GeoJSON (RFC 7946) and as KML (OGC KML 2.2), in WGS84 latitude and longitude, and
// GeoJSON read back into model coordinates. The model coordinates are carried to WGS84 through the DrawingGis of the drawing (geo_crs.h).
//
// A polygon is a list of rings in model coordinates, the first the outer ring, the others holes; a ring is given with or without the closing vertex (a last
// vertex equal to the first is dropped), needs at least 3 distinct vertices and a non-zero area. A line needs 2 points. A point is one position. Heights are the
// third coordinate. Attributes are string, number or boolean values under distinct keys.
struct GeoValue {
  enum class Kind { String, Number, Boolean };
  Kind kind = Kind::String;
  std::string text;
  double number = 0;
  bool boolean = false;
  static GeoValue String(const std::string& s) { GeoValue v; v.kind = Kind::String; v.text = s; return v; }
  static GeoValue Number(double d) { GeoValue v; v.kind = Kind::Number; v.number = d; return v; }
  static GeoValue Boolean(bool b) { GeoValue v; v.kind = Kind::Boolean; v.boolean = b; return v; }
  bool operator==(const GeoValue& o) const { return kind == o.kind && text == o.text && number == o.number && boolean == o.boolean; }
};

struct GeoProperty {
  std::string key;
  GeoValue value;
};

struct GeoFeature {
  enum class Kind { Point, LineString, Polygon };
  Kind kind = Kind::Point;
  std::vector<std::vector<std::array<double, 3>>> parts;  // Point: parts[0][0]; LineString: parts[0]; Polygon: one ring per part
  std::vector<GeoProperty> properties;
};

// GeoJSON: {"type":"FeatureCollection","features":[...]} in the order given, each {"type":"Feature","geometry":{...},"properties":{...}}; positions are
// [longitude, latitude] or, with `heights`, [longitude, latitude, height], longitude and latitude with 9 decimals (0.1 mm on the ground), heights with 3;
// rings are closed (first position repeated at the end) and follow the right-hand rule: the outer ring counter-clockwise, holes clockwise, as seen in the
// longitude / latitude plane (the order of the model's ring is reversed where needed). Properties are written in the order given; numbers in the shortest
// text that reads back exactly. Fails (out untouched, message names the feature, 0 based) for a feature that is invalid in the way described above, a
// property value that is not finite, a duplicate key, or a position that cannot be carried to WGS84.
struct GeoJsonOptions {
  bool heights = false;
};
bool FeaturesToGeoJson(const std::vector<GeoFeature>& features, const DrawingGis& gis, const GeoJsonOptions& options, std::string& out, std::string* error = nullptr);

// KML: <kml xmlns="http://www.opengis.net/kml/2.2"><Document> with one Placemark per feature, in order: <name> from the property "name" when it is a string,
// <ExtendedData> with one <Data name="key"><value>text</value></Data> per property (numbers in the shortest text, booleans as true / false), then the Point,
// LineString or Polygon (outerBoundaryIs / innerBoundaryIs with a LinearRing) whose <coordinates> are "lon,lat,height" tuples separated by blanks, with the
// same ring rules, closing and 9 / 3 decimals as the GeoJSON. Text is escaped for XML (& < > " ').
bool FeaturesToKml(const std::vector<GeoFeature>& features, const DrawingGis& gis, std::string& out, std::string* error = nullptr);

// Reads a GeoJSON FeatureCollection (or one Feature) of Point, LineString and Polygon geometries into model coordinates; polygon rings lose the closing
// vertex; a position without height gets 0. Properties must be string, number or boolean (null is skipped; objects and arrays are refused). Fails (features
// untouched, message names the feature) for text that is not JSON, a feature without geometry, a Multi* or other geometry type, positions with fewer than
// two numbers, longitude / latitude out of range, a string with a raw control character, a nesting of more than 64 levels, or a position that does not project.
bool GeoJsonToFeatures(const std::string& text, const DrawingGis& gis, std::vector<GeoFeature>& out, std::string* error = nullptr);

// District model: buildings as footprints with attributes, in the GeoJSON form that URBANopt reads (each building a Polygon feature whose properties are
// "type": "Building", "id", "name", "number_of_stories" (number), "floor_area" (number, m^2) and, when given, "detailed_model_filename"). floor_area is the
// planar area of the footprint in the model, times scale^2 of the drawing (m^2 of the coordinate system), times the stories.
struct DistrictBuilding {
  std::string id;
  std::string name;
  int stories = 1;
  std::vector<std::array<double, 3>> footprint;  // outer ring in model coordinates
  std::string detailed_model_filename;
};
bool DistrictToGeoJson(const std::vector<DistrictBuilding>& buildings, const DrawingGis& gis, std::string& out, std::string* error = nullptr);
// Reads the features of a GeoJSON text whose Polygon features have type Building (other features are skipped and counted in `skipped`); needs "id" (string) and
// number_of_stories (a whole number from 1 to 1000) in each building; name and detailed_model_filename are optional.
bool GeoJsonToDistrict(const std::string& text, const DrawingGis& gis, std::vector<DistrictBuilding>& out, int* skipped = nullptr, std::string* error = nullptr);

}  // namespace dino8::kernel
