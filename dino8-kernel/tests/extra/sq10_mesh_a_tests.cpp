// SQ10 mesh squad, file A: Register rows of the mesh-subd-sculpt factory whose clauses are closed forms.
//  * Torus with non-default counts and in Exterior / Interior radius mode: the vertex set is the reference lattice (R + r cos a) cos b, ...
//    built in the test; the volume is n sin(2 pi / n) A R (A the area of the regular minor polygon, R its centroid radius).
//  * Recalculate Normals: windings are judged from directed edge counts and from triple-product volumes computed in sq10_mesh_support.h.
//  * Fill Holes by sides: closed forms of regular prisms ((n/2) r^2 sin(2 pi / n) times the depth).
//  * Triangulate options: the diagonals of a quad with hand-derived lengths and smallest angles.
//  * Solidify with offset: nested icosahedra (volume (5/12)(3 + sqrt 5) a^3, a = R / sin 72 degrees) and a flat sheet (volume area x thickness).
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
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

// Reference vertex set of the faceted torus with M major and m minor segments: ((R + r cos(2 pi j / m)) cos(2 pi k / M), ... sin, r sin(2 pi j / m)).
std::vector<Point3d> TorusReference(int M, int m, double R, double r) {
  std::vector<Point3d> ref;
  for (int k = 0; k < M; ++k)
    for (int j = 0; j < m; ++j) {
      const double rho = R + r * std::cos(2.0 * kPi * j / m);
      ref.emplace_back(rho * std::cos(2.0 * kPi * k / M), rho * std::sin(2.0 * kPi * k / M), r * std::sin(2.0 * kPi * j / m));
    }
  return ref;
}

// True when the mesh vertices and the reference points are the same set (each reference point matched by exactly one vertex within tol).
bool SameVertexSet(const Mesh& mesh, const std::vector<Point3d>& ref, double tol) {
  if (static_cast<size_t>(mesh.raw().m_V.Count()) != ref.size()) return false;
  std::vector<int> used(ref.size(), 0);
  for (int i = 0; i < mesh.raw().m_V.Count(); ++i) {
    int hit = -1;
    for (size_t j = 0; j < ref.size(); ++j)
      if (Vtx(mesh, i).DistanceTo(ref[j]) <= tol) {
        hit = static_cast<int>(j);
        break;
      }
    if (hit < 0 || used[static_cast<size_t>(hit)]++ != 0) return false;
  }
  return true;
}

// Every face is one lattice cell (k, k + 1) x (j, j + 1) of the reference torus.
bool FacesAreLatticeCells(const Mesh& mesh, const std::vector<Point3d>& ref, int M, int m, double tol) {
  std::vector<std::pair<int, int>> kj(static_cast<size_t>(mesh.raw().m_V.Count()));
  for (int i = 0; i < mesh.raw().m_V.Count(); ++i)
    for (size_t j = 0; j < ref.size(); ++j)
      if (Vtx(mesh, i).DistanceTo(ref[j]) <= tol) kj[static_cast<size_t>(i)] = {static_cast<int>(j) / m, static_cast<int>(j) % m};
  std::set<std::pair<int, int>> cells;
  for (int f = 0; f < mesh.raw().m_F.Count(); ++f) {
    const std::vector<int> r = Ring(mesh, f);
    if (r.size() != 4) return false;
    std::set<int> ks, js;
    for (int v : r) {
      ks.insert(kj[static_cast<size_t>(v)].first);
      js.insert(kj[static_cast<size_t>(v)].second);
    }
    if (ks.size() != 2 || js.size() != 2) return false;
    const int k0 = (*ks.begin() == 0 && *ks.rbegin() == M - 1) ? M - 1 : *ks.begin();
    const int j0 = (*js.begin() == 0 && *js.rbegin() == m - 1) ? m - 1 : *js.begin();
    if (!cells.insert({k0, j0}).second) return false;
  }
  return static_cast<int>(cells.size()) == M * m;
}

double TorusVolume(int M, int m, double R, double r) {
  const double A = m / 2.0 * r * r * std::sin(2.0 * kPi / m);
  return M * std::sin(2.0 * kPi / M) * A * R;
}

}  // namespace

