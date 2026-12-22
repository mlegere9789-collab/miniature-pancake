// SQ24 mesh squad: Laplacian relaxation with fixed vertices, picture-frame insets and window openings of dino8/kernel/mesh_sq24.h. Expected values are
// worked out here: eigenmodes of the umbrella operator on a regular polygon, the Jacobi recurrence on small grids, the miter formula of an inset polygon
// (checked by the distance from every inner corner to the outer edge lines) and the area law opening = scale^2 x face.
#include <cmath>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "sq24_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace sq24;
using dino8::kernel::FaceMesh;
using dino8::kernel::LaplacianSmooth;
using dino8::kernel::PictureFrame;
using dino8::kernel::WindowFaces;

constexpr double kPi = 3.14159265358979323846;

// Distance from point p to the line through a and b in the plane z = 0.
double LineDistance(const Point3d& p, const Point3d& a, const Point3d& b) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  return std::fabs(dx * (p.y - a.y) - dy * (p.x - a.x)) / std::hypot(dx, dy);
}

// D8-GH-WEAVER-6909: Laplacian smoothing with fixed vertices.
// One Jacobi step moves a free vertex to P + lambda (mean of its edge neighbours - P), all from the old positions. Unit square: each corner has two neighbours
// (the adjacent corners), so with lambda 1 the corner (0,0) goes to the mean of (1,0) and (0,1) = (1/2,1/2), and so does every other corner (Gauss-Seidel would
// give (3/4,3/4) for corner 1); lambda 1/2 gives (1/4,1/4) and (3/4,1/4). Pinned corner 0: the others go to (1/2,1/2). 3 x 3 vertices with the boundary fixed and the
// centre raised by h: the centre's four neighbours stay at 0 so z_k = h (1 - lambda)^k. 4 x 4 vertices, boundary fixed, the four inner vertices raised by h: each has two
// inner and two boundary neighbours, z' = (1 - lambda) h + lambda (2 h + 0) / 4 = h (1 - lambda / 2). A regular octagon (one face) with vertex i displaced by
// cos(2 pi m i / 8) in z: the neighbours' mean is cos(2 pi m / 8) times it, so the mode is multiplied by (1 - lambda) + lambda cos(2 pi m / 8) per step; the
// in-plane radius (mode m = 1) is multiplied by the same factor for m = 1.
D8_EXTRA_TEST(Sq24MeshLaplacianSmoothingRelaxesFreeVerticesAndHoldsTheFixedOnes) {
  const double t = 1e-12;
  {
    const FaceMesh sq = Grid(1, 1);
    const FaceMesh a = LaplacianSmooth(sq, 1, 1.0, {});
    bool all = true;
    for (const Point3d& p : a.vertices) all = all && NearPt(p, 0.5, 0.5, 0, t);
    d8test::Check(all, "unit square, lambda 1, one step: all four corners go to the centre (all updated from the old positions)");
    const FaceMesh h = LaplacianSmooth(sq, 1, 0.5, {});
    d8test::Check(NearPt(h.vertices[0], 0.25, 0.25, 0, t) && NearPt(h.vertices[1], 0.75, 0.25, 0, t) && NearPt(h.vertices[2], 0.25, 0.75, 0, t) && NearPt(h.vertices[3], 0.75, 0.75, 0, t),
                  "unit square, lambda 1/2: each corner moves half way to the mean of its two neighbours");
    const FaceMesh p = LaplacianSmooth(sq, 1, 1.0, {0});
    d8test::Check(NearPt(p.vertices[0], 0, 0, 0, t) && NearPt(p.vertices[1], 0.5, 0.5, 0, t) && NearPt(p.vertices[2], 0.5, 0.5, 0, t) && NearPt(p.vertices[3], 0.5, 0.5, 0, t),
                  "unit square with corner 0 fixed: it stays, the others go to (1/2,1/2) using its position");
    d8test::Check(p.faces == sq.faces, "smoothing keeps the faces");
  }
  {
    FaceMesh g = Grid(2, 2);
    g.vertices[4].z = 2.0;
    const std::vector<int> boundary = {0, 1, 2, 3, 5, 6, 7, 8};
    const FaceMesh a = LaplacianSmooth(g, 1, 1.0, boundary);
    d8test::Check(NearPt(a.vertices[4], 1, 1, 0, t), "3 x 3 grid, boundary fixed, lambda 1: the raised centre drops to 0 in one step and stays at (1,1)");
    const FaceMesh b = LaplacianSmooth(g, 3, 0.25, boundary);
    d8test::Check(Near(b.vertices[4].z, 2.0 * 0.75 * 0.75 * 0.75, t) && Near(b.vertices[4].x, 1, t), "3 x 3 grid, lambda 1/4, 3 steps: z = 2 (3/4)^3 = 0.84375");
    bool still = true;
    for (const int v : boundary) still = still && NearPt(b.vertices[v], g.vertices[v].x, g.vertices[v].y, 0, 0.0);
    d8test::Check(still, "3 x 3 grid: the fixed boundary vertices did not move at all");
  }
  {
    FaceMesh g = Grid(3, 3);
    for (const int v : {5, 6, 9, 10}) g.vertices[v].z = 8.0;
    std::vector<int> boundary;
    for (int v = 0; v < 16; ++v) {
      if (v != 5 && v != 6 && v != 9 && v != 10) boundary.push_back(v);
    }
    const FaceMesh a = LaplacianSmooth(g, 3, 1.0, boundary);
    d8test::Check(Near(a.vertices[5].z, 1.0, t) && Near(a.vertices[10].z, 1.0, t) && Near(a.vertices[6].z, 1.0, t) && Near(a.vertices[9].z, 1.0, t), "4 x 4 grid, lambda 1, 3 steps: the inner vertices follow h (1 - lambda/2)^k = 8 / 8 = 1");
    const FaceMesh b = LaplacianSmooth(g, 2, 0.5, boundary);
    d8test::Check(Near(b.vertices[5].z, 8.0 * 0.75 * 0.75, t), "4 x 4 grid, lambda 1/2, 2 steps: 8 x (3/4)^2 = 4.5");
  }
  {
    const int n = 8;
    for (int m = 1; m <= 4; ++m) {
      FaceMesh oct;
      std::vector<int> face;
      for (int i = 0; i < n; ++i) {
        oct.vertices.push_back(Point3d(std::cos(2 * kPi * i / n), std::sin(2 * kPi * i / n), std::cos(2 * kPi * m * i / n)));
        face.push_back(i);
      }
      oct.faces = {face};
      const double lambda = (m == 4) ? 1.0 : 0.5;
      const int steps = (m == 4) ? 3 : 4;
      const FaceMesh s = LaplacianSmooth(oct, steps, lambda, {});
      const double fz = std::pow((1 - lambda) + lambda * std::cos(2 * kPi * m / n), steps);
      const double fr = std::pow((1 - lambda) + lambda * std::cos(2 * kPi / n), steps);
      bool ok = true;
      for (int i = 0; i < n; ++i) {
        ok = ok && Near(s.vertices[i].z, fz * std::cos(2 * kPi * m * i / n), 1e-12) && Near(s.vertices[i].x, fr * std::cos(2 * kPi * i / n), 1e-12) &&
             Near(s.vertices[i].y, fr * std::sin(2 * kPi * i / n), 1e-12);
      }
      d8test::Check(ok, Msg("regular octagon: a z mode with m waves is damped by ((1 - lambda) + lambda cos(2 pi m / 8))^steps, m", m).c_str());
    }
  }
  {
    FaceMesh sq = Grid(1, 1);
    sq.vertices.push_back(Point3d(5, 5, 5));  // not used by any face: no neighbour, stays
    const FaceMesh a = LaplacianSmooth(sq, 2, 1.0, {});
    d8test::Check(NearPt(a.vertices[4], 5, 5, 5, 0.0), "a vertex without an edge neighbour stays");
    d8test::Check(LaplacianSmooth(sq, 0, 1.0, {}).vertices[0].x == 0 && NearPt(LaplacianSmooth(sq, 3, 0.0, {}).vertices[1], 1, 0, 0, 0.0), "zero iterations or lambda 0 change nothing");
    d8test::Check(NearPt(LaplacianSmooth(sq, 3, 1.0, {0, 1, 2, 3}).vertices[3], 1, 1, 0, 0.0), "every vertex fixed: nothing moves");
    d8test::Check(Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, -1, 0.5, {}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, -0.1, {}); }) &&
                      Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 1.1, {}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, std::nan(""), {}); }),
                  "a negative iteration count and a lambda outside [0, 1] (or NaN) are refused");
    d8test::Check(Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.5, {9}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.5, {-1}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.5, {5}); }) &&
                      !Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.5, {4}); }),
                  "a fixed vertex id out of range is refused (the mesh has 5 vertices: 5, 9 and -1 are refused, 4 is fine)");
    FaceMesh bad = sq;
    bad.faces = {{0, 1, 5}};
    FaceMesh two = sq;
    two.faces = {{0, 1}};
    d8test::Check(Throws<std::invalid_argument>([&] { LaplacianSmooth(bad, 1, 0.5, {}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(two, 1, 0.5, {}); }) &&
                      RefusesBrokenFaces(sq, [](const FaceMesh& m) { LaplacianSmooth(m, 1, 0.5, {}); }),
                  "a face with a corner index out of range (also equal to the vertex count or -1), with two corners or with a repeated corner is refused");
    d8test::Check(!Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 1.0, {}); }) && !Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.0, {}); }), "lambda 0 and 1 themselves are accepted");
  }
}

