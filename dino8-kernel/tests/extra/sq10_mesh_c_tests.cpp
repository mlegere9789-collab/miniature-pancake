// SQ10 mesh squad, file C: extrude region groups, flip of selected faces, shrink/fatten with weights and even thickness.
// Oracles: a 4 x 4 unit sheet (counts and perimeters worked by hand), a two-quad roof (area weighted normal (0,0,2)), the signed volume of a 10-box
// (a face at distance h from the origin contributes A h / 3), the regular octahedron of circumradius R (volume 4 R^3 / 3, face planes at R / sqrt 3),
// the cube (face planes move by d: (a + 2 d)^3) and the icosahedron (inradius a (3 sqrt 3 + sqrt 15) / 12).
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

double NormalZ(const Mesh& m, int f) {
  const std::vector<int> r = Ring(m, f);
  double nz = 0.0;
  for (size_t k = 0; k < r.size(); ++k) {
    const Point3d a = Vtx(m, r[k]), b = Vtx(m, r[(k + 1) % r.size()]);
    nz += (a.x - b.x) * (a.y + b.y);
  }
  return nz;
}

bool CyclicEqual(const std::vector<int>& a, const std::vector<int>& b) {
  if (a.size() != b.size()) return false;
  for (size_t s = 0; s < a.size(); ++s) {
    bool same = true;
    for (size_t k = 0; k < a.size(); ++k) same = same && a[(k + s) % a.size()] == b[k];
    if (same) return true;
  }
  return false;
}

int CountAtZ(const Mesh& m, double z) {
  int n = 0;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) n += Near(Vtx(m, i).z, z, 1e-6) ? 1 : 0;
  return n;
}

int CountAt(const Mesh& m, double x, double y, double z) {
  int n = 0;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) n += Vtx(m, i).DistanceTo(Point3d(x, y, z)) < 1e-6 ? 1 : 0;
  return n;
}

}  // namespace