// ---- D8-BLENDER-SPLIT-0140: Add Torus with other segment counts and radii, and in Exterior / Interior mode --------------------------------------
// Clauses: (1) M x m segments give M m vertices, M m quads, 2 M m edges, Euler 0, closed, the vertices are exactly the points
// ((R + r cos a_j) cos b_k, (R + r cos a_j) sin b_k, r sin a_j), the volume is M sin(2 pi / M) (m/2 r^2 sin(2 pi / m)) R; (2) Exterior / Interior
// radii e and i give R = (e + i)/2 and r = (e - i)/2: the vertex set is that of the torus (R, r), the largest distance of a vertex from the axis is
// e and the smallest is i (even m), the volume follows the same closed form; (3) interior >= exterior, interior <= 0, a non-finite radius and
// fewer than 3 segments are refused. 7 x 5 with R = 3, r = 0.75 (odd counts); 12 x 8 with e = 5, i = 3 gives R = 4, r = 1, volume 67.8823.
D8_EXTRA_TEST(Sq10MeshTorusNonDefaultCountsAndExteriorInteriorRadii) {
  {
    const int M = 7, m = 5;
    const double R = 3.0, r = 0.75;
    const Mesh t = MakeTorusMesh(M, m, R, r);
    const Counts c = CountsOf(t);
    const std::vector<Point3d> ref = TorusReference(M, m, R, r);
    d8test::Check(c.v == 35 && c.f == 35 && c.e == 70 && c.Euler() == 0, "torus 7 x 5: 35 vertices, 35 quads, 70 edges, Euler characteristic 0");
    d8test::Check(ClosedAndConsistent(t), "torus 7 x 5: closed, every edge walked once in each direction");
    d8test::Check(SameVertexSet(t, ref, 1e-5), "torus 7 x 5: the vertices are exactly the reference lattice");
    d8test::Check(FacesAreLatticeCells(t, ref, M, m, 1e-5), "torus 7 x 5: every face is one cell of the lattice, each cell once");
    d8test::Check(Near(SignedVolume(t), TorusVolume(M, m, R, r), 1e-4), W("torus 7 x 5: volume = M sin(2 pi/M) A R = %.5f, got %.5f", TorusVolume(M, m, R, r), SignedVolume(t)));
    d8test::Check(SignedVolume(t) > 0.0 && !SameVertexSet(MakeTorusMesh(5, 7, R, r), ref, 1e-5), "torus 7 x 5: positive volume, and 5 x 7 is a different vertex set (the counts are not swapped)");
  }
  {
    const int M = 12, m = 8;
    const double e = 5.0, in = 3.0;
    const Mesh t = MakeTorusMeshFromExteriorInterior(M, m, e, in);
    const std::vector<Point3d> ref = TorusReference(M, m, 4.0, 1.0);
    d8test::Check(CountsOf(t).v == 96 && CountsOf(t).f == 96 && CountsOf(t).e == 192 && CountsOf(t).Euler() == 0 && ClosedAndConsistent(t), "exterior 5, interior 3, 12 x 8: 96 vertices, 96 quads, Euler 0, closed");
    d8test::Check(SameVertexSet(t, ref, 1e-5) && FacesAreLatticeCells(t, ref, M, m, 1e-5), "exterior 5, interior 3: the torus with R = 4 and r = 1, one quad per lattice cell");
    double rmax = 0.0, rmin = 1e9, zmax = -1e9, zmin = 1e9;
    for (int i = 0; i < t.raw().m_V.Count(); ++i) {
      const double rho = std::hypot(Vtx(t, i).x, Vtx(t, i).y);
      rmax = std::max(rmax, rho);
      rmin = std::min(rmin, rho);
      zmax = std::max(zmax, Vtx(t, i).z);
      zmin = std::min(zmin, Vtx(t, i).z);
    }
    d8test::Check(Near(rmax, 5.0, 1e-5) && Near(rmin, 3.0, 1e-5), W("largest distance from the axis is the exterior radius 5 (got %.5f), the smallest the interior radius 3 (got %.5f)", rmax, rmin));
    d8test::Check(Near(zmax, 1.0, 1e-5) && Near(zmin, -1.0, 1e-5), "the tube half-height is (e - i)/2 = 1");
    d8test::Check(Near(SignedVolume(t), 12.0 * std::sin(kPi / 6.0) * (4.0 * std::sin(kPi / 4.0)) * 4.0, 1e-4) && Near(SignedVolume(t), 67.88225, 1e-4), "volume 12 sin(30 deg) x (4 sin 45 deg) x 4 = 67.88225");
    d8test::Check(!Near(SignedVolume(t), SignedVolume(MakeTorusMesh(M, m, 5.0, 3.0)), 1.0), "the exterior and interior radii are not passed through as the major and minor radius");
  }
  {
    // other radii and an odd minor count: e 2.5, i 0.5 gives R = 1.5, r = 1; 9 x 5 with e 5, i 3 gives R = 4, r = 1
    const Mesh a = MakeTorusMeshFromExteriorInterior(6, 6, 2.5, 0.5), b = MakeTorusMeshFromExteriorInterior(9, 5, 5.0, 3.0);
    d8test::Check(SameVertexSet(a, TorusReference(6, 6, 1.5, 1.0), 1e-5) && Near(SignedVolume(a), TorusVolume(6, 6, 1.5, 1.0), 1e-4), "e 2.5, i 0.5, 6 x 6: the torus with R = 1.5 and r = 1");
    d8test::Check(SameVertexSet(b, TorusReference(9, 5, 4.0, 1.0), 1e-5) && FacesAreLatticeCells(b, TorusReference(9, 5, 4.0, 1.0), 9, 5, 1e-5), "e 5, i 3, 9 x 5 (odd counts): the torus with R = 4 and r = 1");
  }
  d8test::Check(Throws([] { (void)MakeTorusMeshFromExteriorInterior(12, 8, 3.0, 5.0); }), "interior larger than exterior is refused");
  d8test::Check(Throws([] { (void)MakeTorusMeshFromExteriorInterior(12, 8, 4.0, 4.0); }), "interior equal to exterior is refused");
  d8test::Check(Throws([] { (void)MakeTorusMeshFromExteriorInterior(12, 8, 4.0, 0.0); }), "interior 0 is refused");
  d8test::Check(Throws([] { (void)MakeTorusMeshFromExteriorInterior(12, 8, std::nan(""), 1.0); }) && Throws([] { (void)MakeTorusMeshFromExteriorInterior(12, 8, 3.0, std::nan("")); }) && Throws([] { (void)MakeTorusMeshFromExteriorInterior(12, 8, INFINITY, 1.0); }), "a non-finite radius is refused");
  d8test::Check(Throws([] { (void)MakeTorusMeshFromExteriorInterior(2, 8, 5.0, 3.0); }) && Throws([] { (void)MakeTorusMeshFromExteriorInterior(12, 2, 5.0, 3.0); }), "fewer than 3 segments is refused");
  d8test::Check(!Throws([] { (void)MakeTorusMeshFromExteriorInterior(3, 3, 5.0, 3.0); }), "3 x 3 segments are legal");
  d8test::Check(!Throws([] { (void)MakeTorusMeshFromExteriorInterior(12, 8, 1.0, 0.05); }), "a small positive interior radius (0.05) is legal");
}

