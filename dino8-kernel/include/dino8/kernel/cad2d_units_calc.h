#pragma once

// 2D drafting settings and spacing rules (header only, namespace dino8::kernel::cad2d). Public drafting conventions, written from
// the mathematics of the formats and from the published meaning of each variable; nothing here is taken from a vendor binary or help text:
//  * drawing units: LUNITS / LUPREC / AUNITS / AUPREC / ANGBASE / ANGDIR / UNITMODE with their ranges and defaults, saved with the
//    drawing (text round trip), and the length and angle formats they select;
//  * lineweights: the standard 0 to 2.11 mm table, LWDEFAULT, LWDISPLAY, LWUNITS, by-layer / by-block resolution, screen and plot widths;
//  * dimension variables with imperial and metric defaults, dimension styles, per-dimension overrides (DIMOVERRIDE) and the even
//    spacing of dimensions (DIMSPACE);
//  * the session variables FILEDIA, CMDDIA and CMDECHO and which of them are saved.
// Lengths of the architectural and engineering formats are inches, as in the drawing unit of those formats.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::cad2d {

constexpr double kPi = 3.14159265358979323846;

struct P2 {
  double x = 0, y = 0;
};

inline double Dist(P2 a, P2 b) { return std::hypot(a.x - b.x, a.y - b.y); }

// ===========================================================================================================================
// Drawing units.
struct DrawingUnits {
  int lunits = 2;       // 1 scientific, 2 decimal, 3 engineering, 4 architectural, 5 fractional
  int luprec = 4;       // 0 to 8
  int aunits = 0;       // 0 decimal degrees, 1 degrees / minutes / seconds, 2 grads, 3 radians, 4 surveyor's units
  int auprec = 0;       // 0 to 8
  double angbase = 0;   // radians: the direction of angle zero, counter-clockwise from the UCS X axis
  int angdir = 0;       // 0 counter-clockwise, 1 clockwise
  int unitmode = 0;     // 0 report format, 1 input format (feet-inches, fractions and bearings)
};

inline bool SetLunits(DrawingUnits& u, int v) { if (v < 1 || v > 5) return false; u.lunits = v; return true; }
inline bool SetLuprec(DrawingUnits& u, int v) { if (v < 0 || v > 8) return false; u.luprec = v; return true; }
inline bool SetAunits(DrawingUnits& u, int v) { if (v < 0 || v > 4) return false; u.aunits = v; return true; }
inline bool SetAuprec(DrawingUnits& u, int v) { if (v < 0 || v > 8) return false; u.auprec = v; return true; }
inline bool SetAngdir(DrawingUnits& u, int v) { if (v != 0 && v != 1) return false; u.angdir = v; return true; }
inline bool SetUnitmode(DrawingUnits& u, int v) { if (v != 0 && v != 1) return false; u.unitmode = v; return true; }
inline bool SetAngbase(DrawingUnits& u, double radians) { if (!std::isfinite(radians)) return false; u.angbase = radians; return true; }

namespace detail {
inline long long Gcd(long long a, long long b) { while (b) { const long long t = a % b; a = b; b = t; } return a < 0 ? -a : a; }
inline double Pow10(int n) { double r = 1; for (int i = 0; i < n; ++i) r *= 10; return r; }
inline std::string Fmt(const char* f, double v, int prec) { char b[96]; std::snprintf(b, sizeof b, f, prec, v); return b; }
// "n/d" reduced; empty when n == 0.
inline std::string Frac(long long n, long long d) {
  if (n == 0) return "";
  const long long g = Gcd(n, d);
  return std::to_string(n / g) + "/" + std::to_string(d / g);
}
}  // namespace detail

