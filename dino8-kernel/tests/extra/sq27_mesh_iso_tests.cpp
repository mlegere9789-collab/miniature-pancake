// SQ27 mesh squad: isosurface extraction from a sampled scalar field, smoothing of the samples, and metaball meshes (dino8/kernel/mesh_sq27_iso.h). The expected values are
// closed forms (planes, spheres, the one-node star of the lattice) or comparisons with a separate evaluation of the field written here; none comes from the code under test.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh_sq27_iso.h"
#include "sq27_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq27::Euler;
using sq27::Near;
using sq27::P;

constexpr double kSqrt3 = 1.7320508075688772;

template <class F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}

struct Lcg {
  std::uint64_t s;
  explicit Lcg(std::uint64_t seed) : s(seed) {}
  double next() {
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<double>(s >> 11) / 9007199254740992.0;
  }
};

// Number of connected pieces (faces joined through shared vertices).
int Components(const FaceMesh& m) {
  std::vector<int> parent(m.vertices.size());
  for (size_t i = 0; i < parent.size(); ++i) parent[i] = static_cast<int>(i);
  const auto find = [&parent](int x) {
    while (parent[static_cast<size_t>(x)] != x) x = parent[static_cast<size_t>(x)];
    return x;
  };
  for (const auto& f : m.faces) {
    for (size_t i = 1; i < f.size(); ++i) {
      const int a = find(f[0]);
      const int b = find(f[i]);
      if (a != b) parent[static_cast<size_t>(a)] = b;
    }
  }
  std::set<int> roots;
  for (const auto& f : m.faces) roots.insert(find(f[0]));
  return static_cast<int>(roots.size());
}

// Point inside a closed triangle mesh by the parity of the crossings of a ray in a fixed oblique direction (Moeller-Trumbore).
bool InsideByParity(const FaceMesh& m, const Point3d& p) {
  const double d[3] = {0.5773502691896258, 0.4118772033, 0.7071067811865476};
  int hits = 0;
  for (const auto& f : m.faces) {
    const Point3d& a = m.vertices[static_cast<size_t>(f[0])];
    const Point3d& b = m.vertices[static_cast<size_t>(f[1])];
    const Point3d& c = m.vertices[static_cast<size_t>(f[2])];
    const double e1[3] = {b.x - a.x, b.y - a.y, b.z - a.z};
    const double e2[3] = {c.x - a.x, c.y - a.y, c.z - a.z};
    const double h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
    const double det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
    if (std::abs(det) < 1e-14) continue;
    const double inv = 1.0 / det;
    const double s[3] = {p.x - a.x, p.y - a.y, p.z - a.z};
    const double u = inv * (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]);
    if (u < 0.0 || u > 1.0) continue;
    const double q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
    const double v = inv * (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]);
    if (v < 0.0 || u + v > 1.0) continue;
    const double t = inv * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]);
    if (t > 0.0) hits += 1;
  }
  return hits % 2 == 1;
}

// Separate evaluation of the metaball field: strength (1 - (d/R)^2)^3 inside the radius.
double RefField(const std::vector<MetaCharge>& cs, double x, double y, double z) {
  double f = 0.0;
  for (const MetaCharge& c : cs) {
    const double q = ((x - c.center.x) * (x - c.center.x) + (y - c.center.y) * (y - c.center.y) + (z - c.center.z) * (z - c.center.z)) / (c.radius * c.radius);
    if (q < 1.0) f += c.strength * std::pow(1.0 - q, 3.0);
  }
  return f;
}

// How many random points in the box agree (inside the mesh by parity <=> field above iso) among those at least `margin` away from the iso value; returns tested, wrong, inside via refs.
void ParityAgainstField(const FaceMesh& m, const std::vector<MetaCharge>& cs, double iso, double margin, double half_box, int count, int* tested, int* wrong, int* inside) {
  Lcg rng(12345);
  *tested = 0;
  *wrong = 0;
  *inside = 0;
  for (int i = 0; i < count; ++i) {
    const double x = (2 * rng.next() - 1) * half_box, y = (2 * rng.next() - 1) * half_box, z = (2 * rng.next() - 1) * half_box;
    const double f = RefField(cs, x, y, z);
    if (std::abs(f - iso) < margin) continue;
    *tested += 1;
    const bool want = f > iso;
    if (want) *inside += 1;
    if (InsideByParity(m, P(x, y, z)) != want) *wrong += 1;
  }
}

double MaxRadiusError(const FaceMesh& m, const Point3d& c, double r, double* below, double* above) {
  *below = 0.0;  // largest amount a vertex lies inside r
  *above = 0.0;  // largest amount a vertex lies outside r
  for (const Point3d& p : m.vertices) {
    const double d = sq27::Dist(p, c);
    *below = std::max(*below, r - d);
    *above = std::max(*above, d - r);
  }
  return std::max(*below, *above);
}
}  // namespace

