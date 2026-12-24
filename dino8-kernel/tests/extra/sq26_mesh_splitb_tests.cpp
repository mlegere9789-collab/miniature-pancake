// SQ26 mesh squad: the parts of the Weaverbird-style mesh rows that the SQ24 tests left open (D8-GH-SPLITB-1701, 1703, 1705 and the hexagonal / no-overlap part of
// 1702). The operations are LaplacianSmooth, LoopSubdivide, PictureFrame and WindowFaces of dino8/kernel/mesh_sq24.h. Expected values come from separate reference
// code in the test (a Jacobi smoother, a Loop step with its own edge table) and from closed forms (similar polygons, apothems, Euler counts).
#include <cstdlib>
#include <cstdint>
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "sq26_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace sq24;
using sq26::kPi;
using sq26::Lcg;
using dino8::kernel::FaceMesh;
using dino8::kernel::LaplacianSmooth;
using dino8::kernel::LoopSubdivide;
using dino8::kernel::PictureFrame;
using dino8::kernel::WindowFaces;

// Mean over the vertices of |r - mean r|, r the distance from the origin: how far the radii spread around their own mean.
double RadiusSpread(const FaceMesh& m, double* mean_radius) {
  std::vector<double> r;
  double sum = 0;
  for (const Point3d& p : m.vertices) {
    r.push_back(std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z));
    sum += r.back();
  }
  const double mean = sum / static_cast<double>(r.size());
  double dev = 0;
  for (const double x : r) dev += std::fabs(x - mean);
  if (mean_radius != nullptr) *mean_radius = mean;
  return dev / static_cast<double>(r.size());
}

// Reference umbrella smoothing: one Jacobi step, every free vertex goes lambda of the way to the mean of its distinct edge neighbours (taken from the old positions).
FaceMesh RefJacobi(const FaceMesh& in, double lambda) {
  const std::vector<std::set<int>> nb = Neighbours(in);
  FaceMesh out = in;
  for (size_t v = 0; v < in.vertices.size(); ++v) {
    if (nb[v].empty()) continue;
    double mx = 0, my = 0, mz = 0;
    for (const int w : nb[v]) {
      mx += in.vertices[w].x;
      my += in.vertices[w].y;
      mz += in.vertices[w].z;
    }
    const double k = static_cast<double>(nb[v].size());
    const Point3d& p = in.vertices[v];
    out.vertices[v] = Point3d(p.x + lambda * (mx / k - p.x), p.y + lambda * (my / k - p.y), p.z + lambda * (mz / k - p.z));
  }
  return out;
}

bool SamePositions(const FaceMesh& a, const FaceMesh& b, double tol) {
  if (a.vertices.size() != b.vertices.size()) return false;
  for (size_t i = 0; i < a.vertices.size(); ++i) {
    if (!NearPt(a.vertices[i], b.vertices[i].x, b.vertices[i].y, b.vertices[i].z, tol)) return false;
  }
  return true;
}

// Every vertex moved by a random vector of length at most `amount` (uniform in the ball, by rejection).
FaceMesh Jitter(const FaceMesh& in, double amount, Lcg* rng) {
  FaceMesh out = in;
  for (Point3d& p : out.vertices) {
    double x, y, z;
    do {
      x = rng->signed_unit();
      y = rng->signed_unit();
      z = rng->signed_unit();
    } while (x * x + y * y + z * z > 1.0);
    p = Point3d(p.x + amount * x, p.y + amount * y, p.z + amount * z);
  }
  return out;
}

FaceMesh Shifted(const FaceMesh& in, double dx, double dy, double dz) {
  FaceMesh out = in;
  for (Point3d& v : out.vertices) v = Point3d(v.x + dx, v.y + dy, v.z + dz);
  return out;
}

// Rotation by 0.7 rad about the axis (1,2,3)/sqrt14 (or its transpose, the way back): a plane whose normal has all three components.
FaceMesh RotateTilted(const FaceMesh& in, bool back) {
  const double ka = 1.0 / std::sqrt(14.0), kb = 2.0 / std::sqrt(14.0), kc = 3.0 / std::sqrt(14.0), cs = std::cos(0.7), sn = std::sin(0.7);
  const double rot[3][3] = {{cs + ka * ka * (1 - cs), ka * kb * (1 - cs) - kc * sn, ka * kc * (1 - cs) + kb * sn},
                            {kb * ka * (1 - cs) + kc * sn, cs + kb * kb * (1 - cs), kb * kc * (1 - cs) - ka * sn},
                            {kc * ka * (1 - cs) - kb * sn, kc * kb * (1 - cs) + ka * sn, cs + kc * kc * (1 - cs)}};
  FaceMesh out = in;
  for (Point3d& v : out.vertices) {
    const double x = v.x, y = v.y, z = v.z;
    if (!back) v = Point3d(rot[0][0] * x + rot[0][1] * y + rot[0][2] * z, rot[1][0] * x + rot[1][1] * y + rot[1][2] * z, rot[2][0] * x + rot[2][1] * y + rot[2][2] * z);
    else v = Point3d(rot[0][0] * x + rot[1][0] * y + rot[2][0] * z, rot[0][1] * x + rot[1][1] * y + rot[2][1] * z, rot[0][2] * x + rot[1][2] * y + rot[2][2] * z);
  }
  return out;
}

