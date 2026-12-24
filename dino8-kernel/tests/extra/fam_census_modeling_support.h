// Shared checks of the census-modeling family: one function per clause, each looping over the cases of one Register row.
// Expected values are in data/fam_census_modeling_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_sq21.h"
#include "dino8/kernel/object_transform.h"
#include "fam_census_modeling_types.h"
#include "fam_harness.h"
#include "fam_meshops_support.h"
#include "test_registry.h"

namespace fam_census_modeling {

using dino8::kernel::Mesh;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;
using fammo::Ck;
using fammo::Within;

inline std::string Num(double v) {
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.12g", v);
  return buf;
}

inline void CkNum(const char* row, const char* label, const std::string& what, double got, double want, double tol) {
  Ck(Within(got, want, tol), row, label, what + ": got " + Num(got) + ", expected " + Num(want));
}

inline void CkVec(const char* row, const char* label, const std::string& what, double gx, double gy, double gz, const Vec& want, double tol) {
  Ck(Within(gx, want.x, tol) && Within(gy, want.y, tol) && Within(gz, want.z, tol), row, label,
     what + ": got (" + Num(gx) + ", " + Num(gy) + ", " + Num(gz) + "), expected (" + Num(want.x) + ", " + Num(want.y) + ", " + Num(want.z) + ")");
}

// true when f() throws std::invalid_argument; any other outcome is false
template <typename F>
inline bool RefusesWithInvalidArgument(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}

// The mesh of a table, with the arrays shrunk to their exact size, so that a read past the end of a vertex or face list lands outside the allocation
// (an address-sanitizer run then aborts on it).
inline Mesh BuildExact(const fammo::MeshIn& in) {
  Mesh m = fammo::Build(in);
  m.raw().m_V.Shrink();
  m.raw().m_F.Shrink();
  return m;
}

inline Point3d P3(const Vec& v) { return Point3d(v.x, v.y, v.z); }
inline Vector3d V3(const Vec& v) { return Vector3d(v.x, v.y, v.z); }
inline std::vector<Point3d> Pts(const std::vector<Vec>& v) {
  std::vector<Point3d> out;
  for (const Vec& p : v) out.push_back(P3(p));
  return out;
}

// ---------------------------------------------------------------- falloff
inline dino8::kernel::Falloff KindOf(int k) {
  using dino8::kernel::Falloff;
  switch (k) {
    case 0: return Falloff::Constant;
    case 1: return Falloff::Linear;
    case 2: return Falloff::Smooth;
    case 3: return Falloff::Sharp;
    case 4: return Falloff::Root;
    default: return Falloff::Sphere;
  }
}

inline void CheckFalloffZone(const char* row, const std::vector<FalloffCase>& cases, int zone) {
  for (const FalloffCase& c : cases) {
    if (c.zone != zone) continue;
    try {
      const double w = dino8::kernel::FalloffWeight(KindOf(c.kind), c.distance, c.radius);
      CkNum(row, c.label, "falloff weight", w, c.expected, 1e-12);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckFalloffInside(const char* row, const std::vector<FalloffCase>& cases) { CheckFalloffZone(row, cases, 0); }
inline void CheckFalloffBeyond(const char* row, const std::vector<FalloffCase>& cases) { CheckFalloffZone(row, cases, 1); }
inline void CheckFalloffThrows(const char* row, const std::vector<FalloffCase>& cases) {
  for (const FalloffCase& c : cases) {
    if (c.zone < 2) continue;
    const double inf = std::numeric_limits<double>::infinity(), nan = std::numeric_limits<double>::quiet_NaN();
    const double d = c.zone == 3 ? inf : (c.zone == 4 ? nan : c.distance);
    const double r = c.zone == 5 ? inf : (c.zone == 6 ? nan : c.radius);
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::FalloffWeight(KindOf(c.kind), d, r); }), row, c.label, "the invalid input is refused with std::invalid_argument");
  }
}

// ---------------------------------------------------------------- proportional move
inline void CheckPropPositions(const char* row, const std::vector<PropCase>& cases) {
  for (const PropCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      const Mesh out = dino8::kernel::ProportionalMove(BuildExact(c.in), c.selected, V3(c.offset), c.radius, KindOf(c.falloff), c.connected != 0);
      const ON_Mesh& raw = out.raw();
      Ck(raw.m_V.Count() == static_cast<int>(c.expected.size()), row, c.label, "vertex count " + std::to_string(raw.m_V.Count()));
      for (int i = 0; i < raw.m_V.Count() && i < static_cast<int>(c.expected.size()); ++i)
        CkVec(row, c.label, "vertex " + std::to_string(i), raw.m_V[i].x, raw.m_V[i].y, raw.m_V[i].z, c.expected[static_cast<size_t>(i)], 1e-5);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}

inline void CheckPropTopology(const char* row, const std::vector<PropCase>& cases) {
  for (const PropCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      Mesh in = BuildExact(c.in);
      in.raw().ComputeFaceNormals();
      in.raw().ComputeVertexNormals();
      Ck(in.raw().HasFaceNormals() && in.raw().HasVertexNormals(), row, c.label, "the input carries cached face and vertex normals before the call");
      const Mesh out = dino8::kernel::ProportionalMove(in, c.selected, V3(c.offset), c.radius, KindOf(c.falloff), c.connected != 0);
      const ON_Mesh& raw = out.raw();
      Ck(!raw.HasFaceNormals() && !raw.HasVertexNormals(), row, c.label, "the result carries no cached face or vertex normals");
      bool same = raw.m_F.Count() == static_cast<int>(c.in.f.size()) && raw.m_V.Count() == static_cast<int>(c.in.v.size());
      for (int i = 0; same && i < raw.m_F.Count(); ++i) {
        const auto& f = c.in.f[static_cast<size_t>(i)];
        const ON_MeshFace& g = raw.m_F[i];
        same = g.vi[0] == f[0] && g.vi[1] == f[1] && g.vi[2] == f[2] && g.vi[3] == (f.size() > 3 ? f[3] : f[2]);
      }
      Ck(same, row, c.label, "the vertex count and every face's corner list are unchanged");
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}

inline void CheckPropThrows(const char* row, const std::vector<PropCase>& cases) {
  for (const PropCase& c : cases) {
    if (c.throws == 0) continue;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double radius = c.throws == 2 ? std::numeric_limits<double>::infinity() : (c.throws == 4 ? nan : c.radius);
    Vector3d offset = V3(c.offset);
    if (c.throws == 3) offset.x = nan;
    if (c.throws == 5) offset.y = nan;
    if (c.throws == 6) offset.z = nan;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::ProportionalMove(BuildExact(c.in), c.selected, offset, radius, KindOf(c.falloff), c.connected != 0); }), row, c.label,
       "the invalid input is refused with std::invalid_argument");
  }
}

