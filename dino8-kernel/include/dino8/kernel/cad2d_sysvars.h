#pragma once

// System-variable registry of the 2D drafting kernel (header only, namespace dino8::kernel::cad2d::sv).
// A variable has a name, a type (integer, real, text, 2D point), an imperial and a metric default, an optional inclusive range or
// validity rule, a read-only flag, and whether it is written into the drawing. Values are set from command-line text (SetText) or as
// numbers (SetNumber); a refused value leaves the variable unchanged. Variables that belong to a viewport keep one value per viewport
// and act on the current viewport. The text written by SaveDrawing holds only the drawing-saved variables; LoadDrawing restores them
// and resets every other drawing-saved variable to its default, while variables kept only for the session are untouched.
// Only variables whose behaviour is pinned by a registered test are in the table (see tests/extra/sq9_drafting_*.cpp).

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/cad2d_census37_rules.h"
#include "dino8/kernel/cad2d_text.h"

namespace dino8::kernel::cad2d::sv {

enum class Type { Int, Real, Text, Point };
enum class Res { Ok, Unknown, ReadOnly, BadType, OutOfRange };

struct Val {
  double x = 0, y = 0;  // number (x) or point
  std::string s;        // text
};

struct Def {
  std::string name;
  Type type = Type::Int;
  Val di, dm;  // defaults: imperial, metric
  bool has_min = false, has_max = false, min_excl = false;
  double mn = 0, mx = 0;
  bool (*valid)(double) = nullptr;  // extra rule for numbers (after the range)
  bool (*valid_text)(const std::string&, std::string&) = nullptr;  // for text: checks and canonicalises
  bool readonly = false, drawing = false, per_vp = false, per_space = false;
  std::string mirror;  // a read-only variable that always shows another variable's value