// D8-GH-SPLITB-1701: relaxing a noisy sphere.
// Mesh: unit icosphere of level 3 (642 vertices, 1280 triangles), every vertex then moved by a random vector of length at most 5 percent of the radius (0.05).
// Smoothing: umbrella Laplacian with lambda 1/4, 10 iterations. The oracle is a separate Jacobi reference in this file (each vertex goes lambda of the way to the mean of
// its distinct edge neighbours, all from the old positions): after k = 1..10 iterations LaplacianSmooth must equal the reference iterate within 1e-12, and the mean
// radius deviation D_k = mean |r_i - mean r| must be strictly smaller than D_{k-1} for every k (six noise seeds). The noise starts at D_0 of about 0.0185 (a uniform
// ball vector of length <= 0.05 has mean radial part 0.05 / 4 spread around zero), so a smoother that did not move the vertices, moved them the wrong way (lambda negated),
// or moved only part of them would not satisfy both. Negative controls: lambda 0 leaves D unchanged exactly; with every vertex fixed the mesh is unchanged; and a
// smoothing with lambda 1 (the other end of the allowed range) does NOT satisfy "decreases at every iteration" on the same mesh (the checker would notice if the test
// were vacuous).
D8_EXTRA_TEST(Sq26MeshRelaxingANoisySphereShrinksTheRadiusSpreadEveryIteration) {
  const FaceMesh clean = sq26::Icosphere(3);
  d8test::Check(clean.vertices.size() == 642 && clean.faces.size() == 1280, "icosphere level 3 has 10 x 4^3 + 2 = 642 vertices and 20 x 4^3 = 1280 triangles");
  double clean_spread = RadiusSpread(clean, nullptr);
  d8test::Check(clean_spread < 1e-15, "the clean icosphere has all its radii equal to 1");
  bool all_seeds = true, all_equal = true, noisy = true, jitter_bounded = true;
  double final_ratio_max = 0;
  for (std::uint64_t seed = 1; seed <= 6; ++seed) {
    Lcg rng(seed * 7919);
    const FaceMesh noise = Jitter(clean, 0.05, &rng);
    for (size_t i = 0; i < clean.vertices.size(); ++i) {
      const double dx = noise.vertices[i].x - clean.vertices[i].x, dy = noise.vertices[i].y - clean.vertices[i].y, dz = noise.vertices[i].z - clean.vertices[i].z;
      jitter_bounded = jitter_bounded && std::sqrt(dx * dx + dy * dy + dz * dz) <= 0.05 + 1e-15;
    }
    double d_prev = RadiusSpread(noise, nullptr);
    noisy = noisy && d_prev > 0.012 && d_prev < 0.026;
    const double d0 = d_prev;
    FaceMesh ref = noise;
    for (int k = 1; k <= 10; ++k) {
      ref = RefJacobi(ref, 0.25);
      const FaceMesh got = LaplacianSmooth(noise, k, 0.25, {});
      all_equal = all_equal && SamePositions(got, ref, 1e-12) && got.faces == noise.faces;
      const double d = RadiusSpread(got, nullptr);
      all_seeds = all_seeds && d < d_prev;
      d_prev = d;
    }
    final_ratio_max = std::max(final_ratio_max, d_prev / d0);
  }
  d8test::Check(jitter_bounded, "every jittered vertex moved by at most 5 percent of the radius");
  d8test::Check(noisy, "the noisy spheres start with a radius spread between 0.012 and 0.026 (so there is noise to remove)");
  d8test::Check(all_equal, "after 1..10 iterations (six noise seeds) LaplacianSmooth equals the separate Jacobi reference within 1e-12 and keeps the faces");
  d8test::Check(all_seeds, "the mean radius deviation decreases at every one of the 10 iterations, for all six noise seeds");
  d8test::Check(final_ratio_max < 0.3, "after 10 iterations the spread has fallen below 30 percent of the noise level");
  {
    Lcg rng(3 * 7919);
    const FaceMesh noise = Jitter(clean, 0.05, &rng);
    const FaceMesh zero = LaplacianSmooth(noise, 10, 0.0, {});
    d8test::Check(RadiusSpread(zero, nullptr) == RadiusSpread(noise, nullptr) && SamePositions(zero, noise, 0.0), "negative control: lambda 0 leaves the noisy sphere (and its spread) exactly as it was");
    std::vector<int> every;
    for (size_t i = 0; i < noise.vertices.size(); ++i) every.push_back(static_cast<int>(i));
    d8test::Check(SamePositions(LaplacianSmooth(noise, 10, 0.25, every), noise, 0.0), "negative control: with every vertex fixed nothing moves");
    // lambda 1: the spread falls at first but turns round (the umbrella operator with lambda 1 over-corrects the highest modes), so the property is lambda-specific.
    bool monotone = true;
    double prev = RadiusSpread(noise, nullptr);
    for (int k = 1; k <= 10; ++k) {
      const double d = RadiusSpread(LaplacianSmooth(noise, k, 1.0, {}), nullptr);
      monotone = monotone && d < prev;
      prev = d;
    }
    d8test::Check(!monotone, "negative control: with lambda 1 the spread does not fall at every iteration on the same mesh (the property is specific to the gentle step)");
    d8test::Check(Near(RadiusSpread(LaplacianSmooth(noise, 10, 0.25, {}), nullptr), RadiusSpread(RefJacobi(RefJacobi(LaplacianSmooth(noise, 8, 0.25, {}), 0.25), 0.25), nullptr), 1e-12),
                  "ten iterations equal eight iterations followed by two single steps (the iterations compose)");
  }
  {
    // what the smoother accepts and refuses, on the unit square (vertices 0..3 at (0,0), (1,0), (1,1), (0,1))
    const FaceMesh sq = Grid(1, 1);
    d8test::Check(Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, -1, 0.5, {}); }) && SamePositions(LaplacianSmooth(sq, 0, 0.5, {}), sq, 0.0) && SamePositions(LaplacianSmooth(sq, 1, 0.5, {}), RefJacobi(sq, 0.5), 1e-15),
                  "a negative iteration count is refused, zero iterations return the mesh as it was, one iteration is one Jacobi step");
    d8test::Check(Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, -0.01, {}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 1.01, {}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, std::nan(""), {}); }) &&
                      !Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.0, {}); }) && !Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 1.0, {}); }),
                  "lambda -0.01, 1.01 and NaN are refused; 0 and 1 are accepted");
    d8test::Check(Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.5, {-1}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.5, {4}); }) && Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.5, {0, 7}); }) &&
                      !Throws<std::invalid_argument>([&] { LaplacianSmooth(sq, 1, 0.5, {0, 3}); }),
                  "fixed ids -1, 4 (one past the last) and 7 are refused; ids 0 and 3 are accepted");
    d8test::Check(RefusesBrokenFaces(sq, [](const FaceMesh& m) { LaplacianSmooth(m, 1, 0.5, {}); }), "a face with two corners, with a corner id equal to the vertex count or -1, or with a repeated corner is refused");
    // corner 0 fixed, lambda 1: the other three corners all go to (1/2, 1/2) (the free vertices after a fixed first one still move)
    const FaceMesh pinned = LaplacianSmooth(sq, 1, 1.0, {0});
    d8test::Check(NearPt(pinned.vertices[0], 0, 0, 0, 0.0) && NearPt(pinned.vertices[1], 0.5, 0.5, 0, 1e-15) && NearPt(pinned.vertices[2], 0.5, 0.5, 0, 1e-15) && NearPt(pinned.vertices[3], 0.5, 0.5, 0, 1e-15), "corner 0 fixed, lambda 1: the three others move to (1/2, 1/2)");
    // a vertex that no face uses (id 1) is never moved and does not stop the ones after it
    FaceMesh iso;
    iso.vertices = {Point3d(0, 0, 0), Point3d(5, 5, 5), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
    iso.faces = {{0, 2, 3, 4}};
    const FaceMesh moved = LaplacianSmooth(iso, 1, 1.0, {});
    d8test::Check(NearPt(moved.vertices[1], 5, 5, 5, 0.0) && NearPt(moved.vertices[0], 0.5, 0.5, 0, 1e-15) && NearPt(moved.vertices[2], 0.5, 0.5, 0, 1e-15) && NearPt(moved.vertices[4], 0.5, 0.5, 0, 1e-15),
                  "a vertex without edges stays where it is and the vertices after it still move");
  }
}

