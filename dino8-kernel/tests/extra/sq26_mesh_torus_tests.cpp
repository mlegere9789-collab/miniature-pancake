// SQ26 mesh squad: the torus solid of dino8/kernel/mesh_sq26.h (ring torus from a torus radius or diameter and a tube radius or diameter; a negative torus radius gives a
// football). Expected values are closed forms written out below: exact polyhedron volumes and areas of the revolved tube polygon, and the analytic solids they approximate.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq26.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq10::kPi;
using sq10::Near;

template <typename F>
bool Refuses(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}

// Signed volume by the divergence theorem from the face list (independent of Mesh::Volume).
double TripleVolume(const Mesh& m) {
  double v = 0;
  const ON_Mesh& r = m.raw();
  for (int f = 0; f < r.m_F.Count(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    const int n = q.IsQuad() ? 4 : 3;
    const ON_3fPoint& a = r.m_V[q.vi[0]];
    for (int i = 1; i + 1 < n; ++i) {
      const ON_3fPoint& b = r.m_V[q.vi[i]];
      const ON_3fPoint& c = r.m_V[q.vi[i + 1]];
      v += (double(a.x) * (double(b.y) * c.z - double(b.z) * c.y) - double(a.y) * (double(b.x) * c.z - double(b.z) * c.x) + double(a.z) * (double(b.x) * c.y - double(b.y) * c.x)) / 6.0;
    }
  }
  return v;
}

double TripleArea(const Mesh& m) {
  double s = 0;
  const ON_Mesh& r = m.raw();
  for (int f = 0; f < r.m_F.Count(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    const int n = q.IsQuad() ? 4 : 3;
    const ON_3fPoint& a = r.m_V[q.vi[0]];
    for (int i = 1; i + 1 < n; ++i) {
      const ON_3fPoint& b = r.m_V[q.vi[i]];
      const ON_3fPoint& c = r.m_V[q.vi[i + 1]];
      const double ux = double(b.x) - a.x, uy = double(b.y) - a.y, uz = double(b.z) - a.z, vx = double(c.x) - a.x, vy = double(c.y) - a.y, vz = double(c.z) - a.z;
      const double cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
      s += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
    }
  }
  return s;
}

// Exact volume and area of the polyhedron that turns the polyline (x_i, y_i) (x = distance from the axis, y = position along it) about the axis in M equal steps with
// chords between the steps. A wedge of angle alpha = 2 pi / M of a frustum between two profile points has the volume sin(alpha)/2 x |dy| (x1^2 + x1 x2 + x2^2) / 3 and the
// planar trapezoid of the wall the area (x1 + x2) sin(alpha / 2) sqrt(dx^2 cos^2(alpha / 2) + dy^2); both are summed over the profile and over the M steps.
void PolyhedronOfRevolution(const std::vector<std::pair<double, double>>& pr, int steps, bool closed_loop, double* volume, double* area) {
  const double alpha = 2 * kPi / steps;
  double vol = 0, ar = 0;
  const size_t n = pr.size();
  const size_t edges = closed_loop ? n : n - 1;
  for (size_t i = 0; i < edges; ++i) {
    const auto& p = pr[i];
    const auto& q = pr[(i + 1) % n];
    const double dy = q.second - p.second, dx = q.first - p.first;
    vol += steps * 0.5 * std::sin(alpha) * dy * (p.first * p.first + p.first * q.first + q.first * q.first) / 3.0;
    ar += steps * (p.first + q.first) * std::sin(alpha / 2) * std::sqrt(dx * dx * std::cos(alpha / 2) * std::cos(alpha / 2) + dy * dy);
  }
  *volume = std::fabs(vol);
  *area = ar;
}
}  // namespace

// Clause list: (1) a positive torus radius R and tube radius r give the ring torus: closed manifold, outward, volume and area equal to the exact polyhedron values of the
// revolved 24-gon and within 2 percent of 2 pi^2 R r^2 and 0.5 percent of 4 pi^2 R r (R = 10, r = 2 gives 789.57 for both); (2) a diameter is twice a radius for both the
// torus and the tube (every combination gives the mesh of R = 10, r = 2); (3) the centre and the axis place the solid (mean of the vertices at the centre, every vertex at the
// distance R +- r from the axis in the ring case); (4) a negative torus radius gives the football: pointed at both ends on the axis at +- h = sqrt(r^2 - R^2) from the centre,
// widest r - |R| at the middle, closed, outward, volume equal to the exact polyhedron value of the revolved arc and within 0.5 percent of
// pi [2h (r^2 + c^2) - 2h^3 / 3 - 2c (h c + r^2 asin(h/r))]; (5) negative controls: a negative radius with the tube too small for it, a zero radius, a ring torus whose tube is as
// large as the radius, a tube that is zero or negative, a non-finite size and a zero axis are refused, and the football differs from the ring torus of the same two sizes.
D8_EXTRA_TEST(Sq26MeshTorusSolidMakesTheRingTorusAndTheFootball) {
  const Point3d origin(0, 0, 0);
  const Vector3d z(0, 0, 1);
  {
    const int M = 96, m = 24;
    const Mesh t = MakeTorusSolid(origin, z, 10.0, false, 2.0, false, M, m);
    std::vector<std::pair<double, double>> pr;
    for (int j = 0; j < m; ++j) pr.push_back({10.0 + 2.0 * std::cos(2 * kPi * j / m), 2.0 * std::sin(2 * kPi * j / m)});
    double ev = 0, ea = 0;
    PolyhedronOfRevolution(pr, M, true, &ev, &ea);
    d8test::Check(t.IsClosedManifold(), "torus R = 10, r = 2: a closed manifold");
    d8test::Check(Near(TripleVolume(t), ev, 1e-3 * 1e-0) && TripleVolume(t) > 0, "torus R = 10, r = 2: outward, volume equals the exact polyhedron of the revolved 24-gon (96 steps)");
    d8test::Check(Near(TripleArea(t), ea, 5e-3), "torus R = 10, r = 2: area equals the exact polyhedron value");
    // the 24-gon tube has the area fraction (24 / 2 pi) sin(2 pi / 24) = 0.98862 of the circle and 96 steps round the axis lose another 0.07 percent, so 2 percent is a safe closeness bound
    d8test::Check(Near(TripleVolume(t) / (2 * kPi * kPi * 10.0 * 4.0), 1.0, 2e-2), "torus R = 10, r = 2: volume within 2 percent of 2 pi^2 R r^2 = 789.57");
    d8test::Check(Near(TripleArea(t) / (4 * kPi * kPi * 20.0), 1.0, 5e-3), "torus R = 10, r = 2: area within 0.5 percent of 4 pi^2 R r = 789.57");
    d8test::Check(Near(2 * kPi * kPi * 10.0 * 4.0, 789.568, 1e-3), "the closed form itself: 2 pi^2 x 10 x 4 = 789.57");
    bool dist = true;
    for (int i = 0; i < t.raw().m_V.Count(); ++i) {
      const ON_3fPoint& p = t.raw().m_V[i];
      const double rho = std::hypot(double(p.x), double(p.y));
      dist = dist && rho >= 8.0 - 1e-4 && rho <= 12.0 + 1e-4;
    }
    d8test::Check(dist, "torus R = 10, r = 2: every vertex lies 8 to 12 from the axis");
    // diameters
    for (int k = 0; k < 4; ++k) {
      const bool rd = (k & 1) != 0, td = (k & 2) != 0;
      const Mesh u = MakeTorusSolid(origin, z, rd ? 20.0 : 10.0, rd, td ? 4.0 : 2.0, td, M, m);
      d8test::Check(Near(TripleVolume(u), TripleVolume(t), 1e-4) && u.raw().m_V.Count() == t.raw().m_V.Count(), "a diameter of 20 / 4 is the same as a radius of 10 / 2 (all four combinations)");
    }
    const Mesh wrong = MakeTorusSolid(origin, z, 10.0, true, 2.0, false, M, m);  // torus diameter 10 = radius 5
    d8test::Check(!Near(TripleVolume(wrong), TripleVolume(t), 1.0) && Near(TripleVolume(wrong) / TripleVolume(t), 0.5, 1e-3), "negative control: diameter 10 is radius 5, so the volume halves");
  }
  {
    // centre and axis: a torus of R = 6, r = 1.5 about the axis (1,1,0)/sqrt 2 through (3,-2,5)
    const Point3d c(3, -2, 5);
    const Vector3d ax(1, 1, 0);
    const Mesh t = MakeTorusSolid(c, ax, 6.0, false, 1.5, false, 60, 20);
    double mx = 0, my = 0, mz = 0;
    const int n = t.raw().m_V.Count();
    bool dist = true;
    for (int i = 0; i < n; ++i) {
      const ON_3fPoint& p = t.raw().m_V[i];
      mx += p.x;
      my += p.y;
      mz += p.z;
      const double dx = p.x - 3.0, dy = p.y + 2.0, dz = p.z - 5.0;
      const double along = (dx + dy) / std::sqrt(2.0);
      const double rho = std::sqrt(dx * dx + dy * dy + dz * dz - along * along);
      dist = dist && rho >= 4.5 - 1e-3 && rho <= 7.5 + 1e-3 && std::fabs(along) <= 1.5 + 1e-3;
    }
    d8test::Check(Near(mx / n, 3.0, 1e-4) && Near(my / n, -2.0, 1e-4) && Near(mz / n, 5.0, 1e-4), "centre (3,-2,5): the mean of the vertices is the centre");
    d8test::Check(dist, "axis (1,1,0): every vertex is within 1.5 of the centre plane and 4.5 to 7.5 from the axis");
  }
  {
    // football: R = -1.5, r = 2.5: c = 1.5, h = sqrt(6.25 - 2.25) = 2, width r - c = 1
    const int M = 120, m = 40;
    const double r = 2.5, c = 1.5, h = 2.0;
    const Mesh f = MakeTorusSolid(origin, z, -1.5, false, 2.5, false, M, m);
    const double psi0 = std::acos(c / r);
    std::vector<std::pair<double, double>> pr;
    for (int i = 0; i <= m; ++i) {
      const double psi = -psi0 + 2 * psi0 * i / m;
      pr.push_back({i == 0 || i == m ? 0.0 : r * std::cos(psi) - c, r * std::sin(psi)});
    }
    double ev = 0, ea = 0;
    PolyhedronOfRevolution(pr, M, false, &ev, &ea);
    d8test::Check(f.IsClosedManifold() && TripleVolume(f) > 0, "football R = -1.5, r = 2.5: a closed manifold with outward faces");
    d8test::Check(Near(TripleVolume(f), ev, 1e-4), "football: volume equals the exact polyhedron of the revolved arc (120 steps, 40 arc segments)");
    d8test::Check(Near(TripleArea(f), ea, 1e-4), "football: area equals the exact polyhedron value");
    const double analytic = kPi * (2 * h * (r * r + c * c) - 2 * h * h * h / 3 - 2 * c * (h * c + r * r * std::asin(h / r)));
    d8test::Check(Near(TripleVolume(f) / analytic, 1.0, 5e-3) && Near(analytic, 7.1625, 1e-3), "football: volume within 0.5 percent of the closed form (7.1625)");
    double zmin = 1e9, zmax = -1e9, rmax = 0;
    int on_axis = 0;
    for (int i = 0; i < f.raw().m_V.Count(); ++i) {
      const ON_3fPoint& p = f.raw().m_V[i];
      zmin = std::min(zmin, double(p.z));
      zmax = std::max(zmax, double(p.z));
      const double rho = std::hypot(double(p.x), double(p.y));
      rmax = std::max(rmax, rho);
      if (rho < 1e-6) ++on_axis;
    }
    d8test::Check(Near(zmin, -2.0, 1e-5) && Near(zmax, 2.0, 1e-5) && Near(rmax, 1.0, 1e-5) && on_axis == 2, "football: pointed at both ends on the axis at z = -2 and 2 (h), widest 1 (r - |R|) at the middle");
    d8test::Check(f.raw().m_V.Count() == 2 + (m - 1) * M, "football: two apex vertices and 39 rings of 120");
    const Mesh d = MakeTorusSolid(origin, z, -3.0, true, 5.0, true, M, m);  // diameters 3 and 5
    d8test::Check(Near(TripleVolume(d), TripleVolume(f), 1e-6), "football from diameters (-3, 5) is the football from radii (-1.5, 2.5)");
    // shifted and tilted
    const Mesh g = MakeTorusSolid(Point3d(1, 2, 3), Vector3d(0, 1, 0), -1.5, false, 2.5, false, M, m);
    double ymin = 1e9, ymax = -1e9;
    for (int i = 0; i < g.raw().m_V.Count(); ++i) {
      ymin = std::min(ymin, double(g.raw().m_V[i].y));
      ymax = std::max(ymax, double(g.raw().m_V[i].y));
    }
    d8test::Check(Near(ymin, 0.0, 1e-5) && Near(ymax, 4.0, 1e-5) && Near(TripleVolume(g), TripleVolume(f), 1e-4), "football with axis +y through (1,2,3): ends at y = 0 and 4, same volume");
    const Mesh ring = MakeTorusSolid(origin, z, 1.5, false, 2.5 / 2.0, false, M, m);
    d8test::Check(std::fabs(TripleVolume(ring) - TripleVolume(f)) > 1.0, "negative control: the ring torus of the same sizes is a different solid");
  }
  {
    // second football: R = -4, r = 5: c = 4, h = 3, width 1; the longer, slimmer shape
    const Mesh f = MakeTorusSolid(origin, z, -4.0, false, 5.0, false, 120, 60);
    const double r = 5.0, c = 4.0, h = 3.0;
    const double analytic = kPi * (2 * h * (r * r + c * c) - 2 * h * h * h / 3 - 2 * c * (h * c + r * r * std::asin(h / r)));
    double zmax = -1e9;
    for (int i = 0; i < f.raw().m_V.Count(); ++i) zmax = std::max(zmax, double(f.raw().m_V[i].z));
    d8test::Check(Near(TripleVolume(f) / analytic, 1.0, 5e-3) && Near(zmax, 3.0, 1e-5), "football R = -4, r = 5: ends at z = +-3 and volume within 0.5 percent of the closed form");
  }
  {
    d8test::Check(Refuses([&] { MakeTorusSolid(origin, z, -2.0, false, 2.0, false); }) && Refuses([&] { MakeTorusSolid(origin, z, -2.5, false, 2.0, false); }), "a negative radius needs a tube radius above it: -2 with tube 2 and -2.5 with tube 2 are refused");
    d8test::Check(!Refuses([&] { MakeTorusSolid(origin, z, -1.99, false, 2.0, false); }), "a negative radius just inside the tube radius (-1.99 with 2) is accepted");
    d8test::Check(Refuses([&] { MakeTorusSolid(origin, z, 2.0, false, 2.0, false); }) && Refuses([&] { MakeTorusSolid(origin, z, 1.0, false, 2.0, false); }) && !Refuses([&] { MakeTorusSolid(origin, z, 2.01, false, 2.0, false); }),
                  "a ring torus needs a radius above the tube radius: 2 with tube 2 and 1 with tube 2 are refused, 2.01 is accepted");
    d8test::Check(Refuses([&] { MakeTorusSolid(origin, z, 0.0, false, 2.0, false); }) && Refuses([&] { MakeTorusSolid(origin, z, 0.0, true, 2.0, false); }), "a zero torus radius is refused");
    d8test::Check(Refuses([&] { MakeTorusSolid(origin, z, 10.0, false, 0.0, false); }) && Refuses([&] { MakeTorusSolid(origin, z, 10.0, false, -1.0, false); }) && Refuses([&] { MakeTorusSolid(origin, z, 10.0, false, -1.0, true); }), "a tube radius or diameter of zero or below is refused");
    d8test::Check(Refuses([&] { MakeTorusSolid(origin, z, std::nan(""), false, 2.0, false); }) && Refuses([&] { MakeTorusSolid(origin, z, 10.0, false, INFINITY, false); }) && Refuses([&] { MakeTorusSolid(Point3d(std::nan(""), 0, 0), z, 10.0, false, 2.0, false); }), "a size or centre that is NaN or infinite is refused");
    d8test::Check(Refuses([&] { MakeTorusSolid(origin, Vector3d(0, 0, 0), 10.0, false, 2.0, false); }), "a zero axis is refused");
    d8test::Check(Refuses([&] { MakeTorusSolid(origin, z, 10.0, false, 2.0, false, 2, 24); }) && Refuses([&] { MakeTorusSolid(origin, z, 10.0, false, 2.0, false, 48, 2); }) && Refuses([&] { MakeTorusSolid(origin, z, -1.5, false, 2.5, false, 2, 24); }) && Refuses([&] { MakeTorusSolid(origin, z, -1.5, false, 2.5, false, 48, 2); }) &&
                      !Refuses([&] { MakeTorusSolid(origin, z, 10.0, false, 2.0, false, 3, 3); }),
                  "fewer than 3 segments round the axis or round the tube are refused for the ring and the football; 3 and 3 is accepted");
  }
}