// ---------------------------------------------------------------- transform algebra
inline ON_Xform Mat4(const double* a) {
  ON_Xform m = ON_Xform::IdentityTransformation;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) m[i][j] = a[4 * i + j];
  return m;
}

inline ON_Xform Apply(int op, const ON_Xform& m) {
  using namespace dino8::kernel;
  return op == 0 ? ClearLocation(m) : (op == 1 ? ClearRotation(m) : ClearScale(m));
}

inline void CheckTrs(const char* row, const std::vector<TrsCase>& cases, int op) {
  for (const TrsCase& c : cases) {
    if (c.throws != 0 || c.op != op) continue;
    try {
      const ON_Xform got = Apply(c.op, Mat4(c.m));
      bool ok = true;
      std::string first;
      for (int i = 0; i < 4 && ok; ++i)
        for (int j = 0; j < 4 && ok; ++j)
          if (!Within(got[i][j], c.expected[4 * i + j], 1e-9)) {
            ok = false;
            first = "entry (" + std::to_string(i) + "," + std::to_string(j) + ") got " + Num(got[i][j]) + ", expected " + Num(c.expected[4 * i + j]);
          }
      Ck(ok, row, c.label, ok ? "matrix equals the expected one" : first);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckTrsThrows(const char* row, const std::vector<TrsCase>& cases) {
  for (const TrsCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] { (void)Apply(c.op, Mat4(c.m)); }), row, c.label, "the matrix is refused with std::invalid_argument");
  }
}

