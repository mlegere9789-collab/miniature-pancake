// SQ26 bim: OpenStreetMap XML to building massing (D8-GH-ELK-7504, with extra::Sq26OsmFootprintMassing); include/dino8/kernel/sq26_bim_osm.h, src/sq26_bim_osm.cpp.
// Oracles: the OSM XML element grammar (node, way, relation, nd, member, tag); the equirectangular projection x = R dlon cos(lat0) pi/180, y = R dlat pi/180 with
// R = 6371008.8 m, worked by hand (and with a separate python line): at lat0 = 60 degrees 0.0001 degree of longitude is 5.559754011676647 m and 0.0001 degree of
// latitude 11.119508023353292 m. Footprints are lat/lon rectangles in units of 0.0001 degree, so every area is (width x 5.559754..) x (height x 11.119508..):
//   way 100 4 x 2 units = 494.5738347 m2 at height 12 -> 5934.886017 m3; way 101 triangle 4 x 3 (area 0.5 x 4 x 3 units) = 370.9303760 m2 with building:levels 3 at 3 m (9 m) -> 3338.373384;
//   relation 200: outer 6 x 4 = 1483.721504, inner 2 x 2 = 247.286917, net 1236.434587 at "20 m" -> 24728.69174; relation 201: outer 4 x 4 minus inner 2 x 2 = 741.8607521 and
//   outer 6 x 6 minus inner 1 x 1 = 2163.760527, both at 2.5 levels of 3 m = 7.5 m -> 5563.955641 and 16228.20395; relation 205: triangle 6 x 6 = 1112.791 minus a triangle 2 x 2 = 989.1477 at 10 m.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/sq26_bim_osm.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Rel(double a, double b, double rel = 1e-8) { return std::fabs(a - b) <= rel * std::fabs(b); }
std::string N(int id, int a, int b) {  // node at 60 + a e-4 degrees north and 10 + b e-4 east
  char buf[200];
  std::snprintf(buf, sizeof buf, "<node id=\"%d\" lat=\"%.4f\" lon=\"%.4f\" version=\"1\"/>\n", id, 60.0 + a * 1e-4, 10.0 + b * 1e-4);
  return buf;
}
std::string W(int id, const std::vector<int>& refs, const std::string& tags) {
  std::string s = "<way id=\"" + std::to_string(id) + "\">";
  for (int r : refs) s += "<nd ref=\"" + std::to_string(r) + "\"/>";
  return s + tags + "</way>\n";
}
std::string T(const char* k, const char* v) { return std::string("<tag k=\"") + k + "\" v=\"" + v + "\"/>"; }
std::string Wrap(const std::string& body) { return "<?xml version='1.0' encoding='UTF-8'?>\n<osm version=\"0.6\"><bounds minlat=\"60\" minlon=\"10\" maxlat=\"60.01\" maxlon=\"10.01\"/>\n" + body + "</osm>\n"; }