inline std::string FormatLength(double value, const DrawingUnits& u) {
  using namespace detail;
  const int p = u.luprec;
  const bool neg = value < 0;
  const double a = std::fabs(value);
  const std::string sign = neg ? "-" : "";
  const bool input = u.unitmode == 1;
  switch (u.lunits) {
    case 1: return Fmt("%.*E", value, p);
    case 2: {
      std::string s = Fmt("%.*f", value, p);
      if (std::strtod(s.c_str(), nullptr) == 0) s = Fmt("%.*f", 0.0, p);  // never "-0.00"
      return s;
    }
    case 3: {  // feet and decimal inches
      long long feet = static_cast<long long>(std::floor(a / 12.0));
      double inch = a - 12.0 * static_cast<double>(feet);
      const double sc = Pow10(p);
      inch = std::round(inch * sc) / sc;
      if (inch >= 12.0) { ++feet; inch -= 12.0; }
      const std::string in = Fmt("%.*f", inch, p);
      return sign + std::to_string(feet) + "'" + (input ? "" : "-") + in + "\"";
    }
    case 4: {  // feet, inches and a fraction of an inch with denominator 2^precision
      const long long den = 1LL << p;
      const long long n = std::llround(a * static_cast<double>(den));
      const long long whole_in = n / den;
      const long long feet = whole_in / 12, inch = whole_in % 12;
      const std::string fr = Frac(n % den, den);
      std::string s = sign + std::to_string(feet) + "'" + (input ? "" : "-") + std::to_string(inch);
      if (!fr.empty()) s += (input ? "-" : " ") + fr;
      return s + "\"";
    }
    default: {  // 5: units and a fraction with denominator 2^precision
      const long long den = 1LL << p;
      const long long n = std::llround(a * static_cast<double>(den));
      const long long whole = n / den;
      const std::string fr = Frac(n % den, den);
      if (fr.empty()) return sign + std::to_string(whole);
      if (whole == 0) return sign + fr;
      return sign + std::to_string(whole) + (input ? "-" : " ") + fr;
    }
  }
}

namespace detail {
// Degrees / minutes / seconds. The precision picks the finest part shown: 0 whole degrees, 1 and 2 minutes, 3 and 4 seconds, 5 and more seconds with prec - 4 decimals (at most 6).
inline std::string Dms(double deg, int prec) {
  const double a = std::fabs(deg);
  if (prec <= 0) return std::to_string(std::llround(a)) + "d";
  if (prec <= 2) {
    const long long tm = std::llround(a * 60.0);
    return std::to_string(tm / 60) + "d" + std::to_string(tm % 60) + "'";
  }
  const int q = prec <= 4 ? 0 : std::min(prec - 4, 6);
  const long long sc = static_cast<long long>(Pow10(q));
  const long long ts = std::llround(a * 3600.0 * static_cast<double>(sc));
  const long long per_min = 60 * sc, per_deg = 3600 * sc;
  const long long d = ts / per_deg, m = (ts % per_deg) / per_min;
  const double s = static_cast<double>(ts % per_min) / static_cast<double>(sc);
  char b[64];
  std::snprintf(b, sizeof b, "%lldd%lld'%.*f\"", d, m, q, s);
  return b;
}
}  // namespace detail

// The angle (radians, counter-clockwise from the UCS X axis) as displayed with ANGBASE, ANGDIR, AUNITS, AUPREC and UNITMODE.
inline std::string FormatAngle(double radians, const DrawingUnits& u) {
  using namespace detail;
  double d = radians - u.angbase;
  if (u.angdir == 1) d = -d;
  d = std::fmod(d, 2 * kPi);
  if (d < 0) d += 2 * kPi;
  if (d == 0) d = 0.0;  // no negative zero
  const double deg = d * 180.0 / kPi;
  const int p = u.auprec;
  switch (u.aunits) {
    case 0: {
      std::string s = Fmt("%.*f", deg, p);
      if (std::atof(s.c_str()) >= 360.0) s = Fmt("%.*f", 0.0, p);
      return s;
    }
    case 1: {
      std::string s = Dms(deg, p);
      if (s.rfind("360d", 0) == 0) s = Dms(0, p);
      return s;
    }
    case 2: {
      std::string s = Fmt("%.*f", deg * 400.0 / 360.0, p);
      if (std::atof(s.c_str()) >= 400.0) s = Fmt("%.*f", 0.0, p);
      return s + "g";
    }
    case 3: return Fmt("%.*f", d, p) + "r";
    default: {  // surveyor's units: a bearing from north or south toward east or west
      const double eps = 1e-9;
      if (deg < eps || deg > 360.0 - eps) return "E";
      if (std::fabs(deg - 90.0) < eps) return "N";
      if (std::fabs(deg - 180.0) < eps) return "W";
      if (std::fabs(deg - 270.0) < eps) return "S";
      char ns, ew;
      double th;
      if (deg < 90) { ns = 'N'; ew = 'E'; th = 90 - deg; }
      else if (deg < 180) { ns = 'N'; ew = 'W'; th = deg - 90; }
      else if (deg < 270) { ns = 'S'; ew = 'W'; th = 270 - deg; }
      else { ns = 'S'; ew = 'E'; th = deg - 270; }
      const std::string sp = u.unitmode == 1 ? "" : " ";
      return std::string(1, ns) + sp + Dms(th, p) + sp + std::string(1, ew);
    }
  }
}