namespace {

// n . (centroid - centre) for the Newell normal n of face f (positive: the face looks away from `centre`).
double FaceLooksOutBy(const Mesh& m, int f, const Point3d& centre) {
  const std::vector<int> r = Ring(m, f);
  Vector3d n(0, 0, 0);
  Vector3d c(0, 0, 0);
  for (size_t k = 0; k < r.size(); ++k) {
    const Point3d a = Vtx(m, r[k]), b = Vtx(m, r[(k + 1) % r.size()]);
    n.x += (a.y - b.y) * (a.z + b.z);
    n.y += (a.z - b.z) * (a.x + b.x);
    n.z += (a.x - b.x) * (a.y + b.y);
    c += a - Point3d::Origin;
  }
  c /= static_cast<double>(r.size());
  return n * ((Point3d::Origin + c) - centre);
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

void FlipFace(Mesh& m, int f) {
  ON_MeshFace& face = m.raw().m_F[f];
  if (face.IsQuad()) {
    std::swap(face.vi[0], face.vi[3]);
    std::swap(face.vi[1], face.vi[2]);
  } else {
    std::swap(face.vi[0], face.vi[2]);
    face.vi[3] = face.vi[2];
  }
}

bool SameFaces(const Mesh& a, const Mesh& b) {
  if (a.raw().m_F.Count() != b.raw().m_F.Count() || a.raw().m_V.Count() != b.raw().m_V.Count()) return false;
  for (int i = 0; i < a.raw().m_F.Count(); ++i)
    if (Ring(a, i) != Ring(b, i)) return false;
  return true;
}

}  // namespace

// ---- D8-BLENDER-SPLIT-0133: Recalculate Normals, the Inside option and open meshes ---------------------------------------------------------------
// Clauses: (1) outside on a closed box with some faces reversed makes every face wind outward (n . (c - centre) > 0), volume +1000, closed;
// (2) Inside gives windings toward the centre (n . (c - centre) < 0), volume -1000; (3) an already outward box is left face for face by
// outside and wholly reversed by Inside; (4) each closed group is judged on its own: a 10-box next to an inverted 2-box (global volume
// 1000 - 8 > 0) still gets the small box turned outward, and with Inside both point inward; (5) an open sheet is only made consistent, the
// lowest-numbered face keeping its direction (a sheet whose face 0 faces -z ends facing -z; one whose face 0 faces +z ends facing +z), and for
// it Inside reverses the consistent result; (6) vertices and face count are unchanged.
D8_EXTRA_TEST(Sq10MeshRecalculateNormalsInsideOptionGroupsAndOpenMeshes) {
  const Point3d centre(5, 5, 5);
  d8test::Check(Near(SignedVolume(QuadBox(0, 0, 0, 10, 10, 10)), 1000.0, 1e-3), "fixture: the quad box winds outward (volume +1000)");
  {
    Mesh bad = QuadBox(0, 0, 0, 10, 10, 10);
    FlipFace(bad, 1);
    FlipFace(bad, 4);
    FlipFace(bad, 5);
    d8test::Check(!Consistent(bad), "fixture: three reversed faces are inconsistent");
    const Mesh out = RecalculateNormals(bad, false);
    bool all_out = true;
    for (int f = 0; f < 6; ++f) all_out = all_out && FaceLooksOutBy(out, f, centre) > 0.0;
    d8test::Check(all_out && ClosedAndConsistent(out) && Near(SignedVolume(out), 1000.0, 1e-3), "outside: all six faces look away from the centre, closed, volume +1000");
    d8test::Check(out.raw().m_V.Count() == 8 && out.raw().m_F.Count() == 6, "outside: 8 vertices and 6 faces as before");
    const Mesh in = RecalculateNormals(bad, true);
    bool all_in = true;
    for (int f = 0; f < 6; ++f) all_in = all_in && FaceLooksOutBy(in, f, centre) < 0.0;
    d8test::Check(all_in && ClosedAndConsistent(in) && Near(SignedVolume(in), -1000.0, 1e-3), "inside: all six faces look toward the centre, volume -1000");
  }
  {
    const Mesh good = QuadBox(0, 0, 0, 10, 10, 10);
    d8test::Check(SameFaces(RecalculateNormals(good, false), good), "outside on an outward box changes no face");
    const Mesh in = RecalculateNormals(good, true);
    bool reversed = true;
    for (int f = 0; f < 6; ++f) reversed = reversed && FaceLooksOutBy(in, f, centre) < 0.0;
    d8test::Check(reversed && Near(SignedVolume(in), -1000.0, 1e-3), "inside on an outward box reverses all six faces");
    Mesh inv = QuadBox(0, 0, 0, 10, 10, 10);
    for (int f = 0; f < 6; ++f) FlipFace(inv, f);
    d8test::Check(SameFaces(RecalculateNormals(inv, true), inv) && Near(SignedVolume(RecalculateNormals(inv, false)), 1000.0, 1e-3), "a fully reversed box: inside keeps it, outside turns it outward");
  }
  {
    Mesh both = QuadBox(0, 0, 0, 10, 10, 10);
    Mesh small = QuadBox(0, 0, 0, 2, 2, 2);
    for (int f = 0; f < 6; ++f) FlipFace(small, f);
    Append(both, small, 20, 0, 0);
    d8test::Check(Near(SignedVolume(both), 1000.0 - 8.0, 1e-3), "fixture: the global volume is positive although the small box is inverted");
    const Mesh out = RecalculateNormals(both, false);
    bool big_out = true, small_out = true;
    for (int f = 0; f < 6; ++f) big_out = big_out && FaceLooksOutBy(out, f, centre) > 0.0;
    for (int f = 6; f < 12; ++f) small_out = small_out && FaceLooksOutBy(out, f, Point3d(21, 1, 1)) > 0.0;
    d8test::Check(big_out && small_out && Near(SignedVolume(out), 1008.0, 1e-3), "outside: each closed box is judged on its own, total volume 1008");
    const Mesh in = RecalculateNormals(both, true);
    bool big_in = true, small_in = true;
    for (int f = 0; f < 6; ++f) big_in = big_in && FaceLooksOutBy(in, f, centre) < 0.0;
    for (int f = 6; f < 12; ++f) small_in = small_in && FaceLooksOutBy(in, f, Point3d(21, 1, 1)) < 0.0;
    d8test::Check(big_in && small_in && Near(SignedVolume(in), -1008.0, 1e-3), "inside: both boxes look inward, total volume -1008");
  }
  {
    // an open pyramid (square base missing, triangles written (c_i, c_i+1, apex) so that only their first edge is a naked one) wound inward: it has no
    // inside, so Outside leaves it as it is; written outward, Inside reverses it
    for (int rot = 0; rot < 3; ++rot) {
      Mesh pyr;
      const float c[5][3] = {{1, 1, 0}, {-1, 1, 0}, {-1, -1, 0}, {1, -1, 0}, {0, 0, 1}};
      for (const auto& q : c) pyr.raw().m_V.Append(ON_3fPoint(q[0], q[1], q[2]));
      Mesh pyr_in = pyr;
      for (int i = 0; i < 4; ++i) {
        const int a = i, b = (i + 1) % 4, apex = 4;
        const int out[3][3] = {{a, b, apex}, {apex, a, b}, {b, apex, a}};   // the same triangle with its corners rotated: the naked edge a-b is the first, second or third
        const int in[3][3] = {{b, a, apex}, {apex, b, a}, {a, apex, b}};
        AddTri(pyr, out[rot][0], out[rot][1], out[rot][2]);
        AddTri(pyr_in, in[rot][0], in[rot][1], in[rot][2]);
      }
      d8test::Check(SignedVolume(pyr) > 0.0 && SignedVolume(pyr_in) < 0.0 && NakedLoopCount(pyr) == 1, W("fixture: an open pyramid, outward and inward (naked edge is corner pair %.0f of its triangles)", rot));
      d8test::Check(SameFaces(RecalculateNormals(pyr_in, false), pyr_in) && SameFaces(RecalculateNormals(pyr, false), pyr), W("an open pyramid has no outside: Outside leaves it as it is, whichever way it is wound (corner rotation %.0f)", rot));
      d8test::Check(Near(SignedVolume(RecalculateNormals(pyr, true)), -SignedVolume(pyr), 1e-5) && Near(SignedVolume(RecalculateNormals(pyr_in, true)), -SignedVolume(pyr_in), 1e-5), "Inside reverses the open pyramid (either way wound)");
    }
  }
  {
    // cached normals are dropped by the operator
    Mesh box = QuadBox(0, 0, 0, 10, 10, 10);
    FlipFace(box, 2);
    box.raw().ComputeFaceNormals();
    box.raw().ComputeVertexNormals();
    const Mesh r = RecalculateNormals(box, false);
    d8test::Check(box.raw().HasFaceNormals() && box.raw().HasVertexNormals() && !r.raw().HasFaceNormals() && !r.raw().HasVertexNormals(), "the result carries no stale face or vertex normals");

  }
  {
    // a closed triangle mesh (icosahedron, 20 faces) with four faces reversed
    Mesh ico = MakeIcoSphereMesh(1, 1.0);
    for (int f : {0, 5, 7, 19}) FlipFace(ico, f);
    d8test::Check(!Consistent(ico), "fixture: the icosahedron with four reversed faces is inconsistent");
    const Mesh out = RecalculateNormals(ico, false), in = RecalculateNormals(ico, true);
    bool all_out = true, all_in = true;
    for (int f = 0; f < 20; ++f) {
      all_out = all_out && FaceLooksOutBy(out, f, Point3d::Origin) > 0.0;
      all_in = all_in && FaceLooksOutBy(in, f, Point3d::Origin) < 0.0;
    }
    d8test::Check(all_out && ClosedAndConsistent(out) && SignedVolume(out) > 2.5 && all_in && ClosedAndConsistent(in) && SignedVolume(in) < -2.5, "icosahedron: Outside gives 20 faces looking out (volume +2.536), Inside 20 faces looking in (-2.536)");
  }
  {
    // volumes far below 1: the sign of the volume decides, not its size
    Mesh tiny = QuadBox(0, 0, 0, 0.1, 0.1, 0.1);
    d8test::Check(Near(SignedVolume(tiny), 0.001, 1e-6), "fixture: a 0.1 box has volume 0.001");
    Mesh tiny_in = tiny;
    for (int f = 0; f < 6; ++f) FlipFace(tiny_in, f);
    d8test::Check(SignedVolume(RecalculateNormals(tiny_in, false)) > 0.0 && SignedVolume(RecalculateNormals(tiny, true)) < 0.0 && SignedVolume(RecalculateNormals(tiny, false)) > 0.0 && SignedVolume(RecalculateNormals(tiny_in, true)) < 0.0, "a 0.1 box (volume 0.001): Outside makes it positive and Inside negative, from either start");
  }
  {
    Mesh sheet = FlatSheet(3, 1.0);
    for (int f : {1, 4, 8}) FlipFace(sheet, f);
    d8test::Check(!Consistent(sheet), "fixture: a sheet with three reversed faces is inconsistent");
    const Mesh up = RecalculateNormals(sheet, false);
    bool all_up = true;
    for (int f = 0; f < 9; ++f) all_up = all_up && NormalZ(up, f) > 0.0;
    d8test::Check(Consistent(up) && all_up && NakedLoopCount(up) == 1, "open sheet, face 0 up: every face ends up (+z), still open");
    const Mesh down = RecalculateNormals(sheet, true);
    bool all_down = true;
    for (int f = 0; f < 9; ++f) all_down = all_down && NormalZ(down, f) < 0.0;
    d8test::Check(Consistent(down) && all_down, "open sheet with Inside: the consistent result is reversed, every face -z");
    Mesh base = FlatSheet(3, 1.0);
    FlipFace(base, 0);
    const Mesh follow = RecalculateNormals(base, false);
    bool all_dn = true;
    for (int f = 0; f < 9; ++f) all_dn = all_dn && NormalZ(follow, f) < 0.0;
    d8test::Check(Consistent(follow) && all_dn, "open sheet whose face 0 looks down: the others follow it, every face -z (an open mesh has no outside)");
    d8test::Check(Ring(follow, 0) == Ring(base, 0), "face 0 itself keeps its corner order");
    d8test::Check(SameFaces(RecalculateNormals(FlatSheet(3, 1.0), false), FlatSheet(3, 1.0)), "a consistent sheet is left as it is");
  }
  {
    Mesh mixed = QuadBox(0, 0, 0, 10, 10, 10);
    Mesh sheet = FlatSheet(2, 1.0);
    FlipFace(sheet, 2);
    Append(mixed, sheet, 30, 0, 0);
    const Mesh out = RecalculateNormals(mixed, false);
    bool box_out = true, sheet_up = true;
    for (int f = 0; f < 6; ++f) box_out = box_out && FaceLooksOutBy(out, f, centre) > 0.0;
    for (int f = 6; f < 10; ++f) sheet_up = sheet_up && NormalZ(out, f) > 0.0;
    d8test::Check(box_out && sheet_up, "a closed box and an open sheet in one mesh: the box faces out, the sheet is made consistent with its first face");
  }
}

// ---- D8-BLENDER-SPLIT-0126: Fill Holes with the Sides limit ---------------------------------------------------------------------------------------
// One mesh of a lidless 10-box (hole of 4 sides) and three open prisms of depth 2 and radius 1 with 8, 5 and 3 sides (two holes each, 7 holes in all),
// 5 + 8 + 5 + 3 = 21 faces. A hole of n sides is closed by one triangle (3), one quad (4) or n - 2 triangles; a hole is filled when its sides do not
// exceed the limit (inclusive); limit 0 fills everything; a prism of n sides closed has volume (n/2) sin(2 pi / n) x 2 (8: 5.656854, 5: 4.755283,
// 3: 2.598076) so the all-filled mesh has volume 1000 + 13.010213. Limit 2 changes nothing; a negative limit is refused.
D8_EXTRA_TEST(Sq10MeshFillHolesBySidesLimitIsInclusiveAndZeroFillsAll) {
  Mesh box = QuadBox(0, 0, 0, 10, 10, 10);
  box.raw().m_F.Remove(5);  // the lid
  Mesh all = box;
  Append(all, MakeCylinderMesh(8, 1.0, 2.0, CapFill::Nothing), 20, 0, 0);
  Append(all, MakeCylinderMesh(5, 1.0, 2.0, CapFill::Nothing), 40, 0, 0);
  Append(all, MakeCylinderMesh(3, 1.0, 2.0, CapFill::Nothing), 60, 0, 0);
  d8test::Check(all.raw().m_F.Count() == 21 && NakedLoopCount(all) == 7, "fixture: 21 faces and 7 boundary loops");
  struct Case { int limit; int faces; int loops; };
  const Case cases[] = {{2, 21, 7}, {3, 23, 5}, {4, 24, 4}, {5, 30, 2}, {7, 30, 2}, {8, 42, 0}, {0, 42, 0}, {100, 42, 0}};
  for (const Case& c : cases) {
    const Mesh out = FillHolesBySides(all, c.limit);
    d8test::Check(out.raw().m_F.Count() == c.faces, W("limit %.0f: the face count is %.0f", c.limit, c.faces));
    d8test::Check(NakedLoopCount(out) == c.loops, W("limit %.0f: %.0f boundary loops are left", c.limit, c.loops));
    d8test::Check(Consistent(out), W("limit %.0f: windings stay consistent (the caps wind against their neighbours)", c.limit));
  }
  const Mesh full = FillHolesBySides(all, 0);
  d8test::Check(ClosedAndConsistent(full), "limit 0: closed, every edge once forward once backward");
  const double expected = 1000.0 + 4.0 * std::sin(kPi / 4.0) * 2.0 + 2.5 * std::sin(2.0 * kPi / 5.0) * 2.0 + 1.5 * std::sin(2.0 * kPi / 3.0) * 2.0;
  d8test::Check(Near(SignedVolume(full), expected, 1e-4) && Near(expected, 1013.010213, 1e-5), W("limit 0: volume 1000 + prisms = %.6f, got %.6f", expected, SignedVolume(full)));
  const Mesh four = FillHolesBySides(all, 4);
  int quads = 0;
  for (int f = 0; f < four.raw().m_F.Count(); ++f) quads += four.raw().m_F[f].IsQuad() ? 1 : 0;
  int quads_before = 0;
  for (int f = 0; f < all.raw().m_F.Count(); ++f) quads_before += all.raw().m_F[f].IsQuad() ? 1 : 0;
  d8test::Check(quads == quads_before + 1, "the 4-sided hole is closed by one quad");
  d8test::Check(four.raw().m_V.Count() == all.raw().m_V.Count(), "no vertex is added (the caps use the rim vertices)");
  Mesh lidded = QuadBox(0, 0, 0, 10, 10, 10);
  d8test::Check(FillHolesBySides(lidded, 0).raw().m_F.Count() == 6, "a closed mesh has no hole: unchanged");
  {
    // two triangles meeting at one vertex: the boundary touches itself there, so neither loop is a simple hole and both stay open
    Mesh bow;
    const float v[5][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}};
    for (const auto& p : v) bow.raw().m_V.Append(ON_3fPoint(p[0], p[1], p[2]));
    AddTri(bow, 0, 1, 2);
    AddTri(bow, 0, 3, 4);
    d8test::Check(FillHolesBySides(bow, 0).raw().m_F.Count() == 2, "a boundary that touches itself at a vertex is left open");
    Mesh tri_hole = MakeCylinderMesh(3, 1.0, 2.0, CapFill::Nothing);
    d8test::Check(FillHolesBySides(tri_hole, 3).raw().m_F.Count() == 3 + 2 && FillHolesBySides(tri_hole, 2).raw().m_F.Count() == 3, "a prism of 3 sides has two triangular holes: limit 3 closes both with one triangle each (3 + 2 faces), limit 2 leaves them open");
  }
  {
    // a 4 x 4 sheet with an L-shaped hole inside (faces 5, 6, 9 removed): the hole loop has 8 edges, the outer outline 16. Limit 8 closes only the (non-convex) L with
    // 6 triangles facing +z, the outline stays open, the area is back to 16; limit 7 closes nothing; limit 16 closes the outline as well (a second cap of area 16)
    Mesh sheet = FlatSheet(4, 1.0);
    for (int f : {9, 6, 5}) sheet.raw().m_F.Remove(f);
    d8test::Check(sheet.raw().m_F.Count() == 13 && NakedLoopCount(sheet) == 2 && Near(TotalArea(sheet), 13.0, 1e-6), "fixture: 13 quads left, two boundary loops");
    const Mesh l8 = FillHolesBySides(sheet, 8);
    bool up = true;
    for (int f = 13; f < l8.raw().m_F.Count(); ++f) {
      double nz = 0.0;
      const std::vector<int> r = Ring(l8, f);
      for (size_t k = 0; k < r.size(); ++k) nz += (Vtx(l8, r[k]).x - Vtx(l8, r[(k + 1) % r.size()]).x) * (Vtx(l8, r[k]).y + Vtx(l8, r[(k + 1) % r.size()]).y);
      up = up && nz > 0.0;
    }
    d8test::Check(l8.raw().m_F.Count() == 13 + 6 && Near(TotalArea(l8), 16.0, 1e-5) && NakedLoopCount(l8) == 1 && up && Consistent(l8), "limit 8: the L-shaped hole is closed by 6 triangles facing +z (area back to 16), the 16-edge outline stays open");
    d8test::Check(FillHolesBySides(sheet, 7).raw().m_F.Count() == 13 && NakedLoopCount(FillHolesBySides(sheet, 7)) == 2, "limit 7: nothing is closed");
    d8test::Check(NakedLoopCount(FillHolesBySides(sheet, 16)) == 0 && Near(TotalArea(FillHolesBySides(sheet, 16)), 32.0, 1e-4), "limit 16: the outline is closed as well (a second cap of area 16)");
  }
  d8test::Check(Throws([&] { (void)FillHolesBySides(all, -1); }), "a negative limit is refused");
}