// ---- D8-BLENDER-SPLIT-0121 / -0122: Extrude Region, region detection from a selection and the normal flip ------------------------------------------------
// 4 x 4 unit sheet (vertex j * 5 + i, face j * 4 + i). Select faces {0, 1} (a 2 x 1 patch, outline 6 edges), {6} (touches the patch only at the corner (2,1)) and {15}
// (a corner quad): three regions, because regions are joined by shared EDGES only. Raised by 2: every region gets its own moved vertices and one wall per outline
// edge: V = 25 + 6 + 4 + 4 = 39 (the corner (2,1) exists twice at z = 2), F = 16 + 6 + 4 + 4 = 30, area = 16 + (6 + 4 + 4) 2 = 44, 14 vertices at z = 2 and 25 at
// z = 0. Faces {0, 1, 2} share edges and make one 3 x 1 region: V = 33, F = 24, area 16 + 8 d. A negative distance moves the region down by the same amount with the same
// walls (area 16 + 14 |d|) and the surface stays consistently wound. A roof of two quads, slopes +-1 (area weighted normal (-1,0,1) + (1,0,1) = (0,0,2)): extruded together
// by sqrt 2 every vertex moves by exactly (0, 0, sqrt 2); the left quad alone moves along its own normal (-1,0,1)/sqrt 2, by (-1, 0, 1). An index out of range is
// refused and an empty selection changes nothing.
D8_EXTRA_TEST(Sq10MeshExtrudeRegionGroupsByEdgesAndMovesAlongTheAreaWeightedNormal) {
  const Mesh sheet = FlatSheet(4, 1.0);
  {
    const Mesh out = ExtrudeFaceRegion(sheet, {0, 1, 6, 15}, 2.0);
    const Counts c = CountsOf(out);
    d8test::Check(c.v == 39 && c.f == 30, W("three regions raised by 2: V 39, F 30 (got %.0f, %.0f)", c.v, c.f));
    d8test::Check(Near(TotalArea(out), 44.0, 1e-4), W("area 16 + 14 x 2 = 44 (got %.4f)", TotalArea(out)));
    d8test::Check(CountAtZ(out, 2.0) == 14 && CountAtZ(out, 0.0) == 25, "14 vertices at z = 2, the 25 original vertices stay at z = 0");
    d8test::Check(CountAt(out, 2, 1, 2) == 2 && CountAt(out, 2, 1, 0) == 1, "the corner shared by two regions is moved once per region: two vertices at (2,1,2)");
    d8test::Check(Consistent(out), "the walls are wound against their neighbours: consistent");
    bool lifted = true;
    for (int f = 0; f < out.raw().m_F.Count(); ++f) {
      const std::vector<int> r = Ring(out, f);
      bool all_up = true;
      for (int v : r) all_up = all_up && Near(Vtx(out, v).z, 2.0, 1e-6);
      if (all_up) lifted = lifted && NormalZ(out, f) > 0.0;
    }
    d8test::Check(lifted, "the raised faces still face +z");
    const Mesh joined = ExtrudeFaceRegion(sheet, {0, 1, 2}, 2.0);
    d8test::Check(CountsOf(joined).v == 33 && CountsOf(joined).f == 24 && Near(TotalArea(joined), 16.0 + 8.0 * 2.0, 1e-4), "faces 0, 1, 2 share edges: one 3 x 1 region, V 33, F 24, area 32");
    d8test::Check(CountAt(joined, 1, 0, 2) == 1 && CountAt(joined, 2, 0, 2) == 1 && CountAt(joined, 1, 1, 2) == 1 && CountAt(joined, 2, 1, 2) == 1, "the vertices between the three faces are moved once (not once per face)");
    const Mesh apart = ExtrudeFaceRegion(sheet, {0, 2}, 2.0);
    d8test::Check(CountsOf(apart).v == 33 && CountsOf(apart).f == 24 && Near(TotalArea(apart), 32.0, 1e-4), "faces 0 and 2 (no shared edge or vertex) are two single-quad regions: V 33, F 24, area 32");
  }
  {
    const Mesh down = ExtrudeFaceRegion(sheet, {0, 1, 6, 15}, -1.0);
    d8test::Check(CountsOf(down).v == 39 && CountsOf(down).f == 30 && CountAtZ(down, -1.0) == 14 && CountAtZ(down, 0.0) == 25, "negative distance -1: 14 vertices move to z = -1");
    d8test::Check(Near(TotalArea(down), 16.0 + 14.0, 1e-4) && Consistent(down), "negative distance: area 16 + 14 x 1 = 30, still consistent");
    d8test::Check(CountsOf(ExtrudeFaceRegion(sheet, {0, 1, 6, 15}, 0.0)).v == 39 && CountAtZ(ExtrudeFaceRegion(sheet, {0, 1, 6, 15}, 0.0), 0.0) == 39, "distance 0: the copies stay in the sheet");
  }
  {
    Mesh roof;
    const float v[6][3] = {{0, 0, 0}, {1, 0, 1}, {2, 0, 0}, {0, 1, 0}, {1, 1, 1}, {2, 1, 0}};
    for (const auto& p : v) roof.raw().m_V.Append(ON_3fPoint(p[0], p[1], p[2]));
    AddQuad(roof, 0, 1, 4, 3);
    AddQuad(roof, 1, 2, 5, 4);
    const double s2 = std::sqrt(2.0);
    const Mesh both = ExtrudeFaceRegion(roof, {0, 1}, s2);
    bool exact = CountsOf(both).v == 12;
    for (const auto& p : v) exact = exact && CountAt(both, p[0], p[1], p[2] + s2) == 1 && CountAt(both, p[0], p[1], p[2]) == 1;
    d8test::Check(exact, "roof, both quads one region: every vertex copy lies exactly (0, 0, sqrt 2) above its original");
    const Mesh left = ExtrudeFaceRegion(roof, {0}, s2);
    d8test::Check(CountAt(left, -1, 0, 1) == 1 && CountAt(left, 0, 0, 2) == 1 && CountAt(left, 0, 1, 2) == 1 && CountAt(left, -1, 1, 1) == 1 && CountAt(left, 0, 0, 0) == 1, "left quad alone moves along its own normal (-1,0,1)/sqrt 2 by sqrt 2: (0,0,0) goes to (-1,0,1), (1,0,1) to (0,0,2)");
    d8test::Check(CountAt(left, 0, 0, s2) == 0, "... and not straight up");
  }
  d8test::Check(Throws([&] { (void)ExtrudeFaceRegion(sheet, {16}, 1.0); }) && Throws([&] { (void)ExtrudeFaceRegion(sheet, {-1}, 1.0); }), "a face index out of range is refused");
  d8test::Check(CountsOf(ExtrudeFaceRegion(sheet, {}, 1.0)).v == 25 && CountsOf(ExtrudeFaceRegion(sheet, {}, 1.0)).f == 16, "an empty selection changes nothing");
}