// The settings are drawing-saved: one "NAME=value" per line, read back by UnitsFromText (which refuses out-of-range values).
inline std::string UnitsToText(const DrawingUnits& u) {
  std::ostringstream o;
  o.precision(17);
  o << "LUNITS=" << u.lunits << "\nLUPREC=" << u.luprec << "\nAUNITS=" << u.aunits << "\nAUPREC=" << u.auprec
    << "\nANGBASE=" << u.angbase << "\nANGDIR=" << u.angdir << "\nUNITMODE=" << u.unitmode << "\n";
  return o.str();
}
inline bool UnitsFromText(const std::string& text, DrawingUnits& out) {
  DrawingUnits u;  // variables missing from the text keep their defaults
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string k = line.substr(0, eq);
    const double v = std::atof(line.c_str() + eq + 1);
    bool ok = true;
    if (k == "LUNITS") ok = SetLunits(u, static_cast<int>(v));
    else if (k == "LUPREC") ok = SetLuprec(u, static_cast<int>(v));
    else if (k == "AUNITS") ok = SetAunits(u, static_cast<int>(v));
    else if (k == "AUPREC") ok = SetAuprec(u, static_cast<int>(v));
    else if (k == "ANGBASE") ok = SetAngbase(u, v);
    else if (k == "ANGDIR") ok = SetAngdir(u, static_cast<int>(v));
    else if (k == "UNITMODE") ok = SetUnitmode(u, static_cast<int>(v));
    if (!ok) return false;
  }
  out = u;
  return true;
}

// ===========================================================================================================================
// Lineweights. Values are hundredths of a millimetre; -1 BYLAYER, -2 BYBLOCK, -3 DEFAULT.
constexpr int kLwByLayer = -1, kLwByBlock = -2, kLwDefault = -3;

inline const std::array<int, 24>& StandardLineweights() {
  static const std::array<int, 24> t = {0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211};
  return t;
}
inline bool IsStandardLineweight(int h) {
  const auto& t = StandardLineweights();
  return std::find(t.begin(), t.end(), h) != t.end();
}
// The standard weight nearest to a request in hundredths of a millimetre (the lower one on an exact tie); out of range values are refused (-100).
inline int NearestStandardLineweight(double hundredths) {
  if (!(hundredths >= 0) || hundredths > 211.0 + 1e-9) return -100;
  int best = 0;
  double bd = 1e300;
  for (int h : StandardLineweights()) {
    const double d = std::fabs(h - hundredths);
    if (d < bd - 1e-12) { bd = d; best = h; }
  }
  return best;
}

struct LineweightSettings {
  int lwdefault = 25;     // hundredths of a millimetre
  bool lwdisplay = false;  // show lineweights in the drawing area
  int lwunits = 1;        // 0 inches, 1 millimetres
};
inline bool SetLwdefault(LineweightSettings& s, int hundredths) {
  if (!IsStandardLineweight(hundredths)) return false;
  s.lwdefault = hundredths;
  return true;
}
inline bool SetLwunits(LineweightSettings& s, int v) { if (v != 0 && v != 1) return false; s.lwunits = v; return true; }

// The weight actually used for an object: its own value, or the layer's (BYLAYER), or the insert's (BYBLOCK), or LWDEFAULT (DEFAULT).
// A layer carrying BYLAYER / BYBLOCK / no value falls back to LWDEFAULT.
inline int ResolveLineweight(int object, int layer, int insert, const LineweightSettings& s) {
  auto concrete = [&](int v, int fallback) { return v >= 0 ? v : fallback; };
  const int layer_w = concrete(layer, s.lwdefault);
  if (object == kLwByLayer) return layer_w;
  if (object == kLwByBlock) return concrete(insert, s.lwdefault);
  if (object == kLwDefault) return s.lwdefault;
  return object;
}
inline std::string FormatLineweight(int hundredths, int lwunits) {
  char b[48];
  if (lwunits == 0) std::snprintf(b, sizeof b, "%.3f\"", hundredths / 100.0 / 25.4);
  else std::snprintf(b, sizeof b, "%.2f mm", hundredths / 100.0);
  return b;
}
// Width in pixels on the screen: LWDISPLAY off shows every line one pixel wide; on, the true width at the screen resolution (at least one pixel).
inline int ScreenLineweightPixels(int hundredths, bool lwdisplay, double dpi) {
  if (!lwdisplay) return 1;
  const int px = static_cast<int>(std::lround(hundredths / 100.0 / 25.4 * dpi));
  return std::max(1, px);
}
// Width on paper in millimetres: exactly the assigned weight (0 prints the thinnest line the device makes).
inline double PlottedLineweightMm(int hundredths) { return hundredths / 100.0; }