// Clause list for extraction from a sampled field (row D8-GH-MILLIPED-5909): (1) for a field linear in the coordinates the surface is exactly the plane: z = 0.37 on a 5 x 6 x 7 grid of
// step 0.5 gives vertices with z = 0.37 to 1e-13, area 2 x 2.5 = 5, every triangle facing -z (the signed z-area is -5); the slanted plane x + y + z = 3.05 in the cube [0, 2]^3 (step 0.25)
// lies on its plane to 1e-13, has the area (sqrt(3)/2)(c^2 - 3 (c - L)^2) = 5.19192 of the plane section, and its area vector is -A (1,1,1)/sqrt(3); the corner cut x + y + z = 0.3 is
// the triangle of area (sqrt(3)/2) 0.09; (2) a single node above the iso value inside a 3 x 3 x 3 grid of step 2 gives the star of the lattice's 14 neighbours cut half-way: 14 vertices
// (6 on the axes, 6 on the (+,+) face diagonals, 2 on the body diagonal, each at half the spacing), 24 triangles, 36 edges, V - E + F = 2, closed and consistent, volume h^3/2 = 4; the cube
// is cut along the same diagonal in every cube; a value equal to the iso value counts as outside: the same node with its neighbours exactly at the iso value gives the 14 vertices on the
// neighbour nodes and volume 4 h^3 = 32; (3) negative controls: an iso above all values, below all values, and equal to every value give an empty mesh; (4) grids with fewer than 2 nodes
// along an axis, a wrong value count, a spacing that is zero, negative or NaN, a value that is NaN and an iso that is NaN are refused with std::invalid_argument, and so are SampleGrid's
// fewer than 2 nodes, zero spacing, NaN sample, NaN origin and more than 64 million nodes.
D8_EXTRA_TEST(Sq27IsoSurfaceIsExactForLinearFieldsAndTheLatticeStar) {
  {
    const ScalarGrid g = SampleGrid([](const Point3d& p) { return p.z; }, P(-1, -1, -1), 0.5, 5, 6, 7);
    const FaceMesh m = ExtractIsoSurface(g, 0.37);
    double zerr = 0.0, area = 0.0, zarea = 0.0;
    for (const Point3d& p : m.vertices) zerr = std::max(zerr, std::abs(p.z - 0.37));
    for (const auto& f : m.faces) {
      const Point3d &a = m.vertices[static_cast<size_t>(f[0])], &b = m.vertices[static_cast<size_t>(f[1])], &c = m.vertices[static_cast<size_t>(f[2])];
      const double nz = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
      zarea += 0.5 * nz;
      area += sq27::FaceAreaOf(m, f);
    }
    d8test::Check(!m.faces.empty() && zerr < 1e-13, "z = 0.37: every vertex lies on the plane");
    d8test::Check(Near(area, 5.0, 1e-12) && Near(zarea, -5.0, 1e-12), "z = 0.37: area 2 x 2.5 = 5, all triangles face -z (towards the lower field)");
    const FaceMesh above = ExtractIsoSurface(g, 5.0);
    const FaceMesh below = ExtractIsoSurface(g, -5.0);
    d8test::Check(above.faces.empty() && above.vertices.empty() && below.faces.empty() && below.vertices.empty(), "an iso above every value, and one below every value, give an empty mesh");
    ScalarGrid flat = g;
    for (double& v : flat.values) v = 0.37;
    d8test::Check(ExtractIsoSurface(flat, 0.37).faces.empty(), "a constant field equal to the iso value is outside everywhere: no surface");
  }
  {
    const ScalarGrid g = SampleGrid([](const Point3d& p) { return p.x + p.y + p.z; }, P(0, 0, 0), 0.25, 9, 9, 9);
    const double c = 3.05, L = 2.0;
    const FaceMesh m = ExtractIsoSurface(g, c);
    double perr = 0.0, ax = 0, ay = 0, az = 0;
    for (const Point3d& p : m.vertices) perr = std::max(perr, std::abs(p.x + p.y + p.z - c));
    for (const auto& f : m.faces) {
      const Point3d &a = m.vertices[static_cast<size_t>(f[0])], &b = m.vertices[static_cast<size_t>(f[1])], &d = m.vertices[static_cast<size_t>(f[2])];
      ax += 0.5 * ((b.y - a.y) * (d.z - a.z) - (b.z - a.z) * (d.y - a.y));
      ay += 0.5 * ((b.z - a.z) * (d.x - a.x) - (b.x - a.x) * (d.z - a.z));
      az += 0.5 * ((b.x - a.x) * (d.y - a.y) - (b.y - a.y) * (d.x - a.x));
    }
    const double want = (kSqrt3 / 2) * (c * c - 3 * (c - L) * (c - L));
    d8test::Check(perr < 1e-13 && Near(sq27::TotalAreaOf(m), want, 1e-9), "x + y + z = 3.05 in the cube [0,2]^3: on the plane and the area of the hexagonal section");
    d8test::Check(Near(ax, -want / kSqrt3, 1e-9) && Near(ay, -want / kSqrt3, 1e-9) && Near(az, -want / kSqrt3, 1e-9), "x + y + z = 3.05: the area vector is -A (1,1,1)/sqrt(3), the surface faces the lower field");
    const FaceMesh corner = ExtractIsoSurface(g, 0.3);
    double cerr = 0.0;
    for (const Point3d& p : corner.vertices) cerr = std::max(cerr, std::abs(p.x + p.y + p.z - 0.3));
    d8test::Check(cerr < 1e-13 && Near(sq27::TotalAreaOf(corner), (kSqrt3 / 2) * 0.09, 1e-12), "x + y + z = 0.3: the corner triangle of area (sqrt(3)/2) c^2");
  }
  {
    ScalarGrid g;
    g.origin = P(-2, -2, -2);
    g.spacing = 2.0;
    g.nx = g.ny = g.nz = 3;
    g.values.assign(27, 0.0);
    g.values[1 + 3 * (1 + 3 * 1)] = 1.0;
    const FaceMesh m = ExtractIsoSurface(g, 0.5);
    d8test::Check(m.vertices.size() == 14 && m.faces.size() == 24 && sq27::EdgeSet(m).size() == 36 && Euler(m) == 2, "one node above the iso value: 14 vertices, 36 edges, 24 triangles, V - E + F = 2");
    bool half = true;
    int axis = 0, face_diag = 0, body = 0;
    for (const Point3d& p : m.vertices) {
      int nz = 0;
      for (const double w : {p.x, p.y, p.z}) {
        if (!(Near(std::abs(w), 1.0, 1e-14) || Near(w, 0.0, 1e-14))) half = false;
        if (Near(std::abs(w), 1.0, 1e-14)) nz += 1;
      }
      if (nz == 1) axis += 1;
      if (nz == 2) face_diag += 1;
      if (nz == 3) body += 1;
    }
    d8test::Check(half && axis == 6 && face_diag == 6 && body == 2, "one node: 6 vertices on the axes, 6 on the face diagonals, 2 on the body diagonal, each half-way (spacing 2: +-1)");
    d8test::Check(sq27::ClosedAndConsistent(m) && Near(sq27::SignedVolume(m), 4.0, 1e-12), "one node: closed, consistent, volume h^3/2 = 4 (24 corner tetrahedra of 1/8 of h^3/6)");
    // a face diagonal exists only for the (+,+) family: (1,1,0) and (-1,-1,0) but never (1,-1,0)
    bool diag = false, anti = false;
    for (const Point3d& p : m.vertices) {
      if (Near(p.x, 1, 1e-14) && Near(p.y, 1, 1e-14) && Near(p.z, 0, 1e-14)) diag = true;
      if (Near(p.x, 1, 1e-14) && Near(p.y, -1, 1e-14) && Near(p.z, 0, 1e-14)) anti = true;
    }
    d8test::Check(diag && !anti, "the cube is cut along the same diagonal in every cube: (1,1,0) is a neighbour, (1,-1,0) is not");
    {
      // two neighbouring nodes above the iso value in a 4 x 3 x 3 grid, everything else exactly at the iso value: the outside nodes next to both are shared, no vertex is repeated
      ScalarGrid c;
      c.origin = P(0, 0, 0);
      c.spacing = 1.0;
      c.nx = 4;
      c.ny = c.nz = 3;
      c.values.assign(36, 0.5);
      c.values[1 + 4 * (1 + 3 * 1)] = 1.0;
      c.values[2 + 4 * (1 + 3 * 1)] = 1.0;
      const FaceMesh pair = ExtractIsoSurface(c, 0.5);
      std::set<std::vector<long long>> positions;
      for (const Point3d& p : pair.vertices) positions.insert({std::llround(p.x * 1e6), std::llround(p.y * 1e6), std::llround(p.z * 1e6)});
      d8test::Check(!pair.faces.empty() && positions.size() == pair.vertices.size(), "two inside nodes whose neighbours sit exactly at the iso value: every surface vertex is shared (no two vertices at one place)");
      bool no_degenerate = true;
      for (const auto& f : pair.faces) {
        if (f[0] == f[1] || f[1] == f[2] || f[0] == f[2]) no_degenerate = false;
      }
      d8test::Check(no_degenerate && sq27::ClosedAndConsistent(pair) && Euler(pair) == 2 && Components(pair) == 1 && sq27::SignedVolume(pair) > 0.0, "the surface around the two nodes is closed, consistent and outward with no collapsed triangle (V - E + F = 2)");
    }
    ScalarGrid e = g;
    for (double& v : e.values) v = 0.5;
    e.values[1 + 3 * (1 + 3 * 1)] = 1.0;
    const FaceMesh on_nodes = ExtractIsoSurface(e, 0.5);
    bool at_nodes = on_nodes.vertices.size() == 14;
    for (const Point3d& p : on_nodes.vertices) {
      for (const double w : {p.x, p.y, p.z}) {
        if (!(Near(std::abs(w), 2.0, 1e-14) || Near(w, 0.0, 1e-14))) at_nodes = false;
      }
    }
    d8test::Check(at_nodes && on_nodes.faces.size() == 24 && Near(sq27::SignedVolume(on_nodes), 32.0, 1e-12), "values equal to the iso value are outside: the 14 vertices sit on the neighbour nodes and the volume is the lattice star 4 h^3 = 32");
  }
  {
    const ScalarGrid ok = SampleGrid([](const Point3d& p) { return p.x; }, P(0, 0, 0), 1.0, 3, 3, 3);
    ScalarGrid thin = ok;
    thin.nx = 1;
    ScalarGrid wrong = ok;
    wrong.values.pop_back();
    ScalarGrid wrong_big = ok;
    wrong_big.values.push_back(0.0);
    ScalarGrid zero = ok;
    zero.spacing = 0.0;
    ScalarGrid neg = ok;
    neg.spacing = -1.0;
    ScalarGrid nan_spacing = ok;
    nan_spacing.spacing = std::nan("");
    ScalarGrid nan_value = ok;
    nan_value.values[4] = std::nan("");
    ScalarGrid nan_ox = ok, nan_oy = ok, nan_oz = ok;
    nan_ox.origin = P(std::nan(""), 0, 0);
    nan_oy.origin = P(0, std::nan(""), 0);
    nan_oz.origin = P(0, 0, std::nan(""));
    d8test::Check(Throws([&] { ExtractIsoSurface(thin, 0.5); }) && Throws([&] { ExtractIsoSurface(wrong, 0.5); }) && Throws([&] { ExtractIsoSurface(wrong_big, 0.5); }) && Throws([&] { ExtractIsoSurface(zero, 0.5); }) && Throws([&] { ExtractIsoSurface(neg, 0.5); }) &&
                      Throws([&] { ExtractIsoSurface(nan_spacing, 0.5); }) && Throws([&] { ExtractIsoSurface(nan_value, 0.5); }) && Throws([&] { ExtractIsoSurface(nan_ox, 0.5); }) && Throws([&] { ExtractIsoSurface(nan_oy, 0.5); }) && Throws([&] { ExtractIsoSurface(nan_oz, 0.5); }) && Throws([&] { ExtractIsoSurface(ok, std::nan("")); }),
                  "a grid with one node along an axis, a wrong value count, a zero, negative or NaN spacing, a NaN value, a NaN origin coordinate or a NaN iso value is refused");
    d8test::Check(Throws([&] { SampleGrid([](const Point3d&) { return 0.0; }, P(0, 0, 0), 1.0, 1, 3, 3); }) && Throws([&] { SampleGrid([](const Point3d&) { return 0.0; }, P(0, 0, 0), 0.0, 3, 3, 3); }) &&
                      Throws([&] { SampleGrid([](const Point3d&) { return std::nan(""); }, P(0, 0, 0), 1.0, 3, 3, 3); }) && Throws([&] { SampleGrid([](const Point3d&) { return 0.0; }, P(std::nan(""), 0, 0), 1.0, 3, 3, 3); }) &&
                      Throws([&] { SampleGrid([](const Point3d&) { return 0.0; }, P(0, 0, 0), 1.0, 410, 410, 410); }),
                  "SampleGrid refuses fewer than 2 nodes, a zero spacing, a NaN sample, a NaN origin and more than 64 million nodes (410 per axis is 68.9 million)");
  }
}

