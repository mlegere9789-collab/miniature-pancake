#include "dino8/kernel/geo_features.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace dino8::kernel {
namespace {

std::string Shortest(double v) {
  char buf[64];
  const auto r = std::to_chars(buf, buf + sizeof buf, v);
  return std::string(buf, r.ptr);
}

std::string Fixed(double v, int decimals) {
  char buf[64];
  const auto r = std::to_chars(buf, buf + sizeof buf, v, std::chars_format::fixed, decimals);
  std::string t(buf, r.ptr);
  if (t.size() > 1 && t[0] == '-' && t.find_first_not_of("-0.") == std::string::npos) t.erase(0, 1);  // no negative zero
  return t;
}

std::string JsonString(const std::string& s) {
  std::string o = "\"";
  for (unsigned char c : s) {
    switch (c) {
      case '"': o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '\n': o += "\\n"; break;
      case '\r': o += "\\r"; break;
      case '\t': o += "\\t"; break;
      case '\b': o += "\\b"; break;
      case '\f': o += "\\f"; break;
      default:
        if (c < 0x20) {
          char b[8];
          std::snprintf(b, sizeof b, "\\u%04x", c);
          o += b;
        } else {
          o += static_cast<char>(c);
        }
    }
  }
  return o + "\"";
}

std::string XmlEscape(const std::string& s) {
  std::string o;
  for (char c : s) {
    switch (c) {
      case '&': o += "&amp;"; break;
      case '<': o += "&lt;"; break;
      case '>': o += "&gt;"; break;
      case '"': o += "&quot;"; break;
      case '\'': o += "&apos;"; break;
      default: o += c;
    }
  }
  return o;
}

using Pos = std::array<double, 3>;

// A prepared feature: WGS84 positions per part, rings closed and wound.
struct Prepared {
  GeoFeature::Kind kind;
  std::vector<std::vector<Geodetic>> parts;
};

double SignedArea(const std::vector<Pos>& ring) {  // model plane, ring open or closed; positive = counter-clockwise
  double a = 0;
  const size_t n = ring.size();
  for (size_t i = 0; i < n; ++i) {
    const Pos& p = ring[i];
    const Pos& q = ring[(i + 1) % n];
    a += p[0] * q[1] - q[0] * p[1];
  }
  return a / 2;
}

bool Prepare(const GeoFeature& f, size_t index, const DrawingGis& gis, Prepared& out, std::string& error) {
  const std::string where = "feature " + std::to_string(index) + ": ";
  out.kind = f.kind;
  out.parts.clear();
  size_t expect_parts = 1;
  if (f.kind == GeoFeature::Kind::Polygon) expect_parts = f.parts.size();
  if (f.parts.empty() || f.parts.size() != expect_parts) { error = where + "no geometry"; return false; }
  if (f.kind != GeoFeature::Kind::Polygon && f.parts.size() != 1) { error = where + "a point or a line has exactly one part"; return false; }
  if (f.kind == GeoFeature::Kind::Point && f.parts[0].size() != 1) { error = where + "a point has exactly one position"; return false; }
  if (f.kind == GeoFeature::Kind::LineString && f.parts[0].size() < 2) { error = where + "a line needs at least 2 positions"; return false; }
  for (size_t pi = 0; pi < f.parts.size(); ++pi) {
    std::vector<Pos> pts = f.parts[pi];
    if (f.kind == GeoFeature::Kind::Polygon) {
      if (pts.size() >= 2 && pts.front() == pts.back()) pts.pop_back();
      if (pts.size() < 3) { error = where + "a ring needs at least 3 distinct positions"; return false; }
    }
    std::vector<Geodetic> g;
    for (const Pos& p : pts) {
      Geodetic w;
      std::string e;
      if (!ModelToWgs84(gis, p[0], p[1], p[2], w, &e)) { error = where + e; return false; }
      g.push_back(w);
    }
    if (f.kind == GeoFeature::Kind::Polygon) {
      // The placement and the projection keep the sense of turning, so the ring's winding in the model plane is its winding in longitude / latitude.
      const double area = SignedArea(pts);
      if (area == 0) { error = where + "a ring has no area"; return false; }
      const bool want_ccw = (pi == 0);
      if ((area > 0) != want_ccw) std::reverse(g.begin(), g.end());
      g.push_back(g.front());
    }
    out.parts.push_back(std::move(g));
  }
  return true;
}

bool CheckProperties(const GeoFeature& f, size_t index, std::string& error) {
  std::set<std::string> keys;
  for (const GeoProperty& p : f.properties) {
    if (!keys.insert(p.key).second) { error = "feature " + std::to_string(index) + ": the key \"" + p.key + "\" occurs twice"; return false; }
    if (p.value.kind == GeoValue::Kind::Number && !std::isfinite(p.value.number)) { error = "feature " + std::to_string(index) + ": the value of \"" + p.key + "\" is not finite"; return false; }
  }
  return true;
}

std::string JsonPos(const Geodetic& g, bool heights) {
  std::string s = "[" + Fixed(g.lon, 9) + "," + Fixed(g.lat, 9);
  if (heights) s += "," + Fixed(g.height, 3);
  return s + "]";
}

std::string JsonPosList(const std::vector<Geodetic>& v, bool heights) {
  std::string s = "[";
  for (size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + JsonPos(v[i], heights);
  return s + "]";
}

std::string ValueText(const GeoValue& v) {
  switch (v.kind) {
    case GeoValue::Kind::String: return v.text;
    case GeoValue::Kind::Number: return Shortest(v.number);
    default: return v.boolean ? "true" : "false";
  }
}

// ---- JSON reader (RFC 8259) for GeoJSON input ----
struct J {
  enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<J> a;
  std::vector<std::pair<std::string, J>> o;
  const J* Get(const char* k) const {
    for (const auto& kv : o)
      if (kv.first == k) return &kv.second;
    return nullptr;
  }
};

class JReader {
 public:
  explicit JReader(const std::string& s) : s_(s) {}
  bool Parse(J& out) {
    Ws();
    if (!Val(out, 0)) return false;
    Ws();
    return p_ == s_.size();
  }

 private:
  const std::string& s_;
  size_t p_ = 0;
  void Ws() {
    while (p_ < s_.size() && (s_[p_] == ' ' || s_[p_] == '\t' || s_[p_] == '\n' || s_[p_] == '\r')) ++p_;
  }
  bool Lit(const char* w, size_t n) {
    if (s_.compare(p_, n, w) != 0) return false;
    p_ += n;
    return true;
  }
  bool Str(std::string& out) {
    if (p_ >= s_.size() || s_[p_] != '"') return false;
    ++p_;
    while (p_ < s_.size()) {
      const unsigned char c = static_cast<unsigned char>(s_[p_++]);
      if (c == '"') return true;
      if (c < 0x20) return false;
      if (c != '\\') { out += static_cast<char>(c); continue; }
      if (p_ >= s_.size()) return false;
      const char e = s_[p_++];
      switch (e) {
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'u': {
          if (p_ + 4 > s_.size()) return false;
          unsigned cp = 0;
          for (int i = 0; i < 4; ++i) {
            const char h = s_[p_++];
            cp <<= 4;
            if (h >= '0' && h <= '9') cp |= static_cast<unsigned>(h - '0');
            else if (h >= 'a' && h <= 'f') cp |= static_cast<unsigned>(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') cp |= static_cast<unsigned>(h - 'A' + 10);
            else return false;
          }
          if (cp >= 0xD800 && cp < 0xDC00) {  // surrogate pair
            if (p_ + 6 > s_.size() || s_[p_] != '\\' || s_[p_ + 1] != 'u') return false;
            p_ += 2;
            unsigned lo = 0;
            for (int i = 0; i < 4; ++i) {
              const char h = s_[p_++];
              lo <<= 4;
              if (h >= '0' && h <= '9') lo |= static_cast<unsigned>(h - '0');
              else if (h >= 'a' && h <= 'f') lo |= static_cast<unsigned>(h - 'a' + 10);
              else if (h >= 'A' && h <= 'F') lo |= static_cast<unsigned>(h - 'A' + 10);
              else return false;
            }
            if (lo < 0xDC00 || lo > 0xDFFF) return false;
            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
            return false;
          }
          if (cp < 0x80) out += static_cast<char>(cp);
          else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
          else if (cp < 0x10000) { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
          else { out += static_cast<char>(0xF0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
          break;
        }
        default: return false;
      }
    }
    return false;
  }
  bool Val(J& v, int depth) {
    if (depth > 64 || p_ >= s_.size()) return false;
    const char c = s_[p_];
    if (c == '{') {
      v.t = J::Obj;
      ++p_;
      Ws();
      if (p_ < s_.size() && s_[p_] == '}') { ++p_; return true; }
      for (;;) {
        Ws();
        std::string k;
        if (!Str(k)) return false;
        Ws();
        if (p_ >= s_.size() || s_[p_++] != ':') return false;
        Ws();
        J child;
        if (!Val(child, depth + 1)) return false;
        v.o.emplace_back(std::move(k), std::move(child));
        Ws();
        if (p_ >= s_.size()) return false;
        if (s_[p_] == ',') { ++p_; continue; }
        if (s_[p_] == '}') { ++p_; return true; }
        return false;
      }
    }
    if (c == '[') {
      v.t = J::Arr;
      ++p_;
      Ws();
      if (p_ < s_.size() && s_[p_] == ']') { ++p_; return true; }
      for (;;) {
        Ws();
        J child;
        if (!Val(child, depth + 1)) return false;
        v.a.push_back(std::move(child));
        Ws();
        if (p_ >= s_.size()) return false;
        if (s_[p_] == ',') { ++p_; continue; }
        if (s_[p_] == ']') { ++p_; return true; }
        return false;
      }
    }
    if (c == '"') { v.t = J::Str; return Str(v.s); }
    if (c == 't') { v.t = J::Bool; v.b = true; return Lit("true", 4); }
    if (c == 'f') { v.t = J::Bool; v.b = false; return Lit("false", 5); }
    if (c == 'n') { v.t = J::Null; return Lit("null", 4); }
    // number: -? (0|[1-9][0-9]*) (. [0-9]+)? ([eE] [+-]? [0-9]+)?
    const size_t b = p_;
    if (s_[p_] == '-') ++p_;
    if (p_ >= s_.size()) return false;
    if (s_[p_] == '0') ++p_;
    else if (s_[p_] >= '1' && s_[p_] <= '9') { while (p_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[p_]))) ++p_; }
    else return false;
    if (p_ < s_.size() && s_[p_] == '.') {
      ++p_;
      const size_t d = p_;
      while (p_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[p_]))) ++p_;
      if (p_ == d) return false;
    }
    if (p_ < s_.size() && (s_[p_] == 'e' || s_[p_] == 'E')) {
      ++p_;
      if (p_ < s_.size() && (s_[p_] == '+' || s_[p_] == '-')) ++p_;
      const size_t d = p_;
      while (p_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[p_]))) ++p_;
      if (p_ == d) return false;
    }
    v.t = J::Num;
    v.n = std::strtod(s_.substr(b, p_ - b).c_str(), nullptr);
    return std::isfinite(v.n);
  }
};

}  // namespace

