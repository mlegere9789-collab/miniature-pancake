// Shared checks of the modifiers family: one function per kind of clause, each looping over the cases of one Register row.
// Expected values are in data/fam_modifiers_data.h (Python oracle); nothing here computes an expectation from the code under test
// (Measure below measures the output soup with plain fan triangles and set-based edge counting, the same definitions the oracle uses).
#pragma once

#include <cmath>
#include <exception>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/modifiers_sq29.h"
#include "fam_harness.h"
#include "fam_modifiers_types.h"
#include "test_registry.h"

namespace fam_modifiers {

namespace ms = dino8::kernel::modsq29;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) {
  const std::string msg = famh::Where(row, label, what.c_str());
  d8test::Check(ok, msg.c_str());
}

inline ms::V3 V(const P3& p) { return {p.x, p.y, p.z}; }
inline std::vector<ms::V3> Vs(const std::vector<P3>& ps) {
  std::vector<ms::V3> out;
  for (const P3& p : ps) out.push_back(V(p));
  return out;
}
inline ms::V3 Prm3(const std::vector<double>& p, size_t i) { return {p[i], p[i + 1], p[i + 2]}; }
inline ms::Soup SoupOf(const Case& c) { return {Vs(c.pts), c.faces}; }

// What one case produced.
struct Out {
  std::vector<ms::V3> pts;
  ms::Faces faces;
  std::vector<double> w;
};

inline Out Run(int op, const Case& c) {
  const std::vector<double>& p = c.prm;
  Out o;
  switch (op) {
    case 0: o.pts = ms::CastVertices(Vs(c.pts), Prm3(p, 3), static_cast<ms::CastShape>(static_cast<int>(p[0])), p[1], p[2]); break;
    case 1: {
      if (p[0] < 0.0) {  // dir -1: the vertex normals themselves
        o.pts = ms::VertexNormals(SoupOf(c));
        break;
      }
      ms::DisplaceTexture t;
      t.ramp = p[3] != 0.0;
      t.value = p[4];
      t.axis = static_cast<int>(p[5]);
      t.lo = p[6];
      t.hi = p[7];
      o.pts = ms::DisplaceVertices(SoupOf(c), static_cast<ms::DisplaceDir>(static_cast<int>(p[0])), p[1], p[2], t);
      break;
    }
    case 2: {
      ms::LatticeSpec l;
      l.lo = Prm3(p, 0);
      l.hi = Prm3(p, 3);
      l.nx = static_cast<int>(p[6]);
      l.ny = static_cast<int>(p[7]);
      l.nz = static_cast<int>(p[8]);
      l.ctrl = Vs(c.aux);
      o.pts = ms::LatticeDeform(Vs(c.pts), l);
      break;
    }
    case 3: o.pts = ms::WarpVertices(Vs(c.pts), Prm3(p, 0), Prm3(p, 3), p[6], static_cast<ms::Falloff>(static_cast<int>(p[7])), p[8]); break;
    case 4: o.pts = ms::WaveVertices(Vs(c.pts), static_cast<int>(p[0]), p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]); break;
    case 5:  // prm[0] 5: plane (point, normal, offset); 6: sphere (centre, radius, offset)
      if (p[0] == 5.0) o.pts = ms::ShrinkwrapToPlane(Vs(c.pts), Prm3(p, 1), Prm3(p, 4), p[7]);
      else o.pts = ms::ShrinkwrapToSphere(Vs(c.pts), Prm3(p, 1), p[4], p[5]);
      break;
    case 7: o.pts = ms::CurveBend(Vs(c.pts), p[0]); break;
    case 8: {
      std::vector<ms::Bone> bones;
      for (const std::vector<double>& b : c.bones) {
        ms::Bone bone;
        bone.pivot = {b[0], b[1], b[2]};
        bone.axis = {b[3], b[4], b[5]};
        bone.translation = {b[6], b[7], b[8]};
        bone.angle = b[9];
        bones.push_back(bone);
      }
      std::vector<std::vector<ms::BoneWeight>> weights;
      for (const auto& list : c.bw) {
        weights.emplace_back();
        for (const auto& e : list) weights.back().push_back({e.first, e.second});
      }
      o.pts = ms::ArmatureDeform(Vs(c.pts), bones, weights);
      break;
    }
    case 9: o.pts = ms::AnchorDeform(Vs(c.pts), Prm3(p, 0), Prm3(p, 3), p[6], p[7], static_cast<ms::Falloff>(static_cast<int>(p[8])), p[9], c.w1); break;
    case 10: o.pts = ms::LaplacianSmooth(SoupOf(c), p[0], static_cast<int>(p[1]), c.w1); break;
    case 11: o.pts = ms::UvProject(Vs(c.pts), Prm3(p, 0), Prm3(p, 3), Prm3(p, 6), p[9], p[10], p[11], p[12]); break;
    case 12: o.pts = ms::UvWarp(Vs(c.pts), p[0], p[1], p[2], p[3], p[4], p[5], p[6]); break;
    case 13: o.w = ms::WeightMix(c.w1, c.w2, static_cast<ms::MixMode>(static_cast<int>(p[0])), static_cast<ms::MixSet>(static_cast<int>(p[1])), p[2]); break;
    case 14: {
      const ms::Soup r = ms::Subdivide(SoupOf(c), static_cast<int>(p[0]), p[1] != 0.0);
      o.pts = r.v;
      o.faces = r.f;
      break;
    }
    case 15: {
      const ms::Soup r = ms::Wireframe(SoupOf(c), p[0]);
      o.pts = r.v;
      o.faces = r.f;
      break;
    }
    case 16: {
      const ms::Soup r = ms::SkinChain(Vs(c.pts), c.w1);
      o.pts = r.v;
      o.faces = r.f;
      break;
    }
    case 17: {
      const ms::Soup r = ms::RemeshBlocks(SoupOf(c), p[0], Prm3(p, 1));
      o.pts = r.v;
      o.faces = r.f;
      break;
    }
    case 18: o.pts = ms::NormalEdit(Vs(c.pts), Vs(c.aux), static_cast<ms::NormalMode>(static_cast<int>(p[0])), Prm3(p, 1), p[4], p[5] != 0.0); break;
    default: o.pts = ms::WeightedNormals(SoupOf(c), static_cast<ms::NormalWeighting>(static_cast<int>(p[0]))); break;
  }
  return o;
}