// D8-GH-SPLITB-1705: Loop subdivision of a 10 000-triangle mesh at levels 2 to 4.
// Mesh: the UV sphere with 100 meridians and 51 bands: 2 + 100 x 50 = 5002 vertices, 2 x 100 x 50 = 10 000 triangles, closed (Euler characteristic 2), the poles of valence
// 100 and every other vertex of valence 6. Counts per level follow from the Loop rules: V' = V + E, E' = 2 E + 3 F, F' = 4 F, so F_k = 10 000 x 4^k and the Euler
// characteristic stays 2; every edge vertex has valence 6 and the old vertices keep their valence. The positions are compared with a separate Loop reference (published
// masks, its own edge table): the vertices by id (old ids first, then edges in order of first use) within 1e-12 and the triangles as a set of oriented triples. Closed forms on
// top: the north pole after one level is at z = (1 - n beta) + n beta cos(pi / 50) with n = 100 and beta = (5/8 - (3/8 + 1/4 cos(2 pi / n))^2) / n, on the axis; every
// vertex stays inside the unit ball (a convex combination of points of the unit sphere) and the enclosed signed volume stays positive and below that of the cage (the limit surface
// of a convex cage lies inside it). Second mesh: a 50 x 100 grid of cells (10 000 triangles) in the plane z = x/4 - y/5 + 1: all vertices stay in that plane (the masks add up
// to 1), counts follow the open-surface recurrence (Euler characteristic 1), and the corner rule 3/4 P + 1/8 (p1 + p2) is applied once to each of the four corners.
D8_EXTRA_TEST(Sq26MeshLoopSubdivisionOfATenThousandTriangleMeshAtLevelsTwoToFour) {
  const FaceMesh sphere = sq26::UvSphere(100, 51);
  d8test::Check(sphere.vertices.size() == 5002 && sphere.faces.size() == 10000 && sq26::FastEdgeCount(sphere) == 15000, "UV sphere cage: 5002 vertices, 15000 edges, 10000 triangles");
  long long v = 5002, e = 15000, f = 10000;
  std::vector<FaceMesh> refs;
  refs.push_back(sphere);
  for (int k = 1; k <= 4; ++k) refs.push_back(sq26::RefLoopStep(refs.back()));
  // cage volume for the shrink check
  const double cage_volume = SignedVolume(sphere);
  double previous_volume = cage_volume;
  for (int level = 2; level <= 4; ++level) {
    // counts by the recurrence, level by level
    long long cv = 5002, ce = 15000, cf = 10000;
    for (int k = 0; k < level; ++k) {
      cv = cv + ce;
      ce = 2 * ce + 3 * cf;
      cf = 4 * cf;
    }
    v = cv;
    e = ce;
    f = cf;
    const FaceMesh got = LoopSubdivide(sphere, level);
    d8test::Check(static_cast<long long>(got.vertices.size()) == v && static_cast<long long>(got.faces.size()) == f, "level counts: V_k and F_k follow V' = V + E, F' = 4 F");
    d8test::Check(v - e + f == 2 && f == 10000LL * (1LL << (2 * level)), "Euler characteristic of the recurrence counts is 2 and F_k = 10000 x 4^k");
    d8test::Check(sq26::FastEdgeCount(got) == e, "the subdivided mesh has E_k = 2 E + 3 F edges (counted from its faces)");
    bool all_tris = true;
    for (const auto& tri : got.faces) all_tris = all_tris && tri.size() == 3;
    d8test::Check(all_tris, "every face of the result is a triangle");
    const FaceMesh& ref = refs[level];
    d8test::Check(SamePositions(got, ref, 1e-12), "all vertex positions equal the separate Loop reference within 1e-12 (same ids)");
    d8test::Check(sq26::TriangleSetHash(got) == sq26::TriangleSetHash(ref), "the triangles (oriented) are exactly those of the reference");
    // valence: every vertex that is not one of the two poles' descendants has valence 6; the two poles keep 100
    // every vertex of a closed triangle mesh is used by exactly as many triangles as it has neighbours
    const std::vector<int> nb = sq26::FaceIncidence(got);
    int v6 = 0, v5 = 0, v100 = 0, other = 0;
    for (const int s : nb) {
      if (s == 6) ++v6;
      else if (s == 5) ++v5;
      else if (s == 100) ++v100;
      else ++other;
    }
    // the cage's own valences: two poles of 100, the 200 vertices of the rings next to the poles have 5 (one pole neighbour instead of two band neighbours), all others 6;
    // Loop keeps the valence of an old vertex and gives every new edge vertex the valence 6
    d8test::Check(v100 == 2 && v5 == 200 && other == 0 && v6 == static_cast<int>(got.vertices.size()) - 202, "valences: poles keep 100, the 200 old vertices next to them keep 5, all others have valence 6");
    bool inside = true;
    for (const Point3d& p : got.vertices) inside = inside && p.x * p.x + p.y * p.y + p.z * p.z <= 1.0 + 1e-12;
    d8test::Check(inside, "all vertices lie inside the closed unit ball");
    const double vol = SignedVolume(got);
    d8test::Check(vol > 0 && vol < previous_volume, "the signed volume is positive (outward triangles) and smaller than at the level before");
    d8test::Check(vol > 0.98 * cage_volume, "the volume stays above 98 percent of the cage volume (a 3.6 degree cage shrinks by far less)");
    previous_volume = vol;
  }
  {
    const FaceMesh one = LoopSubdivide(sphere, 1);
    const double n = 100;
    const double cs = 3.0 / 8.0 + std::cos(2 * kPi / n) / 4.0;
    const double beta = (5.0 / 8.0 - cs * cs) / n;
    const double z_ring = std::cos(kPi / 51.0);
    d8test::Check(NearPt(one.vertices[0], 0, 0, (1 - n * beta) + n * beta * z_ring, 1e-14), "north pole after one level: on the axis at z = (1 - 100 beta) + 100 beta cos(pi / 51)");
    // negative control: the regular formula (valence 6 beta) would give another value
    const double beta6 = (5.0 / 8.0 - std::pow(3.0 / 8.0 + std::cos(2 * kPi / 6.0) / 4.0, 2)) / 6.0;
    d8test::Check(std::fabs(((1 - n * beta6) + n * beta6 * z_ring) - one.vertices[0].z) > 1e-3, "negative control: the valence-6 weight would put the pole elsewhere");
  }
  {
    // small inputs: what is accepted and refused, and a single triangle taken to the highest level (8)
    FaceMesh tri1;
    tri1.vertices = {Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(0, 3, 0)};
    tri1.faces = {{0, 1, 2}};
    // each corner of a lone triangle is on two naked edges, so its boundary follows the cubic B-spline rule P' = (p1 + 6 P + p2) / 8 with midpoints in between (3/4 P + 1/8 (p1 + p2));
    // level 1 puts the corner 0 at (3/8, 3/8). The boundary polygon of 3 x 2^k points is refined by that rule in this test (indices 0, 2^k, 2 x 2^k are the old corners), and the
    // limit of the corner is (p1 + 4 P + p2) / 6 = (1/2, 1/2).
    const FaceMesh one = LoopSubdivide(tri1, 1);
    d8test::Check(NearPt(one.vertices[0], 0.375, 0.375, 0, 1e-15) && NearPt(one.vertices[1], 2.25, 0.375, 0, 1e-15) && NearPt(one.vertices[2], 0.375, 2.25, 0, 1e-15) && one.vertices.size() == 6 && one.faces.size() == 4,
                  "a lone triangle, level 1: corners (3/8,3/8), (9/4,3/8), (3/8,9/4), three edge midpoints, four triangles");
    const FaceMesh fixed = LoopSubdivide(tri1, 1, true);
    d8test::Check(NearPt(fixed.vertices[0], 0, 0, 0, 0.0) && NearPt(fixed.vertices[1], 3, 0, 0, 0.0) && NearPt(fixed.vertices[2], 0, 3, 0, 0.0) && NearPt(fixed.vertices[3], 1.5, 0, 0, 1e-15), "with the naked edges fixed the corners stay and the edge point is the midpoint (3/2, 0)");
    const FaceMesh top = LoopSubdivide(tri1, 8);
    long long tv = 3, te = 3, tf = 1;
    for (int k = 0; k < 8; ++k) {
      tv += te;
      te = 2 * te + 3 * tf;
      tf *= 4;
    }
    std::vector<Point3d> boundary = tri1.vertices;
    for (int k = 0; k < 8; ++k) {
      std::vector<Point3d> next;
      const size_t nb = boundary.size();
      for (size_t i = 0; i < nb; ++i) {
        const Point3d& a = boundary[(i + nb - 1) % nb];
        const Point3d& b = boundary[i];
        const Point3d& c = boundary[(i + 1) % nb];
        next.push_back(Point3d((a.x + 6 * b.x + c.x) / 8, (a.y + 6 * b.y + c.y) / 8, (a.z + 6 * b.z + c.z) / 8));
        next.push_back(Point3d((b.x + c.x) / 2, (b.y + c.y) / 2, (b.z + c.z) / 2));
      }
      boundary = next;
    }
    d8test::Check(boundary.size() == 768 && static_cast<long long>(top.vertices.size()) == tv && static_cast<long long>(top.faces.size()) == tf && tf == 65536 &&
                      NearPt(top.vertices[0], boundary[0].x, boundary[0].y, 0, 1e-12) && NearPt(top.vertices[1], boundary[256].x, boundary[256].y, 0, 1e-12) && NearPt(top.vertices[2], boundary[512].x, boundary[512].y, 0, 1e-12),
                  "a lone triangle at level 8 (the highest): 65536 triangles and the three corners where the cubic B-spline refinement of the boundary polygon puts them");
    d8test::Check(Near(top.vertices[0].x, 0.5, 1e-3) && Near(top.vertices[0].y, 0.5, 1e-3) && !Near(top.vertices[0].x, 0.375, 1e-3), "the corner at level 8 is within 1e-3 of its limit (1/2, 1/2), not stuck at the level-1 value");
    d8test::Check(SamePositions(LoopSubdivide(tri1, 0), tri1, 0.0) && LoopSubdivide(tri1, 0).faces == tri1.faces, "level 0 returns the mesh as it was");
    d8test::Check(Throws<std::invalid_argument>([&] { LoopSubdivide(tri1, -1); }) && Throws<std::invalid_argument>([&] { LoopSubdivide(tri1, 9); }) && !Throws<std::invalid_argument>([&] { LoopSubdivide(tri1, 8); }), "levels -1 and 9 are refused, level 8 is accepted");
    d8test::Check(Throws<std::invalid_argument>([&] { LoopSubdivide(Grid(1, 1), 1); }), "a quad face is refused");
    d8test::Check(RefusesBrokenFaces(tri1, [](const FaceMesh& m) { LoopSubdivide(m, 1); }), "a face with two corners, a corner id equal to the vertex count or -1, or a repeated corner is refused");
    FaceMesh fan;
    fan.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, -1, 0), Point3d(0, 0, 1)};
    fan.faces = {{0, 1, 2}, {1, 0, 3}};
    d8test::Check(!Throws<std::invalid_argument>([&] { LoopSubdivide(fan, 1); }), "two triangles on the edge 0-1 are fine");
    fan.faces.push_back({0, 1, 4});
    d8test::Check(Throws<std::invalid_argument>([&] { LoopSubdivide(fan, 1); }), "an edge used by three triangles is refused");
  }
  {
    const FaceMesh grid = sq26::TriGrid(50, 100, 0.25, -0.2, 1.0);
    d8test::Check(grid.faces.size() == 10000 && grid.vertices.size() == 5151 && sq26::FastEdgeCount(grid) == 15150, "grid cage: 5151 vertices, 15150 edges, 10000 triangles (V - E + F = 1)");
    long long gv = 5151, ge = 15150, gf = 10000;
    std::vector<FaceMesh> grefs;
    grefs.push_back(grid);
    for (int k = 1; k <= 4; ++k) grefs.push_back(sq26::RefLoopStep(grefs.back()));
    for (int level = 2; level <= 4; ++level) {
      gv = 5151;
      ge = 15150;
      gf = 10000;
      for (int k = 0; k < level; ++k) {
        gv = gv + ge;
        ge = 2 * ge + 3 * gf;
        gf = 4 * gf;
      }
      const FaceMesh got = LoopSubdivide(grid, level);
      d8test::Check(static_cast<long long>(got.vertices.size()) == gv && static_cast<long long>(got.faces.size()) == gf && gv - ge + gf == 1, "open grid: counts follow the recurrence and the Euler characteristic stays 1");
      d8test::Check(sq26::FastEdgeCount(got) == ge, "open grid: edge count 2 E + 3 F per level");
      bool plane = true;
      for (const Point3d& p : got.vertices) plane = plane && Near(p.z, 0.25 * p.x - 0.2 * p.y + 1.0, 1e-9);
      d8test::Check(plane, "open grid: every vertex stays on the plane z = x/4 - y/5 + 1");
      d8test::Check(SamePositions(got, grefs[level], 1e-12) && sq26::TriangleSetHash(got) == sq26::TriangleSetHash(grefs[level]), "open grid: positions and triangles equal the separate Loop reference");
      if (level == 2) {
        // Far from the four corners the stencil is regular and symmetric, so the refined lattice is reproduced exactly: every vertex at least 3 cells from each corner lies
        // on the lattice of pitch 1/4 and each lattice point of that region appears once.
        std::set<std::pair<long long, long long>> lattice;
        long long in_region = 0, expected_region = 0;
        for (const Point3d& p : got.vertices) {
          if (p.x < 3 - 1e-6 || p.x > 47 + 1e-6 || p.y < 3 - 1e-6 || p.y > 97 + 1e-6) continue;
          ++in_region;
          const double fx = p.x * 4, fy = p.y * 4;
          if (std::fabs(fx - std::round(fx)) < 1e-9 && std::fabs(fy - std::round(fy)) < 1e-9) lattice.insert({std::llround(fx), std::llround(fy)});
        }
        expected_region = (44 * 4 + 1) * (94 * 4 + 1);
        d8test::Check(in_region == expected_region && static_cast<long long>(lattice.size()) == expected_region, "open grid, level 2: the region 3 cells inside the border is exactly the pitch-1/4 lattice, every point once");
      }
    }
    const FaceMesh one = LoopSubdivide(grid, 1);
    // Corner (0,0) has the naked neighbours (1,0) and (0,1): 3/4 (0,0) + 1/8 (1,0) + 1/8 (0,1) = (1/8, 1/8) in the plane. The corner (50,100) the same with (49,100), (50,99).
    d8test::Check(NearPt(one.vertices[0], 0.125, 0.125, 0.25 * 0.125 - 0.2 * 0.125 + 1.0, 1e-14), "open grid, level 1: the corner (0,0) moves to 3/4 P + 1/8 (p1 + p2) = (1/8, 1/8)");
    const int last = 100 * 51 + 50;
    d8test::Check(NearPt(one.vertices[last], 0.75 * 50 + 0.125 * (49 + 50), 0.75 * 100 + 0.125 * (100 + 99), 0.25 * (0.75 * 50 + 0.125 * 99) - 0.2 * (0.75 * 100 + 0.125 * 199) + 1.0, 1e-12),
                  "open grid, level 1: the corner (50,100) moves to 3/4 P + 1/8 (p1 + p2)");
    const FaceMesh fixed = LoopSubdivide(grid, 3, true);
    bool stays = true;
    for (size_t i = 0; i < grid.vertices.size(); ++i) {
      const int ix = static_cast<int>(i) % 51, iy = static_cast<int>(i) / 51;
      if (ix == 0 || ix == 50 || iy == 0 || iy == 100) stays = stays && NearPt(fixed.vertices[i], grid.vertices[i].x, grid.vertices[i].y, grid.vertices[i].z, 0.0);
    }
    d8test::Check(stays, "open grid with fixed naked edges, level 3: the 300 boundary vertices of the cage did not move");
  }
}

