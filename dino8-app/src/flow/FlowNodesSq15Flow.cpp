// Register-row nodes (squad "flow", fifteenth wave): calendar, colour, number, mesh and domain components. Every behaviour has a headless
// oracle in dino8-kernel/tests/extra/sq15_flow_*.cpp: a closed form, a published calendar fact or a separate re-derivation written in the
// test, never read back from this file. Where a description leaves a corner open, the choice made is stated in the node's description.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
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

// ------------------------------------------------------------------------------------------------------------------ calendar
// Days since 1970-01-01 of a proleptic Gregorian date (month 1..12), by the era method: eras of 400 years (146097 days).
long long DaysOf(long long y, int m, int d) {
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const long long yoe = y - era * 400;
  const long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
// The date of a day count, the inverse of DaysOf.
void CivilOf(long long z, long long& y, int& m, int& d) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const long long doe = z - era * 146097;
  const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long long mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = yoe + era * 400 + (m <= 2);
}
bool LeapYear(long long y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
int MonthDays(long long y, int m) {
  static const int len[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return m == 2 && LeapYear(y) ? 29 : len[m - 1];
}
bool Num(const std::string& s, size_t at, size_t n, int& out) {
  int v = 0;
  for (size_t i = 0; i < n; ++i) {
    const char ch = s[at + i];
    if (ch < '0' || ch > '9') return false;
    v = v * 10 + (ch - '0');
  }
  out = v;
  return true;
}
// YYYY-MM-DD or YYYY-MM-DDThh:mm:ss, every field a real calendar value, year 1 to 9999: seconds since 1970-01-01T00:00:00.
bool ReadDate(const std::string& s, long long& seconds) {
  int y, mo, d, hh = 0, mi = 0, ss = 0;
  if (s.size() != 10 && s.size() != 19) return false;
  if (!Num(s, 0, 4, y) || s[4] != '-' || !Num(s, 5, 2, mo) || s[7] != '-' || !Num(s, 8, 2, d)) return false;
  if (s.size() == 19 && (s[10] != 'T' || !Num(s, 11, 2, hh) || s[13] != ':' || !Num(s, 14, 2, mi) || s[16] != ':' || !Num(s, 17, 2, ss))) return false;
  if (y < 1 || mo < 1 || mo > 12 || d < 1 || d > MonthDays(y, mo) || hh > 23 || mi > 59 || ss > 59) return false;
  seconds = DaysOf(y, mo, d) * 86400LL + hh * 3600 + mi * 60 + ss;
  return true;
}
std::string DateString(long long seconds) {
  const long long days = seconds >= 0 ? seconds / 86400 : -((-seconds + 86399) / 86400);
  const long long rest = seconds - days * 86400;
  long long y; int m, d;
  CivilOf(days, y, m, d);
  char b[40];
  std::snprintf(b, sizeof b, "%04lld-%02d-%02dT%02d:%02d:%02d", y, m, d, static_cast<int>(rest / 3600), static_cast<int>(rest % 3600 / 60), static_cast<int>(rest % 60));
  return b;
}

// ------------------------------------------------------------------------------------------------------------------ domains
// Edge i of n equal divisions of [a, b]; the last edge is b itself (no rounding drift at the end).
double DivEdge(double a, double b, int i, int n) { return i >= n ? b : a + (b - a) * (static_cast<double>(i) / static_cast<double>(n)); }

void Emit(EvalContext& c, int port, const std::vector<int>& path, const Value& v) {
  if (static_cast<int>(c.outputs.size()) <= port) c.outputs.resize(static_cast<size_t>(port) + 1);
  c.outputs[static_cast<size_t>(port)].push_back({path, v});
}

}  // namespace

void RegisterSq15FlowNodes() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Deconstruct Date"; d.nick = "DeDate"; d.category = "Maths"; d.subcategory = "Time";
    d.description = "Takes a date apart into year, month, day, hour, minute and second, the weekday and the day of the year, in the proleptic Gregorian calendar. The date is ISO 8601 text, YYYY-MM-DD "
                    "(time 00:00:00) or YYYY-MM-DDThh:mm:ss, year 1 to 9999; anything that is not a real calendar date and time is flagged and gives no output. Weekday counts from 1 (Monday) to 7 (Sunday); "
                    "Day of Year counts from 1 (1 January) to 365, or 366 in a leap year.";
    d.inputs = {In("Date", Kind::Text, Access::Item, Value::Text("1970-01-01"))};
    d.outputs = {Out("Year", Kind::Integer), Out("Month", Kind::Integer), Out("Day", Kind::Integer), Out("Hour", Kind::Integer), Out("Minute", Kind::Integer),
                 Out("Second", Kind::Integer), Out("Weekday", Kind::Integer), Out("Day of Year", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      long long s;
      if (!ReadDate(c.Text(0), s)) { c.Fail("Not a date: write YYYY-MM-DD or YYYY-MM-DDThh:mm:ss with a real calendar date and time"); return; }
      const long long days = s >= 0 ? s / 86400 : -((-s + 86399) / 86400);
      const long long rest = s - days * 86400;
      long long y; int m, dd;
      CivilOf(days, y, m, dd);
      const long long wd = ((days + 3) % 7 + 7) % 7 + 1;  // 1970-01-01 (day 0) was a Thursday, 4
      c.Out(0, Value::Integer(y)); c.Out(1, Value::Integer(m)); c.Out(2, Value::Integer(dd));
      c.Out(3, Value::Integer(rest / 3600)); c.Out(4, Value::Integer(rest % 3600 / 60)); c.Out(5, Value::Integer(rest % 60));
      c.Out(6, Value::Integer(wd));
      c.Out(7, Value::Integer(days - DaysOf(y, 1, 1) + 1));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Date Range"; d.nick = "DateRng"; d.category = "Maths"; d.subcategory = "Time";
    d.description = "The dates from Start to End, one every Step days, both ends included when the step lands on them: Start, Start + Step, Start + 2 Step ... up to and including End. Start and End are ISO 8601 text, "
                    "YYYY-MM-DD or YYYY-MM-DDThh:mm:ss, and each date keeps the time of day of Start; the dates are given as YYYY-MM-DDThh:mm:ss. Step is a whole number of days, 1 to 4000000 (default 1). "
                    "An End before Start gives no dates (and a warning). More than 100000 dates, a bad date or a bad Step is flagged. Count is the number of dates.";
    d.inputs = {In("Start", Kind::Text, Access::Item, Value::Text("1970-01-01")), In("End", Kind::Text, Access::Item, Value::Text("1970-01-02")), In("Step", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Dates", Kind::Text), Out("Count", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      long long a, b;
      if (!ReadDate(c.Text(0), a) || !ReadDate(c.Text(1), b)) { c.Fail("Start and End must be dates written YYYY-MM-DD or YYYY-MM-DDThh:mm:ss"); return; }
      const double stepd = c.Num(2, 1);
      if (!std::isfinite(stepd) || stepd != std::floor(stepd) || stepd < 1 || stepd > 4e6) { c.Fail("Step must be a whole number of days, at least 1"); return; }
      const long long step = static_cast<long long>(stepd) * 86400LL;
      if (b < a) { c.Warn("End is before Start: no dates"); c.OutList(0, {}); c.Out(1, Value::Integer(0)); return; }
      const long long n = (b - a) / step + 1;
      if (n > 100000) { c.Fail("More than 100000 dates: use a larger Step"); return; }
      std::vector<Value> out;
      for (long long k = 0; k < n; ++k) out.push_back(Value::Text(DateString(a + k * step)));
      c.OutList(0, out);
      c.Out(1, Value::Integer(n));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Colour ARGB"; d.nick = "ARGB"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "A colour from alpha, red, green and blue channels, each from 0 to 255 (values outside are clamped); the colour keeps channel / 255 as its stored fraction, the alpha included. "
                    "Defaults are black, fully opaque (alpha 255).";
    d.inputs = {In("Alpha", Kind::Number, Access::Item, Value::Number(255)), In("Red", Kind::Number, Access::Item, Value::Number(0)),
                In("Green", Kind::Number, Access::Item, Value::Number(0)), In("Blue", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Colour", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      auto ch = [&](int i, double fb) { return static_cast<float>(std::clamp(c.Num(i, fb), 0.0, 255.0) / 255.0); };
      c.Out(0, Value::ColourV(Colour{ch(1, 0), ch(2, 0), ch(3, 0), ch(0, 255)}));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Split CMYK"; d.nick = "CMYK"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "Splits a colour into cyan, magenta, yellow and black fractions (0 to 1) by the plain device conversion: K = 1 - max(R, G, B), and C, M, Y = (1 - R - K) / (1 - K), (1 - G - K) / (1 - K), (1 - B - K) / (1 - K); "
                    "black (K = 1) has C = M = Y = 0. Channels are clamped to 0..1 first. The colour is recovered as R = (1 - C)(1 - K), and so on. Alpha is the colour's opacity from 0 to 1.";
    d.inputs = {In("Colour", Kind::Colour, Access::Item, Value::ColourV(Colour{0.f, 0.f, 0.f, 1.f}))};
    d.outputs = {Out("C", Kind::Number), Out("M", Kind::Number), Out("Y", Kind::Number), Out("K", Kind::Number), Out("Alpha", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Colour col;
      if (!c.In(0).AsColour(col)) { c.Fail("The input is not a colour"); return; }
      const double rr = std::clamp(static_cast<double>(col.r), 0.0, 1.0), gg = std::clamp(static_cast<double>(col.g), 0.0, 1.0), bb = std::clamp(static_cast<double>(col.b), 0.0, 1.0);
      const double k = 1.0 - std::max({rr, gg, bb});
      const double den = 1.0 - k;
      c.Out(0, Value::Number(den > 0 ? (1.0 - rr - k) / den : 0.0));
      c.Out(1, Value::Number(den > 0 ? (1.0 - gg - k) / den : 0.0));
      c.Out(2, Value::Number(den > 0 ? (1.0 - bb - k) / den : 0.0));
      c.Out(3, Value::Number(k));
      c.Out(4, Value::Number(col.a));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Power of 10"; d.nick = "10^x"; d.category = "Maths"; d.subcategory = "Polynomials";
    d.description = "Ten raised to a number: 10^x, for whole and fractional exponents (10^3 = 1000, 10^-2 = 0.01, 10^0.5 = the square root of 10). A result too large for a double (x above about 308.25) is flagged and gives no output; "
                    "one that underflows to 0 carries a warning. Not-a-number is flagged.";
    d.inputs = {In("Exponent", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const double x = c.Num(0);
      const double v = std::pow(10.0, x);
      if (std::isnan(x) || !std::isfinite(v)) { c.Fail("10 to this power does not fit a number"); return; }
      if (v == 0) c.Warn("10 to this power is smaller than the smallest number and was rounded to 0");
      c.Out(0, Value::Number(v));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Mesh Volume"; d.nick = "MVol"; d.category = "Mesh"; d.subcategory = "Analysis";
    d.description = "The volume and the centroid (centre of mass of uniform material) of a closed mesh, from the signed tetrahedra between its faces and a reference point (the divergence theorem); an n-gon is fanned from its first corner, "
                    "which is exact for flat faces. The mesh must be closed and consistently wound: every edge shared by exactly two faces that walk it in opposite directions, otherwise it is flagged and gives no output. "
                    "A mesh whose faces point inward gives its volume as a positive number and carries a warning. A mesh of zero volume is flagged.";
    d.inputs = {In("Mesh", Kind::Mesh)};
    d.outputs = {Out("Volume", Kind::Number), Out("Centroid", Kind::Point)};
    d.eval = [](EvalContext& c) {
      const kernel::Mesh* m = bl::MeshOf(c.In(0));
      if (!m) { c.Fail("Mesh Volume needs a mesh"); return; }
      const bl::MD md = bl::ReadMesh(m->raw());
      std::vector<std::vector<int>> rings;
      bool wire = false;
      if (!bl::PolygonRings(md, rings, wire) || rings.empty() || wire) { c.Fail("Mesh Volume needs a mesh made of faces only"); return; }
      std::map<std::pair<int, int>, int> dirs;
      for (const auto& ring : rings)
        for (size_t i = 0; i < ring.size(); ++i) ++dirs[{ring[i], ring[(i + 1) % ring.size()]}];
      for (const auto& kv : dirs)
        if (kv.second != 1 || dirs.count({kv.first.second, kv.first.first}) != 1) { c.Fail("The mesh is not closed: every edge must be shared by two faces that walk it in opposite directions"); return; }
      const Point3d ref = md.v[static_cast<size_t>(rings[0][0])];
      double vol = 0, cx = 0, cy = 0, cz = 0;
      for (const auto& ring : rings) {
        const Point3d& p0 = md.v[static_cast<size_t>(ring[0])];
        for (size_t i = 1; i + 1 < ring.size(); ++i) {
          const Point3d& p1 = md.v[static_cast<size_t>(ring[i])];
          const Point3d& p2 = md.v[static_cast<size_t>(ring[i + 1])];
          const Vector3d a(p0.x - ref.x, p0.y - ref.y, p0.z - ref.z), b(p1.x - ref.x, p1.y - ref.y, p1.z - ref.z), e(p2.x - ref.x, p2.y - ref.y, p2.z - ref.z);
          const double t = (a.x * (b.y * e.z - b.z * e.y) - a.y * (b.x * e.z - b.z * e.x) + a.z * (b.x * e.y - b.y * e.x)) / 6.0;
          vol += t;
          cx += t * (a.x + b.x + e.x) / 4.0; cy += t * (a.y + b.y + e.y) / 4.0; cz += t * (a.z + b.z + e.z) / 4.0;
        }
      }
      if (!(std::fabs(vol) > 1e-300)) { c.Fail("The mesh has no volume"); return; }
      if (vol < 0) c.Warn("The faces point inward: the volume is given as a positive number");
      c.Out(0, Value::Number(std::fabs(vol)));
      c.Out(1, Value::Point(Point3d(ref.x + cx / vol, ref.y + cy / vol, ref.z + cz / vol)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Divide Domain2"; d.nick = "Div2"; d.category = "Maths"; d.subcategory = "Domain";
    d.description = "Divides a two-dimensional domain (U from U Min to U Max, V from V Min to V Max) into U Count by V Count equal cells. Each output lists one bound of the cells: the lower and upper U and V of every cell. "
                    "The cells of one V row (increasing V) are one branch {row} (row 0 first), in order of increasing U within it, so 3 by 2 cells give branches {0} and {1} of 3 cells each. "
                    "A reversed domain (minimum above maximum) is divided the same way, running backwards. Each count must be 1 to 1000, otherwise it is flagged and gives no output.";
    d.inputs = {In("U Min", Kind::Number, Access::Item, Value::Number(0)), In("U Max", Kind::Number, Access::Item, Value::Number(1)), In("V Min", Kind::Number, Access::Item, Value::Number(0)),
                In("V Max", Kind::Number, Access::Item, Value::Number(1)), In("U Count", Kind::Integer, Access::Item, Value::Integer(10)), In("V Count", Kind::Integer, Access::Item, Value::Integer(10))};
    d.outputs = {Out("Cell U Min", Kind::Number), Out("Cell U Max", Kind::Number), Out("Cell V Min", Kind::Number), Out("Cell V Max", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const double u0 = c.Num(0), u1 = c.Num(1), v0 = c.Num(2), v1 = c.Num(3);
      const int nu = c.Int(4, 10), nv = c.Int(5, 10);
      if (nu < 1 || nu > 1000 || nv < 1 || nv > 1000) { c.Fail("U Count and V Count must each be 1 to 1000"); return; }
      if (!std::isfinite(u0) || !std::isfinite(u1) || !std::isfinite(v0) || !std::isfinite(v1)) { c.Fail("The domain bounds must be finite numbers"); return; }
      for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i) {
          const std::vector<int> p = {j};
          Emit(c, 0, p, Value::Number(DivEdge(u0, u1, i, nu)));
          Emit(c, 1, p, Value::Number(DivEdge(u0, u1, i + 1, nu)));
          Emit(c, 2, p, Value::Number(DivEdge(v0, v1, j, nv)));
          Emit(c, 3, p, Value::Number(DivEdge(v0, v1, j + 1, nv)));
        }
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Number"; d.nick = "Num"; d.category = "Params"; d.subcategory = "Primitive";
    d.description = "A floating point number parameter. A typed number passes on unchanged to the last bit of a double, also after the graph is saved and opened again (1/3 stays 1/3). A whole number or a true/false value is widened to its value (1 or 0); "
                    "text is read as a decimal number with an optional sign, fraction and exponent (' -2.5e3 ' is -2500; surrounding spaces are fine), and text that is not wholly a number (12abc, empty text, hexadecimal, inf, nan) is flagged. "
                    "Infinity and not-a-number are flagged (they cannot be saved), and so is any other kind of value.";
    d.inputs = {In("Number", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Number", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const Value& v = c.In(0);
      double x = 0;
      if (v.kind == Kind::Number || v.kind == Kind::Integer || v.kind == Kind::Boolean) x = v.num;
      else if (v.kind == Kind::Text) {
        const std::string& t = v.text;
        size_t a = 0, b = t.size();
        while (a < b && t[a] == ' ') ++a;
        while (b > a && t[b - 1] == ' ') --b;
        bool plain = a < b;
        for (size_t i = a; i < b; ++i) {
          const char ch = t[i];
          if (!((ch >= '0' && ch <= '9') || ch == '+' || ch == '-' || ch == '.' || ch == 'e' || ch == 'E')) plain = false;
        }
        const std::string core = t.substr(a, b - a);
        char* end = nullptr;
        x = plain ? std::strtod(core.c_str(), &end) : 0.0;
        if (!plain || end != core.c_str() + core.size()) { c.Fail("The text is not a number"); return; }
      } else { c.Fail("Number needs a number, a whole number, a true/false value or text"); return; }
      if (!std::isfinite(x)) { c.Fail("The number is infinite or not a number"); return; }
      c.Out(0, Value::Number(x));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Populate 2D"; d.nick = "Pop2D"; d.category = "Vector"; d.subcategory = "Grid";
    d.description = "Random points in a rectangle of the XY plane (z = 0), uniformly spread, the same points for the same Seed: point k takes two numbers from the 64-bit Mersenne Twister (std::mt19937_64) started with Seed, "
                    "the first for x and the second for y, each as (the top 53 bits of the draw) / 2^53 in [0, 1) and placed at Min + that fraction x (Max - Min). Every point lies inside [Min, Max) of its axis "
                    "(a reversed range gives the same area from the other end). Count points, 0 to 100000, anything else is flagged; Seed is a whole number from 0.";
    d.inputs = {In("X Min", Kind::Number, Access::Item, Value::Number(0)), In("X Max", Kind::Number, Access::Item, Value::Number(10)), In("Y Min", Kind::Number, Access::Item, Value::Number(0)),
                In("Y Max", Kind::Number, Access::Item, Value::Number(10)), In("Count", Kind::Integer, Access::Item, Value::Integer(100)), In("Seed", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Points", Kind::Point)};
    d.eval = [](EvalContext& c) {
      const double x0 = c.Num(0), x1 = c.Num(1), y0 = c.Num(2), y1 = c.Num(3);
      const double cnt = c.Num(4, 100), seed = c.Num(5, 1);
      if (!std::isfinite(x0) || !std::isfinite(x1) || !std::isfinite(y0) || !std::isfinite(y1)) { c.Fail("The region bounds must be finite numbers"); return; }
      if (!(cnt >= 0 && cnt <= 100000) || cnt != std::floor(cnt)) { c.Fail("Count must be a whole number from 0 to 100000"); return; }
      if (!(seed >= 0 && seed <= 9e15) || seed != std::floor(seed)) { c.Fail("Seed must be a whole number from 0"); return; }
      std::mt19937_64 rng(static_cast<unsigned long long>(seed));
      std::vector<Value> pts;
      for (long long k = 0; k < static_cast<long long>(cnt); ++k) {
        const double fx = static_cast<double>(rng() >> 11) / 9007199254740992.0;
        const double fy = static_cast<double>(rng() >> 11) / 9007199254740992.0;
        pts.push_back(Value::Point(Point3d(x0 + fx * (x1 - x0), y0 + fy * (y1 - y0), 0.0)));
      }
      c.OutList(0, pts);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Length Domain"; d.nick = "LenDom"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "The length of the part of a curve between two of its parameters, measured along the curve to a tolerance of 1e-10. Domain Start and Domain End are curve parameters (empty means the curve's own start and end); "
                    "a value outside the curve's domain is moved to the nearest end, and a reversed domain (start above end) is the same part. A domain of zero width has length 0.";
    d.inputs = {In("Curve", Kind::Curve), In("Domain Start", Kind::Number, Access::Item, Value::Null(), true), In("Domain End", Kind::Number, Access::Item, Value::Null(), true)};
    d.outputs = {Out("Length", Kind::Number)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Length Domain needs a curve"); return; }
      kernel::NurbsCurve crv = *c.In(0).curve;
      const kernel::Interval dm = crv.Domain();
      double a = c.Has(1) ? c.Num(1) : dm.min, b = c.Has(2) ? c.Num(2) : dm.max;
      if (std::isnan(a) || std::isnan(b)) { c.Fail("The domain must be numbers"); return; }
      a = std::clamp(a, dm.min, dm.max); b = std::clamp(b, dm.min, dm.max);
      if (a > b) std::swap(a, b);
      if (!(b > a)) { c.Out(0, Value::Number(0)); return; }
      if (a > dm.min || b < dm.max) {
        if (crv.Trim(a, b) == kernel::Result::Failed) { c.Fail("The curve could not be cut to that domain"); return; }
      }
      c.Out(0, Value::Number(crv.LengthToTolerance(1e-10)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Clamp"; d.nick = "Clamp"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Limits a number to a range. Clamp Type 0 (Min Max) gives min(max(Value, Min), Max): a number below Min becomes Min, one above Max becomes Max, the bounds themselves pass; if Min is above Max the result is Max. "
                    "Clamp Type 1 (Range) first puts the two bounds in order (the smaller one is the lower bound), so a reversed range works like the same range the right way round. Any other type, and not-a-number, are flagged. "
                    "Defaults: Value 1, Min 0, Max 1, type 0.";
    d.inputs = {In("Value", Kind::Number, Access::Item, Value::Number(1)), In("Min", Kind::Number, Access::Item, Value::Number(0)), In("Max", Kind::Number, Access::Item, Value::Number(1)),
                In("Clamp Type", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const double v = c.Num(0), lo = c.Num(1), hi = c.Num(2);
      const int type = c.Int(3, 0);
      if (std::isnan(v) || std::isnan(lo) || std::isnan(hi)) { c.Fail("Clamp needs numbers, not NaN"); return; }
      if (type != 0 && type != 1) { c.Fail("Clamp Type must be 0 (Min Max) or 1 (Range)"); return; }
      const double a = type == 1 ? std::min(lo, hi) : lo, b = type == 1 ? std::max(lo, hi) : hi;
      c.Out(0, Value::Number(std::min(std::max(v, a), b)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Integer"; d.nick = "Int"; d.category = bl::kCat; d.subcategory = "Input";
    d.description = "A constant whole number: the typed number rounded to the nearest whole number (halves away from zero: 2.5 is 3, -2.5 is -3), kept within the 32-bit range -2147483648 to 2147483647 (a number beyond it becomes the nearest bound). "
                    "Infinity and not-a-number are flagged. The default is 0.";
    d.inputs = {In("Integer", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Integer", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      double x;
      if (!c.In(0).AsNumber(x) || !std::isfinite(x)) { c.Fail("The value is not a finite number"); return; }
      x = std::clamp(x, -2147483648.0, 2147483647.0);
      c.Out(0, Value::Integer(std::llround(x)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Value"; d.nick = "Val"; d.category = bl::kCat; d.subcategory = "Input";
    d.description = "A constant number: the typed number passes on unchanged to the last bit of a double, also after the graph is saved and opened again. A whole number or true/false is widened, text that is wholly a number is read, "
                    "anything else, infinity and not-a-number are flagged. The default is 0.5.";
    d.inputs = {In("Value", Kind::Number, Access::Item, Value::Number(0.5))};
    d.outputs = {Out("Value", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const NodeDef* number = Registry::Get().Find("Number");
      if (number) number->eval(c);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Is Linear"; d.nick = "IsLin"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "True when the whole curve lies within Tolerance (default 1e-6) of the straight line through its two end points: a line, or a polyline or spline whose points are all on that line (a bump of height h is linear for Tolerance at least h and not below it). "
                    "A closed curve and any curve whose ends coincide have no such line and give False, as do arcs and circles. A tolerance below 1e-12 is taken as 1e-12; no curve is flagged.";
    d.inputs = {In("Curve", Kind::Curve), In("Tolerance", Kind::Number, Access::Item, Value::Number(1e-6))};
    d.outputs = {Out("Linear", Kind::Boolean)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Is Linear needs a curve"); return; }
      const double tol = c.Num(1, 1e-6);
      if (std::isnan(tol)) { c.Fail("The tolerance must be a number"); return; }
      c.Out(0, Value::Boolean(c.In(0).curve->IsLinear(std::max(tol, 1e-12))));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Is Periodic"; d.nick = "IsPer"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "True when the curve is periodic: closed (its end meets its start) and smooth across the seam, that is the tangent at the end points the same way as the tangent at the start, to 1e-6 radians. "
                    "A circle, an ellipse and a smooth closed spline are periodic; a rectangle, a polygon and a closed curve with a corner at its seam are closed but not periodic; an open curve is not periodic. A missing curve is flagged.";
    d.inputs = {In("Curve", Kind::Curve)};
    d.outputs = {Out("Periodic", Kind::Boolean)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Is Periodic needs a curve"); return; }
      const kernel::NurbsCurve& k = *c.In(0).curve;
      bool smooth = false;
      if (k.IsClosed()) {
        const kernel::Interval dm = k.Domain();
        // TangentAt returns a unit vector, or the zero vector where the curve has no tangent (a degenerate point): above one half is a tangent.
        const Vector3d ta = k.TangentAt(dm.min), tb = k.TangentAt(dm.max);
        smooth = ta.Length() > 0.5 && tb.Length() > 0.5 && std::atan2(ON_CrossProduct(ta, tb).Length(), ON_DotProduct(ta, tb)) < 1e-6;
      }
      c.Out(0, Value::Boolean(smooth));
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
