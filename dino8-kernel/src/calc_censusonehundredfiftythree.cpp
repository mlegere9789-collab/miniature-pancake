#include "dino8/kernel/calc_censusonehundredfiftythree.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <utility>

namespace dino8::kernel::calc_censusonehundredfiftythree {

namespace {
const double kMaxColor = 4294967295.0;

std::string Show(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.15g", v);
  double back = 0;
  if (std::sscanf(b, "%lf", &back) == 1 && back == v) return b;
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

std::string Count(const char* what, std::size_t want, std::size_t got) {
  return std::string(what) + " needs " + std::to_string(want) + " numbers, got " + std::to_string(got);
}

// The numbers of in from index at, three at a time, must be finite.
std::string Finite3(const Vec& in, std::size_t at, std::size_t n, const char* what) {
  for (std::size_t i = at; i < at + n; ++i)
    if (!std::isfinite(in[i])) return std::string(what) + " must be finite numbers, got " + Show(in[i]);
  return "";
}

std::string Whole(double v, double lo, double hi, const char* what) {
  if (!std::isfinite(v) || v != std::floor(v)) return std::string(what) + " must be a whole number, got " + Show(v);
  if (v < lo || v > hi) return std::string(what) + " must be " + Show(lo) + " to " + Show(hi) + ", got " + Show(v);
  return "";
}

std::string Axis(const Vec& in, Vec& out, double x, double y, double z) {
  if (!in.empty()) return Count("an axis vector", 0, in.size());
  out = {x, y, z};
  return "";
}

std::string World(const Vec& in, Vec& out, const double* xa, const double* ya) {
  if (!in.empty() && in.size() != 3) return "a plane origin needs 3 numbers, got " + std::to_string(in.size());
  std::string m = Finite3(in, 0, in.size(), "the origin");
  if (!m.empty()) return m;
  Vec r = in.empty() ? Vec{0, 0, 0} : in;
  r.insert(r.end(), xa, xa + 3);
  r.insert(r.end(), ya, ya + 3);
  r.push_back(xa[1] * ya[2] - xa[2] * ya[1]);
  r.push_back(xa[2] * ya[0] - xa[0] * ya[2]);
  r.push_back(xa[0] * ya[1] - xa[1] * ya[0]);
  out = r;
  return "";
}

std::string Corner(const Vec& in, Vec& out, bool high) {
  if (in.empty() || in.size() % 3 != 0) return "a point list needs 3 numbers per point and at least one point, got " + std::to_string(in.size()) + " numbers";
  std::string m = Finite3(in, 0, in.size(), "a point");
  if (!m.empty()) return m;
  Vec r(in.begin(), in.begin() + 3);
  for (std::size_t i = 3; i < in.size(); ++i) {
    double& c = r[i % 3];
    if (high ? in[i] > c : in[i] < c) c = in[i];
  }
  out = r;
  return "";
}

std::string ArgbOf(double v, const char* what, std::uint32_t& argb) {
  if (!std::isfinite(v) || v != std::floor(v)) return std::string(what) + " must be a whole number, got " + Show(v);
  if (v < 0 || v > kMaxColor) return std::string(what) + " must be 0 to 4294967295, got " + Show(v);
  argb = static_cast<std::uint32_t>(v);
  return "";
}

std::string OneColor(const Vec& in, std::uint32_t& argb) {
  if (in.size() != 1) return Count("a colour", 1, in.size());
  return ArgbOf(in[0], "the colour", argb);
}

std::string Channel(const Vec& in, Vec& out, int shift) {
  std::uint32_t c = 0;
  std::string m = OneColor(in, c);
  if (!m.empty()) return m;
  out = {static_cast<double>((c >> shift) & 255u)};
  return "";
}

void Rgb(std::uint32_t c, int& lo, int& hi) {
  const int r = static_cast<int>((c >> 16) & 255u), g = static_cast<int>((c >> 8) & 255u), b = static_cast<int>(c & 255u);
  lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
  hi = r > g ? (r > b ? r : b) : (g > b ? g : b);
}

double Len3(double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); }

std::string Mesh(const Vec& in, std::size_t& nv, std::size_t& nt) {
  if (in.size() < 2) return Count("a solid", 2, in.size());
  std::string m = Whole(in[0], 4, 10000, "the vertex count");
  if (!m.empty()) return m;
  m = Whole(in[1], 4, 20000, "the triangle count");
  if (!m.empty()) return m;
  nv = static_cast<std::size_t>(in[0]);
  nt = static_cast<std::size_t>(in[1]);
  if (in.size() != 2 + 3 * nv + 3 * nt) return "a solid of " + std::to_string(nv) + " vertices and " + std::to_string(nt) + " triangles needs " + std::to_string(2 + 3 * nv + 3 * nt) + " numbers, got " + std::to_string(in.size());
  m = Finite3(in, 2, 3 * nv, "a vertex");
  if (!m.empty()) return m;
  std::map<std::pair<int, int>, int> edges;
  for (std::size_t t = 0; t < nt; ++t) {
    int v[3];
    for (int k = 0; k < 3; ++k) {
      const double d = in[2 + 3 * nv + 3 * t + k];
      m = Whole(d, 0, static_cast<double>(nv - 1), "a vertex index");
      if (!m.empty()) return m;
      v[k] = static_cast<int>(d);
    }
    if (v[0] == v[1] || v[1] == v[2] || v[0] == v[2]) return "triangle " + std::to_string(t) + " uses a vertex twice";
    for (int k = 0; k < 3; ++k) {
      int& n = edges[{v[k], v[(k + 1) % 3]}];
      if (++n > 1) return "edge " + std::to_string(v[k]) + " to " + std::to_string(v[(k + 1) % 3]) + " is used twice in the same direction";
    }
  }
  for (const auto& e : edges)
    if (edges.find({e.first.second, e.first.first}) == edges.end()) return "edge " + std::to_string(e.first.first) + " to " + std::to_string(e.first.second) + " has no opposite edge, the surface is not closed";
  return "";
}

// Signed volume and the volume-weighted sum of tetrahedron centroids (times 4) of a checked mesh.
void Integrate(const Vec& in, std::size_t nv, std::size_t nt, double& vol, double c4[3]) {
  vol = 0;
  c4[0] = c4[1] = c4[2] = 0;
  for (std::size_t t = 0; t < nt; ++t) {
    const double* p[3];
    for (int k = 0; k < 3; ++k) p[k] = &in[2 + 3 * static_cast<std::size_t>(in[2 + 3 * nv + 3 * t + k])];
    const double det = p[0][0] * (p[1][1] * p[2][2] - p[1][2] * p[2][1]) - p[0][1] * (p[1][0] * p[2][2] - p[1][2] * p[2][0]) + p[0][2] * (p[1][0] * p[2][1] - p[1][1] * p[2][0]);
    vol += det / 6;
    for (int a = 0; a < 3; ++a) c4[a] += det / 6 * (p[0][a] + p[1][a] + p[2][a]);
  }
}

std::string Points(const Vec& in, std::size_t& n) {
  if (in.size() < 6 || in.size() % 3 != 0) return "a polyline needs 3 numbers per point and at least 2 points, got " + std::to_string(in.size()) + " numbers";
  n = in.size() / 3;
  return Finite3(in, 0, in.size(), "a point");
}
}  // namespace

std::string XAxis(const Vec& in, Vec& out) { return Axis(in, out, 1, 0, 0); }
std::string YAxis(const Vec& in, Vec& out) { return Axis(in, out, 0, 1, 0); }
std::string ZAxis(const Vec& in, Vec& out) { return Axis(in, out, 0, 0, 1); }

std::string VectorSubtract(const Vec& in, Vec& out) {
  if (in.size() != 6) return Count("a vector difference", 6, in.size());
  std::string m = Finite3(in, 0, 6, "a vector");
  if (!m.empty()) return m;
  out = {in[0] - in[3], in[1] - in[4], in[2] - in[5]};
  return "";
}

std::string PlaneXY(const Vec& in, Vec& out) {
  static const double x[3] = {1, 0, 0}, y[3] = {0, 1, 0};
  return World(in, out, x, y);
}
std::string PlaneXZ(const Vec& in, Vec& out) {
  static const double x[3] = {1, 0, 0}, y[3] = {0, 0, 1};
  return World(in, out, x, y);
}
std::string PlaneYZ(const Vec& in, Vec& out) {
  static const double x[3] = {0, 1, 0}, y[3] = {0, 0, 1};
  return World(in, out, x, y);
}

std::string BoundingBoxMin(const Vec& in, Vec& out) { return Corner(in, out, false); }
std::string BoundingBoxMax(const Vec& in, Vec& out) { return Corner(in, out, true); }

std::string ColorAlpha(const Vec& in, Vec& out) { return Channel(in, out, 24); }
std::string ColorRed(const Vec& in, Vec& out) { return Channel(in, out, 16); }
std::string ColorGreen(const Vec& in, Vec& out) { return Channel(in, out, 8); }
std::string ColorBlue(const Vec& in, Vec& out) { return Channel(in, out, 0); }

std::string ColorBrightness(const Vec& in, Vec& out) {
  std::uint32_t c = 0;
  std::string m = OneColor(in, c);
  if (!m.empty()) return m;
  int lo = 0, hi = 0;
  Rgb(c, lo, hi);
  out = {(hi + lo) / 510.0};
  return "";
}

std::string ColorSaturation(const Vec& in, Vec& out) {
  std::uint32_t c = 0;
  std::string m = OneColor(in, c);
  if (!m.empty()) return m;
  int lo = 0, hi = 0;
  Rgb(c, lo, hi);
  const int sum = hi + lo;
  const int span = hi - lo;
  out = {span == 0 ? 0.0 : static_cast<double>(span) / (255 - (sum > 255 ? sum - 255 : 255 - sum))};
  return "";
}

std::string ColorComponents(const Vec& in, Vec& out) {
  std::uint32_t c = 0;
  std::string m = OneColor(in, c);
  if (!m.empty()) return m;
  out = {static_cast<double>(c >> 24), static_cast<double>((c >> 16) & 255u), static_cast<double>((c >> 8) & 255u), static_cast<double>(c & 255u)};
  return "";
}

std::string ColorAtParameter(const Vec& in, Vec& out) {
  if (in.size() < 2) return Count("a colour range sample", 2, in.size());
  if (!std::isfinite(in[0])) return "the parameter must be a finite number, got " + Show(in[0]);
  std::string m = Whole(in[1], 2, 32, "the stop count");
  if (!m.empty()) return m;
  const std::size_t n = static_cast<std::size_t>(in[1]);
  if (in.size() != 2 + 2 * n) return "a range of " + std::to_string(n) + " stops needs " + std::to_string(2 + 2 * n) + " numbers, got " + std::to_string(in.size());
  std::uint32_t col[32];
  for (std::size_t i = 0; i < n; ++i) {
    const double p = in[2 + 2 * i];
    if (!std::isfinite(p) || p < 0 || p > 1) return "stop parameter " + std::to_string(i) + " must be 0 to 1, got " + Show(p);
    if (i > 0 && !(p > in[2 + 2 * (i - 1)])) return "stop parameters must increase, got " + Show(p) + " after " + Show(in[2 + 2 * (i - 1)]);
    m = ArgbOf(in[3 + 2 * i], "a stop colour", col[i]);
    if (!m.empty()) return m;
  }
  double t = in[0];
  const double first = in[2], last = in[2 + 2 * (n - 1)];
  if (t < first) t = first;
  if (t > last) t = last;
  std::size_t k = 0;
  while (k + 2 < n && t > in[2 + 2 * (k + 1)]) ++k;
  const double p0 = in[2 + 2 * k], p1 = in[2 + 2 * (k + 1)];
  const double u = (t - p0) / (p1 - p0);
  std::uint32_t r = 0;
  for (int shift = 24; shift >= 0; shift -= 8) {
    const double a = static_cast<double>((col[k] >> shift) & 255u), b = static_cast<double>((col[k + 1] >> shift) & 255u);
    r = (r << 8) | static_cast<std::uint32_t>(std::floor(a + (b - a) * u + 0.5));
  }
  out = {static_cast<double>(r)};
  return "";
}

std::string SolidVolume(const Vec& in, Vec& out) {
  std::size_t nv = 0, nt = 0;
  std::string m = Mesh(in, nv, nt);
  if (!m.empty()) return m;
  double vol = 0, c4[3];
  Integrate(in, nv, nt, vol, c4);
  out = {std::fabs(vol)};
  return "";
}

std::string SolidCentroid(const Vec& in, Vec& out) {
  std::size_t nv = 0, nt = 0;
  std::string m = Mesh(in, nv, nt);
  if (!m.empty()) return m;
  double vol = 0, c4[3];
  Integrate(in, nv, nt, vol, c4);
  if (vol == 0) return "the solid has no volume";
  out = {c4[0] / vol / 4, c4[1] / vol / 4, c4[2] / vol / 4};
  return "";
}

std::string DistancePointSegment(const Vec& in, Vec& out) {
  if (in.size() != 9) return Count("a point and a segment", 9, in.size());
  std::string m = Finite3(in, 0, 9, "a coordinate");
  if (!m.empty()) return m;
  const double dx = in[6] - in[3], dy = in[7] - in[4], dz = in[8] - in[5];
  const double len2 = dx * dx + dy * dy + dz * dz;
  double t = 0;
  if (len2 > 0) {
    t = ((in[0] - in[3]) * dx + (in[1] - in[4]) * dy + (in[2] - in[5]) * dz) / len2;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
  }
  out = {Len3(in[0] - (in[3] + t * dx), in[1] - (in[4] + t * dy), in[2] - (in[5] + t * dz))};
  return "";
}

std::string PolylineIsClosed(const Vec& in, Vec& out) {
  std::size_t n = 0;
  std::string m = Points(in, n);
  if (!m.empty()) return m;
  const std::size_t e = 3 * (n - 1);
  const double gap = Len3(in[e] - in[0], in[e + 1] - in[1], in[e + 2] - in[2]);
  out = {n >= 3 && gap <= 1e-9 ? 1.0 : 0.0};
  return "";
}

std::string PolylineDivideEqually(const Vec& in, Vec& out) {
  if (in.empty()) return Count("a division", 7, 0);
  std::string m = Whole(in[0], 1, 1000, "the part count");
  if (!m.empty()) return m;
  const Vec pts(in.begin() + 1, in.end());
  std::size_t n = 0;
  m = Points(pts, n);
  if (!m.empty()) return m;
  const std::size_t parts = static_cast<std::size_t>(in[0]);
  std::vector<double> cum(n, 0.0);
  for (std::size_t i = 1; i < n; ++i)
    cum[i] = cum[i - 1] + Len3(pts[3 * i] - pts[3 * i - 3], pts[3 * i + 1] - pts[3 * i - 2], pts[3 * i + 2] - pts[3 * i - 1]);
  const double total = cum[n - 1];
  if (!(total > 0)) return "the polyline has no length";
  Vec r;
  std::size_t seg = 0;
  for (std::size_t j = 0; j <= parts; ++j) {
    if (j == parts) {
      r.insert(r.end(), pts.end() - 3, pts.end());
      break;
    }
    const double s = total * static_cast<double>(j) / static_cast<double>(parts);
    while (seg + 2 < n && s >= cum[seg + 1]) ++seg;
    const double span = cum[seg + 1] - cum[seg];
    const double u = (s - cum[seg]) / span;
    for (std::size_t a = 0; a < 3; ++a) r.push_back(pts[3 * seg + a] + u * (pts[3 * seg + 3 + a] - pts[3 * seg + a]));
  }
  out = r;
  return "";
}

std::string PointsAlmostEqual(const Vec& in, Vec& out) {
  if (in.size() != 7) return Count("two points and a tolerance", 7, in.size());
  std::string m = Finite3(in, 0, 6, "a point");
  if (!m.empty()) return m;
  if (!std::isfinite(in[6]) || in[6] < 0) return "the tolerance must be a finite number of 0 or more, got " + Show(in[6]);
  out = {Len3(in[0] - in[3], in[1] - in[4], in[2] - in[5]) <= in[6] ? 1.0 : 0.0};
  return "";
}

std::string RoundInt(const Vec& in, Vec& out) {
  if (in.size() != 1) return Count("a number to round", 1, in.size());
  if (!std::isfinite(in[0])) return "the number must be finite, got " + Show(in[0]);
  if (std::fabs(in[0]) > 9007199254740991.0) return "the number must be within 9007199254740991 of zero, got " + Show(in[0]);
  out = {std::round(in[0])};
  return "";
}

std::string StrLen(const std::string& s, double& out) {
  out = static_cast<double>(s.size());
  return "";
}

std::string StrStr(const std::string& haystack, const std::string& needle, double& out) {
  if (needle.empty()) return "the text to find must not be empty";
  const std::size_t at = haystack.find(needle);
  out = at == std::string::npos ? 0.0 : static_cast<double>(at + 1);
  return "";
}

std::string StrSub(const std::string& s, double first, double count, std::string& out) {
  std::string m = Whole(first, 1, 2147483647, "the first position");
  if (!m.empty()) return m;
  m = Whole(count, 0, 2147483647, "the length");
  if (!m.empty()) return m;
  const std::size_t from = static_cast<std::size_t>(first) - 1;
  out = from >= s.size() ? std::string() : s.substr(from, static_cast<std::size_t>(count));
  return "";
}

}  // namespace dino8::kernel::calc_censusonehundredfiftythree