// D8-GH-SPLITB-1703: opening faces by an offset distance, and a per-face scale from a sine field.
// Offset variant (PictureFrame inner polygon): for a polygon with an inscribed circle of radius rho the polygon moved inward by d (each edge d inside its old line) is the
// similar polygon about the incentre with ratio (rho - d) / rho. Regular pentagon of circumradius 2: rho = 2 cos(pi/5), inner corners on the same rays at radius
// 2 (rho - d) / rho; rhombus with diagonals 8 and 4 (centred on the origin): area 16, side sqrt 20, rho = area / semi-perimeter = 16 / (2 sqrt 20) = 4 / sqrt 5, inner area 16 ((rho - d)/rho)^2.
// Both are checked in the plane z = 0 and in the tilted plane z = x / 2 (rotating about the y axis the in-plane distances stay: lengths along x are multiplied by sqrt(5)/2).
// Scale variant (WindowFaces): the opening is the face scaled about its corner mean by s_f, so corners are c + s (p - c) and the area is s^2 A. The scale of each face is
// taken from a sine field of its centroid: s = 0.55 + 0.4 sin(0.9 cx + 1.3 cy) in (0.15, 0.95). Negative controls: a single mean scale gives different openings; the offset opening of
// a 2 x 1 rectangle has aspect 3 while the scaled opening keeps the aspect 2.
D8_EXTRA_TEST(Sq26MeshOffsetOpeningsFollowTheRequestedDistanceAndSineScalesFollowTheField) {
  const double t = 1e-12;
  {
    FaceMesh m;
    for (int i = 0; i < 5; ++i) m.vertices.push_back(Point3d(2 * std::cos(2 * kPi * i / 5), 2 * std::sin(2 * kPi * i / 5), 0));
    m.faces = {{0, 1, 2, 3, 4}};
    const double rho = 2 * std::cos(kPi / 5);
    const double d = 0.3;
    const FaceMesh f = PictureFrame(m, {d}, true);
    const double rin = 2 * (rho - d) / rho;
    bool corners = f.vertices.size() == 10 && f.faces.size() == 6;
    for (int i = 0; i < 5; ++i) corners = corners && NearPt(f.vertices[5 + i], rin * std::cos(2 * kPi * i / 5), rin * std::sin(2 * kPi * i / 5), 0, t);
    d8test::Check(corners, "regular pentagon (circumradius 2), offset 0.3: the inner corners are on the same rays at radius 2 (rho - d) / rho");
    const double area_out = 5.0 / 2.0 * 4.0 * std::sin(2 * kPi / 5);
    d8test::Check(Near(Shoelace(f, f.faces[5]), area_out * (rho - d) * (rho - d) / (rho * rho), 1e-11), "regular pentagon: inner area = area x ((rho - d) / rho)^2");
    bool dist = true;
    for (int e = 0; e < 5; ++e) {
      // the inner edge e joins inner corners e and e + 1; both lie exactly d inside the outer edge line e
      for (int c = 0; c < 2; ++c) {
        const double dd = std::fabs((m.vertices[(e + 1) % 5].x - m.vertices[e].x) * (f.vertices[5 + (e + c) % 5].y - m.vertices[e].y) - (m.vertices[(e + 1) % 5].y - m.vertices[e].y) * (f.vertices[5 + (e + c) % 5].x - m.vertices[e].x)) /
                          std::hypot(m.vertices[(e + 1) % 5].x - m.vertices[e].x, m.vertices[(e + 1) % 5].y - m.vertices[e].y);
        dist = dist && Near(dd, d, t);
      }
    }
    d8test::Check(dist, "regular pentagon: both ends of every inner edge lie exactly 0.3 from the outer edge line");
    // rhombus
    FaceMesh r;
    r.vertices = {Point3d(4, 0, 0), Point3d(0, 2, 0), Point3d(-4, 0, 0), Point3d(0, -2, 0)};
    r.faces = {{0, 1, 2, 3}};
    const double rr = 4.0 / std::sqrt(5.0);
    for (const double w : {0.2, 0.5, 0.85}) {
      const FaceMesh g = PictureFrame(r, {w}, true);
      const double ratio = (rr - w) / rr;
      bool ok = NearPt(g.vertices[4], 4 * ratio, 0, 0, t) && NearPt(g.vertices[5], 0, 2 * ratio, 0, t) && NearPt(g.vertices[6], -4 * ratio, 0, 0, t) && NearPt(g.vertices[7], 0, -2 * ratio, 0, t);
      d8test::Check(ok && Near(Shoelace(g, g.faces[4]), 16 * ratio * ratio, 1e-11), "rhombus (diagonals 8 and 4): offsets 0.2, 0.5, 0.85 give the similar inner rhombus with ratio (rho - d) / rho, rho = 4 / sqrt 5");
    }
    // the same pentagon and rhombus in a plane with all three normal components (rotated, framed, rotated back): the corners must be those of the flat case
    {
      const FaceMesh pent_flat = PictureFrame(m, {d}, true);
      const FaceMesh pent_tilt = RotateTilted(PictureFrame(RotateTilted(m, false), {d}, true), true);
      bool same = pent_flat.vertices.size() == pent_tilt.vertices.size() && pent_flat.faces == pent_tilt.faces;
      for (size_t i = 0; same && i < pent_flat.vertices.size(); ++i) same = NearPt(pent_tilt.vertices[i], pent_flat.vertices[i].x, pent_flat.vertices[i].y, pent_flat.vertices[i].z, 1e-11);
      d8test::Check(same, "the regular pentagon framed in a tilted plane gives the flat result after rotating back");
      // the window opener on the same tilted pentagon and rhombus: the opening about the corner mean in a tilted plane equals the flat opening rotated
      for (const double sc : {0.4, 0.75}) {
        const FaceMesh wp_flat = WindowFaces(m, {sc}, true);
        const FaceMesh wp_tilt = RotateTilted(Shifted(WindowFaces(Shifted(RotateTilted(m, false), 2, -1, 3), {sc}, true), -2, 1, -3), true);
        const FaceMesh wr_flat = WindowFaces(r, {sc}, true);
        const FaceMesh wr_tilt = RotateTilted(Shifted(WindowFaces(Shifted(RotateTilted(r, false), 2, -1, 3), {sc}, true), -2, 1, -3), true);
        bool ok = wp_flat.vertices.size() == wp_tilt.vertices.size() && wr_flat.vertices.size() == wr_tilt.vertices.size();
        for (size_t i = 0; ok && i < wp_flat.vertices.size(); ++i) ok = NearPt(wp_tilt.vertices[i], wp_flat.vertices[i].x, wp_flat.vertices[i].y, wp_flat.vertices[i].z, 1e-11);
        for (size_t i = 0; ok && i < wr_flat.vertices.size(); ++i) ok = NearPt(wr_tilt.vertices[i], wr_flat.vertices[i].x, wr_flat.vertices[i].y, wr_flat.vertices[i].z, 1e-11);
        d8test::Check(ok && Near(Shoelace(wp_flat, wp_flat.faces[5]), sc * sc * Shoelace(m, m.faces[0]), 1e-11), "windows of scale 0.4 and 0.75 on the pentagon and the rhombus in a tilted plane away from the origin (moved by (2,-1,3)) equal the flat result after moving and rotating back, area scale^2 x face");
      }
      for (const double w : {0.2, 0.85}) {
        const FaceMesh flat = PictureFrame(r, {w}, true);
        const FaceMesh tilt = RotateTilted(PictureFrame(RotateTilted(r, false), {w}, true), true);
        bool ok = flat.vertices.size() == tilt.vertices.size();
        for (size_t i = 0; ok && i < flat.vertices.size(); ++i) ok = NearPt(tilt.vertices[i], flat.vertices[i].x, flat.vertices[i].y, flat.vertices[i].z, 1e-11);
        d8test::Check(ok, "the rhombus framed in a tilted plane gives the flat result after rotating back (offsets 0.2 and 0.85)");
      }
    }
    d8test::Check(!Throws<std::invalid_argument>([&] { PictureFrame(r, {rr - 0.01}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(r, {rr + 0.01}, true); }), "rhombus: an offset just below the inradius is accepted, one just above it (the inner rhombus would turn over) is refused");
    // tilted copy of the rhombus: x -> (x, y, x/2): lengths along x scale by sqrt(5)/2 so the distances in the plane change; check the closed form with the stretched geometry:
    // the plane is z = x/2, the in-plane coordinate along the old x axis is s = x sqrt(5)/2.
    FaceMesh tr;
    for (const Point3d& p : r.vertices) tr.vertices.push_back(Point3d(p.x, p.y, p.x / 2));
    tr.faces = r.faces;
    const double k = std::sqrt(5.0) / 2.0;  // length of the unit step along x in the plane
    // in-plane rhombus: diagonals 8k and 4; area 16 k; side sqrt((4k)^2 + 4); rho = area / (2 side)
    const double side = std::sqrt(16 * k * k + 4);
    const double rho2 = 16 * k / (2 * side);
    const double w2 = 0.4;
    const FaceMesh h = PictureFrame(tr, {w2}, true);
    const double ratio2 = (rho2 - w2) / rho2;
    d8test::Check(NearPt(h.vertices[4], 4 * ratio2, 0, 2 * ratio2, t) && NearPt(h.vertices[5], 0, 2 * ratio2, 0, t) && NearPt(h.vertices[6], -4 * ratio2, 0, -2 * ratio2, t) &&
                      Near(SpaceArea(FaceMesh{h.vertices, {h.faces[4]}}), 16 * k * ratio2 * ratio2, 1e-11),
                  "rhombus tilted into the plane z = x/2: the inner corners are the similar rhombus about the centre in that plane (ratio (rho - d) / rho in the plane)");
    // offset versus scale on a 2 x 1 rectangle
    FaceMesh rect;
    rect.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 1, 0), Point3d(0, 1, 0)};
    rect.faces = {{0, 1, 2, 3}};
    const FaceMesh off = PictureFrame(rect, {0.25}, true);
    const FaceMesh sc = WindowFaces(rect, {0.75}, true);
    const double off_w = off.vertices[5].x - off.vertices[4].x, off_h = off.vertices[6].y - off.vertices[5].y;
    const double sc_w = sc.vertices[5].x - sc.vertices[4].x, sc_h = sc.vertices[6].y - sc.vertices[5].y;
    d8test::Check(Near(off_w, 1.5, t) && Near(off_h, 0.5, t) && Near(sc_w, 1.5, t) && Near(sc_h, 0.75, t), "2 x 1 rectangle: the offset opening is 1.5 x 0.5 (edges 1/4 in), the scaled opening 1.5 x 0.75");
    d8test::Check(Near(off_w / off_h, 3.0, t) && Near(sc_w / sc_h, 2.0, t), "the offset opening changes the aspect ratio (3), the scaled opening keeps it (2)");
  }
  {
    // 8 x 6 mesh of cells with pitch 0.75 and one jittered corner row so that the cells differ: use the plain grid and a sine field over the cell centroids.
    const int nx = 8, ny = 6;
    const FaceMesh g = Grid(nx, ny, 0.75);
    std::vector<double> sc;
    std::vector<std::pair<double, double>> cen;
    for (int j = 0; j < ny; ++j) {
      for (int i = 0; i < nx; ++i) {
        const double cx = 0.75 * (i + 0.5), cy = 0.75 * (j + 0.5);
        cen.push_back({cx, cy});
        sc.push_back(0.55 + 0.4 * std::sin(0.9 * cx + 1.3 * cy));
      }
    }
    double lo = 1, hi = 0;
    for (const double s : sc) {
      lo = std::min(lo, s);
      hi = std::max(hi, s);
    }
    d8test::Check(lo > 0.15 && hi < 0.95 && hi - lo > 0.5, "the sine field gives scales inside (0.15, 0.95) that really vary over the mesh (range above 0.5)");
    const FaceMesh w = WindowFaces(g, sc, true);
    const int nv = static_cast<int>(g.vertices.size());
    d8test::Check(w.vertices.size() == static_cast<size_t>(nv + 4 * nx * ny) && w.faces.size() == static_cast<size_t>(5 * nx * ny), "48 cells: 63 old vertices + 192 opening corners, 48 x (4 ring quads + opening)");
    bool corners = true, areas = true, ring = true, ccw = true;
    double opening_total = 0;
    for (int f = 0; f < nx * ny; ++f) {
      const double s = sc[f];
      for (int c = 0; c < 4; ++c) {
        const Point3d& p = g.vertices[g.faces[f][c]];
        corners = corners && NearPt(w.vertices[nv + 4 * f + c], cen[f].first + s * (p.x - cen[f].first), cen[f].second + s * (p.y - cen[f].second), 0, t);
      }
      const std::vector<int>& open = w.faces[5 * f + 4];
      areas = areas && Near(Shoelace(w, open), s * s * 0.5625, 1e-12);
      opening_total += Shoelace(w, open);
      double rsum = 0;
      for (int q = 0; q < 4; ++q) {
        rsum += Shoelace(w, w.faces[5 * f + q]);
        ccw = ccw && Shoelace(w, w.faces[5 * f + q]) > 0;
      }
      ring = ring && Near(rsum, 0.5625 * (1 - s * s), 1e-12);
    }
    bool structure = true;
    for (int f = 0; f < nx * ny; ++f) {
      for (int q = 0; q < 4; ++q) structure = structure && w.faces[5 * f + q] == std::vector<int>({g.faces[f][q], g.faces[f][(q + 1) % 4], nv + 4 * f + (q + 1) % 4, nv + 4 * f + q});
      structure = structure && w.faces[5 * f + 4] == std::vector<int>({nv + 4 * f, nv + 4 * f + 1, nv + 4 * f + 2, nv + 4 * f + 3});
    }
    d8test::Check(structure, "faces: per cell the four ring quads (outer i, outer i + 1, opening i + 1, opening i) and then the opening polygon, on the old and the appended vertex ids");
    const FaceMesh no_opening = WindowFaces(g, sc, false);
    d8test::Check(no_opening.faces.size() == static_cast<size_t>(4 * nx * ny) && no_opening.vertices.size() == w.vertices.size() && no_opening.faces[4] == w.faces[5], "without the opening polygons only the 4 x 48 ring quads remain (same vertices)");
    d8test::Check(corners, "every opening corner is the cell centroid plus its own sine-field scale times (corner - centroid)");
    d8test::Check(areas && ring && ccw, "every opening has area s^2 x 0.5625 and its four ring quads (counter-clockwise) the rest of its cell");
    double expected_total = 0;
    for (const double s : sc) expected_total += s * s * 0.5625;
    d8test::Check(Near(opening_total, expected_total, 1e-11) && Near(ShoelaceTotal(w), 48 * 0.5625, 1e-10), "openings add up to 0.5625 x sum of s^2 and with the ring the whole 27 area");
    // negative control: one mean scale for all faces gives different openings
    double mean = 0;
    for (const double s : sc) mean += s;
    mean /= static_cast<double>(sc.size());
    const FaceMesh flat = WindowFaces(g, {mean}, true);
    int different = 0;
    for (int f = 0; f < nx * ny; ++f) {
      if (std::fabs(Shoelace(flat, flat.faces[5 * f + 4]) - Shoelace(w, w.faces[5 * f + 4])) > 1e-3) ++different;
    }
    d8test::Check(different > 30, "negative control: a single mean scale changes the opening area of most cells (so the per-face list matters)");
    d8test::Check(Throws<std::invalid_argument>([&] { WindowFaces(g, std::vector<double>(47, 0.5), true); }) && Throws<std::invalid_argument>([&] {
                    std::vector<double> bad = sc;
                    bad[17] = 1.0;
                    WindowFaces(g, bad, true);
                  }) && Throws<std::invalid_argument>([&] {
                    std::vector<double> bad = sc;
                    bad[30] = 0.0;
                    WindowFaces(g, bad, true);
                  }),
                  "a field with 47 values for 48 faces, a value of 1 and a value of 0 are refused");
    // the same field as an offset field: width of cell f = 0.05 + 0.2 sin^2-like positive list gives inner squares of side 0.75 - 2 w
    std::vector<double> wd;
    for (int f = 0; f < nx * ny; ++f) wd.push_back(0.12 + 0.1 * std::sin(0.9 * cen[f].first + 1.3 * cen[f].second));
    const FaceMesh o = PictureFrame(g, wd, true);
    bool sides = true;
    for (int f = 0; f < nx * ny; ++f) sides = sides && Near(Shoelace(o, o.faces[5 * f + 4]), (0.75 - 2 * wd[f]) * (0.75 - 2 * wd[f]), 1e-12);
    d8test::Check(sides, "offset variant with a per-cell sine field of widths: each inner square has side 0.75 - 2 w");
  }
}

