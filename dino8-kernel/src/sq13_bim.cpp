#include "dino8/kernel/sq13_bim.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numeric>
#include <string>

#include "dino8/kernel/forma_solar.h"

namespace dino8 {
namespace kernel {
namespace sq13bim {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

// ------------------------------------------------------------------------------------------------------------------------------
double FrictionFactor(double re, double rr) {
  if (!(re > 0)) return 0.0;
  const auto swamee = [rr](double r) {
    const double t = std::log10(rr / 3.7 + 5.74 / std::pow(r, 0.9));
    return 0.25 / (t * t);
  };
  if (re <= 2300.0) return 64.0 / re;
  if (re >= 4000.0) return swamee(re);
  const double f0 = 64.0 / 2300.0, f1 = swamee(4000.0);
  return f0 + (re - 2300.0) / (4000.0 - 2300.0) * (f1 - f0);
}

double Velocity(const Run& r) {
  if (!(r.diameter > 0)) return 0.0;
  return 4.0 * r.flow / (kPi * r.diameter * r.diameter);
}

double RunPressureDrop(const Fluid& f, const Run& r) {
  if (!(r.diameter > 0)) return 0.0;
  const double v = std::fabs(Velocity(r));
  const double re = f.rho * v * r.diameter / f.mu;
  const double fr = FrictionFactor(re, r.roughness / r.diameter);
  return (fr * r.length / r.diameter + r.kMinor) * f.rho * v * v / 2.0;
}

CriticalPathResult CriticalPath(const Fluid& f, const std::vector<NetEdge>& edges, int nodeCount, int start) {
  CriticalPathResult out;
  out.nodePressureDrop.assign(nodeCount > 0 ? nodeCount : 0, 0.0);
  if (start < 0 || start >= nodeCount) {
    out.error = "start node out of range";
    return out;
  }
  std::vector<std::vector<int>> outgoing(nodeCount);
  for (size_t i = 0; i < edges.size(); ++i) {
    const NetEdge& e = edges[i];
    if (e.from < 0 || e.from >= nodeCount || e.to < 0 || e.to >= nodeCount) {
      out.error = "edge node out of range";
      return out;
    }
    outgoing[e.from].push_back(static_cast<int>(i));
  }
  std::vector<int> parentEdge(nodeCount, -1);
  std::vector<char> seen(nodeCount, 0);
  std::vector<int> stack{start};
  seen[start] = 1;
  int reachedEdges = 0;
  while (!stack.empty()) {
    const int n = stack.back();
    stack.pop_back();
    for (int ei : outgoing[n]) {
      const NetEdge& e = edges[ei];
      if (seen[e.to]) {
        out.error = "loop in the network";
        return out;
      }
      seen[e.to] = 1;
      parentEdge[e.to] = ei;
      out.nodePressureDrop[e.to] = out.nodePressureDrop[n] + RunPressureDrop(f, e.run);
      ++reachedEdges;
      stack.push_back(e.to);
    }
  }
  if (reachedEdges != static_cast<int>(edges.size())) {
    out.error = "an edge is not reachable from the start";
    return out;
  }
  double best = -1.0;
  int bestLeaf = -1;
  for (int n = 0; n < nodeCount; ++n) {
    if (!seen[n] || n == start || !outgoing[n].empty()) continue;
    if (out.nodePressureDrop[n] > best) {
      best = out.nodePressureDrop[n];
      bestLeaf = n;
    }
  }
  out.ok = true;
  if (bestLeaf < 0) return out;
  out.totalDrop = best;
  out.leaf = bestLeaf;
  for (int n = bestLeaf; n != start; n = edges[parentEdge[n]].from) out.edges.push_back(parentEdge[n]);
  std::reverse(out.edges.begin(), out.edges.end());
  return out;
}

AccumulatedFlows AccumulateFlows(const std::vector<NetEdge>& edges, const std::vector<double>& nodeDemand, int start) {
  AccumulatedFlows out;
  const int n = static_cast<int>(nodeDemand.size());
  out.edgeFlow.assign(edges.size(), 0.0);
  out.edgeVelocity.assign(edges.size(), 0.0);
  if (start < 0 || start >= n) {
    out.error = "start node out of range";
    return out;
  }
  std::vector<std::vector<int>> adj(n);
  for (size_t i = 0; i < edges.size(); ++i) {
    const NetEdge& e = edges[i];
    if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n) {
      out.error = "edge node out of range";
      return out;
    }
    adj[e.from].push_back(static_cast<int>(i));
    adj[e.to].push_back(static_cast<int>(i));
  }
  std::vector<int> parentEdge(n, -1), order;
  std::vector<char> seen(n, 0), usedEdge(edges.size(), 0);
  std::vector<int> queue{start};
  seen[start] = 1;
  for (size_t qi = 0; qi < queue.size(); ++qi) {
    const int u = queue[qi];
    order.push_back(u);
    for (int ei : adj[u]) {
      if (usedEdge[ei]) continue;
      usedEdge[ei] = 1;
      const NetEdge& e = edges[ei];
      const int v = (e.from == u) ? e.to : e.from;
      if (seen[v]) {
        out.loopEdges.push_back(ei);
        continue;
      }
      seen[v] = 1;
      parentEdge[v] = ei;
      queue.push_back(v);
    }
  }
  if (!out.loopEdges.empty()) {
    out.error = "loop in the network";
    return out;
  }
  for (size_t i = 0; i < edges.size(); ++i)
    if (!usedEdge[i]) {
      out.error = "an edge is not connected to the start";
      return out;
    }
  std::vector<double> sub(nodeDemand);
  for (int k = static_cast<int>(order.size()) - 1; k > 0; --k) {
    const int v = order[k];
    const int ei = parentEdge[v];
    out.edgeFlow[ei] = sub[v];
    const int up = (edges[ei].from == v) ? edges[ei].to : edges[ei].from;
    sub[up] += sub[v];
  }
  for (size_t i = 0; i < edges.size(); ++i) {
    Run r = edges[i].run;
    r.flow = out.edgeFlow[i];
    out.edgeVelocity[i] = Velocity(r);
  }
  out.total = sub[start];
  out.ok = true;
  return out;
}

// ------------------------------------------------------------------------------------------------------------------------------
Resized ResizeRound(double flow, double current, const std::vector<double>& series, const SizeLimits& lim) {
  Resized r;
  r.diameter = current;
  std::vector<double> s(series);
  std::sort(s.begin(), s.end());
  const double q = std::fabs(flow);
  for (double d : s) {
    if (!(d > 0) || d < lim.dMin || d > lim.dMax) continue;
    const double v = 4.0 * q / (kPi * d * d);
    if (v > lim.vMax * (1.0 + 1e-12) || v < lim.vMin * (1.0 - 1e-12)) continue;
    r.feasible = true;
    r.diameter = d;
    r.velocity = v;
    r.changed = std::fabs(d - current) > 1e-9;
    return r;
  }
  return r;
}

RectResized ResizeRect(double flow, double width, double height, const std::vector<double>& widthSeries, double wMin, double wMax, double hMin, double hMax,
                       double vMin, double vMax) {
  RectResized r;
  r.width = width;
  r.height = std::min(std::max(height, hMin), hMax);
  std::vector<double> s(widthSeries);
  std::sort(s.begin(), s.end());
  const double q = std::fabs(flow);
  for (double w : s) {
    if (!(w > 0) || w < wMin || w > wMax) continue;
    const double v = q / (w * r.height);
    if (v > vMax * (1.0 + 1e-12) || v < vMin * (1.0 - 1e-12)) continue;
    r.feasible = true;
    r.width = w;
    r.velocity = v;
    break;
  }
  r.changed = r.feasible && (std::fabs(r.width - width) > 1e-9 || std::fabs(r.height - height) > 1e-9);
  return r;
}

RouteResize ResizeRoute(const std::vector<double>& flows, const std::vector<double>& diameters, const std::vector<double>& series, const SizeLimits& lim) {
  RouteResize out;
  const size_t n = std::min(flows.size(), diameters.size());
  for (size_t i = 0; i < n; ++i) {
    const Resized r = ResizeRound(flows[i], diameters[i], series, lim);
    out.elements.push_back(r);
    if (r.changed) out.anyChanged = true;
    if (!r.feasible) ++out.infeasible;
  }
  return out;
}

// ------------------------------------------------------------------------------------------------------------------------------
double RequiredOutdoorAir(const ZoneVentilation& z) {
  if (!(z.effectiveness > 0) || z.area < 0 || z.people < 0 || z.ratePerArea < 0 || z.ratePerPerson < 0) return -1.0;
  return (z.ratePerPerson * z.people + z.ratePerArea * z.area) / z.effectiveness;
}

ZoneCheck CheckZone(const ZoneVentilation& z) {
  ZoneCheck c;
  c.required = RequiredOutdoorAir(z);
  for (double s : z.supply) c.supplied += s;
  for (double e : z.extract) c.extracted += e;
  c.supplyOk = c.required >= 0 && c.supplied >= c.required - 1e-9;
  c.extractOk = c.extracted >= z.extractRequired - 1e-9;
  return c;
}

std::vector<int> FailingZones(const std::vector<ZoneVentilation>& zones) {
  std::vector<int> out;
  for (size_t i = 0; i < zones.size(); ++i) {
    const ZoneCheck c = CheckZone(zones[i]);
    if (!c.supplyOk || !c.extractOk) out.push_back(static_cast<int>(i));
  }
  return out;
}

// ------------------------------------------------------------------------------------------------------------------------------
namespace {
double Wrap360(double d) {
  double r = std::fmod(d, 360.0);
  if (r < 0) r += 360.0;
  return r;
}
std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}
bool AttrNumber(const std::string& s, const std::string& name, double& out) {
  const std::string key = name + "=\"";
  const size_t p = s.find(key);
  if (p == std::string::npos) return false;
  const size_t b = p + key.size();
  const size_t e = s.find('"', b);
  if (e == std::string::npos) return false;
  const std::string t = s.substr(b, e - b);
  char* end = nullptr;
  out = std::strtod(t.c_str(), &end);
  return end != t.c_str() && *end == '\0' && std::isfinite(out);
}
bool ParseNumberToken(std::string t, double& out) {
  size_t a = 0, b = t.size();
  while (a < b && std::isspace(static_cast<unsigned char>(t[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(t[b - 1]))) --b;
  t = t.substr(a, b - a);
  if (t.empty()) return false;
  char* end = nullptr;
  out = std::strtod(t.c_str(), &end);
  return *end == '\0' && std::isfinite(out);
}
std::string XmlEscape(const std::string& s) {
  std::string o;
  for (char c : s) {
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else o += c;
  }
  return o;
}
}  // namespace

bool ValidLocation(const ProjectLocation& l) {
  return std::isfinite(l.latDeg) && std::isfinite(l.lonDeg) && std::isfinite(l.tzHours) && std::isfinite(l.altitudeM) && std::isfinite(l.projectNorthDeg) &&
         l.latDeg >= -90.0 && l.latDeg <= 90.0 && l.lonDeg >= -180.0 && l.lonDeg <= 180.0 && l.tzHours >= -12.0 && l.tzHours <= 14.0;
}

ProjectLocation Normalised(ProjectLocation l) {
  l.projectNorthDeg = Wrap360(l.projectNorthDeg);
  return l;
}

std::string LocationToXml(const ProjectLocation& l) {
  return "<location latitude=\"" + Num(l.latDeg) + "\" longitude=\"" + Num(l.lonDeg) + "\" timezone=\"" + Num(l.tzHours) + "\" altitude=\"" + Num(l.altitudeM) +
         "\" projectNorth=\"" + Num(Wrap360(l.projectNorthDeg)) + "\"/>";
}

bool LocationFromXml(const std::string& xml, ProjectLocation& out) {
  ProjectLocation l;
  if (xml.find("<location") == std::string::npos) return false;
  if (!AttrNumber(xml, "latitude", l.latDeg) || !AttrNumber(xml, "longitude", l.lonDeg) || !AttrNumber(xml, "timezone", l.tzHours) ||
      !AttrNumber(xml, "altitude", l.altitudeM) || !AttrNumber(xml, "projectNorth", l.projectNorthDeg))
    return false;
  if (!ValidLocation(l)) return false;
  out = Normalised(l);
  return true;
}

std::string LocationToKml(const ProjectLocation& l, const std::string& name) {
  return "<?xml version=\"1.0\" encoding=\"UTF-8\"?><kml xmlns=\"http://www.opengis.net/kml/2.2\"><Placemark><name>" + XmlEscape(name) +
         "</name><Point><coordinates>" + Num(l.lonDeg) + "," + Num(l.latDeg) + "," + Num(l.altitudeM) + "</coordinates></Point></Placemark></kml>";
}

bool LocationFromKml(const std::string& kml, ProjectLocation& out) {
  const std::string open = "<coordinates>", close = "</coordinates>";
  const size_t a = kml.find(open);
  if (a == std::string::npos) return false;
  const size_t b = kml.find(close, a);
  if (b == std::string::npos) return false;
  const std::string body = kml.substr(a + open.size(), b - a - open.size());
  std::vector<std::string> parts;
  size_t pos = 0;
  while (true) {
    const size_t c = body.find(',', pos);
    if (c == std::string::npos) {
      parts.push_back(body.substr(pos));
      break;
    }
    parts.push_back(body.substr(pos, c - pos));
    pos = c + 1;
  }
  if (parts.size() < 2 || parts.size() > 3) return false;
  ProjectLocation l = out;
  if (!ParseNumberToken(parts[0], l.lonDeg) || !ParseNumberToken(parts[1], l.latDeg)) return false;
  l.altitudeM = 0.0;
  if (parts.size() == 3 && !ParseNumberToken(parts[2], l.altitudeM)) return false;
  if (!ValidLocation(l)) return false;
  out = l;
  return true;
}

LocalSun SunAtProjectLocation(const ProjectLocation& l, int y, int m, int d, double localHours) {
  const forma::SunPos s = forma::SunPositionLocal(l.latDeg, l.lonDeg, l.tzHours, y, m, d, localHours);
  LocalSun o;
  o.trueAzimuthDeg = Wrap360(s.azimuthDeg);
  o.azimuthDeg = Wrap360(s.azimuthDeg - l.projectNorthDeg);
  o.elevationDeg = s.elevationDeg;
  return o;
}

// ------------------------------------------------------------------------------------------------------------------------------
double PolygonAreaAbs(const std::vector<Pt>& p) {
  double a = 0;
  const size_t n = p.size();
  for (size_t i = 0; i < n; ++i) {
    const Pt& u = p[i];
    const Pt& v = p[(i + 1) % n];
    a += u.x * v.y - v.x * u.y;
  }
  return std::fabs(a) / 2.0;
}

namespace {
double TwiceSignedArea(const std::vector<Pt>& p) {  // only the sign is used
  double a = 0;
  const size_t n = p.size();
  for (size_t i = 0; i < n; ++i) {
    const Pt& u = p[i];
    const Pt& v = p[(i + 1) % n];
    a += u.x * v.y - v.x * u.y;
  }
  return a;
}
std::vector<Pt> Ccw(std::vector<Pt> p) {
  if (TwiceSignedArea(p) < 0) std::reverse(p.begin(), p.end());
  return p;
}
}  // namespace

std::vector<Pt> InsetConvex(const std::vector<Pt>& poly, double distance) {
  if (poly.size() < 3) return {};
  const std::vector<Pt> src = Ccw(poly);
  std::vector<Pt> cur = src;
  const size_t n = src.size();
  for (size_t i = 0; i < n && !cur.empty(); ++i) {
    const Pt p0 = src[i], p1 = src[(i + 1) % n];
    const double dx = p1.x - p0.x, dy = p1.y - p0.y;
    const double len = std::hypot(dx, dy);
    if (len == 0) continue;
    const double nx = -dy / len, ny = dx / len;  // inward for counter-clockwise order
    std::vector<Pt> next;
    for (size_t k = 0; k < cur.size(); ++k) {
      const Pt a = cur[k], b = cur[(k + 1) % cur.size()];
      const double da = (a.x - p0.x) * nx + (a.y - p0.y) * ny - distance;
      const double db = (b.x - p0.x) * nx + (b.y - p0.y) * ny - distance;
      if (da >= 0) next.push_back(a);
      if ((da >= 0) != (db >= 0)) {
        const double t = da / (da - db);
        next.push_back({a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)});
      }
    }
    cur = next;
  }
  if (cur.size() < 3 || PolygonAreaAbs(cur) < 1e-12) return {};
  return cur;
}

Envelope BuildingEnvelope(const std::vector<Pt>& parcel, const SiteRules& r) {
  Envelope e;
  e.allowedHeight = std::max(0.0, r.maxTopElevation - r.groundElevation);
  e.footprintArea = PolygonAreaAbs(InsetConvex(parcel, r.setback));
  e.volume = e.footprintArea * e.allowedHeight;
  return e;
}

SiteViolations CheckProposal(const std::vector<Pt>& parcel, const SiteRules& r, const Proposal& p) {
  SiteViolations v;
  v.topElevation = p.baseElevation + p.floors * p.floorHeight;
  v.height = v.topElevation > r.maxTopElevation + 1e-9;
  const std::vector<Pt> poly = Ccw(parcel);
  const size_t n = poly.size();
  for (size_t i = 0; i < n && n >= 3; ++i) {
    const Pt p0 = poly[i], p1 = poly[(i + 1) % n];
    const double dx = p1.x - p0.x, dy = p1.y - p0.y;
    const double len = std::hypot(dx, dy);
    if (len == 0) continue;
    for (const Pt& q : p.footprint) {
      const double inward = ((q.x - p0.x) * -dy + (q.y - p0.y) * dx) / len;
      if (inward < r.setback - 1e-9) v.setback = true;
    }
  }
  const double parcelArea = PolygonAreaAbs(parcel);
  const double fp = PolygonAreaAbs(p.footprint);
  v.coverageValue = parcelArea > 0 ? fp / parcelArea : 0.0;
  v.farValue = parcelArea > 0 ? fp * p.floors / parcelArea : 0.0;
  v.coverage = v.coverageValue > r.maxCoverage + 1e-12;
  v.floorArea = v.farValue > r.maxFloorAreaRatio + 1e-12;
  return v;
}

FloorAreas ReportFloor(const FloorPlan& f, const std::vector<double>& binEdges) {
  FloorAreas a;
  a.gross = PolygonAreaAbs(f.outline);
  for (const auto& c : f.cores) a.core += PolygonAreaAbs(c);
  for (const auto& c : f.corridors) a.corridor += PolygonAreaAbs(c);
  std::vector<double> unitAreas;
  for (const auto& u : f.units) {
    const double ar = PolygonAreaAbs(u);
    unitAreas.push_back(ar);
    a.net += ar;
  }
  a.unitCount = static_cast<int>(unitAreas.size());
  a.efficiency = a.gross > 0 ? 100.0 * a.net / a.gross : 0.0;
  for (size_t i = 0; i + 1 < binEdges.size(); ++i) {
    SizeBin b;
    b.lo = binEdges[i];
    b.hi = binEdges[i + 1];
    const bool last = (i + 2 == binEdges.size());
    for (double ar : unitAreas)
      if (ar >= b.lo && (ar < b.hi || (last && ar == b.hi))) ++b.count;
    b.share = a.unitCount > 0 ? 100.0 * b.count / a.unitCount : 0.0;
    a.distribution.push_back(b);
  }
  return a;
}

// ------------------------------------------------------------------------------------------------------------------------------
namespace {
double Cross3(const Pt& o, const Pt& a, const Pt& b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); }
// Andrew's monotone chain: counter-clockwise hull without collinear points; fewer than three distinct points give at most two.
std::vector<Pt> ConvexHull(std::vector<Pt> p) {
  std::sort(p.begin(), p.end());
  p.erase(std::unique(p.begin(), p.end()), p.end());
  std::vector<Pt> h;
  for (const Pt& q : p) {
    while (h.size() >= 2 && Cross3(h[h.size() - 2], h.back(), q) <= 0.0) h.pop_back();
    h.push_back(q);
  }
  const size_t lower = h.size() + 1;
  for (size_t i = p.size(); i-- > 1;) {
    while (h.size() >= lower && Cross3(h[h.size() - 2], h.back(), p[i - 1]) <= 0.0) h.pop_back();
    h.push_back(p[i - 1]);
  }
  if (h.size() > 1) h.pop_back();  // the first point is repeated at the end
  return h;
}
// sin and cos of a compass azimuth in degrees; multiples of 90 degrees give the exact 0 and +-1.
void AzimuthSinCos(double azimuthDeg, double& s, double& c) {
  const double q = azimuthDeg / 90.0, r = std::round(q);
  if (std::fabs(q - r) < 1e-12) {
    static const double S[4] = {0.0, 1.0, 0.0, -1.0}, C[4] = {1.0, 0.0, -1.0, 0.0};
    const int k = ((static_cast<int>(r) % 4) + 4) % 4;
    s = S[k];
    c = C[k];
    return;
  }
  s = std::sin(azimuthDeg * kPi / 180.0);
  c = std::cos(azimuthDeg * kPi / 180.0);
}
double ShadowLength(double height, double elevationDeg) { return elevationDeg >= 90.0 ? 0.0 : height / std::tan(elevationDeg * kPi / 180.0); }
}  // namespace

std::vector<Pt> PrismShadow(const std::vector<Pt>& footprint, double height, double azimuthDeg, double elevationDeg) {
  if (footprint.size() < 3 || !(elevationDeg > 0.0) || !(height >= 0.0)) return {};
  const double len = ShadowLength(height, elevationDeg);
  double s, c;
  AzimuthSinCos(azimuthDeg, s, c);
  const double dx = -s * len, dy = -c * len;
  std::vector<Pt> all = footprint;
  for (const Pt& q : footprint) all.push_back({q.x + dx, q.y + dy});
  return ConvexHull(all);
}

std::vector<ShadowFrame> ShadowSeries(const std::vector<Pt>& footprint, double height, const std::vector<std::pair<double, double>>& azEl) {
  std::vector<ShadowFrame> out;
  for (const auto& f : azEl) {
    ShadowFrame s;
    s.sunUp = f.second > 0.0;
    s.outline = PrismShadow(footprint, height, f.first, f.second);
    s.area = PolygonAreaAbs(s.outline);
    s.length = s.sunUp ? ShadowLength(height, f.second) : 0.0;
    out.push_back(s);
  }
  return out;
}

// ------------------------------------------------------------------------------------------------------------------------------
namespace {
std::vector<std::string> SplitCsv(const std::string& line) {
  std::vector<std::string> f;
  size_t pos = 0;
  while (true) {
    const size_t c = line.find(',', pos);
    if (c == std::string::npos) {
      f.push_back(line.substr(pos));
      break;
    }
    f.push_back(line.substr(pos, c - pos));
    pos = c + 1;
  }
  return f;
}
bool ToNumber(const std::string& s, double& out) { return ParseNumberToken(s, out); }
bool DayInMonth(int y, int m, int d) {
  static const int dim[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12 || d < 1) return false;
  const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  return d <= dim[m - 1] + ((m == 2 && leap) ? 1 : 0);
}
}  // namespace

WeatherFile ParseEpw(const std::string& text) {
  WeatherFile w;
  std::vector<std::string> lines;
  size_t pos = 0;
  while (pos <= text.size()) {
    const size_t nl = text.find('\n', pos);
    const std::string l = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
    lines.push_back(l);
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  if (lines.empty() || lines[0].compare(0, 8, "LOCATION") != 0) {
    w.error = "the first line is not a LOCATION line";
    return w;
  }
  const std::vector<std::string> loc = SplitCsv(lines[0]);
  if (loc.size() < 10 || !ToNumber(loc[6], w.latDeg) || !ToNumber(loc[7], w.lonDeg) || !ToNumber(loc[8], w.tzHours) || !ToNumber(loc[9], w.elevationM)) {
    w.error = "the LOCATION line is incomplete";
    return w;
  }
  if (w.latDeg < -90.0 || w.latDeg > 90.0 || w.lonDeg < -180.0 || w.lonDeg > 180.0 || w.tzHours < -12.0 || w.tzHours > 14.0) {
    w.error = "the location is out of range";
    return w;
  }
  w.city = loc[1];
  w.country = loc[3];
  if (lines.size() < 8 || lines[7].compare(0, 12, "DATA PERIODS") != 0) {
    w.error = "the header does not end with DATA PERIODS on line 8";
    return w;
  }
  bool feb29 = false;
  for (size_t i = 8; i < lines.size(); ++i) {
    if (lines[i].empty()) continue;
    const std::vector<std::string> f = SplitCsv(lines[i]);
    double v[22];
    if (f.size() < 22) {
      w.error = "record " + std::to_string(w.records.size() + 1) + " has fewer than 22 fields";
      return w;
    }
    for (int k = 0; k < 22; ++k) {
      if (k == 5) {
        v[k] = 0;
        continue;  // the data source flags are text
      }
      if (!ToNumber(f[k], v[k])) {
        w.error = "record " + std::to_string(w.records.size() + 1) + " has a field that is not a number";
        return w;
      }
    }
    EpwRecord r;
    r.year = static_cast<int>(v[0]);
    r.month = static_cast<int>(v[1]);
    r.day = static_cast<int>(v[2]);
    r.hour = static_cast<int>(v[3]);
    if (!DayInMonth(r.year, r.month, r.day) || r.hour < 1 || r.hour > 24) {
      w.error = "record " + std::to_string(w.records.size() + 1) + " has an invalid date or hour";
      return w;
    }
    if (r.month == 2 && r.day == 29) feb29 = true;
    r.dryBulb = v[6];
    r.relHumidity = v[8];
    r.ghi = v[13];
    r.dni = v[14];
    r.dhi = v[15];
    r.windDir = v[20];
    r.windSpeed = v[21];
    w.records.push_back(r);
  }
  const size_t expected = feb29 ? 8784u : 8760u;
  if (w.records.size() != expected) {
    w.error = "expected " + std::to_string(expected) + " hourly records, found " + std::to_string(w.records.size());
    return w;
  }
  w.ok = true;
  return w;
}

std::vector<MonthStat> MonthlyDryBulb(const WeatherFile& w) {
  std::vector<MonthStat> m(12);
  std::vector<double> sum(12, 0.0);
  for (int i = 0; i < 12; ++i) m[i].month = i + 1;
  for (const EpwRecord& r : w.records) {
    if (r.dryBulb >= 99.9 || r.month < 1 || r.month > 12) continue;
    MonthStat& s = m[r.month - 1];
    if (s.count == 0 || r.dryBulb < s.min) s.min = r.dryBulb;
    if (s.count == 0 || r.dryBulb > s.max) s.max = r.dryBulb;
    sum[r.month - 1] += r.dryBulb;
    ++s.count;
  }
  for (int i = 0; i < 12; ++i)
    if (m[i].count > 0) m[i].mean = sum[i] / m[i].count;
  return m;
}

std::vector<double> MonthlyGlobalHorizontal(const WeatherFile& w) {
  std::vector<double> e(12, 0.0);
  for (const EpwRecord& r : w.records) {
    if (r.ghi >= 9999.0 || r.month < 1 || r.month > 12) continue;
    e[r.month - 1] += r.ghi / 1000.0;
  }
  return e;
}

double AnnualMeanDryBulb(const WeatherFile& w) {
  double s = 0;
  int n = 0;
  for (const EpwRecord& r : w.records) {
    if (r.dryBulb >= 99.9) continue;
    s += r.dryBulb;
    ++n;
  }
  return n > 0 ? s / n : 0.0;
}

std::vector<std::vector<double>> DryBulbDayHourMatrix(const WeatherFile& w) {
  std::vector<std::vector<double>> m;
  static const int dim[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30};  // the days before December
  for (const EpwRecord& r : w.records) {
    int doy = r.day - 1;
    for (int k = 0; k < r.month - 1; ++k) doy += dim[k];
    if (r.month > 2 && w.records.size() == 8784) ++doy;  // a leap-year file keeps 29 February as its own row
    if (static_cast<size_t>(doy) >= m.size()) m.resize(doy + 1, std::vector<double>(24, std::numeric_limits<double>::quiet_NaN()));
    if (r.hour >= 1 && r.hour <= 24 && r.dryBulb < 99.9) m[doy][r.hour - 1] = r.dryBulb;
  }
  return m;
}

double TiltedIrradiance(double ghi, double dni, double dhi, double sunAz, double sunEl, double surfAz, double tilt, double albedo) {
  const double rad = kPi / 180.0;
  const double cosT = std::cos(tilt * rad);
  double beam = 0.0;
  if (sunEl > 0.0) {
    const double ci = std::sin(sunEl * rad) * cosT + std::cos(sunEl * rad) * std::sin(tilt * rad) * std::cos((sunAz - surfAz) * rad);
    if (ci > 0.0) beam = dni * ci;
  }
  return beam + dhi * (1.0 + cosT) / 2.0 + ghi * albedo * (1.0 - cosT) / 2.0;
}

double AnnualTiltedIrradiation(const WeatherFile& w, double surfAz, double tilt, double albedo) {
  double e = 0;
  for (const EpwRecord& r : w.records) {
    if (r.ghi >= 9999.0 || r.dni >= 9999.0 || r.dhi >= 9999.0) continue;
    const forma::SunPos s = forma::SunPositionLocal(w.latDeg, w.lonDeg, w.tzHours, r.year, r.month, r.day, r.hour - 0.5);
    e += TiltedIrradiance(r.ghi, r.dni, r.dhi, s.azimuthDeg, s.elevationDeg, surfAz, tilt, albedo);
  }
  return e / 1000.0;
}

// ------------------------------------------------------------------------------------------------------------------------------
CostEstimate EstimateCost(const std::vector<CostLine>& lines, double budget) {
  CostEstimate e;
  if (!(budget > 0.0)) {
    e.error = "the budget must be positive";
    return e;
  }
  for (const CostLine& l : lines) {
    if (!(l.area >= 0.0) || !(l.rate >= 0.0)) {
      e.error = "area and rate must not be negative";
      e.lineCost.clear();
      e.total = 0;
      return e;
    }
    e.lineCost.push_back(l.area * l.rate);
    e.total += l.area * l.rate;
  }
  e.remaining = budget - e.total;
  e.utilisationPercent = 100.0 * e.total / budget;
  e.withinBudget = e.total <= budget;
  e.ok = true;
  return e;
}

std::vector<int> RankByCost(const std::vector<double>& totals) {
  std::vector<int> idx(totals.size());
  std::iota(idx.begin(), idx.end(), 0);
  std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return totals[a] < totals[b]; });
  return idx;
}