inline void CheckPointsCentre(const char* row, const std::vector<PointsCase>& cases, int mode) {
  for (const PointsCase& c : cases) {
    if (c.throws != 0) continue;
    const std::vector<Point3d> pts = Pts(c.pts);
    const Point3d got = mode == 0 ? dino8::kernel::BoundsCenter(pts) : dino8::kernel::MedianCenter(pts);
    CkVec(row, c.label, mode == 0 ? "bounds centre" : "median centre", got.x, got.y, got.z, c.expected, 1e-12);
  }
}
inline void CheckPointsThrows(const char* row, const std::vector<PointsCase>& cases, int mode) {
  for (const PointsCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] {
         if (mode == 0) (void)dino8::kernel::BoundsCenter(Pts(c.pts));
         else (void)dino8::kernel::MedianCenter(Pts(c.pts));
       }),
       row, c.label, "the empty set is refused with std::invalid_argument");
  }
}

inline void CheckSnap(const char* row, const std::vector<SnapCase>& cases) {
  for (const SnapCase& c : cases) {
    if (c.throws != 0) continue;
    const Point3d got = dino8::kernel::SnapToGrid(P3(c.p), c.spacing);
    CkVec(row, c.label, "snapped point", got.x, got.y, got.z, c.expected, 1e-12);
  }
}
inline void CheckSnapThrows(const char* row, const std::vector<SnapCase>& cases) {
  for (const SnapCase& c : cases) {
    if (c.throws == 0) continue;
    const double spacing = c.throws == 2 ? std::numeric_limits<double>::infinity() : (c.throws == 3 ? std::numeric_limits<double>::quiet_NaN() : c.spacing);
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::SnapToGrid(P3(c.p), spacing); }), row, c.label, "the spacing is refused with std::invalid_argument");
  }
}

inline void CheckMoveTo(const char* row, const std::vector<MoveToCase>& cases, int keep) {
  for (const MoveToCase& c : cases) {
    if (c.keep != keep) continue;
    const std::vector<Point3d> got = dino8::kernel::MoveSelectionTo(Pts(c.pts), P3(c.pivot), P3(c.target), keep != 0);
    Ck(got.size() == c.expected.size(), row, c.label, "point count " + std::to_string(got.size()));
    for (size_t i = 0; i < got.size() && i < c.expected.size(); ++i) CkVec(row, c.label, "point " + std::to_string(i), got[i].x, got[i].y, got[i].z, c.expected[i], 1e-12);
  }
}

inline ON_Xform Frame(const double* r) {
  ON_Xform m = ON_Xform::IdentityTransformation;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) m[i][j] = r[3 * i + j];
  return m;
}

inline void CheckConstrain(const char* row, const std::vector<ConstrainCase>& cases) {
  for (const ConstrainCase& c : cases) {
    if (c.numeric != 0 || c.throws != 0) continue;
    const Vector3d got = dino8::kernel::ConstrainMove(V3(c.delta), static_cast<dino8::kernel::MoveAxes>(c.axes), Frame(c.rot));
    CkVec(row, c.label, "constrained move", got.x, got.y, got.z, c.expected, 1e-12);
  }
}
inline void CheckNumeric(const char* row, const std::vector<ConstrainCase>& cases) {
  for (const ConstrainCase& c : cases) {
    if (c.numeric == 0 || c.throws != 0) continue;
    const Vector3d got = dino8::kernel::NumericMove(c.value, static_cast<dino8::kernel::MoveAxes>(c.axes), Frame(c.rot));
    CkVec(row, c.label, "typed move", got.x, got.y, got.z, c.expected, 1e-12);
  }
}
inline void CheckNumericThrows(const char* row, const std::vector<ConstrainCase>& cases) {
  for (const ConstrainCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::NumericMove(c.value, static_cast<dino8::kernel::MoveAxes>(c.axes), Frame(c.rot)); }), row, c.label,
       "a typed value without a single axis is refused with std::invalid_argument");
  }
}