// (part of D8-GH-SPLITB-1703) what the two openers accept and refuse
D8_EXTRA_TEST(Sq26MeshOpeningInputsAreCheckedBeforeAnyFaceIsOpened) {
  const FaceMesh sq = Grid(1, 1);
  const double nan = std::nan("");
  d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(sq, {0.0}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(sq, {-0.1}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(sq, {nan}, true); }) &&
                    Throws<std::invalid_argument>([&] { PictureFrame(sq, {INFINITY}, true); }) && !Throws<std::invalid_argument>([&] { PictureFrame(sq, {0.49}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(sq, {0.5}, true); }) &&
                    Throws<std::invalid_argument>([&] { PictureFrame(sq, {0.6}, true); }),
                "offset widths 0, -0.1, NaN, infinity, 0.5 and 0.6 are refused on the unit square, 0.49 is accepted");
  const FaceMesh two = Grid(2, 1);
  d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1, 0.1, 0.1}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(two, {}, true); }) && !Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1, 0.2}, true); }) &&
                    !Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1, nan}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1, 0.7}, true); }) &&
                    Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1, 0.0}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1, -0.1}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(two, {0.1, INFINITY}, true); }),
                "two faces take one or two widths (0 or 3 are refused) and a bad second width (NaN, 0.7, 0, -0.1, infinity) is refused as well");
  FaceMesh flat;
  flat.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0)};
  flat.faces = {{0, 1, 2}};
  FaceMesh dup;
  dup.vertices = {Point3d(0, 0, 0), Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
  dup.faces = {{0, 1, 2, 3, 4}};
  d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(flat, {0.1}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(dup, {0.1}, true); }), "a face without area and a face with a zero-length edge are refused");
  d8test::Check(RefusesBrokenFaces(sq, [](const FaceMesh& m) { PictureFrame(m, {0.1}, true); }) && RefusesBrokenFaces(sq, [](const FaceMesh& m) { WindowFaces(m, {0.5}, true); }), "faces with two corners, a corner id of the vertex count or -1, or a repeated corner are refused by both");
  d8test::Check(Throws<std::invalid_argument>([&] { WindowFaces(sq, {0.0}, true); }) && Throws<std::invalid_argument>([&] { WindowFaces(sq, {1.0}, true); }) && Throws<std::invalid_argument>([&] { WindowFaces(sq, {-0.5}, true); }) &&
                    Throws<std::invalid_argument>([&] { WindowFaces(sq, {1.5}, true); }) && Throws<std::invalid_argument>([&] { WindowFaces(sq, {nan}, true); }) && !Throws<std::invalid_argument>([&] { WindowFaces(sq, {0.001}, true); }) &&
                    !Throws<std::invalid_argument>([&] { WindowFaces(sq, {0.999}, true); }),
                "window scales 0, 1, -0.5, 1.5 and NaN are refused, 0.001 and 0.999 are accepted");
  d8test::Check(Throws<std::invalid_argument>([&] { WindowFaces(two, {0.5, 0.5, 0.5}, true); }) && Throws<std::invalid_argument>([&] { WindowFaces(two, {}, true); }) && !Throws<std::invalid_argument>([&] { WindowFaces(two, {0.2, 0.9}, true); }) &&
                    Throws<std::invalid_argument>([&] { WindowFaces(two, {0.2, 1.0}, true); }),
                "two faces take one or two scales (0 or 3 are refused) and a bad second scale is refused as well");
}