// D8-GH-WEAVER-6905 (picture frame): the inner polygon lies `width` inside every outer edge. Unit square, width 1/10: inner (1/10,1/10)-(9/10,9/10), area 0.64, four
// trapezoids of area (1 + 0.8)/2 x 0.1 = 0.09 (sum 0.36). Rectangle 2 x 1, width 1/4: inner (1/4,1/4)-(7/4,3/4). Right triangle (0,0),(4,0),(0,3) (sides 3, 4, 5, inradius
// (3 + 4 - 5)/2 = 1, incentre (1,1)): width d gives the triangle similar about the incentre with ratio (1 - d)/1; d = 1/4 -> (1/4,1/4),(13/4,1/4),(1/4,5/2). Regular hexagon of
// circumradius 1 (apothem sqrt3/2): the inner corners stay on the corner rays at radius (sqrt3/2 - d) / (sqrt3/2) = 1 - 2d/sqrt3. The face is gone when the width reaches half the
// short side of the rectangle or the inradius of the triangle.
D8_EXTRA_TEST(Sq24MeshPictureFrameBorderWidthEqualsTheRequestedDistance) {
  const double t = 1e-12;
  {
    const FaceMesh sq = Grid(1, 1);
    const FaceMesh f = PictureFrame(sq, {0.1}, true);
    d8test::Check(f.vertices.size() == 8 && f.faces.size() == 5, "unit square with an inner face: 4 + 4 vertices, 4 border quads and the inner square");
    d8test::Check(NearPt(f.vertices[4], 0.1, 0.1, 0, t) && NearPt(f.vertices[5], 0.9, 0.1, 0, t) && NearPt(f.vertices[6], 0.9, 0.9, 0, t) && NearPt(f.vertices[7], 0.1, 0.9, 0, t),
                  "unit square, width 0.1: the inner corners are (0.1,0.1), (0.9,0.1), (0.9,0.9), (0.1,0.9) after the outer ones");
    bool quads = true;
    for (int i = 0; i < 4; ++i) quads = quads && f.faces[i].size() == 4 && Near(Shoelace(f, f.faces[i]), 0.09, t) && f.faces[i][0] == sq.faces[0][i] && f.faces[i][1] == sq.faces[0][(i + 1) % 4] && f.faces[i][2] == 4 + (i + 1) % 4 && f.faces[i][3] == 4 + i;
    d8test::Check(quads, "unit square: border quads (outer i, outer i + 1, inner i + 1, inner i), counter-clockwise, area 0.09 each");
    d8test::Check(f.faces[4].size() == 4 && Near(Shoelace(f, f.faces[4]), 0.64, t) && Near(ShoelaceTotal(f), 1.0, t), "unit square: the inner face has area 0.64 and the parts add up to 1");
    const FaceMesh o = PictureFrame(sq, {0.1}, false);
    d8test::Check(o.faces.size() == 4 && Near(ShoelaceTotal(o), 0.36, t), "without the inner face only the ring remains (area 0.36)");
  }
  {
    FaceMesh r = Grid(2, 1);
    r.vertices.clear();
    r.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 1, 0), Point3d(0, 1, 0)};
    r.faces = {{0, 1, 2, 3}};
    const FaceMesh f = PictureFrame(r, {0.25}, true);
    d8test::Check(NearPt(f.vertices[4], 0.25, 0.25, 0, t) && NearPt(f.vertices[6], 1.75, 0.75, 0, t), "rectangle 2 x 1, width 1/4: inner corners (1/4,1/4) and (7/4,3/4)");
    FaceMesh tri;
    tri.vertices = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 3, 0)};
    tri.faces = {{0, 1, 2}};
    const FaceMesh g = PictureFrame(tri, {0.25}, true);
    d8test::Check(NearPt(g.vertices[3], 0.25, 0.25, 0, t) && NearPt(g.vertices[4], 3.25, 0.25, 0, t) && NearPt(g.vertices[5], 0.25, 2.5, 0, t), "3-4-5 triangle, width 1/4: inner corners (1/4,1/4), (13/4,1/4), (1/4,5/2)");
    bool dist = true;
    for (int i = 0; i < 3; ++i) {
      for (int e = 0; e < 3; ++e) {
        const double d = LineDistance(g.vertices[3 + i], tri.vertices[e], tri.vertices[(e + 1) % 3]);
        // the inner corner i lies on the offset line of the two edges that meet at corner i: edge i - 1 and edge i
        if (e == i || e == (i + 2) % 3) dist = dist && Near(d, 0.25, t);
      }
    }
    d8test::Check(dist, "3-4-5 triangle: every inner corner is exactly 1/4 from the two outer edges that meet there");
    d8test::Check(Near(Shoelace(g, g.faces[3]), 6.0 * 0.75 * 0.75, t), "3-4-5 triangle: the inner triangle is similar with ratio 3/4 (area 6 x 9/16)");
    d8test::Check(!Throws<std::invalid_argument>([&] { PictureFrame(tri, {0.99}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(tri, {1.0}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(tri, {1.5}, true); }),
                  "3-4-5 triangle: a width below the inradius 1 is accepted, the inradius itself and larger are refused");
    FaceMesh hex;
    for (int i = 0; i < 6; ++i) hex.vertices.push_back(Point3d(std::cos(i * kPi / 3), std::sin(i * kPi / 3), 0));
    hex.faces = {{0, 1, 2, 3, 4, 5}};
    const FaceMesh h = PictureFrame(hex, {0.1}, true);
    const double rin = 1 - 0.2 / std::sqrt(3.0);
    bool ok = h.vertices.size() == 12 && h.faces.size() == 7;
    for (int i = 0; i < 6; ++i) ok = ok && NearPt(h.vertices[6 + i], rin * std::cos(i * kPi / 3), rin * std::sin(i * kPi / 3), 0, t);
    d8test::Check(ok, "regular hexagon (circumradius 1), width 0.1: the inner corners are on the corner rays at radius 1 - 0.2 / sqrt 3");
    FaceMesh sq = Grid(1, 1);
    d8test::Check(!Throws<std::invalid_argument>([&] { PictureFrame(sq, {0.49}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(sq, {0.5}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(sq, {0.6}, true); }),
                  "unit square: width 0.49 is accepted, 0.5 (the inner square vanishes) and 0.6 (it would turn over) are refused");
  }
  {
    // 10 x 10 mesh with one width per face: inner square side 1 - 2 w.
    const FaceMesh g = Grid(10, 10);
    std::vector<double> w;
    for (int f = 0; f < 100; ++f) w.push_back(0.01 * (1 + f % 7));
    const FaceMesh s = PictureFrame(g, w, true);
    d8test::Check(s.faces.size() == 500 && s.vertices.size() == 121 + 400, "10 x 10 mesh: 100 x (4 + 1) faces, 121 + 400 vertices; the outer vertices stay shared");
    bool areas = true;
    double total = 0;
    for (int f = 0; f < 100; ++f) {
      const double side = 1 - 2 * w[f];
      areas = areas && Near(Shoelace(s, s.faces[5 * f + 4]), side * side, 1e-12);
      const int cx = f % 10, cy = f / 10;
      areas = areas && NearPt(s.vertices[121 + 4 * f], cx + w[f], cy + w[f], 0, 1e-12);
      total += Shoelace(s, s.faces[5 * f + 4]);
      for (int q = 0; q < 4; ++q) areas = areas && Shoelace(s, s.faces[5 * f + q]) > 0;
    }
    d8test::Check(areas, "10 x 10 mesh: the inner square of each cell is 1 - 2 w wide with its own w and every border quad is counter-clockwise");
    d8test::Check(Near(ShoelaceTotal(s), 100.0, 1e-9) && total < 100.0, "10 x 10 mesh: the ring and inner faces together cover the area 100 exactly once");
    d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(g, {0.1, 0.2, 0.3}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(g, {}, true); }), "a widths list of the wrong length (or empty) is refused");
    d8test::Check(PictureFrame(g, {0.2}, false).faces.size() == 400, "a single width applies to every face");
  }
  {
    // Tilted rectangle in the plane z = x: corners (0,0,0), (2,0,2), (2,3,2), (0,3,0); edge directions u = (1,0,1)/sqrt 2 (length 2 sqrt 2) and v = (0,1,0) (length 3). Width w = 1/10:
    // the inner corners are the outer ones moved by w along both edges that meet there: corner 0 + w u + w v, corner 1 - w u + w v, corner 2 - w u - w v, corner 3 + w u - w v;
    // the inner rectangle is (2 sqrt 2 - 2w) by (3 - 2w).
    FaceMesh r;
    r.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 2), Point3d(2, 3, 2), Point3d(0, 3, 0)};
    r.faces = {{0, 1, 2, 3}};
    const double w = 0.1, h = 0.1 / std::sqrt(2.0);
    const FaceMesh f = PictureFrame(r, {w}, true);
    d8test::Check(NearPt(f.vertices[4], h, w, h, t) && NearPt(f.vertices[5], 2 - h, w, 2 - h, t) && NearPt(f.vertices[6], 2 - h, 3 - w, 2 - h, t) && NearPt(f.vertices[7], h, 3 - w, h, t),
                  "tilted rectangle (plane z = x), width 1/10: the inner corners are the outer ones moved by 1/10 along both meeting edges, in the plane");
    d8test::Check(Near(SpaceArea(FaceMesh{f.vertices, {f.faces[4]}}), (2 * std::sqrt(2.0) - 2 * w) * (3 - 2 * w), t) && Near(SpaceArea(f), 6 * std::sqrt(2.0), 1e-12), "tilted rectangle: the inner face has area (2 sqrt 2 - 0.2)(2.8) and the ring and inner face add up to 6 sqrt 2");
    // The same in the plane z = y (normal with a y component): corners (0,0,0), (3,0,0), (3,2,2), (0,2,2); edge directions (1,0,0) (length 3) and (0,1,1)/sqrt 2 (length 2 sqrt 2).
    FaceMesh r2;
    r2.vertices = {Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(3, 2, 2), Point3d(0, 2, 2)};
    r2.faces = {{0, 1, 2, 3}};
    const FaceMesh f2 = PictureFrame(r2, {w}, true);
    d8test::Check(NearPt(f2.vertices[4], w, h, h, t) && NearPt(f2.vertices[5], 3 - w, h, h, t) && NearPt(f2.vertices[6], 3 - w, 2 - h, 2 - h, t) && NearPt(f2.vertices[7], w, 2 - h, 2 - h, t) &&
                      Near(SpaceArea(FaceMesh{f2.vertices, {f2.faces[4]}}), (3 - 2 * w) * (2 * std::sqrt(2.0) - 2 * w), t),
                  "tilted rectangle in the plane z = y, width 1/10: the inner corners are the outer ones moved by 1/10 along both meeting edges, inner area (2.8)(2 sqrt 2 - 0.2)");
    FaceMesh bad = Grid(1, 1);
    bad.faces = {{0, 1, 4}};
    FaceMesh two = Grid(1, 1);
    two.faces = {{0, 1}};
    d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(bad, {0.1}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1}, true); }) &&
                      RefusesBrokenFaces(Grid(1, 1), [](const FaceMesh& m) { PictureFrame(m, {0.1}, true); }),
                  "a face with a corner index out of range (also equal to the vertex count or -1), with two corners or with a repeated corner is refused");
  }
  {
    const FaceMesh sq = Grid(1, 1);
    d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(sq, {0.0}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(sq, {-0.1}, true); }) &&
                      Throws<std::invalid_argument>([&] { PictureFrame(sq, {std::nan("")}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(sq, {INFINITY}, true); }),
                  "a width of zero, a negative width, NaN and infinity are refused");
    FaceMesh flat;
    flat.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0)};
    flat.faces = {{0, 1, 2}};
    d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(flat, {0.1}, true); }), "a face without area is refused");
  }
}