// ---- D8-BLENDER-SPLIT-0127: Flip Normals on selected faces only -----------------------------------------------------------------------------------------------
// 10-box: a face at distance h from the origin along its outward normal contributes A h / 3 = 333.33 to the volume (faces on x = 10, y = 10, z = 10) or 0 (faces on
// 0). Flipping the x = 10 and z = 10 faces (ids 4, 5) gives 1000 - 4 x 333.33 = -333.33. The listed faces get their corner order reversed (the cycle read backwards), the
// others keep theirs, vertices are unchanged; a face listed twice is flipped once; flipping the same list again restores the box; an empty list changes nothing; a
// triangle stays a triangle (0 1 2 -> 0 2 1 as a cycle); an index out of range is refused.
D8_EXTRA_TEST(Sq10MeshFlipSelectedFacesOnly) {
  const Mesh box = QuadBox(0, 0, 0, 10, 10, 10);
  const Mesh f = FlipFaces(box, {4, 5});
  d8test::Check(Near(SignedVolume(f), 1000.0 - 4.0 * 100.0 * 10.0 / 3.0, 1e-3) && Near(SignedVolume(f), -333.333, 1e-2), "flipping the faces on x = 10 and z = 10: volume 1000 - 4 x 333.33 = -333.33");
  bool rings = true;
  for (int i = 0; i < 6; ++i) {
    const std::vector<int> a = Ring(box, i), b = Ring(f, i);
    const bool listed = i == 4 || i == 5;
    const std::vector<int> reversed(a.rbegin(), a.rend());
    rings = rings && (listed ? CyclicEqual(b, reversed) && !CyclicEqual(b, a) : b == a);
  }
  d8test::Check(rings, "faces 4 and 5 have their corner order reversed (the cycle read backwards), the other four keep theirs");
  d8test::Check(f.raw().m_V.Count() == 8 && f.raw().m_F.Count() == 6 && Near(TotalArea(f), 600.0, 1e-4) && !Consistent(f), "vertices and area unchanged; the winding is no longer consistent");
  d8test::Check(Near(SignedVolume(FlipFaces(box, {4, 4, 5})), SignedVolume(f), 1e-6) && Ring(FlipFaces(box, {4, 4, 5}), 4) == Ring(f, 4), "a face listed twice is flipped once");
  d8test::Check(Near(SignedVolume(FlipFaces(f, {4, 5})), 1000.0, 1e-3) && Ring(FlipFaces(f, {4, 5}), 5) == Ring(box, 5), "flipping the same faces again restores the box");
  d8test::Check(Near(SignedVolume(FlipFaces(box, {0, 1, 2, 3, 4, 5})), -1000.0, 1e-3), "all six faces: volume -1000");
  d8test::Check(Near(SignedVolume(FlipFaces(box, {})), 1000.0, 1e-3) && Ring(FlipFaces(box, {}), 3) == Ring(box, 3), "an empty list changes nothing");
  Mesh mixed;
  for (int i = 0; i < 4; ++i) mixed.raw().m_V.Append(ON_3fPoint(float(i), float(i * i), 0.0f));
  AddTri(mixed, 0, 1, 2);
  AddQuad(mixed, 0, 1, 2, 3);
  const Mesh t = FlipFaces(mixed, {0});
  d8test::Check(CornerCount(t.raw().m_F[0]) == 3 && CyclicEqual(Ring(t, 0), {0, 2, 1}) && !CyclicEqual(Ring(t, 0), {0, 1, 2}) && Ring(t, 1) == Ring(mixed, 1), "a triangle stays a triangle with its corners reversed (0 2 1 as a cycle); the quad is untouched");
  {
    Mesh cached = box;
    cached.raw().ComputeFaceNormals();
    cached.raw().ComputeVertexNormals();
    const Mesh f1 = FlipFaces(cached, {1});
    d8test::Check(cached.raw().HasFaceNormals() && cached.raw().HasVertexNormals() && !f1.raw().HasFaceNormals() && !f1.raw().HasVertexNormals(), "the result carries no stale face or vertex normals");

  }
  d8test::Check(Throws([&] { (void)FlipFaces(box, {6}); }) && Throws([&] { (void)FlipFaces(box, {-1}); }), "a face index out of range is refused");
}