bool FeaturesToGeoJson(const std::vector<GeoFeature>& features, const DrawingGis& gis, const GeoJsonOptions& options, std::string& out, std::string* error) {
  std::string text = "{\"type\":\"FeatureCollection\",\"features\":[";
  for (size_t i = 0; i < features.size(); ++i) {
    std::string err;
    Prepared p;
    if (!CheckProperties(features[i], i, err) || !Prepare(features[i], i, gis, p, err)) {
      if (error) *error = err;
      return false;
    }
    if (i) text += ",";
    text += "{\"type\":\"Feature\",\"geometry\":{\"type\":\"";
    switch (p.kind) {
      case GeoFeature::Kind::Point:
        text += "Point\",\"coordinates\":" + JsonPos(p.parts[0][0], options.heights);
        break;
      case GeoFeature::Kind::LineString:
        text += "LineString\",\"coordinates\":" + JsonPosList(p.parts[0], options.heights);
        break;
      default:
        text += "Polygon\",\"coordinates\":[";
        for (size_t r = 0; r < p.parts.size(); ++r) text += (r ? "," : "") + JsonPosList(p.parts[r], options.heights);
        text += "]";
    }
    text += "},\"properties\":{";
    const auto& props = features[i].properties;
    for (size_t k = 0; k < props.size(); ++k) {
      if (k) text += ",";
      text += JsonString(props[k].key) + ":";
      if (props[k].value.kind == GeoValue::Kind::String) text += JsonString(props[k].value.text);
      else text += ValueText(props[k].value);
    }
    text += "}}";
  }
  text += "]}";
  out = std::move(text);
  return true;
}