inline bool Within(double got, double want, double tol) { return std::fabs(got - want) <= tol; }

// Cases that expect point lists (chk bit 1): same count, every coordinate within the case's tolerance.
inline void CheckPoints(const char* row, int op, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    if (c.throws || (c.chk & 1) == 0) continue;
    try {
      const Out o = Run(op, c);
      const bool same = o.pts.size() == c.exp_pts.size();
      Ck(same, row, c.label, "the result has " + std::to_string(o.pts.size()) + " points, expected " + std::to_string(c.exp_pts.size()));
      if (!same) continue;
      for (size_t i = 0; i < o.pts.size(); ++i) {
        const ms::V3& g = o.pts[i];
        const P3& x = c.exp_pts[i];
        Ck(Within(g.x, x.x, c.tol) && Within(g.y, x.y, c.tol) && Within(g.z, x.z, c.tol), row, c.label,
           "point " + std::to_string(i) + " is (" + std::to_string(g.x) + ", " + std::to_string(g.y) + ", " + std::to_string(g.z) + "), expected (" + std::to_string(x.x) + ", " +
               std::to_string(x.y) + ", " + std::to_string(x.z) + ")");
      }
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
  }
}

// Cases that expect a weight list (chk bit 4).
inline void CheckWeights(const char* row, int op, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    if (c.throws || (c.chk & 4) == 0) continue;
    try {
      const Out o = Run(op, c);
      const bool same = o.w.size() == c.exp_w.size();
      Ck(same, row, c.label, "the result has " + std::to_string(o.w.size()) + " weights, expected " + std::to_string(c.exp_w.size()));
      if (!same) continue;
      for (size_t i = 0; i < o.w.size(); ++i)
        Ck(Within(o.w[i], c.exp_w[i], c.tol), row, c.label, "weight " + std::to_string(i) + " is " + std::to_string(o.w[i]) + ", expected " + std::to_string(c.exp_w[i]));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
  }
}

