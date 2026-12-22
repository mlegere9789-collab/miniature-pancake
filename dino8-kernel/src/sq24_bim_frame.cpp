#include "dino8/kernel/sq24_bim_frame.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace dino8::kernel {
namespace {

FrV3 Sub(const FrV3& a, const FrV3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double Dot(const FrV3& a, const FrV3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
FrV3 Cross(const FrV3& a, const FrV3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Len(const FrV3& a) { return std::sqrt(Dot(a, a)); }

int FindOrAddNode(std::vector<FrV3>& nodes, const FrV3& p, double tol) {
  for (size_t i = 0; i < nodes.size(); ++i) {
    if (Len(Sub(nodes[i], p)) <= tol) return static_cast<int>(i);
  }
  nodes.push_back(p);
  return static_cast<int>(nodes.size()) - 1;
}

// v with its component along the unit vector u removed, normalised; false when nothing is left.
bool PerpendicularUnit(const FrV3& v, const FrV3& u, FrV3& out) {
  const double d = Dot(v, u);
  const FrV3 w = {v.x - d * u.x, v.y - d * u.y, v.z - d * u.z};
  const double l = Len(w);
  if (!(l > 1e-9 * std::fmax(Len(v), 1e-300))) return false;
  out = {w.x / l, w.y / l, w.z / l};
  return true;
}

}  // namespace

FrameModel LinesToBeams(const std::vector<BeamCurve>& curves, double merge_tol, int first_id) {
  FrameModel m;
  if (!(merge_tol >= 0)) {
    m.error = "negative merge tolerance";
    return m;
  }
  int next_id = first_id;
  for (size_t ci = 0; ci < curves.size(); ++ci) {
    const BeamCurve& c = curves[ci];
    if (c.points.size() < 2) {
      m.error = "curve " + std::to_string(ci) + " has fewer than two points";
      m.nodes.clear();
      m.beams.clear();
      return m;
    }
    for (size_t k = 0; k + 1 < c.points.size(); ++k) {
      const int a = FindOrAddNode(m.nodes, c.points[k], merge_tol);
      const int b = FindOrAddNode(m.nodes, c.points[k + 1], merge_tol);
      if (a == b) {
        ++m.dropped_segments;
        continue;
      }
      FrameBeam beam;
      beam.id = next_id++;
      beam.node_a = a;
      beam.node_b = b;
      beam.curve = static_cast<int>(ci);
      beam.cross_section = c.cross_section;
      beam.colour = c.colour;
      beam.name = c.name;
      const FrV3 d = Sub(m.nodes[b], m.nodes[a]);
      beam.length = Len(d);
      beam.lx = {d.x / beam.length, d.y / beam.length, d.z / beam.length};
      FrV3 z;
      if (c.has_custom_z) {
        if (!PerpendicularUnit(c.custom_z, beam.lx, z)) {
          m.error = "curve " + std::to_string(ci) + " has a custom Z that is zero or parallel to the element";
          m.nodes.clear();
          m.beams.clear();
          return m;
        }
      } else {
        const FrV3 ez = {0, 0, 1};
        if (!PerpendicularUnit(ez, beam.lx, z)) PerpendicularUnit({1, 0, 0}, beam.lx, z);
      }
      beam.lz = z;
      beam.ly = Cross(beam.lz, beam.lx);
      m.beams.push_back(beam);
    }
  }
  m.ok = true;
  return m;
}

namespace {

// Closest points of segments p0-p1 and q0-q1: parameters s, t in [0, 1] (the standard clamped solution of the two-parameter least squares).
void ClosestOnSegments(const FrV3& p0, const FrV3& p1, const FrV3& q0, const FrV3& q1, double& s, double& t) {
  const FrV3 d1 = Sub(p1, p0), d2 = Sub(q1, q0), r = Sub(p0, q0);
  const double a = Dot(d1, d1), e = Dot(d2, d2), f = Dot(d2, r);
  auto clamp01 = [](double v) { return v < 0 ? 0.0 : (v > 1 ? 1.0 : v); };
  const double c = Dot(d1, r);
  const double b = Dot(d1, d2);
  const double denom = a * e - b * b;
  s = denom > 1e-14 * a * e ? clamp01((b * f - c * e) / denom) : 0.0;
  t = (b * s + f) / e;
  if (t < 0) {
    t = 0;
    s = clamp01(-c / a);
  } else if (t > 1) {
    t = 1;
    s = clamp01((b - c) / a);
  }
}

}  // namespace

std::vector<FrameLink> ConnectNearbyBeams(const std::vector<FrV3>& nodes, const std::vector<FrameBeam>& beams, const LinkOptions& opt) {
  std::vector<FrameLink> cand;
  for (size_t i = 0; i < beams.size(); ++i) {
    for (size_t j = i + 1; j < beams.size(); ++j) {
      const FrameBeam& A = beams[i];
      const FrameBeam& B = beams[j];
      if (A.node_a == B.node_a || A.node_a == B.node_b || A.node_b == B.node_a || A.node_b == B.node_b) continue;
      double s = 0, t = 0;
      ClosestOnSegments(nodes[A.node_a], nodes[A.node_b], nodes[B.node_a], nodes[B.node_b], s, t);
      FrameLink l;
      l.beam_a = static_cast<int>(i);
      l.beam_b = static_cast<int>(j);
      l.ta = s;
      l.tb = t;
      const FrV3 a0 = nodes[A.node_a], a1 = nodes[A.node_b], b0 = nodes[B.node_a], b1 = nodes[B.node_b];
      l.pa = {a0.x + s * (a1.x - a0.x), a0.y + s * (a1.y - a0.y), a0.z + s * (a1.z - a0.z)};
      l.pb = {b0.x + t * (b1.x - b0.x), b0.y + t * (b1.y - b0.y), b0.z + t * (b1.z - b0.z)};
      l.length = Len(Sub(l.pa, l.pb));
      if (!(l.length < opt.threshold) || !(l.length > 0)) continue;
      if (opt.max_link_length > 0 && l.length > opt.max_link_length) continue;
      cand.push_back(l);
    }
  }
  std::stable_sort(cand.begin(), cand.end(), [](const FrameLink& x, const FrameLink& y) { return x.length < y.length; });
  std::vector<int> used(beams.size(), 0);
  std::vector<FrameLink> out;
  for (const FrameLink& l : cand) {
    if (opt.max_per_beam > 0 && (used[l.beam_a] >= opt.max_per_beam || used[l.beam_b] >= opt.max_per_beam)) continue;
    ++used[l.beam_a];
    ++used[l.beam_b];
    out.push_back(l);
  }
  return out;
}

ShellModel MeshToShells(const std::vector<FrV3>& vertices, const std::vector<ShellFace>& faces, const std::vector<ShellPatch>& patches,
                        double merge_tol, bool membrane) {
  ShellModel m;
  if (!(merge_tol >= 0)) {
    m.error = "negative merge tolerance";
    return m;
  }
  for (size_t fi = 0; fi < faces.size(); ++fi) {
    const ShellFace& f = faces[fi];
    if (f.v.size() < 3 || f.v.size() > 4) {
      m.error = "face " + std::to_string(fi) + " is neither a triangle nor a quad";
      return m;
    }
    if (f.patch < 0) {
      m.error = "face " + std::to_string(fi) + " has a negative patch id";
      return m;
    }
    for (int vi : f.v) {
      if (vi < 0 || vi >= static_cast<int>(vertices.size())) {
        m.error = "face " + std::to_string(fi) + " uses a vertex index out of range";
        return m;
      }
    }
  }
  std::vector<int> node_of(vertices.size(), -1);
  for (size_t i = 0; i < vertices.size(); ++i) node_of[i] = FindOrAddNode(m.nodes, vertices[i], merge_tol);
  for (size_t fi = 0; fi < faces.size(); ++fi) {
    const ShellFace& f = faces[fi];
    std::vector<std::array<int, 3>> tris;
    if (f.v.size() == 3) {
      tris.push_back({node_of[f.v[0]], node_of[f.v[1]], node_of[f.v[2]]});
    } else {
      tris.push_back({node_of[f.v[0]], node_of[f.v[1]], node_of[f.v[2]]});
      tris.push_back({node_of[f.v[0]], node_of[f.v[2]], node_of[f.v[3]]});
    }
    bool any = false;
    for (const std::array<int, 3>& t : tris) {
      if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2]) continue;
      ShellElement e;
      e.n0 = t[0];
      e.n1 = t[1];
      e.n2 = t[2];
      e.patch = f.patch;
      if (f.patch < static_cast<int>(patches.size())) {
        e.cross_section = patches[f.patch].cross_section;
        e.material = patches[f.patch].material;
      }
      e.bending = !membrane;
      e.face = static_cast<int>(fi);
      m.elements.push_back(e);
      any = true;
    }
    if (!any) ++m.dropped_faces;
  }
  m.ok = true;
  return m;
}

}  // namespace dino8::kernel