bool FeaturesToKml(const std::vector<GeoFeature>& features, const DrawingGis& gis, std::string& out, std::string* error) {
  std::string text = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<kml xmlns=\"http://www.opengis.net/kml/2.2\"><Document>";
  auto coords = [](const std::vector<Geodetic>& v) {
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) s += (i ? " " : "") + Fixed(v[i].lon, 9) + "," + Fixed(v[i].lat, 9) + "," + Fixed(v[i].height, 3);
    return s;
  };
  for (size_t i = 0; i < features.size(); ++i) {
    std::string err;
    Prepared p;
    if (!CheckProperties(features[i], i, err) || !Prepare(features[i], i, gis, p, err)) {
      if (error) *error = err;
      return false;
    }
    text += "<Placemark>";
    for (const GeoProperty& g : features[i].properties)
      if (g.key == "name" && g.value.kind == GeoValue::Kind::String) text += "<name>" + XmlEscape(g.value.text) + "</name>";
    if (!features[i].properties.empty()) {
      text += "<ExtendedData>";
      for (const GeoProperty& g : features[i].properties) text += "<Data name=\"" + XmlEscape(g.key) + "\"><value>" + XmlEscape(ValueText(g.value)) + "</value></Data>";
      text += "</ExtendedData>";
    }
    switch (p.kind) {
      case GeoFeature::Kind::Point: text += "<Point><coordinates>" + coords(p.parts[0]) + "</coordinates></Point>"; break;
      case GeoFeature::Kind::LineString: text += "<LineString><coordinates>" + coords(p.parts[0]) + "</coordinates></LineString>"; break;
      default:
        text += "<Polygon>";
        for (size_t r = 0; r < p.parts.size(); ++r) {
          const char* tag = r == 0 ? "outerBoundaryIs" : "innerBoundaryIs";
          text += std::string("<") + tag + "><LinearRing><coordinates>" + coords(p.parts[r]) + "</coordinates></LinearRing></" + tag + ">";
        }
        text += "</Polygon>";
    }
    text += "</Placemark>";
  }
  text += "</Document></kml>\n";
  out = std::move(text);
  return true;
}