// ===========================================================================================================================
// Dimension variables, styles and overrides.
struct DimVarDef {
  const char* name;
  bool integer;
  double imperial, metric;
  double lo, hi;  // accepted range, inclusive
};
inline const std::vector<DimVarDef>& DimVarTable() {
  static const std::vector<DimVarDef> t = {
      {"DIMSCALE", false, 1, 1, 0, 1e9},       {"DIMTXT", false, 0.18, 2.5, 1e-9, 1e9}, {"DIMASZ", false, 0.18, 2.5, 0, 1e9},
      {"DIMEXO", false, 0.0625, 0.625, 0, 1e9}, {"DIMEXE", false, 0.18, 1.25, 0, 1e9},   {"DIMGAP", false, 0.09, 0.625, -1e9, 1e9},
      {"DIMDLI", false, 0.38, 3.75, 0, 1e9},    {"DIMDEC", true, 4, 2, 0, 8},            {"DIMLFAC", false, 1, 1, -1e9, 1e9},
      {"DIMTAD", true, 0, 1, 0, 4},             {"DIMTIH", true, 1, 0, 0, 1},            {"DIMTOH", true, 1, 0, 0, 1},
      {"DIMTOFL", true, 0, 1, 0, 1}};
  return t;
}
// Dimension variables of later work (SQ14 drafting): the scale of tolerance text (DIMTFAC), and fixed length extension lines (DIMFXLON, DIMFXL). They are found by name like the
// others; a style or drawing that does not hold them is read as the usual 1 (tolerance text), off, and a length of 0, so the defaults of the thirteen above are untouched.
inline const std::vector<DimVarDef>& ExtraDimVarTable() {
  static const std::vector<DimVarDef> t = {{"DIMTFAC", false, 1, 1, 1e-9, 1e9}, {"DIMFXLON", true, 0, 0, 0, 1}, {"DIMFXL", false, 1, 1, 0, 1e9}};
  return t;
}
inline std::string Upper(std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; }
inline const DimVarDef* FindDimVar(const std::string& name) {
  const std::string u = Upper(name);
  for (const DimVarDef& d : DimVarTable()) if (u == d.name) return &d;
  for (const DimVarDef& d : ExtraDimVarTable()) if (u == d.name) return &d;
  return nullptr;
}
// A value the variable accepts (range, integer variables take whole numbers; DIMLFAC may not be zero).
inline bool DimValueValid(const DimVarDef& d, double v) {
  if (!std::isfinite(v) || v < d.lo || v > d.hi) return false;
  if (d.integer && v != std::floor(v)) return false;
  if (std::string(d.name) == "DIMLFAC" && v == 0) return false;
  return true;
}

using DimVars = std::map<std::string, double>;
inline DimVars DimDefaults(bool metric) {
  DimVars v;
  for (const DimVarDef& d : DimVarTable()) v[d.name] = metric ? d.metric : d.imperial;
  return v;
}
inline bool SetDimVar(DimVars& vars, const std::string& name, double value) {
  const DimVarDef* d = FindDimVar(name);
  if (!d || !DimValueValid(*d, value)) return false;
  vars[d->name] = value;
  return true;
}

struct DimStyle {
  std::string name;
  DimVars vars;
};
struct Dimension {
  std::string style;
  std::map<std::string, double> overrides;  // names in upper case
};

