#include "dino8/kernel/ifc_writer.h"

#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include <sstream>

namespace dino8::kernel {

namespace {
// STEP real text of `v` with the given significant digits (0 = the fewest that read back as exactly the same double).
std::string StepReal(double v, int digits) {
  if (!std::isfinite(v)) v = 0;
  if (v == 0) return "0.";  // also folds -0
  char b[64];
  if (digits > 0) {
    std::snprintf(b, sizeof b, "%.*g", digits, v);
  } else {
    for (int p = 1; p <= 17; ++p) {
      std::snprintf(b, sizeof b, "%.*g", p, v);
      if (std::strtod(b, nullptr) == v) break;
    }
  }
  std::string s = b;
  const size_t e = s.find('e');
  std::string mant = e == std::string::npos ? s : s.substr(0, e);
  std::string exp = e == std::string::npos ? "" : s.substr(e + 1);
  if (mant.find('.') == std::string::npos) mant += ".";
  if (exp.empty()) return mant;
  // "1e-05" -> "1.E-05"; a leading '+' is dropped, as STEP exponents are "E+05" or "E-05" with an explicit sign allowed.
  return mant + "E" + exp;
}
}  // namespace

std::string IfcReal(double v) { return StepReal(v, 12); }

std::string IfcString(const std::string& s) {
  std::string out = "'";
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) {
      if (c == '\'') out += "''";
      else if (c == '\\') out += "\\\\";
      else if (c >= 0x20 && c != 0x7f) out += static_cast<char>(c);
      else out += '?';
      ++i;
      continue;
    }
    uint32_t cp = 0;
    int len = 0;
    if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; len = 2; }
    else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; len = 3; }
    else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; len = 4; }
    else { out += '?'; ++i; continue; }
    if (i + len > s.size()) { out += '?'; break; }
    bool ok = true;
    for (int k = 1; k < len; ++k) {
      const unsigned char cc = static_cast<unsigned char>(s[i + k]);
      if ((cc & 0xC0) != 0x80) { ok = false; break; }
      cp = (cp << 6) | (cc & 0x3F);
    }
    i += len;
    if (!ok || cp > 0xFFFF) { out += '?'; continue; }
    char b[16];
    std::snprintf(b, sizeof b, "\\X2\\%04X\\X0\\", static_cast<unsigned>(cp));
    out += b;
  }
  return out + "'";
}

std::string IfcGuid(const std::string& seed) {
  // Two 64-bit FNV-1a style streams with different offsets, finished with a splitmix64 round, give 128 deterministic bits.
  uint64_t h1 = 0xcbf29ce484222325ULL, h2 = 0x84222325cbf29ce4ULL;
  for (unsigned char c : seed) {
    h1 = (h1 ^ c) * 0x100000001b3ULL;
    h2 = (h2 ^ (c + 0x9eu)) * 0x100000001b3ULL;
  }
  auto mix = [](uint64_t z) {
    z += 0x9e3779b97f4a7c15ULL;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
  };
  const uint64_t hi = mix(h1), lo = mix(h2 ^ hi);
  static const char* kAlpha = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$";
  // 128 bits = 2 + 21 * 6: the first character carries the top two bits.
  std::string out(22, '0');
  out[0] = kAlpha[(hi >> 62) & 0x3];
  for (int k = 1; k < 22; ++k) {
    const int shift = 128 - 2 - 6 * k;  // bit position of the lowest bit of this 6-bit group within the 128-bit value
    uint64_t v;
    if (shift >= 64) v = (hi >> (shift - 64)) & 0x3F;
    else if (shift + 6 <= 64) v = (lo >> shift) & 0x3F;
    else v = ((lo >> shift) | (hi << (64 - shift))) & 0x3F;
    out[k] = kAlpha[v];
  }
  return out;
}

const char* IfcGuidParameterName() { return "IfcGUID"; }

bool IfcGuidIsValid(const std::string& g) {
  if (g.size() != 22) return false;
  static const char* kAlpha = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$";
  for (char c : g)
    if (c == '\0' || std::strchr(kAlpha, c) == nullptr) return false;
  return g[0] >= '0' && g[0] <= '3';
}

std::array<int, 4> IfcCompoundAngle(double degrees) {
  std::array<int, 4> r = {0, 0, 0, 0};
  if (!std::isfinite(degrees)) return r;
  const bool neg = degrees < 0;
  // Whole millionths of a second: 3600 s per degree, 1e6 millionths per second.
  const long long total = std::llround(std::fabs(degrees) * 3.6e9);
  long long rest = total;
  const long long mu = rest % 1000000;
  rest /= 1000000;
  const long long sec = rest % 60;
  rest /= 60;
  const long long min = rest % 60;
  const long long deg = rest / 60;
  const long long sgn = neg ? -1 : 1;
  r = {static_cast<int>(sgn * deg), static_cast<int>(sgn * min), static_cast<int>(sgn * sec), static_cast<int>(sgn * mu)};
  return r;
}

IfcGeoreference IfcGeoreferenceFromSurveyPoint(double sx, double sy, double sz, double east, double north, double height, double rotation_deg,
                                               double scale) {
  constexpr double kPi = 3.14159265358979323846;
  IfcGeoreference g;
  g.enabled = true;
  const double rad = rotation_deg * kPi / 180.0;
  g.x_axis_abscissa = std::cos(rad);
  g.x_axis_ordinate = std::sin(rad);
  g.scale = scale;
  g.eastings = east - scale * (g.x_axis_abscissa * sx - g.x_axis_ordinate * sy);
  g.northings = north - scale * (g.x_axis_ordinate * sx + g.x_axis_abscissa * sy);
  g.orthogonal_height = height - scale * sz;
  return g;
}

std::vector<IfcQuantity> IfcBaseQuantities(const IfcElementSpec& e) {
  using K = IfcQuantityKind;
  const double a = e.x_dim * e.y_dim;
  switch (e.kind) {
    case IfcElementKind::Wall:
      return {{K::Length, "Length", e.x_dim}, {K::Length, "Width", e.y_dim}, {K::Length, "Height", e.depth}, {K::Area, "GrossFootprintArea", a},
              {K::Area, "GrossSideArea", e.x_dim * e.depth}, {K::Volume, "GrossVolume", a * e.depth}};
    case IfcElementKind::Slab:
      return {{K::Length, "Depth", e.depth}, {K::Length, "Perimeter", 2.0 * (e.x_dim + e.y_dim)}, {K::Area, "GrossArea", a}, {K::Volume, "GrossVolume", a * e.depth}};
    case IfcElementKind::Column:
    case IfcElementKind::Beam:
      return {{K::Length, "Length", e.depth}, {K::Area, "CrossSectionArea", a}, {K::Volume, "GrossVolume", a * e.depth}};
  }
  return {};
}

