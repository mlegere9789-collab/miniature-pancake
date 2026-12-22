// SQ27 bim: tests of include/dino8/kernel/sq27_bim_mech.h for the Register rows D8-GH-KANGAROO-5806 (pressure forces on a triangle mesh),
// D8-GH-KARAMBA-5742 (local coordinate systems of beams and shells) and D8-GH-ALPACA4D-6006 (material models).
// Every expected value was worked out by hand (cross products on small integer coordinates, the volume of a closed mesh by the divergence theorem with a
// finite difference, cantilever theory P L^3 / (3 E I), the return-mapping algebra of a bilinear bar, the parabola-rectangle diagram of EN 1992-1-1 3.1.7 and
// the table of EN 1992-1-1 3.1) or from a separate reference loop in this file; nothing is taken from the code under test.
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dino8/kernel/sq27_bim_mech.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq27;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearV(const MV3& a, double x, double y, double z, double tol = 1e-9) { return Near(a.x, x, tol) && Near(a.y, y, tol) && Near(a.z, z, tol); }
double Dot(const MV3& a, const MV3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
MV3 Cross(const MV3& a, const MV3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

// Volume of a closed triangle mesh by the divergence theorem: sum of a . (b x c) / 6 over the triangles.
double MeshVolume(const std::vector<MV3>& v, const std::vector<std::array<int, 3>>& t) {
  double s = 0;
  for (const auto& f : t) s += Dot(v[f[0]], Cross(v[f[1]], v[f[2]]));
  return s / 6.0;
}

// The unit cube, vertex index = x + 2y + 4z, every triangle wound so that (b - a) x (c - a) points out of the cube (checked by the volume +1 below).
const std::vector<std::array<int, 3>> kCube = {{0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}};
std::vector<MV3> CubeVertices() {
  std::vector<MV3> v;
  for (int i = 0; i < 8; ++i) v.push_back({static_cast<double>(i & 1), static_cast<double>((i >> 1) & 1), static_cast<double>((i >> 2) & 1)});
  return v;
}

// D8-GH-KANGAROO-5806: "Apply a pressure force normal to each mesh triangle to inflate membranes and balloons." (statement narrowed to the force each
// triangle puts on its vertices; solving for the inflated shape is the split row.)
// Clauses: (1) a triangle with pressure p and area A pushes with p A along its right-hand normal (b - a) x (c - a), a third to each vertex; (2) a reversed
// winding or a negative pressure reverses the force; (3) each triangle can carry its own pressure; (4) on a closed mesh the nodal force of vertex i is p
// dV/dx_i (the pressure times the gradient of the enclosed volume) and the forces add up to zero; (5) total area is returned; (6) a vertex index outside
// the list, or a pressure list of the wrong length, is refused; vertices no triangle uses get no force.
// Hand values: triangle (0,0,0), (1,0,0), (0,1,0), p = 6: area 1/2, force p A / 3 = 1 per vertex along +z. Triangle (0,0,0), (2,0,0), (0,0,3): cross product
// (2,0,0) x (0,0,3) = (0,-6,0), area 3, p = 2: 2 x 3 / 3 = 2 per vertex along -y. Tetrahedron O, X, Y, Z with outward faces: the force at X is p dV/dX =
// p (1/6, 0, 0), so (1, 0, 0) for p = 6.
D8_EXTRA_TEST(Sq27BimPressureForcesOnTriangles) {
  const std::vector<MV3> tri = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
  const PressureResult a = PressureForces(tri, {{0, 1, 2}}, 6.0);
  d8test::Check(a.ok && a.force.size() == 3 && NearV(a.force[0], 0, 0, 1) && NearV(a.force[1], 0, 0, 1) && NearV(a.force[2], 0, 0, 1) && Near(a.total_area, 0.5), "pressure 6 on a unit right triangle: 1 per vertex along +z, area 1/2");
  const PressureResult rev = PressureForces(tri, {{0, 2, 1}}, 6.0), neg = PressureForces(tri, {{0, 1, 2}}, -6.0), zero = PressureForces(tri, {{0, 1, 2}}, 0.0);
  d8test::Check(rev.ok && NearV(rev.force[1], 0, 0, -1) && neg.ok && NearV(neg.force[2], 0, 0, -1) && zero.ok && NearV(zero.force[0], 0, 0, 0), "a reversed winding or a negative pressure reverses the force; zero pressure gives none");
  const PressureResult xz = PressureForces({{0, 0, 0}, {2, 0, 0}, {0, 0, 3}}, {{0, 1, 2}}, 2.0);
  d8test::Check(xz.ok && NearV(xz.force[0], 0, -2, 0) && NearV(xz.force[1], 0, -2, 0) && NearV(xz.force[2], 0, -2, 0) && Near(xz.total_area, 3.0), "pressure 2 on the 2 x 3 triangle in the xz plane: 2 per vertex along -y, area 3");
  // two triangles sharing the edge 1-2 with their own pressures: vertex 0 only in the first, vertex 3 only in the second, vertices 1 and 2 in both
  const std::vector<MV3> quad = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}};
  const PressureResult two = PressureForcesPerTriangle(quad, {{0, 1, 2}, {1, 3, 2}}, {6.0, -12.0});
  d8test::Check(two.ok && NearV(two.force[0], 0, 0, 1) && NearV(two.force[1], 0, 0, 1 - 2) && NearV(two.force[2], 0, 0, 1 - 2) && NearV(two.force[3], 0, 0, -2) && Near(two.total_area, 1.0),
                "per triangle pressures 6 and -12 on two half squares: 1 on the first corner, -1 on the shared edge, -2 on the last corner");
  d8test::Check(!PressureForcesPerTriangle(quad, {{0, 1, 2}, {1, 3, 2}}, {6.0}).ok && !PressureForcesPerTriangle(quad, {{0, 1, 2}}, {6.0, 1.0}).ok && !PressureForces(tri, {{0, 1, 3}}, 1.0).ok && !PressureForces(tri, {{0, -1, 2}}, 1.0).ok &&
                    PressureForces(tri, {}, 1.0).ok && PressureForces(tri, {}, 1.0).force.size() == 3,
                "a pressure list of the wrong length and a vertex index outside the list are refused; no triangles give zero forces on every vertex");
  const PressureResult isolated = PressureForces({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {5, 5, 5}}, {{0, 1, 2}}, 6.0);
  d8test::Check(isolated.ok && NearV(isolated.force[3], 0, 0, 0), "a vertex no triangle uses gets no force");

  const std::vector<MV3> tet = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  const std::vector<std::array<int, 3>> tf = {{0, 2, 1}, {0, 3, 2}, {0, 1, 3}, {1, 2, 3}};
  const PressureResult t = PressureForces(tet, tf, 6.0);
  d8test::Check(Near(MeshVolume(tet, tf), 1.0 / 6.0, 1e-15) && t.ok && NearV(t.force[0], -1, -1, -1) && NearV(t.force[1], 1, 0, 0) && NearV(t.force[2], 0, 1, 0) && NearV(t.force[3], 0, 0, 1) && Near(t.total_area, 1.5 + std::sqrt(3.0) / 2.0),
                "pressure 6 on the corner tetrahedron: (1,0,0), (0,1,0), (0,0,1) at the far corners, (-1,-1,-1) at the origin, total area 3/2 + sqrt(3)/2");

  // closed cube with every vertex moved by a fixed irregular offset: the nodal force must equal p times the central difference of the enclosed volume
  std::vector<MV3> v = CubeVertices();
  d8test::Check(Near(MeshVolume(v, kCube), 1.0, 1e-15), "the cube triangle list encloses volume 1 (outward winding)");
  const double jitter[8][3] = {{0.11, -0.07, 0.05}, {-0.09, 0.13, 0.02}, {0.04, 0.08, -0.12}, {0.1, 0.1, 0.1}, {-0.06, -0.1, 0.09}, {0.03, 0.12, -0.04}, {-0.13, 0.02, 0.07}, {0.08, -0.05, -0.11}};
  for (int i = 0; i < 8; ++i) {
    v[i].x += jitter[i][0];
    v[i].y += jitter[i][1];
    v[i].z += jitter[i][2];
  }
  const double p = 3.5;
  const PressureResult c = PressureForces(v, kCube, p);
  bool grad = c.ok && c.force.size() == 8;
  MV3 sum;
  const double h = 1e-5;
  for (int i = 0; grad && i < 8; ++i) {
    double d[3];
    for (int axis = 0; axis < 3; ++axis) {
      std::vector<MV3> up = v, dn = v;
      double* pu = axis == 0 ? &up[i].x : axis == 1 ? &up[i].y : &up[i].z;
      double* pd = axis == 0 ? &dn[i].x : axis == 1 ? &dn[i].y : &dn[i].z;
      *pu += h;
      *pd -= h;
      d[axis] = p * (MeshVolume(up, kCube) - MeshVolume(dn, kCube)) / (2 * h);
    }
    grad = grad && NearV(c.force[i], d[0], d[1], d[2], 1e-8);
    sum.x += c.force[i].x;
    sum.y += c.force[i].y;
    sum.z += c.force[i].z;
  }
  d8test::Check(grad, "closed irregular cube: the force at every vertex equals p times the finite-difference gradient of the enclosed volume");
  d8test::Check(NearV(sum, 0, 0, 0, 1e-12), "closed mesh: the nodal forces add up to zero");
  const PressureResult unit = PressureForces(CubeVertices(), kCube, 2.0);
  d8test::Check(unit.ok && Near(unit.total_area, 6.0) && NearV(unit.force[0], -2.0 / 3.0, -2.0 / 3.0, -2.0 / 3.0, 1e-12) && NearV(unit.force[7], 2.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0, 1e-12),
                "unit cube at pressure 2: area 6 and (-/+ 2/3, 2/3, 2/3) at the corners (p times the volume gradient 1/3 per axis)");
  d8test::Check(!PressureForces(tri, {{0, 1, 5}}, 1.0).error.empty() && !PressureForcesPerTriangle(tri, {{0, 1, 2}}, {}).error.empty() && PressureForces(tri, {{0, 1, 2}}, 1.0).error.empty() && PressureForces(tri, {{0, 1, 5}}, 1.0).force.empty(), "pressure refusals carry a message and no forces");
}