std::string Corpus() {
  std::string x;
  // way 100: 4 x 2 units rectangle, height 12; way 101: right triangle 4 x 3, levels 3; way 102: open building way; way 103: building=no; way 104: a road
  x += N(1, 0, 0) + N(2, 0, 4) + N(3, 2, 4) + N(4, 2, 0);
  x += N(5, 10, 0) + N(6, 10, 4) + N(7, 13, 0);
  x += N(8, 20, 0) + N(9, 20, 4) + N(10, 24, 4);
  // relation 200: outer 110 = 6 x 4 at (0..4, 20..26), inner 111 = 2 x 2 inside, inner 112 outside
  x += N(20, 0, 20) + N(21, 0, 26) + N(22, 4, 26) + N(23, 4, 20);
  x += N(24, 1, 21) + N(25, 1, 23) + N(26, 3, 23) + N(27, 3, 21);
  x += N(28, 6, 21) + N(29, 6, 24) + N(30, 7, 24) + N(31, 7, 21);
  // relation 201: outers 120 (4 x 4 at 0..4, 40..44) and 121 (6 x 6 at 0..6, 50..56), inners 123 (in 121) then 122 (in 120) listed in swapped order
  x += N(40, 0, 40) + N(41, 0, 44) + N(42, 4, 44) + N(43, 4, 40);
  x += N(44, 1, 41) + N(45, 1, 43) + N(46, 3, 43) + N(47, 3, 41);
  x += N(50, 0, 50) + N(51, 0, 56) + N(52, 6, 56) + N(53, 6, 50);
  x += N(54, 2, 51) + N(55, 2, 52) + N(56, 3, 52) + N(57, 3, 51);
  // relation 205: a triangular outer 6 x 6 (legs along north and east), an inner triangle 2 x 2 inside and a 3 x 1 triangle outside
  x += N(60, 0, 60) + N(61, 0, 66) + N(62, 6, 60) + N(63, 1, 61) + N(64, 1, 63) + N(65, 3, 61) + N(66, 5, 65) + N(67, 5, 68) + N(68, 6, 65);
  x += W(100, {1, 2, 3, 4, 1}, T("building", "yes") + T("height", "12"));
  x += W(101, {5, 6, 7, 5}, T("building", "apartments") + T("building:levels", "3"));
  x += W(102, {8, 9, 10}, T("building", "yes"));
  x += W(103, {1, 2, 3, 1}, T("building", "no"));
  x += W(104, {1, 2, 3, 4, 1}, T("highway", "service"));
  x += W(110, {20, 21, 22, 23, 20}, T("building", "yes"));
  x += W(111, {24, 25, 26, 27, 24}, "");
  x += W(112, {28, 29, 30, 31, 28}, "");
  x += W(120, {40, 41, 42, 43, 40}, "") + W(121, {50, 51, 52, 53, 50}, "") + W(122, {44, 45, 46, 47, 44}, "") + W(123, {54, 55, 56, 57, 54}, "");
  x += W(130, {60, 61, 62, 60}, "") + W(131, {63, 64, 65, 63}, "") + W(132, {66, 67, 68, 66}, "");
  x += "<relation id=\"200\"><member type=\"way\" ref=\"110\" role=\"outer\"/><member type=\"way\" ref=\"111\" role=\"inner\"/><member type=\"way\" ref=\"112\" role=\"inner\"/>" + T("type", "multipolygon") + T("building", "yes") + T("height", "20 m") + "</relation>\n";
  x += "<relation id=\"201\"><member type=\"way\" ref=\"120\" role=\"outer\"/><member type=\"way\" ref=\"121\" role=\"outer\"/><member type=\"way\" ref=\"123\" role=\"inner\"/><member type=\"way\" ref=\"122\" role=\"inner\"/>" + T("type", "multipolygon") + T("building", "retail") + T("building:levels", "2.5") + "</relation>\n";
  x += "<relation id=\"205\"><member type=\"way\" ref=\"131\" role=\"inner\"/><member type=\"way\" ref=\"130\" role=\"outer\"/><member type=\"way\" ref=\"132\" role=\"inner\"/>" + T("type", "multipolygon") + T("building", "yes") + T("height", "10") + "</relation>\n";
  x += "<relation id=\"202\"><member type=\"way\" ref=\"110\" role=\"outer\"/>" + T("type", "multipolygon") + T("landuse", "forest") + "</relation>\n";
  x += "<relation id=\"203\"><member type=\"way\" ref=\"110\" role=\"outer\"/>" + T("type", "route") + T("building", "yes") + "</relation>\n";
  x += "<relation id=\"204\"><member type=\"way\" ref=\"111\" role=\"inner\"/>" + T("type", "multipolygon") + T("building", "yes") + "</relation>\n";
  return Wrap(x);
}
}  // namespace