namespace {

struct Vec {
  double x, y, z;
};
Vec Norm(Vec v, Vec fallback) {
  const double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
  return l > 1e-12 ? Vec{v.x / l, v.y / l, v.z / l} : fallback;
}
double Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// v minus its component along the unit vector z.
Vec Orthogonal(Vec v, Vec z) {
  const double d = Dot(v, z);
  return {v.x - d * z.x, v.y - d * z.y, v.z - d * z.z};
}

const char* QtoName(IfcElementKind k) {
  switch (k) {
    case IfcElementKind::Wall: return "Qto_WallBaseQuantities";
    case IfcElementKind::Slab: return "Qto_SlabBaseQuantities";
    case IfcElementKind::Column: return "Qto_ColumnBaseQuantities";
    case IfcElementKind::Beam: return "Qto_BeamBaseQuantities";
  }
  return "Qto_BaseQuantities";
}
const char* EntityName(IfcElementKind k) {
  switch (k) {
    case IfcElementKind::Wall: return "IFCWALL";
    case IfcElementKind::Slab: return "IFCSLAB";
    case IfcElementKind::Column: return "IFCCOLUMN";
    case IfcElementKind::Beam: return "IFCBEAM";
  }
  return "IFCBUILDINGELEMENTPROXY";
}
const char* PredefinedType(IfcElementKind k) {
  switch (k) {
    case IfcElementKind::Wall: return ".STANDARD.";
    case IfcElementKind::Slab: return ".FLOOR.";
    case IfcElementKind::Column: return ".COLUMN.";
    case IfcElementKind::Beam: return ".BEAM.";
  }
  return "$";
}

class Out {
 public:
  // Appends one entity and returns its id.
  int Add(const std::string& body) {
    const int id = ++n_;
    text_ << "#" << id << "=" << body << ";\n";
    return id;
  }
  std::string Text() const { return text_.str(); }

 private:
  int n_ = 0;
  std::ostringstream text_;
};

std::string Ref(int id) { return "#" + std::to_string(id); }
std::string RefList(const std::vector<int>& ids) {
  std::string s = "(";
  for (size_t i = 0; i < ids.size(); ++i) s += (i ? "," : "") + Ref(ids[i]);
  return s + ")";
}
std::string Pt(double x, double y, double z) { return "IFCCARTESIANPOINT((" + IfcReal(x) + "," + IfcReal(y) + "," + IfcReal(z) + "))"; }
std::string Dir(double x, double y, double z) { return "IFCDIRECTION((" + IfcReal(x) + "," + IfcReal(y) + "," + IfcReal(z) + "))"; }

}  // namespace

namespace {

struct OverrideClass {
  const char* upper;  // STEP entity name
  bool in_2x3;
  bool tail_2x3;  // IFC2x3 entity has one optional trailing attribute (PredefinedType / CompositionType)
};
const OverrideClass kOverrideClasses[] = {
    {"IFCWALL", true, false},   {"IFCSLAB", true, true},   {"IFCCOLUMN", true, false},
    {"IFCBEAM", true, false},   {"IFCCOVERING", true, true}, {"IFCMEMBER", true, false},
    {"IFCPLATE", true, false},  {"IFCBUILDINGELEMENTPROXY", true, true}, {"IFCFOOTING", false, false},
};

std::string UpperAscii(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}
const OverrideClass* FindOverride(const std::string& name, IfcSchema schema) {
  const std::string u = UpperAscii(name);
  for (const OverrideClass& c : kOverrideClasses)
    if (u == c.upper && (schema == IfcSchema::Ifc4 || c.in_2x3)) return &c;
  return nullptr;
}

std::string Clamp01Real(double v) {
  if (!(v > 0)) v = 0;  // also NaN
  if (v > 1) v = 1;
  return IfcReal(v);
}

}  // namespace

bool IfcClassOverrideSupported(const std::string& name, IfcSchema schema) { return FindOverride(name, schema) != nullptr; }

namespace {
struct PredefinedTypeTable {
  const char* cls;
  bool ifc4;
  const char* items;  // space separated, upper case
};
const PredefinedTypeTable kPredefinedTypes[] = {
    {"IFCWALL", true, "MOVABLE PARAPET PARTITIONING PLUMBINGWALL SHEAR SOLIDWALL STANDARD POLYGONAL ELEMENTEDWALL NOTDEFINED"},
    {"IFCSLAB", true, "FLOOR ROOF LANDING BASESLAB NOTDEFINED"},
    {"IFCCOLUMN", true, "COLUMN PILASTER NOTDEFINED"},
    {"IFCBEAM", true, "BEAM JOIST HOLLOWCORE LINTEL SPANDREL T_BEAM NOTDEFINED"},
    {"IFCCOVERING", true, "CEILING FLOORING CLADDING ROOFING MOLDING SKIRTINGBOARD INSULATION MEMBRANE SLEEVING WRAPPING NOTDEFINED"},
    {"IFCMEMBER", true, "BRACE CHORD COLLAR MEMBER MULLION PLATE POST PURLIN RAFTER STRINGER STRUT STUD NOTDEFINED"},
    {"IFCPLATE", true, "CURTAIN_PANEL SHEET NOTDEFINED"},
    {"IFCSLAB", false, "FLOOR ROOF LANDING BASESLAB NOTDEFINED"},
};
}  // namespace

bool IfcPredefinedTypeSupported(const std::string& ifc_class, const std::string& value, IfcSchema schema) {
  const std::string c = UpperAscii(ifc_class), v = UpperAscii(value);
  if (v.empty()) return false;
  for (const PredefinedTypeTable& t : kPredefinedTypes) {
    if (c != t.cls) continue;
    if (schema == IfcSchema::Ifc4 && !t.ifc4) continue;
    if (schema == IfcSchema::Ifc2x3 && t.ifc4) continue;
    const std::string items = std::string(" ") + t.items + " ";
    if (items.find(" " + v + " ") != std::string::npos) return true;
  }
  return false;
}