MixResult ElectricityMix(const std::vector<MixShare>& mix) {
  MixResult r;
  double sum = 0;
  for (const MixShare& m : mix) {
    if (m.share < 0.0) return r;
    sum += m.share;
  }
  if (std::fabs(sum - 1.0) > 1e-9) return r;
  for (const MixShare& m : mix) {
    r.co2PerKWh += m.share * m.co2PerKWh;
    r.primaryFactor += m.share * m.primaryFactor;
  }
  r.ok = true;
  return r;
}

EnergyTotals EvaluateEnergy(const std::vector<EnergyUse>& uses) {
  EnergyTotals t;
  for (const EnergyUse& u : uses) {
    if (u.kWh < 0.0 || u.factors.co2PerKWh < 0.0 || u.factors.primaryFactor < 0.0 || u.factors.pricePerKWh < 0.0) return EnergyTotals();
    t.carbonKg += u.kWh * u.factors.co2PerKWh;
    t.primaryKWh += u.kWh * u.factors.primaryFactor;
    t.cost += u.kWh * u.factors.pricePerKWh;
  }
  t.ok = true;
  return t;
}

// ------------------------------------------------------------------------------------------------------------------------------
namespace {
double FlowFactor(FlowUnit u) {
  // m3/s per unit, in the order of the enum
  static const double factor[] = {1e-3, 1.0 / 3600.0, 1.0, 1e-3 / 60.0, 0.3048 * 0.3048 * 0.3048 / 60.0, 0.003785411784 / 60.0};
  return factor[static_cast<int>(u)];
}
}  // namespace

