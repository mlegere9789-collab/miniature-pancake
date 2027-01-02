// Register-row nodes (squad "flow", eleventh wave): text and number utilities, two procedural textures with closed-form values,
// and Curve to Polyline. Every behaviour here has a headless oracle in dino8-kernel/tests/extra/sq11_flow_*.cpp: a hand-worked
// table or an analytic derivation written in the test, never read back from this code. Where a description leaves a corner
// open, the choice made is stated in the node's description text.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

// The number of characters (code points) of a UTF-8 string: every byte that is not a continuation byte (10xxxxxx) starts one.
long long Utf8Length(const std::string& s) {
  long long n = 0;
  for (unsigned char ch : s) if ((ch & 0xC0) != 0x80) ++n;
  return n;
}

// Reads a number from the start of `s`: optional sign, digits with an optional fraction (or a fraction alone), then an optional
// exponent that is used only when it has digits. Returns the characters used (0 when there is no number) and the value.
size_t ScanNumber(const std::string& s, double& value) {
  size_t i = 0;
  const size_t n = s.size();
  if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
  size_t digits = 0;
  while (i < n && s[i] >= '0' && s[i] <= '9') { ++i; ++digits; }
  if (i < n && s[i] == '.') {
    size_t j = i + 1, frac = 0;
    while (j < n && s[j] >= '0' && s[j] <= '9') { ++j; ++frac; }
    if (digits + frac > 0) { i = j; digits += frac; }
  }
  if (digits == 0) { value = 0; return 0; }
  if (i < n && (s[i] == 'e' || s[i] == 'E')) {
    size_t j = i + 1;
    if (j < n && (s[j] == '+' || s[j] == '-')) ++j;
    size_t ed = 0;
    while (j < n && s[j] >= '0' && s[j] <= '9') { ++j; ++ed; }
    if (ed > 0) i = j;
  }
  value = std::strtod(s.substr(0, i).c_str(), nullptr);
  return i;
}

// A value as text for Format String: numbers with up to 15 significant digits (a whole number has no decimals), integers whole,
// booleans as true / false, text as it is.
std::string FieldText(const Value& v) {
  char buf[64];
  switch (v.kind) {
    case Kind::Integer: std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(v.num)); return buf;
    case Kind::Number: std::snprintf(buf, sizeof buf, "%.15g", v.num); return buf;
    case Kind::Boolean: return v.num != 0 ? "true" : "false";
    default: return v.AsText();
  }
}

// Parameter-space polyline fit used by Curve to Polyline.
struct Fit {
  const ON_NurbsCurve* nc;
  double tol, angle, min_len, max_len;
  std::vector<double> ts;  // parameters of the vertices, in order
  int count_limit = 100000;
  bool overflow = false;

  ON_3dPoint P(double t) const { return nc->PointAt(t); }
  double ChordDeviation(double a, double b) const {
    const ON_3dPoint pa = P(a), pb = P(b);
    const ON_3dVector ab = pb - pa;
    const double len2 = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z;
    double worst = 0;
    for (int k = 1; k <= 3; ++k) {
      const ON_3dPoint q = P(a + (b - a) * k / 4.0);
      const ON_3dVector aq = q - pa;
      double u = len2 > 0 ? (aq.x * ab.x + aq.y * ab.y + aq.z * ab.z) / len2 : 0.0;
      u = std::clamp(u, 0.0, 1.0);
      const ON_3dPoint foot = pa + ab * u;
      worst = std::max(worst, q.DistanceTo(foot));
    }
    return worst;
  }
  double TurnAngle(double a, double b) const {
    ON_3dVector ta = nc->TangentAt(a), tb = nc->TangentAt(b);
    if (!ta.Unitize() || !tb.Unitize()) return 0;
    return std::acos(std::clamp(ON_DotProduct(ta, tb), -1.0, 1.0));
  }
  void Split(double a, double b, int depth) {
    if (overflow) return;
    bool split = false;
    if (depth < 24) {
      const double chord = P(a).DistanceTo(P(b));
      split = (max_len > 0 && chord > max_len) || ChordDeviation(a, b) > tol || (angle > 0 && TurnAngle(a, b) > angle);
      if (split && min_len > 0) {
        const double m = 0.5 * (a + b);
        if (P(a).DistanceTo(P(m)) < min_len || P(m).DistanceTo(P(b)) < min_len) split = false;
      }
    }
    if (split) {
      const double m = 0.5 * (a + b);
      Split(a, m, depth + 1);
      Split(m, b, depth + 1);
    } else {
      if (static_cast<int>(ts.size()) > count_limit) { overflow = true; return; }
      ts.push_back(b);
    }
  }
};

