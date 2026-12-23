// Shared checks of the meshops family: one function per clause, each looping over the cases of one Register row.
// Expected values are in data/fam_meshops_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <algorithm>
#include <cmath>
#include <exception>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_sq28.h"
#include "dino8/kernel/vertex_weights.h"
#include "fam_harness.h"
#include "fam_meshops_types.h"
#include "test_registry.h"

namespace fammo {

using dino8::kernel::Mesh;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) {
  const std::string msg = famh::Where(row, label, what.c_str());
  d8test::Check(ok, msg.c_str());
}

inline Mesh Build(const MeshIn& in) {
  Mesh m;
  for (const Pt3& p : in.v) m.raw().m_V.Append(ON_3fPoint(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)));
  for (const auto& f : in.f) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f.size() > 3 ? f[3] : f[2];
    m.raw().m_F.Append(face);
  }
  return m;
}

// What is measured on a result mesh (only vertices that a face uses count).
struct Measured {
  int V = 0, E = 0, F = 0, raw_vertices = 0;
  double area = 0.0, volume = 0.0;
  bool closed = false;
  std::vector<Pt3> pts;
  std::vector<FaceT> faces;
};

inline Measured Measure(const Mesh& m) {
  Measured r;
  const ON_Mesh& raw = m.raw();
  std::set<int> used;
  std::set<std::pair<int, int>> edges;
  for (int i = 0; i < raw.m_F.Count(); ++i) {
    const ON_MeshFace& f = raw.m_F[i];
    const int n = f.IsQuad() ? 4 : 3;
    FaceT t{{0, 0, 0, 0, 0, 0}, n};
    for (int k = 0; k < n; ++k) {
      const int a = f.vi[k], b = f.vi[(k + 1) % n];
      used.insert(a);
      edges.insert({std::min(a, b), std::max(a, b)});
      const ON_3fPoint pa = raw.m_V[a], pb = raw.m_V[b];
      t.d[0] += pa.x / n;
      t.d[1] += pa.y / n;
      t.d[2] += pa.z / n;
      t.d[3] += 0.5 * (static_cast<double>(pa.y) * pb.z - static_cast<double>(pa.z) * pb.y);
      t.d[4] += 0.5 * (static_cast<double>(pa.z) * pb.x - static_cast<double>(pa.x) * pb.z);
      t.d[5] += 0.5 * (static_cast<double>(pa.x) * pb.y - static_cast<double>(pa.y) * pb.x);
    }
    r.faces.push_back(t);
  }
  for (int v : used) r.pts.push_back({raw.m_V[v].x, raw.m_V[v].y, raw.m_V[v].z});
  r.V = static_cast<int>(used.size());
  r.E = static_cast<int>(edges.size());
  r.F = raw.m_F.Count();
  r.raw_vertices = raw.m_V.Count();
  r.area = m.Area();
  r.closed = m.IsClosedManifold();
  r.volume = r.closed ? m.Volume() : 0.0;
  return r;
}

inline Mesh Apply(const GeoCase& c, const Mesh& in) {
  using namespace dino8::kernel;
  switch (c.op) {
    case 0: return ExtrudeIndividualFaces(in, c.sel, c.d);
    case 1: return ExtrudeFaceRegion(in, c.sel, c.d);
    case 2: {
      std::vector<MeshEdgeKey> e(c.edges.begin(), c.edges.end());
      return ExtrudeMeshEdges(in, e, Vector3d(c.vec[0], c.vec[1], c.vec[2]));
    }
    case 3: return ExtrudeRepeat(in, c.sel, c.d, c.count);
    case 4: {
      std::vector<Point3d> profile;
      for (const Pt3& p : c.in.v) profile.push_back(Point3d(p.x, p.y, p.z));
      return ScrewPolyline(profile, Point3d(c.vec[0], c.vec[1], c.vec[2]), Vector3d(c.prm[0], c.prm[1], c.prm[2]), c.d, c.count, c.prm.size() > 4 ? c.prm[4] : 0.0, c.prm.size() > 3 ? static_cast<int>(c.prm[3]) : 1, c.ip != 0);
    }
    case 5: return FillHolesBySides(in, c.ip);
    default: return MakeFacesPlanar(in, c.sel, c.d, c.count);
  }
}