bool GeoJsonToFeatures(const std::string& text, const DrawingGis& gis, std::vector<GeoFeature>& out, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  J root;
  if (!JReader(text).Parse(root) || root.t != J::Obj) return fail("the text is not a JSON object");
  std::vector<const J*> feats;
  const J* type = root.Get("type");
  if (!type || type->t != J::Str) return fail("the object has no type");
  if (type->s == "FeatureCollection") {
    const J* fl = root.Get("features");
    if (!fl || fl->t != J::Arr) return fail("the FeatureCollection has no features array");
    for (const J& f : fl->a) feats.push_back(&f);
  } else if (type->s == "Feature") {
    feats.push_back(&root);
  } else {
    return fail("the type \"" + type->s + "\" is not a FeatureCollection or a Feature");
  }
  std::vector<GeoFeature> result;
  for (size_t i = 0; i < feats.size(); ++i) {
    const std::string where = "feature " + std::to_string(i) + ": ";
    const J& f = *feats[i];
    const J* ft = f.t == J::Obj ? f.Get("type") : nullptr;
    if (!ft || ft->t != J::Str || ft->s != "Feature") return fail(where + "not a Feature");
    const J* g = f.Get("geometry");
    if (!g || g->t != J::Obj) return fail(where + "no geometry");
    const J* gt = g->Get("type");
    const J* gc = g->Get("coordinates");
    if (!gt || gt->t != J::Str || !gc || gc->t != J::Arr) return fail(where + "the geometry has no type or coordinates");
    GeoFeature feat;
    auto position = [&](const J& pj, std::array<double, 3>& m) -> bool {
      if (pj.t != J::Arr || pj.a.size() < 2) return fail(where + "a position needs at least two numbers");
      for (size_t k = 0; k < pj.a.size() && k < 3; ++k)
        if (pj.a[k].t != J::Num) return fail(where + "a position holds a value that is not a number");
      Geodetic w;
      w.lon = pj.a[0].n;
      w.lat = pj.a[1].n;
      w.height = pj.a.size() >= 3 ? pj.a[2].n : 0.0;
      if (std::fabs(w.lat) > 90 || std::fabs(w.lon) > 180) return fail(where + "longitude or latitude is out of range");
      std::string e;
      if (!Wgs84ToModel(gis, w, m[0], m[1], m[2], &e)) return fail(where + e);
      return true;
    };
    if (gt->s == "Point") {
      feat.kind = GeoFeature::Kind::Point;
      std::array<double, 3> m;
      if (!position(*gc, m)) return false;
      feat.parts = {{m}};
    } else if (gt->s == "LineString") {
      feat.kind = GeoFeature::Kind::LineString;
      std::vector<std::array<double, 3>> line;
      for (const J& pj : gc->a) {
        std::array<double, 3> m;
        if (!position(pj, m)) return false;
        line.push_back(m);
      }
      if (line.size() < 2) return fail(where + "a line needs at least 2 positions");
      feat.parts = {line};
    } else if (gt->s == "Polygon") {
      feat.kind = GeoFeature::Kind::Polygon;
      if (gc->a.empty()) return fail(where + "a polygon has no ring");
      for (const J& rj : gc->a) {
        if (rj.t != J::Arr) return fail(where + "a ring is not an array");
        std::vector<std::array<double, 3>> ring;
        for (const J& pj : rj.a) {
          std::array<double, 3> m;
          if (!position(pj, m)) return false;
          ring.push_back(m);
        }
        if (ring.size() < 4) return fail(where + "a ring needs at least 4 positions");
        ring.pop_back();
        feat.parts.push_back(ring);
      }
    } else {
      return fail(where + "the geometry type \"" + gt->s + "\" is not supported");
    }
    const J* pr = f.Get("properties");
    if (pr && pr->t == J::Obj) {
      for (const auto& kv : pr->o) {
        const J& v = kv.second;
        if (v.t == J::Null) continue;
        if (v.t == J::Arr || v.t == J::Obj) return fail(where + "the property \"" + kv.first + "\" is not a string, number or boolean");
        GeoProperty gp;
        gp.key = kv.first;
        gp.value = v.t == J::Str ? GeoValue::String(v.s) : (v.t == J::Num ? GeoValue::Number(v.n) : GeoValue::Boolean(v.b));
        feat.properties.push_back(gp);
      }
    }
    result.push_back(std::move(feat));
  }
  out = std::move(result);
  return true;
}

