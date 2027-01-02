#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/sq26_bim_calc.h"

namespace dino8::kernel {

// SQ26 bim: OpenStreetMap XML to building massing. The reader understands the OSM XML elements node (id, lat, lon), way (id, nd refs) and relation (id,
// members with type, ref and role), each with <tag k= v=/> children; attributes may be quoted with " or ', the entities &amp; &lt; &gt; &quot; &apos; are
// decoded, <?...?> and <!--...--> are skipped. Elements of other names (bounds, osm, ...) are ignored.
struct OsmNode {
  long long id = 0;
  double lat = 0, lon = 0;
};
struct OsmWay {
  long long id = 0;
  std::vector<long long> refs;
  std::map<std::string, std::string> tags;
};
struct OsmMember {
  std::string type;   // node, way or relation
  long long ref = 0;
  std::string role;
};
struct OsmRelation {
  long long id = 0;
  std::vector<OsmMember> members;
  std::map<std::string, std::string> tags;
};
struct OsmData {
  bool ok = false;
  std::string error;
  std::vector<OsmNode> nodes;
  std::vector<OsmWay> ways;
  std::vector<OsmRelation> relations;
};
// Refused (ok false, error names what): text that is not well formed (an unterminated tag or attribute, a closing tag that does not match), a node without
// numeric id, lat or lon, a latitude outside -90..90 or longitude outside -180..180, a way or relation without a numeric id, a nd or member without a numeric ref.
OsmData ParseOsmXml(const std::string& xml);

// Local plane coordinates in metres of a point, east and north of an origin: x = R (lon - lon0) cos(lat0) pi / 180, y = R (lat - lat0) pi / 180 with the
// mean Earth radius R = 6371008.8 m (an equirectangular projection, adequate for the extent of a few kilometres).
std::pair<double, double> OsmToLocal(double lat, double lon, double lat0, double lon0);

struct OsmImportedBuilding {
  long long id = 0;               // the way id, or the relation id of a multipolygon
  bool from_relation = false;
  OsmBuilding massing;            // footprint area, base, height and volume (ok false with the reason when the building could not be built)
};
struct OsmImport {
  bool ok = false;
  std::string error;
  std::vector<OsmImportedBuilding> buildings;   // closed ways in file order, then multipolygon relations in file order
  int skipped = 0;                              // buildings left out for a way that is not closed or a relation without an outer ring (the open ones)
};
// Buildings are closed ways (first and last node equal, at least four refs) with a building tag whose value is not "no", and relations with type=multipolygon
// and a building tag: every member way with role outer is a footprint, every member way with role inner is a courtyard of the outer ring that contains its first
// corner. A way that is a member of such a relation is not a building of its own. Tags: height, min_height, building:levels, building:min_level.
// Refused as a whole (ok false): a way or member that refers to a node that is not in the file, bad XML.
OsmImport ImportOsmBuildings(const std::string& xml, double lat0, double lon0, const OsmDefaults& defaults = OsmDefaults());

}  // namespace dino8::kernel