// What is measured on a result soup: vertices that a face uses, edges, faces, area and signed volume (fan triangles).
struct Measured {
  double v = 0, e = 0, f = 0, area = 0, volume = 0;
  double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};  // bounding box of the vertices that a face uses
};

inline Measured Measure(const Out& o) {
  Measured m;
  std::set<int> used;
  std::set<std::pair<int, int>> edges;
  for (const std::vector<int>& f : o.faces) {
    for (size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      used.insert(a);
      edges.insert({a < b ? a : b, a < b ? b : a});
    }
    for (size_t k = 1; k + 1 < f.size(); ++k) {
      const ms::V3 a = o.pts[f[0]], b = o.pts[f[k]], c = o.pts[f[k + 1]];
      const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
      const double cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
      m.area += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
      m.volume += (a.x * (b.y * c.z - b.z * c.y) + a.y * (b.z * c.x - b.x * c.z) + a.z * (b.x * c.y - b.y * c.x)) / 6.0;
    }
  }
  bool first = true;
  for (int v : used) {
    const double xyz[3] = {o.pts[static_cast<size_t>(v)].x, o.pts[static_cast<size_t>(v)].y, o.pts[static_cast<size_t>(v)].z};
    for (int a = 0; a < 3; ++a) {
      if (first || xyz[a] < m.lo[a]) m.lo[a] = xyz[a];
      if (first || xyz[a] > m.hi[a]) m.hi[a] = xyz[a];
    }
    first = false;
  }
  m.v = static_cast<double>(used.size());
  m.e = static_cast<double>(edges.size());
  m.f = static_cast<double>(o.faces.size());
  return m;
}

// Cases that expect an exact face list (chk bit 2) and/or measured counts, area and volume (mask bits).
inline void CheckStructure(const char* row, int op, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    if (c.throws || ((c.chk & 2) == 0 && c.mask == 0)) continue;
    try {
      const Out o = Run(op, c);
      if (c.chk & 2) Ck(o.faces == c.exp_faces, row, c.label, "the face list (" + std::to_string(o.faces.size()) + " faces) equals the expected list of " + std::to_string(c.exp_faces.size()));
      if (c.mask == 0) continue;
      const Measured m = Measure(o);
      const double got[11] = {m.v, m.e, m.f, m.area, m.volume, m.lo[0], m.lo[1], m.lo[2], m.hi[0], m.hi[1], m.hi[2]};
      static const char* const names[11] = {"vertex count", "edge count", "face count", "area", "volume", "lowest x", "lowest y", "lowest z", "highest x", "highest y", "highest z"};
      for (int k = 0; k < 11; ++k) {
        if ((c.mask & (1 << k)) == 0) continue;
        const double want = c.num[static_cast<size_t>(k)];
        const double tol = c.tol * (std::fabs(want) > 1.0 ? std::fabs(want) : 1.0);
        Ck(Within(got[k], want, tol), row, c.label, std::string(names[k]) + " is " + std::to_string(got[k]) + ", expected " + std::to_string(want));
      }
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
  }
}

// Cases that must be refused with std::invalid_argument (any other outcome, including another exception type, fails).
inline void CheckRefusals(const char* row, int op, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    if (!c.throws) continue;
    bool refused = false;
    std::string other;
    try {
      (void)Run(op, c);
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (const std::exception& e) {
      other = std::string(" (another exception: ") + e.what() + ")";
    }
    Ck(refused, row, c.label, "the call is refused with std::invalid_argument" + other);
  }
}

}  // namespace fam_modifiers