D8_EXTRA_TEST(Sq26OsmXmlBuildingsFromWaysAndRelations) {
  const OsmImport r = ImportOsmBuildings(Corpus(), 60.0, 10.0);
  d8test::Check(r.ok && r.buildings.size() == 6 && r.skipped == 2, "osm import: 2 closed ways, a relation with one outer, one with two outers and a triangular one give 6 buildings; 2 are skipped (open way, relation with no outer)");
  if (r.buildings.size() != 6) return;
  const OsmImportedBuilding& a = r.buildings[0];
  const OsmImportedBuilding& t = r.buildings[1];
  d8test::Check(a.id == 100 && !a.from_relation && a.massing.ok && Rel(a.massing.footprint_area, 494.57383472567307) && Rel(a.massing.height, 12.0) && Rel(a.massing.volume, 5934.886016708077) && a.massing.height_source == 1, "osm way 100: 4 x 2 units = 494.5738 m2, height 12 -> 5934.886 m3");
  d8test::Check(t.id == 101 && !t.from_relation && Rel(t.massing.footprint_area, 370.93037604425473) && Rel(t.massing.height, 9.0) && Rel(t.massing.volume, 3338.3733843982927) && t.massing.height_source == 2, "osm way 101: a triangle of 370.93 m2, 3 levels of 3 m -> 9 m, 3338.373 m3");
  const OsmImportedBuilding& m = r.buildings[2];
  d8test::Check(m.id == 200 && m.from_relation && m.massing.ok && Rel(m.massing.footprint_area, 1236.434586814183) && Rel(m.massing.height, 20.0) && Rel(m.massing.volume, 24728.691736283658), "osm relation 200: outer 1483.72 minus the inner courtyard 247.29 = 1236.43 m2 (the inner way outside the outer ring is ignored), 20 m -> 24728.69 m3");
  d8test::Check(r.buildings[3].id == 201 && r.buildings[4].id == 201 && r.buildings[3].from_relation && r.buildings[4].from_relation, "osm relation 201 gives one building per outer ring");
  d8test::Check(Rel(r.buildings[3].massing.footprint_area, 741.8607520885096) && Rel(r.buildings[4].massing.footprint_area, 2163.7605269248197), "osm relation 201: each inner ring goes to the outer ring that contains it (989.15 - 247.29 and 2225.58 - 61.82), whatever the member order");
  d8test::Check(Rel(r.buildings[3].massing.height, 7.5) && Rel(r.buildings[3].massing.volume, 5563.955640663822) && Rel(r.buildings[4].massing.volume, 16228.203951936148), "osm relation 201: 2.5 levels of 3 m = 7.5 m: volumes 5563.956 and 16228.204");
  d8test::Check(r.buildings[5].id == 205 && r.buildings[5].from_relation && Rel(r.buildings[5].massing.footprint_area, 989.1476694513461) && Rel(r.buildings[5].massing.volume, 9891.476694513461), "osm relation 205: a triangular outer ring (18 unit areas of 61.82 m2) with the inner triangle inside it (2) subtracted and the one outside it ignored: 989.1477 m2, 10 m -> 9891.477 m3");
  OsmDefaults lv;
  lv.level_height = 4.0;
  const OsmImport r4 = ImportOsmBuildings(Corpus(), 60.0, 10.0, lv);
  d8test::Check(r4.ok && r4.buildings.size() == 6 && Rel(r4.buildings[1].massing.height, 12.0) && Rel(r4.buildings[0].massing.height, 12.0) && Rel(r4.buildings[3].massing.height, 10.0), "osm: the level height setting reaches the massing (3 levels of 4 m = 12 m, 2.5 levels 10 m), a height tag does not change");
  // another origin: the plane is only shifted, the longitudes are no longer scaled by cos(60 degrees) but all coordinates move together, so areas change with the cos factor
  const OsmImport eq = ImportOsmBuildings(Corpus(), 0.0, 0.0);
  d8test::Check(eq.ok && eq.buildings.size() == 6, "osm: the origin only shifts the plane (6 buildings again)");
}