inline void CheckPushPull(const char* row, const std::vector<PushPullCase>& cases) {
  for (const PushPullCase& c : cases) {
    const Point3d got = dino8::kernel::PushPull(P3(c.p), P3(c.center), c.distance);
    CkVec(row, c.label, "moved point", got.x, got.y, got.z, c.expected, 1e-12);
  }
}

inline double SlideFactor(const SlideCase& c) {
  return c.throws == 2 ? std::numeric_limits<double>::infinity() : (c.throws == 3 ? std::numeric_limits<double>::quiet_NaN() : c.factor);
}

inline void CheckSlide(const char* row, const std::vector<SlideCase>& cases) {
  for (const SlideCase& c : cases) {
    if (c.throws != 0) continue;
    const std::vector<Point3d> got = dino8::kernel::SlideEdgeLoop(Pts(c.v), Pts(c.pos), Pts(c.neg), c.factor, c.clamp != 0);
    Ck(got.size() == c.expected.size(), row, c.label, "vertex count " + std::to_string(got.size()));
    for (size_t i = 0; i < got.size() && i < c.expected.size(); ++i) CkVec(row, c.label, "vertex " + std::to_string(i), got[i].x, got[i].y, got[i].z, c.expected[i], 1e-12);
  }
}
inline void CheckSlideThrows(const char* row, const std::vector<SlideCase>& cases) {
  for (const SlideCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::SlideEdgeLoop(Pts(c.v), Pts(c.pos), Pts(c.neg), SlideFactor(c), c.clamp != 0); }), row, c.label,
       "the invalid input is refused with std::invalid_argument");
  }
}

inline void CheckTilt(const char* row, const std::vector<TiltCase>& cases) {
  for (const TiltCase& c : cases) {
    if (c.throws != 0) continue;
    const Vector3d got = dino8::kernel::TiltNormal(V3(c.tangent), V3(c.normal), c.angle);
    CkVec(row, c.label, "tilted normal", got.x, got.y, got.z, c.expected, 1e-12);
  }
}
inline void CheckTiltThrows(const char* row, const std::vector<TiltCase>& cases) {
  for (const TiltCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::TiltNormal(V3(c.tangent), V3(c.normal), c.angle); }), row, c.label, "the invalid input is refused with std::invalid_argument");
  }
}

// ---------------------------------------------------------------- mesh rows
inline void CheckMeshMatches(const char* row, const char* label, const Mesh& m, const MeshExp& x) {
  const fammo::Measured r = fammo::Measure(m);
  Ck(r.V == x.V, row, label, "vertex count " + std::to_string(r.V) + " expected " + std::to_string(x.V));
  Ck(r.raw_vertices == r.V, row, label, "no unused vertex is left in the result (stored " + std::to_string(r.raw_vertices) + ", used " + std::to_string(r.V) + ")");
  Ck(r.E == x.E, row, label, "edge count " + std::to_string(r.E) + " expected " + std::to_string(x.E));
  Ck(r.F == x.F, row, label, "face count " + std::to_string(r.F) + " expected " + std::to_string(x.F));
  CkNum(row, label, "total area", r.area, x.area, 1e-5);
  const ON_Mesh& raw = m.raw();
  bool pts_ok = raw.m_V.Count() == static_cast<int>(x.pts.size());
  for (int i = 0; pts_ok && i < raw.m_V.Count(); ++i)
    pts_ok = Within(raw.m_V[i].x, x.pts[static_cast<size_t>(i)].x, 1e-5) && Within(raw.m_V[i].y, x.pts[static_cast<size_t>(i)].y, 1e-5) && Within(raw.m_V[i].z, x.pts[static_cast<size_t>(i)].z, 1e-5);
  Ck(pts_ok, row, label, "vertex positions equal the expected ones in the expected order");
  bool faces_ok = raw.m_F.Count() == static_cast<int>(x.faces.size());
  for (int i = 0; faces_ok && i < raw.m_F.Count(); ++i) {
    const ON_MeshFace& g = raw.m_F[i];
    const std::vector<int>& f = x.faces[static_cast<size_t>(i)];
    faces_ok = g.IsQuad() == (f.size() == 4) && g.vi[0] == f[0] && g.vi[1] == f[1] && g.vi[2] == f[2] && (f.size() == 4 ? g.vi[3] == f[3] : g.vi[3] == f[2]);
  }
  Ck(faces_ok, row, label, "every face lists the expected corners in the expected order");
}

