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
#include "dino8/kernel/mesh.h"
#include "fam_harness.h"
#include "fam_solid3d_types.h"
#include "test_registry.h"

namespace fam_solid3d {

using dino8::kernel::BooleanOp;
using dino8::kernel::Mesh;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

// What the kernel reports for one case.
struct Got {
  bool ok = false;
  std::string error;
  Mass m{};
  bool has_mass = false;     // centroid and moments were computed (a non-empty solid)
  dino8::kernel::MassProperties props{};
  dino8::kernel::MassProperties second_props{};
  int faces = 0;
  int verts = 0;  // vertex count of a capped extrusion
  Mass second{};  // second side of a split
  bool second_has_mass = false;
  int second_faces = 0;
  std::vector<Mass> pieces;  // separated bodies (volume and centroid only)
};

inline Mesh BoxMesh(const std::vector<double>& b, bool quads = false) {
  Mesh m;
  const double xs[2] = {b[0], b[3]}, ys[2] = {b[1], b[4]}, zs[2] = {b[2], b[5]};
  for (int k = 0; k < 2; ++k)
    for (int j = 0; j < 2; ++j)
      for (int i = 0; i < 2; ++i)
        m.raw().m_V.Append(ON_3fPoint(static_cast<float>(xs[i]), static_cast<float>(ys[j]), static_cast<float>(zs[k])));
  const int tri[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
  if (quads) {  // the same six sides as quad faces (corners in the winding of the triangles above)
    const int quad[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    for (const auto& q : quad) {
      ON_MeshFace f;
      for (int i = 0; i < 4; ++i) f.vi[i] = q[i];
      m.raw().m_F.Append(f);
    }
    return m;
  }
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
  return Mass{v, a, mp.centroid.x, mp.centroid.y, mp.centroid.z, mp.ixx, mp.iyy, mp.izz, mp.ixy, mp.iyz, mp.ixz,
              mp.ixx_origin, mp.iyy_origin, mp.izz_origin, mp.ixy_origin, mp.iyz_origin, mp.ixz_origin,
              mp.principal_moments[0], mp.principal_moments[1], mp.principal_moments[2]};
}

inline void MeshMass(const Mesh& m, Mass& out, bool& has, int& faces, dino8::kernel::MassProperties* props = nullptr) {
  faces = m.FaceCount();
  out = Mass{};
  out.v = m.Volume();
  out.a = m.Area();
  has = false;
  if (faces > 0 && out.v > 1e-9) {
    const dino8::kernel::MassProperties mp = m.VolumeMassProperties();
    out = FromProps(out.v, out.a, mp);
    if (props) *props = mp;
    has = true;
  }
}

inline Got Run(const Case& c) {
  Got g;
  try {
    const std::vector<double>& p = c.p;
    const bool quad = (c.groups & gQuad) != 0;
    switch (c.kind) {
      case kMeshExtrude: {
        Mesh cap;
        const size_t n = (p.size() - 1) / 2;
        for (size_t i = 0; i < n; ++i) cap.raw().m_V.Append(ON_3fPoint(static_cast<float>(p[1 + 2 * i]), static_cast<float>(p[2 + 2 * i]), static_cast<float>(p[0])));
        if (quad) {  // quad faces, four indices each
          for (size_t i = 0; i + 3 < c.r.size(); i += 4) {
            ON_MeshFace f;
            for (size_t k = 0; k < 4; ++k) f.vi[k] = static_cast<int>(c.r[i + k]);
            cap.raw().m_F.Append(f);
          }
        } else {
          for (size_t i = 0; i + 2 < c.r.size(); i += 3) {
            ON_MeshFace f;
            f.vi[0] = static_cast<int>(c.r[i]);
            f.vi[1] = static_cast<int>(c.r[i + 1]);
            f.vi[2] = static_cast<int>(c.r[i + 2]);
            f.vi[3] = f.vi[2];
            cap.raw().m_F.Append(f);
          }
        }
        Mesh solid = Mesh::ExtrudeCappedSolid(cap, Vector3d(c.q[0], c.q[1], c.q[2]));
        g.verts = solid.raw().m_V.Count();
        MeshMass(solid, g.m, g.has_mass, g.faces, &g.props);
        break;
      }
      case kMeshBool: {
        Mesh m = dino8::kernel::BooleanCombine(BoxMesh(p, quad), BoxMesh(c.q), ToOp(c.op));
        if (c.op2 >= 0) m = dino8::kernel::BooleanCombine(m, BoxMesh(c.r, quad), ToOp(c.op2));
        MeshMass(m, g.m, g.has_mass, g.faces, &g.props);
        break;
      }
      case kMeshSplit: {
        const auto halves = dino8::kernel::SplitByPlane(BoxMesh(p, quad), Vector3d(c.q[0], c.q[1], c.q[2]), c.q[3]);
        MeshMass(halves.first, g.m, g.has_mass, g.faces, &g.props);
        MeshMass(halves.second, g.second, g.second_has_mass, g.second_faces, &g.second_props);
        break;
      }
      case kMeshDecompose: {
        Mesh m = dino8::kernel::BooleanCombine(BoxMesh(p, quad), BoxMesh(c.q), ToOp(c.op));
        if (c.op2 >= 0) m = dino8::kernel::BooleanCombine(m, BoxMesh(c.r, quad), ToOp(c.op2));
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

inline void CheckMass(const char* row, const Case& c, const std::string& side, const Mass& g, const dino8::kernel::MassProperties& props, bool has, int faces, const Mass& w, bool empty, int mask) {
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
    // the same moments about the origin and the principal moments (ascending), the radii of gyration and the principal axes
    Num(row, c, (s + "ixx about the origin").c_str(), g.oxx, w.oxx, c.tol.ti * 2);
    Num(row, c, (s + "iyy about the origin").c_str(), g.oyy, w.oyy, c.tol.ti * 2);
    Num(row, c, (s + "izz about the origin").c_str(), g.ozz, w.ozz, c.tol.ti * 2);
    Num(row, c, (s + "ixy about the origin").c_str(), g.oxy, w.oxy, c.tol.ti * 2);
    Num(row, c, (s + "iyz about the origin").c_str(), g.oyz, w.oyz, c.tol.ti * 2);
    Num(row, c, (s + "ixz about the origin").c_str(), g.oxz, w.oxz, c.tol.ti * 2);
    const double pw[3] = {w.p0, w.p1, w.p2};
    const double pg[3] = {g.p0, g.p1, g.p2};
    for (int k = 0; k < 3; ++k) {
      Num(row, c, (s + "principal moment " + std::to_string(k)).c_str(), pg[k], pw[k], c.tol.ti * 2);
      Num(row, c, (s + "radius of gyration " + std::to_string(k)).c_str(), props.radii_of_gyration[static_cast<size_t>(k)], std::sqrt(std::max(pw[k], 0.0) / w.v),
          1e-5 * (1.0 + std::sqrt(std::max(pw[k], 0.0) / w.v)));
    }
    // each principal axis is a unit vector with tensor * axis = moment * axis (tensor from the expected values), and the three form a right-handed frame
    const double T[3][3] = {{w.ixx, -w.ixy, -w.ixz}, {-w.ixy, w.iyy, -w.iyz}, {-w.ixz, -w.iyz, w.izz}};
    for (int k = 0; k < 3; ++k) {
      const dino8::kernel::Vector3d a = props.principal_axes[static_cast<size_t>(k)];
      const double av[3] = {a.x, a.y, a.z};
      Num(row, c, (s + "length of principal axis " + std::to_string(k)).c_str(), a.Length(), 1.0, 1e-9);
      double resid = 0.0;
      for (int i = 0; i < 3; ++i) resid = std::max(resid, std::fabs(T[i][0] * av[0] + T[i][1] * av[1] + T[i][2] * av[2] - pw[k] * av[i]));
      Num(row, c, (s + "residual of tensor times principal axis " + std::to_string(k)).c_str(), resid, 0.0, c.tol.ti * 4);
    }
    const dino8::kernel::Vector3d x = dino8::kernel::Vector3d(ON_CrossProduct(props.principal_axes[0], props.principal_axes[1]));
    Num(row, c, (s + "frame is right-handed").c_str(), (x - props.principal_axes[2]).Length(), 0.0, 1e-9);
  }
}

// Checks the fields of `mask` for every case of the row that pins them.
inline void CheckRow(const char* row, const std::vector<Case>& cases, const char* clause, int mask) {
  (void)clause;
  for (const Case& c : cases) {
    const int m = mask & c.groups;
    if ((mask & gRefuse) && (c.groups & gRefuse)) {
      const Got r = Run(c);
      d8test::Check(!r.ok && !r.error.empty(), famh::Where(row, c.label, "refused with a message").c_str());
      continue;
    }
    if (!m && !(mask & (gCount | gPieces))) continue;
    if ((mask & (gCount | gPieces)) && c.kind != kMeshDecompose) continue;
    const Got g = Run(c);
    d8test::Check(g.ok, famh::Where(row, c.label, ("built without error " + g.error).c_str()).c_str());
    if (!g.ok) continue;
    if ((m & gTopo) && c.kind == kMeshExtrude) {
      famh::CheckNumber(row, c.label, "vertex count of the capped solid", g.verts, c.nverts, 0);
      famh::CheckNumber(row, c.label, "face count of the capped solid", g.faces, c.nfaces, 0);
    }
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
    (void)mesh;
    if (c.kind == kMeshSplit) {
      CheckMass(row, c, "normal side", g.m, g.props, g.has_mass, g.faces, c.want, c.empty0 != 0, m);
      CheckMass(row, c, "other side", g.second, g.second_props, g.second_has_mass, g.second_faces, c.pieces[0], c.empty1 != 0, m);
      continue;
    }
    const bool empty = c.kind == kMeshBool && c.want.v == 0.0;
    CheckMass(row, c, "", g.m, g.props, g.has_mass, g.faces, c.want, empty, m);
  }
}

}  // namespace fam_solid3d