// Clause list for the iso level of an extracted mesh (row D8-GH-DENDRO-6108): a sphere field 1 - |p| at the iso levels 0.25, 0.5 and 0.75 gives (1) vertices whose distance from the origin
// lies between r - h'^2 / (8 (r - 2 h')) and r (r = 1 - iso, h' = sqrt(3) x step, the interpolation error of a concave field); (2) one closed outward mesh with V - E + F = 2; (3) a volume
// between 97 percent and 100 percent of 4/3 pi r^3; (4) halving the step cuts the volume deficit by at least 2.5 (second-order convergence); (5) the three volumes fall as the iso value
// rises (a higher iso value is a smaller body).
D8_EXTRA_TEST(Sq27IsoSurfaceOfASphereFieldAtChosenIsoLevels) {
  {
    double vol[3] = {0, 0, 0};
    const double isos[3] = {0.25, 0.5, 0.75};
    for (int k = 0; k < 3; ++k) {
      const double r = 1.0 - isos[k];
      const double h = r / 12.0;
      const int n = static_cast<int>(std::ceil(2.6 * r / h)) | 1;  // odd, so a node sits at the centre
      const double half = 0.5 * (n - 1) * h;
      const ScalarGrid g = SampleGrid([](const Point3d& p) { return 1.0 - std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }, P(-half, -half, -half), h, n, n, n);
      const FaceMesh m = ExtractIsoSurface(g, isos[k]);
      const double hp = kSqrt3 * h;
      const double bound = hp * hp / (8.0 * (r - 2 * hp));
      double below = 0, above = 0;
      MaxRadiusError(m, P(0, 0, 0), r, &below, &above);
      d8test::Check(!m.faces.empty() && above < 1e-12 && below <= bound, "sphere field: every vertex is inside the sphere of radius r and within h'^2 / (8 (r - 2 h')) of it");
      const double vsph = 4.0 / 3.0 * sq27::kPi * r * r * r;
      vol[k] = sq27::SignedVolume(m);
      d8test::Check(sq27::ClosedAndConsistent(m) && Euler(m) == 2 && Components(m) == 1, "sphere field: one closed surface, V - E + F = 2");
      d8test::Check(vol[k] < vsph && vol[k] > 0.97 * vsph, "sphere field: the enclosed volume is below the sphere's and above 97 percent of it");
      if (k == 1) {
        const double h2 = h / 2;
        const int n2 = 2 * (n - 1) + 1;
        const ScalarGrid g2 = SampleGrid([](const Point3d& p) { return 1.0 - std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }, P(-half, -half, -half), h2, n2, n2, n2);
        const FaceMesh m2 = ExtractIsoSurface(g2, isos[k]);
        const double deficit1 = vsph - vol[k];
        const double deficit2 = vsph - sq27::SignedVolume(m2);
        d8test::Check(deficit2 > 0 && deficit2 < deficit1 / 2.5, "halving the step cuts the volume deficit by more than 2.5 (second-order convergence)");
      }
    }
    d8test::Check(vol[2] > 0.0 && vol[1] < vol[0] && vol[2] < vol[1], "a higher iso value gives a smaller body: iso 0.25, 0.5, 0.75 fall in volume");
  }
}