double ToCubicMetresPerSecond(double v, FlowUnit u) { return v * FlowFactor(u); }
double FromCubicMetresPerSecond(double si, FlowUnit u) { return si / FlowFactor(u); }

const char* FlowUnitSymbol(FlowUnit u) {
  switch (u) {
    case FlowUnit::LitresPerSecond: return "L/s";
    case FlowUnit::CubicMetresPerHour: return "m3/h";
    case FlowUnit::CubicMetresPerSecond: return "m3/s";
    case FlowUnit::LitresPerMinute: return "L/min";
    case FlowUnit::CubicFeetPerMinute: return "cfm";
    case FlowUnit::UsGallonsPerMinute: return "gpm";
  }
  return "";
}

bool ParseFlow(const std::string& text, double& si) {
  const char* s = text.c_str();
  char* end = nullptr;
  const double v = std::strtod(s, &end);
  if (end == s || !std::isfinite(v) || v < 0) return false;
  while (*end == ' ') ++end;
  std::string unit(end);
  while (!unit.empty() && unit.back() == ' ') unit.pop_back();
  for (char& c : unit) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  static const FlowUnit all[] = {FlowUnit::LitresPerSecond, FlowUnit::CubicMetresPerHour, FlowUnit::CubicMetresPerSecond,
                                 FlowUnit::LitresPerMinute, FlowUnit::CubicFeetPerMinute, FlowUnit::UsGallonsPerMinute};
  for (FlowUnit u : all) {
    std::string sym = FlowUnitSymbol(u);
    for (char& c : sym) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (unit == sym) {
      si = ToCubicMetresPerSecond(v, u);
      return true;
    }
  }
  return false;
}