// The value in force for one dimension: its override, else its style's value.
inline bool EffectiveDimVar(const std::map<std::string, DimStyle>& styles, const Dimension& dim, const std::string& name, double& out) {
  const DimVarDef* d = FindDimVar(name);
  if (!d) return false;
  const auto o = dim.overrides.find(d->name);
  if (o != dim.overrides.end()) { out = o->second; return true; }
  const auto s = styles.find(dim.style);
  if (s == styles.end()) return false;
  const auto v = s->second.vars.find(d->name);
  if (v == s->second.vars.end()) return false;
  out = v->second;
  return true;
}
// DIMOVERRIDE with a name and a value on every selected dimension; an unknown name or a refused value changes none of them.
inline bool DimOverrideSet(std::vector<Dimension*>& selected, const std::string& name, double value) {
  const DimVarDef* d = FindDimVar(name);
  if (!d || !DimValueValid(*d, value)) return false;
  for (Dimension* m : selected) m->overrides[d->name] = value;
  return true;
}
// DIMOVERRIDE Clear: the selected dimensions revert to their style values.
inline void DimOverrideClear(std::vector<Dimension*>& selected) { for (Dimension* m : selected) m->overrides.clear(); }

// What a dimension draws with: sizes scale with DIMSCALE, the measured value with DIMLFAC and DIMDEC.
inline double DimScaledSize(const std::map<std::string, DimStyle>& styles, const Dimension& dim, const std::string& name) {
  double v = 0, sc = 1;
  EffectiveDimVar(styles, dim, name, v);
  EffectiveDimVar(styles, dim, "DIMSCALE", sc);
  return v * sc;
}
inline std::string DimMeasurementText(const std::map<std::string, DimStyle>& styles, const Dimension& dim, double measured) {
  double lfac = 1, dec = 4;
  EffectiveDimVar(styles, dim, "DIMLFAC", lfac);
  EffectiveDimVar(styles, dim, "DIMDEC", dec);
  char b[64];
  std::snprintf(b, sizeof b, "%.*f", static_cast<int>(dec), measured * lfac);
  return b;
}

// DIMSPACE. A dimension is described by the line it measures along and where its dimension line sits: `pos` is the distance of the
// dimension line from the measured points, taken along the extension lines. Linear dimensions: p0 / p1 are the measured points and
// `dir_deg` the direction measured along; angular (concentric) dimensions: a is the centre, the rays are at angles a0 / a1
// (degrees) and `pos` is the arc radius.
struct SpacedDim {
  bool angular = false;
  P2 p0, p1;               // linear: the measured points
  double dir_deg = 0;      // linear: direction of the dimension line
  P2 centre;               // angular
  double a0 = 0, a1 = 0;   // angular: the two ray angles in degrees
  double pos = 0;
};

namespace detail {
inline double NormDeg180(double a) { a = std::fmod(a, 180.0); if (a < 0) a += 180.0; return a; }
inline double NormDeg360(double a) { a = std::fmod(a, 360.0); if (a < 0) a += 360.0; return a; }
}  // namespace detail

// Two dimensions lie on each other's extension lines when they are of the same kind and one of their extension lines is shared:
// linear: parallel and one measured point of each projects to the same place along the dimension direction (the extension lines run
// across that direction); angular: the same centre and one common ray.
inline bool OnEachOthersExtensionLines(const SpacedDim& a, const SpacedDim& b, double tol = 1e-9) {
  using namespace detail;
  if (a.angular != b.angular) return false;
  if (a.angular) {
    if (Dist(a.centre, b.centre) > tol) return false;
    for (double ra : {a.a0, a.a1})
      for (double rb : {b.a0, b.a1})
        if (std::fabs(NormDeg360(ra - rb)) < tol * 1e3 || std::fabs(NormDeg360(ra - rb) - 360.0) < tol * 1e3) return true;
    return false;
  }
  const double da = NormDeg180(a.dir_deg), db = NormDeg180(b.dir_deg);
  const double dd = std::fabs(da - db);
  if (dd > 1e-7 && std::fabs(dd - 180.0) > 1e-7) return false;
  const double ux = std::cos(a.dir_deg * kPi / 180.0), uy = std::sin(a.dir_deg * kPi / 180.0);
  auto along = [&](P2 p) { return p.x * ux + p.y * uy; };
  for (P2 pa : {a.p0, a.p1})
    for (P2 pb : {b.p0, b.p1})
      if (std::fabs(along(pa) - along(pb)) <= tol * 1e3) return true;
  return false;
}

