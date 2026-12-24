// SQ20 repair squad r2: extra assertions for D8-BLENDER-SCULPT-0016 (Init Face Sets: every face gets the id of its loose part or of its flat region). Oracle:
//  * the face index of the seed of a flat-region search must be 0 .. F - 1: F and -1 are refused with std::invalid_argument;
//  * two faces that share an edge are in one LOOSE PART whatever the angle between them, even a sheet folded back on itself (the two normals are exactly opposite, 180 degrees): ids equal;
//  * a flat region is bounded by the ANGLE between the unit normals, not by the sizes of the faces: two faces of area 50 each, folded by 40 degrees, are two regions at the limit 30 degrees
//    and one region at the limit 45 degrees (a normal that is not made unit would give the cosine |n1||n2| cos 40 = 2500 cos 40, clamped to 1, an angle of 0, and join them at 30 degrees).
//    Folded by exactly the limit (30 degrees at limit 30) the faces join (the limit is inclusive).
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "test_registry.h"

namespace {
using dino8::kernel::FaceSetInit;
using dino8::kernel::Mesh;

void Tri(Mesh& m, int a, int b, int c) {
  ON_MeshFace f;
  f.vi[0] = a; f.vi[1] = b; f.vi[2] = c; f.vi[3] = c;
  m.raw().m_F.Append(f);
}
void Vtx(Mesh& m, double x, double y, double z) { m.raw().m_V.Append(ON_3fPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z))); }

// Two big right-angle quads (10 x 10, as four triangles) meeting along the edge x = 0, y in [0, 10], the second one folded up by `foldDeg` from the first.
Mesh Folded(double foldDeg) {
  Mesh m;
  const double a = foldDeg * 3.14159265358979323846 / 180.0;
  // face 0: the plane z = 0, x from -10 to 0; face 1: rotated about the y axis by the fold angle, x from 0 to 10 cos a, z up by 10 sin a
  Vtx(m, -10, 0, 0); Vtx(m, 0, 0, 0); Vtx(m, 0, 10, 0); Vtx(m, -10, 10, 0);
  Vtx(m, 10 * std::cos(a), 0, 10 * std::sin(a)); Vtx(m, 10 * std::cos(a), 10, 10 * std::sin(a));
  Tri(m, 0, 1, 2);
  Tri(m, 0, 2, 3);
  Tri(m, 1, 4, 5);
  Tri(m, 1, 5, 2);
  return m;
}
}  // namespace

D8_EXTRA_TEST(Sq20R2FlatRegionSeedIndexMustBeAFace) {
  const Mesh m = Folded(0.0);
  auto refused = [&](auto&& fn) { try { fn(); } catch (const std::invalid_argument&) { return true; } return false; };
  d8test::Check(refused([&] { dino8::kernel::FlatLinkedFaces(m, 4, 30.0); }) && refused([&] { dino8::kernel::FlatLinkedFaces(m, -1, 30.0); }), "FlatLinkedFaces refuses the seed 4 (one past the last of four faces) and -1");
  d8test::Check(dino8::kernel::FlatLinkedFaces(m, 3, 30.0).size() == 4, "the last face (index 3) is a valid seed and finds the flat quad pair");
}

D8_EXTRA_TEST(Sq20R2FlatRegionsAreBoundedByTheAngleNotByTheFaceSizes) {
  const Mesh f40 = Folded(40.0);
  const auto at30 = dino8::kernel::InitFaceSets(f40, FaceSetInit::FlatRegions, 30.0);
  const auto at45 = dino8::kernel::InitFaceSets(f40, FaceSetInit::FlatRegions, 45.0);
  d8test::Check(at30.size() == 4 && at30[0] == at30[1] && at30[2] == at30[3] && at30[0] != at30[2], "a 40 degree fold of two big flat faces gives two regions at the limit 30 degrees");
  d8test::Check(at45.size() == 4 && at45[0] == at45[1] && at45[1] == at45[2] && at45[2] == at45[3], "the same fold is one region at the limit 45 degrees");
  const auto loose = dino8::kernel::InitFaceSets(f40, FaceSetInit::LooseParts);
  d8test::Check(loose.size() == 4 && loose[0] == loose[3] && loose[1] == loose[2] && loose[0] == loose[1], "the folded sheet is one loose part");
  const Mesh f30 = Folded(30.0);
  const auto edge = dino8::kernel::InitFaceSets(f30, FaceSetInit::FlatRegions, 30.0);
  d8test::Check(edge.size() == 4 && edge[0] == edge[3], "a fold of exactly the limit (30 degrees at limit 30) joins the faces: the limit is inclusive");
}

D8_EXTRA_TEST(Sq20R2LoosePartCrossesAFoldedBackSheet) {
  // 300 two-triangle sheets folded back on themselves (the second normal is the first one reversed) with awkward coordinates: one loose part each
  unsigned long long st = 88172645463325252ULL;
  auto rnd = [&]() { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return (st % 100000ULL) / 10000.0 - 5.0; };
  bool allOne = true;
  for (int i = 0; i < 300; ++i) {
    const double ax = rnd(), ay = rnd(), az = rnd(), bx = rnd(), by = rnd(), bz = rnd(), cx = rnd(), cy = rnd(), cz = rnd(), s = 0.25 + std::fabs(rnd()) / 5.0;
    Mesh m;
    Vtx(m, ax, ay, az); Vtx(m, bx, by, bz); Vtx(m, cx, cy, cz);
    // D = C + s (B - A): on the same side of the edge A-B as C, so the face (B, A, D) is the face (A, B, C) turned over
    Vtx(m, cx + s * (bx - ax), cy + s * (by - ay), cz + s * (bz - az));
    Tri(m, 0, 1, 2);
    Tri(m, 1, 0, 3);
    const auto ids = dino8::kernel::InitFaceSets(m, FaceSetInit::LooseParts);
    if (ids.size() != 2 || ids[0] != ids[1]) allOne = false;
  }
  d8test::Check(allOne, "300 sheets folded back by 180 degrees are each one loose part");
}