// D8-GH-SPLITB-1702: frames on hexagonal cells, and no two frame panels overlap.
// Mesh: seven regular hexagons of circumradius 1 (flat-topped, corners at angles k pi/3), one at the origin and six round it; neighbours share an edge and two corners
// (24 vertices, 30 edges, 7 faces). Offset d: the inner hexagon has apothem sqrt3/2 - d, so area 2 sqrt3 (sqrt3/2 - d)^2 and corners at radius 1 - 2 d / sqrt3 on the
// corner rays; the ring of one cell has area 3 sqrt3/2 - 2 sqrt3 (sqrt3/2 - d)^2. The ring quads must lie inside their own hexagon (every corner satisfies the six half-plane
// tests of that cell) so that rings of different cells cannot overlap; a grid of 400 x 400 sample points over the patch lies in at most one ring quad; ring areas plus inner
// areas add up to 7 x 3 sqrt3 / 2 exactly once. A wider offset of 0.8 on a single cell leaves the neighbours' frames intact.
D8_EXTRA_TEST(Sq26MeshHexagonalCellFramesStayInsideTheirCellAndNeverOverlap) {
  const double s3 = std::sqrt(3.0);
  std::vector<std::pair<double, double>> centres = {{0, 0}};
  for (int k = 0; k < 6; ++k) centres.push_back({s3 * std::cos(kPi / 6 + k * kPi / 3), s3 * std::sin(kPi / 6 + k * kPi / 3)});
  FaceMesh m;
  std::map<std::pair<long long, long long>, int> ids;
  for (const auto& c : centres) {
    std::vector<int> face;
    for (int k = 0; k < 6; ++k) {
      const double x = c.first + std::cos(k * kPi / 3), y = c.second + std::sin(k * kPi / 3);
      const std::pair<long long, long long> key = {std::llround(x * 1e6), std::llround(y * 1e6)};
      const auto it = ids.find(key);
      if (it == ids.end()) {
        ids[key] = static_cast<int>(m.vertices.size());
        m.vertices.push_back(Point3d(x, y, 0));
        face.push_back(static_cast<int>(m.vertices.size()) - 1);
      } else {
        face.push_back(it->second);
      }
    }
    m.faces.push_back(face);
  }
  d8test::Check(m.vertices.size() == 24 && m.faces.size() == 7 && EdgeCount(m) == 30, "hexagon patch: 24 vertices, 30 edges, 7 faces");
  d8test::Check(Near(ShoelaceTotal(m), 7 * 3 * s3 / 2, 1e-12), "the seven hexagons have total area 7 x 3 sqrt3 / 2");
  const auto inside_cell = [&](const Point3d& p, const std::pair<double, double>& c) {
    for (int k = 0; k < 6; ++k) {
      const double a = (k + 0.5) * kPi / 3;  // direction of the edge normal
      if ((p.x - c.first) * std::cos(a) + (p.y - c.second) * std::sin(a) > s3 / 2 + 1e-9) return false;
    }
    return true;
  };
  // The patch is also tried tilted: rotated by 0.7 rad about the axis (1,2,3)/sqrt14 (a plane whose normal has all three components), the frames made, then rotated back with the
  // transpose; the same checks must hold on the result, so the frame construction cannot depend on the patch lying in the plane z = 0.
  const FaceMesh tilted = RotateTilted(m, false);
  d8test::Check(std::fabs(tilted.vertices[0].z) > 0.05 && std::fabs(tilted.vertices[5].z) > 0.1 && Near(SpaceArea(tilted), 7 * 3 * s3 / 2, 1e-12), "the tilted patch lies in a plane that is not z = 0 and has the same area");
  for (int placement = 0; placement < 2; ++placement)
  for (const double d : {0.1, 0.3}) {
    const FaceMesh& base = placement == 0 ? m : tilted;
    const FaceMesh f = placement == 0 ? PictureFrame(base, {d}, true) : RotateTilted(PictureFrame(base, {d}, true), true);
    d8test::Check(f.vertices.size() == 24 + 42 && f.faces.size() == 7 * 7, "seven hexagon cells: 24 + 7 x 6 vertices, 7 x (6 ring quads + inner face)");
    const double apothem = s3 / 2 - d;
    const double rin = 1 - 2 * d / s3;
    bool corners = true, inner_area = true, own_cell = true, ring_area = true;
    double total = 0;
    for (int c = 0; c < 7; ++c) {
      const std::vector<int>& inner = f.faces[7 * c + 6];
      inner_area = inner_area && Near(Shoelace(f, inner), 2 * s3 * apothem * apothem, 1e-11) && inner.size() == 6;
      double ring = 0;
      for (int q = 0; q < 6; ++q) {
        ring += Shoelace(f, f.faces[7 * c + q]);
        for (const int id : f.faces[7 * c + q]) own_cell = own_cell && inside_cell(f.vertices[id], centres[c]);
      }
      ring_area = ring_area && Near(ring, 3 * s3 / 2 - 2 * s3 * apothem * apothem, 1e-11);
      total += ring + Shoelace(f, inner);
      for (int k = 0; k < 6; ++k) {
        const Point3d& p = f.vertices[inner[k]];
        corners = corners && Near(p.x, centres[c].first + rin * std::cos(k * kPi / 3), 1e-11) && Near(p.y, centres[c].second + rin * std::sin(k * kPi / 3), 1e-11);
      }
    }
    bool structure = true;
    for (int c = 0; c < 7; ++c) {
      for (int q = 0; q < 6; ++q) structure = structure && f.faces[7 * c + q] == std::vector<int>({m.faces[c][q], m.faces[c][(q + 1) % 6], 24 + 6 * c + (q + 1) % 6, 24 + 6 * c + q});
      structure = structure && f.faces[7 * c + 6] == std::vector<int>({24 + 6 * c, 25 + 6 * c, 26 + 6 * c, 27 + 6 * c, 28 + 6 * c, 29 + 6 * c});
    }
    d8test::Check(structure, "faces: per cell six ring quads (outer i, outer i + 1, inner i + 1, inner i) and the inner hexagon, on the shared outer ids and the appended inner ids");
    const FaceMesh ring_only = PictureFrame(base, {d}, false);
    d8test::Check(ring_only.faces.size() == 42 && ring_only.vertices.size() == f.vertices.size() && ring_only.faces[6] == f.faces[7], "without the inner faces only the 7 x 6 ring quads remain");
    d8test::Check(corners, "each inner hexagon has its corners on the cell's corner rays at radius 1 - 2 d / sqrt3");
    d8test::Check(inner_area && ring_area, "each inner hexagon has area 2 sqrt3 apothem^2 and each ring the rest of its cell");
    d8test::Check(own_cell, "every ring quad of a cell lies inside that cell (six half-plane tests), so frames of different cells cannot overlap");
    d8test::Check(Near(total, 7 * 3 * s3 / 2, 1e-10), "rings and inner faces together cover the patch exactly once (7 x 3 sqrt3 / 2)");
    int multi = 0, covered = 0;
    const int n = 400;
    for (int a = 0; a < n; ++a) {
      for (int b = 0; b < n; ++b) {
        const double x = -2.6 + 5.2 * (a + 0.5) / n, y = -2.6 + 5.2 * (b + 0.5) / n;
        int hits = 0;
        for (int c = 0; c < 7; ++c) {
          for (int q = 0; q < 6; ++q) {
            const std::vector<int>& quad = f.faces[7 * c + q];
            bool in = true;
            for (int e = 0; e < 4 && in; ++e) {
              const Point3d& p0 = f.vertices[quad[e]];
              const Point3d& p1 = f.vertices[quad[(e + 1) % 4]];
              if ((p1.x - p0.x) * (y - p0.y) - (p1.y - p0.y) * (x - p0.x) < 0) in = false;
            }
            if (in) ++hits;
          }
        }
        if (hits > 1) ++multi;
        if (hits == 1) ++covered;
      }
    }
    d8test::Check(multi == 0, "sample grid: no point of the plane lies in two frame quads");
    const double expected_cover = 7 * (3 * s3 / 2 - 2 * s3 * apothem * apothem) / (5.2 * 5.2) * n * n;
    d8test::Check(std::fabs(covered - expected_cover) < 0.02 * expected_cover, "sample grid: the frame quads cover the area the ring formula gives (within 2 percent of the samples)");
  }
  {
    // a wide frame on the centre cell alone: its neighbours keep their own ring areas
    std::vector<double> w(7, 0.1);
    w[0] = 0.8;
    const FaceMesh f = PictureFrame(m, w, true);
    const double a0 = s3 / 2 - 0.8;
    const double a1 = s3 / 2 - 0.1;
    d8test::Check(Near(Shoelace(f, f.faces[6]), 2 * s3 * a0 * a0, 1e-11) && Near(Shoelace(f, f.faces[7 + 6]), 2 * s3 * a1 * a1, 1e-11), "per-cell offsets: the wide centre frame (apothem 0.066) and the thin neighbour frames keep their own sizes");
    d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(m, {0.1, 0.1, 0.1, 0.1, 0.1, 0.1, s3 / 2}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(m, {0.1, 0.1, 0.1, 0.1, 0.1, 0.1, -0.1}, true); }) &&
                      Throws<std::invalid_argument>([&] { PictureFrame(m, {0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.0}, true); }) && !Throws<std::invalid_argument>([&] { PictureFrame(m, {0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.8}, true); }),
                  "an offset equal to the apothem, negative or zero on one hexagon is refused, 0.8 (just inside the apothem 0.866) is accepted");
    d8test::Check(RefusesBrokenFaces(m, [](const FaceMesh& g) { PictureFrame(g, {0.1}, true); }), "a face with two corners, a corner id equal to the vertex count or -1, or a repeated corner is refused");
    FaceMesh flat;
    flat.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0)};
    flat.faces = {{0, 1, 2}};
    FaceMesh dup;
    dup.vertices = {Point3d(0, 0, 0), Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
    dup.faces = {{0, 1, 2, 3, 4}};
    d8test::Check(Throws<std::invalid_argument>([&] { PictureFrame(flat, {0.1}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(dup, {0.1}, true); }), "a face without area and a face with a zero-length edge are refused");
    // a trapezoid (2.5,0), (3.5,0), (6,3), (0,3) whose short first edge turns over first: the offset lines of its two slanted sides meet below its bottom edge when the width is
    // 1 / (2 cot(a / 2)) = 1.065 (a = 129.8 degrees, cot 0.4693), while the top (6 - 2 w 2.13) and the slanted edges survive up to 1.41 and 1.50.
    FaceMesh trap;
    trap.vertices = {Point3d(2.5, 0, 0), Point3d(3.5, 0, 0), Point3d(6, 3, 0), Point3d(0, 3, 0)};
    trap.faces = {{0, 1, 2, 3}};
    d8test::Check(!Throws<std::invalid_argument>([&] { PictureFrame(trap, {1.0}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(trap, {1.2}, true); }) && Throws<std::invalid_argument>([&] { PictureFrame(trap, {1.3}, true); }),
                  "a trapezoid whose first edge is the short one: width 1.0 is accepted, 1.2 and 1.3 (the first inner edge reversed, the others not) are refused");
  }
}
}  // namespace