namespace {

// Regular octahedron of circumradius R: vertices +x -x +y -y +z -z (ids 0..5), outward triangles.
Mesh Octahedron(double R) {
  Mesh m;
  const float r = float(R);
  const float v[6][3] = {{r, 0, 0}, {-r, 0, 0}, {0, r, 0}, {0, -r, 0}, {0, 0, r}, {0, 0, -r}};
  for (const auto& p : v) m.raw().m_V.Append(ON_3fPoint(p[0], p[1], p[2]));
  for (int sx = 0; sx < 2; ++sx)
    for (int sy = 0; sy < 2; ++sy)
      for (int sz = 0; sz < 2; ++sz) {
        const int a = sx, b = 2 + sy, c = 4 + sz;
        const bool odd = (sx + sy + sz) % 2 == 1;  // an odd number of negative axes: swap two corners to keep the face looking outward
        if (odd) AddTri(m, a, c, b);
        else AddTri(m, a, b, c);
      }
  return m;
}

// Distance of the plane of every face from the origin, smallest and largest.
std::pair<double, double> PlaneDistances(const Mesh& m) {
  double lo = 1e9, hi = -1e9;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const std::vector<int> r = Ring(m, f);
    const Point3d a = Vtx(m, r[0]);
    Vector3d n = ON_CrossProduct(Vtx(m, r[1]) - a, Vtx(m, r[2]) - a);
    n.Unitize();
    const double d = n * (a - Point3d::Origin);
    lo = std::min(lo, d);
    hi = std::max(hi, d);
  }
  return {lo, hi};
}

}  // namespace