// Clause list for the sampled grid and its smoothing (row D8-GH-DENDRO-6106): (1) SampleGrid stores node (i, j, k) at index i + nx (j + ny k) with the field value at origin + step (i, j, k)
// (checked on a 3 x 4 x 5 grid of step 0.5 at origin (1, 2, 3) for the field x + 2 y + 3 z); (2) one smoothing pass of a single 1 on a 7 x 7 x 7 grid of zeros gives 1/27 at the 27 nodes
// around it and 0 elsewhere, two passes give the product of the 1D weights (1, 2, 3, 2, 1)/9 (the centre 27/729 = 1/27 x ... = 27/729), and the sum stays 1; (3) a constant field is
// unchanged by any number of passes, even on the border; (4) a field linear in the coordinates is unchanged at the nodes at least `iterations` away from the border and changes on the border
// (by 2/3 at the border node (0,4,4) of 2x - 3y + z + 5 after one pass); (5) the border uses the nearest node: in a 3 x 3 x 3 grid with a single 27 at the corner the pass gives 8 at
// that corner, 4 on its edge neighbours (1,0,0) and (0,0,1), 2 at (1,1,0), 1 at the centre and 0 at the opposite corner; (6) zero passes return the grid unchanged, a negative count
// or a grid that does not match its size is refused; (7) smoothing removes the voxel steps: a ball of ones in a 29-node cube (radius 8 steps, iso 0.5) has surface vertices whose distance
// from their mean radius has an RMS of at least 0.15 steps; after 3 smoothing passes the RMS is less than a third of it.
D8_EXTRA_TEST(Sq27GridSamplingAndSmoothingFollowTheBoxMean) {
  {
    const ScalarGrid g = SampleGrid([](const Point3d& p) { return p.x + 2 * p.y + 3 * p.z; }, P(1, 2, 3), 0.5, 3, 4, 5);
    bool ok = g.values.size() == 60 && g.nx == 3 && g.ny == 4 && g.nz == 5;
    for (int k = 0; k < 5; ++k)
      for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 3; ++i) {
          const double want = (1 + 0.5 * i) + 2 * (2 + 0.5 * j) + 3 * (3 + 0.5 * k);
          if (!Near(g.values[static_cast<size_t>(i + 3 * (j + 4 * k))], want, 1e-13) || !Near(g.At(i, j, k), want, 1e-13)) ok = false;
          const Point3d q = g.PointAt(i, j, k);
          if (!Near(q.x, 1 + 0.5 * i, 1e-15) || !Near(q.y, 2 + 0.5 * j, 1e-15) || !Near(q.z, 3 + 0.5 * k, 1e-15)) ok = false;
        }
    d8test::Check(ok, "SampleGrid: node (i, j, k) is at origin + step (i, j, k), stored at i + nx (j + ny k)");
  }
  ScalarGrid delta;
  delta.origin = P(0, 0, 0);
  delta.spacing = 1.0;
  delta.nx = delta.ny = delta.nz = 7;
  delta.values.assign(343, 0.0);
  delta.values[3 + 7 * (3 + 7 * 3)] = 1.0;
  {
    const ScalarGrid s1 = SmoothGrid(delta, 1);
    bool ok = true;
    double sum = 0.0;
    for (int k = 0; k < 7; ++k)
      for (int j = 0; j < 7; ++j)
        for (int i = 0; i < 7; ++i) {
          const bool near_centre = std::abs(i - 3) <= 1 && std::abs(j - 3) <= 1 && std::abs(k - 3) <= 1;
          const double want = near_centre ? 1.0 / 27.0 : 0.0;
          if (!Near(s1.At(i, j, k), want, 1e-15)) ok = false;
          sum += s1.At(i, j, k);
        }
    d8test::Check(ok && Near(sum, 1.0, 1e-13), "one pass of a single 1: 1/27 at the 27 nodes around it, 0 elsewhere, sum 1");
    const ScalarGrid s2 = SmoothGrid(delta, 2);
    const double w[5] = {1.0 / 9, 2.0 / 9, 3.0 / 9, 2.0 / 9, 1.0 / 9};
    bool ok2 = true;
    double sum2 = 0.0;
    for (int k = 0; k < 7; ++k)
      for (int j = 0; j < 7; ++j)
        for (int i = 0; i < 7; ++i) {
          const int di = i - 3, dj = j - 3, dk = k - 3;
          const double want = (std::abs(di) <= 2 && std::abs(dj) <= 2 && std::abs(dk) <= 2) ? w[di + 2] * w[dj + 2] * w[dk + 2] : 0.0;
          if (!Near(s2.At(i, j, k), want, 1e-15)) ok2 = false;
          sum2 += s2.At(i, j, k);
        }
    d8test::Check(ok2 && Near(sum2, 1.0, 1e-13) && Near(s2.At(3, 3, 3), 27.0 / 729.0, 1e-15), "two passes: the product of the 1D weights (1,2,3,2,1)/9, centre 27/729");
    const ScalarGrid s0 = SmoothGrid(delta, 0);
    d8test::Check(s0.values == delta.values && s0.nx == 7 && Near(s0.spacing, 1.0, 0) && Near(s0.origin.x, 0.0, 0), "zero passes return the grid unchanged");
  }
  {
    ScalarGrid c = SampleGrid([](const Point3d&) { return 2.5; }, P(0, 0, 0), 1.0, 4, 5, 6);
    const ScalarGrid s = SmoothGrid(c, 3);
    bool ok = true;
    for (const double v : s.values) {
      if (!Near(v, 2.5, 1e-13)) ok = false;
    }
    d8test::Check(ok && s.nx == 4 && s.ny == 5 && s.nz == 6, "a constant field is unchanged, borders included");
    const ScalarGrid lin = SampleGrid([](const Point3d& p) { return 2 * p.x - 3 * p.y + p.z + 5; }, P(0, 0, 0), 1.0, 9, 9, 9);
    const ScalarGrid sl = SmoothGrid(lin, 2);
    bool inner = true, border_changed = false;
    for (int k = 0; k < 9; ++k)
      for (int j = 0; j < 9; ++j)
        for (int i = 0; i < 9; ++i) {
          const bool deep = i >= 2 && i <= 6 && j >= 2 && j <= 6 && k >= 2 && k <= 6;
          if (deep && !Near(sl.At(i, j, k), lin.At(i, j, k), 1e-12)) inner = false;
          if (i == 0 && j == 4 && k == 4 && std::abs(sl.At(i, j, k) - lin.At(i, j, k)) > 0.5) border_changed = true;
        }
    d8test::Check(inner && border_changed, "a linear field is unchanged at least 2 nodes inside the border after 2 passes and changes on the border");
    const ScalarGrid one = SmoothGrid(lin, 1);
    d8test::Check(Near(one.At(0, 4, 4), lin.At(0, 4, 4) + 2.0 / 3.0, 1e-12) && Near(one.At(8, 4, 4), lin.At(8, 4, 4) - 2.0 / 3.0, 1e-12), "one pass at the border node (0,4,4) of 2x - 3y + z + 5: the clamped neighbours average x to 1/3, a change of 2/3");
  }
  {
    ScalarGrid g;
    g.origin = P(0, 0, 0);
    g.spacing = 1.0;
    g.nx = g.ny = g.nz = 3;
    g.values.assign(27, 0.0);
    g.values[0] = 27.0;
    const ScalarGrid s = SmoothGrid(g, 1);
    d8test::Check(Near(s.At(0, 0, 0), 8.0, 1e-13) && Near(s.At(1, 0, 0), 4.0, 1e-13) && Near(s.At(0, 0, 1), 4.0, 1e-13) && Near(s.At(0, 1, 0), 4.0, 1e-13) && Near(s.At(1, 1, 0), 2.0, 1e-13) && Near(s.At(1, 1, 1), 1.0, 1e-13) && Near(s.At(2, 2, 2), 0.0, 1e-13) && Near(s.At(2, 1, 1), 0.0, 1e-13),
                  "the border uses the nearest node: 8 at the corner (2 x 2 x 2 clamped copies), 4 on its edge neighbours, 2 at (1,1,0), 1 at the centre, 0 at the far corner");
    ScalarGrid bad = g;
    bad.values.pop_back();
    d8test::Check(Throws([&] { SmoothGrid(g, -1); }) && Throws([&] { SmoothGrid(bad, 1); }), "a negative pass count and a grid that does not match its size are refused");
  }
  {
    const int n = 29;
    const double centre = 14.0;
    ScalarGrid ball = SampleGrid([&](const Point3d& p) { return std::sqrt((p.x - centre) * (p.x - centre) + (p.y - centre) * (p.y - centre) + (p.z - centre) * (p.z - centre)) <= 8.0 ? 1.0 : 0.0; }, P(0, 0, 0), 1.0, n, n, n);
    const auto rms = [&](const ScalarGrid& g) {
      const FaceMesh m = ExtractIsoSurface(g, 0.5);
      double mean = 0.0;
      for (const Point3d& p : m.vertices) mean += sq27::Dist(p, P(centre, centre, centre));
      mean /= static_cast<double>(m.vertices.size());
      double s = 0.0;
      for (const Point3d& p : m.vertices) {
        const double d = sq27::Dist(p, P(centre, centre, centre)) - mean;
        s += d * d;
      }
      return std::sqrt(s / static_cast<double>(m.vertices.size()));
    };
    const double raw = rms(ball);
    const double smooth = rms(SmoothGrid(ball, 3));
    d8test::Check(raw >= 0.15, "the voxel ball's surface is rough: RMS radial deviation of at least 0.15 steps");
    d8test::Check(smooth < raw / 3.0, "three smoothing passes cut the RMS radial deviation to under a third");
  }
}