  Def Min(double v) const { Def d = *this; d.has_min = true; d.mn = v; return d; }
  Def MinExcl(double v) const { Def d = *this; d.has_min = true; d.min_excl = true; d.mn = v; return d; }
  Def Max(double v) const { Def d = *this; d.has_max = true; d.mx = v; return d; }
  Def Metric(double v) const { Def d = *this; d.dm.x = v; return d; }
  Def MetricPt(double x, double y) const { Def d = *this; d.dm.x = x; d.dm.y = y; return d; }
  Def MetricText(const std::string& s) const { Def d = *this; d.dm.s = s; return d; }
  Def Ro() const { Def d = *this; d.readonly = true; return d; }
  Def Saved() const { Def d = *this; d.drawing = true; return d; }
  Def PerVp() const { Def d = *this; d.per_vp = true; return d; }
  Def PerSpace() const { Def d = *this; d.per_space = true; return d; }
  Def Mirror(const char* other) const { Def d = *this; d.mirror = other; return d; }
  Def Rule(bool (*f)(double)) const { Def d = *this; d.valid = f; return d; }
  Def TextRule(bool (*f)(const std::string&, std::string&)) const { Def d = *this; d.valid_text = f; return d; }
};

inline Def MkInt(const char* n, double d) { Def r; r.name = n; r.type = Type::Int; r.di.x = r.dm.x = d; return r; }
inline Def MkReal(const char* n, double d) { Def r; r.name = n; r.type = Type::Real; r.di.x = r.dm.x = d; return r; }
inline Def MkText(const char* n, const char* d) { Def r; r.name = n; r.type = Type::Text; r.di.s = r.dm.s = d; return r; }
inline Def MkPt(const char* n, double x, double y) { Def r; r.name = n; r.type = Type::Point; r.di.x = r.dm.x = x; r.di.y = r.dm.y = y; return r; }

inline std::string Up(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}
inline std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}
inline bool ParseInt(const std::string& text, long long& out) {
  const std::string t = Trim(text);
  if (t.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(t.c_str(), &end, 10);
  if (end == t.c_str() || *end != '\0') return false;
  out = v;
  return true;
}
inline bool ParseReal(const std::string& text, double& out) {
  const std::string t = Trim(text);
  if (t.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}
inline bool ParsePoint(const std::string& text, double& x, double& y) {
  const size_t c = text.find(',');
  if (c == std::string::npos) return false;
  return ParseReal(text.substr(0, c), x) && ParseReal(text.substr(c + 1), y);
}

// ---------------------------------------------------------------------------------------------------------------------------
// Colour values for CECOLOR and the colour command: BYLAYER, BYBLOCK, an index 1 to 255, one of the seven named colours, or true
// colour as red,green,blue (each 0 to 255). The canonical text is BYLAYER, BYBLOCK, the index number, or "r,g,b".
inline bool CanonicalColor(const std::string& in, std::string& out) {
  const std::string t = Trim(in);
  const std::string u = Up(t);
  if (u == "BYLAYER" || u == "BYBLOCK") { out = u; return true; }
  static const char* const names[7] = {"RED", "YELLOW", "GREEN", "CYAN", "BLUE", "MAGENTA", "WHITE"};
  for (int i = 0; i < 7; ++i)
    if (u == names[i]) { out = std::to_string(i + 1); return true; }
  long long n = 0;
  if (t.find(',') == std::string::npos) {
    if (!ParseInt(t, n) || n < 1 || n > 255) return false;
    out = std::to_string(n);
    return true;
  }
  long long c[3] = {0, 0, 0};
  size_t pos = 0;
  for (int k = 0; k < 3; ++k) {
    const size_t comma = t.find(',', pos);
    const std::string part = t.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
    if (k == 2 && comma != std::string::npos) return false;
    if (!ParseInt(part, c[k]) || c[k] < 0 || c[k] > 255) return false;
    pos = comma == std::string::npos ? t.size() : comma + 1;
  }
  out = std::to_string(c[0]) + "," + std::to_string(c[1]) + "," + std::to_string(c[2]);
  return true;
}

// Lineweight values: -1 ByLayer, -2 ByBlock, -3 Default, or one of the 24 standard weights (hundredths of a millimetre).
inline bool ValidLineweight(double v) {
  static const int t[24] = {0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211};
  if (v == -1 || v == -2 || v == -3) return true;
  for (int w : t)
    if (v == w) return true;
  return false;
}
// Transparency: -1 ByLayer, -2 ByBlock, or 0 to 90 percent.
inline bool ValidTransparency(double v) { return v == -1 || v == -2 || (v >= 0 && v <= 90); }

// Point display mode: a base form 0 to 4 plus 0, 32, 64 or 96 for the enclosing shape.
inline bool ValidPointMode(double v) { return v >= 0 && v <= 100 && std::fmod(v, 32.0) <= 4; }

// DIMDSEP: one character that is not a digit, a minus sign or a blank (a decimal point is the usual value; a comma the usual other).
inline bool ValidDimDsep(const std::string& in, std::string& out) {
  if (in.size() != 1) return false;
  const unsigned char c = static_cast<unsigned char>(in[0]);
  if (std::isdigit(c) || std::isspace(c) || c == '-' || c < 0x21 || c > 0x7e) return false;
  out = in;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------
inline const std::vector<Def>& Table() {
  static const std::vector<Def> t = {
      // Hatch defaults (D8-AUTOCAD-SYSVAR-0030).
      MkText("HPNAME", "ANSI31").MetricText("ANGLE"),
      MkReal("HPSCALE", 1),
      MkReal("HPANG", 0),
      MkText("HPCOLOR", ".").Saved(),
      MkText("HPLAYER", ".").Saved(),
      MkText("HPTRANSPARENCY", ".").Saved(),
      MkPt("HPORIGIN", 0, 0).Saved(),
      MkInt("HPASSOC", 1).Min(0).Max(1),
      MkReal("HPGAPTOL", 0).Min(0).Max(5000),
      // Selection feedback (D8-AUTOCAD-SYSVAR-0015).
      MkInt("HIGHLIGHT", 1).Min(0).Max(1),
      MkInt("SELECTIONPREVIEW", 3).Min(0).Max(3),
      MkInt("SELECTIONCYCLING", 0).Min(0).Max(2),
      // Saving (D8-AUTOCAD-SYSVAR-0021).
      MkInt("SAVETIME", 10).Min(0).Max(600),
      MkInt("ISAVEBAK", 1).Min(0).Max(1),
      MkInt("ISAVEPERCENT", 50).Min(0).Max(100),
      MkInt("SAVEFIDELITY", 1).Min(0).Max(1),
      MkText("SAVEFILE", "").Ro(),
      MkText("SAVEFILEPATH", ""),
      // Units of measurement and insertion (D8-AUTOCAD-SYSVAR-0018).
      MkInt("MEASUREMENT", 0).Metric(1).Min(0).Max(1).Saved(),
      MkInt("INSUNITS", 1).Metric(4).Min(0).Max(20).Saved(),
      MkInt("INSUNITSDEFSOURCE", 0).Min(0).Max(20),
      // Grid and snap per viewport (D8-AUTOCAD-SYSVAR-0004).
      MkInt("GRIDMODE", 1).Min(0).Max(1).PerVp().Saved(),
      MkInt("SNAPMODE", 0).Min(0).Max(1).PerVp().Saved(),
      MkPt("GRIDUNIT", 0.5, 0.5).MetricPt(10, 10).Min(0).PerVp().Saved(),
      MkPt("SNAPUNIT", 0.5, 0.5).MetricPt(10, 10).MinExcl(0).PerVp().Saved(),
      // Fillet and chamfer defaults (D8-AUTOCAD-SYSVAR-0011).
      MkReal("FILLETRAD", 0).Min(0).Saved(),
      MkReal("FILLETRAD3D", 1).Min(0).Saved(),
      MkReal("CHAMFERA", 0).Min(0).Saved(),
      MkReal("CHAMFERB", 0).Min(0).Saved(),
      MkReal("CHAMFERC", 0).Min(0).Saved(),
      MkReal("CHAMFERD", 0).Saved(),
      MkInt("CHAMMODE", 0).Min(0).Max(1).Saved(),
      // Point display (D8-AUTOCAD-SYSVAR-0025).
      MkInt("PDMODE", 0).Rule(ValidPointMode).Saved(),
      MkReal("PDSIZE", 0).Saved(),
      // Linetype scales (D8-AUTOCAD-SYSVAR-0009).
      MkReal("LTSCALE", 1).MinExcl(0).Saved(),
      MkReal("CELTSCALE", 1).MinExcl(0).Saved(),
      MkInt("PSLTSCALE", 1).Min(0).Max(1).Saved(),
      MkInt("MSLTSCALE", 1).Min(0).Max(1).Saved(),
      // Defaults of new objects (D8-AUTOCAD-SYSVAR-0010, D8-AUTOCAD-LAYER-0024).
      MkText("CLAYER", "0").Saved(),
      MkText("CECOLOR", "BYLAYER").TextRule(CanonicalColor).Saved(),
      MkText("CELTYPE", "BYLAYER").Saved(),
      MkInt("CELWEIGHT", -1).Rule(ValidLineweight).Saved(),
      MkInt("CETRANSPARENCY", -1).Rule(ValidTransparency).Saved(),
      // Running object snap (D8-AUTOCAD-SYSVAR-0001): all fifteen bits.
      MkInt("OSMODE", 4133).Min(0).Max(32767).Saved(),
      // Fields (D8-AUTOCAD-SYSVAR-0029).
      MkInt("FIELDEVAL", 31).Min(0).Max(31),
      MkInt("FIELDDISPLAY", 1).Min(0).Max(1),
      // Text defaults (D8-AUTOCAD-SYSVAR-0007).
      MkReal("TEXTSIZE", 0.2).Metric(2.5).MinExcl(0).Saved(),
      MkText("TEXTSTYLE", "Standard").Saved(),
      MkInt("TEXTFILL", 1).Min(0).Max(1).Saved(),
      MkInt("TEXTQLTY", 50).Min(0).Max(100).Saved(),
      // Drawing limits and extents (D8-AUTOCAD-SYSVAR-0034).
      MkPt("LIMMIN", 0, 0).PerSpace().Saved(),
      MkPt("LIMMAX", 12, 9).MetricPt(420, 297).PerSpace().Saved(),
      MkInt("LIMCHECK", 0).Min(0).Max(1).Saved(),
      MkPt("EXTMIN", 1e20, 1e20).Ro(),
      MkPt("EXTMAX", -1e20, -1e20).Ro(),
      // General-purpose user variables (D8-AUTOCAD-SYSVAR-0023).
      MkText("USERS1", ""), MkText("USERS2", ""), MkText("USERS3", ""), MkText("USERS4", ""), MkText("USERS5", ""),
      MkInt("USERI1", 0).Saved(), MkInt("USERI2", 0).Saved(), MkInt("USERI3", 0).Saved(), MkInt("USERI4", 0).Saved(), MkInt("USERI5", 0).Saved(),
      MkReal("USERR1", 0).Saved(), MkReal("USERR2", 0).Saved(), MkReal("USERR3", 0).Saved(), MkReal("USERR4", 0).Saved(), MkReal("USERR5", 0).Saved(),
      // Polyline creation defaults (D8-AUTOCAD-SYSVAR-0031).
      MkReal("PLINEWID", 0).Min(0).Saved(),
      MkInt("PLINEGEN", 0).Min(0).Max(1).Saved(),
      MkInt("PLINETYPE", 2).Min(0).Max(2),
      MkInt("PELLIPSE", 0).Min(0).Max(1).Saved(),
      // Drawing name state (D8-AUTOCAD-SYSVAR-0022).
      MkText("DWGNAME", "Drawing1.dwg").Ro(),
      MkText("DWGPREFIX", "").Ro(),
      MkInt("DWGTITLED", 0).Ro(),
      MkText("SYSCODEPAGE", "ansi_1252").Ro(),
      MkText("DWGCODEPAGE", "").Ro().Mirror("SYSCODEPAGE"),
      MkInt("DWGCHECK", 1).Min(0).Max(1),
      // Loading of executable code (D8-AUTOCAD-SYSVAR-0028).
      MkInt("SECURELOAD", 1).Min(0).Max(2),
      MkInt("LEGACYCODESEARCH", 0).Min(0).Max(1),
      MkText("TRUSTEDPATHS", ""),
      // Results of the last commands (D8-AUTOCAD-SYSVAR-0033).
      MkPt("LASTPOINT", 0, 0),
      MkReal("LASTANGLE", 0).Ro(),
      MkReal("DISTANCE", 0).Ro(),
      MkReal("AREA", 0).Ro(),
      MkReal("PERIMETER", 0).Ro(),
      // Associativity of new dimensions (D8-AUTOCAD-SYSVAR-0005), the text mirror switch (D8-AUTOCAD-SYSVAR-0008), the default offset
      // (D8-AUTOCAD-SYSVAR-0012), the 3D object snap projection (D8-AUTOCAD-SNAP-0049) and the polygon side count (D8-AUTOCAD-CENSUS-0487).
      MkInt("DIMASSOC", 2).Min(0).Max(2).Saved(),
      MkInt("MIRRTEXT", 0).Min(0).Max(1).Saved(),
      MkReal("OFFSETDIST", -1),
      MkInt("OFFSETGAPTYPE", 0).Min(0).Max(2),
      MkInt("OSNAPZ", 0).Min(0).Max(2),
      MkReal("ELEV", 0),
      MkInt("POLYSIDES", 4).Min(3).Max(1024),
      MkReal("UCSAXISANG", 90),
      // Layer overrides of reference drawings (D8-AUTOCAD-LAYER-0025).
      MkInt("VISRETAIN", 1).Min(0).Max(1).Saved(),
      // SQ14 drafting: new arrays (D8-AUTOCAD-CENSUS-0204), solid fill (D8-AUTOCAD-HATCH-0023), the snap and grid origin (D8-AUTOCAD-CENSUS-0536), the
      // environment information that cannot be set (D8-AUTOCAD-SYSVAR-0037).
      MkInt("ARRAYASSOCIATIVITY", 1).Min(0).Max(1),
      MkInt("FILLMODE", 1).Min(0).Max(1).Saved(),
      MkPt("SNAPBASE", 0, 0).PerVp().Saved(),
      MkText("LOCALE", "").Ro(),
      MkText("MENUNAME", "").Ro(),
      MkText("CPROFILE", "").Ro(),
      // SQ16 drafting: the decimal separator, angular places, zero suppression and alternate-unit factor of dimension text, the number of boundary objects
      // before a hatch warning, the default array type, the gradient angle, the universal creation time and the sheet-set polling time.
      MkText("DIMDSEP", ".").TextRule(ValidDimDsep).Saved(),
      MkInt("DIMADEC", -1).Min(-1).Max(8).Saved(),
      MkInt("DIMZIN", 0).Metric(8).Min(0).Max(15).Saved(),
      MkReal("DIMALTF", 25.4).Metric(0.03937).MinExcl(0).Saved(),
      MkInt("HPOBJWARNING", 10000).Min(1).Max(2147483647.0),
      MkInt("ARRAYTYPE", 0).Min(0).Max(2),
      MkReal("GFANG", 0).Min(0).Max(360),
      MkReal("TDUCREATE", 0).Ro(),
      MkInt("SSMPOLLTIME", 60).Min(1).Max(600),
      // SQ16 drafting: the polar tracking increment, whether the node snap finds multiline text, and the object-snap options (bit 1: hatches are ignored).
      MkReal("POLARANG", 90).MinExcl(0).Max(360),
      MkInt("OSNAPNODELEGACY", 0).Min(0).Max(1),
      MkInt("OSOPTIONS", 1).Min(0).Max(7),
      // SQ16 drafting: the rules of text search, bit coded: 1 diacritics, 2 wildcards, 4 whole words, 8 match case, 16 half and full width.
      MkInt("FINDMATCH", 0).Min(0).Max(31),
      // SQ19 drafting: decimal places of tolerance text, the colour of dimension text, where moved dimension text goes (0 with the dimension line, 1 with a leader, 2 free),
      // the stacked-fraction height as a percent of the text height, the polar snap distance, the colours of unselected and selected grips, and the PEDIT conversion prompt.
      MkInt("DIMTDEC", 4).Metric(2).Min(0).Max(8).Saved(),
      MkInt("DIMCLRT", 0).Min(0).Max(256).Saved(),
      MkInt("DIMTMOVE", 0).Min(0).Max(2).Saved(),
      MkInt("TSTACKSIZE", 70).Min(25).Max(125),
      MkReal("POLARDIST", 0).Min(0),
      MkInt("GRIPCOLOR", 150).Min(1).Max(255),
      MkInt("GRIPHOT", 12).Min(1).Max(255),
      MkInt("PEDITACCEPT", 0).Min(0).Max(1),
      // SQ19 drafting: the base folder that relative hyperlinks of objects are resolved against.
      MkText("HYPERLINKBASE", "").Saved(),
      // SQ19 drafting: polar and object snap tracking settings (bit 2: object snap tracking follows every polar angle, not only the horizontal and vertical paths).
      MkInt("POLARMODE", 0).Min(0).Max(15),
      // SQ23 drafting: zero suppression of tolerance text (DIMZIN bits 4 and 8 for the numbers of a tolerance), the rounding increment of linear dimension values
      // (0 rounds nothing) and the width a new trace starts with.
      MkInt("DIMTZIN", 0).Metric(8).Min(0).Max(15).Saved(),
      MkReal("DIMRND", 0).Min(0).Saved(),
      MkReal("TRACEWID", 0.05).Metric(1).MinExcl(0).Saved(),
      // SQ23 drafting: whether picking an object of an external reference highlights the reference in the palette (1) or not (0), and the encoding of text log files
      // (0 single-byte, 1 UTF-8, 2 UTF-16 little endian, 3 UTF-16 big endian). Both belong to the user's settings, not to the drawing.
      MkInt("ERHIGHLIGHT", 1).Min(0).Max(1),
      MkInt("TEXTOUTPUTFILEFORMAT", 0).Min(0).Max(3),
      // Census37: settings of hatch and gradient defaults, linetypes of dimension and hidden-line display, interface state and export options.
      MkInt("3DDWFPREC", 1).Min(1).Max(4),
      MkInt("ATTDIA", 1).Min(0).Max(1).Saved(),
      MkReal("CENTERLTSCALE", 1).MinExcl(0).Saved(),
      MkInt("COORDS", 1).Min(0).Max(2),
      MkInt("DIASTAT", 1).Min(0).Max(1).Ro(),
      MkInt("DIMANNO", 0).Min(0).Max(1).Ro().Saved(),
      MkText("DIMLTEX1", "BYBLOCK").TextRule(censusthirtyseven::LinetypeName).Saved(),
      MkText("DIMLTEX2", "BYBLOCK").TextRule(censusthirtyseven::LinetypeName).Saved(),
      MkText("DIMLTYPE", "BYBLOCK").TextRule(censusthirtyseven::LinetypeName).Saved(),
      MkInt("EXPORTMODELSPACE", 0).Min(0).Max(2),
      MkText("GFCLR1", "0,0,255").TextRule(censusthirtyseven::GradientColor).Saved(),
      MkText("GFCLR2", "255,255,255").TextRule(censusthirtyseven::GradientColor).Saved(),
      MkReal("GFCLRLUM", 0.5).Min(0).Max(1).Saved(),
      MkInt("GFCLRSTATE", 0).Min(0).Max(1).Saved(),
      MkInt("GFSHIFT", 0).Min(0).Max(1).Saved(),
      MkInt("HPBOUNDRETAIN", 0).Min(0).Max(1).Saved(),
      MkInt("HPDOUBLE", 0).Min(0).Max(1).Saved(),
      MkInt("HPISLANDDETECTIONMODE", 1).Min(0).Max(2).Saved(),
      MkInt("HPORIGINMODE", 0).Min(0).Max(4).Saved(),
      MkReal("HPSPACE", 1).Metric(25).MinExcl(0).Saved(),
      MkInt("LAYERDLGMODE", 1).Min(0).Max(1),
      MkInt("LOCKUI", 0).Min(0).Max(15),
      MkInt("LTGAPSELECTION", 0).Min(0).Max(1).Saved(),
      MkInt("MIRRHATCH", 1).Min(0).Max(1).Saved(),
      MkInt("MTEXTTOOLBAR", 2).Min(0).Max(2),
      MkText("OBSCUREDLTYPE", "HIDDEN").TextRule(censusthirtyseven::LinetypeName).Saved(),
      MkInt("OPMSTATE", 0).Min(0).Max(1).Ro(),
      MkInt("OSNAPHATCH", 0).Min(0).Max(1),
      MkInt("PALETTEOPAQUE", 0).Min(0).Max(1),
      MkInt("PDFSHX", 0).Min(0).Max(1),
      MkInt("PLOTLEGACY", 0).Min(0).Max(1),
      MkInt("PLQUIET", 0).Min(0).Max(1),
      MkInt("POPUPS", 1).Min(0).Max(1).Ro(),
      MkInt("PROPOBJLIMIT", 25000).Min(0).Max(32767),
      MkInt("RIBBONCONTEXTSELECT", 0).Min(0).Max(2),
      MkInt("RIBBONDOCKEDHEIGHT", 0).Min(0).Max(4000),
      MkInt("RIBBONSELECTMODE", 0).Min(0).Max(1),
      MkInt("RIBBONSTATE", 0).Min(0).Max(1).Ro(),
      MkInt("SHOWPAGESETUPFORNEWLAYOUTS", 0).Min(0).Max(1).Saved(),
      MkInt("SPLINETYPE", 1).Min(0).Max(1).Saved(),
      MkReal("STEPSIZE", 1).Metric(25).MinExcl(0),
      MkReal("STEPSPERSEC", 2).MinExcl(0).Max(30),
      MkInt("TBCUSTOMIZE", 1).Min(0).Max(1),
      MkInt("TPSTATE", 0).Min(0).Max(1).Ro(),
      MkText("VSINTERSECTIONLTYPE", "CONTINUOUS").TextRule(censusthirtyseven::LinetypeName).Saved(),
      MkText("VSOBSCUREDLTYPE", "HIDDEN").TextRule(censusthirtyseven::LinetypeName).Saved(),
      MkInt("WSAUTOSAVE", 0).Min(0).Max(1),
      MkText("WSCURRENT", "Drafting").TextRule(censusthirtyseven::WorkspaceName),
  };
  return t;
}
inline const Def* Find(const std::string& name) {
  const std::string u = Up(name);
  for (const Def& d : Table())
    if (d.name == u) return &d;
  return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------
class Store {
 public:
  explicit Store(bool metric) : metric_(metric) {}
  bool Metric() const { return metric_; }

  int CurrentViewport() const { return cvport_; }
  void SetCurrentViewport(int vp) { cvport_ = vp; }
  // 0 is model space, 1 a paper-space layout; per-space variables (the drawing limits) hold one value for each.
  int CurrentSpace() const { return space_; }
  void SetCurrentSpace(int sp) { space_ = sp; }

  // Sets a variable from command-line text. A refusal leaves the value unchanged.
  Res SetText(const std::string& name, const std::string& text) {
    const Def* d = Find(name);
    if (!d) return Res::Unknown;
    if (d->readonly) return Res::ReadOnly;
    return Put(*d, text);
  }
  Res SetNumber(const std::string& name, double v) {
    const Def* d = Find(name);
    if (!d) return Res::Unknown;
    if (d->readonly) return Res::ReadOnly;
    if (d->type == Type::Text || d->type == Type::Point) return Res::BadType;
    char b[64];
    std::snprintf(b, sizeof b, "%.17g", v);
    return Put(*d, b);
  }
  Res SetPoint(const std::string& name, double x, double y) {
    const Def* d = Find(name);
    if (!d) return Res::Unknown;
    if (d->readonly) return Res::ReadOnly;
    if (d->type != Type::Point) return Res::BadType;
    char b[96];
    std::snprintf(b, sizeof b, "%.17g,%.17g", x, y);
    return Put(*d, b);
  }
  // The application itself updates a read-only variable (for example SAVEFILE after an autosave).
  Res SetInternal(const std::string& name, const std::string& text) {
    const Def* d = Find(name);
    if (!d) return Res::Unknown;
    return Put(*d, text);
  }

  bool GetNumber(const std::string& name, double& out) const {
    const Def* d = Find(name);
    if (!d || (d->type != Type::Int && d->type != Type::Real)) return false;
    out = Current(*d).x;
    return true;
  }
  bool GetText(const std::string& name, std::string& out) const {
    const Def* d = Find(name);
    if (!d || d->type != Type::Text) return false;
    out = Current(*d).s;
    return true;
  }
  bool GetPoint(const std::string& name, double& x, double& y) const {
    const Def* d = Find(name);
    if (!d || d->type != Type::Point) return false;
    const Val v = Current(*d);
    x = v.x;
    y = v.y;
    return true;
  }
  // Convenience for code that knows the variable exists.
  double Num(const std::string& name) const { double v = 0; GetNumber(name, v); return v; }
  std::string Str(const std::string& name) const { std::string v; GetText(name, v); return v; }

  // Text of the drawing-saved variables: "NAME=value" or, for a viewport variable, "NAME@viewport=value".
  std::string SaveDrawing() const {
    std::ostringstream out;
    for (const Def& d : Table()) {
      if (!d.drawing) continue;
      if (!d.per_vp && !d.per_space) {
        out << d.name << "=" << Format(d, Current(d)) << "\n";
      } else {
        const std::string prefix = d.name + (d.per_vp ? "@" : "#");
        for (const auto& kv : vals_)
          if (kv.first.compare(0, prefix.size(), prefix) == 0) out << kv.first << "=" << Format(d, kv.second) << "\n";
      }
    }
    return out.str();
  }
  // Restores the drawing-saved variables from text written by SaveDrawing; the others are reset to their defaults first. Lines whose
  // value is refused are skipped; returns the number of lines applied.
  int LoadDrawing(const std::string& text) {
    for (const Def& d : Table()) {
      if (!d.drawing) continue;
      vals_.erase(d.name);
      for (const char sep : {'@', '#'}) {
        const std::string prefix = d.name + sep;
        for (auto it = vals_.begin(); it != vals_.end();) {
          if (it->first.compare(0, prefix.size(), prefix) == 0) it = vals_.erase(it);
          else ++it;
        }
      }
    }
    int applied = 0;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
      const size_t eq = line.find('=');
      if (eq == std::string::npos) continue;
      std::string key = line.substr(0, eq);
      const std::string value = line.substr(eq + 1);
      std::string name = key;
      int idx = 0;
      char sep = 0;
      const size_t at = key.find_first_of("@#");
      if (at != std::string::npos) {
        name = key.substr(0, at);
        sep = key[at];
        long long n = 0;
        if (!ParseInt(key.substr(at + 1), n)) continue;
        idx = static_cast<int>(n);
      }
      const Def* d = Find(name);
      if (!d || !d->drawing || d->readonly) continue;
      if (d->per_vp != (sep == '@') || d->per_space != (sep == '#')) continue;
      const int saved_vp = cvport_, saved_space = space_;
      if (sep == '@') cvport_ = idx;
      if (sep == '#') space_ = idx;
      if (Put(*d, value) == Res::Ok) ++applied;
      cvport_ = saved_vp;
      space_ = saved_space;
    }
    return applied;
  }

 private:
  static std::string Format(const Def& d, const Val& v) {
    char b[96];
    if (d.type == Type::Text) return v.s;
    if (d.type == Type::Point) { std::snprintf(b, sizeof b, "%.17g,%.17g", v.x, v.y); return b; }
    std::snprintf(b, sizeof b, "%.17g", v.x);
    return b;
  }
  std::string Key(const Def& d) const {
    if (d.per_vp) return d.name + "@" + std::to_string(cvport_);
    if (d.per_space) return d.name + "#" + std::to_string(space_);
    return d.name;
  }
  Val Current(const Def& d) const {
    if (!d.mirror.empty()) return Current(*Find(d.mirror));
    const auto it = vals_.find(Key(d));
    if (it != vals_.end()) return it->second;
    return metric_ ? d.dm : d.di;
  }
  static bool NumberOk(const Def& d, double v) {
    if (d.has_min && (d.min_excl ? !(v > d.mn) : !(v >= d.mn))) return false;
    if (d.has_max && !(v <= d.mx)) return false;
    if (d.valid && !d.valid(v)) return false;
    return true;
  }
  Res Put(const Def& d, const std::string& text) {
    Val v;
    if (d.type == Type::Text) {
      std::string canon = text;
      if (d.valid_text && !d.valid_text(text, canon)) return Res::OutOfRange;
      v.s = canon;
    } else if (d.type == Type::Point) {
      if (!ParsePoint(text, v.x, v.y)) return Res::BadType;
      if (!NumberOk(d, v.x) || !NumberOk(d, v.y)) return Res::OutOfRange;
    } else if (d.type == Type::Int) {
      long long n = 0;
      if (!ParseInt(text, n)) return Res::BadType;
      v.x = static_cast<double>(n);
      if (!NumberOk(d, v.x)) return Res::OutOfRange;
    } else {
      if (!ParseReal(text, v.x)) return Res::BadType;
      if (!NumberOk(d, v.x)) return Res::OutOfRange;
    }
    vals_[Key(d)] = v;
    return Res::Ok;
  }

  bool metric_;
  int cvport_ = 1, space_ = 0;
  std::map<std::string, Val> vals_;
};

// ===========================================================================================================================
// Hatch defaults (D8-AUTOCAD-SYSVAR-0030). A colour, layer or transparency default of "." means "use the current one".
struct HatchDefaults {
  std::string pattern;
  double scale = 1, angle = 0;
  std::string color, layer, transparency;
  double origin_x = 0, origin_y = 0;
  bool associative = true;
  double gap_tolerance = 0;
};
inline HatchDefaults NewHatchDefaults(const Store& s, const std::string& current_layer, const std::string& current_color,
                                      const std::string& current_transparency) {
  HatchDefaults h;
  h.pattern = s.Str("HPNAME");
  h.scale = s.Num("HPSCALE");
  h.angle = s.Num("HPANG");
  const std::string c = s.Str("HPCOLOR"), l = s.Str("HPLAYER"), t = s.Str("HPTRANSPARENCY");
  h.color = c == "." ? current_color : c;
  h.layer = l == "." ? current_layer : l;
  h.transparency = t == "." ? current_transparency : t;
  s.GetPoint("HPORIGIN", h.origin_x, h.origin_y);
  h.associative = s.Num("HPASSOC") != 0;
  h.gap_tolerance = s.Num("HPGAPTOL");
  return h;
}

// ===========================================================================================================================
// Selection feedback (D8-AUTOCAD-SYSVAR-0015).
enum class SelectionContext { Idle, ObjectSelectionPrompt, OtherCommand };
inline bool SelectedObjectsHighlighted(const Store& s) { return s.Num("HIGHLIGHT") != 0; }
// SELECTIONPREVIEW bit 1 shows the rollover highlight when no command is active, bit 2 while a command asks for objects.
inline bool RolloverHighlightShown(const Store& s, SelectionContext c) {
  const int sp = static_cast<int>(s.Num("SELECTIONPREVIEW"));
  if (c == SelectionContext::Idle) return (sp & 1) != 0;
  if (c == SelectionContext::ObjectSelectionPrompt) return (sp & 2) != 0;
  return false;
}
inline bool CyclingBadgeShown(const Store& s) { return s.Num("SELECTIONCYCLING") >= 1; }
inline bool CyclingListShown(const Store& s) { return s.Num("SELECTIONCYCLING") >= 2; }

// ===========================================================================================================================
// Saving (D8-AUTOCAD-SYSVAR-0021).
// An autosave is due when SAVETIME is not 0 and that many minutes have passed since the last save.
inline bool AutosaveDue(const Store& s, double minutes_since_last_save) {
  const double t = s.Num("SAVETIME");
  return t != 0 && minutes_since_last_save >= t;
}
// Where the autosave file goes: the SAVEFILEPATH folder plus the SAVEFILE name.
inline std::string AutosavePath(const Store& s) {
  std::string dir = s.Str("SAVEFILEPATH");
  const std::string file = s.Str("SAVEFILE");
  if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') dir += "/";
  return dir + file;
}

// ===========================================================================================================================
// Units of measurement and insertion (D8-AUTOCAD-SYSVAR-0018).
// Length of one drawing unit of each INSUNITS code in metres; 0 (unspecified) and codes above 20 give 0.
inline double UnitMetres(int code) {
  static const double pi = 3.14159265358979323846;
  const double inch = 0.0254, foot = 12 * inch, au = 149597870700.0;
  switch (code) {
    case 1: return inch;
    case 2: return foot;
    case 3: return 5280 * foot;
    case 4: return 1e-3;
    case 5: return 1e-2;
    case 6: return 1;
    case 7: return 1e3;
    case 8: return 1e-6 * inch;
    case 9: return 1e-3 * inch;
    case 10: return 3 * foot;
    case 11: return 1e-10;
    case 12: return 1e-9;
    case 13: return 1e-6;
    case 14: return 0.1;
    case 15: return 10;
    case 16: return 100;
    case 17: return 1e9;
    case 18: return au;
    case 19: return 299792458.0 * 31557600.0;
    case 20: return 648000.0 / pi * au;
    default: return 0;
  }
}
// Factor applied to inserted content: content drawn in `content_units` placed in a drawing whose INSUNITS is the store's value.
// Unspecified units on either side give 1 (no scaling).
inline double InsertionScale(const Store& s, int content_units) {
  const double c = UnitMetres(content_units), d = UnitMetres(static_cast<int>(s.Num("INSUNITS")));
  if (c <= 0 || d <= 0) return 1;
  return c / d;
}
// MEASUREMENT selects the metric or the imperial hatch pattern and linetype files.
inline std::string HatchPatternFile(const Store& s) { return s.Num("MEASUREMENT") != 0 ? "metric.pat" : "imperial.pat"; }
inline std::string LinetypeFile(const Store& s) { return s.Num("MEASUREMENT") != 0 ? "metric.lin" : "imperial.lin"; }

// ===========================================================================================================================
// Grid and snap per viewport (D8-AUTOCAD-SYSVAR-0004). A grid spacing of 0 on an axis follows the snap spacing on that axis.
struct Spacing {
  double x = 0, y = 0;
};
inline Spacing EffectiveGridSpacing(const Store& s) {
  Spacing g, n;
  s.GetPoint("GRIDUNIT", g.x, g.y);
  s.GetPoint("SNAPUNIT", n.x, n.y);
  if (g.x == 0) g.x = n.x;
  if (g.y == 0) g.y = n.y;
  return g;
}

// ===========================================================================================================================
// Fillet and chamfer defaults (D8-AUTOCAD-SYSVAR-0011).
// The 2D fillet command stores the radius it used in FILLETRAD; a radius it refuses is not stored.
inline bool FilletCommandUsesRadius(Store& s, double radius) { return s.SetNumber("FILLETRAD", radius) == Res::Ok; }
struct ChamferLegs {
  bool ok = false;
  double first = 0, second = 0;
};
// CHAMMODE 0: the two distances CHAMFERA and CHAMFERB. CHAMMODE 1: the length CHAMFERC along the first line and the angle CHAMFERD
// (degrees, from the first line), which gives a second leg of CHAMFERC x tan(angle); an angle of 90 degrees or more has no chamfer.
inline ChamferLegs CurrentChamferLegs(const Store& s) {
  ChamferLegs r;
  if (s.Num("CHAMMODE") == 0) {
    r.ok = true;
    r.first = s.Num("CHAMFERA");
    r.second = s.Num("CHAMFERB");
    return r;
  }
  const double a = s.Num("CHAMFERD");
  if (a < 0 || a >= 90) return r;
  r.ok = true;
  r.first = s.Num("CHAMFERC");
  r.second = r.first * std::tan(a * 3.14159265358979323846 / 180.0);
  return r;
}

// ===========================================================================================================================
// Point display (D8-AUTOCAD-SYSVAR-0025).
enum class PointForm { Dot, Invisible, Plus, Cross, Tick };
struct PointSymbol {
  PointForm form = PointForm::Dot;
  bool circle = false, square = false;
};
inline bool DecodePointMode(int mode, PointSymbol& out) {
  if (!ValidPointMode(mode)) return false;
  const int base = mode % 32, shape = mode - base;
  static const PointForm forms[5] = {PointForm::Dot, PointForm::Invisible, PointForm::Plus, PointForm::Cross, PointForm::Tick};
  out.form = forms[base];
  out.circle = shape == 32 || shape == 96;
  out.square = shape == 64 || shape == 96;
  return true;
}
// Point size in drawing units: 0 is 5 percent of the drawing-area height, positive is absolute, negative is a percentage of the
// viewport size.
inline double PointSizeUnits(double pdsize, double drawing_area_height, double viewport_size) {
  if (pdsize == 0) return 0.05 * drawing_area_height;
  if (pdsize > 0) return pdsize;
  return -pdsize / 100.0 * viewport_size;
}
// Existing points change on the next regeneration, not when the variables are set.
struct PointDisplay {
  int mode = 0;
  double size = 0;
  void Regenerate(const Store& s) {
    mode = static_cast<int>(s.Num("PDMODE"));
    size = s.Num("PDSIZE");
  }
};

// ===========================================================================================================================
// Linetype scales (D8-AUTOCAD-SYSVAR-0009). `object_scale` is the CELTSCALE the object was created with.
// Dash scale in model units for an object seen through a paper-space viewport whose magnification is `viewport_magnification`
// (paper units per model unit): PSLTSCALE 1 makes the dashes follow paper-space units, PSLTSCALE 0 the viewport magnification.
inline double ViewportDashScale(const Store& s, double object_scale, double viewport_magnification) {
  const double base = s.Num("LTSCALE") * object_scale;
  return s.Num("PSLTSCALE") != 0 ? base / viewport_magnification : base;
}
// Dash scale on the Model tab: MSLTSCALE 1 multiplies by the annotation scale factor (model units per plotted unit).
inline double ModelTabDashScale(const Store& s, double object_scale, double annotation_scale_factor) {
  const double base = s.Num("LTSCALE") * object_scale;
  return s.Num("MSLTSCALE") != 0 ? base * annotation_scale_factor : base;
}

// ===========================================================================================================================
// Defaults of new objects (D8-AUTOCAD-SYSVAR-0010, D8-AUTOCAD-LAYER-0024).
struct NewObjectDefaults {
  std::string layer, color, linetype;
  int lineweight = -1, transparency = -1;
};
inline NewObjectDefaults NewObject(const Store& s) {
  NewObjectDefaults n;
  n.layer = s.Str("CLAYER");
  n.color = s.Str("CECOLOR");
  n.linetype = s.Str("CELTYPE");
  n.lineweight = static_cast<int>(s.Num("CELWEIGHT"));
  n.transparency = static_cast<int>(s.Num("CETRANSPARENCY"));
  return n;
}
// Transparency in percent that is drawn: an object's own value, or its layer's (-1), or the insert's (-2); a layer or insert that
// itself carries -1 or -2 (or no value) is opaque.
inline int ResolveTransparency(int object, int layer, int insert) {
  auto concrete = [](int v) { return v >= 0 ? v : 0; };
  if (object == -1) return concrete(layer);
  if (object == -2) return concrete(insert);
  return object;
}

// ===========================================================================================================================
// Running object snap (D8-AUTOCAD-SYSVAR-0001).
enum SnapBit {
  kSnapEndpoint = 1, kSnapMidpoint = 2, kSnapCenter = 4, kSnapNode = 8, kSnapQuadrant = 16, kSnapIntersection = 32, kSnapInsertion = 64,
  kSnapPerpendicular = 128, kSnapTangent = 256, kSnapNearest = 512, kSnapGeometricCenter = 1024, kSnapApparentIntersection = 2048,
  kSnapExtension = 4096, kSnapParallel = 8192, kSnapSuppressAll = 16384
};
// The running snaps that are in force: none while bit 16384 suppresses them all, else the bits 1 to 8192.
inline int RunningSnapMask(const Store& s) {
  const int m = static_cast<int>(s.Num("OSMODE"));
  if (m & kSnapSuppressAll) return 0;
  return m & 16383;
}
inline bool RunningSnapOn(const Store& s, SnapBit bit) { return (RunningSnapMask(s) & bit) != 0; }

// ===========================================================================================================================
// Fields (D8-AUTOCAD-SYSVAR-0029).
enum class FieldEvent { Open = 1, Save = 2, Plot = 4, ETransmit = 8, Regeneration = 16 };
inline bool FieldsUpdateOn(const Store& s, FieldEvent e) { return (static_cast<int>(s.Num("FIELDEVAL")) & static_cast<int>(e)) != 0; }
// FIELDDISPLAY 1 shows fields with a grey background on the screen; the background is never plotted.
inline bool FieldBackgroundDrawn(const Store& s, bool plotting) { return s.Num("FIELDDISPLAY") != 0 && !plotting; }

// ===========================================================================================================================
// Text defaults (D8-AUTOCAD-SYSVAR-0007). A style with a fixed height (> 0) decides the height; TEXTSIZE is used for the others.
inline double NewTextHeight(const Store& s, double style_fixed_height) { return style_fixed_height > 0 ? style_fixed_height : s.Num("TEXTSIZE"); }
inline bool TrueTypeTextFilled(const Store& s) { return s.Num("TEXTFILL") != 0; }

// ===========================================================================================================================
// Drawing limits and extents (D8-AUTOCAD-SYSVAR-0034).
// With LIMCHECK 1 an object may only be created inside the limits of the current space (edges included); with 0 anywhere.
inline bool PointWithinLimits(const Store& s, double x, double y) {
  if (s.Num("LIMCHECK") == 0) return true;
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  s.GetPoint("LIMMIN", x0, y0);
  s.GetPoint("LIMMAX", x1, y1);
  return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}
// The program records the lower-left and upper-right corner of the box round all given points in EXTMIN and EXTMAX.
inline void RecordExtents(Store& s, const std::vector<std::pair<double, double>>& points) {
  if (points.empty()) return;
  double x0 = points[0].first, y0 = points[0].second, x1 = x0, y1 = y0;
  for (const auto& p : points) {
    x0 = std::min(x0, p.first);
    y0 = std::min(y0, p.second);
    x1 = std::max(x1, p.first);
    y1 = std::max(y1, p.second);
  }
  char b[96];
  std::snprintf(b, sizeof b, "%.17g,%.17g", x0, y0);
  s.SetInternal("EXTMIN", b);
  std::snprintf(b, sizeof b, "%.17g,%.17g", x1, y1);
  s.SetInternal("EXTMAX", b);
}

// ===========================================================================================================================
// Polyline creation defaults (D8-AUTOCAD-SYSVAR-0031).
// PLINEGEN 0 restarts the linetype pattern at each vertex; 1 runs it on over the whole polyline, so the pattern phase at a vertex is the
// travelled length modulo the pattern length.
inline double PolylinePatternPhaseAtVertex(const Store& s, double length_so_far, double pattern_length) {
  if (s.Num("PLINEGEN") == 0 || pattern_length <= 0) return 0;
  return std::fmod(length_so_far, pattern_length);
}
inline bool EllipseCommandMakesPolyline(const Store& s) { return s.Num("PELLIPSE") != 0; }

// ===========================================================================================================================
// Drawing name state (D8-AUTOCAD-SYSVAR-0022).
inline void RecordNewDrawing(Store& s, int number) {
  s.SetInternal("DWGNAME", "Drawing" + std::to_string(number) + ".dwg");
  s.SetInternal("DWGPREFIX", "");
  s.SetInternal("DWGTITLED", "0");
}
// A named drawing: DWGNAME is the file name, DWGPREFIX the folder path with its closing separator, DWGTITLED 1.
inline void RecordDrawingPath(Store& s, const std::string& path) {
  const size_t slash = path.find_last_of("/\\");
  s.SetInternal("DWGNAME", slash == std::string::npos ? path : path.substr(slash + 1));
  s.SetInternal("DWGPREFIX", slash == std::string::npos ? "" : path.substr(0, slash + 1));
  s.SetInternal("DWGTITLED", "1");
}

// ===========================================================================================================================
// Loading of executable code (D8-AUTOCAD-SYSVAR-0028).
enum class LoadDecision { Allow, Warn, Deny };
namespace detail {
inline std::string NormFolder(std::string p) {
  for (char& c : p) c = c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  while (!p.empty() && p.back() == '/') p.pop_back();
  return p;
}
}  // namespace detail
// Whether the folder that holds `file_path` is listed in TRUSTEDPATHS (entries separated by ';'; an entry that ends in "..." also
// covers every folder below it).
inline bool InTrustedFolder(const Store& s, const std::string& file_path) {
  const std::string norm = detail::NormFolder(file_path);
  const size_t slash = norm.find_last_of('/');
  const std::string folder = slash == std::string::npos ? "" : norm.substr(0, slash);
  std::istringstream in(s.Str("TRUSTEDPATHS"));
  std::string entry;
  while (std::getline(in, entry, ';')) {
    entry = Trim(entry);
    if (entry.empty()) continue;
    bool recursive = false;
    if (entry.size() >= 3 && entry.compare(entry.size() - 3, 3, "...") == 0) {
      recursive = true;
      entry.resize(entry.size() - 3);
    }
    entry = detail::NormFolder(entry);
    if (folder == entry) return true;
    if (recursive && folder.size() > entry.size() && folder.compare(0, entry.size(), entry) == 0 && folder[entry.size()] == '/') return true;
  }
  return false;
}
// SECURELOAD 0 loads code from anywhere, 1 warns for code outside the trusted folders, 2 refuses it. Files that are not code load as usual.
inline LoadDecision DecideCodeLoad(const Store& s, const std::string& file_path) {
  if (!IsLoadableCode(file_path)) return LoadDecision::Allow;
  const int mode = static_cast<int>(s.Num("SECURELOAD"));
  if (mode == 0 || InTrustedFolder(s, file_path)) return LoadDecision::Allow;
  return mode == 1 ? LoadDecision::Warn : LoadDecision::Deny;
}
enum class SearchPlace { SupportPath, ProgramStartFolder, DrawingFolder };
// Executables are looked for in the support paths; the start folder and the drawing folder only when LEGACYCODESEARCH is 1.
inline bool MaySearchForCode(const Store& s, SearchPlace p) { return p == SearchPlace::SupportPath || s.Num("LEGACYCODESEARCH") != 0; }

// ===========================================================================================================================
// Results of the last commands (D8-AUTOCAD-SYSVAR-0033).
// The last specified point is a coordinate prefixed with "@": "@" alone is the point itself, "@x,y" is relative to it; "x,y" is absolute.
inline bool ResolveCoordinate(const Store& s, const std::string& text, double& x, double& y) {
  const std::string t = Trim(text);
  if (t.empty()) return false;
  double lx = 0, ly = 0;
  s.GetPoint("LASTPOINT", lx, ly);
  if (t[0] != '@') return ParsePoint(t, x, y);
  if (Trim(t.substr(1)).empty()) { x = lx; y = ly; return true; }
  double dx = 0, dy = 0;
  if (!ParsePoint(t.substr(1), dx, dy)) return false;
  x = lx + dx;
  y = ly + dy;
  return true;
}
namespace detail {
inline double Deg360(double d) { d = std::fmod(d, 360.0); return d < 0 ? d + 360.0 : d; }
inline void SetReal(Store& s, const char* name, double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  s.SetInternal(name, b);
}
}  // namespace detail
// End tangent direction (degrees, 0 to 360) of a line from (x0,y0) to (x1,y1); a zero-length line has no direction and changes nothing.
inline bool RecordLineEnd(Store& s, double x0, double y0, double x1, double y1) {
  if (x0 == x1 && y0 == y1) return false;
  detail::SetReal(s, "LASTANGLE", detail::Deg360(std::atan2(y1 - y0, x1 - x0) * 180.0 / 3.14159265358979323846));
  return true;
}
// End tangent of an arc that ends at angle `end_deg` about its centre: +90 degrees when drawn counterclockwise, -90 when clockwise.
inline void RecordArcEnd(Store& s, double end_deg, bool counterclockwise) {
  detail::SetReal(s, "LASTANGLE", detail::Deg360(end_deg + (counterclockwise ? 90.0 : -90.0)));
}
enum class MeasureCommand { Dist, Area, MeasureGeom, List, DbList };
// DIST sets DISTANCE; AREA and MEASUREGEOM set AREA and PERIMETER; LIST and DBLIST set PERIMETER only.
inline void RecordMeasurement(Store& s, MeasureCommand c, double distance, double area, double perimeter) {
  if (c == MeasureCommand::Dist) detail::SetReal(s, "DISTANCE", distance);
  if (c == MeasureCommand::Area || c == MeasureCommand::MeasureGeom) detail::SetReal(s, "AREA", area);
  if (c != MeasureCommand::Dist) detail::SetReal(s, "PERIMETER", perimeter);
}

}  // namespace dino8::kernel::cad2d::sv