// D8-GH-WEAVER-6906: window openings. The opening is the face scaled about the mean of its corners, so its area is scale^2 x the face area. 3 x 2 rectangle, scale 1/2:
// opening (3/4,1/2)-(9/4,3/2), area 3/2 (ring 9/2). Triangle (0,0),(6,0),(0,3) (centroid (2,1)): scale 1/2 gives (1,1/2),(4,1/2),(1,2), area 9/4. A 4 x 4 mesh with one
// scale per cell: opening area s^2. Tilted quad (0,0,0),(2,0,2),(2,3,2),(0,3,0) in the plane z = x of area 3 x 2 sqrt2 = 6 sqrt2: scale 1/2 gives area 3 sqrt2 / 2 in the same plane.
D8_EXTRA_TEST(Sq24MeshWindowOpeningAreaIsTheScaleSquaredTimesTheFace) {
  const double t = 1e-12;
  {
    FaceMesh r;
    r.vertices = {Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(3, 2, 0), Point3d(0, 2, 0)};
    r.faces = {{0, 1, 2, 3}};
    const FaceMesh w = WindowFaces(r, {0.5}, true);
    d8test::Check(w.vertices.size() == 8 && w.faces.size() == 5, "3 x 2 rectangle with the opening kept as a face: 8 vertices, 4 ring quads and the opening");
    d8test::Check(NearPt(w.vertices[4], 0.75, 0.5, 0, t) && NearPt(w.vertices[6], 2.25, 1.5, 0, t), "3 x 2 rectangle, scale 1/2: opening corners (3/4,1/2) and (9/4,3/2)");
    d8test::Check(Near(Shoelace(w, w.faces[4]), 1.5, t) && Near(ShoelaceTotal(w), 6.0, t), "3 x 2 rectangle: the opening has area 3/2, the faces add up to 6");
    const FaceMesh o = WindowFaces(r, {0.5}, false);
    d8test::Check(o.faces.size() == 4 && Near(ShoelaceTotal(o), 4.5, t), "without the opening face the ring has area 9/2");
    bool ring = true;
    for (int i = 0; i < 4; ++i) ring = ring && o.faces[i] == std::vector<int>({i, (i + 1) % 4, 4 + (i + 1) % 4, 4 + i}) && Shoelace(o, o.faces[i]) > 0;
    d8test::Check(ring, "the ring quads are (outer i, outer i + 1, opening i + 1, opening i)");
  }
  {
    FaceMesh tri;
    tri.vertices = {Point3d(0, 0, 0), Point3d(6, 0, 0), Point3d(0, 3, 0)};
    tri.faces = {{0, 1, 2}};
    const FaceMesh w = WindowFaces(tri, {0.5}, true);
    d8test::Check(NearPt(w.vertices[3], 1, 0.5, 0, t) && NearPt(w.vertices[4], 4, 0.5, 0, t) && NearPt(w.vertices[5], 1, 2, 0, t) && Near(Shoelace(w, w.faces[3]), 2.25, t),
                  "triangle (0,0),(6,0),(0,3), scale 1/2: opening (1,1/2),(4,1/2),(1,2) about the centroid (2,1), area 9/4");
  }
  {
    const FaceMesh g = Grid(4, 4);
    std::vector<double> s;
    for (int f = 0; f < 16; ++f) s.push_back(0.1 + 0.05 * f);
    const FaceMesh w = WindowFaces(g, s, true);
    bool ok = w.faces.size() == 80 && w.vertices.size() == 25 + 64;
    double sum = 0;
    for (int f = 0; f < 16; ++f) {
      ok = ok && Near(Shoelace(w, w.faces[5 * f + 4]), s[f] * s[f], 1e-12);
      sum += s[f] * s[f];
    }
    d8test::Check(ok, "4 x 4 mesh with one scale per cell: every opening has area s^2");
    d8test::Check(Near(ShoelaceTotal(w), 16.0, 1e-9) && sum < 16.0, "4 x 4 mesh: ring and openings together keep the area 16");
    d8test::Check(WindowFaces(g, {0.5}, false).faces.size() == 64, "a single scale applies to every face");
  }
  {
    FaceMesh q;
    q.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 2), Point3d(2, 3, 2), Point3d(0, 3, 0)};
    q.faces = {{0, 1, 2, 3}};
    const FaceMesh w = WindowFaces(q, {0.5}, true);
    // opening corners: centre (1, 1.5, 1) plus half of each offset
    d8test::Check(NearPt(w.vertices[4], 0.5, 0.75, 0.5, t) && NearPt(w.vertices[6], 1.5, 2.25, 1.5, t), "tilted quad: the opening corners stay in the plane z = x");
    d8test::Check(Near(SpaceArea(FaceMesh{w.vertices, {w.faces[4]}}), 3.0 * std::sqrt(2.0) / 2, 1e-12) && Near(SpaceArea(w), 6 * std::sqrt(2.0), 1e-12), "tilted quad: opening area 3 sqrt2 / 2 of the face area 6 sqrt2");
  }
  {
    const FaceMesh sq = Grid(1, 1);
    d8test::Check(Throws<std::invalid_argument>([&] { WindowFaces(sq, {0.0}, true); }) && Throws<std::invalid_argument>([&] { WindowFaces(sq, {1.0}, true); }) &&
                      Throws<std::invalid_argument>([&] { WindowFaces(sq, {1.5}, true); }) && Throws<std::invalid_argument>([&] { WindowFaces(sq, {std::nan("")}, true); }) &&
                      Throws<std::invalid_argument>([&] { WindowFaces(sq, {-0.5}, true); }),
                  "a scale of 0, 1, above 1, below 0 or NaN is refused");
    FaceMesh bad = sq;
    bad.faces = {{0, 1, 4}};
    FaceMesh two = sq;
    two.faces = {{0, 1}};
    d8test::Check(Throws<std::invalid_argument>([&] { WindowFaces(bad, {0.5}, true); }) && Throws<std::invalid_argument>([&] { WindowFaces(two, {0.5}, true); }) &&
                      RefusesBrokenFaces(sq, [](const FaceMesh& m) { WindowFaces(m, {0.5}, true); }),
                  "a face with a corner index out of range (also equal to the vertex count or -1), with two corners or with a repeated corner is refused");
    d8test::Check(!Throws<std::invalid_argument>([&] { WindowFaces(sq, {0.999}, true); }) && !Throws<std::invalid_argument>([&] { WindowFaces(sq, {0.001}, true); }), "scales just inside (0, 1) are accepted");
    d8test::Check(Throws<std::invalid_argument>([&] { WindowFaces(Grid(2, 2), {0.5, 0.5}, true); }) && Throws<std::invalid_argument>([&] { WindowFaces(sq, {}, true); }), "a scales list of the wrong length is refused");
  }
}

}  // namespace
