// Shared checks of the meshsubtwo family: one function per clause kind, each looping over the cases of one Register row.
// Expected values are in data/fam_meshsubtwo_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_edit_sq13.h"
#include "dino8/kernel/mesh_edit_sq13b.h"
#include "fam_harness.h"
#include "fam_meshops_support.h"
#include "fam_meshsubtwo_types.h"
#include "test_registry.h"

namespace fam_meshsubtwo {

namespace dk = dino8::kernel;

struct Out {
  std::vector<std::vector<int>> ints;
  std::vector<FacePts> faces;  // in result face order, corners in stored order
  std::vector<Group> groups;
  std::vector<Pt> verts;   // every vertex of the result, in order
  int normals = 0;         // how many cached normals (face plus vertex) the result carries
};

inline std::vector<dk::MeshEdgeKey> Keys(const std::vector<std::pair<int, int>>& e) {
  return std::vector<dk::MeshEdgeKey>(e.begin(), e.end());
}

inline std::vector<int> Flat(const std::vector<dk::MeshEdgeKey>& e) {
  std::vector<int> v;
  for (const auto& k : e) {
    v.push_back(k.first);
    v.push_back(k.second);
  }
  return v;
}

// The faces of a result mesh as corner positions (a triangle stores its third corner twice), and the unwelding groups.
inline void Read(const dk::Mesh& m, Out& o) {
  const ON_Mesh& r = m.raw();
  std::vector<std::pair<std::vector<double>, std::vector<int>>> by_id(static_cast<size_t>(r.m_V.Count()));
  std::vector<std::vector<int>> users(static_cast<size_t>(r.m_V.Count()));
  for (int i = 0; i < r.m_F.Count(); ++i) {
    const ON_MeshFace& f = r.m_F[i];
    const int n = f.IsQuad() ? 4 : 3;
    FacePts fp;
    for (int k = 0; k < n; ++k) {
      const ON_3fPoint& q = r.m_V[f.vi[k]];
      fp.push_back({q.x, q.y, q.z});
      users[static_cast<size_t>(f.vi[k])].push_back(i);
    }
    o.faces.push_back(fp);
  }
  for (int v = 0; v < r.m_V.Count(); ++v) o.verts.push_back({r.m_V[v].x, r.m_V[v].y, r.m_V[v].z});
  o.normals = r.m_N.Count() + r.m_FN.Count();
  for (int v = 0; v < r.m_V.Count(); ++v) {
    if (users[static_cast<size_t>(v)].empty()) continue;
    Group g;
    g.p = {r.m_V[v].x, r.m_V[v].y, r.m_V[v].z};
    g.faces = users[static_cast<size_t>(v)];
    std::sort(g.faces.begin(), g.faces.end());
    o.groups.push_back(g);
  }
}

inline Out Run(const Case& c) {
  Out o;
  dk::Mesh mesh = fammo::Build(c.in);
  if (c.op == 14) {  // the input carries cached normals
    mesh.raw().ComputeFaceNormals();
    mesh.raw().ComputeVertexNormals();
  }
  switch (c.op) {
    case 0: o.ints.push_back(dk::GrowVertexSelection(mesh, c.a, c.p != 0)); break;
    case 1: o.ints.push_back(dk::ShrinkVertexSelection(mesh, c.a, c.p != 0)); break;
    case 2: o.ints.push_back(dk::LinkedVerticesOf(mesh, c.a)); break;
    case 3: o.ints.push_back(dk::LinkedFacesOf(mesh, c.a)); break;
    case 4: o.ints.push_back(dk::LinkedFaces(mesh, c.p)); break;
    case 5:
      o.ints.push_back(dk::SimilarFaces(mesh, c.a, static_cast<dk::SimilarFace>(c.p), static_cast<dk::SimilarCompare>(c.q), c.d));
      break;
    case 6: o.ints.push_back(dk::ShortestEdgePath(mesh, c.p, c.q, c.r != 0)); break;
    case 7: o.ints.push_back(dk::ShortestVertexPathAcrossFaces(mesh, c.p, c.q, c.r != 0)); break;
    case 8: {
      const dk::MeshEdgeLoop l = dk::EdgeLoopThrough(mesh, c.p, c.q);
      o.ints.push_back(l.vertices);
      o.ints.push_back({l.closed ? 1 : 0});
      break;
    }
    case 9: {
      const dk::MeshEdgeRing l = dk::EdgeRingThrough(mesh, c.p, c.q);
      o.ints.push_back(Flat(l.edges));
      o.ints.push_back({l.closed ? 1 : 0});
      break;
    }
    case 10: o.ints.push_back(Flat(dk::SharpMeshEdges(mesh, c.d))); break;
    case 11: {
      const dk::ShadeSmoothResult s = dk::ShadeSmoothByAngle(mesh, c.d, c.r != 0, Keys(c.edges));
      o.ints.push_back(Flat(s.sharp_edges));
      o.ints.push_back({s.smooth ? 1 : 0});
      break;
    }
    case 12: o.ints.push_back(Flat(dk::NonManifoldMeshEdges(mesh, c.p != 0, c.q != 0, c.r != 0))); break;
    case 13: o.ints.push_back(dk::InteriorMeshFaces(mesh)); break;
    case 14: Read(dk::TriangulateFaces(mesh, static_cast<dk::QuadTriangulation>(c.p), c.q), o); break;
    case 15: Read(dk::SplitMeshEdges(mesh, Keys(c.edges)), o); break;
    case 16: Read(dk::DissolveEdges(mesh, Keys(c.edges)), o); break;
    case 17: Read(dk::DissolveVertices(mesh, c.a), o); break;
    case 18: Read(dk::DuplicateFaces(mesh, c.a, dk::Vector3d(c.vec.x, c.vec.y, c.vec.z)), o); break;
    case 19: Read(dk::EdgeSplitByAngle(mesh, c.d), o); break;
    default: throw std::logic_error("unknown op");
  }
  return o;
}

// integer lists equal the expected lists
inline void CheckInts(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::string note;
    bool ok = true;
    Out o;
    try {
      o = Run(c);
    } catch (const std::exception& e) {
      ok = false;
      note = std::string(" threw: ") + e.what();
    }
    ok = ok && o.ints == c.exp;
    fammo::Ck(ok, row, c.label, "integer result" + note);
  }
}

