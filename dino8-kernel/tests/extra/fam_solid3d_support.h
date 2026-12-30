// Shared checks of the solid3d family: one function checks one clause (a set of field groups) over the cases of one Register row.
// Expected values are in data/fam_solid3d_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <algorithm>
#include <cmath>
#include <exception>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "fam_harness.h"
#include "fam_solid3d_types.h"
#include "test_registry.h"

namespace fam_solid3d {

using dino8::kernel::BooleanOp;
using dino8::kernel::Brep;
using dino8::kernel::Mesh;
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

// What the kernel reports for one case.
struct Got {
  bool ok = false;
  std::string error;
  Mass m{};
  double mass_volume = 0.0;  // volume reported by VolumeMassProperties (B-rep only)
  bool has_mass = false;     // centroid and moments were computed (a non-empty solid)
  bool has_bb = false;
  double bb[6] = {0, 0, 0, 0, 0, 0};
  int faces = 0;
  Mass second{};  // second side of a split
  bool second_has_mass = false;
  int second_faces = 0;
  std::vector<Mass> pieces;  // separated bodies (volume and centroid only)
};

inline Mesh BoxMesh(const std::vector<double>& b) {
  Mesh m;
  const double xs[2] = {b[0], b[3]}, ys[2] = {b[1], b[4]}, zs[2] = {b[2], b[5]};
  for (int k = 0; k < 2; ++k)
    for (int j = 0; j < 2; ++j)
      for (int i = 0; i < 2; ++i)
        m.raw().m_V.Append(ON_3fPoint(static_cast<float>(xs[i]), static_cast<float>(ys[j]), static_cast<float>(zs[k])));
  const int tri[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
  for (const auto& t : tri) {
    ON_MeshFace f;
    f.vi[0] = t[0];
    f.vi[1] = t[1];
    f.vi[2] = t[2];
    f.vi[3] = t[2];
    m.raw().m_F.Append(f);
  }
  return m;
}

inline BooleanOp ToOp(int op) { return op == 0 ? BooleanOp::Union : (op == 1 ? BooleanOp::Intersection : BooleanOp::Difference); }

inline Mass FromProps(double v, double a, const dino8::kernel::MassProperties& mp) {
  return Mass{v, a, mp.centroid.x, mp.centroid.y, mp.centroid.z, mp.ixx, mp.iyy, mp.izz, mp.ixy, mp.iyz, mp.ixz};
}

inline void MeshMass(const Mesh& m, Mass& out, bool& has, int& faces) {
  faces = m.FaceCount();
  out = Mass{m.Volume(), m.Area(), 0, 0, 0, 0, 0, 0, 0, 0, 0};
  has = false;
  if (faces > 0 && out.v > 1e-9) {
    out = FromProps(out.v, out.a, m.VolumeMassProperties());
    has = true;
  }
}

inline void BrepMass(const Brep& b, Got& g) {
  const double v = b.Volume(), a = b.Area();
  const dino8::kernel::MassProperties mp = b.VolumeMassProperties();
  g.m = FromProps(v, a, mp);
  g.mass_volume = mp.volume;
  g.has_mass = true;
  const dino8::kernel::BoundingBox bb = b.GetTightBoundingBox();
  g.has_bb = true;
  g.bb[0] = bb.min.x;
  g.bb[1] = bb.min.y;
  g.bb[2] = bb.min.z;
  g.bb[3] = bb.max.x;
  g.bb[4] = bb.max.y;
  g.bb[5] = bb.max.z;
}

inline NurbsCurve ClosedPolyline(const std::vector<Point3d>& pts) {
  std::vector<Point3d> v = pts;
  v.push_back(pts.front());
  return NurbsCurve::FromControlPoints(v, 1);
}

// Builds the solid of one case and measures it. Parameter layouts:
//   box: p = x0 y0 z0 x1 y1 z1; sphere: p = centre(3) radius; cylinder: p = base(3) axis(3) radius height; cone: p = base(3) axis(3) R r height;
//   extrude: p = corner points (x y z each), q = direction; taper: p = 0 0 0 w d L draft (a rectangle in the plane z=0, direction +z);
//   revolve: p = four profile corners (12 numbers), axis point(3), axis direction(3), sweep angle, start angle;
//   mesh boolean: p, q, r = three boxes (r empty if absent), op, op2; split: p = box, q = normal(3) offset; decompose: as the boolean.
inline Got Run(const Case& c) {
  Got g;
  try {
    const std::vector<double>& p = c.p;
    switch (c.kind) {
      case kBox:
        BrepMass(Brep::Box(p[0], p[1], p[2], p[3], p[4], p[5]), g);
        break;
      case kSphere:
        BrepMass(Brep::Sphere(Point3d(p[0], p[1], p[2]), p[3]), g);
        break;
      case kSphereWelded:
        BrepMass(Brep::SphereWelded(Point3d(p[0], p[1], p[2]), p[3]), g);
        break;
      case kCylinder:
        BrepMass(Brep::CylinderWelded(Point3d(p[0], p[1], p[2]), Vector3d(p[3], p[4], p[5]), p[6], p[7]), g);
        break;
      case kCone:
        BrepMass(Brep::ConeWelded(Point3d(p[0], p[1], p[2]), Vector3d(p[3], p[4], p[5]), p[6], p[7], p[8]), g);
        break;
      case kExtrude: {
        std::vector<Point3d> pts;
        for (size_t i = 0; i + 2 < p.size(); i += 3) pts.push_back(Point3d(p[i], p[i + 1], p[i + 2]));
        BrepMass(Brep::Extrude(ClosedPolyline(pts), Vector3d(c.q[0], c.q[1], c.q[2])), g);
        break;
      }
      case kTaper: {
        const std::vector<Point3d> pts = {Point3d(p[0], p[1], p[2]), Point3d(p[0] + p[3], p[1], p[2]), Point3d(p[0] + p[3], p[1] + p[4], p[2]),
                                          Point3d(p[0], p[1] + p[4], p[2])};
        BrepMass(Brep::ExtrudeTapered(ClosedPolyline(pts), Vector3d(0, 0, p[5]), p[6]), g);
        break;
      }
      case kRevolve: {
        std::vector<Point3d> pts;
        for (int i = 0; i < 4; ++i) pts.push_back(Point3d(p[3 * i], p[3 * i + 1], p[3 * i + 2]));
        BrepMass(Brep::Revolve(ClosedPolyline(pts), Point3d(p[12], p[13], p[14]), Vector3d(p[15], p[16], p[17]), p[18], true, p[19]), g);
        break;
      }
      case kMeshBool: {
        Mesh m = dino8::kernel::BooleanCombine(BoxMesh(p), BoxMesh(c.q), ToOp(c.op));
        if (c.op2 >= 0) m = dino8::kernel::BooleanCombine(m, BoxMesh(c.r), ToOp(c.op2));
        MeshMass(m, g.m, g.has_mass, g.faces);
        break;
      }
      case kMeshSplit: {
        const auto halves = dino8::kernel::SplitByPlane(BoxMesh(p), Vector3d(c.q[0], c.q[1], c.q[2]), c.q[3]);
        MeshMass(halves.first, g.m, g.has_mass, g.faces);
        MeshMass(halves.second, g.second, g.second_has_mass, g.second_faces);
        break;
      }
      case kMeshDecompose: {
        Mesh m = dino8::kernel::BooleanCombine(BoxMesh(p), BoxMesh(c.q), ToOp(c.op));
        if (c.op2 >= 0) m = dino8::kernel::BooleanCombine(m, BoxMesh(c.r), ToOp(c.op2));
        for (const Mesh& piece : dino8::kernel::Decompose(m)) {
          Mass pm{};
          bool has = false;
          int faces = 0;
          MeshMass(piece, pm, has, faces);
          g.pieces.push_back(pm);
        }
        std::sort(g.pieces.begin(), g.pieces.end(), [](const Mass& a, const Mass& b) {
          if (std::fabs(a.cx - b.cx) > 1e-6) return a.cx < b.cx;
          if (std::fabs(a.cy - b.cy) > 1e-6) return a.cy < b.cy;
          return a.cz < b.cz;
        });
        break;
      }
      default:
        g.error = "unknown kind";
        return g;
    }
    g.ok = true;
  } catch (const std::exception& e) {
    g.error = e.what();
  }
  return g;
}

inline void Num(const char* row, const Case& c, const char* what, double got, double want, double tol) { famh::CheckNumber(row, c.label, what, got, want, tol); }

inline void CheckMass(const char* row, const Case& c, const std::string& side, const Mass& g, bool has, int faces, const Mass& w, bool empty, int mask) {
  const std::string s = side.empty() ? "" : side + " ";
  if (empty) {
    if (mask & (gV | gA)) {
      Num(row, c, (s + "volume of an empty result").c_str(), g.v, 0.0, c.tol.tv > 0 ? 1e-9 : 1e-9);
      Num(row, c, (s + "area of an empty result").c_str(), g.a, 0.0, 1e-9);
      famh::CheckNumber(row, c.label, s + "faces of an empty result", faces, 0, 0);
    }
    return;
  }
  if (mask & gV) Num(row, c, (s + "volume").c_str(), g.v, w.v, c.tol.tv);
  if (mask & gA) Num(row, c, (s + "surface area").c_str(), g.a, w.a, c.tol.ta);
  if (mask & (gC | gI)) {
    d8test::Check(has, famh::Where(row, c.label, (s + "mass properties available").c_str()).c_str());
    if (!has) return;
  }
  if (mask & gC) {
    Num(row, c, (s + "centroid x").c_str(), g.cx, w.cx, c.tol.tc);
    Num(row, c, (s + "centroid y").c_str(), g.cy, w.cy, c.tol.tc);
    Num(row, c, (s + "centroid z").c_str(), g.cz, w.cz, c.tol.tc);
  }
  if (mask & gI) {
    Num(row, c, (s + "ixx").c_str(), g.ixx, w.ixx, c.tol.ti);
    Num(row, c, (s + "iyy").c_str(), g.iyy, w.iyy, c.tol.ti);
    Num(row, c, (s + "izz").c_str(), g.izz, w.izz, c.tol.ti);
    Num(row, c, (s + "ixy").c_str(), g.ixy, w.ixy, c.tol.ti);
    Num(row, c, (s + "iyz").c_str(), g.iyz, w.iyz, c.tol.ti);
    Num(row, c, (s + "ixz").c_str(), g.ixz, w.ixz, c.tol.ti);
  }
}

// Checks the fields of `mask` for every case of the row that pins them.
inline void CheckRow(const char* row, const std::vector<Case>& cases, const char* clause, int mask) {
  (void)clause;
  for (const Case& c : cases) {
    const int m = mask & c.groups;
    if (!m && !(mask & (gCount | gPieces))) continue;
    if ((mask & (gCount | gPieces)) && c.kind != kMeshDecompose) continue;
    const Got g = Run(c);
    d8test::Check(g.ok, famh::Where(row, c.label, ("built without error " + g.error).c_str()).c_str());
    if (!g.ok) continue;
    if (c.kind == kMeshDecompose) {
      if (mask & gCount) famh::CheckNumber(row, c.label, "number of separate bodies", static_cast<double>(g.pieces.size()), static_cast<double>(c.pieces.size()), 0);
      if ((mask & gPieces) && g.pieces.size() == c.pieces.size()) {
        for (size_t i = 0; i < c.pieces.size(); ++i) {
          const std::string tag = "body " + std::to_string(i) + " ";
          Num(row, c, (tag + "volume").c_str(), g.pieces[i].v, c.pieces[i].v, c.tol.tv);
          Num(row, c, (tag + "centroid x").c_str(), g.pieces[i].cx, c.pieces[i].cx, c.tol.tc);
          Num(row, c, (tag + "centroid y").c_str(), g.pieces[i].cy, c.pieces[i].cy, c.tol.tc);
          Num(row, c, (tag + "centroid z").c_str(), g.pieces[i].cz, c.pieces[i].cz, c.tol.tc);
        }
      }
      continue;
    }
    const bool mesh = c.kind == kMeshBool || c.kind == kMeshSplit;
    if (c.kind == kMeshSplit) {
      CheckMass(row, c, "normal side", g.m, g.has_mass, g.faces, c.want, c.empty0 != 0, m);
      CheckMass(row, c, "other side", g.second, g.second_has_mass, g.second_faces, c.pieces[0], c.empty1 != 0, m);
      continue;
    }
    const bool empty = mesh && c.want.v == 0.0;
    CheckMass(row, c, "", g.m, g.has_mass, g.faces, c.want, empty, m);
    if (!mesh && (m & gV)) Num(row, c, "volume from the mass properties", g.mass_volume, c.want.v, std::max(c.tol.tv, 1e-5 * std::fabs(c.want.v)));
    if ((m & gB) && c.bb.size() == 6) {
      d8test::Check(g.has_bb, famh::Where(row, c.label, "bounding box available").c_str());
      static const char* const names[6] = {"box min x", "box min y", "box min z", "box max x", "box max y", "box max z"};
      for (int i = 0; i < 6; ++i) Num(row, c, names[i], g.bb[i], c.bb[i], c.tol.tb);
    }
  }
}

}  // namespace fam_solid3d