namespace {

double RingArea(const std::vector<std::array<double, 3>>& ring) {  // absolute shoelace area in the model plane
  double a = 0;
  for (size_t i = 0; i < ring.size(); ++i) {
    const auto& p = ring[i];
    const auto& q = ring[(i + 1) % ring.size()];
    a += p[0] * q[1] - q[0] * p[1];
  }
  return std::fabs(a) / 2;
}

const GeoValue* Find(const GeoFeature& f, const char* key) {
  for (const GeoProperty& p : f.properties)
    if (p.key == key) return &p.value;
  return nullptr;
}

}  // namespace

bool DistrictToGeoJson(const std::vector<DistrictBuilding>& buildings, const DrawingGis& gis, std::string& out, std::string* error) {
  std::vector<GeoFeature> feats;
  for (size_t i = 0; i < buildings.size(); ++i) {
    const DistrictBuilding& b = buildings[i];
    if (b.id.empty()) {
      if (error) *error = "building " + std::to_string(i) + " has no id";
      return false;
    }
    if (b.stories < 1) {
      if (error) *error = "building " + std::to_string(i) + " needs at least 1 story";
      return false;
    }
    GeoFeature f;
    f.kind = GeoFeature::Kind::Polygon;
    f.parts = {b.footprint};
    std::vector<std::array<double, 3>> ring = b.footprint;
    if (ring.size() >= 2 && ring.front() == ring.back()) ring.pop_back();
    const double footprint = RingArea(ring) * gis.scale * gis.scale;
    f.properties.push_back({"type", GeoValue::String("Building")});
    f.properties.push_back({"id", GeoValue::String(b.id)});
    f.properties.push_back({"name", GeoValue::String(b.name)});
    f.properties.push_back({"number_of_stories", GeoValue::Number(b.stories)});
    f.properties.push_back({"floor_area", GeoValue::Number(footprint * b.stories)});
    if (!b.detailed_model_filename.empty()) f.properties.push_back({"detailed_model_filename", GeoValue::String(b.detailed_model_filename)});
    feats.push_back(std::move(f));
  }
  std::string err;
  if (!FeaturesToGeoJson(feats, gis, GeoJsonOptions(), out, &err)) {
    if (error) *error = err.empty() ? "export failed" : "building " + err;
    return false;
  }
  return true;
}