inline bool SamePt(const Pt& a, const Pt& b) {
  return std::fabs(a.x - b.x) <= 1e-9 && std::fabs(a.y - b.y) <= 1e-9 && std::fabs(a.z - b.z) <= 1e-9;
}

// faces as corner positions rotated so that the smallest corner comes first (the cyclic order is kept)
inline FacePts Canon(const FacePts& f) {
  size_t best = 0;
  for (size_t k = 1; k < f.size(); ++k) {
    const Pt &a = f[k], &b = f[best];
    if (a.x != b.x ? a.x < b.x : (a.y != b.y ? a.y < b.y : a.z < b.z)) best = k;
  }
  FacePts out;
  for (size_t k = 0; k < f.size(); ++k) out.push_back(f[(best + k) % f.size()]);
  return out;
}

inline bool FaceLess(const FacePts& a, const FacePts& b) {
  if (a.size() != b.size()) return a.size() < b.size();
  for (size_t k = 0; k < a.size(); ++k) {
    if (a[k].x != b[k].x) return a[k].x < b[k].x;
    if (a[k].y != b[k].y) return a[k].y < b[k].y;
    if (a[k].z != b[k].z) return a[k].z < b[k].z;
  }
  return false;
}

inline bool SameFaces(std::vector<FacePts> got, std::vector<FacePts> want, bool ordered) {
  if (got.size() != want.size()) return false;
  if (!ordered) {
    for (FacePts& f : got) f = Canon(f);
    for (FacePts& f : want) f = Canon(f);
    std::sort(got.begin(), got.end(), FaceLess);
    std::sort(want.begin(), want.end(), FaceLess);
  }
  for (size_t i = 0; i < got.size(); ++i) {
    if (got[i].size() != want[i].size()) return false;
    for (size_t k = 0; k < got[i].size(); ++k)
      if (!SamePt(got[i][k], want[i][k])) return false;
  }
  return true;
}

// result faces equal the expected faces (ordered cases: same face order and corner order; others: as a set up to corner rotation)
inline void CheckFaces(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::string note;
    bool ok = true;
    Out o;
    try {
      o = Run(c);
    } catch (const std::exception& e) {
      ok = false;
      note = std::string(" threw: ") + e.what();
    }
    ok = ok && SameFaces(o.faces, c.expf, c.ordered != 0);
    fammo::Ck(ok, row, c.label, "faces" + note);
  }
}

inline bool GroupLess(const Group& a, const Group& b) {
  if (a.p.x != b.p.x) return a.p.x < b.p.x;
  if (a.p.y != b.p.y) return a.p.y < b.p.y;
  if (a.p.z != b.p.z) return a.p.z < b.p.z;
  return a.faces < b.faces;
}

// the output vertices, each with its position and the faces that use it, equal the expected groups
inline void CheckGroups(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::string note;
    bool ok = true;
    Out o;
    try {
      o = Run(c);
    } catch (const std::exception& e) {
      ok = false;
      note = std::string(" threw: ") + e.what();
    }
    std::vector<Group> got = o.groups, want = c.expg;
    std::sort(got.begin(), got.end(), GroupLess);
    std::sort(want.begin(), want.end(), GroupLess);
    ok = ok && got.size() == want.size();
    for (size_t i = 0; ok && i < got.size(); ++i) ok = SamePt(got[i].p, want[i].p) && got[i].faces == want[i].faces;
    fammo::Ck(ok, row, c.label, "vertex groups" + note);
  }
}

// the result's vertices equal the expected positions in order
inline void CheckVertices(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    std::string note;
    bool ok = true;
    Out o;
    try {
      o = Run(c);
    } catch (const std::exception& e) {
      ok = false;
      note = std::string(" threw: ") + e.what();
    }
    ok = ok && o.verts.size() == c.expv.size();
    for (size_t i = 0; ok && i < c.expv.size(); ++i) ok = SamePt(o.verts[i], c.expv[i]);
    fammo::Ck(ok, row, c.label, "vertex list" + note);
  }
}

// the result carries no cached normals although the input did
inline void CheckNoNormals(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    bool ok = false;
    try {
      ok = Run(c).normals == 0;
    } catch (const std::exception&) {
    }
    fammo::Ck(ok, row, c.label, "no cached normals");
  }
}

// every case must be refused with std::invalid_argument
inline void CheckRefused(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    bool refused = false;
    try {
      Run(c);
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (const std::exception&) {
    }
    fammo::Ck(refused, row, c.label, "refused with invalid_argument");
  }
}

}  // namespace fam_meshsubtwo