std::vector<IfcStoreySpec> IfcSplitAtStoreys(const std::vector<IfcStoreySpec>& in) {
  constexpr double kTol = 1e-6;
  std::vector<IfcStoreySpec> out = in;
  for (IfcStoreySpec& s : out) s.elements.clear();
  if (in.empty()) return out;
  // Storey indices ordered by elevation (stable for equal elevations).
  std::vector<size_t> order(in.size());
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return in[a].elevation < in[b].elevation; });
  // The storey that owns height z: the highest elevation at or below z (within tol), else the lowest storey.
  auto owner = [&](double z) {
    size_t best = order[0];
    for (size_t k : order)
      if (in[k].elevation <= z + kTol) best = k;
    return best;
  };
  for (size_t si = 0; si < in.size(); ++si) {
    for (const IfcElementSpec& e : in[si].elements) {
      const bool vertical = (e.kind == IfcElementKind::Wall || e.kind == IfcElementKind::Column) && std::fabs(e.axis_z.x) < 1e-9 &&
                            std::fabs(e.axis_z.y) < 1e-9 && e.axis_z.z > 0;
      std::vector<double> cuts;
      if (vertical) {
        const double z0 = e.origin.z, z1 = e.origin.z + e.depth;
        for (size_t k : order) {
          const double el = in[k].elevation;
          if (el > z0 + kTol && el < z1 - kTol && (cuts.empty() || el > cuts.back() + kTol)) cuts.push_back(el);
        }
      }
      if (cuts.empty()) {
        out[si].elements.push_back(e);
        continue;
      }
      std::vector<double> bounds;
      bounds.push_back(e.origin.z);
      bounds.insert(bounds.end(), cuts.begin(), cuts.end());
      bounds.push_back(e.origin.z + e.depth);
      const size_t n = bounds.size() - 1;
      for (size_t k = 0; k < n; ++k) {
        IfcElementSpec piece = e;
        piece.origin.z = bounds[k];
        piece.depth = bounds[k + 1] - bounds[k];
        piece.name = e.name + " [" + std::to_string(k + 1) + "/" + std::to_string(n) + "]";
        out[owner(bounds[k])].elements.push_back(piece);
      }
    }
  }
  return out;
}

const std::vector<IfcExportPreset>& IfcExportPresets() {
  static const std::vector<IfcExportPreset> v = {
      {"ifc2x3-coordination-v2", "IFC2x3 Coordination View 2.0", IfcSchema::Ifc2x3, "CoordinationView_V2.0"},
      {"ifc4-reference-view", "IFC4 Reference View", IfcSchema::Ifc4, "ReferenceView_V1.2"},
      {"ifc4-design-transfer", "IFC4 Design Transfer View", IfcSchema::Ifc4, "DesignTransferView_V1.0"},
  };
  return v;
}

bool IfcApplyExportPreset(IfcModelSpec& model, const std::string& key) {
  for (const IfcExportPreset& p : IfcExportPresets()) {
    if (p.key != key) continue;
    model.schema = p.schema;
    model.view_definition = p.view_definition;
    return true;
  }
  return false;
}

