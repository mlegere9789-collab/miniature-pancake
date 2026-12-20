// SQ10 mesh squad: the quadric-error decimator of the app (dino8-app/src/geom/Remesh.cpp, behind ReduceMesh) at reduction ratios other than one half.
// Oracle: the unit sphere is analytic. A triangulated sphere of radius 10 (the 1280-face ico sphere) reduced to a fraction of its faces must stay a closed
// consistently wound surface of Euler characteristic 2, with exactly the target number of faces (each collapse of a closed triangle mesh removes two faces and
// the targets 128, 320 and 960 have the parity of 1280), every vertex must stay within 5 percent of the radius from the centre, and the volume must stay
// between 90 percent of the volume before and the ball volume 4 pi r^3 / 3 plus 2 percent.
#include <array>
#include <cmath>
#include <set>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_REMESH
#include "geom/Remesh.h"

D8_EXTRA_TEST(Sq10MeshDecimateToQuarterAndThreeQuartersKeepsTheSphere) {
  using namespace dino8::kernel;
  using namespace sq10;
  const double r = 10.0;
  const Mesh sphere = MakeIcoSphereMesh(4, r);
  const int faces = sphere.raw().m_F.Count();
  const double v0 = SignedVolume(sphere);
  const double ball = 4.0 / 3.0 * kPi * r * r * r;
  d8test::Check(faces == 1280 && v0 > 0.9 * ball && v0 < ball, "fixture: 1280 faces, volume below the ball volume");
  for (double ratio : {0.1, 0.25, 0.75}) {
    const int target = static_cast<int>(std::lround(ratio * faces));
    const Mesh out = dino8::app::remesh::Decimate(sphere, target, false);
    const int got = out.raw().m_F.Count();
    d8test::Check(got == target, W("ratio %.2f: %.0f faces, exactly the target (every collapse of a closed mesh removes two faces)", ratio, got));
    d8test::Check(out.raw().HasFaceNormals() && out.raw().HasVertexNormals(), W("ratio %.2f: the result carries face and vertex normals for display", ratio));
    const Counts c = CountsOf(out);
    d8test::Check(ClosedAndConsistent(out), W("ratio %.2f: closed, every edge once forward once backward", ratio));
    d8test::Check(c.Euler() == 2, W("ratio %.2f: Euler characteristic 2 (V %.0f)", ratio, c.v));
    double rmin = 1e9, rmax = 0.0;
    for (int i = 0; i < out.raw().m_V.Count(); ++i) {
      const double d = (Vtx(out, i) - Point3d::Origin).Length();
      rmin = std::min(rmin, d);
      rmax = std::max(rmax, d);
    }
    d8test::Check(rmin >= 0.95 * r && rmax <= 1.05 * r, W("ratio %.2f: every vertex within 5 percent of the radius (%.3f to %.3f)", ratio, rmin, rmax));
    const double v = SignedVolume(out);
    d8test::Check(v >= 0.9 * v0 && v <= ball * 1.02, W("ratio %.2f: volume %.1f between 90 percent of the volume before and the ball plus 2 percent", ratio, v));
  }
  {
    // quad input is triangulated first: a 10-box cut 3 times per edge (96 quads) with a target of 192 triangles keeps its shape exactly
    const Mesh quads = SubdivideMeshEdges(QuadBox(0, 0, 0, 10, 10, 10), 3);
    const Mesh tri = dino8::app::remesh::Decimate(quads, 192, false);
    d8test::Check(quads.raw().m_F.Count() == 96 && tri.raw().m_F.Count() == 192 && ClosedAndConsistent(tri), "a 96-quad box becomes 192 triangles, closed and consistent");
    d8test::Check(Near(SignedVolume(tri), 1000.0, 1e-3) && Near(TotalArea(tri), 600.0, 1e-3), "... of volume 1000 and area 600");
    for (int target : {150, 100, 60, 24}) {
      const Mesh half = dino8::app::remesh::Decimate(quads, target, false);
      d8test::Check(half.raw().m_F.Count() == target && ClosedAndConsistent(half) && CountsOf(half).Euler() == 2, W("the same box reduced to %.0f triangles: exactly the target, closed, Euler characteristic 2", target));
      d8test::Check(Near(SignedVolume(half), 1000.0, 1e-2) && Near(TotalArea(half), 600.0, 1e-2), W("... and still the exact box (volume 1000, area 600): collapses inside a flat face cost nothing (%.0f triangles)", target));
    }
  }
  {
    // an open flat 8 x 8 sheet (128 triangles) with the boundary kept: reduced to 100 and to 40 triangles it is still flat with area 64 (no triangle folded over)
    // and every one of its 32 boundary lattice vertices is still there, forming one outline loop
    const Mesh sheet = FlatSheet(8, 1.0);
    for (int target : {100, 40}) {
      const Mesh out = dino8::app::remesh::Decimate(sheet, target, true);
      bool flat = true;
      int boundary_found = 0;
      for (int i = 0; i < out.raw().m_V.Count(); ++i) {
        const Point3d p = Vtx(out, i);
        flat = flat && Near(p.z, 0.0, 1e-6);
        if (p.x < 1e-6 || p.y < 1e-6 || p.x > 8 - 1e-6 || p.y > 8 - 1e-6) ++boundary_found;
      }
      d8test::Check(out.raw().m_F.Count() == target && flat && Near(TotalArea(out), 64.0, 1e-3), W("flat sheet to %.0f triangles with the boundary kept: exactly the target, still flat, area 64", target));
      d8test::Check(boundary_found == 32 && NakedLoopCount(out) == 1, W("... all 32 boundary vertices still there, one outline loop (%.0f triangles)", target));
    }
    const Mesh loose = dino8::app::remesh::Decimate(sheet, 40, false);
    d8test::Check(loose.raw().m_F.Count() <= 42 && loose.raw().m_F.Count() >= 40 && TotalArea(loose) <= 64.0 + 1e-3, "without the boundary constraint the sheet also reaches the target (its outline may move in, area stays below 64)");
  }
  d8test::Check(dino8::app::remesh::Decimate(sphere, 321, false).raw().m_F.Count() == 320, "an odd target 321 stops at 320 (the first even count at or below it: each collapse removes two faces)");
  {
    // One collapse against a separate quadric reference (Garland and Heckbert): the unit icosahedron with every vertex displaced by 0.05 (sin(3i + 2), sin(5i + 3), sin(7i + 4)),
    // 20 triangles. A vertex quadric is the sum of the plane quadrics [n d] [n d]^T of its faces (n the unit normal, d = -n . p); an edge costs h^T (Qa + Qb) h at the point h
    // solving the 3 x 3 system of Qa + Qb (the midpoint if it is singular); the cheapest edge is collapsed. Reduced by one collapse (target 18) the mesh must have lost exactly
    // that edge's two vertices for one at the reference point, every other vertex staying where it was. The cheapest edge is separated from the next by more than 0.01 and the
    // face list is built so that face 0 touches that edge, so leaving out one face's plane changes the choice.
    const double phi = (1.0 + std::sqrt(5.0)) / 2.0;
    const double base[12][3] = {{0, 1, phi}, {0, -1, phi}, {0, 1, -phi}, {0, -1, -phi}, {1, phi, 0}, {-1, phi, 0}, {1, -phi, 0}, {-1, -phi, 0}, {phi, 0, 1}, {-phi, 0, 1}, {phi, 0, -1}, {-phi, 0, -1}};
    Mesh ico;
    for (int i = 0; i < 12; ++i) {
      const double len = std::sqrt(base[i][0] * base[i][0] + base[i][1] * base[i][1] + base[i][2] * base[i][2]);
      ico.raw().m_V.Append(ON_3fPoint(float(base[i][0] / len + 0.05 * std::sin(3.0 * i + 2.0)), float(base[i][1] / len + 0.05 * std::sin(5.0 * i + 3.0)), float(base[i][2] / len + 0.05 * std::sin(7.0 * i + 4.0))));
    }
    const double edge = 1.0 / std::sin(2.0 * kPi / 5.0);
    std::vector<std::array<int, 3>> tris;
    for (int a = 0; a < 12; ++a)
      for (int b = a + 1; b < 12; ++b)
        for (int c = b + 1; c < 12; ++c) {
          double u[3], v[3], w[3];
          for (int k = 0; k < 3; ++k) {
            u[k] = base[a][k] - base[b][k]; v[k] = base[b][k] - base[c][k]; w[k] = base[a][k] - base[c][k];
          }
          const double lu = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]), lv = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), lw = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
          const double l = std::sqrt(1.0 + phi * phi);   // the base vectors have length sqrt(1 + phi^2): edge 2 in those units
          if (std::abs(lu - 2.0) < 1e-9 && std::abs(lv - 2.0) < 1e-9 && std::abs(lw - 2.0) < 1e-9) {
            (void)l; (void)edge;
            const Vector3d n = ON_CrossProduct(Vtx(ico, b) - Vtx(ico, a), Vtx(ico, c) - Vtx(ico, a));
            const Vector3d centroid = (Vtx(ico, a) - Point3d::Origin) + (Vtx(ico, b) - Point3d::Origin) + (Vtx(ico, c) - Point3d::Origin);
            tris.push_back(n * centroid < 0.0 ? std::array<int, 3>{a, c, b} : std::array<int, 3>{a, b, c});
          }
        }
    for (const auto& t : tris) AddTri(ico, t[0], t[1], t[2]);
    d8test::Check(tris.size() == 20 && ClosedAndConsistent(ico) && SignedVolume(ico) > 0.0, "fixture: the displaced icosahedron is a closed outward mesh of 20 triangles");
    // reference quadrics
    std::vector<std::array<std::array<double, 4>, 4>> quadric(12);
    for (auto& q : quadric)
      for (auto& row : q) row.fill(0.0);
    for (const auto& t : tris) {
      Vector3d n = ON_CrossProduct(Vtx(ico, t[1]) - Vtx(ico, t[0]), Vtx(ico, t[2]) - Vtx(ico, t[0]));
      n.Unitize();
      const double plane[4] = {n.x, n.y, n.z, -(n * (Vtx(ico, t[0]) - Point3d::Origin))};
      for (int v : t)
        for (int i = 0; i < 4; ++i)
          for (int j = 0; j < 4; ++j) quadric[static_cast<size_t>(v)][static_cast<size_t>(i)][static_cast<size_t>(j)] += plane[i] * plane[j];
    }
    struct Cheapest { double cost = 1e300, second = 1e300; int a = -1, b = -1; Point3d at; };
    Cheapest best;
    std::set<std::pair<int, int>> edges;
    for (const auto& t : tris)
      for (int k = 0; k < 3; ++k) edges.insert({std::min(t[static_cast<size_t>(k)], t[static_cast<size_t>((k + 1) % 3)]), std::max(t[static_cast<size_t>(k)], t[static_cast<size_t>((k + 1) % 3)])});
    bool singular = false;
    for (const auto& [a, b] : edges) {
      double K[4][4];
      for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) K[i][j] = quadric[static_cast<size_t>(a)][static_cast<size_t>(i)][static_cast<size_t>(j)] + quadric[static_cast<size_t>(b)][static_cast<size_t>(i)][static_cast<size_t>(j)];
      const auto det3 = [](const double m[3][3]) { return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]); };
      double A[3][3];
      for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) A[i][j] = K[i][j];
      const double D = det3(A);
      double x[3];
      if (std::abs(D) < 1e-9) {
        singular = true;
        const Point3d pa = Vtx(ico, a), pb = Vtx(ico, b);
        x[0] = 0.5 * (pa.x + pb.x); x[1] = 0.5 * (pa.y + pb.y); x[2] = 0.5 * (pa.z + pb.z);
      } else {
        for (int col = 0; col < 3; ++col) {
          double M[3][3];
          for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c) M[r][c] = c == col ? -K[r][3] : A[r][c];
          x[col] = det3(M) / D;
        }
      }
      const double h[4] = {x[0], x[1], x[2], 1.0};
      double cost = 0.0;
      for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) cost += h[i] * K[i][j] * h[j];
      if (cost < best.cost) {
        best.second = best.cost;
        best.cost = cost; best.a = a; best.b = b; best.at = Point3d(x[0], x[1], x[2]);
      } else if (cost < best.second) {
        best.second = cost;
      }
    }
    d8test::Check(!singular && best.second - best.cost > 0.01, "fixture: every edge has a regular optimum and the cheapest edge is clearly the cheapest");
    const bool touches_face0 = best.a == tris[0][0] || best.a == tris[0][1] || best.a == tris[0][2] || best.b == tris[0][0] || best.b == tris[0][1] || best.b == tris[0][2];
    d8test::Check(touches_face0, "fixture: face 0 has a vertex on the cheapest edge");
    const Mesh one = dino8::app::remesh::Decimate(ico, 18, false);
    d8test::Check(one.raw().m_F.Count() == 18 && one.raw().m_V.Count() == 11 && ClosedAndConsistent(one), "one collapse: 18 faces, 11 vertices, still closed");
    int at_reference = 0, kept = 0;
    for (int i = 0; i < one.raw().m_V.Count(); ++i) {
      if (Vtx(one, i).DistanceTo(best.at) < 1e-4) ++at_reference;
      for (int v = 0; v < 12; ++v)
        if (v != best.a && v != best.b && Vtx(one, i).DistanceTo(Vtx(ico, v)) < 1e-6) ++kept;
    }
    d8test::Check(at_reference == 1 && kept == 10, "the two ends of the cheapest edge are replaced by the vertex at the reference optimum, the other ten vertices stay where they were");
    // A closed mesh has no boundary: asking to preserve the boundary must not move the interior optimum onto an end point.
    const Mesh one_pb = dino8::app::remesh::Decimate(ico, 18, true);
    int at_reference_pb = 0, kept_pb = 0;
    for (int i = 0; i < one_pb.raw().m_V.Count(); ++i) {
      if (Vtx(one_pb, i).DistanceTo(best.at) < 1e-4) ++at_reference_pb;
      for (int v = 0; v < 12; ++v)
        if (v != best.a && v != best.b && Vtx(one_pb, i).DistanceTo(Vtx(ico, v)) < 1e-6) ++kept_pb;
    }
    d8test::Check(one_pb.raw().m_F.Count() == 18 && ClosedAndConsistent(one_pb) && at_reference_pb == 1 && kept_pb == 10,
                  "with preserve_boundary on a closed mesh the collapse still lands on the reference optimum (no boundary vertex exists to pin it to)");
  }
  const Mesh same = dino8::app::remesh::Decimate(sphere, faces + 100, false);
  d8test::Check(same.raw().m_F.Count() == faces && Near(SignedVolume(same), v0, 1e-3), "a target above the face count changes nothing");
}
#endif
