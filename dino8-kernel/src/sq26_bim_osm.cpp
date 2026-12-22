#include "dino8/kernel/sq26_bim_osm.h"

#include <cctype>
#include <cmath>
#include <sstream>

namespace dino8::kernel {
namespace {
struct Tag {
  std::string name;
  bool closing = false, self_closing = false;
  std::map<std::string, std::string> attrs;
};

std::string Decode(const std::string& s) {
  static const std::pair<const char*, char> kEnt[] = {{"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
  std::string out;
  for (size_t i = 0; i < s.size();) {
    bool done = false;
    if (s[i] == '&') {
      for (const auto& e : kEnt) {
        const std::string name = e.first;
        if (s.compare(i, name.size(), name) == 0) {
          out += e.second;
          i += name.size();
          done = true;
          break;
        }
      }
    }
    if (!done) out += s[i++];
  }
  return out;
}

// Reads the tag text between '<' and '>' (without them).
bool ParseTag(const std::string& body, Tag& t, std::string& err) {
  size_t i = 0;
  const size_t n = body.size();
  if (i < n && body[i] == '/') {
    t.closing = true;
    ++i;
  }
  size_t b = i;
  while (i < n && !std::isspace(static_cast<unsigned char>(body[i])) && body[i] != '/') ++i;
  t.name = body.substr(b, i - b);
  if (t.name.empty()) {
    err = "a tag without a name";
    return false;
  }
  while (i < n) {
    while (i < n && std::isspace(static_cast<unsigned char>(body[i]))) ++i;
    if (i >= n) break;
    if (body[i] == '/') {
      t.self_closing = true;
      ++i;
      continue;
    }
    size_t k = i;
    while (i < n && body[i] != '=' && !std::isspace(static_cast<unsigned char>(body[i]))) ++i;
    const std::string key = body.substr(k, i - k);
    while (i < n && std::isspace(static_cast<unsigned char>(body[i]))) ++i;
    if (i >= n || body[i] != '=') {
      err = "attribute " + key + " of <" + t.name + "> has no value";
      return false;
    }
    ++i;
    while (i < n && std::isspace(static_cast<unsigned char>(body[i]))) ++i;
    if (i >= n || (body[i] != '"' && body[i] != '\'')) {
      err = "attribute " + key + " of <" + t.name + "> is not quoted";
      return false;
    }
    const char q = body[i++];
    const size_t v = i;
    while (i < n && body[i] != q) ++i;
    if (i >= n) {
      err = "unterminated attribute value in <" + t.name + ">";
      return false;
    }
    t.attrs[key] = Decode(body.substr(v, i - v));
    ++i;
  }
  return true;
}

bool Number(const std::map<std::string, std::string>& a, const char* key, double& v) {
  const auto it = a.find(key);
  if (it == a.end() || it->second.empty()) return false;
  std::istringstream in(it->second);
  in.imbue(std::locale::classic());
  in >> v;
  if (in.fail()) return false;
  in >> std::ws;
  return in.eof() && std::isfinite(v);
}
bool Integer(const std::map<std::string, std::string>& a, const char* key, long long& v) {
  double d = 0;
  if (!Number(a, key, d) || d != std::floor(d)) return false;
  v = static_cast<long long>(d);
  return true;
}

// containment of a point in a ring (even-odd rule)
bool Inside(const std::vector<std::pair<double, double>>& ring, const std::pair<double, double>& pt) {
  bool in = false;
  for (size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) {
    const double xi = ring[i].first, yi = ring[i].second, xj = ring[j].first, yj = ring[j].second;
    if ((yi > pt.second) != (yj > pt.second) && pt.first < (xj - xi) * (pt.second - yi) / (yj - yi) + xi) in = !in;
  }
  return in;
}
}  // namespace

OsmData ParseOsmXml(const std::string& xml) {
  OsmData d;
  std::vector<std::string> stack;
  enum { kNone, kNode, kWay, kRelation } cur = kNone;
  size_t i = 0;
  while (i < xml.size()) {
    if (xml[i] != '<') {
      ++i;
      continue;
    }
    if (xml.compare(i, 4, "<!--") == 0) {
      const size_t e = xml.find("-->", i + 4);
      if (e == std::string::npos) {
        d.error = "unterminated comment";
        return d;
      }
      i = e + 3;
      continue;
    }
    if (xml.compare(i, 2, "<?") == 0) {
      const size_t e = xml.find("?>", i + 2);
      if (e == std::string::npos) {
        d.error = "unterminated declaration";
        return d;
      }
      i = e + 2;
      continue;
    }
    // the end of the tag: a '>' outside quotes
    size_t e = i + 1;
    char q = 0;
    while (e < xml.size() && (q || xml[e] != '>')) {
      if (q && xml[e] == q) q = 0;
      else if (!q && (xml[e] == '"' || xml[e] == '\'')) q = xml[e];
      ++e;
    }
    if (e >= xml.size()) {
      d.error = "unterminated tag";
      return d;
    }
    Tag t;
    std::string err;
    if (!ParseTag(xml.substr(i + 1, e - i - 1), t, err)) {
      d.error = err;
      return d;
    }
    i = e + 1;
    if (t.closing) {
      if (stack.empty() || stack.back() != t.name) {
        d.error = "the closing tag </" + t.name + "> does not match";
        return d;
      }
      stack.pop_back();
      if (t.name == "node" || t.name == "way" || t.name == "relation") cur = kNone;
      continue;
    }
    if (!t.self_closing) stack.push_back(t.name);
    if (t.name == "node") {
      OsmNode n;
      if (!Integer(t.attrs, "id", n.id) || !Number(t.attrs, "lat", n.lat) || !Number(t.attrs, "lon", n.lon)) {
        d.error = "a node needs a numeric id, lat and lon";
        return d;
      }
      if (n.lat < -90.0 || n.lat > 90.0 || n.lon < -180.0 || n.lon > 180.0) {
        d.error = "node " + std::to_string(n.id) + " is outside the latitude and longitude range";
        return d;
      }
      d.nodes.push_back(n);
      cur = t.self_closing ? kNone : kNode;
    } else if (t.name == "way") {
      OsmWay w;
      if (!Integer(t.attrs, "id", w.id)) {
        d.error = "a way needs a numeric id";
        return d;
      }
      d.ways.push_back(w);
      cur = t.self_closing ? kNone : kWay;
    } else if (t.name == "relation") {
      OsmRelation r;
      if (!Integer(t.attrs, "id", r.id)) {
        d.error = "a relation needs a numeric id";
        return d;
      }
      d.relations.push_back(r);
      cur = t.self_closing ? kNone : kRelation;
    } else if (t.name == "nd" && cur == kWay) {
      long long ref = 0;
      if (!Integer(t.attrs, "ref", ref)) {
        d.error = "a nd needs a numeric ref";
        return d;
      }
      d.ways.back().refs.push_back(ref);
    } else if (t.name == "member" && cur == kRelation) {
      OsmMember m;
      if (!Integer(t.attrs, "ref", m.ref)) {
        d.error = "a member needs a numeric ref";
        return d;
      }
      m.type = t.attrs.count("type") ? t.attrs["type"] : "";
      m.role = t.attrs.count("role") ? t.attrs["role"] : "";
      d.relations.back().members.push_back(m);
    } else if (t.name == "tag") {
      const std::string k = t.attrs.count("k") ? t.attrs["k"] : "";
      const std::string v = t.attrs.count("v") ? t.attrs["v"] : "";
      if (cur == kWay) d.ways.back().tags[k] = v;
      else if (cur == kRelation) d.relations.back().tags[k] = v;
    }
  }
  if (!stack.empty()) {
    d.error = "the element <" + stack.back() + "> is not closed";
    return d;
  }
  d.ok = true;
  return d;
}

std::pair<double, double> OsmToLocal(double lat, double lon, double lat0, double lon0) {
  const double kR = 6371008.8;
  const double rad = 3.14159265358979323846 / 180.0;
  return {kR * (lon - lon0) * std::cos(lat0 * rad) * rad, kR * (lat - lat0) * rad};
}

OsmImport ImportOsmBuildings(const std::string& xml, double lat0, double lon0, const OsmDefaults& defaults) {
  OsmImport out;
  const OsmData d = ParseOsmXml(xml);
  if (!d.ok) {
    out.error = d.error;
    return out;
  }
  std::map<long long, std::pair<double, double>> pos;
  for (const OsmNode& n : d.nodes) pos[n.id] = OsmToLocal(n.lat, n.lon, lat0, lon0);
  std::map<long long, const OsmWay*> ways;
  for (const OsmWay& w : d.ways) ways[w.id] = &w;
  auto is_building = [](const std::map<std::string, std::string>& tags) {
    const auto it = tags.find("building");
    return it != tags.end() && it->second != "no";
  };
  auto tags_of = [](const std::map<std::string, std::string>& tags) {
    OsmTags t;
    auto get = [&](const char* k) {
      const auto it = tags.find(k);
      return it == tags.end() ? std::string() : it->second;
    };
    t.height = get("height");
    t.min_height = get("min_height");
    t.levels = get("building:levels");
    t.min_level = get("building:min_level");
    return t;
  };
  auto ring_of = [&](const OsmWay& w, std::vector<std::pair<double, double>>& ring, std::string& err) {
    ring.clear();
    for (long long ref : w.refs) {
      const auto it = pos.find(ref);
      if (it == pos.end()) {
        err = "way " + std::to_string(w.id) + " refers to the missing node " + std::to_string(ref);
        return false;
      }
      ring.push_back(it->second);
    }
    return true;
  };
  auto closed = [](const OsmWay& w) { return w.refs.size() >= 4 && w.refs.front() == w.refs.back(); };
  std::map<long long, bool> in_relation;
  for (const OsmRelation& r : d.relations) {
    const auto ty = r.tags.find("type");
    if (ty == r.tags.end() || ty->second != "multipolygon" || !is_building(r.tags)) continue;
    for (const OsmMember& m : r.members) {
      if (m.type == "way" && (m.role == "outer" || m.role == "inner")) in_relation[m.ref] = true;
    }
  }
  for (const OsmWay& w : d.ways) {
    if (!is_building(w.tags) || in_relation.count(w.id)) continue;
    if (!closed(w)) {
      ++out.skipped;
      continue;
    }
    std::vector<std::pair<double, double>> ring;
    if (!ring_of(w, ring, out.error)) return out;
    OsmImportedBuilding b;
    b.id = w.id;
    b.massing = BuildOsmMassing(ring, {}, tags_of(w.tags), defaults);
    out.buildings.push_back(b);
  }
  for (const OsmRelation& r : d.relations) {
    const auto ty = r.tags.find("type");
    if (ty == r.tags.end() || ty->second != "multipolygon" || !is_building(r.tags)) continue;
    std::vector<std::vector<std::pair<double, double>>> outers, inners;
    for (const OsmMember& m : r.members) {
      if (m.type != "way" || (m.role != "outer" && m.role != "inner")) continue;
      const auto it = ways.find(m.ref);
      if (it == ways.end()) {
        out.error = "relation " + std::to_string(r.id) + " refers to the missing way " + std::to_string(m.ref);
        return out;
      }
      std::vector<std::pair<double, double>> ring;
      if (!ring_of(*it->second, ring, out.error)) return out;
      if (!closed(*it->second)) continue;
      (m.role == "outer" ? outers : inners).push_back(ring);
    }
    if (outers.empty()) {
      ++out.skipped;
      continue;
    }
    for (const auto& outer : outers) {
      std::vector<std::vector<std::pair<double, double>>> holes;
      for (const auto& in : inners) {
        if (Inside(outer, in.front())) holes.push_back(in);
      }
      OsmImportedBuilding b;
      b.id = r.id;
      b.from_relation = true;
      b.massing = BuildOsmMassing(outer, holes, tags_of(r.tags), defaults);
      out.buildings.push_back(b);
    }
  }
  out.ok = true;
  return out;
}

}  // namespace dino8::kernel