D8_EXTRA_TEST(Sq26OsmXmlParserAndProjection) {
  const double kx = 5.559754011676647, ky = 11.119508023353292;
  std::pair<double, double> p = OsmToLocal(60.0001, 10.0001, 60.0, 10.0);
  d8test::Check(Rel(p.first, kx, 1e-7) && Rel(p.second, ky, 1e-7), "projection at 60 degrees: 0.0001 degree east is 5.559754 m, north 11.119508 m");
  p = OsmToLocal(59.9999, 9.9999, 60.0, 10.0);
  d8test::Check(Rel(p.first, -kx, 1e-7) && Rel(p.second, -ky, 1e-7), "projection: south and west are negative");
  p = OsmToLocal(0.0001, 0.0001, 0.0, 0.0);
  d8test::Check(Rel(p.first, ky, 1e-9) && Rel(p.second, ky, 1e-9), "projection on the equator: both directions 11.119508 m per 0.0001 degree");
  p = OsmToLocal(60.0, 10.0, 60.0, 10.0);
  d8test::Check(p.first == 0.0 && p.second == 0.0, "projection: the origin is (0, 0)");
  p = OsmToLocal(0.0, 1.0, 0.0, 0.0);
  d8test::Check(Rel(p.first, 111195.08023353292, 1e-9) && p.second == 0.0, "projection: one degree of longitude on the equator is 111195.08 m");

  const OsmData d = ParseOsmXml("<?xml version='1.0'?><!-- a <node id=\"9\"/> comment --><osm><unknown a=\"b\"/>"
                                "<node id = '7'  lat='-90' lon=\"180.0\"><tag k='ignored' v='x'/></node>"
                                "<way id=\"8\"><nd ref=\"7\"/><nd ref='7'/><tag k=\"name\" v=\"Tom &amp; &quot;Jerry&quot; &lt;x&gt; &apos;y&apos;\"/><tag k=\"gt\" v=\"a>b\"/></way>"
                                "<relation id=\"9\"><member type=\"way\" ref=\"8\" role=\"outer\"/><member type=\"node\" ref=\"7\"/><tag k=\"type\" v=\"multipolygon\"/></relation></osm>");
  d8test::Check(d.ok && d.nodes.size() == 1 && d.nodes[0].id == 7 && d.nodes[0].lat == -90.0 && d.nodes[0].lon == 180.0, "xml: a comment, a declaration and an unknown element are skipped; a node at the latitude and longitude limits, single or double quotes, spaces around '='");
  d8test::Check(d.ways.size() == 1 && d.ways[0].id == 8 && d.ways[0].refs.size() == 2 && d.ways[0].refs[1] == 7 && d.ways[0].tags.at("name") == "Tom & \"Jerry\" <x> 'y'" && d.ways[0].tags.at("gt") == "a>b", "xml: a way with refs, entity-decoded tag values, and a '>' inside a quoted value");
  d8test::Check(d.relations.size() == 1 && d.relations[0].id == 9 && d.relations[0].members.size() == 2 && d.relations[0].members[0].type == "way" && d.relations[0].members[0].role == "outer" && d.relations[0].members[0].ref == 8 && d.relations[0].members[1].role.empty() && d.relations[0].tags.at("type") == "multipolygon", "xml: a relation with members (type, ref, role) and tags; the tag of a node is not kept");
  struct BadDoc { const char* xml; const char* error; };
  const BadDoc bad[] = {
      {"<osm><node id=\"1\" lat=\"60\" lon=\"10\"></osm>", "the closing tag </osm> does not match"},
      {"<osm><node id=\"1\" lat=\"60\" lon=\"10\"/>", "the element <osm> is not closed"},
      {"<osm><node id=\"1\" lat=\"60\" lon=\"10\"/></way></osm>", "the closing tag </way> does not match"},
      {"<osm><node id=\"1\" lat=\"60\" lon=\"10\"/", "unterminated tag"},
      {"<osm><!-- never closed <node id=\"1\" lat=\"60\" lon=\"10\"/></osm>", "unterminated comment"},
      {"<?xml version='1.0'<osm></osm>", "unterminated declaration"},
      {"<osm><node id=\"1\" lat=\"60\" lon=\"10/></osm>", "unterminated tag"},
      {"<osm><node id=1 lat=\"60\" lon=\"10\"/></osm>", "attribute id of <node> is not quoted"},
      {"<osm><node id lat=\"60\" lon=\"10\"/></osm>", "attribute id of <node> has no value"},
      {"<osm><node lat=\"60\" lon=\"10\"/></osm>", "a node needs a numeric id, lat and lon"},
      {"<osm><node id=\"1\" lon=\"10\"/></osm>", "a node needs a numeric id, lat and lon"},
      {"<osm><node id=\"1\" lat=\"60\"/></osm>", "a node needs a numeric id, lat and lon"},
      {"<osm><node id=\"1\" lat=\"north\" lon=\"10\"/></osm>", "a node needs a numeric id, lat and lon"},
      {"<osm><node id=\"1\" lat=\"60abc\" lon=\"10\"/></osm>", "a node needs a numeric id, lat and lon"},
      {"<osm><node id=\"1.5\" lat=\"60\" lon=\"10\"/></osm>", "a node needs a numeric id, lat and lon"},
      {"<osm><node id=\"1\" lat=\"90.0001\" lon=\"10\"/></osm>", "node 1 is outside the latitude and longitude range"},
      {"<osm><node id=\"2\" lat=\"-90.1\" lon=\"10\"/></osm>", "node 2 is outside the latitude and longitude range"},
      {"<osm><node id=\"3\" lat=\"60\" lon=\"180.0001\"/></osm>", "node 3 is outside the latitude and longitude range"},
      {"<osm><node id=\"4\" lat=\"60\" lon=\"-181\"/></osm>", "node 4 is outside the latitude and longitude range"},
      {"<osm><way><nd ref=\"1\"/></way></osm>", "a way needs a numeric id"},
      {"<osm><way id=\"1\"><nd ref=\"x\"/></way></osm>", "a nd needs a numeric ref"},
      {"<osm><relation><member type=\"way\" ref=\"1\" role=\"outer\"/></relation></osm>", "a relation needs a numeric id"},
      {"<osm><relation id=\"1\"><member type=\"way\" role=\"outer\"/></relation></osm>", "a member needs a numeric ref"},
      {"<osm><node id=\"1\" lat=\"60\" lon=\"10\" 5/></osm>", "attribute 5/ of <node> has no value"},
      {"<osm></ ></osm>", "a tag without a name"},
  };
  bool all = true;
  std::string first_bad;
  for (const BadDoc& b : bad) {
    const OsmData e = ParseOsmXml(b.xml);
    if (e.ok || e.error != b.error) {
      all = false;
      if (first_bad.empty()) first_bad = std::string(b.xml) + " -> " + e.error;
    }
  }
  d8test::Check(all, first_bad.empty() ? "xml refused: 25 malformed documents are each refused with its own exact message" : first_bad.c_str());
  const OsmData e1 = ParseOsmXml("<osm><node id=\"1\" lat=\"91\" lon=\"10\"/></osm>");
  const OsmData e2 = ParseOsmXml("<osm><way><nd ref=\"1\"/></way></osm>");
  const OsmData e3 = ParseOsmXml("<osm><way id=\"4\"></relation></osm>");
  d8test::Check(e1.error.find("1") != std::string::npos && e1.error != e2.error && e2.error != e3.error && e3.error.find("relation") != std::string::npos, "xml refused: messages name the node id, the missing way id or the mismatched tag");
  d8test::Check(ParseOsmXml("").ok && ParseOsmXml("<osm/>").ok && ParseOsmXml("<osm></osm>").nodes.empty(), "xml: an empty document and an empty osm element are valid and hold nothing");
  // missing references
  const OsmImport m1 = ImportOsmBuildings(Wrap(N(1, 0, 0) + N(2, 0, 4) + N(3, 2, 4) + W(5, {1, 2, 3, 99, 1}, T("building", "yes"))), 60.0, 10.0);
  const OsmImport m2 = ImportOsmBuildings(Wrap(N(1, 0, 0) + N(2, 0, 4) + N(3, 2, 4) + W(5, {1, 2, 3, 1}, "") + "<relation id=\"7\"><member type=\"way\" ref=\"6\" role=\"outer\"/>" + T("type", "multipolygon") + T("building", "yes") + "</relation>"), 60.0, 10.0);
  const OsmImport m3 = ImportOsmBuildings("<osm><node", 60.0, 10.0);
  d8test::Check(!m1.ok && m1.error.find("99") != std::string::npos && !m2.ok && m2.error.find("6") != std::string::npos && !m3.ok && !m3.error.empty() && m1.buildings.empty(), "osm import refused: a way with a missing node, a relation with a missing way, bad XML");
  // a building with no usable footprint is reported, not dropped silently
  const OsmImport f = ImportOsmBuildings(Wrap(N(1, 0, 0) + N(2, 0, 4) + W(5, {1, 2, 1, 1}, T("building", "yes"))), 60.0, 10.0);
  d8test::Check(f.ok && f.buildings.size() == 1 && !f.buildings[0].massing.ok && !f.buildings[0].massing.error.empty(), "osm import: a closed way with fewer than three distinct corners is kept as a building that reports its error");
  const OsmImport short_way = ImportOsmBuildings(Wrap(N(1, 0, 0) + N(2, 0, 4) + W(5, {1, 2, 1}, T("building", "yes"))), 60.0, 10.0);
  d8test::Check(short_way.ok && short_way.buildings.empty() && short_way.skipped == 1, "osm import: a way of three refs is not a closed ring (needs four): skipped");
  const OsmImport empty = ImportOsmBuildings(Wrap(""), 60.0, 10.0);
  d8test::Check(empty.ok && empty.buildings.empty() && empty.skipped == 0, "osm import: no buildings in the file");
  // tags of the relation: min_height and building:min_level reach the massing
  const std::string sq = N(1, 0, 0) + N(2, 0, 4) + N(3, 4, 4) + N(4, 4, 0);
  const OsmImport mh = ImportOsmBuildings(Wrap(sq + W(5, {1, 2, 3, 4, 1}, T("building", "yes") + T("height", "15") + T("min_height", "5"))), 60.0, 10.0);
  const OsmImport ml = ImportOsmBuildings(Wrap(sq + W(5, {1, 2, 3, 4, 1}, T("building", "yes") + T("building:levels", "5") + T("building:min_level", "2"))), 60.0, 10.0);
  d8test::Check(mh.ok && Rel(mh.buildings[0].massing.base, 5.0) && Rel(mh.buildings[0].massing.height, 10.0) && ml.ok && Rel(ml.buildings[0].massing.base, 6.0) && Rel(ml.buildings[0].massing.height, 9.0), "osm import: min_height 5 under height 15 extrudes 10 m; min_level 2 under 5 levels extrudes 9 m from 6 m");
  const OsmImport rel_tags = ImportOsmBuildings(Wrap(sq + W(5, {1, 2, 3, 4, 1}, T("height", "99")) + "<relation id=\"7\"><member type=\"way\" ref=\"5\" role=\"outer\"/>" + T("type", "multipolygon") + T("building", "yes") + T("height", "11") + "</relation>"), 60.0, 10.0);
  d8test::Check(rel_tags.ok && rel_tags.buildings.size() == 1 && Rel(rel_tags.buildings[0].massing.height, 11.0), "osm import: a multipolygon takes its tags from the relation, not from the member way");
  const OsmImport node_member = ImportOsmBuildings(Wrap(sq + W(5, {1, 2, 3, 4, 1}, "") + "<relation id=\"7\"><member type=\"node\" ref=\"5\" role=\"outer\"/><member type=\"way\" ref=\"5\" role=\"label\"/>" + T("type", "multipolygon") + T("building", "yes") + "</relation>"), 60.0, 10.0);
  d8test::Check(node_member.ok && node_member.buildings.empty() && node_member.skipped == 1, "osm import: only way members with role outer or inner count (a node member and a label role do not)");
  // an open inner way before the outer ring is skipped, the outer ring after it still counts
  const OsmImport open_first = ImportOsmBuildings(Wrap(sq + W(5, {1, 2, 3, 4, 1}, "") + W(6, {1, 2, 3}, "") + "<relation id=\"7\"><member type=\"way\" ref=\"6\" role=\"inner\"/><member type=\"way\" ref=\"5\" role=\"outer\"/>" + T("type", "multipolygon") + T("building", "yes") + T("height", "3") + "</relation>"), 60.0, 10.0);
  d8test::Check(open_first.ok && open_first.buildings.size() == 1 && Rel(open_first.buildings[0].massing.footprint_area, 4 * 4 * 61.82172934070913), "osm import: an open member way is ignored and a later closed outer ring still gives the building (16 unit areas)");
  const OsmImport open_outer = ImportOsmBuildings(Wrap(sq + W(5, {1, 2, 3, 4}, "") + "<relation id=\"7\"><member type=\"way\" ref=\"5\" role=\"outer\"/>" + T("type", "multipolygon") + T("building", "yes") + "</relation>"), 60.0, 10.0);
  d8test::Check(open_outer.ok && open_outer.buildings.empty() && open_outer.skipped == 1, "osm import: an open outer way gives no footprint (skipped)");
}