bool Orthonormal(const Frame& f) {
  return Near(Dot(f.x, f.x), 1.0, 1e-12) && Near(Dot(f.y, f.y), 1.0, 1e-12) && Near(Dot(f.z, f.z), 1.0, 1e-12) && Near(Dot(f.x, f.y), 0.0, 1e-12) && Near(Dot(f.y, f.z), 0.0, 1e-12) &&
         Near(Dot(f.x, f.z), 0.0, 1e-12) && NearV(Cross(f.x, f.y), f.z.x, f.z.y, f.z.z, 1e-12);
}
bool FrameIs(const FrameResult& r, MV3 x, MV3 y, MV3 z, double tol = 1e-12) {
  return r.ok && NearV(r.frame.x, x.x, x.y, x.z, tol) && NearV(r.frame.y, y.x, y.y, y.z, tol) && NearV(r.frame.z, z.x, z.y, z.z, tol) && Orthonormal(r.frame);
}

// D8-GH-KARAMBA-5742: "Set local coordinate systems of beams and shells from reference vectors and a roll angle so local loads and section orientation point
// in the intended direction."
// Clauses: (1) beam x runs from a to b; the reference vector gives local z after removing its component along x; with none, the global Z (the global X for a
// vertical beam); y = z x x; (2) the roll angle turns y and z about x right-handedly (y' = cos y + sin z, z' = cos z - sin y); (3) shell z is the normal of the
// triangle, x the reference projected into the plane (default global X, global Y when the normal is along X), y = z x x, roll turns x and y about z; (4) all
// frames are orthonormal and right-handed; (5) local loads map to global directions and back; the deflection of a cantilever under a global load switches
// between the strong-axis and weak-axis stiffness with the roll; (6) refused: zero length beam, zero or parallel reference, degenerate triangle.
// Hand values: beam (0,0,0)-(5,0,0): x = X, z = Z, y = z x x = Y. Roll 90: y' = Z, z' = -Y. Column (0,0,0)-(0,0,3): z = X, y = X x Z = -Y. Beam
// (0,0,0)-(3,0,4): x = (.6,0,.8), Z minus 0.8 x = (-.48,0,.36), z = (-.8,0,.6), y = z x x = Y. Cantilever L = 2, E = 210e9, Iy = 8e-5, Iz = 2e-5, load 1000 down:
// roll 0 bends about the strong axis, 1000 x 8/(3 x 210e9 x 8e-5) = 1.5873e-4; roll 90 bends about the weak axis, 1000 x 8/(3 x 210e9 x 2e-5) = 6.3492e-4.
D8_EXTRA_TEST(Sq27BimLocalAxesFromReferenceAndRoll) {
  const MV3 o{0, 0, 0};
  d8test::Check(FrameIs(BeamAxes(o, {5, 0, 0}, false, {}, 0), {1, 0, 0}, {0, 1, 0}, {0, 0, 1}), "beam along X: x = X, z = Z, y = Y");
  d8test::Check(FrameIs(BeamAxes(o, {5, 0, 0}, false, {}, 90), {1, 0, 0}, {0, 0, 1}, {0, -1, 0}) && FrameIs(BeamAxes(o, {5, 0, 0}, false, {}, 180), {1, 0, 0}, {0, -1, 0}, {0, 0, -1}) &&
                    FrameIs(BeamAxes(o, {5, 0, 0}, false, {}, -90), {1, 0, 0}, {0, 0, -1}, {0, 1, 0}),
                "beam along X rolled by 90, 180 and -90 degrees: y goes to Z, -Y and -Z, z goes to -Y, -Z and Y");
  const double c30 = std::sqrt(3.0) / 2.0;
  d8test::Check(FrameIs(BeamAxes(o, {5, 0, 0}, false, {}, 30), {1, 0, 0}, {0, c30, 0.5}, {0, -0.5, c30}), "beam along X rolled by 30 degrees: y = (0, cos 30, sin 30), z = (0, -sin 30, cos 30)");
  d8test::Check(FrameIs(BeamAxes(o, {0, 0, 3}, false, {}, 0), {0, 0, 1}, {0, -1, 0}, {1, 0, 0}) && FrameIs(BeamAxes(o, {0, 0, -3}, false, {}, 0), {0, 0, -1}, {0, 1, 0}, {1, 0, 0}),
                "a vertical column has z = global X and y = z x x = -Y going up (+Y going down)");
  d8test::Check(FrameIs(BeamAxes(o, {0, 0, 3}, true, {0, 1, 0}, 0), {0, 0, 1}, {1, 0, 0}, {0, 1, 0}) && FrameIs(BeamAxes(o, {0, 0, 3}, true, {0, 1, 0}, 90), {0, 0, 1}, {0, 1, 0}, {-1, 0, 0}),
                "a vertical column with the reference Y: z = Y, y = X; rolled by 90 degrees y = Y and z = -X");
  d8test::Check(FrameIs(BeamAxes(o, {3, 0, 4}, false, {}, 0), {0.6, 0, 0.8}, {0, 1, 0}, {-0.8, 0, 0.6}), "inclined beam (3,0,4): z = (-0.8, 0, 0.6) (global Z with the axis component removed), y = Y");
  d8test::Check(FrameIs(BeamAxes(o, {5, 0, 0}, true, {3, 0, 4}, 0), {1, 0, 0}, {0, 1, 0}, {0, 0, 1}) && FrameIs(BeamAxes(o, {5, 0, 0}, true, {0, 4, 0}, 0), {1, 0, 0}, {0, 0, -1}, {0, 1, 0}) &&
                    FrameIs(BeamAxes(o, {5, 0, 0}, true, {7, 0, 0.0001}, 0), {1, 0, 0}, {0, 1, 0}, {0, 0, 1}),
                "a reference vector is projected perpendicular to the beam: (3,0,4) gives z = Z, (0,4,0) gives z = Y and y = -Z");
  {
    const FrameResult fwd = BeamAxes({0, 0, 0}, {5, 0, 0}, false, {}, 0), bwd = BeamAxes({5, 0, 0}, {0, 0, 0}, false, {}, 0);
    d8test::Check(FrameIs(bwd, {-1, 0, 0}, {0, -1, 0}, {0, 0, 1}) && fwd.ok && Near(Dot(fwd.frame.z, bwd.frame.z), 1.0, 1e-12) && Near(Dot(fwd.frame.y, bwd.frame.y), -1.0, 1e-12),
                  "the mirrored (reversed) beam has x and y reversed and the same z, still right-handed");
  }
  const MV3 ex{1, 0, 0};
  d8test::Check(!BeamAxes(o, o, false, {}, 0).ok && !BeamAxes(o, {5, 0, 0}, true, {2, 0, 0}, 0).ok && !BeamAxes(o, {5, 0, 0}, true, {-2, 0, 0}, 0).ok && !BeamAxes(o, {5, 0, 0}, true, {0, 0, 0}, 0).ok &&
                    !BeamAxes(o, {5, 0, 0}, true, {1, 1e-12, 0}, 0).ok && FrameIs(BeamAxes(o, {5, 0, 0}, true, {1, 1e-6, 0}, 0), {1, 0, 0}, {0, 0, -1}, {0, 1, 0}, 1e-9) && ex.x == 1.0,
                "refused: a zero length beam, a zero reference and references parallel to the beam (also within 1e-12); a reference at 1e-6 rad is accepted");
  d8test::Check(FrameIs(BeamAxes(o, {1e-6, 0, 1}, false, {}, 0), {1e-6, 0, 1}, {0, 1, 0}, {-1, 0, 1e-6}, 1e-5) && FrameIs(BeamAxes(o, {1e-10, 0, 1}, false, {}, 0), {1e-10, 0, 1}, {0, -1, 0}, {1, 0, -1e-10}, 1e-9),
                "with no reference a beam 1e-6 off the vertical still takes global Z, one 1e-10 off takes the global X");

  // shells
  d8test::Check(FrameIs(ShellAxes(o, {1, 0, 0}, {0, 1, 0}, false, {}, 0), {1, 0, 0}, {0, 1, 0}, {0, 0, 1}) && FrameIs(ShellAxes(o, {1, 0, 0}, {0, 1, 0}, false, {}, 90), {0, 1, 0}, {-1, 0, 0}, {0, 0, 1}) &&
                    FrameIs(ShellAxes(o, {0, 1, 0}, {1, 0, 0}, false, {}, 0), {1, 0, 0}, {0, -1, 0}, {0, 0, -1}),
                "shell in the xy plane: x = X, y = Y, z = Z; rolled by 90 degrees x = Y, y = -X; the reversed winding has z = -Z");
  d8test::Check(FrameIs(ShellAxes(o, {0, 1, 0}, {0, 0, 1}, false, {}, 0), {0, 1, 0}, {0, 0, 1}, {1, 0, 0}) && FrameIs(ShellAxes(o, {0, 1, 0}, {0, 0, 1}, true, {0, 0, 1}, 0), {0, 0, 1}, {0, -1, 0}, {1, 0, 0}),
                "shell in the yz plane (normal +X): the default x is global Y; with the reference Z, x = Z and y = -Y");
  const double s = std::sqrt(0.5);
  d8test::Check(FrameIs(ShellAxes(o, {1, 0, 0}, {0, 1, 1}, false, {}, 0), {1, 0, 0}, {0, s, s}, {0, -s, s}), "tilted shell: z = (0, -1, 1)/sqrt 2, default x = X, y = (0, 1, 1)/sqrt 2");
  {
    const FrameResult t = ShellAxes(o, {1, 0, 0}, {0, 1, 1}, true, {0, 0, 1}, 0);
    d8test::Check(FrameIs(t, {0, s, s}, {-1, 0, 0}, {0, -s, s}), "tilted shell with the reference Z: x = (0, 1, 1)/sqrt 2, y = z x x = -X");
  }
  d8test::Check(!ShellAxes(o, {1, 0, 0}, {2, 0, 0}, false, {}, 0).ok && !ShellAxes(o, o, {0, 1, 0}, false, {}, 0).ok && !ShellAxes(o, {1, 0, 0}, {0, 1, 0}, true, {0, 0, 5}, 0).ok && !ShellAxes(o, {1, 0, 0}, {0, 1, 0}, true, {0, 0, 0}, 0).ok &&
                    ShellAxes(o, {1, 0, 0}, {0, 1, 0}, true, {5, 5, 0}, 0).ok,
                "shell refused: collinear triangle, repeated point, a reference along the normal or zero");

  // loads and section orientation
  const FrameResult rolled = BeamAxes(o, {5, 0, 0}, false, {}, 90);
  const MV3 g = LocalToGlobal(rolled.frame, {0, 0, -1}), l = GlobalToLocal(rolled.frame, {0, 3, 0});
  d8test::Check(NearV(g, 0, 1, 0, 1e-12) && NearV(l, 0, 0, -3, 1e-12) && NearV(LocalToGlobal(rolled.frame, GlobalToLocal(rolled.frame, {1, 2, 3})), 1, 2, 3, 1e-12),
                "a local load along -z of the rolled beam points along global +Y; global (0,3,0) is -3 along local z; the conversions are inverse");
  const double Eb = 210e9, Iy = 8e-5, Iz = 2e-5, L = 2.0, P = 1000.0;
  const MV3 d0 = CantileverTipDeflection(BeamAxes(o, {5, 0, 0}, false, {}, 0).frame, L, Eb, Iy, Iz, {0, 0, -P});
  const MV3 d90 = CantileverTipDeflection(rolled.frame, L, Eb, Iy, Iz, {0, 0, -P});
  d8test::Check(NearV(d0, 0, 0, -P * L * L * L / (3 * Eb * Iy), 1e-12) && NearV(d90, 0, 0, -P * L * L * L / (3 * Eb * Iz), 1e-12) && Near(d90.z / d0.z, 4.0, 1e-9),
                "cantilever under 1000 N down: strong axis 1.5873e-4 m at roll 0, weak axis 6.3492e-4 m at roll 90 (ratio Iy/Iz = 4)");
  const FrameResult r45 = BeamAxes(o, {5, 0, 0}, false, {}, 45);
  const MV3 d45 = CantileverTipDeflection(r45.frame, L, Eb, Iy, Iz, {0, 0, -P});
  const double k = L * L * L / (3 * Eb), c45 = std::sqrt(0.5);
  d8test::Check(NearV(d45, 0, 1000.0 * c45 * c45 * k * (1 / Iy - 1 / Iz), -1000.0 * k * (c45 * c45 / Iz + c45 * c45 / Iy), 1e-12),
                "cantilever rolled by 45 degrees: sideways deflection 1000 sin cos k (1/Iy - 1/Iz) and vertical -1000 k (sin^2/Iz + cos^2/Iy)");
  const MV3 dshort = CantileverTipDeflection(BeamAxes(o, {5, 0, 0}, false, {}, 0).frame, 0.5, Eb, Iy, Iz, {0, 0, -P});
  d8test::Check(NearV(dshort, 0, 0, -P * 0.125 / (3 * Eb * Iy), 1e-14) && Near(dshort.z, -2.4801587301587e-6, 1e-15), "a 0.5 m cantilever under 1000 N: 1000 x 0.125/(3 x 210e9 x 8e-5) = 2.4802e-6 m (lengths below 1 are fine)");
  d8test::Check(std::isnan(CantileverTipDeflection(rolled.frame, 0, Eb, Iy, Iz, {0, 0, -P}).z) && std::isnan(CantileverTipDeflection(rolled.frame, L, 0, Iy, Iz, {0, 0, -P}).z) &&
                    std::isnan(CantileverTipDeflection(rolled.frame, L, Eb, 0, Iz, {0, 0, -P}).z) && std::isnan(CantileverTipDeflection(rolled.frame, L, Eb, Iy, -1, {0, 0, -P}).z) &&
                    NearV(CantileverTipDeflection(rolled.frame, L, Eb, Iy, Iz, {P, 0, 0}), 0, 0, 0, 1e-15),
                "cantilever deflection: a non-positive length, modulus or inertia gives NaN; an axial load gives none");
  d8test::Check(!BeamAxes(o, o, false, {}, 0).error.empty() && !BeamAxes(o, {1, 0, 0}, true, {1, 0, 0}, 0).error.empty() && !ShellAxes(o, {1, 0, 0}, {2, 0, 0}, false, {}, 0).error.empty() && !ShellAxes(o, {1, 0, 0}, {0, 1, 0}, true, {0, 0, 1}, 0).error.empty() && BeamAxes(o, {1, 0, 0}, false, {}, 0).error.empty(),
                "frame refusals carry a message; a good frame has none");
}