std::string FormatFlow(double si, FlowUnit u, int decimals) {
  decimals = std::min(std::max(decimals, 0), 12);
  char b[96];
  std::snprintf(b, sizeof b, "%.*f", decimals, FromCubicMetresPerSecond(si, u));
  return std::string(b) + " " + FlowUnitSymbol(u);
}

// ------------------------------------------------------------------------------------------------------------------------------
double ElbowCentreRadius(double diameter, double bendFactor) { return bendFactor * diameter; }

double ElbowArcLength(double diameter, double bendFactor, double turnDeg) {
  if (!(turnDeg > 0 && turnDeg < 180.0)) return -1.0;
  return ElbowCentreRadius(diameter, bendFactor) * turnDeg * kPi / 180.0;
}

double ElbowTangentLength(double diameter, double bendFactor, double turnDeg) {
  if (!(turnDeg > 0 && turnDeg < 180.0)) return -1.0;
  return ElbowCentreRadius(diameter, bendFactor) * std::tan(turnDeg * kPi / 360.0);
}

double TransitionLength(double d1, double d2, double alphaDeg) {
  if (!(alphaDeg > 0 && alphaDeg < 180.0)) return -1.0;
  return std::fabs(d2 - d1) / (2.0 * std::tan(alphaDeg * kPi / 360.0));
}