namespace {

std::string TrimWs(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}
bool ParseBool(const std::string& v, bool& out) {
  if (v == "true") out = true;
  else if (v == "false") out = false;
  else return false;
  return true;
}
std::vector<std::string> SplitLinesLoose(const std::string& text) {
  std::vector<std::string> lines;
  std::string cur;
  for (char c : text) {
    if (c == '\n') {
      lines.push_back(cur);
      cur.clear();
    } else if (c != '\r') {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) lines.push_back(cur);
  return lines;
}

}  // namespace

std::string IfcExportSetupToText(const IfcExportSetup& s) {
  std::string t = "ifc-export-setup 1\n";
  t += "name=" + s.name + "\n";
  t += std::string("schema=") + (s.schema == IfcSchema::Ifc2x3 ? "IFC2X3" : "IFC4") + "\n";
  t += "view=" + s.view_definition + "\n";
  t += std::string("visible_only=") + (s.visible_only ? "true" : "false") + "\n";
  t += std::string("split_multistorey=") + (s.split_multistorey ? "true" : "false") + "\n";
  t += std::string("base_quantities=") + (s.base_quantities ? "true" : "false") + "\n";
  t += std::string("property_sets=") + (s.property_sets ? "true" : "false") + "\n";
  return t;
}

bool IfcExportSetupFromText(const std::string& text, IfcExportSetup& setup, std::string* error) {
  auto fail = [&](const std::string& why) {
    if (error) *error = why;
    return false;
  };
  const std::vector<std::string> lines = SplitLinesLoose(text);
  if (lines.empty() || TrimWs(lines[0]) != "ifc-export-setup 1") return fail("line 1: expected 'ifc-export-setup 1'");
  IfcExportSetup out;
  std::vector<std::string> seen;
  for (size_t i = 1; i < lines.size(); ++i) {
    const std::string ln = "line " + std::to_string(i + 1) + ": ";
    const std::string raw = lines[i];
    if (TrimWs(raw).empty() || TrimWs(raw)[0] == '#') continue;
    const size_t eq = raw.find('=');
    if (eq == std::string::npos) return fail(ln + "no '='");
    const std::string key = TrimWs(raw.substr(0, eq));
    const std::string val = key == "name" || key == "view" ? raw.substr(eq + 1) : TrimWs(raw.substr(eq + 1));
    if (std::find(seen.begin(), seen.end(), key) != seen.end()) return fail(ln + "'" + key + "' is given twice");
    seen.push_back(key);
    if (key == "name") {
      if (TrimWs(val).empty()) return fail(ln + "the name is empty");
      out.name = val;
    } else if (key == "schema") {
      if (val == "IFC4") out.schema = IfcSchema::Ifc4;
      else if (val == "IFC2X3") out.schema = IfcSchema::Ifc2x3;
      else return fail(ln + "schema must be IFC4 or IFC2X3");
    } else if (key == "view") {
      out.view_definition = val;
    } else if (key == "visible_only" || key == "split_multistorey" || key == "base_quantities" || key == "property_sets") {
      bool b = false;
      if (!ParseBool(val, b)) return fail(ln + "'" + key + "' must be true or false");
      if (key == "visible_only") out.visible_only = b;
      else if (key == "split_multistorey") out.split_multistorey = b;
      else if (key == "base_quantities") out.base_quantities = b;
      else out.property_sets = b;
    } else {
      return fail(ln + "unknown key '" + key + "'");
    }
  }
  setup = out;
  return true;
}

void IfcApplyExportSetup(IfcModelSpec& m, const IfcExportSetup& s) {
  m.schema = s.schema;
  m.view_definition = s.view_definition;
  m.visible_only = s.visible_only;
  m.split_multistorey = s.split_multistorey;
  m.write_quantities = s.base_quantities;
  m.write_property_sets = s.property_sets;
}

bool ParseIfcPropertyMapping(const std::string& text, std::vector<IfcPropertyMappingSet>& sets, std::string* error) {
  auto fail = [&](size_t line, const std::string& why) {
    if (error) *error = "line " + std::to_string(line) + ": " + why;
    return false;
  };
  std::vector<IfcPropertyMappingSet> out;
  const std::vector<std::string> lines = SplitLinesLoose(text);
  for (size_t i = 0; i < lines.size(); ++i) {
    const std::string t = TrimWs(lines[i]);
    if (t.empty() || t[0] == '#') continue;
    if (t.compare(0, 4, "set ") == 0) {
      if (!out.empty() && out.back().entries.empty()) return fail(i + 1, "the previous set has no property");
      const size_t colon = t.find(':');
      if (colon == std::string::npos) return fail(i + 1, "a set line is 'set <name>: <kinds>'");
      IfcPropertyMappingSet s;
      s.name = TrimWs(t.substr(4, colon - 4));
      if (s.name.empty()) return fail(i + 1, "the set has no name");
      std::string kinds = t.substr(colon + 1);
      std::vector<std::string> parts;
      std::string cur;
      for (char c : kinds + ",") {
        if (c == ',') {
          parts.push_back(TrimWs(cur));
          cur.clear();
        } else {
          cur.push_back(c);
        }
      }
      if (parts.size() == 1 && parts[0] == "*") {
        // every kind
      } else {
        for (const std::string& p : parts) {
          if (p == "wall") s.kinds.push_back(IfcElementKind::Wall);
          else if (p == "slab") s.kinds.push_back(IfcElementKind::Slab);
          else if (p == "column") s.kinds.push_back(IfcElementKind::Column);
          else if (p == "beam") s.kinds.push_back(IfcElementKind::Beam);
          else return fail(i + 1, "unknown kind '" + p + "'");
        }
      }
      out.push_back(s);
      continue;
    }
    if (out.empty()) return fail(i + 1, "a property line before any set");
    const size_t eq = t.find('=');
    if (eq == std::string::npos) return fail(i + 1, "expected '<property> = <type> <parameter>'");
    IfcPropertyMappingEntry e;
    e.name = TrimWs(t.substr(0, eq));
    const std::string rest = TrimWs(t.substr(eq + 1));
    const size_t sp = rest.find_first_of(" \t");
    const std::string type = sp == std::string::npos ? rest : rest.substr(0, sp);
    e.parameter = sp == std::string::npos ? "" : TrimWs(rest.substr(sp + 1));
    if (e.name.empty()) return fail(i + 1, "the property has no name");
    if (type == "label") e.is_real = false;
    else if (type == "real") e.is_real = true;
    else return fail(i + 1, "unknown type '" + type + "' (label or real)");
    if (e.parameter.empty()) return fail(i + 1, "the property names no parameter");
    out.back().entries.push_back(e);
  }
  if (!out.empty() && out.back().entries.empty()) return fail(lines.size(), "the last set has no property");
  sets = out;
  return true;
}

void IfcApplyPropertyMapping(IfcModelSpec& m, const std::vector<IfcPropertyMappingSet>& sets, std::vector<std::string>* report) {
  for (IfcStoreySpec& st : m.storeys) {
    for (IfcElementSpec& e : st.elements) {
      for (const IfcPropertyMappingSet& s : sets) {
        if (!s.kinds.empty() && std::find(s.kinds.begin(), s.kinds.end(), e.kind) == s.kinds.end()) continue;
        IfcPropertySetSpec ps;
        ps.name = s.name;
        for (const IfcPropertyMappingEntry& en : s.entries) {
          const auto it = std::find_if(e.parameters.begin(), e.parameters.end(), [&](const std::pair<std::string, std::string>& p) { return p.first == en.parameter; });
          if (it == e.parameters.end()) continue;
          IfcProperty p;
          p.name = en.name;
          if (en.is_real) {
            char* end = nullptr;
            const double v = std::strtod(it->second.c_str(), &end);
            if (it->second.empty() || end == it->second.c_str() || *end != '\0' || !std::isfinite(v)) {
              if (report) report->push_back("element " + IfcString(e.name) + ": parameter " + IfcString(en.parameter) + " is not a number, property " + IfcString(en.name) + " left out");
              continue;
            }
            p.is_real = true;
            p.real = v;
          } else {
            p.text = it->second;
          }
          ps.properties.push_back(p);
        }
        if (!ps.properties.empty()) e.property_sets.push_back(ps);
      }
    }
  }
}

namespace {
std::string WriteIfcImpl(const IfcModelSpec& m, std::vector<std::string>* report, std::vector<std::string>* generated_guids);
}

std::string WriteIfc4(const IfcModelSpec& m, std::vector<std::string>* report) { return WriteIfcImpl(m, report, nullptr); }

int IfcStoreGuids(IfcModelSpec& model) {
  IfcModelSpec full = model;
  full.visible_only = false;
  full.split_multistorey = false;
  std::vector<std::string> generated;
  WriteIfcImpl(full, nullptr, &generated);
  std::vector<std::string> seen;
  int changed = 0;
  size_t k = 0;
  for (IfcStoreySpec& st : model.storeys)
    for (IfcElementSpec& e : st.elements) {
      const std::string& gen = generated[k++];
      auto it = std::find_if(e.parameters.begin(), e.parameters.end(), [](const std::pair<std::string, std::string>& p) { return p.first == IfcGuidParameterName(); });
      if (it != e.parameters.end() && IfcGuidIsValid(it->second) && std::find(seen.begin(), seen.end(), it->second) == seen.end()) {
        seen.push_back(it->second);
        continue;
      }
      if (it == e.parameters.end()) e.parameters.emplace_back(IfcGuidParameterName(), gen);
      else it->second = gen;
      seen.push_back(gen);
      ++changed;
    }
  return changed;
}

namespace {
std::string WriteIfcImpl(const IfcModelSpec& m, std::vector<std::string>* report, std::vector<std::string>* generated_guids) {
  Out o;
  const bool v23 = m.schema == IfcSchema::Ifc2x3;
  const std::string seed = m.project_name + "|" + m.site_name + "|" + m.building_name;
  auto note = [&](const std::string& line) {
    if (report) report->push_back(line);
  };

  // IFC2x3: every rooted entity needs an IfcOwnerHistory.
  std::string oh = "$";
  if (v23) {
    const int person = o.Add("IFCPERSON($," + IfcString(m.author) + ",$,$,$,$,$,$)");
    const int org = o.Add("IFCORGANIZATION($,'Dino 8',$,$,$)");
    const int pando = o.Add("IFCPERSONANDORGANIZATION(" + Ref(person) + "," + Ref(org) + ",$)");
    const int app = o.Add("IFCAPPLICATION(" + Ref(org) + ",'1.0','Dino 8','Dino8')");
    oh = Ref(o.Add("IFCOWNERHISTORY(" + Ref(pando) + "," + Ref(app) + ",$,.ADDED.,$,$,$,0)"));
  }

  // Context and units.
  const int origin = o.Add(Pt(0, 0, 0));
  const int dz = o.Add(Dir(0, 0, 1));
  const int dx = o.Add(Dir(1, 0, 0));
  const int world = o.Add("IFCAXIS2PLACEMENT3D(" + Ref(origin) + "," + Ref(dz) + "," + Ref(dx) + ")");
  const int ctx = o.Add("IFCGEOMETRICREPRESENTATIONCONTEXT($,'Model',3,1.E-05," + Ref(world) + ",$)");
  const int u_len = o.Add("IFCSIUNIT(*,.LENGTHUNIT.,$,.METRE.)");
  const int u_area = o.Add("IFCSIUNIT(*,.AREAUNIT.,$,.SQUARE_METRE.)");
  const int u_vol = o.Add("IFCSIUNIT(*,.VOLUMEUNIT.,$,.CUBIC_METRE.)");
  const int u_ang = o.Add("IFCSIUNIT(*,.PLANEANGLEUNIT.,$,.RADIAN.)");
  const int units = o.Add("IFCUNITASSIGNMENT(" + RefList({u_len, u_area, u_vol, u_ang}) + ")");
  const int project = o.Add("IFCPROJECT('" + IfcGuid(seed + "|project") + "'," + oh + "," + IfcString(m.project_name) + ",$,$,$,$," + RefList({ctx}) + "," + Ref(units) + ")");

  // Spatial structure: site -> building -> storeys, each placed relative to its parent.
  const int site_pl = o.Add("IFCLOCALPLACEMENT($," + Ref(world) + ")");
  std::string site_pos = "$,$,$";  // RefLatitude, RefLongitude, RefElevation
  const IfcGeoreference& geo = m.georeference;
  if (geo.enabled && geo.has_site_position) {
    if (std::isfinite(geo.latitude_deg) && std::isfinite(geo.longitude_deg) && std::isfinite(geo.elevation) && std::fabs(geo.latitude_deg) <= 90.0 &&
        std::fabs(geo.longitude_deg) <= 180.0) {
      auto angle = [](double deg) {
        const std::array<int, 4> a = IfcCompoundAngle(deg);
        return "(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," + std::to_string(a[2]) + "," + std::to_string(a[3]) + ")";
      };
      site_pos = angle(geo.latitude_deg) + "," + angle(geo.longitude_deg) + "," + StepReal(geo.elevation, 0);
    } else {
      note("site position out of range or not finite (latitude within 90, longitude within 180 degrees), not written");
    }
  }
  const int site = o.Add("IFCSITE('" + IfcGuid(seed + "|site") + "'," + oh + "," + IfcString(m.site_name) + ",$,$," + Ref(site_pl) + ",$,$,.ELEMENT.," + site_pos + ",$,$)");
  if (geo.enabled) {
    if (v23) {
      note("IFC2X3 has no IfcMapConversion and IfcProjectedCRS: the map conversion is not written");
    } else if (geo.crs_name.empty()) {
      note("georeference has no coordinate reference system name: the map conversion is not written");
    } else if (!std::isfinite(geo.eastings) || !std::isfinite(geo.northings) || !std::isfinite(geo.orthogonal_height) || !std::isfinite(geo.x_axis_abscissa) ||
               !std::isfinite(geo.x_axis_ordinate) || !std::isfinite(geo.scale) || !(geo.scale > 0)) {
      note("georeference has a value that is not finite or a scale that is not positive: the map conversion is not written");
    } else {
      auto opt = [](const std::string& t) { return t.empty() ? std::string("$") : IfcString(t); };
      const int crs = o.Add("IFCPROJECTEDCRS(" + IfcString(geo.crs_name) + "," + opt(geo.crs_description) + "," + opt(geo.geodetic_datum) + "," + opt(geo.vertical_datum) + "," +
                            opt(geo.map_projection) + "," + opt(geo.map_zone) + "," + Ref(u_len) + ")");
      o.Add("IFCMAPCONVERSION(" + Ref(ctx) + "," + Ref(crs) + "," + StepReal(geo.eastings, 0) + "," + StepReal(geo.northings, 0) + "," + StepReal(geo.orthogonal_height, 0) + "," +
            StepReal(geo.x_axis_abscissa, 0) + "," + StepReal(geo.x_axis_ordinate, 0) + "," + StepReal(geo.scale, 0) + ")");
    }
  }
  const int bld_pl = o.Add("IFCLOCALPLACEMENT(" + Ref(site_pl) + "," + Ref(world) + ")");
  const int building = o.Add("IFCBUILDING('" + IfcGuid(seed + "|building") + "'," + oh + "," + IfcString(m.building_name) + ",$,$," + Ref(bld_pl) + ",$,$,.ELEMENT.,$,$,$)");
  o.Add("IFCRELAGGREGATES('" + IfcGuid(seed + "|agg-site") + "'," + oh + ",$,$," + Ref(project) + "," + RefList({site}) + ")");
  o.Add("IFCRELAGGREGATES('" + IfcGuid(seed + "|agg-building") + "'," + oh + ",$,$," + Ref(site) + "," + RefList({building}) + ")");

  // Walls and columns that cross storey elevations are cut first.
  std::vector<IfcStoreySpec> storeys_cut;
  if (m.split_multistorey) {
    storeys_cut = IfcSplitAtStoreys(m.storeys);
    size_t before = 0, after = 0;
    for (const IfcStoreySpec& s : m.storeys) before += s.elements.size();
    for (const IfcStoreySpec& s : storeys_cut) after += s.elements.size();
    if (after > before) note(std::to_string(after - before) + " pieces added by cutting elements at storey elevations");
  }
  const std::vector<IfcStoreySpec>& storeys = m.split_multistorey ? storeys_cut : m.storeys;

  std::vector<int> storey_ids;
  int storey_index = 0;
  struct StoreyInfo {
    int id, placement;
    double elevation;
    const IfcStoreySpec* spec;
  };
  std::vector<StoreyInfo> infos;
  for (const IfcStoreySpec& st : storeys) {
    const int sp = o.Add(Pt(0, 0, st.elevation));
    const int ax = o.Add("IFCAXIS2PLACEMENT3D(" + Ref(sp) + "," + Ref(dz) + "," + Ref(dx) + ")");
    const int pl = o.Add("IFCLOCALPLACEMENT(" + Ref(bld_pl) + "," + Ref(ax) + ")");
    const int id = o.Add("IFCBUILDINGSTOREY('" + IfcGuid(seed + "|storey|" + std::to_string(storey_index)) + "'," + oh + "," + IfcString(st.name) + ",$,$," + Ref(pl) + ",$,$,.ELEMENT.," + IfcReal(st.elevation) + ")");
    storey_ids.push_back(id);
    infos.push_back({id, pl, st.elevation, &st});
    ++storey_index;
  }
  if (!storey_ids.empty()) o.Add("IFCRELAGGREGATES('" + IfcGuid(seed + "|agg-storeys") + "'," + oh + ",$,$," + Ref(building) + "," + RefList(storey_ids) + ")");

  // Classification bookkeeping: systems and references in order of first use, with the elements that carry each reference.
  struct RefUse {
    IfcClassRef ref;
    std::vector<int> elements;
  };
  std::vector<std::string> system_order;
  std::vector<RefUse> ref_uses;
  std::map<std::string, int> style_cache;  // colour key -> IfcSurfaceStyle id (shared by elements with the same colour)

  // Elements.
  std::set<std::string> used_guids;
  std::map<std::string, int> material_ids;  // material name -> IfcMaterial id (one per distinct name)
  size_t hidden = 0;
  for (const StoreyInfo& si : infos) {
    std::vector<int> contained;
    int ei = 0;
    for (const IfcElementSpec& e : si.spec->elements) {
      const std::string eseed = seed + "|el|" + std::to_string(si.id) + "|" + std::to_string(ei++);
      if (generated_guids) generated_guids->push_back(IfcGuid(eseed));
      if (m.visible_only && !e.visible) {
        ++hidden;
        continue;
      }
      const Vec z = Norm({e.axis_z.x, e.axis_z.y, e.axis_z.z}, {0, 0, 1});
      // The reference direction is made orthogonal to the axis. When ref_x is (nearly) parallel to the axis a coordinate direction that is
      // not close to the axis stands in for it, and that one is made orthogonal too.
      const Vec none = {0, 0, 0};
      Vec x = Norm(Orthogonal({e.ref_x.x, e.ref_x.y, e.ref_x.z}, z), none);
      if (Dot(x, x) == 0) {
        const Vec stand_in = std::fabs(z.x) < 0.9 ? Vec{1, 0, 0} : Vec{0, 1, 0};
        x = Norm(Orthogonal(stand_in, z), stand_in);
      }

      // Placement relative to the storey (the storey sits at its elevation).
      const int loc = o.Add(Pt(e.origin.x, e.origin.y, e.origin.z - si.elevation));
      const int zd = o.Add(Dir(z.x, z.y, z.z));
      const int xd = o.Add(Dir(x.x, x.y, x.z));
      const int ax = o.Add("IFCAXIS2PLACEMENT3D(" + Ref(loc) + "," + Ref(zd) + "," + Ref(xd) + ")");
      const int pl = o.Add("IFCLOCALPLACEMENT(" + Ref(si.placement) + "," + Ref(ax) + ")");

      // Body: rectangle profile centred on the origin, extruded along local z.
      const int p2 = o.Add("IFCCARTESIANPOINT((0.,0.))");
      const int p2x = o.Add("IFCDIRECTION((1.,0.))");
      const int prof_ax = o.Add("IFCAXIS2PLACEMENT2D(" + Ref(p2) + "," + Ref(p2x) + ")");
      const int prof = o.Add("IFCRECTANGLEPROFILEDEF(.AREA.,$," + Ref(prof_ax) + "," + IfcReal(e.x_dim) + "," + IfcReal(e.y_dim) + ")");
      const int sol_ax = o.Add("IFCAXIS2PLACEMENT3D(" + Ref(origin) + ",$,$)");
      const int sol = o.Add("IFCEXTRUDEDAREASOLID(" + Ref(prof) + "," + Ref(sol_ax) + "," + Ref(dz) + "," + IfcReal(e.depth) + ")");
      const int rep = o.Add("IFCSHAPEREPRESENTATION(" + Ref(ctx) + ",'Body','SweptSolid'," + RefList({sol}) + ")");
      const int shape = o.Add("IFCPRODUCTDEFINITIONSHAPE($,$," + RefList({rep}) + ")");

      // Class: the override when it is supported, else the class of the kind.
      const OverrideClass* ov = nullptr;
      if (!e.ifc_class.empty()) {
        ov = FindOverride(e.ifc_class, m.schema);
        if (!ov) note("element " + IfcString(e.name) + ": class override " + IfcString(e.ifc_class) + " is not supported, written as " + EntityName(e.kind));
      }
      std::string tail;  // the optional last attribute(s) after Tag
      if (ov) tail = v23 ? (ov->tail_2x3 ? ",$" : "") : ",$";
      else if (v23) tail = e.kind == IfcElementKind::Slab ? ",.FLOOR." : "";
      else tail = std::string(",") + PredefinedType(e.kind);
      const std::string cls = ov ? ov->upper : EntityName(e.kind);
      if (!e.predefined_type.empty()) {
        if (IfcPredefinedTypeSupported(cls, e.predefined_type, m.schema)) {
          tail = ",." + UpperAscii(e.predefined_type) + ".";
        } else {
          note("element " + IfcString(e.name) + ": predefined type " + IfcString(e.predefined_type) + " is not defined for " + cls + " in " + (v23 ? "IFC2X3" : "IFC4") +
               ", the default is written");
        }
      }
      // GlobalId: the stored IfcGUID parameter when it is valid and not yet used by an earlier element, else the generated one.
      std::string guid = IfcGuid(eseed);
      for (const auto& prm : e.parameters) {
        if (prm.first != IfcGuidParameterName()) continue;
        if (!IfcGuidIsValid(prm.second)) {
          note("element " + IfcString(e.name) + ": stored IfcGUID " + IfcString(prm.second) + " is not a valid IFC GlobalId, a generated one is written");
        } else if (used_guids.count(prm.second)) {
          note("element " + IfcString(e.name) + ": stored IfcGUID " + IfcString(prm.second) + " is already used by another element, a generated one is written");
        } else {
          guid = prm.second;
        }
        break;
      }
      used_guids.insert(guid);
      const int el = o.Add(cls + "('" + guid + "'," + oh + "," + IfcString(e.name) + ",$,$," + Ref(pl) + "," + Ref(shape) + ",$" + tail + ")");
      contained.push_back(el);

      // Surface colour.
      if (e.has_colour) {
        const std::string key = Clamp01Real(e.colour_r) + "," + Clamp01Real(e.colour_g) + "," + Clamp01Real(e.colour_b) + "," + Clamp01Real(e.transparency);
        auto it = style_cache.find(key);
        if (it == style_cache.end()) {
          const int col = o.Add("IFCCOLOURRGB($," + Clamp01Real(e.colour_r) + "," + Clamp01Real(e.colour_g) + "," + Clamp01Real(e.colour_b) + ")");
          const int rend = o.Add("IFCSURFACESTYLERENDERING(" + Ref(col) + "," + Clamp01Real(e.transparency) + ",$,$,$,$,$,$,.NOTDEFINED.)");
          int ss = o.Add("IFCSURFACESTYLE($,.BOTH.,(" + Ref(rend) + "))");
          if (v23) ss = o.Add("IFCPRESENTATIONSTYLEASSIGNMENT((" + Ref(ss) + "))");
          it = style_cache.emplace(key, ss).first;
        }
        o.Add("IFCSTYLEDITEM(" + Ref(sol) + ",(" + Ref(it->second) + "),$)");
      }

      // Classification references.
      for (const IfcClassRef& cr : e.classifications) {
        if (std::find(system_order.begin(), system_order.end(), cr.system) == system_order.end()) system_order.push_back(cr.system);
        auto u = std::find_if(ref_uses.begin(), ref_uses.end(), [&](const RefUse& r) { return r.ref.system == cr.system && r.ref.identification == cr.identification; });
        if (u == ref_uses.end()) {
          ref_uses.push_back({cr, {el}});
        } else if (std::find(u->elements.begin(), u->elements.end(), el) == u->elements.end()) {
          u->elements.push_back(el);
        }
      }

      // Quantities: the derived base quantities, then the caller's extras, in one IfcElementQuantity.
      if (m.write_quantities) {
        std::vector<IfcQuantity> qs = IfcBaseQuantities(e);
        qs.insert(qs.end(), e.extra_quantities.begin(), e.extra_quantities.end());
        std::vector<int> qids;
        for (const IfcQuantity& q : qs) {
          const char* ent = q.kind == IfcQuantityKind::Length ? "IFCQUANTITYLENGTH" : q.kind == IfcQuantityKind::Area ? "IFCQUANTITYAREA" : "IFCQUANTITYVOLUME";
          qids.push_back(o.Add(std::string(ent) + "(" + IfcString(q.name) + ",$,$," + IfcReal(q.value) + (v23 ? "" : ",$") + ")"));
        }
        const int qset = o.Add("IFCELEMENTQUANTITY('" + IfcGuid(eseed + "|qto") + "'," + oh + "," + IfcString(ov ? "BaseQuantities" : QtoName(e.kind)) + ",$,$," + RefList(qids) + ")");
        o.Add("IFCRELDEFINESBYPROPERTIES('" + IfcGuid(eseed + "|qto-rel") + "'," + oh + ",$,$," + RefList({el}) + "," + Ref(qset) + ")");
      }

      int pi = 0;
      std::vector<IfcPropertySetSpec> psets = e.property_sets;
      if ((e.load_bearing || e.exterior) && m.write_property_sets) {
        if (!e.ifc_class.empty()) {
          note("element " + IfcString(e.name) + ": a class override has no standard common property set, LoadBearing and IsExternal are not written");
        } else {
          const std::string psn = e.kind == IfcElementKind::Wall ? "Pset_WallCommon" : e.kind == IfcElementKind::Slab ? "Pset_SlabCommon" : e.kind == IfcElementKind::Column ? "Pset_ColumnCommon" : "Pset_BeamCommon";
          auto at = std::find_if(psets.begin(), psets.end(), [&](const IfcPropertySetSpec& s) { return s.name == psn; });
          if (at == psets.end()) {
            psets.push_back({psn, {}});
            at = psets.end() - 1;
          }
          auto put = [&](const char* name, bool value) {
            IfcProperty p;
            p.name = name;
            p.is_bool = true;
            p.boolean = value;
            auto old = std::find_if(at->properties.begin(), at->properties.end(), [&](const IfcProperty& q) { return q.name == name; });
            if (old != at->properties.end()) *old = p;
            else at->properties.push_back(p);
          };
          if (e.exterior) put("IsExternal", *e.exterior);
          if (e.load_bearing) put("LoadBearing", *e.load_bearing);
        }
      }
      for (const IfcPropertySetSpec& ps : psets) {
        if (!m.write_property_sets) break;
        std::vector<int> props;
        for (const IfcProperty& p : ps.properties) {
          const std::string val = p.is_bool ? std::string("IFCBOOLEAN(") + (p.boolean ? ".T." : ".F.") + ")" : p.is_real ? "IFCREAL(" + IfcReal(p.real) + ")" : "IFCLABEL(" + IfcString(p.text) + ")";
          props.push_back(o.Add("IFCPROPERTYSINGLEVALUE(" + IfcString(p.name) + ",$," + val + ",$)"));
        }
        const int pset = o.Add("IFCPROPERTYSET('" + IfcGuid(eseed + "|pset|" + std::to_string(pi)) + "'," + oh + "," + IfcString(ps.name) + ",$," + RefList(props) + ")");
        o.Add("IFCRELDEFINESBYPROPERTIES('" + IfcGuid(eseed + "|pset-rel|" + std::to_string(pi)) + "'," + oh + ",$,$," + RefList({el}) + "," + Ref(pset) + ")");
        ++pi;
      }

      // Composite structure: material layer set (wall, slab) or material list.
      auto material = [&](const std::string& name) {
        auto it = material_ids.find(name);
        if (it == material_ids.end()) it = material_ids.emplace(name, o.Add(std::string("IFCMATERIAL(") + IfcString(name) + (v23 ? "" : ",$,$") + ")")).first;
        return it->second;
      };
      if (!e.layers.empty() && !e.material_list) {
        const bool layered_kind = e.kind == IfcElementKind::Wall || e.kind == IfcElementKind::Slab;
        const double thickness = e.kind == IfcElementKind::Wall ? e.y_dim : e.depth;
        double sum = 0;
        bool good = layered_kind;
        for (const auto& l : e.layers) {
          if (!std::isfinite(l.second) || !(l.second > 0) || l.first.empty()) good = false;
          sum += l.second;
        }
        if (!layered_kind) note("element " + IfcString(e.name) + ": layers are written for walls and slabs only, no material is written");
        else if (!good) note("element " + IfcString(e.name) + ": a layer has no name or no positive thickness, no layer is written");
        else if (std::fabs(sum - thickness) > 1e-6) note("element " + IfcString(e.name) + ": layer thicknesses add up to " + IfcReal(sum) + " but the element is " + IfcReal(thickness) + " thick, no layer is written");
        else {
          std::vector<int> lids;
          for (const auto& l : e.layers) lids.push_back(o.Add("IFCMATERIALLAYER(" + Ref(material(l.first)) + "," + IfcReal(l.second) + ",$" + (v23 ? "" : ",$,$,$,$") + ")"));
          const int lset = o.Add("IFCMATERIALLAYERSET(" + RefList(lids) + "," + IfcString(e.name) + (v23 ? "" : ",$") + ")");
          // The wall profile is centred on the reference line (offset minus half the thickness along local y); a slab is stacked down from its top face.
          const bool wall = e.kind == IfcElementKind::Wall;
          const int usage = o.Add(std::string("IFCMATERIALLAYERSETUSAGE(") + Ref(lset) + (wall ? ",.AXIS2." : ",.AXIS3.") + ",.POSITIVE.," + IfcReal(wall ? -0.5 * thickness : 0.0) + (v23 ? "" : ",$") + ")");
          o.Add("IFCRELASSOCIATESMATERIAL('" + IfcGuid(eseed + "|material") + "'," + oh + ",$,$," + RefList({el}) + "," + Ref(usage) + ")");
        }
      } else if (e.material_list) {
        std::vector<std::string> names;
        for (const auto& l : e.layers)
          if (!l.first.empty() && std::find(names.begin(), names.end(), l.first) == names.end()) names.push_back(l.first);
        if (names.empty()) {
          note("element " + IfcString(e.name) + ": material list without a named material, no material is written");
        } else {
          std::vector<int> mids;
          for (const std::string& nm : names) mids.push_back(material(nm));
          const int list = o.Add("IFCMATERIALLIST(" + RefList(mids) + ")");
          o.Add("IFCRELASSOCIATESMATERIAL('" + IfcGuid(eseed + "|material") + "'," + oh + ",$,$," + RefList({el}) + "," + Ref(list) + ")");
        }
      }
    }
    if (!contained.empty()) o.Add("IFCRELCONTAINEDINSPATIALSTRUCTURE('" + IfcGuid(seed + "|contained|" + std::to_string(si.id)) + "'," + oh + ",$,$," + RefList(contained) + "," + Ref(si.id) + ")");
  }
  if (hidden > 0) note(std::to_string(hidden) + " hidden elements left out");

  // Classification systems, references and the relations that associate them with their elements.
  std::map<std::string, int> system_ids;
  for (const std::string& name : system_order) {
    std::string source, edition;
    for (const IfcClassificationSpec& c : m.classifications)
      if (c.name == name) {
        source = c.source;
        edition = c.edition;
        break;
      }
    const std::string src = source.empty() ? (v23 ? "''" : "$") : IfcString(source);
    const std::string ed = edition.empty() ? (v23 ? "''" : "$") : IfcString(edition);
    system_ids[name] = o.Add(std::string("IFCCLASSIFICATION(") + src + "," + ed + ",$," + IfcString(name) + (v23 ? "" : ",$,$,$") + ")");
  }
  int ri = 0;
  for (const RefUse& u : ref_uses) {
    const std::string nm = u.ref.name.empty() ? "$" : IfcString(u.ref.name);
    const int cref = o.Add("IFCCLASSIFICATIONREFERENCE($," + IfcString(u.ref.identification) + "," + nm + "," + Ref(system_ids[u.ref.system]) + (v23 ? "" : ",$,$") + ")");
    o.Add("IFCRELASSOCIATESCLASSIFICATION('" + IfcGuid(seed + "|classification|" + std::to_string(ri++)) + "'," + oh + ",$,$," + RefList(u.elements) + "," + Ref(cref) + ")");
  }

  std::string vd = m.view_definition.empty() ? (v23 ? "CoordinationView_V2.0" : "CoordinationView") : m.view_definition;
  std::string head;
  head += "ISO-10303-21;\nHEADER;\n";
  head += "FILE_DESCRIPTION(('ViewDefinition [" + vd + "]'),'2;1');\n";
  head += "FILE_NAME(" + IfcString(m.file_name) + "," + IfcString(m.timestamp) + ",(" + IfcString(m.author) + "),(''),'Dino 8','Dino 8','');\n";
  head += std::string("FILE_SCHEMA(('") + (v23 ? "IFC2X3" : "IFC4") + "'));\nENDSEC;\nDATA;\n";
  return head + o.Text() + "ENDSEC;\nEND-ISO-10303-21;\n";
}
}  // namespace

}  // namespace dino8::kernel