// ---- D8-BLENDER-SPLIT-0141: Triangulate Faces, the quad method and the minimum vertex count ------------------------------------------------------------
// Quad P0 (0,0), P1 (1,-2), P2 (4,4), P3 (0,2) (counter-clockwise, area 10): diagonal 0-2 has length sqrt 32 = 5.657, diagonal 1-3 has sqrt 17 = 4.123.
// Triangles of 0-2: (0 1 2) angles 108.43, 53.13, 18.43; (0 2 3) angles 45, 116.57, 18.43, smallest atan(1/3) = 18.43 deg. Triangles of 1-3: (0 1 3) angles
// 153.43, 12.53, 14.04; smallest atan(2/9) = 12.53 deg. So Fixed 0-2, FixedAlternate 1-3, Shortest 1-3, Longest 0-2, Beauty 0-2 (the longer diagonal
// because it has the larger smallest angle). The same quad with its corners rotated by one turns every answer to the other diagonal.
// A square has equal diagonals: shortest, longest and beauty take the first one. min_vertices 5 keeps quads, a triangle is always kept, below 3 is refused.
namespace {
std::set<std::set<int>> TriangleSets(const Mesh& m) {
  std::set<std::set<int>> t;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const std::vector<int> r = Ring(m, f);
    if (r.size() == 3) t.insert(std::set<int>(r.begin(), r.end()));
  }
  return t;
}
bool AllTrianglesCounterClockwise(const Mesh& m) {
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    if (CornerCount(m.raw().m_F[f]) != 3 || NormalZ(m, f) <= 0.0) return false;
  }
  return true;
}
Mesh OneQuad(const Point3d* p) {
  Mesh m;
  for (int i = 0; i < 4; ++i) m.raw().m_V.Append(ON_3fPoint(float(p[i].x), float(p[i].y), float(p[i].z)));
  AddQuad(m, 0, 1, 2, 3);
  return m;
}
}  // namespace

