#pragma once

#include <array>
#include <string>
#include <vector>

namespace dino8::kernel::sq27 {

// SQ27 bim: mechanics of membranes, frames and materials. Plain numbers in one consistent unit system.
struct MV3 {
  double x = 0, y = 0, z = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Pressure on a triangle mesh. The pressure acts along the normal of every triangle: the unit normal of (b - a) x (c - a), so a positive pressure
// pushes along the right-hand normal of the vertex order (outwards on a mesh wound counter-clockwise seen from outside). A triangle of area A
// carries a force p A in total, shared equally by its three vertices.
struct PressureResult {
  bool ok = false;
  std::string error;
  std::vector<MV3> force;      // one per vertex
  double total_area = 0;       // sum of the triangle areas
};
// The same pressure on every triangle. Refused (ok false): an index outside the vertex list.
PressureResult PressureForces(const std::vector<MV3>& vertices, const std::vector<std::array<int, 3>>& triangles, double pressure);
// A pressure per triangle (one value for every triangle, else refused).
PressureResult PressureForcesPerTriangle(const std::vector<MV3>& vertices, const std::vector<std::array<int, 3>>& triangles, const std::vector<double>& pressure);

// ---------------------------------------------------------------------------------------------------------------------------
// Local coordinate systems of beams and shells.
struct Frame {
  MV3 x, y, z;   // right-handed orthonormal axes: x cross y = z
};
struct FrameResult {
  bool ok = false;
  std::string error;
  Frame frame;
};
// Beam from a to b. x = unit(b - a). The reference vector fixes the local z axis: z0 = the reference with its x component removed, normalised;
// without a reference it is the global Z, or for a beam within 1e-9 (sine of the angle) of the global Z direction the global X. y = z x x. The roll angle
// (degrees) then turns y and z about x in the right-handed sense: y' = cos(r) y + sin(r) z, z' = cos(r) z - sin(r) y. Refused: a beam of zero length,
// a zero reference or one parallel to the beam (sine of the angle below 1e-9).
FrameResult BeamAxes(const MV3& a, const MV3& b, bool has_reference, const MV3& reference, double roll_degrees);
// Shell from the triangle (p0, p1, p2): z = unit((p1 - p0) x (p2 - p0)); the local x is the reference projected into the plane of the triangle and
// normalised (without reference the global X, or the global Y when the normal is within 1e-9 of the X direction); y = z x x. The roll turns x and y
// about z: x' = cos(r) x + sin(r) y, y' = cos(r) y - sin(r) x. Refused: a degenerate triangle, a zero reference or one parallel to the normal.
FrameResult ShellAxes(const MV3& p0, const MV3& p1, const MV3& p2, bool has_reference, const MV3& reference, double roll_degrees);
MV3 LocalToGlobal(const Frame& f, const MV3& local);
MV3 GlobalToLocal(const Frame& f, const MV3& global);
// Tip deflection (global components) of a cantilever of length L along local x under a global tip load: bending along local z is resisted by Iy,
// along local y by Iz: d_z = P_z L^3 / (3 E Iy), d_y = P_y L^3 / (3 E Iz) in local components, the axial part is left out. NaN components when
// E, L, Iy or Iz is not positive.
MV3 CantileverTipDeflection(const Frame& f, double length, double youngs_modulus, double iy, double iz, const MV3& global_load);

// ---------------------------------------------------------------------------------------------------------------------------
// Material models.
// Elastic library: "steel" E 210 GPa, nu 0.3, density 7850; "aluminium" E 70 GPa, nu 0.3, density 2700 (EN 1993-1-1 3.2.6, EN 1999-1-1 3.2.5); concrete
// classes "C20/25", "C25/30", "C30/37", "C35/45", "C40/50", "C45/55", "C50/60", "C55/67", "C60/75", "C70/85", "C80/95", "C90/105" with the secant modulus Ecm
// of that table (30, 31, 33, 34, 35, 36, 37, 38, 39, 41, 42, 44 GPa), nu 0.2,
// density 2500 (EN 1992-1-1 table 3.1). Pa, kg/m3.
struct ElasticMaterial {
  bool found = false;
  double youngs = 0, poisson = 0, density = 0, shear = 0;   // shear = E / (2 (1 + nu))
};
ElasticMaterial LookupElastic(const std::string& name);
// Uniaxial steel with linear isotropic hardening: elastic with E up to the yield stress fy, then the stress rises with the slope H (H = 0 is
// elastic-perfectly plastic), in tension and compression, unloading and reloading elastic with E. `strain` is the total strain at the end of the
// step; the state carries the plastic strain and the accumulated plastic strain. Returns NaN for E <= 0, fy <= 0 or H < 0 or H >= E.
struct SteelLaw {
  double youngs = 210e9, yield = 355e6, hardening = 0;
};
struct SteelState {
  double plastic_strain = 0, accumulated = 0;
};
double SteelStress(const SteelLaw& law, SteelState& state, double strain);
// Concrete in compression, parabola-rectangle diagram (EN 1992-1-1 3.1.7): strain positive in compression, stress positive in compression.
// fcd = alpha_cc fck / gamma_c. 0 <= e <= ec2: fcd (1 - (1 - e/ec2)^n); ec2 <= e <= ecu2: fcd; e < 0 (tension): 0; e > ecu2 (crushed): 0.
// fck <= 50 MPa: ec2 = 2.0 permille, ecu2 = 3.5 permille, n = 2; fck > 50: ec2 = 2.0 + 0.085 (fck - 50)^0.53 permille, ecu2 = 2.6 + 35 ((90 - fck)/100)^4
// permille, n = 1.4 + 23.4 ((90 - fck)/100)^4, ec2 never above ecu2. fck in MPa from 12 to 90; NaN outside, or for alpha_cc or gamma_c not positive.
struct ConcreteDiagram {
  bool ok = false;
  double fcd = 0, ec2 = 0, ecu2 = 0, n = 0;
};
ConcreteDiagram ConcreteParabolaRectangle(double fck_mpa, double alpha_cc, double gamma_c);
double ConcreteStress(const ConcreteDiagram& d, double strain);
// Multi-axial elastic matrices of an isotropic material, Voigt order (xx, yy, zz, yz, zx, xy) with engineering shear strains: D(0,0) = lambda + 2G,
// D(0,1) = lambda, D(3,3) = G, lambda = E nu / ((1 + nu)(1 - 2 nu)), G = E / (2 (1 + nu)). Row-major 6x6; all zero for E <= 0 or nu outside (-1, 0.5).
std::array<double, 36> ElasticMatrix3D(double youngs, double poisson);
// Plane stress (xx, yy, xy): E / (1 - nu^2) [[1, nu, 0], [nu, 1, 0], [0, 0, (1 - nu)/2]]; plane strain: lambda + 2G, lambda, G in the same layout.
// Row-major 3x3; zero for the same invalid input.
std::array<double, 9> PlaneStressMatrix(double youngs, double poisson);
std::array<double, 9> PlaneStrainMatrix(double youngs, double poisson);
// Von Mises equivalent stress of (xx, yy, zz, yz, zx, xy).
double VonMises(const std::array<double, 6>& stress);

}  // namespace dino8::kernel::sq27