// Clause list for the metaball mesh from point charges (row D8-GH-COCOON-7101): (1) the field of a charge is strength x (1 - (d / radius)^2)^3 for d < radius and 0 beyond, charges add;
// (2) one charge (strength 2, radius 1.5, iso 1) gives a closed outward surface (V - E + F = 2, one piece) whose vertices lie at the closed-form radius r* = R sqrt(1 - (iso/s)^(1/3))
// = 0.6813 (within 1.5 x (h'^2/8) x 12 s / R^2 / |f'(r*)| of it), the enclosed volume is within 3 percent of 4/3 pi r*^3 and the deficit shrinks by more than 2.5 when the cell is halved;
// (3) two equal charges (strength 3, radius 1, iso 1) at +-d/2 on the x axis join into one piece (V - E + F = 2) for d = 1.2 and stay two pieces (V - E + F = 4) for d = 1.5, the switch
// being where the field at the midpoint 2 s (1 - d^2/4)^3 crosses the iso value (d = 1.3412); (4) the mesh agrees with the field: of random points whose field differs from the iso value by
// more than the interpolation margin, every one is inside the mesh (ray parity) exactly when its field is above the iso value, for both cases; (5) the lattice covers the charges plus a
// cell: the mesh stays inside the spheres of influence; (6) no charge, no positive charge, a radius that is zero, negative or NaN, a strength that is NaN, an iso or cell that is zero,
// negative or NaN, and a lattice of more than 64 million nodes are refused with std::invalid_argument.
D8_EXTRA_TEST(Sq27MetaballMeshFollowsTheChargeFieldAndTheClosedFormRadius) {
  {
    const std::vector<MetaCharge> a = {MetaCharge{P(0, 0, 0), 2.0, 5.0}, MetaCharge{P(1, 0, 0), 1.0, 2.0}};
    d8test::Check(Near(MetaballField(a, P(0, 0, 0)), 5.0, 1e-15), "field at the origin: 5 from the first charge, 0 from the second (distance = its radius)");
    d8test::Check(Near(MetaballField(a, P(1, 0, 0)), 5.0 * std::pow(1.0 - 0.25, 3.0) + 2.0, 1e-14), "field at (1,0,0): 5 (1 - 1/4)^3 + 2");
    d8test::Check(Near(MetaballField(a, P(1.5, 0, 0)), 5.0 * std::pow(1.0 - 0.5625, 3.0) + 2.0 * std::pow(1.0 - 0.25, 3.0), 1e-14), "field at (1.5,0,0): both charges add");
    d8test::Check(MetaballField(a, P(2, 0, 0)) == 0.0 && MetaballField(a, P(2.5, 0, 0)) == 0.0 && MetaballField(a, P(0, 3, 0)) == 0.0, "field at a distance of the radius or more from a charge is 0 for it");
    d8test::Check(MetaballField(std::vector<MetaCharge>{MetaCharge{P(0, 0, 0), 1.0, -2.0}}, P(0, 0, 0)) == -2.0, "a negative strength gives a negative field");
  }
  {
    const double s = 2.0, R = 1.5, iso = 1.0;
    const double rstar = R * std::sqrt(1.0 - std::cbrt(iso / s));
    const std::vector<MetaCharge> one = {MetaCharge{P(0, 0, 0), R, s}};
    double deficits[2];
    const double cells[2] = {0.07, 0.035};
    for (int k = 0; k < 2; ++k) {
      const FaceMesh m = MetaballMesh(one, iso, cells[k]);
      const double hp = kSqrt3 * cells[k];
      const double fprime = 6.0 * s * rstar / (R * R) * std::pow(1.0 - rstar * rstar / (R * R), 2.0);
      const double bound = 1.5 * (hp * hp / 8.0) * (12.0 * s / (R * R)) / fprime;
      double below = 0, above = 0;
      const double err = MaxRadiusError(m, P(0, 0, 0), rstar, &below, &above);
      const double vsph = 4.0 / 3.0 * sq27::kPi * rstar * rstar * rstar;
      const double v = sq27::SignedVolume(m);
      d8test::Check(!m.faces.empty() && err <= bound, "one charge: every vertex is at the closed-form radius within the interpolation bound");
      d8test::Check(sq27::ClosedAndConsistent(m) && Euler(m) == 2 && Components(m) == 1 && v > 0.0, "one charge: one closed outward surface, V - E + F = 2");
      d8test::Check(Near(v, vsph, 0.03 * vsph), "one charge: the volume is within 3 percent of 4/3 pi r*^3");
      deficits[k] = std::abs(vsph - v);
      d8test::Check(Near(rstar, 0.68130, 1e-5), "closed-form radius R sqrt(1 - (iso/s)^(1/3)) = 0.6813");
    }
    d8test::Check(deficits[1] < deficits[0] / 2.5, "halving the cell cuts the volume error by more than 2.5");
    d8test::Check(Throws([&] { MetaballMesh(one, 1.0, 0.0); }), "a zero cell is refused");
  }
  {
    const double s = 3.0, R = 1.0, iso = 1.0;
    const double dstar = 2.0 * R * std::sqrt(1.0 - std::cbrt(iso / (2.0 * s)));
    d8test::Check(Near(dstar, 1.3412, 1e-4), "merge distance d* = 2 R sqrt(1 - (iso / (2 s))^(1/3)) = 1.3412");
    for (int k = 0; k < 2; ++k) {
      const double d = k == 0 ? 1.2 : 1.5;
      const std::vector<MetaCharge> two = {MetaCharge{P(-d / 2, 0, 0), R, s}, MetaCharge{P(d / 2, 0, 0), R, s}};
      const double cell = 0.045;
      const FaceMesh m = MetaballMesh(two, iso, cell);
      const double mid = 2.0 * s * std::pow(1.0 - d * d / 4.0, 3.0);
      d8test::Check((mid > iso) == (k == 0), "the field at the midpoint decides: above the iso value at d = 1.2, below at d = 1.5");
      d8test::Check(Components(m) == (k == 0 ? 1 : 2) && Euler(m) == (k == 0 ? 2 : 4) && sq27::ClosedAndConsistent(m), "two charges: one piece for d = 1.2 (V - E + F = 2), two pieces for d = 1.5 (V - E + F = 4)");
      const double hp = kSqrt3 * cell;
      const double margin = hp * hp * (12.0 * (s + s) / (R * R)) / 2.0;
      int tested = 0, wrong = 0, inside = 0;
      ParityAgainstField(m, two, iso, margin, 1.6, 900, &tested, &wrong, &inside);
      d8test::Check(tested >= 150 && wrong == 0 && inside >= 20 && tested - inside >= 20, "random points: inside the mesh exactly when the field is above the iso value (and enough of both kinds were tested)");
    }
  }
  {
    const std::vector<MetaCharge> one = {MetaCharge{P(0, 0, 0), 2.0, 1.0}};
    const FaceMesh m = MetaballMesh(one, 0.1, 0.1);
    double ext = 0.0;
    for (const Point3d& p : m.vertices) ext = std::max(ext, std::max(std::abs(p.x), std::max(std::abs(p.y), std::abs(p.z))));
    const double rstar = 2.0 * std::sqrt(1.0 - std::cbrt(0.1));
    d8test::Check(ext <= 2.0 + 0.1 && Near(ext, rstar, 0.04), "the surface stays inside the lattice (the sphere of influence plus a cell) and reaches the closed-form radius");
    {
      // a tiny iso value puts the surface against the sphere of influence (iso 1e-6, radius 1): the lattice has to reach the whole way to its edge on every side
      const std::vector<MetaCharge> edge = {MetaCharge{P(0, 0, 0), 1.0, 1.0}};
      const FaceMesh me = MetaballMesh(edge, 1e-6, 0.05);
      const double ve = sq27::SignedVolume(me);
      double lo = 1e9, hi = -1e9;
      for (const Point3d& p : me.vertices) {
        lo = std::min(lo, p.x);
        hi = std::max(hi, p.x);
      }
      // every lattice node of the ball above the iso value is enclosed (the nodes within 0.9 of the centre fill a ball of volume 4/3 pi 0.85^3 = 2.57 at least) and nothing can lie
      // outside the lattice [-1, 1]^3 (volume 8)
      d8test::Check(!me.faces.empty() && sq27::ClosedAndConsistent(me) && Euler(me) == 2 && Components(me) == 1 && ve > 2.5 && ve < 8.0 && lo < -0.97 && hi > 0.97,
                    "an iso value of 1e-6 puts the surface against the sphere of influence: one closed surface that reaches out to +-0.97 on both sides, volume between 2.5 and the lattice's 8");
    }
    const std::vector<MetaCharge> none;
    const std::vector<MetaCharge> neg = {MetaCharge{P(0, 0, 0), 1.0, -1.0}};
    const std::vector<MetaCharge> zero_r = {MetaCharge{P(0, 0, 0), 0.0, 1.0}};
    const std::vector<MetaCharge> neg_r = {MetaCharge{P(0, 0, 0), -1.0, 1.0}};
    const std::vector<MetaCharge> nan_r = {MetaCharge{P(0, 0, 0), std::nan(""), 1.0}};
    const std::vector<MetaCharge> nan_s = {MetaCharge{P(0, 0, 0), 1.0, std::nan("")}};
    const std::vector<MetaCharge> good = {MetaCharge{P(0, 0, 0), 1.0, 1.0}};
    d8test::Check(Throws([&] { MetaballMesh(none, 0.5, 0.1); }) && Throws([&] { MetaballMesh(neg, 0.5, 0.1); }) && Throws([&] { MetaballMesh(zero_r, 0.5, 0.1); }) && Throws([&] { MetaballMesh(neg_r, 0.5, 0.1); }) && Throws([&] { MetaballMesh(nan_r, 0.5, 0.1); }) && Throws([&] { MetaballMesh(nan_s, 0.5, 0.1); }),
                  "no charge, no positive charge, a zero, negative or NaN radius and a NaN strength are refused");
    d8test::Check(Throws([&] { MetaballMesh(good, 0.0, 0.1); }) && Throws([&] { MetaballMesh(good, -0.5, 0.1); }) && Throws([&] { MetaballMesh(good, std::nan(""), 0.1); }) && Throws([&] { MetaballMesh(good, 0.5, -0.1); }) && Throws([&] { MetaballMesh(good, 0.5, std::nan("")); }) && Throws([&] { MetaballMesh(good, 0.5, 0.0001); }),
                  "an iso value or cell that is zero, negative or NaN, and a lattice of more than 64 million nodes (cell 0.0001), are refused");
    d8test::Check(!MetaballMesh(good, 0.5, 0.1).faces.empty() && MetaballMesh(good, 1.5, 0.1).faces.empty(), "an iso value above the largest field value (the charge's strength) gives an empty mesh");
  }
}