D8_EXTRA_TEST(Sq10MeshTriangulateQuadMethodsAndMinimumVertices) {
  using S = std::set<std::set<int>>;
  const S d02{{0, 1, 2}, {0, 2, 3}}, d13{{0, 1, 3}, {1, 2, 3}};
  const Point3d pa[4] = {Point3d(0, 0, 0), Point3d(1, -2, 0), Point3d(4, 4, 0), Point3d(0, 2, 0)};
  const Point3d pb[4] = {pa[1], pa[2], pa[3], pa[0]};  // the same quad, corners rotated by one
  const Mesh qa = OneQuad(pa), qb = OneQuad(pb);
  d8test::Check(Near(TotalArea(qa), 10.0, 1e-6) && NormalZ(qa, 0) > 0.0, "fixture: the quad has area 10 and faces +z");
  struct Row { QuadTriangulation m; const char* name; S a, b; };
  const Row rows[] = {{QuadTriangulation::Fixed, "fixed", d02, d02},
                      {QuadTriangulation::FixedAlternate, "fixed alternate", d13, d13},
                      {QuadTriangulation::ShortestDiagonal, "shortest diagonal", d13, d02},
                      {QuadTriangulation::LongestDiagonal, "longest diagonal", d02, d13},
                      {QuadTriangulation::Beauty, "beauty", d02, d13}};
  for (const Row& r : rows) {
    const Mesh ta = TriangulateFaces(qa, r.m, 4), tb = TriangulateFaces(qb, r.m, 4);
    const std::string na = std::string(r.name) + ": the quad splits along the diagonal this method picks, two counter-clockwise triangles of total area 10";
    const std::string nb = std::string(r.name) + ": the same quad with its corners rotated by one splits along the other physical diagonal where the method needs it";
    d8test::Check(ta.raw().m_F.Count() == 2 && TriangleSets(ta) == r.a && AllTrianglesCounterClockwise(ta) && Near(TotalArea(ta), 10.0, 1e-6), na.c_str());
    d8test::Check(tb.raw().m_F.Count() == 2 && TriangleSets(tb) == r.b && AllTrianglesCounterClockwise(tb) && Near(TotalArea(tb), 10.0, 1e-6), nb.c_str());
    d8test::Check(ta.raw().m_V.Count() == 4 && Vtx(ta, 2).DistanceTo(pa[2]) < 1e-6 && Vtx(ta, 3).DistanceTo(pa[3]) < 1e-6, "vertices and their order are kept");
  }
  {
    // a warped quad: P3 lifted to z = 5 makes the 3D diagonals sqrt 32 (0-2) and sqrt 42 (1-3), so the shortest is now 0-2 (in the plane it was 1-3), the longest 1-3
    const Point3d pw[4] = {Point3d(0, 0, 0), Point3d(1, -2, 0), Point3d(4, 4, 0), Point3d(0, 2, 5)};
    const Mesh w = OneQuad(pw);
    d8test::Check(TriangleSets(TriangulateFaces(w, QuadTriangulation::ShortestDiagonal, 4)) == d02 && TriangleSets(TriangulateFaces(w, QuadTriangulation::LongestDiagonal, 4)) == d13, "warped quad (P3 at z = 5): the shortest diagonal is 0-2, the longest 1-3 (3D lengths sqrt 32 and sqrt 42)");
  }
  {
    // Beauty on six more convex counter-clockwise quads with integer corners: the diagonal whose two triangles have the larger smallest interior angle (angles by the law of
    // cosines, worked out separately): true = 0-2, false = 1-3; every pair of smallest angles differs by more than 0.08 rad
    struct BQ { int p[4][2]; bool d02; };
    const BQ quads[] = {{{{3, -2}, {5, -1}, {6, 5}, {5, 4}}, false}, {{{2, -6}, {1, 6}, {-3, 4}, {-6, -4}}, true}, {{{1, 5}, {-3, -6}, {5, -3}, {6, -2}}, true},
                        {{{-5, 4}, {1, -6}, {5, -3}, {2, 3}}, false}, {{{-1, 3}, {-3, 1}, {-5, -4}, {-1, -5}}, false}, {{{5, 3}, {4, 5}, {-4, -5}, {6, -6}}, true}};
    for (const BQ& q : quads) {
      const Point3d pq[4] = {Point3d(q.p[0][0], q.p[0][1], 0), Point3d(q.p[1][0], q.p[1][1], 0), Point3d(q.p[2][0], q.p[2][1], 0), Point3d(q.p[3][0], q.p[3][1], 0)};
      d8test::Check(TriangleSets(TriangulateFaces(OneQuad(pq), QuadTriangulation::Beauty, 4)) == (q.d02 ? d02 : d13), W("beauty on quad (%.0f,%.0f) ... : the diagonal with the larger smallest angle", q.p[0][0], q.p[0][1]));
    }
  }
  {
    // a square: both diagonals are equal, so the first one (0-2 of the face ring) is taken by shortest, longest and beauty
    const Mesh box = QuadBox(0, 0, 0, 10, 10, 10);
    for (QuadTriangulation m : {QuadTriangulation::Fixed, QuadTriangulation::FixedAlternate, QuadTriangulation::ShortestDiagonal, QuadTriangulation::LongestDiagonal, QuadTriangulation::Beauty}) {
      const Mesh t = TriangulateFaces(box, m, 4);
      d8test::Check(t.raw().m_F.Count() == 12 && ClosedAndConsistent(t) && Near(SignedVolume(t), 1000.0, 1e-3) && Near(TotalArea(t), 600.0, 1e-3), "box: 12 triangles, closed, volume 1000, area 600 for every method");
      const S first = (m == QuadTriangulation::FixedAlternate) ? S{{0, 2, 1}, {2, 3, 1}} : S{{0, 2, 3}, {0, 3, 1}};
      const std::set<std::set<int>> got = TriangleSets(t);
      bool has_first = true;
      for (const auto& tri : first) has_first = has_first && got.count(tri) != 0;
      d8test::Check(has_first && got.size() == 12, "box face 0 (corners 0 2 3 1): the first diagonal, or the alternate one for FixedAlternate; 12 distinct triangles");
    }
  }
  {
    Mesh mixed = qa;
    mixed.raw().m_V.Append(ON_3fPoint(5.0f, 5.0f, 0.0f));
    AddTri(mixed, 2, 4, 3);
    const Mesh t4 = TriangulateFaces(mixed, QuadTriangulation::Fixed, 4);
    d8test::Check(t4.raw().m_F.Count() == 3 && Ring(t4, 2) == Ring(mixed, 1), "min vertices 4: the quad is split, the triangle kept as it was");
    const Mesh t3 = TriangulateFaces(mixed, QuadTriangulation::Fixed, 3);
    d8test::Check(t3.raw().m_F.Count() == 3, "min vertices 3: the same (a triangle cannot be split)");
    const Mesh t5 = TriangulateFaces(mixed, QuadTriangulation::Fixed, 5);
    d8test::Check(SameFaces(t5, mixed), "min vertices 5: no quad has that many corners, nothing changes");
  }
  {
    Mesh cached = QuadBox(0, 0, 0, 10, 10, 10);
    cached.raw().ComputeFaceNormals();
    d8test::Check(cached.raw().HasFaceNormals() && !TriangulateFaces(cached, QuadTriangulation::Fixed, 4).raw().HasFaceNormals(), "the result carries no stale face normals (their count changed)");
  }
  d8test::Check(Throws([&] { (void)TriangulateFaces(qa, QuadTriangulation::Fixed, 2); }) && Throws([&] { (void)TriangulateFaces(qa, QuadTriangulation::Fixed, -1); }), "min vertices below 3 is refused");
}