void AddText() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "String Length"; d.nick = "StrLen"; d.category = bl::kCat; d.subcategory = "Text";
    d.description = "The number of characters of a string. A character is a Unicode code point of the UTF-8 text, so an accented letter or a symbol counts once, spaces count, and the empty string has length 0.";
    d.inputs = {In("String", Kind::Text, Access::Item, Value::Text(""))};
    d.outputs = {Out("Length", Kind::Integer)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Integer(Utf8Length(c.Text(0)))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "String to Value"; d.nick = "Str2Val"; d.category = bl::kCat; d.subcategory = "Text";
    d.description = "Reads a decimal number from the start of a string: an optional sign, digits with an optional fraction (or a fraction alone, as in .5), then an optional exponent (e or E, optional sign, digits; "
                    "an e without digits is not part of the number). Value is the number and Length the number of characters it used. A string that does not start with a number gives Value 0 and Length 0. "
                    "Spaces before the number, hexadecimal, inf and nan are not numbers.";
    d.inputs = {In("String", Kind::Text, Access::Item, Value::Text(""))};
    d.outputs = {Out("Value", Kind::Number), Out("Length", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      double v = 0;
      const size_t used = ScanNumber(c.Text(0), v);
      c.Out(0, Value::Number(v));
      c.Out(1, Value::Integer(static_cast<long long>(used)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Format String"; d.nick = "FmtStr"; d.category = bl::kCat; d.subcategory = "Text";
    d.description = "Fills a text template with values: {0} is replaced by the first value, {1} by the second, and so on (a field may be used several times or not at all). {{ gives a literal { and }} a literal }. "
                    "Numbers print with up to 15 significant digits (3 for 3.0, 0.1 for 0.1), integers whole, booleans as true or false. A field whose index has no value, an empty or non-numeric field, "
                    "and a single { or } that is not part of a field are flagged and give no output.";
    d.inputs = {In("Format", Kind::Text, Access::Item, Value::Text("")), In("Values", Kind::Any, Access::List, Value::Null(), true)};
    d.outputs = {Out("String", Kind::Text)};
    d.eval = [](EvalContext& c) {
      const std::string f = c.Text(0);
      const std::vector<Value>& vals = c.List(1);
      std::string out;
      for (size_t i = 0; i < f.size(); ++i) {
        const char ch = f[i];
        if (ch == '{') {
          if (i + 1 < f.size() && f[i + 1] == '{') { out += '{'; ++i; continue; }
          const size_t close = f.find('}', i + 1);
          if (close == std::string::npos) { c.Fail("Format String: a { has no closing }"); return; }
          const std::string field = f.substr(i + 1, close - i - 1);
          if (field.empty() || field.find_first_not_of("0123456789") != std::string::npos || field.size() > 6) { c.Fail("Format String: the field {" + field + "} is not a value number"); return; }
          const size_t idx = static_cast<size_t>(std::atoi(field.c_str()));
          if (idx >= vals.size()) { c.Fail("Format String: the field {" + field + "} has no value"); return; }
          out += FieldText(vals[idx]);
          i = close;
        } else if (ch == '}') {
          if (i + 1 < f.size() && f[i + 1] == '}') { out += '}'; ++i; continue; }
          c.Fail("Format String: a single } (write }} for a literal one)");
          return;
        } else {
          out += ch;
        }
      }
      c.Out(0, Value::Text(out));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Float to Integer"; d.nick = "Flt2Int"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Turns a number into a whole number. Mode 0 Round: the nearest integer, an exact half away from zero (2.5 gives 3, -2.5 gives -3); Mode 1 Floor: the largest integer not above it; "
                    "Mode 2 Ceiling: the smallest integer not below it; Mode 3 Truncate: the integer part, toward zero. A Mode other than 0 to 3, a value that is not finite, "
                    "and a result beyond 2^53 (where doubles stop holding every integer) are flagged and give no output.";
    d.inputs = {In("Float", Kind::Number, Access::Item, Value::Number(0)), In("Mode", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Integer", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      const int mode = c.Int(1, 0);
      if (mode < 0 || mode > 3) { c.Fail("Float to Integer: Mode must be 0 (Round), 1 (Floor), 2 (Ceiling) or 3 (Truncate)"); return; }
      const double x = c.Num(0, 0);
      if (!std::isfinite(x)) { c.Fail("Float to Integer needs a finite number"); return; }
      const double y = mode == 0 ? std::round(x) : mode == 1 ? std::floor(x) : mode == 2 ? std::ceil(x) : std::trunc(x);
      if (std::fabs(y) > 9007199254740992.0) { c.Fail("Float to Integer: the result is beyond 2^53"); return; }
      c.Out(0, Value::Integer(static_cast<long long>(y) == 0 ? 0 : static_cast<long long>(y)));
    };
    r.Add(d);
  }
}

void AddTextures() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Checker Texture"; d.nick = "Checker"; d.category = bl::kCat; d.subcategory = "Texture";
    d.description = "A 3D checker pattern. The position is multiplied by Scale and each coordinate floored to a whole cell number (i, j, k); the cell is Color1 (Factor 1) when i + j + k is even and Color2 (Factor 0) when it is odd, "
                    "so neighbouring cells across a face alternate and a point on a cell boundary belongs to the cell above it. Scale 0 puts every point in cell (0, 0, 0). A scale or position that is not finite is flagged.";
    Colour white; white.r = white.g = white.b = 0.8f; Colour grey; grey.r = grey.g = grey.b = 0.2f;
    d.inputs = {In("Position", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Scale", Kind::Number, Access::Item, Value::Number(5)),
                In("Color1", Kind::Colour, Access::Item, Value::ColourV(white)), In("Color2", Kind::Colour, Access::Item, Value::ColourV(grey))};
    d.outputs = {Out("Color", Kind::Colour), Out("Factor", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const Point3d p = c.Pt(0);
      const double s = c.Num(1, 5);
      if (!std::isfinite(s) || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) { c.Fail("Checker Texture needs finite position and scale"); return; }
      const double cells = std::floor(p.x * s) + std::floor(p.y * s) + std::floor(p.z * s);
      const bool even = std::fmod(cells, 2.0) == 0.0;
      Colour col1, col2;
      c.In(2).AsColour(col1);
      c.In(3).AsColour(col2);
      c.Out(0, Value::ColourV(even ? col1 : col2));
      c.Out(1, Value::Number(even ? 1.0 : 0.0));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Gradient Texture"; d.nick = "Gradient"; d.category = bl::kCat; d.subcategory = "Texture";
    d.description = "A gradient of the position, Factor always between 0 and 1. Type 0 Linear: x; 1 Quadratic: x squared (0 for negative x); 2 Easing: smoothstep of x, 3t^2 - 2t^3 with t = x limited to 0..1; "
                    "3 Diagonal: (x + y) / 2; 4 Spherical: 1 - distance from the origin; 5 Quadratic sphere: that squared; 6 Radial: the angle of the point around the Z axis, atan2(y, x) / (2 pi) + 0.5 "
                    "(0.5 on the positive X axis, 1 on the negative X axis). Spherical values are 0 beyond distance 1. A Type outside 0 to 6 is flagged.";
    d.inputs = {In("Position", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Type", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Factor", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const Point3d p = c.Pt(0);
      const int type = c.Int(1, 0);
      if (type < 0 || type > 6) { c.Fail("Gradient Texture: Type must be 0 to 6"); return; }
      auto clamp01 = [](double v) { return std::clamp(v, 0.0, 1.0); };
      double f = 0;
      switch (type) {
        case 0: f = clamp01(p.x); break;
        case 1: { const double t = std::max(p.x, 0.0); f = clamp01(t * t); break; }
        case 2: { const double t = clamp01(p.x); f = t * t * (3.0 - 2.0 * t); break; }
        case 3: f = clamp01((p.x + p.y) * 0.5); break;
        case 4: f = clamp01(1.0 - std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z)); break;
        case 5: { const double t = clamp01(1.0 - std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z)); f = t * t; break; }
        default: f = clamp01(std::atan2(p.y, p.x) / (2.0 * bl::kPi) + 0.5); break;
      }
      c.Out(0, Value::Number(f));
    };
    r.Add(d);
  }
}

void AddCurves() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Curve to Polyline"; d.nick = "Crv2Pl"; d.category = "Curve"; d.subcategory = "Util";
    d.description = "Approximates a curve by a polyline whose vertices lie on the curve. Every span of the curve (between knots) is split by halving its parameter interval until the segment passes every limit that is switched on: "
                    "the curve stays within Tolerance of the chord at the quarter, half and three-quarter points; the tangent directions at the two ends differ by at most Angle (radians, 0 = off); "
                    "the chord is at most Max Length (0 = off). A split is not made when it would give a segment shorter than Min Length (0 = none). Count is the number of segments. "
                    "A span is halved at most 24 times. Tolerance must be above 0, the other limits may not be negative, and more than 100000 segments are refused.";
    d.inputs = {In("Curve", Kind::Curve), In("Tolerance", Kind::Number, Access::Item, Value::Number(0.01)), In("Angle", Kind::Number, Access::Item, Value::Number(0)),
                In("Min Length", Kind::Number, Access::Item, Value::Number(0)), In("Max Length", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Polyline", Kind::Curve), Out("Count", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      if (c.In(0).kind != Kind::Curve || !c.In(0).curve) { c.Fail("Curve to Polyline needs a curve"); return; }
      const double tol = c.Num(1, 0.01), ang = c.Num(2, 0), minl = c.Num(3, 0), maxl = c.Num(4, 0);
      if (!(tol > 0) || !std::isfinite(tol)) { c.Fail("Curve to Polyline needs a tolerance above 0"); return; }
      if (!(ang >= 0) || !(minl >= 0) || !(maxl >= 0) || !std::isfinite(ang) || !std::isfinite(minl) || !std::isfinite(maxl)) { c.Fail("Curve to Polyline: Angle, Min Length and Max Length may not be negative"); return; }
      const ON_NurbsCurve& nc = c.In(0).curve->raw();
      Fit fit{&nc, tol, ang, minl, maxl, {}, 100000, false};
      ON_SimpleArray<double> spans;
      const int span_count = nc.SpanCount();
      std::vector<double> knots;
      if (span_count > 0) {
        spans.SetCapacity(span_count + 1);
        spans.SetCount(span_count + 1);
        nc.GetSpanVector(spans.Array());
        for (int i = 0; i <= span_count; ++i) knots.push_back(spans[i]);
      } else {
        const ON_Interval dm = nc.Domain();
        knots = {dm.Min(), dm.Max()};
      }
      fit.ts.push_back(knots.front());
      for (size_t i = 0; i + 1 < knots.size(); ++i) fit.Split(knots[i], knots[i + 1], 0);
      if (fit.overflow) { c.Fail("Curve to Polyline: more than 100000 segments are needed"); return; }
      std::vector<Point3d> pts;
      for (double t : fit.ts) { const ON_3dPoint p = nc.PointAt(t); pts.push_back(Point3d(p.x, p.y, p.z)); }
      ON_Polyline pl;
      for (const Point3d& p : pts) pl.Append(p);
      ON_PolylineCurve pc(pl);
      kernel::NurbsCurve out;
      ON_NurbsCurve onc;
      pc.GetNurbForm(onc);
      out.raw() = onc;
      c.Out(0, Value::Curve(out));
      c.Out(1, Value::Integer(static_cast<long long>(pts.size()) - 1));
    };
    r.Add(d);
  }
}

}  // namespace

void RegisterSq11FlowNodes() {
  AddText();
  AddTextures();
  AddCurves();
}

}  // namespace dino8::flow