// D8-GH-ALPACA4D-6006: "Define uniaxial and multi-dimensional material models, including elastic and nonlinear steel and concrete laws."
// Clauses: (1) elastic library entries (steel 210 GPa, aluminium 70 GPa, concrete classes of EN 1992-1-1 table 3.1) with Poisson ratio, density and the shear
// modulus E / (2 (1 + nu)); unknown names are not found; (2) uniaxial steel: elastic to the yield stress, then perfectly plastic or hardening with the slope H,
// path dependent: unloading is elastic, the residual strain is eps_max - sigma_max / E, the yield stress in the reversed direction grows with the plastic
// strain accumulated (isotropic hardening); bad parameters give NaN; (3) the parabola-rectangle diagram of concrete with the EN 1992-1-1 parameters for fck up to
// 50 and above, zero in tension and beyond crushing; (4) the 3D, plane stress and plane strain elastic matrices; (5) von Mises stress.
// Hand values: E = 200 GPa, fy = 400 MPa: yield strain 0.002. Perfectly plastic, load to 0.005: sigma 400, plastic strain 0.003, unload to 0.004: 200 MPa,
// to 0: trial -600 MPa, so yield at -400 MPa and plastic strain 0.002. With H = 20 GPa: at 0.005 sigma = 400 + 20e3 x 0.003 = 460 MPa, residual strain
// 0.005 - 460/200000 = 0.0027; reversed yield at -460 MPa when eps = 0.0027 - 0.0023 = 0.0004, then -460 - 20e3 x 0.0012 = -484 MPa at eps = -0.0008.
// Concrete C30/37: fcd = 30/1.5 = 20 MPa: sigma(0.001) = 20 (1 - 0.5^2) = 15, sigma(0.0005) = 20 (1 - 0.75^2) = 8.75. C60/75: ec2 = 2.0 + 0.085 x 10^0.53 = 2.28802
// permille, ecu2 = 2.6 + 35 x 0.3^4 = 2.8835 permille, n = 1.4 + 23.4 x 0.3^4 = 1.58954. Matrices (E = 210 GPa, nu = 0.3): lambda = 121.154 GPa, G = 80.769 GPa.
D8_EXTRA_TEST(Sq27BimMaterialLaws) {
  const ElasticMaterial st = LookupElastic("steel"), al = LookupElastic("aluminium");
  d8test::Check(st.found && Near(st.youngs, 210e9, 1) && Near(st.poisson, 0.3, 1e-15) && Near(st.density, 7850, 1e-9) && Near(st.shear, 210e9 / 2.6, 1) && al.found && Near(al.youngs, 70e9, 1) && Near(al.poisson, 0.3, 1e-15) && Near(al.density, 2700, 1e-9) &&
                    Near(al.shear, 70e9 / 2.6, 1),
                "library: steel 210 GPa, nu 0.3, 7850 kg/m3 and aluminium 70 GPa, nu 0.3, 2700 kg/m3 with the shear modulus E / 2.6");
  {
    const char* names[12] = {"C20/25", "C25/30", "C30/37", "C35/45", "C40/50", "C45/55", "C50/60", "C55/67", "C60/75", "C70/85", "C80/95", "C90/105"};
    const double table_gpa[12] = {30, 31, 33, 34, 35, 36, 37, 38, 39, 41, 42, 44};   // EN 1992-1-1 table 3.1, Ecm
    const double fck[12] = {20, 25, 30, 35, 40, 45, 50, 55, 60, 70, 80, 90};
    bool tab = true, formula = true, rest = true;
    for (int i = 0; i < 12; ++i) {
      const ElasticMaterial m = LookupElastic(names[i]);
      tab = tab && m.found && Near(m.youngs, table_gpa[i] * 1e9, table_gpa[i] * 1e9 * 1e-3);
      // the formula of 3.1.3 agrees with the printed table to within about 1.5 percent (the table is rounded and rounded by class)
      const double formula_e = 22e9 * std::pow((fck[i] + 8.0) / 10.0, 0.3);
      formula = formula && std::fabs(m.youngs - formula_e) < 0.02 * formula_e;
      rest = rest && Near(m.poisson, 0.2, 1e-15) && Near(m.density, 2500, 1e-9) && Near(m.shear, m.youngs / 2.4, 1);
    }
    d8test::Check(tab && formula && rest, "library: the twelve concrete classes carry the table Ecm (30 ... 44 GPa) within 0.1 percent, agree with 22 (fcm/10)^0.3 within 2 percent, nu 0.2, 2500 kg/m3, G = E/2.4");
    d8test::Check(!LookupElastic("C31/37").found && !LookupElastic("c30/37").found && !LookupElastic("C30/37x").found && !LookupElastic("C30").found && !LookupElastic("Cx/37").found && !LookupElastic("").found && !LookupElastic("unobtainium").found &&
                      !LookupElastic("C30/38").found && !LookupElastic("C21/25").found && LookupElastic("C30/37").found,
                  "library: an unknown class, a class with a wrong cube strength, another case, trailing text or an unknown material are not found");
  }
  {
    SteelLaw law;
    law.youngs = 200e9;
    law.yield = 400e6;
    law.hardening = 0;
    SteelState s;
    d8test::Check(Near(SteelStress(law, s, 0.001), 200e6, 1e-3) && Near(s.plastic_strain, 0, 1e-15) && Near(SteelStress(law, s, 0.002), 400e6, 1e-3) && Near(SteelStress(law, s, 0.003), 400e6, 1e-3) && Near(s.plastic_strain, 0.001, 1e-12), "perfectly plastic bar: 200 MPa at 0.001, 400 MPa from 0.002 on");
    d8test::Check(Near(SteelStress(law, s, 0.005), 400e6, 1e-3) && Near(s.plastic_strain, 0.003, 1e-12) && Near(SteelStress(law, s, 0.004), 200e6, 1e-3) && Near(SteelStress(law, s, 0.003), 0.0, 1e-3) && Near(s.plastic_strain, 0.003, 1e-12),
                  "perfectly plastic bar: loaded to 0.005 it keeps 0.003 plastic strain; unloading is elastic (200 MPa at 0.004, zero stress at the residual strain 0.003)");
    d8test::Check(Near(SteelStress(law, s, 0.0), -400e6, 1e-3) && Near(s.plastic_strain, 0.002, 1e-12), "perfectly plastic bar: pushed back to zero strain it yields in compression at -400 MPa and the plastic strain becomes 0.002");
    SteelState one;
    d8test::Check(Near(SteelStress(law, one, 0.005), 400e6, 1e-3) && Near(one.plastic_strain, 0.003, 1e-12) && Near(SteelStress(law, one, -0.005), -400e6, 1e-3) && Near(one.plastic_strain, -0.003, 1e-12),
                  "perfectly plastic bar: one large step to 0.005 and one large reversal to -0.005 give the same plastic strains as small steps (+0.003, then -0.003)");
    law.hardening = 20e9;
    SteelState h;
    d8test::Check(Near(SteelStress(law, h, 0.001), 200e6, 1e-3) && Near(SteelStress(law, h, 0.005), 460e6, 1e-3) && Near(SteelStress(law, h, 0.0027), 0.0, 1e-3) && Near(SteelStress(law, h, 0.005), 460e6, 1e-3) && Near(SteelStress(law, h, 0.006), 480e6, 1e-3),
                  "hardening bar (H = 20 GPa): 460 MPa at 0.005, zero stress at the residual strain 0.0027, reloading returns to 460 MPa and continues to 480 MPa at 0.006");
    SteelState hr;
    SteelStress(law, hr, 0.005);
    SteelStress(law, hr, 0.0027);
    d8test::Check(Near(SteelStress(law, hr, 0.0005), -(200e9 * 0.0022), 1e-3) && Near(SteelStress(law, hr, -0.0008), -484e6, 1e-3), "hardening bar: after the tension excursion the compressive yield stress is 460 MPa (isotropic hardening): -440 MPa at 0.0005, -484 MPa at -0.0008");
    SteelState cold;
    SteelStress(law, cold, -0.003);
    d8test::Check(Near(SteelStress(law, cold, -0.003), 400e6 * -1 - 20e9 * 0.001, 1e-3), "hardening bar in compression: -400 - 20 GPa x 0.001 = -420 MPa at -0.003");
    SteelLaw bad = law;
    SteelState bs;
    bad.youngs = 0;
    const bool a = std::isnan(SteelStress(bad, bs, 0.001));
    bad = law;
    bad.yield = 0;
    const bool b = std::isnan(SteelStress(bad, bs, 0.001));
    bad = law;
    bad.hardening = -1;
    const bool c = std::isnan(SteelStress(bad, bs, 0.001));
    bad = law;
    bad.hardening = law.youngs;
    const bool d = std::isnan(SteelStress(bad, bs, 0.001));
    bad = law;
    bad.hardening = law.youngs * 0.999;
    d8test::Check(a && b && c && d && !std::isnan(SteelStress(bad, bs, 0.001)) && Near(bs.plastic_strain, 0, 1e-15), "steel law: zero modulus, zero yield stress, negative hardening and hardening equal to E give NaN; hardening just below E is accepted");
  }
  {
    const ConcreteDiagram d = ConcreteParabolaRectangle(30.0, 1.0, 1.5);
    d8test::Check(d.ok && Near(d.fcd, 20e6, 1e-3) && Near(d.ec2, 2e-3, 1e-15) && Near(d.ecu2, 3.5e-3, 1e-15) && Near(d.n, 2.0, 1e-15), "C30/37 diagram: fcd = 20 MPa, ec2 = 2, ecu2 = 3.5 permille, n = 2");
    d8test::Check(Near(ConcreteStress(d, 0.001), 15e6, 1e-3) && Near(ConcreteStress(d, 0.0005), 8.75e6, 1e-3) && Near(ConcreteStress(d, 0.002), 20e6, 1e-3) && Near(ConcreteStress(d, 0.0035), 20e6, 1e-3) && Near(ConcreteStress(d, 0.0), 0.0, 1e-9) &&
                      Near(ConcreteStress(d, 0.0015), 20e6 * (1 - 0.25 * 0.25), 1e-3),
                  "C30/37 stresses: 15 MPa at 1 permille, 8.75 at 0.5, 18.75 at 1.5, 20 MPa on the plateau from 2 to 3.5 permille, 0 at no strain");
    d8test::Check(Near(ConcreteStress(d, 0.0036), 0.0, 1e-9) && Near(ConcreteStress(d, -0.0001), 0.0, 1e-9) && std::isnan(ConcreteStress(ConcreteDiagram(), 0.001)), "C30/37: beyond crushing and in tension the stress is zero; an invalid diagram gives NaN");
    const ConcreteDiagram d2 = ConcreteParabolaRectangle(60.0, 0.85, 1.5);
    d8test::Check(d2.ok && Near(d2.fcd, 0.85 * 60e6 / 1.5, 1e-3) && Near(d2.ec2, 2.2880175327e-3, 1e-12) && Near(d2.ecu2, 2.8835e-3, 1e-12) && Near(d2.n, 1.58954, 1e-9), "C60/75 diagram: ec2 = 2.28802, ecu2 = 2.8835 permille, n = 1.58954, fcd = 0.85 x 60 / 1.5 = 34 MPa");
    d8test::Check(Near(ConcreteStress(d2, 0.0015), d2.fcd * (1 - std::pow(1 - 0.0015 / 2.2880175327e-3, 1.58954)), 1e-3) && Near(ConcreteStress(d2, 0.0025), d2.fcd, 1e-3) && Near(ConcreteStress(d2, 0.0029), 0.0, 1e-9),
                  "C60/75 stresses: the parabola with exponent 1.58954 below 2.288 permille, the plateau to 2.8835 permille, crushed beyond");
    const ConcreteDiagram d50 = ConcreteParabolaRectangle(50.0, 1.0, 1.0), d51 = ConcreteParabolaRectangle(50.0001, 1.0, 1.0), d90 = ConcreteParabolaRectangle(90.0, 1.0, 1.0);
    d8test::Check(Near(d50.ecu2, 3.5e-3, 1e-15) && Near(d50.n, 2.0, 1e-15) && Near(d51.ecu2, 3.49599104e-3, 1e-10) && Near(d51.n, 1.99903401, 1e-6) && Near(d90.ecu2, 2.6e-3, 1e-12) && Near(d90.n, 1.4, 1e-12) && Near(d90.ec2, 2.6e-3, 1e-12),
                  "C50/60 uses the first branch (3.5 permille, n = 2); just above 50 MPa the second branch (3.49599, 1.99903); C90/105: ecu2 = 2.6, n = 1.4 and ec2 capped at 2.6 permille");
    d8test::Check(!ConcreteParabolaRectangle(11.9, 1, 1.5).ok && ConcreteParabolaRectangle(12.0, 1, 1.5).ok && ConcreteParabolaRectangle(90.0, 1, 1.5).ok && !ConcreteParabolaRectangle(90.1, 1, 1.5).ok && !ConcreteParabolaRectangle(30, 0, 1.5).ok &&
                      !ConcreteParabolaRectangle(30, 1, 0).ok && !ConcreteParabolaRectangle(30, -1, 1.5).ok && !ConcreteParabolaRectangle(30, 1, -1.5).ok,
                  "concrete diagram: fck from 12 to 90 MPa inclusive; outside it, or a non-positive alpha_cc or gamma_c, is refused");
  }
  {
    const double E = 210e9, nu = 0.3;
    const double lam = 121153846153.84615, G = 80769230769.230769;   // E nu/((1+nu)(1-2 nu)) and E/(2(1+nu)) worked out on paper
    const std::array<double, 36> m = ElasticMatrix3D(E, nu);
    bool ok = true;
    for (int i = 0; i < 6; ++i)
      for (int j = 0; j < 6; ++j) {
        double want = 0;
        if (i < 3 && j < 3) want = i == j ? lam + 2 * G : lam;
        if (i >= 3 && i == j) want = G;
        ok = ok && Near(m[static_cast<size_t>(i * 6 + j)], want, 1e-2);
      }
    d8test::Check(ok, "3D elastic matrix of steel: 282.69 GPa on the normal diagonal, 121.15 GPa off it, 80.77 GPa on the shear diagonal, zero elsewhere");
    const std::array<double, 9> ps = PlaneStressMatrix(E, nu), pe = PlaneStrainMatrix(E, nu);
    const double f = E / (1 - nu * nu);
    d8test::Check(Near(ps[0], f, 1e-2) && Near(ps[4], f, 1e-2) && Near(ps[1], f * nu, 1e-2) && Near(ps[3], f * nu, 1e-2) && Near(ps[8], G, 1e-2) && ps[2] == 0 && ps[5] == 0 && ps[6] == 0 && ps[7] == 0,
                  "plane stress matrix: E/(1-nu^2) = 230.77 GPa, times nu off the diagonal, shear G (= E/(1-nu^2) x (1-nu)/2)");
    d8test::Check(Near(pe[0], lam + 2 * G, 1e-2) && Near(pe[4], lam + 2 * G, 1e-2) && Near(pe[1], lam, 1e-2) && Near(pe[3], lam, 1e-2) && Near(pe[8], G, 1e-2) && pe[2] == 0 && pe[5] == 0 && pe[6] == 0 && pe[7] == 0, "plane strain matrix: lambda + 2G, lambda, G");
    // a uniaxial stress state: the strain (sx/E, -nu sx/E, -nu sx/E) must give back sx in the 3D matrix
    const double sx = 100e6, ex = sx / E, ey = -nu * sx / E;
    d8test::Check(Near(m[0] * ex + m[1] * ey + m[2] * ey, sx, 1e-3) && Near(m[6] * ex + m[7] * ey + m[8] * ey, 0.0, 1e-3) && Near(m[12] * ex + m[13] * ey + m[14] * ey, 0.0, 1e-3),
                  "3D matrix applied to the uniaxial strain state of 100 MPa returns 100 MPa and no transverse stress");
    const std::array<double, 36> z0 = ElasticMatrix3D(0, 0.3), z1 = ElasticMatrix3D(E, 0.5), z2 = ElasticMatrix3D(E, -1.0), z3 = ElasticMatrix3D(E, 0.49);
    bool zero = true;
    for (double v : z0) zero = zero && v == 0;
    for (double v : z1) zero = zero && v == 0;
    for (double v : z2) zero = zero && v == 0;
    const std::array<double, 9> p0 = PlaneStressMatrix(-1, 0.3), p1 = PlaneStressMatrix(E, 0.5), p2 = PlaneStrainMatrix(E, 0.5), p3 = PlaneStrainMatrix(0, 0.3), p4 = PlaneStrainMatrix(E, -1.0), p5 = PlaneStressMatrix(E, -1.0);
    for (double v : p0) zero = zero && v == 0;
    for (double v : p1) zero = zero && v == 0;
    for (double v : p2) zero = zero && v == 0;
    for (double v : p3) zero = zero && v == 0;
    for (double v : p4) zero = zero && v == 0;
    for (double v : p5) zero = zero && v == 0;
    d8test::Check(zero && z3[0] > 1e12 && PlaneStressMatrix(E, -0.5)[0] > 0 && PlaneStrainMatrix(E, -0.5)[0] > 0, "elastic matrices: zero modulus, nu = 0.5 and nu = -1 give all zeros; nu = 0.49 and -0.5 are accepted");
    d8test::Check(Near(VonMises({100e6, 0, 0, 0, 0, 0}), 100e6, 1e-3) && Near(VonMises({0, 0, 0, 0, 0, 50e6}), 50e6 * std::sqrt(3.0), 1e-3) && Near(VonMises({100e6, 100e6, 100e6, 0, 0, 0}), 0.0, 1e-3) && Near(VonMises({0, 0, 0, 10e6, 0, 0}), 10e6 * std::sqrt(3.0), 1e-3) &&
                      Near(VonMises({0, 0, 0, 0, 10e6, 0}), 10e6 * std::sqrt(3.0), 1e-3) && Near(VonMises({100e6, -100e6, 0, 0, 0, 0}), 100e6 * std::sqrt(3.0), 1e-3) && Near(VonMises({0, 100e6, 0, 0, 0, 0}), 100e6, 1e-3) && Near(VonMises({0, 0, 100e6, 0, 0, 0}), 100e6, 1e-3),
                  "von Mises: uniaxial 100 MPa gives 100, pure shear 50 gives 86.6 (xy, yz and zx), hydrostatic gives 0, biaxial 100/-100 gives 173.2");
  }
}

}  // namespace