inline bool Within(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// every expected entry is matched by a distinct actual entry within `tol` in every component
template <typename T, typename Eq>
inline int FirstUnmatched(const std::vector<T>& expected, const std::vector<T>& actual, Eq eq) {
  std::vector<char> taken(actual.size(), 0);
  for (size_t i = 0; i < expected.size(); ++i) {
    bool found = false;
    for (size_t j = 0; j < actual.size() && !found; ++j) {
      if (taken[j] || !eq(expected[i], actual[j])) continue;
      taken[j] = 1;
      found = true;
    }
    if (!found) return static_cast<int>(i);
  }
  return -1;
}

inline void CheckGeoCounts(const char* row, const std::vector<GeoCase>& cases) {
  for (const GeoCase& c : cases) {
    if (c.throws) continue;
    Measured m;
    bool threw = false;
    try {
      m = Measure(Apply(c, Build(c.in)));
    } catch (const std::exception& e) {
      threw = true;
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
    if (threw) continue;
    const GeoExpect& x = c.exp;
    Ck(m.V == x.V, row, c.label, "vertex count " + std::to_string(m.V) + " expected " + std::to_string(x.V));
    Ck(m.raw_vertices == m.V, row, c.label, "no unused vertex is left in the result (stored " + std::to_string(m.raw_vertices) + ", used " + std::to_string(m.V) + ")");
    Ck(m.E == x.E, row, c.label, "edge count " + std::to_string(m.E) + " expected " + std::to_string(x.E));
    Ck(m.F == x.F, row, c.label, "face count " + std::to_string(m.F) + " expected " + std::to_string(x.F));
    Ck(Within(m.area, x.area, c.tol), row, c.label, "area " + std::to_string(m.area) + " expected " + std::to_string(x.area));
    Ck(m.closed == (x.closed != 0), row, c.label, std::string("closed manifold flag ") + (m.closed ? "true" : "false"));
    if (x.closed != 0) Ck(Within(m.volume, x.volume, c.tol), row, c.label, "volume " + std::to_string(m.volume) + " expected " + std::to_string(x.volume));
  }
}

inline void CheckGeoShape(const char* row, const std::vector<GeoCase>& cases) {
  for (const GeoCase& c : cases) {
    if (c.throws) continue;
    Measured m;
    try {
      m = Measure(Apply(c, Build(c.in)));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
      continue;
    }
    const GeoExpect& x = c.exp;
    const double tol = c.tol;
    const int bad_pt = FirstUnmatched(x.pts, m.pts, [tol](const Pt3& a, const Pt3& b) { return Within(a.x, b.x, tol) && Within(a.y, b.y, tol) && Within(a.z, b.z, tol); });
    Ck(bad_pt < 0 && x.pts.size() == m.pts.size(), row, c.label, "vertex positions match (first unmatched expected point index " + std::to_string(bad_pt) + ")");
    if (x.faces_checked != 0) {
      const int bad_f = FirstUnmatched(x.faces, m.faces, [tol](const FaceT& a, const FaceT& b) {
        if (a.n != b.n) return false;
        for (int k = 0; k < 6; ++k)
          if (!Within(a.d[k], b.d[k], tol)) return false;
        return true;
      });
      Ck(bad_f < 0 && x.faces.size() == m.faces.size(), row, c.label, "face centroids, vector areas and corner counts match (first unmatched expected face " + std::to_string(bad_f) + ")");
    }
  }
}

inline void CheckGeoThrows(const char* row, const std::vector<GeoCase>& cases) {
  int refused = 0;
  for (const GeoCase& c : cases) {
    if (!c.throws) continue;
    bool ok = false;
    try {
      (void)Apply(c, Build(c.in));
    } catch (const std::invalid_argument&) {
      ok = true;
    } catch (...) {
    }
    ++refused;
    Ck(ok, row, c.label, "the invalid input is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

inline bool SameMesh(const Mesh& a, const Mesh& b) {
  const ON_Mesh& x = a.raw();
  const ON_Mesh& y = b.raw();
  if (x.m_V.Count() != y.m_V.Count() || x.m_F.Count() != y.m_F.Count()) return false;
  for (int i = 0; i < x.m_V.Count(); ++i)
    if (x.m_V[i].x != y.m_V[i].x || x.m_V[i].y != y.m_V[i].y || x.m_V[i].z != y.m_V[i].z) return false;
  for (int i = 0; i < x.m_F.Count(); ++i)
    for (int k = 0; k < 4; ++k)
      if (x.m_F[i].vi[k] != y.m_F[i].vi[k]) return false;
  return true;
}

inline void CheckGeoInputUnchanged(const char* row, const std::vector<GeoCase>& cases) {
  for (const GeoCase& c : cases) {
    const Mesh before = Build(c.in);
    const Mesh work = Build(c.in);
    try {
      (void)Apply(c, work);
    } catch (...) {
    }
    Ck(SameMesh(before, work), row, c.label, "the input mesh is the same after the call");
  }
}

inline std::vector<dino8::kernel::MeshEdgeKey> Keys(const std::vector<std::pair<int, int>>& v) {
  return std::vector<dino8::kernel::MeshEdgeKey>(v.begin(), v.end());
}

inline void CheckShadeResult(const char* row, const std::vector<ShadeCase>& cases) {
  for (const ShadeCase& c : cases) {
    if (c.throws) continue;
    try {
      const dino8::kernel::ShadeSmoothResult r = dino8::kernel::ShadeSmoothByAngle(Build(c.in), c.angle, c.keep != 0, Keys(c.existing));
      Ck(r.smooth, row, c.label, "every face is smooth-shaded");
      const std::vector<std::pair<int, int>> got(r.sharp_edges.begin(), r.sharp_edges.end());
      Ck(got == c.sharp, row, c.label, "sharp edge list has " + std::to_string(got.size()) + " edges, expected " + std::to_string(c.sharp.size()) + " and the same pairs");
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
  }
}

inline void CheckShadeThrows(const char* row, const std::vector<ShadeCase>& cases) {
  int refused = 0;
  for (const ShadeCase& c : cases) {
    if (!c.throws) continue;
    bool ok = false;
    try {
      (void)dino8::kernel::ShadeSmoothByAngle(Build(c.in), c.angle, c.keep != 0, Keys(c.existing));
    } catch (const std::invalid_argument&) {
      ok = true;
    } catch (...) {
    }
    ++refused;
    Ck(ok, row, c.label, "the invalid limit is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

inline void CheckShadeInputUnchanged(const char* row, const std::vector<ShadeCase>& cases) {
  for (const ShadeCase& c : cases) {
    const Mesh before = Build(c.in);
    const Mesh work = Build(c.in);
    try {
      (void)dino8::kernel::ShadeSmoothByAngle(work, c.angle, c.keep != 0, Keys(c.existing));
    } catch (...) {
    }
    Ck(SameMesh(before, work), row, c.label, "the input mesh is the same after the call");
  }
}

inline dino8::kernel::VertexGroupSet MakeSet(const WeightCase& c) {
  int groups = 1;
  for (const auto& v : c.weights)
    for (const auto& gw : v) groups = std::max(groups, gw.first + 1);
  dino8::kernel::VertexGroupSet set(static_cast<int>(c.weights.size()));
  for (int g = 0; g < groups; ++g) dino8::kernel::AddVertexGroup(set, "g" + std::to_string(g));
  for (size_t v = 0; v < c.weights.size(); ++v)
    for (const auto& gw : c.weights[v]) set.weights[v][gw.first] = static_cast<float>(gw.second);
  return set;
}

inline void CheckWeightValues(const char* row, const std::vector<WeightCase>& cases) {
  for (const WeightCase& c : cases) {
    if (c.throws) continue;
    dino8::kernel::VertexGroupSet set = MakeSet(c);
    dino8::kernel::NormalizeAllGroups(set, c.locked);
    for (size_t v = 0; v < c.exp.size(); ++v)
      for (const auto& gw : c.exp[v]) {
        float w = -1.0f;
        const bool member = set.Weight(static_cast<int>(v), gw.first, w);
        Ck(member && Within(w, gw.second, 1e-6), row, c.label, "vertex " + std::to_string(v) + " group " + std::to_string(gw.first) + " weight " + std::to_string(w) + " expected " + std::to_string(gw.second));
      }
  }
}

inline void CheckWeightMembership(const char* row, const std::vector<WeightCase>& cases) {
  for (const WeightCase& c : cases) {
    if (c.throws) continue;
    dino8::kernel::VertexGroupSet set = MakeSet(c);
    dino8::kernel::NormalizeAllGroups(set, c.locked);
    for (size_t v = 0; v < c.exp.size(); ++v) {
      std::set<int> want;
      for (const auto& gw : c.exp[v]) want.insert(gw.first);
      std::set<int> got;
      for (const auto& kv : set.weights[v]) got.insert(kv.first);
      Ck(want == got, row, c.label, "vertex " + std::to_string(v) + " keeps exactly its groups");
    }
  }
}

inline void CheckWeightThrows(const char* row, const std::vector<WeightCase>& cases) {
  int refused = 0;
  for (const WeightCase& c : cases) {
    if (!c.throws) continue;
    bool ok = false;
    try {
      dino8::kernel::VertexGroupSet set = MakeSet(c);
      dino8::kernel::NormalizeAllGroups(set, c.locked);
    } catch (const std::invalid_argument&) {
      ok = true;
    } catch (...) {
    }
    ++refused;
    Ck(ok, row, c.label, "the invalid locked group is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

}  // namespace fammo