// ---- D8-BLENDER-SPLIT-0276: Shrink/Fatten with per-vertex weights and the even-thickness option ------------------------------------------------------------------
// Octahedron of circumradius 2 (vertex normals radial by symmetry, faces at distance 2 / sqrt 3 from the centre): vertex i moves to (2 + d w_i) e_i: with d = 0.5
// and weights (1, 0, 0.5, 2, -1, 0.25) the vertices are (2.5,0,0) (-2,0,0) (0,2.25,0) (0,-3,0) (0,0,1.5) (0,0,-2.125); weight 0 keeps a vertex. Even thickness: each
// vertex normal makes cos = 1/sqrt 3 with its faces, so the step is d sqrt 3: R' = 2 + d sqrt 3, every face plane at 2 / sqrt 3 + d (the thickness really is d),
// volume 4 R'^3 / 3; with all weights 0.5 the step is 0.5 d sqrt 3. Cube of side 10, d = 1: even gives (10 + 2 d)^3 = 1728 (d = -1: 512); without even the corners move
// d / sqrt 3 per face plane: (10 + 2 d / sqrt 3)^3. Icosahedron of circumradius 1 with even thickness d = 0.2: inradius rho = a (3 sqrt 3 + sqrt 15) / 12 grows to
// rho + d, volume c ((rho + d) / rho)^3. A distance that is not finite, a weight list of the wrong size and a non-finite weight are refused.
D8_EXTRA_TEST(Sq10MeshShrinkFattenWeightsAndEvenThickness) {
  const double s3 = std::sqrt(3.0);
  const Mesh oct = Octahedron(2.0);
  d8test::Check(Near(SignedVolume(oct), 4.0 * 8.0 / 3.0, 1e-4), "fixture: the octahedron has volume 4 R^3 / 3");
  {
    const std::vector<double> w{1, 0, 0.5, 2, -1, 0.25};
    const Mesh out = ShrinkFattenMesh(oct, 0.5, w, false);
    const Point3d want[6] = {Point3d(2.5, 0, 0), Point3d(-2, 0, 0), Point3d(0, 2.25, 0), Point3d(0, -3, 0), Point3d(0, 0, 1.5), Point3d(0, 0, -2.125)};
    bool ok = out.raw().m_V.Count() == 6;
    for (int i = 0; i < 6; ++i) ok = ok && Vtx(out, i).DistanceTo(want[i]) < 1e-5;
    d8test::Check(ok, "weights (1, 0, 0.5, 2, -1, 0.25) at d = 0.5: vertex i at (2 + 0.5 w_i) on its axis");
    d8test::Check(out.raw().m_F.Count() == 8 && Ring(out, 3) == Ring(oct, 3), "faces and vertex order unchanged");
    {
      const Mesh we = ShrinkFattenMesh(oct, 0.5, w, true);
      const double st = 0.5 * std::sqrt(3.0);
      const double rr[6] = {2.0 + st * 1, 2.0, 2.0 + st * 0.5, 2.0 + st * 2, 2.0 - st * 1, 2.0 + st * 0.25};
      const Point3d wantv[6] = {Point3d(rr[0], 0, 0), Point3d(-rr[1], 0, 0), Point3d(0, rr[2], 0), Point3d(0, -rr[3], 0), Point3d(0, 0, rr[4]), Point3d(0, 0, -rr[5])};
      bool okw = true;
      for (int i = 0; i < 6; ++i) okw = okw && Vtx(we, i).DistanceTo(wantv[i]) < 1e-5;
      d8test::Check(okw, "weights together with even thickness: vertex i moves by d w_i sqrt 3 along its axis");
    }
    const Mesh plain = ShrinkFattenMesh(oct, 0.5);
    d8test::Check(Near(SignedVolume(plain), 4.0 / 3.0 * 2.5 * 2.5 * 2.5, 1e-4), "no weights: every vertex moves by 0.5, R' = 2.5");
    const Mesh ones = ShrinkFattenMesh(oct, 0.5, std::vector<double>(6, 1.0), false);
    d8test::Check(Near(SignedVolume(ones), SignedVolume(plain), 1e-6), "weights of 1 equal no weights");
  }
  {
    const Mesh even = ShrinkFattenMesh(oct, 0.5, {}, true);
    const double R2 = 2.0 + 0.5 * s3;
    d8test::Check(Near(SignedVolume(even), 4.0 / 3.0 * R2 * R2 * R2, 1e-4), W("even thickness: R' = 2 + d sqrt 3 = %.5f, volume %.4f", R2, 4.0 / 3.0 * R2 * R2 * R2));
    const std::pair<double, double> pd = PlaneDistances(even);
    d8test::Check(Near(pd.first, 2.0 / s3 + 0.5, 1e-5) && Near(pd.second, 2.0 / s3 + 0.5, 1e-5), W("every face plane moved by exactly d = 0.5: %.5f", 2.0 / s3 + 0.5));
    const std::pair<double, double> pn = PlaneDistances(ShrinkFattenMesh(oct, 0.5));
    d8test::Check(pn.first < 2.0 / s3 + 0.4 && pn.first > 2.0 / s3 + 0.2, "without even the face planes move by d / sqrt 3 = 0.289 only");
    const Mesh half = ShrinkFattenMesh(oct, 0.5, std::vector<double>(6, 0.5), true);
    const double R3 = 2.0 + 0.25 * s3;
    d8test::Check(Near(SignedVolume(half), 4.0 / 3.0 * R3 * R3 * R3, 1e-4), "weights 0.5 with even: step 0.5 x 0.5 x sqrt 3");
    const Mesh shrink = ShrinkFattenMesh(oct, -0.5, {}, true);
    const double R4 = 2.0 - 0.5 * s3;
    d8test::Check(Near(SignedVolume(shrink), 4.0 / 3.0 * R4 * R4 * R4, 1e-4), "even, d = -0.5 shrinks: R' = 2 - 0.5 sqrt 3");
  }
  {
    const Mesh cube = QuadBox(0, 0, 0, 10, 10, 10);
    d8test::Check(Near(SignedVolume(ShrinkFattenMesh(cube, 1.0, {}, true)), 1728.0, 0.05), "cube, even, d = 1: (10 + 2)^3 = 1728");
    d8test::Check(Near(SignedVolume(ShrinkFattenMesh(cube, -1.0, {}, true)), 512.0, 0.05), "cube, even, d = -1: 8^3 = 512");
    const double side = 10.0 + 2.0 / s3;
    d8test::Check(Near(SignedVolume(ShrinkFattenMesh(cube, 1.0, {}, false)), side * side * side, 0.05), "cube, not even, d = 1: (10 + 2 / sqrt 3)^3");
    d8test::Check(Near(SignedVolume(ShrinkFattenMesh(cube, 0.0, {}, true)), 1000.0, 1e-3), "d = 0 changes nothing");
  }
  {
    const double a = 1.0 / std::sin(2.0 * kPi / 5.0);
    const double c = 5.0 / 12.0 * (3.0 + std::sqrt(5.0)) * a * a * a;
    const double rho = a * (3.0 * s3 + std::sqrt(15.0)) / 12.0;
    const Mesh ico = MakeIcoSphereMesh(1, 1.0);
    const Mesh out = ShrinkFattenMesh(ico, 0.2, {}, true);
    const std::pair<double, double> pd = PlaneDistances(out);
    d8test::Check(Near(pd.first, rho + 0.2, 1e-4) && Near(pd.second, rho + 0.2, 1e-4), W("icosahedron, even: inradius %.5f grows by exactly 0.2", rho));
    d8test::Check(Near(SignedVolume(out), c * std::pow((rho + 0.2) / rho, 3.0), 1e-3), "icosahedron, even: volume c ((rho + d)/rho)^3");
  }
  {
    // two faces of unequal area meeting at a ridge: F1 = x in [-3, 0], y in [0, 1] at z = 0 (area 3, normal +z), F2 = the wall x = 0, y in [0, 1], z in [0, 1] (area 1, normal +x).
    // The ridge vertices B = (0,0,0) and C = (0,1,0) have the area-weighted normal (3 (0,0,1) + 1 (1,0,0)) / |.| = (1, 0, 3)/sqrt 10 (counting each face once would give
    // (1,0,1)/sqrt 2): with d = 1, B goes to (0.316228, 0, 0.948683); A = (-3,0,0) belongs to F1 only and goes to (-3, 0, 1); E = (0,0,1) belongs to F2 only and goes to
    // (1, 0, 1). Even thickness at B: the normals make cosines 3/sqrt 10 and 1/sqrt 10 with the two faces, mean 0.632456, so the step is 1/0.632456 = 1.581139 times longer: (0.5, 0, 1.5).
    Mesh fold;
    const float v[6][3] = {{-3, 0, 0}, {0, 0, 0}, {0, 1, 0}, {-3, 1, 0}, {0, 0, 1}, {0, 1, 1}};
    for (const auto& p : v) fold.raw().m_V.Append(ON_3fPoint(p[0], p[1], p[2]));
    AddQuad(fold, 0, 1, 2, 3);
    AddQuad(fold, 1, 2, 5, 4);
    const Mesh out = ShrinkFattenMesh(fold, 1.0);
    const double s10 = std::sqrt(10.0);
    d8test::Check(Vtx(out, 1).DistanceTo(Point3d(1.0 / s10, 0, 3.0 / s10)) < 1e-5 && Vtx(out, 2).DistanceTo(Point3d(1.0 / s10, 1, 3.0 / s10)) < 1e-5, "ridge vertices move along the area-weighted normal (1, 0, 3)/sqrt 10");
    d8test::Check(Vtx(out, 0).DistanceTo(Point3d(-3, 0, 1)) < 1e-5 && Vtx(out, 4).DistanceTo(Point3d(1, 0, 1)) < 1e-5, "vertices of one face only move along that face's normal");
    const Mesh even = ShrinkFattenMesh(fold, 1.0, {}, true);
    d8test::Check(Vtx(even, 1).DistanceTo(Point3d(0.5, 0, 1.5)) < 1e-5 && Vtx(even, 0).DistanceTo(Point3d(-3, 0, 1)) < 1e-5, "even thickness at the ridge: the step is divided by the mean cosine 0.632456: (0.5, 0, 1.5); a one-face vertex moves by d");
  }
  {
    // a zero-area triangle written first is ignored: the even step of the octahedron is the same with it
    Mesh with_degenerate;
    for (int i = 0; i < oct.raw().m_V.Count(); ++i) with_degenerate.raw().m_V.Append(oct.raw().m_V[i]);
    AddTri(with_degenerate, 0, 0, 1);
    for (int f = 0; f < oct.raw().m_F.Count(); ++f) { const std::vector<int> r = Ring(oct, f); AddTri(with_degenerate, r[0], r[1], r[2]); }
    const Mesh out = ShrinkFattenMesh(with_degenerate, 0.5, {}, true);
    const double R2 = 2.0 + 0.5 * s3;
    bool ok = true;
    for (int i = 0; i < 6; ++i) ok = ok && Near((Vtx(out, i) - Point3d::Origin).Length(), R2, 1e-5);
    d8test::Check(ok, "a zero-area triangle in front of the faces changes nothing: every octahedron vertex still moves by d sqrt 3");
  }
  {
    Mesh cached = QuadBox(0, 0, 0, 10, 10, 10);
    cached.raw().ComputeFaceNormals();
    cached.raw().ComputeVertexNormals();
    const Mesh sf = ShrinkFattenMesh(cached, 1.0);
    d8test::Check(cached.raw().HasFaceNormals() && cached.raw().HasVertexNormals() && !sf.raw().HasFaceNormals() && !sf.raw().HasVertexNormals(), "the result carries no stale face or vertex normals (the vertices moved)");
  }
  d8test::Check(Throws([&] { (void)ShrinkFattenMesh(oct, std::nan("")); }) && Throws([&] { (void)ShrinkFattenMesh(oct, INFINITY); }), "a distance that is not finite is refused");
  d8test::Check(Throws([&] { (void)ShrinkFattenMesh(oct, 1.0, {1.0, 1.0, 1.0}); }) && Throws([&] { (void)ShrinkFattenMesh(oct, 1.0, std::vector<double>(7, 1.0)); }), "a weight list of the wrong size is refused");
  d8test::Check(Throws([&] { (void)ShrinkFattenMesh(oct, 1.0, {1, 1, 1, 1, 1, std::nan("")}); }), "a weight that is not finite is refused");
}
