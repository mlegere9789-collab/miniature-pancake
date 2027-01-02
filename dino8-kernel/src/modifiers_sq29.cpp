#include "dino8/kernel/modifiers_sq29.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

namespace dino8::kernel::modsq29 {
namespace {

const double kPi = 3.14159265358979323846;

void Need(bool ok, const char* what) {
  if (!ok) throw std::invalid_argument(what);
}
V3 Add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 Sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 Mul(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Len(V3 a) { return std::sqrt(Dot(a, a)); }
V3 Lerp(V3 a, V3 b, double t) { return Add(a, Mul(Sub(b, a), t)); }
bool Finite(V3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
double Axis(V3 a, int k) { return k == 0 ? a.x : (k == 1 ? a.y : a.z); }

V3 Unit(V3 a) {
  const double l = Len(a);
  Need(l > 0.0, "zero-length vector");
  return Mul(a, 1.0 / l);
}
V3 UnitOrZero(V3 a) {
  const double l = Len(a);
  return l > 0.0 ? Mul(a, 1.0 / l) : V3{};
}
void NeedFinite(const std::vector<V3>& pts) {
  for (const V3& p : pts) Need(Finite(p), "non-finite coordinate");
}
void NeedFiniteNumber(double x) { Need(std::isfinite(x), "non-finite number"); }

void CheckSoup(const Soup& s) {
  NeedFinite(s.v);
  const int n = static_cast<int>(s.v.size());
  for (const std::vector<int>& f : s.f) {
    Need(f.size() >= 3, "face with fewer than 3 corners");
    for (std::size_t i = 0; i < f.size(); ++i) {
      Need(f[i] >= 0 && f[i] < n, "corner index out of range");
      for (std::size_t j = 0; j < i; ++j) Need(f[i] != f[j], "repeated corner");
    }
  }
}

// Twice the vector area of a polygon (the sum of the cross products of consecutive corners); only its direction and relative size are used.
V3 TwiceVectorArea(const Soup& s, const std::vector<int>& f) {
  V3 sum;
  for (std::size_t i = 0; i < f.size(); ++i) sum = Add(sum, Cross(s.v.at(f[i]), s.v.at(f[(i + 1) % f.size()])));
  return sum;
}

}  // namespace

double FalloffWeight(Falloff kind, double t) {
  if (kind == Falloff::None) return 1.0;
  if (t >= 1.0) return 0.0;
  switch (kind) {
    case Falloff::Linear: return 1.0 - t;
    case Falloff::Smooth: return 1.0 - t * t * (3.0 - 2.0 * t);
    case Falloff::Root: return std::sqrt(1.0 - t);
    case Falloff::Sphere: return std::sqrt(1.0 - t * t);
    default: return (1.0 - t) * (1.0 - t);
  }
}

std::vector<V3> CastVertices(const std::vector<V3>& pts, V3 center, CastShape shape, double factor, double radius) {
  NeedFinite(pts);
  Need(Finite(center), "non-finite centre");
  NeedFiniteNumber(factor);
  Need(std::isfinite(radius) && radius > 0.0, "radius must be positive");
  std::vector<V3> out;
  for (const V3& p : pts) {
    const V3 d = Sub(p, center);
    V3 target = p;
    if (shape == CastShape::Sphere) {
      const double l = Len(d);
      if (l > 0.0) target = Add(center, Mul(d, radius / l));
    } else if (shape == CastShape::Cylinder) {
      const double l = std::hypot(d.x, d.y);
      if (l > 0.0) target = {center.x + d.x * radius / l, center.y + d.y * radius / l, p.z};
    } else {
      const double m = std::max(std::fabs(d.x), std::max(std::fabs(d.y), std::fabs(d.z)));
      if (m > 0.0) target = Add(center, Mul(d, radius / m));
    }
    out.push_back(Lerp(p, target, factor));
  }
  return out;
}

std::vector<V3> VertexNormals(const Soup& soup) {
  CheckSoup(soup);
  std::vector<V3> sum(soup.v.size());
  for (const std::vector<int>& f : soup.f) {
    const V3 a = TwiceVectorArea(soup, f);
    for (int i : f) sum[i] = Add(sum[i], a);
  }
  for (V3& n : sum) n = UnitOrZero(n);
  return sum;
}

std::vector<V3> DisplaceVertices(const Soup& soup, DisplaceDir dir, double strength, double midlevel, const DisplaceTexture& texture) {
  CheckSoup(soup);
  NeedFiniteNumber(strength);
  NeedFiniteNumber(midlevel);
  if (texture.ramp) {
    Need(texture.axis >= 0 && texture.axis <= 2, "ramp axis");
    Need(std::isfinite(texture.lo) && std::isfinite(texture.hi) && texture.hi > texture.lo, "ramp range");
  } else {
    NeedFiniteNumber(texture.value);
  }
  std::vector<V3> normals;
  if (dir == DisplaceDir::Normal) normals = VertexNormals(soup);
  std::vector<V3> out;
  for (std::size_t i = 0; i < soup.v.size(); ++i) {
    const V3 p = soup.v[i];
    double t = texture.value;
    if (texture.ramp) t = std::clamp((Axis(p, texture.axis) - texture.lo) / (texture.hi - texture.lo), 0.0, 1.0);
    V3 d = dir == DisplaceDir::Normal ? normals[i] : (dir == DisplaceDir::X ? V3{1, 0, 0} : (dir == DisplaceDir::Y ? V3{0, 1, 0} : V3{0, 0, 1}));
    out.push_back(Add(p, Mul(d, (t - midlevel) * strength)));
  }
  return out;
}

std::vector<V3> LatticeDeform(const std::vector<V3>& pts, const LatticeSpec& lat) {
  NeedFinite(pts);
  Need(lat.nx >= 2 && lat.ny >= 2 && lat.nz >= 2, "lattice needs at least 2 points per axis");
  Need(lat.ctrl.size() == static_cast<std::size_t>(lat.nx) * lat.ny * lat.nz, "control point count");
  NeedFinite(lat.ctrl);
  Need(Finite(lat.lo) && Finite(lat.hi), "non-finite box");
  Need(lat.hi.x > lat.lo.x && lat.hi.y > lat.lo.y && lat.hi.z > lat.lo.z, "empty box extent");
  const auto cell = [](double c, double lo, double hi, int n, int& i, double& t) {
    const double s = std::clamp((c - lo) / (hi - lo), 0.0, 1.0) * (n - 1);
    i = std::min(static_cast<int>(std::floor(s)), n - 2);
    t = s - i;
  };
  const auto at = [&](int i, int j, int k) { return lat.ctrl.at(static_cast<std::size_t>(i + lat.nx * (j + lat.ny * k))); };
  std::vector<V3> out;
  for (const V3& p : pts) {
    int i, j, k;
    double tx, ty, tz;
    cell(p.x, lat.lo.x, lat.hi.x, lat.nx, i, tx);
    cell(p.y, lat.lo.y, lat.hi.y, lat.ny, j, ty);
    cell(p.z, lat.lo.z, lat.hi.z, lat.nz, k, tz);
    const V3 x00 = Lerp(at(i, j, k), at(i + 1, j, k), tx);
    const V3 x10 = Lerp(at(i, j + 1, k), at(i + 1, j + 1, k), tx);
    const V3 x01 = Lerp(at(i, j, k + 1), at(i + 1, j, k + 1), tx);
    const V3 x11 = Lerp(at(i, j + 1, k + 1), at(i + 1, j + 1, k + 1), tx);
    out.push_back(Lerp(Lerp(x00, x10, ty), Lerp(x01, x11, ty), tz));
  }
  return out;
}

std::vector<V3> WarpVertices(const std::vector<V3>& pts, V3 from, V3 to, double radius, Falloff kind, double strength) {
  NeedFinite(pts);
  Need(Finite(from) && Finite(to), "non-finite anchor");
  NeedFiniteNumber(strength);
  Need(std::isfinite(radius) && radius > 0.0, "radius must be positive");
  std::vector<V3> out;
  for (const V3& p : pts) {
    const double w = FalloffWeight(kind, Len(Sub(p, from)) / radius);
    out.push_back(Add(p, Mul(Sub(to, from), strength * w)));
  }
  return out;
}

std::vector<V3> WaveVertices(const std::vector<V3>& pts, int axis, double x0, double y0, double height, double width, double speed, double time,
                             double phase, double falloff) {
  NeedFinite(pts);
  Need(axis >= 0 && axis <= 2, "wave axis");
  Need(std::isfinite(x0) && std::isfinite(y0) && std::isfinite(height) && std::isfinite(speed) && std::isfinite(time) && std::isfinite(phase),
       "non-finite parameter");
  Need(std::isfinite(width) && width > 0.0, "width must be positive");
  Need(std::isfinite(falloff) && falloff >= 0.0, "falloff must not be negative");
  std::vector<V3> out;
  for (const V3& p : pts) {
    const double d = axis == 0 ? p.x - x0 : (axis == 1 ? p.y - y0 : std::hypot(p.x - x0, p.y - y0));
    const double damp = falloff > 0.0 ? std::max(0.0, 1.0 - std::fabs(d) / falloff) : 1.0;
    V3 q = p;
    q.z += height * damp * std::sin(2.0 * kPi * (d - speed * time) / width + phase);
    out.push_back(q);
  }
  return out;
}

std::vector<V3> ShrinkwrapToPlane(const std::vector<V3>& pts, V3 point, V3 normal, double offset) {
  NeedFinite(pts);
  Need(Finite(point) && Finite(normal), "non-finite plane");
  NeedFiniteNumber(offset);
  const V3 n = Unit(normal);
  std::vector<V3> out;
  for (const V3& p : pts) {
    const double s = Dot(Sub(p, point), n);
    out.push_back(Add(Sub(p, Mul(n, s)), Mul(n, s < 0.0 ? -offset : offset)));
  }
  return out;
}

std::vector<V3> ShrinkwrapToSphere(const std::vector<V3>& pts, V3 center, double radius, double offset) {
  NeedFinite(pts);
  Need(Finite(center), "non-finite centre");
  NeedFiniteNumber(offset);
  Need(std::isfinite(radius) && radius > 0.0, "radius must be positive");
  std::vector<V3> out;
  for (const V3& p : pts) {
    const V3 d = Sub(p, center);
    const double l = Len(d);
    out.push_back(l > 0.0 ? Add(center, Mul(d, (radius + offset) / l)) : p);
  }
  return out;
}

std::vector<V3> CurveBend(const std::vector<V3>& pts, double radius) {
  NeedFinite(pts);
  Need(std::isfinite(radius) && radius > 0.0, "radius must be positive");
  std::vector<V3> out;
  for (const V3& p : pts) {
    const double a = p.x / radius;
    const double r = radius - p.y;
    out.push_back({r * std::sin(a), radius - r * std::cos(a), p.z});
  }
  return out;
}

std::vector<V3> ArmatureDeform(const std::vector<V3>& pts, const std::vector<Bone>& bones, const std::vector<std::vector<BoneWeight>>& weights) {
  NeedFinite(pts);
  Need(weights.size() == pts.size(), "one weight list per vertex");
  std::vector<V3> axes;
  for (const Bone& b : bones) {
    Need(Finite(b.pivot) && Finite(b.translation) && std::isfinite(b.angle), "non-finite bone");
    Need(Finite(b.axis), "non-finite bone axis");
    axes.push_back(Unit(b.axis));
  }
  std::vector<V3> out;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    double total = 0.0;
    for (const BoneWeight& w : weights[i]) {
      Need(w.bone >= 0 && w.bone < static_cast<int>(bones.size()), "bone index out of range");
      Need(w.weight >= 0.0 && std::isfinite(w.weight), "bone weight must be finite and not negative");
      total += w.weight;
    }
    V3 acc;
    for (const BoneWeight& w : weights[i]) {
      const Bone& b = bones[w.bone];
      const V3 k = axes[w.bone];
      const V3 v = Sub(pts[i], b.pivot);
      const V3 r = Add(Add(Mul(v, std::cos(b.angle)), Mul(Cross(k, v), std::sin(b.angle))), Mul(k, Dot(k, v) * (1.0 - std::cos(b.angle))));
      acc = Add(acc, Mul(Add(Add(b.pivot, r), b.translation), w.weight));
    }
    out.push_back(total > 0.0 ? Mul(acc, 1.0 / total) : pts[i]);
  }
  return out;
}

std::vector<V3> AnchorDeform(const std::vector<V3>& pts, V3 center, V3 translation, double scale, double radius, Falloff kind, double strength,
                             const std::vector<double>& vertex_weights) {
  NeedFinite(pts);
  Need(Finite(center) && Finite(translation), "non-finite anchor");
  NeedFiniteNumber(scale);
  NeedFiniteNumber(strength);
  Need(std::isfinite(radius) && radius > 0.0, "radius must be positive");
  Need(vertex_weights.empty() || vertex_weights.size() == pts.size(), "one weight per vertex");
  for (double w : vertex_weights) Need(w >= 0.0 && w <= 1.0, "vertex weight outside [0, 1]");
  std::vector<V3> out;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    const V3 p = pts[i];
    const V3 q = Add(Add(center, Mul(Sub(p, center), scale)), translation);
    const double w = (vertex_weights.empty() ? 1.0 : vertex_weights[i]) * FalloffWeight(kind, Len(Sub(p, center)) / radius);
    out.push_back(Add(p, Mul(Sub(q, p), strength * w)));
  }
  return out;
}

std::vector<V3> LaplacianSmooth(const Soup& soup, double lambda, int iterations, const std::vector<double>& vertex_weights) {
  CheckSoup(soup);
  NeedFiniteNumber(lambda);
  Need(iterations >= 0, "iteration count must not be negative");
  Need(vertex_weights.empty() || vertex_weights.size() == soup.v.size(), "one weight per vertex");
  for (double w : vertex_weights) Need(w >= 0.0 && w <= 1.0, "vertex weight outside [0, 1]");
  std::set<std::pair<int, int>> edges;
  for (const std::vector<int>& f : soup.f)
    for (std::size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      edges.insert({std::min(a, b), std::max(a, b)});
    }
  std::vector<std::vector<int>> nbr(soup.v.size());
  for (const auto& e : edges) {
    nbr.at(e.first).push_back(e.second);
    nbr.at(e.second).push_back(e.first);
  }
  std::vector<V3> cur = soup.v;
  for (int it = 0; it < iterations; ++it) {
    std::vector<V3> next = cur;
    for (std::size_t i = 0; i < cur.size(); ++i) {
      if (nbr[i].empty()) continue;
      V3 mean;
      for (int j : nbr[i]) mean = Add(mean, cur[j]);
      mean = Mul(mean, 1.0 / static_cast<double>(nbr[i].size()));
      next[i] = Add(cur[i], Mul(Sub(mean, cur[i]), lambda * (vertex_weights.empty() ? 1.0 : vertex_weights[i])));
    }
    cur = next;
  }
  return cur;
}

std::vector<V3> UvProject(const std::vector<V3>& pts, V3 origin, V3 axis_u, V3 axis_v, double scale_u, double scale_v, double offset_u, double offset_v) {
  NeedFinite(pts);
  Need(Finite(origin) && Finite(axis_u) && Finite(axis_v), "non-finite projector");
  NeedFiniteNumber(offset_u);
  NeedFiniteNumber(offset_v);
  Need(std::isfinite(scale_u) && scale_u > 0.0 && std::isfinite(scale_v) && scale_v > 0.0, "scales must be positive");
  const V3 eu = Unit(axis_u), ev = Unit(axis_v);
  std::vector<V3> out;
  for (const V3& p : pts) {
    const V3 d = Sub(p, origin);
    out.push_back({Dot(d, eu) / scale_u + offset_u, Dot(d, ev) / scale_v + offset_v, 0.0});
  }
  return out;
}

std::vector<V3> UvWarp(const std::vector<V3>& uvs, double center_u, double center_v, double scale_u, double scale_v, double angle, double offset_u,
                       double offset_v) {
  NeedFinite(uvs);
  for (double x : {center_u, center_v, scale_u, scale_v, angle, offset_u, offset_v}) NeedFiniteNumber(x);
  std::vector<V3> out;
  for (const V3& t : uvs) {
    const double a = (t.x - center_u) * scale_u, b = (t.y - center_v) * scale_v;
    out.push_back({center_u + a * std::cos(angle) - b * std::sin(angle) + offset_u, center_v + a * std::sin(angle) + b * std::cos(angle) + offset_v, 0.0});
  }
  return out;
}

std::vector<double> WeightMix(const std::vector<double>& a, const std::vector<double>& b, MixMode mode, MixSet set, double factor) {
  Need(a.size() == b.size(), "weight lists differ in size");
  Need(factor >= 0.0 && factor <= 1.0, "factor outside [0, 1]");
  for (double x : a) Need(x >= 0.0 && x <= 1.0, "weight outside [0, 1]");
  for (double x : b) Need(x >= 0.0 && x <= 1.0, "weight outside [0, 1]");
  std::vector<double> out = a;
  for (std::size_t i = 0; i < a.size(); ++i) {
    const bool ia = a[i] > 0.0, ib = b[i] > 0.0;
    const bool in = set == MixSet::All || (set == MixSet::ANonZero && ia) || (set == MixSet::BNonZero && ib) || (set == MixSet::Either && (ia || ib)) ||
                    (set == MixSet::Both && ia && ib);
    if (!in) continue;
    double m = b[i];
    if (mode == MixMode::Add) m = a[i] + b[i];
    else if (mode == MixMode::Subtract) m = a[i] - b[i];
    else if (mode == MixMode::Multiply) m = a[i] * b[i];
    else if (mode == MixMode::Divide) m = b[i] > 0.0 ? a[i] / b[i] : a[i];
    else if (mode == MixMode::Difference) m = std::fabs(a[i] - b[i]);
    else if (mode == MixMode::Average) m = (a[i] + b[i]) / 2.0;
    out[i] = std::clamp(a[i] + factor * (m - a[i]), 0.0, 1.0);
  }
  return out;
}

namespace {

Soup SubdivideOnce(const Soup& s, bool smooth) {
  const int nv = static_cast<int>(s.v.size()), nf = static_cast<int>(s.f.size());
  std::map<std::pair<int, int>, int> eid;
  std::vector<std::pair<int, int>> ends;
  std::vector<std::vector<int>> efaces;
  const auto edge_of = [&](int a, int b) { return eid.at({std::min(a, b), std::max(a, b)}); };
  for (int fi = 0; fi < nf; ++fi) {
    const std::vector<int>& f = s.f[fi];
    for (std::size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      const std::pair<int, int> key{std::min(a, b), std::max(a, b)};
      if (eid.find(key) == eid.end()) {
        eid[key] = static_cast<int>(ends.size());
        ends.push_back(key);
        efaces.emplace_back();
      }
      efaces[eid[key]].push_back(fi);
      Need(efaces[eid[key]].size() <= 2, "edge with more than two faces");
    }
  }
  std::vector<V3> fp(nf);
  for (int fi = 0; fi < nf; ++fi) {
    for (int c : s.f[fi]) fp[fi] = Add(fp[fi], s.v.at(c));
    fp[fi] = Mul(fp[fi], 1.0 / static_cast<double>(s.f[fi].size()));
  }
  const int ne = static_cast<int>(ends.size());
  std::vector<V3> mid(ne), ep(ne);
  for (int e = 0; e < ne; ++e) {
    mid[e] = Mul(Add(s.v[ends[e].first], s.v[ends[e].second]), 0.5);
    ep[e] = mid[e];
    if (smooth && efaces[e].size() == 2) ep[e] = Mul(Add(Add(s.v[ends[e].first], s.v[ends[e].second]), Add(fp[efaces[e][0]], fp[efaces[e][1]])), 0.25);
  }
  std::vector<V3> vp = s.v;
  if (smooth) {
    std::vector<std::vector<int>> vf(nv), ve(nv);
    for (int fi = 0; fi < nf; ++fi)
      for (int c : s.f[fi]) vf[c].push_back(fi);
    for (int e = 0; e < ne; ++e) {
      ve[ends[e].first].push_back(e);
      ve[ends[e].second].push_back(e);
    }
    for (int v = 0; v < nv; ++v) {
      std::vector<int> boundary;
      for (int e : ve[v])
        if (efaces[e].size() == 1) boundary.push_back(e);
      if (boundary.size() == 2) {
        V3 far_ends;
        for (int e : boundary) far_ends = Add(far_ends, s.v[ends[e].first == v ? ends[e].second : ends[e].first]);
        vp[v] = Mul(Add(Mul(s.v[v], 6.0), far_ends), 1.0 / 8.0);
      } else if (boundary.empty() && !ve[v].empty()) {
        V3 fsum, rsum;
        for (int fi : vf[v]) fsum = Add(fsum, fp[fi]);
        for (int e : ve[v]) rsum = Add(rsum, mid[e]);
        const double n = static_cast<double>(ve[v].size());
        const V3 favg = Mul(fsum, 1.0 / static_cast<double>(vf[v].size()));
        const V3 ravg = Mul(rsum, 1.0 / n);
        vp[v] = Mul(Add(Add(favg, Mul(ravg, 2.0)), Mul(s.v[v], n - 3.0)), 1.0 / n);
      }
    }
  }
  Soup out;
  out.v = vp;
  out.v.insert(out.v.end(), fp.begin(), fp.end());
  out.v.insert(out.v.end(), ep.begin(), ep.end());
  for (int fi = 0; fi < nf; ++fi) {
    const std::vector<int>& f = s.f[fi];
    const std::size_t n = f.size();
    for (std::size_t i = 0; i < n; ++i)
      out.f.push_back({f[i], nv + nf + edge_of(f[i], f[(i + 1) % n]), nv + fi, nv + nf + edge_of(f[(i + n - 1) % n], f[i])});
  }
  return out;
}

}  // namespace

Soup Subdivide(const Soup& soup, int levels, bool smooth) {
  CheckSoup(soup);
  Need(levels >= 0 && levels <= 5, "levels outside 0..5");
  Soup cur = soup;
  for (int l = 0; l < levels; ++l) cur = SubdivideOnce(cur, smooth);
  return cur;
}

Soup Wireframe(const Soup& soup, double thickness) {
  CheckSoup(soup);
  Need(std::isfinite(thickness) && thickness > 0.0, "thickness must be positive");
  Soup out;
  out.v = soup.v;
  for (const std::vector<int>& f : soup.f) {
    const std::size_t n = f.size();
    const int base = static_cast<int>(out.v.size());
    std::vector<V3> q(n);
    for (std::size_t i = 0; i < n; ++i) {
      const V3 p = soup.v.at(f[i]);
      const V3 a = Unit(Sub(soup.v.at(f[(i + n - 1) % n]), p)), b = Unit(Sub(soup.v.at(f[(i + 1) % n]), p));
      const double sin_half = std::sqrt((1.0 - Dot(a, b)) / 2.0);
      Need(sin_half > 1e-9 && Len(Add(a, b)) > 1e-9, "collinear or spiked corner");
      q[i] = Add(p, Mul(Unit(Add(a, b)), thickness / sin_half));
    }
    for (std::size_t i = 0; i < n; ++i)
      Need(Dot(Sub(q[(i + 1) % n], q[i]), Sub(soup.v[f[(i + 1) % n]], soup.v[f[i]])) > 0.0, "thickness too large for the face");
    out.v.insert(out.v.end(), q.begin(), q.end());
    for (std::size_t i = 0; i < n; ++i) {
      const std::size_t j = (i + 1) % n;
      out.f.push_back({f[i], f[j], base + static_cast<int>(j), base + static_cast<int>(i)});
    }
  }
  return out;
}

Soup SkinChain(const std::vector<V3>& pts, const std::vector<double>& radii) {
  NeedFinite(pts);
  Need(pts.size() >= 2 && radii.size() == pts.size(), "need two points and one radius per point");
  for (double r : radii) Need(std::isfinite(r) && r > 0.0, "radius must be positive");
  const V3 d = Unit(Sub(pts.at(1), pts.at(0)));
  for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
    const V3 seg = Sub(pts[i + 1], pts[i]);
    Need(Dot(seg, d) > 0.0 && Len(Cross(seg, d)) <= 1e-9 * Len(seg), "chain is not straight");
  }
  const double ax = std::fabs(d.x), ay = std::fabs(d.y), az = std::fabs(d.z);
  const V3 e = (ax <= ay && ax <= az) ? V3{1, 0, 0} : (ay <= az ? V3{0, 1, 0} : V3{0, 0, 1});
  const V3 u = Unit(Cross(d, e));
  const V3 v = Cross(d, u);
  static const double su[4] = {1, -1, -1, 1}, sv[4] = {1, 1, -1, -1};
  Soup out;
  for (std::size_t i = 0; i < pts.size(); ++i)
    for (int k = 0; k < 4; ++k) out.v.push_back(Add(pts[i], Add(Mul(u, su[k] * radii[i]), Mul(v, sv[k] * radii[i]))));
  for (int i = 0; i + 1 < static_cast<int>(pts.size()); ++i)
    for (int k = 0; k < 4; ++k) out.f.push_back({4 * i + k, 4 * i + (k + 1) % 4, 4 * (i + 1) + (k + 1) % 4, 4 * (i + 1) + k});
  const int last = 4 * (static_cast<int>(pts.size()) - 1);
  out.f.push_back({3, 2, 1, 0});
  out.f.push_back({last, last + 1, last + 2, last + 3});
  return out;
}