// Clause list for negative charges (row D8-GH-COCOON-7104): (1) a negative charge removes material: a charge of strength 3 and radius 2 at the origin with a charge of strength -2 and radius 1
// at (0.9, 0, 0) (iso 1, cell 0.07) gives a closed outward surface, the point (1.05, 0, 0) (field 1.1403 - 1.868 < 1) is outside, the point (-1, 0, 0) (field 1.2656) is inside, and of random
// points whose field differs from the iso value by the interpolation margin every one is inside the mesh exactly when the field is above the iso value; (2) the volume is less than that of
// the positive charge alone by more than 5 percent and agrees within 4 percent with a separate integration of the indicator (field above iso) on a 0.05 lattice; (3) a negative charge
// whose sphere of influence is far from the surface (centre (-6, -6.03, -6.01)) changes nothing: the same vertices; (4) the mesh with the carving charge has a different lattice only through the
// positive charges: the lattice does not grow with a negative charge placed outside the positive charge's sphere of influence; (5) with the negative charge's strength raised to -6 the cavity
// is deeper: the volume falls further.
D8_EXTRA_TEST(Sq27MetaballNegativeChargeCarvesAVoid) {
  const double iso = 1.0, cell = 0.07;
  const std::vector<MetaCharge> positive = {MetaCharge{P(0, 0, 0), 2.0, 3.0}};
  const std::vector<MetaCharge> carved = {MetaCharge{P(0, 0, 0), 2.0, 3.0}, MetaCharge{P(0.9, 0, 0), 1.0, -2.0}};
  const FaceMesh mp = MetaballMesh(positive, iso, cell);
  const FaceMesh mc = MetaballMesh(carved, iso, cell);
  d8test::Check(!mc.faces.empty() && sq27::ClosedAndConsistent(mc) && sq27::SignedVolume(mc) > 0.0, "carved blob: a closed outward surface");
  d8test::Check(Near(RefField(carved, 1.05, 0, 0), 1.1403 - 1.868, 2e-3) && !InsideByParity(mc, P(1.05, 0, 0)), "the point (1.05,0,0) (field below 0 here) is outside the carved blob");
  d8test::Check(Near(RefField(carved, -1.0, 0, 0), 1.2656, 1e-3) && InsideByParity(mc, P(-1.0, 0, 0)), "the point (-1,0,0) (field 1.2656) is inside the carved blob");
  d8test::Check(InsideByParity(mp, P(1.05, 0, 0)), "without the negative charge the point (1.05,0,0) is inside (the surface is at radius 1.1076)");
  {
    const double hp = kSqrt3 * cell;
    const double margin = hp * hp * (12.0 * (3.0 / 4.0 + 2.0 / 1.0)) / 2.0;
    int tested = 0, wrong = 0, inside = 0;
    ParityAgainstField(mc, carved, iso, margin, 2.0, 900, &tested, &wrong, &inside);
    d8test::Check(tested >= 150 && wrong == 0 && inside >= 15 && tested - inside >= 50, "carved blob: random points are inside exactly when the field is above the iso value");
  }
  {
    // separate integration of the indicator on a 0.05 lattice over [-2.2, 2.2]^3 (cell centres)
    const double h = 0.05;
    const int n = 88;
    double count = 0.0, count_pos = 0.0;
    for (int k = 0; k < n; ++k)
      for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
          const double x = -2.2 + (i + 0.5) * h, y = -2.2 + (j + 0.5) * h, z = -2.2 + (k + 0.5) * h;
          if (RefField(carved, x, y, z) > iso) count += 1.0;
          if (RefField(positive, x, y, z) > iso) count_pos += 1.0;
        }
    const double vref = count * h * h * h;
    const double vref_pos = count_pos * h * h * h;
    const double vc = sq27::SignedVolume(mc);
    const double vp = sq27::SignedVolume(mp);
    d8test::Check(Near(vc, vref, 0.04 * vref) && Near(vp, vref_pos, 0.04 * vref_pos), "the volumes agree within 4 percent with a separate integration of the indicator (field above iso)");
    d8test::Check(vc < 0.95 * vp, "the carved blob has less than 95 percent of the volume of the positive charge alone");
  }
  {
    const std::vector<MetaCharge> far_neg = {MetaCharge{P(0, 0, 0), 2.0, 3.0}, MetaCharge{P(-6, -6.03, -6.01), 1.0, -2.0}};
    const FaceMesh mf = MetaballMesh(far_neg, iso, cell);
    bool same = mf.vertices.size() == mp.vertices.size() && mf.faces == mp.faces;
    for (size_t i = 0; same && i < mf.vertices.size(); ++i) {
      if (sq27::Dist(mf.vertices[i], mp.vertices[i]) > 1e-12) same = false;
    }
    d8test::Check(same, "a negative charge far outside the blob (at (-6, -6.03, -6.01)) changes nothing and does not move or enlarge the lattice");
    const std::vector<MetaCharge> deeper = {MetaCharge{P(0, 0, 0), 2.0, 3.0}, MetaCharge{P(0.9, 0, 0), 1.0, -6.0}};
    const FaceMesh md = MetaballMesh(deeper, iso, cell);
    d8test::Check(sq27::SignedVolume(md) < sq27::SignedVolume(mc) && sq27::SignedVolume(md) > 0.0, "a stronger negative charge carves a deeper cavity: the volume falls further");
  }
}