// Sets the positions of `dims` evenly from the base dimension: they keep their order by current position, the base stays where it is,
// and neighbours end up `spacing` apart (spacing 0 aligns them all with the base). Refuses fewer than two dimensions, a bad base index,
// a negative spacing, and dimensions that do not lie on each other's extension lines (nothing changes then).
inline bool DimSpace(std::vector<SpacedDim>& dims, size_t base, double spacing) {
  if (dims.size() < 2 || base >= dims.size() || spacing < 0 || !std::isfinite(spacing)) return false;
  std::vector<size_t> order(dims.size());
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return dims[a].pos < dims[b].pos; });
  for (size_t k = 0; k + 1 < order.size(); ++k)
    if (!OnEachOthersExtensionLines(dims[order[k]], dims[order[k + 1]])) return false;
  size_t rank = 0;
  for (size_t k = 0; k < order.size(); ++k) if (order[k] == base) rank = k;
  const double base_pos = dims[base].pos;
  for (size_t k = 0; k < order.size(); ++k)
    dims[order[k]].pos = base_pos + (static_cast<double>(k) - static_cast<double>(rank)) * spacing;
  return true;
}
// The automatic spacing is twice the dimension text height.
inline double DimSpaceAuto(double text_height) { return 2.0 * text_height; }
// A baseline dimension is placed DIMDLI beyond the previous one; the spacing in force when DIMSPACE ran is not tied to DIMDLI afterwards.
inline double NextBaselinePos(double previous_pos, double dimdli) { return previous_pos + dimdli; }

// ===========================================================================================================================
// FILEDIA, CMDDIA, CMDECHO.
struct SessionVars {
  int filedia = 1;  // 0 file dialogs are replaced by command-line prompts
  int cmddia = 1;   // 0 the on-canvas text editor and some dialogs are not shown
  int cmdecho = 1;  // 0 stops prompts and input echoing during AutoLISP command calls; not saved
};
inline bool SetSessionVar(SessionVars& s, const std::string& name, int v) {
  if (v != 0 && v != 1) return false;
  const std::string u = Upper(name);
  if (u == "FILEDIA") s.filedia = v;
  else if (u == "CMDDIA") s.cmddia = v;
  else if (u == "CMDECHO") s.cmdecho = v;
  else return false;
  return true;
}
inline bool IsSavedSessionVar(const std::string& name) { return Upper(name) != "CMDECHO"; }
inline std::string SaveSessionVars(const SessionVars& s) { return "FILEDIA=" + std::to_string(s.filedia) + "\nCMDDIA=" + std::to_string(s.cmddia) + "\n"; }
inline SessionVars LoadSessionVars(const std::string& text) {
  SessionVars s;  // CMDECHO is never in the saved text: a new session starts with 1
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string k = line.substr(0, eq);
    if (!IsSavedSessionVar(k)) continue;
    SetSessionVar(s, k, std::atoi(line.c_str() + eq + 1));
  }
  return s;
}
// Whether a file dialog opens: FILEDIA 1 opens it unless a file name was typed; FILEDIA 0 prompts on the command line instead; a typed "~"
// forces the dialog in either case.
inline bool FileDialogOpens(int filedia, const std::string& typed) {
  if (typed == "~") return true;
  if (!typed.empty()) return false;
  return filedia != 0;
}
inline bool EchoesDuringCommandCall(int cmdecho) { return cmdecho != 0; }
// How a file name is obtained: "dialog", "command line" (FILEDIA 0: the program prompts for the name) or "typed" (a name was given).
inline std::string FileSelectionMode(int filedia, const std::string& typed) {
  if (typed == "~") return "dialog";
  if (!typed.empty()) return "typed";
  return filedia != 0 ? "dialog" : "command line";
}
// Where text is entered: the on-canvas editor, or (CMDDIA 0) prompts on the command line so that scripts can run.
inline std::string TextEntryMode(int cmddia) { return cmddia != 0 ? "on-canvas editor" : "command line"; }
// What a command call from a program prints: with CMDECHO 1 every prompt and the input given to it, with CMDECHO 0 nothing.
inline std::vector<std::string> CommandCallTranscript(int cmdecho, const std::vector<std::pair<std::string, std::string>>& prompt_and_input) {
  std::vector<std::string> out;
  if (cmdecho == 0) return out;
  for (const auto& pi : prompt_and_input) { out.push_back(pi.first); out.push_back(pi.second); }
  return out;
}

}  // namespace dino8::kernel::cad2d
