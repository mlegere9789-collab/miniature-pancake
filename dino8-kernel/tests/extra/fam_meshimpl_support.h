// Shared checks of the meshimpl family: one function per clause, each looping over the cases of one Register row.
// Expected values are in data/fam_meshimpl_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq29.h"
#include "fam_harness.h"
#include "fam_meshimpl_types.h"
#include "fam_meshops_support.h"
#include "test_registry.h"

namespace fammi {

using fammo::Build;
using fammo::Ck;
using fammo::Within;

inline dino8::kernel::NormalWeight W(int w) {
  return w == 0 ? dino8::kernel::NormalWeight::Area : (w == 1 ? dino8::kernel::NormalWeight::Angle : dino8::kernel::NormalWeight::Equal);
}

inline std::vector<bool> FlagsOf(const std::vector<int>& v) { return std::vector<bool>(v.begin(), v.end()); }

inline dino8::kernel::CornerNormals ToCorner(const CornerPts& c) {
  dino8::kernel::CornerNormals out;
  for (const auto& f : c) {
    out.emplace_back();
    for (const fammo::Pt3& p : f) out.back().emplace_back(p.x, p.y, p.z);
  }
  return out;
}

// What one case produced.
struct NormOut {
  std::vector<int> flags;
  dino8::kernel::CornerNormals corners;
  std::vector<dino8::kernel::Vector3d> verts;
};

inline NormOut RunNorm(const NormCase& c) {
  using namespace dino8::kernel;
  const Mesh mesh = Build(c.in);
  NormOut o;
  switch (c.op) {
    case 0: {
      const std::vector<bool> r = ShadeFlatFaces(mesh, FlagsOf(c.flags), c.sel);
      o.flags.assign(r.begin(), r.end());
      o.corners = ShadedCornerNormals(mesh, r, W(c.weight));
      break;
    }
    case 1: {
      const std::vector<bool> r = ShadeFlatAllFaces(mesh);
      o.flags.assign(r.begin(), r.end());
      o.corners = ShadedCornerNormals(mesh, r, W(c.weight));
      break;
    }
    case 2: o.corners = ShadedCornerNormals(mesh, FlagsOf(c.flags), W(c.weight)); break;
    case 7: {
      const std::vector<bool> r = ShadeFlatFaces(mesh, FlagsOf(c.flags), c.sel);
      o.flags.assign(r.begin(), r.end());
      break;
    }
    case 3: o.corners = SplitNormals(mesh, ToCorner(c.cur), c.sel); break;
    case 4: o.corners = AverageNormals(mesh, ToCorner(c.cur), c.sel, W(c.weight)); break;
    case 5: o.corners = MergeNormals(mesh, ToCorner(c.cur), c.sel); break;
    default: {
      std::vector<Vector3d> vn;
      for (const fammo::Pt3& p : c.vn) vn.emplace_back(p.x, p.y, p.z);
      o.verts = SmoothNormalVectors(mesh, vn, c.factor, c.repeat);
      break;
    }
  }
  return o;
}

inline void CheckNormFlags(const char* row, const std::vector<NormCase>& cases) {
  for (const NormCase& c : cases) {
    if (c.throws) continue;
    try {
      const NormOut o = RunNorm(c);
      Ck(o.flags == c.flags_exp, row, c.label, "face flags (" + std::to_string(o.flags.size()) + " entries) equal the expected list of " + std::to_string(c.flags_exp.size()));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
  }
}

inline void CheckNormCorners(const char* row, const std::vector<NormCase>& cases) {
  for (const NormCase& c : cases) {
    if (c.throws) continue;
    try {
      const NormOut o = RunNorm(c);
      bool shape = o.corners.size() == c.corners_exp.size();
      for (size_t i = 0; shape && i < o.corners.size(); ++i) shape = o.corners[i].size() == c.corners_exp[i].size();
      Ck(shape, row, c.label, "corner normal table has the face and corner counts of the mesh");
      if (!shape) continue;
      for (size_t i = 0; i < o.corners.size(); ++i)
        for (size_t k = 0; k < o.corners[i].size(); ++k) {
          const dino8::kernel::Vector3d& g = o.corners[i][k];
          const fammo::Pt3& x = c.corners_exp[i][k];
          Ck(Within(g.x, x.x, c.tol) && Within(g.y, x.y, c.tol) && Within(g.z, x.z, c.tol), row, c.label,
             "corner " + std::to_string(k) + " of face " + std::to_string(i) + " is (" + std::to_string(g.x) + "," + std::to_string(g.y) + "," + std::to_string(g.z) + ") expected (" +
                 std::to_string(x.x) + "," + std::to_string(x.y) + "," + std::to_string(x.z) + ")");
        }
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
  }
}

inline void CheckNormVerts(const char* row, const std::vector<NormCase>& cases) {
  for (const NormCase& c : cases) {
    if (c.throws) continue;
    try {
      const NormOut o = RunNorm(c);
      Ck(o.verts.size() == c.verts_exp.size(), row, c.label, "one normal per vertex");
      if (o.verts.size() != c.verts_exp.size()) continue;
      for (size_t v = 0; v < o.verts.size(); ++v) {
        const dino8::kernel::Vector3d& g = o.verts[v];
        const fammo::Pt3& x = c.verts_exp[v];
        Ck(Within(g.x, x.x, c.tol) && Within(g.y, x.y, c.tol) && Within(g.z, x.z, c.tol), row, c.label,
           "normal of vertex " + std::to_string(v) + " is (" + std::to_string(g.x) + "," + std::to_string(g.y) + "," + std::to_string(g.z) + ") expected (" + std::to_string(x.x) +
               "," + std::to_string(x.y) + "," + std::to_string(x.z) + ")");
      }
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
  }
}

inline void CheckNormThrows(const char* row, const std::vector<NormCase>& cases) {
  int refused = 0;
  for (const NormCase& c : cases) {
    if (!c.throws) continue;
    bool ok = false;
    try {
      (void)RunNorm(c);
    } catch (const std::invalid_argument&) {
      ok = true;
    } catch (...) {
    }
    ++refused;
    Ck(ok, row, c.label, "the invalid input is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

// ---- geometry cases (fammo::GeoCase) of the ring, split and relax operators
inline dino8::kernel::Mesh ApplyGeo(const fammo::GeoCase& c, const dino8::kernel::Mesh& in) {
  using namespace dino8::kernel;
  switch (c.op) {
    case 20: return LoopCutAt(in, c.edges.at(0), c.d);
    case 21: return SubdivideEdgeRing(in, c.edges.at(0), c.count);
    case 22: return c.prm.empty() ? SplitConcaveFaces(in, c.sel) : SplitConcaveFaces(in, c.sel, c.prm[0]);
    case 23: return SplitNonPlanarFaces(in, c.sel, c.d);
    default: return RelaxEdgeLoop(in, c.sel, c.ip != 0, c.d);
  }
}

inline void CheckGeoCountsI(const char* row, const std::vector<fammo::GeoCase>& cases) {
  for (const fammo::GeoCase& c : cases) {
    if (c.throws) continue;
    fammo::Measured m;
    try {
      m = fammo::Measure(ApplyGeo(c, Build(c.in)));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
      continue;
    }
    const fammo::GeoExpect& x = c.exp;
    Ck(m.V == x.V, row, c.label, "vertex count " + std::to_string(m.V) + " expected " + std::to_string(x.V));
    Ck(m.raw_vertices == m.V, row, c.label, "no unused vertex is left in the result (stored " + std::to_string(m.raw_vertices) + ", used " + std::to_string(m.V) + ")");
    Ck(m.E == x.E, row, c.label, "edge count " + std::to_string(m.E) + " expected " + std::to_string(x.E));
    Ck(m.F == x.F, row, c.label, "face count " + std::to_string(m.F) + " expected " + std::to_string(x.F));
    Ck(Within(m.area, x.area, c.tol), row, c.label, "area " + std::to_string(m.area) + " expected " + std::to_string(x.area));
    Ck(m.closed == (x.closed != 0), row, c.label, std::string("closed manifold flag ") + (m.closed ? "true" : "false"));
    if (x.closed != 0) Ck(Within(m.volume, x.volume, c.tol), row, c.label, "volume " + std::to_string(m.volume) + " expected " + std::to_string(x.volume));
  }
}

inline void CheckGeoShapeI(const char* row, const std::vector<fammo::GeoCase>& cases) {
  for (const fammo::GeoCase& c : cases) {
    if (c.throws) continue;
    fammo::Measured m;
    try {
      m = fammo::Measure(ApplyGeo(c, Build(c.in)));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
      continue;
    }
    const fammo::GeoExpect& x = c.exp;
    const double tol = c.tol;
    const int bad_pt = fammo::FirstUnmatched(x.pts, m.pts, [tol](const fammo::Pt3& a, const fammo::Pt3& b) { return Within(a.x, b.x, tol) && Within(a.y, b.y, tol) && Within(a.z, b.z, tol); });
    Ck(bad_pt < 0 && x.pts.size() == m.pts.size(), row, c.label, "vertex positions match (first unmatched expected point index " + std::to_string(bad_pt) + ")");
    const int bad_f = fammo::FirstUnmatched(x.faces, m.faces, [tol](const fammo::FaceT& a, const fammo::FaceT& b) {
      if (a.n != b.n) return false;
      for (int k = 0; k < 6; ++k)
        if (!Within(a.d[k], b.d[k], tol)) return false;
      return true;
    });
    Ck(bad_f < 0 && x.faces.size() == m.faces.size(), row, c.label, "face centroids, vector areas and corner counts match (first unmatched expected face " + std::to_string(bad_f) + ")");
  }
}

inline void CheckGeoThrowsI(const char* row, const std::vector<fammo::GeoCase>& cases) {
  int refused = 0;
  for (const fammo::GeoCase& c : cases) {
    if (!c.throws) continue;
    bool ok = false;
    try {
      (void)ApplyGeo(c, Build(c.in));
    } catch (const std::invalid_argument&) {
      ok = true;
    } catch (...) {
    }
    ++refused;
    Ck(ok, row, c.label, "the invalid input is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

// ---- per-corner values
inline std::vector<std::vector<std::vector<double>>> RunValues(const ValueCase& c) {
  const dino8::kernel::Mesh mesh = Build(c.in);
  return c.op == 0 ? dino8::kernel::ReverseCornerValues(mesh, c.values, c.sel) : dino8::kernel::RotateCornerValues(mesh, c.values, c.sel, c.steps);
}

inline void CheckValueResult(const char* row, const std::vector<ValueCase>& cases) {
  for (const ValueCase& c : cases) {
    if (c.throws) continue;
    try {
      const auto got = RunValues(c);
      Ck(got == c.exp, row, c.label, "per-corner values equal the expected table exactly");
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the operation threw: ") + e.what());
    }
  }
}

inline void CheckValueThrows(const char* row, const std::vector<ValueCase>& cases) {
  int refused = 0;
  for (const ValueCase& c : cases) {
    if (!c.throws) continue;
    bool ok = false;
    try {
      (void)RunValues(c);
    } catch (const std::invalid_argument&) {
      ok = true;
    } catch (...) {
    }
    ++refused;
    Ck(ok, row, c.label, "the invalid input is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

}  // namespace fammi