bool GeoJsonToDistrict(const std::string& text, const DrawingGis& gis, std::vector<DistrictBuilding>& out, int* skipped, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  std::vector<GeoFeature> feats;
  std::string err;
  if (!GeoJsonToFeatures(text, gis, feats, &err)) return fail(err);
  std::vector<DistrictBuilding> result;
  int skip = 0;
  for (size_t i = 0; i < feats.size(); ++i) {
    const GeoFeature& f = feats[i];
    const GeoValue* type = Find(f, "type");
    if (f.kind != GeoFeature::Kind::Polygon || !type || type->kind != GeoValue::Kind::String || type->text != "Building") {
      ++skip;
      continue;
    }
    const std::string where = "feature " + std::to_string(i) + ": ";
    const GeoValue* id = Find(f, "id");
    const GeoValue* st = Find(f, "number_of_stories");
    if (!id || id->kind != GeoValue::Kind::String || id->text.empty()) return fail(where + "a building needs an id");
    if (!st || st->kind != GeoValue::Kind::Number || st->number < 1 || st->number != std::floor(st->number) || st->number > 1000) return fail(where + "number_of_stories must be a positive whole number");
    DistrictBuilding b;
    b.id = id->text;
    if (const GeoValue* nm = Find(f, "name")) b.name = nm->kind == GeoValue::Kind::String ? nm->text : "";
    b.stories = static_cast<int>(st->number);
    b.footprint = f.parts[0];
    if (const GeoValue* d = Find(f, "detailed_model_filename")) b.detailed_model_filename = d->kind == GeoValue::Kind::String ? d->text : "";
    result.push_back(std::move(b));
  }
  if (skipped) *skipped = skip;
  out = std::move(result);
  return true;
}

}  // namespace dino8::kernel