inline void CheckFaceSetFaces(const char* row, const std::vector<FaceSetCase>& cases) {
  for (const FaceSetCase& c : cases) {
    const std::vector<int> got = dino8::kernel::FacesInSet(c.sets, c.set_id);
    Ck(got == c.faces, row, c.label, "the faces of the set equal the expected ascending list (got " + std::to_string(got.size()) + " faces, expected " + std::to_string(c.faces.size()) + ")");
  }
}

inline double Thickness(int kind) {
  return kind == 0 ? 0.0 : (kind == 1 ? -0.25 : (kind == 2 ? std::numeric_limits<double>::quiet_NaN() : std::numeric_limits<double>::infinity()));
}

inline void CheckExtract(const char* row, const std::vector<ExtractCase>& cases) {
  for (const ExtractCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      CheckMeshMatches(row, c.label, dino8::kernel::ExtractFaces(BuildExact(c.in), c.faces, Thickness(c.thick_kind)), c.exp);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckExtractThrows(const char* row, const std::vector<ExtractCase>& cases) {
  for (const ExtractCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::ExtractFaces(BuildExact(c.in), c.faces, Thickness(c.thick_kind)); }), row, c.label, "the invalid input is refused with std::invalid_argument");
  }
}

inline void CheckLinked(const char* row, const std::vector<LinkedCase>& cases) {
  for (const LinkedCase& c : cases) {
    if (c.throws != 0) continue;
    const std::vector<int> got = dino8::kernel::LinkedFaces(BuildExact(c.in), c.seed);
    Ck(got == c.expected, row, c.label, "the connected faces equal the expected sorted list (got " + std::to_string(got.size()) + " faces, expected " + std::to_string(c.expected.size()) + ")");
  }
}
inline void CheckLinkedThrows(const char* row, const std::vector<LinkedCase>& cases) {
  for (const LinkedCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::LinkedFaces(BuildExact(c.in), c.seed); }), row, c.label, "the seed is refused with std::invalid_argument");
  }
}

inline Mesh RunSplit(const SplitCase& c) {
  const Mesh in = BuildExact(c.in);
  if (c.op == 0) return dino8::kernel::SplitOffFaces(in, c.faces);
  return dino8::kernel::SplitMeshEdges(in, std::vector<dino8::kernel::MeshEdgeKey>(c.edges.begin(), c.edges.end()));
}

inline void CheckSplit(const char* row, const std::vector<SplitCase>& cases, int op) {
  for (const SplitCase& c : cases) {
    if (c.throws != 0 || c.op != op) continue;
    try {
      CheckMeshMatches(row, c.label, RunSplit(c), c.exp);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckSplitThrows(const char* row, const std::vector<SplitCase>& cases) {
  for (const SplitCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] { (void)RunSplit(c); }), row, c.label, "the invalid input is refused with std::invalid_argument");
  }
}

inline void CheckMirror(const char* row, const std::vector<MirrorCase>& cases) {
  for (const MirrorCase& c : cases) {
    if (c.throws != 0) continue;
    const std::vector<int> got = dino8::kernel::MirroredVertices(BuildExact(c.in), c.selected, c.axis, c.threshold, c.extend != 0);
    Ck(got == c.expected, row, c.label, "the counterpart list equals the expected sorted list (got " + std::to_string(got.size()) + " vertices, expected " + std::to_string(c.expected.size()) + ")");
  }
}
inline void CheckMirrorThrows(const char* row, const std::vector<MirrorCase>& cases) {
  for (const MirrorCase& c : cases) {
    if (c.throws == 0) continue;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::MirroredVertices(BuildExact(c.in), c.selected, c.axis, c.threshold, c.extend != 0); }), row, c.label,
       "the invalid input is refused with std::invalid_argument");
  }
}

}  // namespace fam_census_modeling