std::vector<Mismatch> FindMismatches(const std::vector<PortConn>& conns, double tolerance, double alphaDeg) {
  std::vector<Mismatch> out;
  for (size_t i = 0; i < conns.size(); ++i) {
    if (std::fabs(conns[i].dA - conns[i].dB) > tolerance) out.push_back({static_cast<int>(i), TransitionLength(conns[i].dA, conns[i].dB, alphaDeg)});
  }
  return out;
}

namespace {
double DistToSegment(Pt p, Pt a, Pt b) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  const double l2 = dx * dx + dy * dy;
  double t = l2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0.0;
  t = std::min(1.0, std::max(0.0, t));
  return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}
}  // namespace

ModelIssues CheckAnalyticalModel(const std::vector<Member>& m, double tol, double minLength) {
  ModelIssues out;
  const int n = static_cast<int>(m.size());
  for (int i = 0; i < n; ++i)
    if (std::hypot(m[i].b.x - m[i].a.x, m[i].b.y - m[i].a.y) < minLength) out.shortMembers.push_back(i);
  // A member is unconnected when it is joined to no other: no end of it touches another member and no end of another member touches it (a branch ending on the
  // side of a continuous member joins both).
  std::vector<char> joined(n, 0);
  for (int i = 0; i < n; ++i)
    for (int j = i + 1; j < n; ++j) {
      bool touch = false;
      for (const Pt& e : {m[i].a, m[i].b})
        if (DistToSegment(e, m[j].a, m[j].b) <= tol) touch = true;
      for (const Pt& e : {m[j].a, m[j].b})
        if (DistToSegment(e, m[i].a, m[i].b) <= tol) touch = true;
      if (touch) joined[i] = joined[j] = 1;
    }
  for (int i = 0; i < n; ++i)
    if (!joined[i]) out.unconnected.push_back(i);
  for (int i = 0; i < n; ++i)
    for (int j = i + 1; j < n; ++j) {
      bool close = false;
      for (const Pt& p : {m[i].a, m[i].b})
        for (const Pt& q : {m[j].a, m[j].b}) {
          const double d = std::hypot(p.x - q.x, p.y - q.y);
          if (d > 1e-12 && d < tol) close = true;
        }
      if (close) out.closeNodes.push_back({i, j});
    }
  for (int i = 0; i < n; ++i) {
    const double dx = m[i].b.x - m[i].a.x, dy = m[i].b.y - m[i].a.y;
    const double len = std::hypot(dx, dy);
    if (len == 0) continue;
    const double ux = dx / len, uy = dy / len;
    for (int j = i + 1; j < n; ++j) {
      const double off1 = std::fabs((m[j].a.x - m[i].a.x) * -uy + (m[j].a.y - m[i].a.y) * ux);
      const double off2 = std::fabs((m[j].b.x - m[i].a.x) * -uy + (m[j].b.y - m[i].a.y) * ux);
      if (off1 > tol || off2 > tol) continue;
      const double t1 = (m[j].a.x - m[i].a.x) * ux + (m[j].a.y - m[i].a.y) * uy;
      const double t2 = (m[j].b.x - m[i].a.x) * ux + (m[j].b.y - m[i].a.y) * uy;
      const double lo = std::max(0.0, std::min(t1, t2)), hi = std::min(len, std::max(t1, t2));
      if (hi - lo > tol) out.overlaps.push_back({i, j});
    }
  }
  return out;
}

bool GeneratesAnalyticalMember(bool loadBearing, bool structuralMemberOption, bool hasCore) { return loadBearing && structuralMemberOption && hasCore; }

double PvYield(const std::vector<PvSurface>& s, double efficiency, double systemLoss) {
  if (!(efficiency >= 0 && efficiency <= 1) || !(systemLoss >= 0 && systemLoss <= 1)) return -1.0;
  double e = 0;
  for (const PvSurface& p : s) {
    if (p.area < 0 || p.irradiation < 0) return -1.0;
    e += p.area * p.irradiation;
  }
  return e * efficiency * (1.0 - systemLoss);
}

}  // namespace sq13bim
}  // namespace kernel
}  // namespace dino8