Soup RemeshBlocks(const Soup& solid, double h, V3 origin) {
  CheckSoup(solid);
  Need(std::isfinite(h) && h > 0.0, "voxel size must be positive");
  Need(!solid.v.empty() && !solid.f.empty(), "empty solid");
  std::vector<V3> pn, pp;
  for (const std::vector<int>& f : solid.f) {
    const V3 n = TwiceVectorArea(solid, f);
    pn.push_back(Unit(n));  // refuses a face of no area
    pp.push_back(solid.v.at(f[0]));
  }
  // The grid extent is worked out in double first and refused before any value is converted to int (a converted out-of-range double is
  // undefined). A non-finite origin coordinate makes its indices infinite or NaN, which the same test refuses.
  std::array<double, 3> lo_d{}, cnt_d{};
  double count = 1.0;
  for (std::size_t a = 0; a < 3; ++a) {
    const int axis = static_cast<int>(a);
    double mn = Axis(solid.v.front(), axis), mx = mn;
    for (const V3& p : solid.v) {
      mn = std::min(mn, Axis(p, axis));
      mx = std::max(mx, Axis(p, axis));
    }
    const double o = Axis(origin, axis);
    lo_d.at(a) = std::floor((mn - o) / h);
    const double hi_d = std::ceil((mx - o) / h);
    Need(std::fabs(lo_d.at(a)) <= 1e9 && std::fabs(hi_d) <= 1e9, "grid more than 1e9 voxels from the origin, or a non-finite origin");
    cnt_d.at(a) = hi_d - lo_d.at(a);
    count *= cnt_d.at(a);
  }
  Need(count <= 100000.0, "more than 100000 cubes in the grid");
  if (count == 0.0) return Soup{};  // a flat solid has no cube on one axis: nothing to scan, and the other two axes may be huge
  std::array<int, 3> lo{}, cnt{};
  for (std::size_t a = 0; a < 3; ++a) {
    lo.at(a) = static_cast<int>(lo_d.at(a));
    cnt.at(a) = static_cast<int>(cnt_d.at(a));
  }
  std::vector<char> solid_cell(static_cast<std::size_t>(count));
  const auto idx = [&](int i, int j, int k) { return static_cast<std::size_t>((i * cnt[1] + j) * cnt[2] + k); };
  const auto is_solid = [&](int i, int j, int k) { return i >= 0 && j >= 0 && k >= 0 && i < cnt[0] && j < cnt[1] && k < cnt[2] && solid_cell.at(idx(i, j, k)) != 0; };
  for (int i = 0; i < cnt[0]; ++i)
    for (int j = 0; j < cnt[1]; ++j)
      for (int k = 0; k < cnt[2]; ++k) {
        const V3 c = {origin.x + (lo[0] + i + 0.5) * h, origin.y + (lo[1] + j + 0.5) * h, origin.z + (lo[2] + k + 0.5) * h};
        bool in = true;
        for (std::size_t f = 0; in && f < pn.size(); ++f) in = Dot(Sub(c, pp[f]), pn[f]) < 0.0;
        solid_cell.at(idx(i, j, k)) = in;
      }
  Soup out;
  std::map<std::array<int, 3>, int> vid;
  const auto vertex = [&](int i, int j, int k) {
    const std::array<int, 3> key{i, j, k};
    auto it = vid.find(key);
    if (it != vid.end()) return it->second;
    const int id = static_cast<int>(out.v.size());
    out.v.push_back({origin.x + (lo[0] + i) * h, origin.y + (lo[1] + j) * h, origin.z + (lo[2] + k) * h});
    vid[key] = id;
    return id;
  };
  // the four corners of the face of cell (i,j,k) toward direction dir (0 -x, 1 +x, 2 -y, 3 +y, 4 -z, 5 +z), counter-clockwise seen from outside
  using Corner = std::array<std::array<int, 3>, 4>;
  static const std::array<Corner, 6> corner = {{{{{0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {0, 1, 0}}}, {{{1, 0, 0}, {1, 1, 0}, {1, 1, 1}, {1, 0, 1}}},
                                                {{{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}}}, {{{0, 1, 0}, {0, 1, 1}, {1, 1, 1}, {1, 1, 0}}},
                                                {{{0, 0, 0}, {0, 1, 0}, {1, 1, 0}, {1, 0, 0}}}, {{{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}}}}};
  static const std::array<std::array<int, 3>, 6> step = {{{{-1, 0, 0}}, {{1, 0, 0}}, {{0, -1, 0}}, {{0, 1, 0}}, {{0, 0, -1}}, {{0, 0, 1}}}};
  for (int i = 0; i < cnt[0]; ++i)
    for (int j = 0; j < cnt[1]; ++j)
      for (int k = 0; k < cnt[2]; ++k) {
        if (!is_solid(i, j, k)) continue;
        for (int d = 0; d < 6; ++d) {
          const auto& st = step.at(static_cast<std::size_t>(d));
          if (is_solid(i + st[0], j + st[1], k + st[2])) continue;
          std::vector<int> quad;
          for (const auto& c : corner.at(static_cast<std::size_t>(d))) quad.push_back(vertex(i + c[0], j + c[1], k + c[2]));
          out.f.push_back(quad);
        }
      }
  return out;
}

std::vector<V3> NormalEdit(const std::vector<V3>& pts, const std::vector<V3>& current, NormalMode mode, V3 target, double mix, bool invert) {
  NeedFinite(pts);
  NeedFinite(current);
  Need(Finite(target), "non-finite target");
  Need(pts.size() == current.size(), "one normal per point");
  Need(mix >= 0.0 && mix <= 1.0, "mix outside [0, 1]");
  std::vector<V3> out;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    V3 dir = UnitOrZero(mode == NormalMode::Radial ? Sub(pts[i], target) : Sub(target, pts[i]));
    if (invert) dir = Mul(dir, -1.0);
    const V3 sum = Add(Mul(current[i], 1.0 - mix), Mul(dir, mix));
    out.push_back(Len(sum) > 0.0 ? Unit(sum) : current[i]);
  }
  return out;
}

std::vector<V3> WeightedNormals(const Soup& soup, NormalWeighting weighting) {
  CheckSoup(soup);
  std::vector<V3> sum(soup.v.size());
  for (const std::vector<int>& f : soup.f) {
    const V3 va = TwiceVectorArea(soup, f);
    const double area = Len(va);
    if (area <= 0.0) continue;
    const V3 n = UnitOrZero(va);
    const std::size_t m = f.size();
    for (std::size_t i = 0; i < m; ++i) {
      const V3 p = soup.v[f[i]];
      double w = area;
      if (weighting != NormalWeighting::Area) {
        const double angle = std::acos(std::clamp(Dot(Unit(Sub(soup.v[f[(i + m - 1) % m]], p)), Unit(Sub(soup.v[f[(i + 1) % m]], p))), -1.0, 1.0));
        w = weighting == NormalWeighting::Angle ? angle : area * angle;
      }
      sum[f[i]] = Add(sum[f[i]], Mul(n, w));
    }
  }
  for (V3& n : sum) n = UnitOrZero(n);
  return sum;
}

}  // namespace dino8::kernel::modsq29
