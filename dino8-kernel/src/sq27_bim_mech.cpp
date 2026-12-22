#include "dino8/kernel/sq27_bim_mech.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>

namespace dino8::kernel::sq27 {

namespace {

constexpr double kPi = 3.14159265358979323846;

MV3 Sub(const MV3& a, const MV3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
MV3 Scale(const MV3& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
MV3 Add(const MV3& a, const MV3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
double Dot(const MV3& a, const MV3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
MV3 Cross(const MV3& a, const MV3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Length(const MV3& a) { return std::sqrt(Dot(a, a)); }

// unit(a cross b) when neither vector is zero and the sine of the angle between them is at least 1e-9; false otherwise. Used instead of projecting a vector
// perpendicular to another one, which loses all its digits when the two are nearly parallel.
bool UnitCross(const MV3& a, const MV3& b, MV3& out) {
  const double la = Length(a), lb = Length(b);
  if (!(la > 0) || !(lb > 0)) return false;
  const MV3 c = Cross(a, b);
  const double lc = Length(c);
  if (lc / (la * lb) < 1e-9) return false;
  out = Scale(c, 1.0 / lc);
  return true;
}

PressureResult Accumulate(const std::vector<MV3>& vertices, const std::vector<std::array<int, 3>>& triangles, const std::vector<double>& pressure, bool single) {
  PressureResult r;
  const int nv = static_cast<int>(vertices.size());
  for (const auto& t : triangles)
    for (int k = 0; k < 3; ++k)
      if (t[k] < 0 || t[k] >= nv) {
        r.error = "a triangle uses a vertex that does not exist";
        return r;
      }
  if (!single && pressure.size() != triangles.size()) {
    r.error = "one pressure per triangle is needed";
    return r;
  }
  r.force.assign(vertices.size(), MV3());
  for (size_t i = 0; i < triangles.size(); ++i) {
    const auto& t = triangles[i];
    const MV3 cr = Cross(Sub(vertices[t[1]], vertices[t[0]]), Sub(vertices[t[2]], vertices[t[0]]));  // twice the area vector
    const double p = single ? pressure[0] : pressure[i];
    const MV3 share = Scale(cr, p / 6.0);   // p x (area vector) / 3
    for (int k = 0; k < 3; ++k) r.force[t[k]] = Add(r.force[t[k]], share);
    r.total_area += 0.5 * Length(cr);
  }
  r.ok = true;
  return r;
}

}  // namespace

PressureResult PressureForces(const std::vector<MV3>& vertices, const std::vector<std::array<int, 3>>& triangles, double pressure) {
  return Accumulate(vertices, triangles, std::vector<double>(1, pressure), true);
}

PressureResult PressureForcesPerTriangle(const std::vector<MV3>& vertices, const std::vector<std::array<int, 3>>& triangles, const std::vector<double>& pressure) {
  return Accumulate(vertices, triangles, pressure, false);
}

FrameResult BeamAxes(const MV3& a, const MV3& b, bool has_reference, const MV3& reference, double roll_degrees) {
  FrameResult r;
  const MV3 d = Sub(b, a);
  const double len = Length(d);
  if (!(len > 0)) {
    r.error = "beam of zero length";
    return r;
  }
  const MV3 x = Scale(d, 1.0 / len);
  MV3 y;                                   // y = z x x, and z follows the reference: z x x = reference x x
  if (has_reference) {
    if (!UnitCross(reference, x, y)) {
      r.error = "reference vector is zero or parallel to the beam";
      return r;
    }
  } else if (!UnitCross({0, 0, 1}, x, y)) {
    UnitCross({1, 0, 0}, x, y);
  }
  const MV3 z = Cross(x, y);
  const double c = std::cos(roll_degrees * kPi / 180.0), s = std::sin(roll_degrees * kPi / 180.0);
  r.frame.x = x;
  r.frame.y = Add(Scale(y, c), Scale(z, s));
  r.frame.z = Sub(Scale(z, c), Scale(y, s));
  r.ok = true;
  return r;
}

FrameResult ShellAxes(const MV3& p0, const MV3& p1, const MV3& p2, bool has_reference, const MV3& reference, double roll_degrees) {
  FrameResult r;
  const MV3 n = Cross(Sub(p1, p0), Sub(p2, p0));
  const double ln = Length(n);
  if (!(ln > 0)) {
    r.error = "degenerate triangle";
    return r;
  }
  const MV3 z = Scale(n, 1.0 / ln);
  MV3 y;                                   // y = z x x, and x follows the reference: z x x = z x reference
  if (has_reference) {
    if (!UnitCross(z, reference, y)) {
      r.error = "reference vector is zero or parallel to the normal";
      return r;
    }
  } else if (!UnitCross(z, {1, 0, 0}, y)) {
    UnitCross(z, {0, 1, 0}, y);
  }
  const MV3 x = Cross(y, z);
  const double c = std::cos(roll_degrees * kPi / 180.0), s = std::sin(roll_degrees * kPi / 180.0);
  r.frame.x = Add(Scale(x, c), Scale(y, s));
  r.frame.y = Sub(Scale(y, c), Scale(x, s));
  r.frame.z = z;
  r.ok = true;
  return r;
}

MV3 LocalToGlobal(const Frame& f, const MV3& l) { return Add(Add(Scale(f.x, l.x), Scale(f.y, l.y)), Scale(f.z, l.z)); }
MV3 GlobalToLocal(const Frame& f, const MV3& g) { return {Dot(g, f.x), Dot(g, f.y), Dot(g, f.z)}; }

MV3 CantileverTipDeflection(const Frame& f, double length, double youngs_modulus, double iy, double iz, const MV3& global_load) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!(youngs_modulus > 0) || !(length > 0) || !(iy > 0) || !(iz > 0)) return {nan, nan, nan};
  const MV3 p = GlobalToLocal(f, global_load);
  const double k = length * length * length / (3.0 * youngs_modulus);
  return LocalToGlobal(f, {0.0, p.y * k / iz, p.z * k / iy});
}

ElasticMaterial LookupElastic(const std::string& name) {
  ElasticMaterial m;
  if (name == "steel") {
    m.youngs = 210e9; m.poisson = 0.3; m.density = 7850;
  } else if (name == "aluminium") {
    m.youngs = 70e9; m.poisson = 0.3; m.density = 2700;
  } else if (name.size() >= 5 && name[0] == 'C' && name.find('/') != std::string::npos) {
    // EN 1992-1-1 table 3.1: class C<fck>/<fcu> and the secant modulus Ecm in GPa.
    struct Cls {
      int fck, fcu;
      double ecm_gpa;
    };
    static const Cls kCls[] = {{20, 25, 30}, {25, 30, 31}, {30, 37, 33}, {35, 45, 34}, {40, 50, 35}, {45, 55, 36},
                               {50, 60, 37}, {55, 67, 38}, {60, 75, 39}, {70, 85, 41}, {80, 95, 42}, {90, 105, 44}};
    int fck = 0, fcu = 0;
    char extra = 0;
    if (std::sscanf(name.c_str(), "C%d/%d%c", &fck, &fcu, &extra) != 2) return m;
    bool known = false;
    for (const Cls& c : kCls)
      if (c.fck == fck && c.fcu == fcu) {
        known = true;
        m.youngs = c.ecm_gpa * 1e9;
      }
    if (!known) return m;
    m.poisson = 0.2;
    m.density = 2500;
  } else {
    return m;
  }
  m.shear = m.youngs / (2.0 * (1.0 + m.poisson));
  m.found = true;
  return m;
}

double SteelStress(const SteelLaw& law, SteelState& st, double strain) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!(law.youngs > 0) || !(law.yield > 0) || law.hardening < 0 || law.hardening >= law.youngs) return nan;
  const double e = law.youngs, h = law.hardening;
  const double kiso = e * h / (e - h);                       // isotropic hardening modulus giving the tangent slope h
  const double trial = e * (strain - st.plastic_strain);
  const double limit = law.yield + kiso * st.accumulated;
  const double f = std::fabs(trial) - limit;
  if (f <= 0) return trial;
  const double dgamma = f / (e + kiso);
  const double sign = trial > 0 ? 1.0 : -1.0;
  st.plastic_strain += dgamma * sign;
  st.accumulated += dgamma;
  return sign * (law.yield + kiso * st.accumulated);
}

ConcreteDiagram ConcreteParabolaRectangle(double fck, double alpha_cc, double gamma_c) {
  ConcreteDiagram d;
  if (!(fck >= 12.0) || !(fck <= 90.0) || !(alpha_cc > 0) || !(gamma_c > 0)) return d;
  d.fcd = alpha_cc * fck * 1e6 / gamma_c;
  if (fck <= 50.0) {
    d.ec2 = 2.0e-3;
    d.ecu2 = 3.5e-3;
    d.n = 2.0;
  } else {
    const double q = std::pow((90.0 - fck) / 100.0, 4);
    d.ec2 = (2.0 + 0.085 * std::pow(fck - 50.0, 0.53)) * 1e-3;
    d.ecu2 = (2.6 + 35.0 * q) * 1e-3;
    if (d.ec2 > d.ecu2) d.ec2 = d.ecu2;
    d.n = 1.4 + 23.4 * q;
  }
  d.ok = true;
  return d;
}

double ConcreteStress(const ConcreteDiagram& d, double strain) {
  if (!d.ok) return std::numeric_limits<double>::quiet_NaN();
  if (strain < 0 || strain > d.ecu2) return 0.0;
  if (strain >= d.ec2) return d.fcd;
  return d.fcd * (1.0 - std::pow(1.0 - strain / d.ec2, d.n));
}

std::array<double, 36> ElasticMatrix3D(double e, double nu) {
  std::array<double, 36> m{};
  if (!(e > 0) || !(nu > -1.0) || !(nu < 0.5)) return m;
  const double lambda = e * nu / ((1.0 + nu) * (1.0 - 2.0 * nu)), g = e / (2.0 * (1.0 + nu));
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) m[static_cast<size_t>(i * 6 + j)] = (i == j) ? lambda + 2.0 * g : lambda;
  for (int i = 3; i < 6; ++i) m[static_cast<size_t>(i * 6 + i)] = g;
  return m;
}

std::array<double, 9> PlaneStressMatrix(double e, double nu) {
  std::array<double, 9> m{};
  if (!(e > 0) || !(nu > -1.0) || !(nu < 0.5)) return m;
  const double f = e / (1.0 - nu * nu);
  m[0] = f;
  m[1] = f * nu;
  m[3] = f * nu;
  m[4] = f;
  m[8] = f * (1.0 - nu) / 2.0;
  return m;
}

std::array<double, 9> PlaneStrainMatrix(double e, double nu) {
  std::array<double, 9> m{};
  if (!(e > 0) || !(nu > -1.0) || !(nu < 0.5)) return m;
  const double lambda = e * nu / ((1.0 + nu) * (1.0 - 2.0 * nu)), g = e / (2.0 * (1.0 + nu));
  m[0] = lambda + 2.0 * g;
  m[1] = lambda;
  m[3] = lambda;
  m[4] = lambda + 2.0 * g;
  m[8] = g;
  return m;
}

double VonMises(const std::array<double, 6>& s) {
  const double a = s[0] - s[1], b = s[1] - s[2], c = s[2] - s[0];
  return std::sqrt(0.5 * (a * a + b * b + c * c) + 3.0 * (s[3] * s[3] + s[4] * s[4] + s[5] * s[5]));
}

}  // namespace dino8::kernel::sq27