// ---- D8-BLENDER-SPLIT-0154: Solidify of a closed mesh and the Offset parameter ----------------------------------------------------------------------
// Thickness t, offset o in [-1, 1]: outer layer at t (1 + o)/2 along the normals, inner layer at t (o - 1)/2. Icosahedron of circumradius 1 (vertex
// normals are radial by symmetry): layers at radii Ro = 1 + t (1 + o)/2 and Ri = 1 + t (o - 1)/2, volume c R^3 with c = (5/12)(3 + sqrt 5)/sin^3 72 deg,
// so the shell volume is c (Ro^3 - Ri^3): t = 0.2 gives 0.488 c (o = -1), 0.602 c (o = 0), 0.728 c (o = 1). The two layers are two closed pieces, the inner one
// reversed (volume -c Ri^3). Flat 10 x 10 sheet, t = 2: slab z in [t (o - 1)/2, t (1 + o)/2], volume 200, area 2 x 100 + 40 x 2 = 280, V 50, F 48, E 96.
// Refused: t <= 0 or not finite, |o| > 1, a thickness that turns the inner layer inside out (t = 1.5 at o = -1 puts it at radius -0.5).
D8_EXTRA_TEST(Sq10MeshSolidifyClosedMeshAndOffsetPlaceTheLayers) {
  const double a1 = 1.0 / std::sin(2.0 * kPi / 5.0);
  const double c = 5.0 / 12.0 * (3.0 + std::sqrt(5.0)) * a1 * a1 * a1;
  const Mesh ico = MakeIcoSphereMesh(1, 1.0);
  d8test::Check(Near(SignedVolume(ico), c, 1e-5), "fixture: the icosahedron has volume c");
  const double t = 0.2;
  for (double o : {-1.0, 0.0, 1.0, 0.5}) {
    const double ro = 1.0 + t * (1.0 + o) / 2.0, ri = 1.0 + t * (o - 1.0) / 2.0;
    const Mesh s = SolidifyMesh(ico, t, o);
    d8test::Check(CountsOf(s).v == 24 && CountsOf(s).f == 40 && CountsOf(s).e == 60 && ClosedAndConsistent(s) && s.raw().m_V.Count() == 24, W("offset %.1f: 24 vertices (none unused), 40 faces, 60 edges, closed", o));
    d8test::Check(Near(SignedVolume(s), c * (ro * ro * ro - ri * ri * ri), 1e-4), W("offset %.1f: shell volume c (Ro^3 - Ri^3) = %.5f", o, c * (ro * ro * ro - ri * ri * ri)));
    int outer = 0, inner = 0;
    bool outer_ok = true, inner_ok = true;
    for (int f = 0; f < s.raw().m_F.Count(); ++f) {
      const std::vector<int> r = Ring(s, f);
      const double rad = (Vtx(s, r[0]) - Point3d::Origin).Length();
      const double look = FaceLooksOutBy(s, f, Point3d::Origin);
      if (Near(rad, ro, 1e-5)) {
        ++outer;
        outer_ok = outer_ok && look > 0.0;
      } else if (Near(rad, ri, 1e-5)) {
        ++inner;
        inner_ok = inner_ok && look < 0.0;
      }
    }
    d8test::Check(outer == 20 && inner == 20 && outer_ok && inner_ok, W("offset %.1f: 20 faces at radius %.3f looking out, 20 faces at radius %.3f looking in", o, ro, ri));
    const std::vector<Mesh> pieces = s.SplitDisjointPieces();
    d8test::Check(pieces.size() == 2, "two disjoint pieces");
  }
  d8test::Check(Throws([&] { (void)SolidifyMesh(ico, 1.5, -1.0); }), "a thickness that turns the inner layer inside out is refused");
  d8test::Check(!Throws([&] { (void)SolidifyMesh(ico, 0.9, -1.0); }), "thickness 0.9 (inner radius 0.1) is legal");
  d8test::Check(Throws([&] { (void)SolidifyMesh(ico, 0.0, 0.0); }) && Throws([&] { (void)SolidifyMesh(ico, -0.2, 0.0); }) && Throws([&] { (void)SolidifyMesh(ico, std::nan(""), 0.0); }) && Throws([&] { (void)SolidifyMesh(ico, INFINITY, 0.0); }), "thickness 0, negative or not finite is refused");
  d8test::Check(Throws([&] { (void)SolidifyMesh(ico, 0.2, 1.01); }) && Throws([&] { (void)SolidifyMesh(ico, 0.2, -1.01); }) && Throws([&] { (void)SolidifyMesh(ico, 0.2, std::nan("")); }), "an offset outside [-1, 1] is refused");
  d8test::Check(!Throws([&] { (void)SolidifyMesh(ico, 0.2, 1.0); }) && !Throws([&] { (void)SolidifyMesh(ico, 0.2, -1.0); }), "offsets -1 and +1 are legal");
  const Mesh sheet = FlatSheet(4, 2.5);
  for (double o : {-1.0, 0.0, 1.0, 0.5}) {
    const double zin = 2.0 * (o - 1.0) / 2.0, zout = 2.0 * (1.0 + o) / 2.0;
    const Mesh s = SolidifyMesh(sheet, 2.0, o);
    double zmin = 1e9, zmax = -1e9;
    std::set<float> zs;
    for (int i = 0; i < s.raw().m_V.Count(); ++i) {
      zmin = std::min(zmin, Vtx(s, i).z);
      zmax = std::max(zmax, Vtx(s, i).z);
      zs.insert(s.raw().m_V[i].z);
    }
    d8test::Check(Near(zmin, zin, 1e-5) && Near(zmax, zout, 1e-5) && zs.size() == 2, W("sheet, offset %.1f: the two layers lie at z = %.2f and %.2f", o, zin, zout));
    const Counts cc = CountsOf(s);
    d8test::Check(cc.v == 50 && cc.f == 48 && cc.e == 96 && ClosedAndConsistent(s), "sheet: V 50, F 48, E 96, closed manifold");
    d8test::Check(Near(SignedVolume(s), 200.0, 1e-3) && Near(TotalArea(s), 280.0, 1e-3), "sheet: volume 200 (area x thickness), area 280 (2 A + P t)");
  }
  {
    // the same sheet stood up in the plane y = 0 (normal -y): the layers follow the normals, so for t = 2 they lie at y = -t (1 + o)/2 (outer) and -t (o - 1)/2 (inner)
    Mesh wall = sheet;
    for (int i = 0; i < wall.raw().m_V.Count(); ++i) {
      const ON_3fPoint q = wall.raw().m_V[i];
      wall.raw().m_V[i] = ON_3fPoint(q.x, -q.z, q.y);
    }
    for (double o : {-1.0, 0.0, 1.0}) {
      const Mesh s = SolidifyMesh(wall, 2.0, o);
      double ymin = 1e9, ymax = -1e9;
      for (int i = 0; i < s.raw().m_V.Count(); ++i) {
        ymin = std::min(ymin, Vtx(s, i).y);
        ymax = std::max(ymax, Vtx(s, i).y);
      }
      d8test::Check(Near(ymax, -(2.0 * (o - 1.0) / 2.0), 1e-5) && Near(ymin, -(2.0 * (1.0 + o) / 2.0), 1e-5) && Near(SignedVolume(s), 200.0, 1e-3), W("sheet standing in y = 0, offset %.1f: the layers follow the normal (-y)", o));
    }
  }
}
