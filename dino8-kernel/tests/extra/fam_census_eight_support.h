// Shared checks of the census-eight family: one function per clause group, each looping over the cases of one Register row.
// Expected values are in data/fam_census_eight_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_edit_sq13b.h"
#include "dino8/kernel/mesh_sq17.h"
#include "fam_census_eight_types.h"
#include "fam_harness.h"
#include "fam_meshops_support.h"
#include "test_registry.h"

namespace fam_census_eight {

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

inline Mesh BuildExact(const MeshIn& in) {
  Mesh m = fammo::Build(in);
  m.raw().m_V.Shrink();
  m.raw().m_F.Shrink();
  return m;
}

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

inline void CkPt(const char* row, const char* label, const std::string& what, const ON_3fPoint& got, const Pt3& want, double tol) {
  Ck(Within(got.x, want.x, tol) && Within(got.y, want.y, tol) && Within(got.z, want.z, tol), row, label,
     what + ": got (" + Num(got.x) + ", " + Num(got.y) + ", " + Num(got.z) + "), expected (" + Num(want.x) + ", " + Num(want.y) + ", " + Num(want.z) + ")");
}

// ---------------------------------------------------------------- primitives
inline Mesh MakePrim(const PrimCase& c) {
  using namespace dino8::kernel;
  const CapFill fills[3] = {CapFill::Nothing, CapFill::NGon, CapFill::TriFan};
  switch (c.kind) {
    case 0: return MakeCubeMesh(c.d1);
    case 1: return MakeCylinderMesh(c.i1, c.d1, c.d2, fills[c.fill]);
    case 2: return MakeIcoSphereMesh(c.i1, c.d1);
    case 3: return MakeUvSphereMesh(c.i1, c.i2, c.d1);
    default: return MakeConeMeshByCounts(c.i1, c.i2, c.d1, c.d2, c.fill != 0);
  }
}

inline void CheckPrimCounts(const char* row, const std::vector<PrimCase>& cases) {
  for (const PrimCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      const fammo::Measured m = fammo::Measure(MakePrim(c));
      Ck(m.V == c.V, row, c.label, "vertex count " + std::to_string(m.V) + ", expected " + std::to_string(c.V));
      Ck(m.raw_vertices == m.V, row, c.label, "no unused vertex is stored");
      Ck(m.E == c.E, row, c.label, "edge count " + std::to_string(m.E) + ", expected " + std::to_string(c.E));
      Ck(m.F == c.F, row, c.label, "face count " + std::to_string(m.F) + ", expected " + std::to_string(c.F));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}

inline void CheckPrimMeasures(const char* row, const std::vector<PrimCase>& cases) {
  for (const PrimCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      const fammo::Measured m = fammo::Measure(MakePrim(c));
      Ck(Within(m.area, c.area, 1e-4), row, c.label, "area " + Num(m.area) + ", expected " + Num(c.area));
      Ck(m.closed == (c.closed != 0), row, c.label, std::string("closed manifold flag ") + (m.closed ? "true" : "false"));
      if (c.closed != 0) Ck(Within(m.volume, c.volume, 1e-4), row, c.label, "volume " + Num(m.volume) + ", expected " + Num(c.volume));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}

inline void CheckPrimExtent(const char* row, const std::vector<PrimCase>& cases) {
  for (const PrimCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      const fammo::Measured m = fammo::Measure(MakePrim(c));
      Pt3 lo{1e300, 1e300, 1e300}, hi{-1e300, -1e300, -1e300};
      double worst = 0.0;
      for (const Pt3& p : m.pts) {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        worst = std::max(worst, std::fabs(std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z) - c.sphere_radius));
      }
      Ck(Within(lo.x, c.lo.x, 1e-5) && Within(lo.y, c.lo.y, 1e-5) && Within(lo.z, c.lo.z, 1e-5), row, c.label,
         "lower corner of the bounding box (" + Num(lo.x) + ", " + Num(lo.y) + ", " + Num(lo.z) + ")");
      Ck(Within(hi.x, c.hi.x, 1e-5) && Within(hi.y, c.hi.y, 1e-5) && Within(hi.z, c.hi.z, 1e-5), row, c.label,
         "upper corner of the bounding box (" + Num(hi.x) + ", " + Num(hi.y) + ", " + Num(hi.z) + ")");
      if (c.sphere_radius > 0.0) Ck(worst <= 1e-5, row, c.label, "every vertex lies on the sphere, worst deviation " + Num(worst));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}

inline void CheckPrimThrows(const char* row, const std::vector<PrimCase>& cases) {
  int refused = 0;
  for (const PrimCase& c : cases) {
    if (c.throws == 0) continue;
    ++refused;
    Ck(RefusesWithInvalidArgument([&] { (void)MakePrim(c); }), row, c.label, "the invalid input is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

// ---------------------------------------------------------------- smooth vertices
inline Mesh ApplySmooth(const SmoothCase& c) {
  return dino8::kernel::SmoothMeshVertices(BuildExact(c.in), c.factor, c.repeat, c.x != 0, c.y != 0, c.z != 0, c.only);
}
inline void CheckSmoothPositions(const char* row, const std::vector<SmoothCase>& cases) {
  for (const SmoothCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      const Mesh out = ApplySmooth(c);
      const ON_Mesh& raw = out.raw();
      Ck(raw.m_V.Count() == static_cast<int>(c.expected.size()), row, c.label, "vertex count " + std::to_string(raw.m_V.Count()));
      for (int i = 0; i < raw.m_V.Count() && i < static_cast<int>(c.expected.size()); ++i) CkPt(row, c.label, "vertex " + std::to_string(i), raw.m_V[i], c.expected[static_cast<size_t>(i)], 1e-5);
      Ck(raw.m_F.Count() == static_cast<int>(c.in.f.size()), row, c.label, "face count is unchanged");
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckSmoothThrows(const char* row, const std::vector<SmoothCase>& cases) {
  int refused = 0;
  for (const SmoothCase& c : cases) {
    if (c.throws == 0) continue;
    ++refused;
    Ck(RefusesWithInvalidArgument([&] { (void)ApplySmooth(c); }), row, c.label, "the invalid input is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

// ---------------------------------------------------------------- shrink / fatten
inline Mesh ApplyShrink(const ShrinkCase& c) { return dino8::kernel::ShrinkFattenMesh(BuildExact(c.in), c.distance, c.weights, c.even != 0); }
inline void CheckShrinkPositions(const char* row, const std::vector<ShrinkCase>& cases) {
  for (const ShrinkCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      const Mesh out = ApplyShrink(c);
      const ON_Mesh& raw = out.raw();
      Ck(raw.m_V.Count() == static_cast<int>(c.expected.size()) && raw.m_F.Count() == static_cast<int>(c.in.f.size()), row, c.label, "vertex and face counts are unchanged");
      for (int i = 0; i < raw.m_V.Count() && i < static_cast<int>(c.expected.size()); ++i) CkPt(row, c.label, "vertex " + std::to_string(i), raw.m_V[i], c.expected[static_cast<size_t>(i)], 1e-5);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckShrinkThrows(const char* row, const std::vector<ShrinkCase>& cases) {
  int refused = 0;
  for (const ShrinkCase& c : cases) {
    if (c.throws == 0) continue;
    ++refused;
    Ck(RefusesWithInvalidArgument([&] { (void)ApplyShrink(c); }), row, c.label, "the invalid input is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

inline void CheckShrinkNormalsDropped(const char* row, const std::vector<ShrinkCase>& cases) {
  for (const ShrinkCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      Mesh in = BuildExact(c.in);
      in.raw().ComputeFaceNormals();
      in.raw().ComputeVertexNormals();
      Ck(in.raw().HasFaceNormals() && in.raw().HasVertexNormals(), row, c.label, "the input carries cached face and vertex normals before the call");
      const Mesh out = dino8::kernel::ShrinkFattenMesh(in, c.distance, c.weights, c.even != 0);
      Ck(!out.raw().HasFaceNormals() && !out.raw().HasVertexNormals(), row, c.label, "the result carries no cached face or vertex normals");
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}

// ---------------------------------------------------------------- inflate
inline void CheckInflatePositions(const char* row, const std::vector<InflateCase>& cases) {
  for (const InflateCase& c : cases) {
    try {
      const Mesh out = dino8::kernel::InflateMesh(BuildExact(c.in), c.strength);
      const ON_Mesh& raw = out.raw();
      Ck(raw.m_V.Count() == static_cast<int>(c.expected.size()), row, c.label, "vertex count " + std::to_string(raw.m_V.Count()));
      for (int i = 0; i < raw.m_V.Count() && i < static_cast<int>(c.expected.size()); ++i) CkPt(row, c.label, "vertex " + std::to_string(i), raw.m_V[i], c.expected[static_cast<size_t>(i)], 1e-5);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}

// ---------------------------------------------------------------- masks
inline void CheckMaskValues(const char* row, const std::vector<float>& got, const std::vector<double>& want, const char* label) {
  Ck(got.size() == want.size(), row, label, "one mask value per vertex, got " + std::to_string(got.size()));
  for (size_t i = 0; i < got.size() && i < want.size(); ++i) Ck(Within(got[i], want[i], 1e-6), row, label, "mask of vertex " + std::to_string(i) + ": got " + Num(got[i]) + ", expected " + Num(want[i]));
}
inline void CheckCavityValues(const char* row, const std::vector<CavityCase>& cases) {
  for (const CavityCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      CheckMaskValues(row, dino8::kernel::MaskFromCavity(BuildExact(c.in), c.gain), c.expected, c.label);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckCavityThrows(const char* row, const std::vector<CavityCase>& cases) {
  int refused = 0;
  for (const CavityCase& c : cases) {
    if (c.throws == 0) continue;
    ++refused;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::MaskFromCavity(BuildExact(c.in), c.gain); }), row, c.label, "the invalid gain is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}
inline std::vector<float> RunBoundary(const BoundaryCase& c) {
  return dino8::kernel::MaskFromBoundary(BuildExact(c.in), c.mode == 0 ? dino8::kernel::BoundaryMode::Mesh : dino8::kernel::BoundaryMode::FaceSets, c.sets, c.steps);
}
inline void CheckBoundaryValues(const char* row, const std::vector<BoundaryCase>& cases) {
  for (const BoundaryCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      CheckMaskValues(row, RunBoundary(c), c.expected, c.label);
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckBoundaryThrows(const char* row, const std::vector<BoundaryCase>& cases) {
  int refused = 0;
  for (const BoundaryCase& c : cases) {
    if (c.throws == 0) continue;
    ++refused;
    Ck(RefusesWithInvalidArgument([&] { (void)RunBoundary(c); }), row, c.label, "the invalid input is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

// ---------------------------------------------------------------- face sets
inline std::vector<int> RunFaceSets(const FaceSetCase& c) {
  return dino8::kernel::InitFaceSets(BuildExact(c.in), c.mode == 0 ? dino8::kernel::FaceSetInit::LooseParts : dino8::kernel::FaceSetInit::FlatRegions, c.angle);
}
inline void CheckFaceSetIds(const char* row, const std::vector<FaceSetCase>& cases) {
  for (const FaceSetCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      Ck(RunFaceSets(c) == c.expected, row, c.label, "the set id of every face equals the expected numbering");
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckFaceSetThrows(const char* row, const std::vector<FaceSetCase>& cases) {
  int refused = 0;
  for (const FaceSetCase& c : cases) {
    if (c.throws == 0) continue;
    ++refused;
    Ck(RefusesWithInvalidArgument([&] { (void)RunFaceSets(c); }), row, c.label, "the invalid angle is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

// ---------------------------------------------------------------- sharp edges
inline void CheckSharpEdges(const char* row, const std::vector<SharpCase>& cases) {
  for (const SharpCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      std::vector<std::pair<int, int>> got = dino8::kernel::SharpMeshEdges(BuildExact(c.in), c.angle);
      std::sort(got.begin(), got.end());
      Ck(got == c.expected, row, c.label, "the sharp edge set has " + std::to_string(got.size()) + " edges, expected " + std::to_string(c.expected.size()));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckSharpThrows(const char* row, const std::vector<SharpCase>& cases) {
  int refused = 0;
  for (const SharpCase& c : cases) {
    if (c.throws == 0) continue;
    ++refused;
    Ck(RefusesWithInvalidArgument([&] { (void)dino8::kernel::SharpMeshEdges(BuildExact(c.in), c.angle); }), row, c.label, "the invalid angle is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

// ---------------------------------------------------------------- bisect
inline Mesh RunBisect(const BisectCase& c) {
  return dino8::kernel::BisectMesh(BuildExact(c.in), Point3d(c.point.x, c.point.y, c.point.z), Vector3d(c.normal.x, c.normal.y, c.normal.z), c.fill != 0, c.clear_inner != 0, c.clear_outer != 0);
}
inline void CheckBisectMeasures(const char* row, const std::vector<BisectCase>& cases) {
  for (const BisectCase& c : cases) {
    if (c.throws != 0) continue;
    try {
      const fammo::Measured m = fammo::Measure(RunBisect(c));
      Ck(Within(m.area, c.area, 1e-4), row, c.label, "area " + Num(m.area) + ", expected " + Num(c.area));
      Ck(m.closed == (c.closed != 0), row, c.label, std::string("closed manifold flag ") + (m.closed ? "true" : "false"));
      if (c.closed != 0) Ck(Within(m.volume, c.volume, 1e-4), row, c.label, "volume " + Num(m.volume) + ", expected " + Num(c.volume));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckBisectCounts(const char* row, const std::vector<BisectCase>& cases) {
  for (const BisectCase& c : cases) {
    if (c.throws != 0 || c.V < 0) continue;
    try {
      const fammo::Measured m = fammo::Measure(RunBisect(c));
      Ck(m.V == c.V && m.raw_vertices == m.V, row, c.label, "vertex count " + std::to_string(m.V) + ", expected " + std::to_string(c.V));
      Ck(m.E == c.E, row, c.label, "edge count " + std::to_string(m.E) + ", expected " + std::to_string(c.E));
      Ck(m.F == c.F, row, c.label, "face count " + std::to_string(m.F) + ", expected " + std::to_string(c.F));
    } catch (const std::exception& e) {
      Ck(false, row, c.label, std::string("the call threw: ") + e.what());
    }
  }
}
inline void CheckBisectThrows(const char* row, const std::vector<BisectCase>& cases) {
  int refused = 0;
  for (const BisectCase& c : cases) {
    if (c.throws == 0) continue;
    ++refused;
    Ck(RefusesWithInvalidArgument([&] { (void)RunBisect(c); }), row, c.label, "the zero normal is refused with std::invalid_argument");
  }
  Ck(refused > 0, row, "table", "the case table holds at least one invalid input");
}

}  // namespace fam_census_eight