// Clause list for tuning the iso value and each charge's radius and strength (row D8-GH-COCOON-7107): (1) for one charge off-centre at (1, 2, 3) the vertices lie at the closed-form radius
// r* = R sqrt(1 - (iso/s)^(1/3)) for four settings (s, R, iso) = (1, 1, 0.5): 0.4542, (2, 1, 0.5): 0.6083, (1, 2, 0.5): 0.9084, (1, 1, 0.25): 0.5 sqrt(...) = 0.6083, within 1.5 x (h'^2/8) x 12 s /
// R^2 / |f'(r*)| and the same bound inside as outside; (2) raising the strength and the iso value together by the same factor changes nothing: (s, iso) = (2, 0.5) and (1, 0.25) give the same
// vertices to 1e-9; (3) doubling the radius, the cell and the offset scales the mesh by 2: vertices of (R = 2, cell 0.1, centre (2,4,6)) equal twice those of (R = 1, cell 0.05, centre (1,2,3))
// to 1e-9; (4) two separate charges with their own radius and strength ((1, 1) at the origin and (3, 2) at (5,0,0), iso 0.5) give two closed pieces (V - E + F = 4) at their own radii 0.4542
// and 1.3412 with volumes in the ratio of the cubes of the radii; (5) more strength gives a bigger body, a higher iso value a smaller one, a larger radius a bigger one (volumes of the settings
// in the order of their closed-form r*); (6) an iso value at or above the strength gives an empty mesh (the charge never exceeds s).
D8_EXTRA_TEST(Sq27MetaballTuningMatchesTheClosedFormRadii) {
  struct Setting {
    double s, R, iso;
  };
  const Setting settings[4] = {{1.0, 1.0, 0.5}, {2.0, 1.0, 0.5}, {1.0, 2.0, 0.5}, {1.0, 1.0, 0.25}};
  double volumes[4];
  for (int k = 0; k < 4; ++k) {
    const Setting st = settings[k];
    const double cell = 0.04 * st.R;
    const Point3d centre(1, 2, 3);
    const std::vector<MetaCharge> one = {MetaCharge{centre, st.R, st.s}};
    const FaceMesh m = MetaballMesh(one, st.iso, cell);
    const double rstar = st.R * std::sqrt(1.0 - std::cbrt(st.iso / st.s));
    const double hp = kSqrt3 * cell;
    const double fprime = 6.0 * st.s * rstar / (st.R * st.R) * std::pow(1.0 - rstar * rstar / (st.R * st.R), 2.0);
    const double bound = 1.5 * (hp * hp / 8.0) * (12.0 * st.s / (st.R * st.R)) / fprime;
    double below = 0, above = 0;
    const double err = MaxRadiusError(m, centre, rstar, &below, &above);
    d8test::Check(!m.faces.empty() && err <= bound && sq27::ClosedAndConsistent(m) && Euler(m) == 2, "tuned charge: closed surface at the closed-form radius R sqrt(1 - (iso/s)^(1/3)) within the interpolation bound");
    volumes[k] = sq27::SignedVolume(m);
    d8test::Check(Near(volumes[k] / (4.0 / 3.0 * sq27::kPi * rstar * rstar * rstar), 1.0, 0.04), "tuned charge: the enclosed volume is within 4 percent of 4/3 pi r*^3");
    if (k == 0) d8test::Check(Near(rstar, 0.45420, 1e-4), "closed-form radius for (s, R, iso) = (1, 1, 0.5) is 0.4542");
    if (k == 1) d8test::Check(Near(rstar, 0.60833, 1e-4), "closed-form radius for (2, 1, 0.5) is 0.6083");
    if (k == 2) d8test::Check(Near(rstar, 0.90840, 2e-4), "closed-form radius for (1, 2, 0.5) is 0.9084");
    if (k == 3) d8test::Check(Near(rstar, 0.60833, 1e-4), "closed-form radius for (1, 1, 0.25) is 0.6083, the same as (2, 1, 0.5)");
  }
  {
    // two separate charges with their own radius and strength: (s, R) = (1, 1) at the origin and (3, 2) at (5, 0, 0), iso 0.5: two pieces, each at its own closed-form radius
    // R sqrt(1 - (iso/s)^(1/3)): 0.4542 about the first centre and 2 sqrt(1 - (1/6)^(1/3)) = 1.3412 about the second
    const double cell = 0.05;
    const std::vector<MetaCharge> two = {MetaCharge{P(0, 0, 0), 1.0, 1.0}, MetaCharge{P(5, 0, 0), 2.0, 3.0}};
    const FaceMesh m = MetaballMesh(two, 0.5, cell);
    FaceMesh left, right;
    std::vector<int> map(m.vertices.size(), -1);
    for (const auto& f : m.faces) {
      FaceMesh& dst = m.vertices[static_cast<size_t>(f[0])].x < 2.5 ? left : right;
      std::vector<int> g;
      for (const int v : f) {
        dst.vertices.push_back(m.vertices[static_cast<size_t>(v)]);
        g.push_back(static_cast<int>(dst.vertices.size()) - 1);
      }
      dst.faces.push_back(g);
    }
    const double ra = 1.0 * std::sqrt(1.0 - std::cbrt(0.5 / 1.0)), rb = 2.0 * std::sqrt(1.0 - std::cbrt(0.5 / 3.0));
    double below_a = 0, above_a = 0, below_b = 0, above_b = 0;
    MaxRadiusError(left, P(0, 0, 0), ra, &below_a, &above_a);
    MaxRadiusError(right, P(5, 0, 0), rb, &below_b, &above_b);
    const double hp = kSqrt3 * cell;
    const double fa = 6.0 * 1.0 * ra / 1.0 * std::pow(1.0 - ra * ra, 2.0);
    const double fb = 6.0 * 3.0 * rb / 4.0 * std::pow(1.0 - rb * rb / 4.0, 2.0);
    const double bound_a = 1.5 * (hp * hp / 8.0) * 12.0 / fa, bound_b = 1.5 * (hp * hp / 8.0) * (12.0 * 3.0 / 4.0) / fb;
    d8test::Check(Components(m) == 2 && Euler(m) == 4 && sq27::ClosedAndConsistent(m) && !left.faces.empty() && !right.faces.empty(), "two separate charges give two closed pieces (V - E + F = 4)");
    d8test::Check(Near(ra, 0.45420, 1e-4) && Near(rb, 1.34116, 1e-4) && std::max(below_a, above_a) <= bound_a && std::max(below_b, above_b) <= bound_b,
                  "each piece sits at its own charge's closed-form radius (0.4542 and 1.3412) within the interpolation bound");
    d8test::Check(Near(sq27::SignedVolume(right) / sq27::SignedVolume(left), (rb * rb * rb) / (ra * ra * ra), 0.06 * (rb * rb * rb) / (ra * ra * ra)), "the volumes are in the ratio of the cubes of the radii within 6 percent");
  }
  {
    const FaceMesh a = MetaballMesh({MetaCharge{P(1, 2, 3), 1.0, 2.0}}, 0.5, 0.06);
    const FaceMesh b = MetaballMesh({MetaCharge{P(1, 2, 3), 1.0, 1.0}}, 0.25, 0.06);
    bool same = a.vertices.size() == b.vertices.size() && a.faces == b.faces;
    for (size_t i = 0; same && i < a.vertices.size(); ++i) {
      if (sq27::Dist(a.vertices[i], b.vertices[i]) > 1e-9) same = false;
    }
    d8test::Check(same && !a.faces.empty(), "strength and iso value scaled together give the same mesh");
    const FaceMesh c1 = MetaballMesh({MetaCharge{P(1, 2, 3), 1.0, 1.0}}, 0.5, 0.05);
    const FaceMesh c2 = MetaballMesh({MetaCharge{P(2, 4, 6), 2.0, 1.0}}, 0.5, 0.1);
    bool scaled = c1.vertices.size() == c2.vertices.size() && c1.faces == c2.faces && !c1.faces.empty();
    for (size_t i = 0; scaled && i < c1.vertices.size(); ++i) {
      if (sq27::Dist(P(2 * c1.vertices[i].x, 2 * c1.vertices[i].y, 2 * c1.vertices[i].z), c2.vertices[i]) > 1e-9) scaled = false;
    }
    d8test::Check(scaled, "doubling radius, cell and centre doubles the mesh");
  }
  {
    const double v_base = volumes[0], v_strong = volumes[1], v_wide = volumes[2], v_low_iso = volumes[3];
    d8test::Check(v_strong > v_base && v_wide > v_base && v_low_iso > v_base && v_wide > v_strong, "more strength, a larger radius or a lower iso value all give a bigger body; the doubled radius gives the biggest");
    const std::vector<MetaCharge> one = {MetaCharge{P(0, 0, 0), 1.0, 1.0}};
    d8test::Check(MetaballMesh(one, 1.0, 0.1).faces.empty() && MetaballMesh(one, 2.0, 0.1).faces.empty() && !MetaballMesh(one, 0.99, 0.05).faces.empty(), "an iso value at or above the strength gives an empty mesh, just below it a tiny body");
  }
}
