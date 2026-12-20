// Squad "flow", wave 11: the Mesh to Points frame outputs (Normal, Tangent, Rotation). Builds real Flow graphs around the
// component, solves them headlessly, saves to .dflow text, reloads and solves again. Expected values come from symmetry
// arguments and hand-worked frames written below; the Euler-angle output is checked by rebuilding the rotation matrix in the
// test with the published XYZ convention R = Rz(c) Ry(b) Rx(a) and applying it to the axes.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
// Each component documents itself: the palette entry carries a description of what it does and which corners it settles.
bool Documented(const std::string& type) {
  const NodeDef* d = Palette(type);
  return d && d->description.size() > 60;
}

struct V3 { double x, y, z; };
double Dist3(const V3& a, const V3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

struct Solid {
  std::string name;
  std::vector<V3> v;
  std::vector<std::vector<int>> f;  // triangles or quads, in the stated winding
  ON_3dPoint inside{0, 0, 0};       // when set orientation is fixed to face away from this point (closed solids)
  bool orient = false;
};

Value MeshValue(const Solid& s) {
  dino8::kernel::Mesh m;
  ON_Mesh& r = m.raw();
  for (const V3& p : s.v) r.m_V.Append(ON_3fPoint(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)));
  for (std::vector<int> ring : s.f) {
    if (s.orient) {
      ON_3dVector n(0, 0, 0);
      ON_3dPoint c(0, 0, 0);
      for (size_t i = 0; i < ring.size(); ++i) {
        const V3& a = s.v[static_cast<size_t>(ring[i])];
        const V3& b = s.v[static_cast<size_t>(ring[(i + 1) % ring.size()])];
        n.x += (a.y - b.y) * (a.z + b.z); n.y += (a.z - b.z) * (a.x + b.x); n.z += (a.x - b.x) * (a.y + b.y);
        c += ON_3dVector(a.x, a.y, a.z);
      }
      c = c / static_cast<double>(ring.size());
      if (ON_DotProduct(n, c - s.inside) < 0) std::reverse(ring.begin(), ring.end());
    }
    ON_MeshFace face;
    face.vi[0] = ring[0]; face.vi[1] = ring[1]; face.vi[2] = ring[2]; face.vi[3] = ring.size() == 4 ? ring[3] : ring[2];
    r.m_F.Append(face);
  }
  return Value::MeshV(m);
}

// The test's own Euler to matrix: R = Rz(c) Ry(b) Rx(a), returned as R[row][col].
std::array<std::array<double, 3>, 3> EulerXYZ(double a, double b, double c) {
  const double ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b), cc = std::cos(c), sc = std::sin(c);
  return {{{cb * cc, sa * sb * cc - ca * sc, ca * sb * cc + sa * sc}, {cb * sc, sa * sb * sc + ca * cc, ca * sb * sc - sa * cc}, {-sb, sa * cb, ca * cb}}};
}
ON_3dVector Col(const std::array<std::array<double, 3>, 3>& R, int c) { return ON_3dVector(R[0][static_cast<size_t>(c)], R[1][static_cast<size_t>(c)], R[2][static_cast<size_t>(c)]); }
double Dist(const ON_3dVector& a, const ON_3dVector& b) { return (a - b).Length(); }

std::vector<Solid> Fixtures() {
  std::vector<Solid> out;
  {  // 1: unit square facing +Z
    Solid s; s.name = "square +Z"; s.v = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}; s.f = {{0, 1, 2, 3}}; out.push_back(s);
  }
  {  // 2: unit square facing -Z
    Solid s; s.name = "square -Z"; s.v = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}; s.f = {{0, 3, 2, 1}}; out.push_back(s);
  }
  {  // 3: triangle in the plane x = 0 facing +X: (0,0,0)(0,1,0)(0,0,1): (b-a)x(c-a) = (0,1,0)x(0,0,1) = (1,0,0)
    Solid s; s.name = "triangle +X"; s.v = {{0, 0, 0}, {0, 1, 0}, {0, 0, 1}}; s.f = {{0, 1, 2}}; out.push_back(s);
  }
  {  // 4: the same triangle facing -X
    Solid s; s.name = "triangle -X"; s.v = {{0, 0, 0}, {0, 1, 0}, {0, 0, 1}}; s.f = {{0, 2, 1}}; out.push_back(s);
  }
  {  // 5: cube [-1,1]^3
    Solid s; s.name = "cube"; s.orient = true;
    for (int i = 0; i < 8; ++i) s.v.push_back(V3{(i & 1) ? 1.0 : -1.0, (i & 2) ? 1.0 : -1.0, (i & 4) ? 1.0 : -1.0});
    s.f = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
    out.push_back(s);
  }
  {  // 6: octahedron
    Solid s; s.name = "octahedron"; s.orient = true;
    s.v = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int x : {0, 1}) for (int y : {2, 3}) for (int z : {4, 5}) s.f.push_back({x, y, z});
    out.push_back(s);
  }
  {  // 7: regular tetrahedron
    Solid s; s.name = "tetrahedron"; s.orient = true;
    s.v = {{1, 1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, -1, 1}};
    s.f = {{0, 1, 2}, {0, 1, 3}, {0, 2, 3}, {1, 2, 3}};
    out.push_back(s);
  }
  {  // 8: icosahedron from the golden-ratio vertices; faces are the triples of mutually adjacent vertices (edge 2)
    Solid s; s.name = "icosahedron"; s.orient = true;
    const double phi = (1.0 + std::sqrt(5.0)) / 2.0;
    for (int a : {-1, 1}) for (int b : {-1, 1}) { s.v.push_back(V3{0.0, a * 1.0, b * phi}); s.v.push_back(V3{a * 1.0, b * phi, 0.0}); s.v.push_back(V3{b * phi, 0.0, a * 1.0}); }
    for (int i = 0; i < 12; ++i) for (int j = i + 1; j < 12; ++j) for (int k = j + 1; k < 12; ++k) {
      auto adj = [&](int p, int q) { return std::fabs(Dist3(s.v[static_cast<size_t>(p)], s.v[static_cast<size_t>(q)]) - 2.0) < 1e-9; };
      if (adj(i, j) && adj(j, k) && adj(i, k)) s.f.push_back({i, j, k});
    }
    out.push_back(s);
  }
  {  // 9: square pyramid, base z = 0 [-1,1]^2, apex (0,0,1)
    Solid s; s.name = "pyramid"; s.orient = true; s.inside = ON_3dPoint(0, 0, 0.25);
    s.v = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}, {0, 0, 1}};
    s.f = {{0, 1, 2, 3}, {0, 1, 4}, {1, 2, 4}, {2, 3, 4}, {3, 0, 4}};
    out.push_back(s);
  }
  {  // 10: a mesh with a loose vertex (no face): vertex 3
    Solid s; s.name = "loose vertex"; s.v = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {5, 5, 5}}; s.f = {{0, 1, 2}}; out.push_back(s);
  }
  {  // two faces of different corner angles at vertex 0: A = (0,0,0)(1,0,0)(0,1,0) normal +Z with angle 90 degrees, B = (0,0,0)(0,1,0)(-1,1,1) normal (1,0,1)/sqrt2 with angle acos(1/sqrt3)
    Solid s; s.name = "weighted corner"; s.v = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 1, 1}}; s.f = {{0, 1, 2}, {0, 2, 3}}; out.push_back(s);
  }
  for (double phi : {1e-7, -1e-7, 1e-3}) {  // 11, 12: a triangle with normal (cos phi, 0, sin phi), almost along X (near the gimbal case of the Euler angles)
    Solid s; s.name = "triangle tilted " + std::to_string(phi); s.v = {{0, 0, 0}, {0, 1, 0}, {-std::sin(phi), 0, std::cos(phi)}}; s.f = {{0, 1, 2}}; out.push_back(s);
  }
  {  // the normal is almost along X with a sideways tilt of 4.9e-11 (a triangle (0,0,0) (4.9e-11,1,0) (-7e-6,0,1): the cross product is (1, -4.9e-11, 7e-6)): the tangent is
     // (7e-6, 7e-6, -1) made unit, a quarter of a degree away from the gimbal axis and 45 degrees round it, which the Euler angles must still reproduce within 1e-6
    Solid s; s.name = "near gimbal slanted"; s.v = {{0, 0, 0}, {4.9e-11, 1, 0}, {-7e-6, 0, 1}}; s.f = {{0, 1, 2}}; out.push_back(s);
  }
  return out;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-REQ-0036 Mesh to Points: tangent, normal and rotation outputs like Curve to Points.
// Clauses: (1) Normal per vertex, unit length within 1e-6, equal to the angle-weighted average of the face normals of its faces; (2) Tangent per vertex: the world X axis made perpendicular
// to the Normal (world Y when the Normal is along X), unit length and perpendicular to the Normal within 1e-6; (3) Rotation per vertex: Euler XYZ angles whose rotation matrix maps
// X -> Tangent, Y -> Normal x Tangent, Z -> Normal within 1e-6, i.e. an orthonormal right-handed frame; (4) a vertex with no face gets Normal +Z and the identity rotation;
// (5) Points output is still the vertices (count and positions); (6) the outputs are in vertex order, one value per vertex.
// Oracle (12 meshes): the analytic frames of symmetric solids (all hand-derived):
//   square +Z: n = (0,0,1), t = (1,0,0), b = n x t = (0,1,0), rotation = identity (0,0,0);   square -Z: n = (0,0,-1), t = (1,0,0), b = (0,-1,0);
//   triangle +X: n = (1,0,0), X cannot be made perpendicular so t = (0,1,0), b = n x t = (0,0,1);   triangle -X: n = (-1,0,0), t = (0,1,0), b = (0,0,-1);
//   cube: every vertex normal is (sx,sy,sz)/sqrt(3) (three right angles at the vertex, face normals along the axes, equal weights) and t = (2, -sx sy, -sx sz)/sqrt(6)
//         (X - (X.n) n = (1,0,0) - (sx/3)(sx,sy,sz) = (2/3, -sx sy/3, -sx sz/3), whose length is sqrt(6)/3);
//   octahedron, tetrahedron, icosahedron (vertex-transitive solids centred on the origin): the vertex normal is the radial direction p/|p| by symmetry (a rotation about the
//         radial axis maps the vertex neighbourhood to itself, so the weighted sum has no tangential part);
//   weighted corner: vertex 0 of two triangles with corner angles pi/2 (normal +Z) and acos(1/sqrt3) (normal (1,0,1)/sqrt2): n = (theta/sqrt2, 0, pi/2 + theta/sqrt2) made unit, so a plain sum of face normals is told apart from the angle-weighted one;
//   pyramid apex: n = (0,0,1) (the four side faces are symmetric about the Z axis), t = (1,0,0);
//   loose vertex: n = (0,0,1), t = (1,0,0), rotation (0,0,0);
//   tilted triangles: n = (cos phi, 0, sin phi) with phi = 1e-7, -1e-7 and 1e-3, t = X - cos(phi) n = sin(phi) (sin(phi), 0, -cos(phi)) made unit = sign(phi) (sin phi, 0, -cos phi): the tangent points to -Z for a positive phi and to +Z for a negative one.
D8_EXTRA_TEST(Sq11FlowMeshToPointsFrameOutputs) {
  Chk(InPalette("Mesh to Points", "Blender Geometry", "Mesh"), "Mesh to Points is in the palette under Blender Geometry > Mesh");
  Chk(Documented("Mesh to Points"), "Mesh to Points carries a description in the palette");
  const std::vector<Solid> solids = Fixtures();
  Chk(solids.size() >= 10, "at least 10 meshes are checked (" + std::to_string(solids.size()) + ")");
  auto expect_for = [&](const Solid& s, size_t vi, ON_3dVector& n, ON_3dVector& t, bool& have) {
    have = true;
    const V3& p = s.v[vi];
    if (s.name == "square +Z") { n = ON_3dVector(0, 0, 1); t = ON_3dVector(1, 0, 0); }
    else if (s.name == "square -Z") { n = ON_3dVector(0, 0, -1); t = ON_3dVector(1, 0, 0); }
    else if (s.name == "triangle +X") { n = ON_3dVector(1, 0, 0); t = ON_3dVector(0, 1, 0); }
    else if (s.name == "triangle -X") { n = ON_3dVector(-1, 0, 0); t = ON_3dVector(0, 1, 0); }
    else if (s.name == "cube") { n = ON_3dVector(p.x, p.y, p.z) / std::sqrt(3.0); t = ON_3dVector(2, -p.x * p.y, -p.x * p.z) / std::sqrt(6.0); }
    else if (s.name == "octahedron" || s.name == "tetrahedron" || s.name == "icosahedron") {
      n = ON_3dVector(p.x, p.y, p.z); n.Unitize();
      t = ON_3dVector(1, 0, 0) - n * n.x;
      if (!t.Unitize()) t = ON_3dVector(0, 1, 0);
    }
    else if (s.name == "pyramid") { if (vi == 4) { n = ON_3dVector(0, 0, 1); t = ON_3dVector(1, 0, 0); } else have = false; }
    else if (s.name == "weighted corner") {
      if (vi == 0) {
        const double theta = std::acos(1.0 / std::sqrt(3.0)), q = 1.5707963267948966;  // corner angles at vertex 0: theta in face B, pi/2 in face A
        n = ON_3dVector(theta / std::sqrt(2.0), 0, q + theta / std::sqrt(2.0)); n.Unitize();
        t = ON_3dVector(1, 0, 0) - n * n.x; t.Unitize();
      } else have = false;
    }
    else if (s.name == "near gimbal slanted") {  // the face normal (1, -4.9e-11, 7e-6) of the cross product (v1 - v0) x (v2 - v0), made unit; t = X - (X.n) n made unit
      n = ON_3dVector(1.0, -4.9e-11, 7e-6); n.Unitize();
      t = ON_3dVector(1, 0, 0) - n * n.x; t.Unitize();
    }
    else if (s.name == "loose vertex") { if (vi == 3) { n = ON_3dVector(0, 0, 1); t = ON_3dVector(1, 0, 0); } else have = false; }
    else if (s.name.rfind("triangle tilted", 0) == 0) {
      const double phi = s.v[2].x != 0 ? std::asin(-s.v[2].x) : 0;
      const double sg = phi < 0 ? -1.0 : 1.0;  // X - cos(phi) n = sin(phi) (sin phi, 0, -cos phi): unit length means dividing by |sin phi|, which flips the sign for a negative phi
      n = ON_3dVector(std::cos(phi), 0, std::sin(phi)); t = ON_3dVector(sg * std::sin(phi), 0, -sg * std::cos(phi));
    }
    else have = false;
  };
  for (const Solid& s : solids) {
    Rig r("Mesh to Points");
    Chk(r.node != nullptr, "Mesh to Points can be added to a graph");
    if (!r.node) return;
    r.Feed(0, L({MeshValue(s)}));
    BothWays(r, "Mesh to Points " + s.name, [&](Rig& x, const std::string& w) {
      const std::vector<Value> nrm = x.Items(1), tan = x.Items(2), rot = x.Items(3), pts = x.Items(0);
      const size_t nv = s.v.size();
      Chk(x.node->error.empty() && nrm.size() == nv && tan.size() == nv && rot.size() == nv, w + ": one Normal, Tangent and Rotation per vertex (" + std::to_string(nv) + ")");
      Chk(x.Out(0).ItemCount() == 1 && x.Item(0).kind == Kind::Mesh && x.Item(0).mesh && x.Item(0).mesh->raw().VertexCount() == static_cast<int>(nv) && x.Item(0).mesh->raw().FaceCount() == 0,
          w + ": the Points output is a mesh of the " + std::to_string(nv) + " vertices with no faces");
      if (nrm.size() != nv || tan.size() != nv || rot.size() != nv || !x.Item(0).mesh) return;
      bool positions = true, units = true, ortho = true, frame = true, analytic = true;
      for (size_t i = 0; i < nv; ++i) {
        const ON_3fPoint q = x.Item(0).mesh->raw().m_V[static_cast<int>(i)];
        positions = positions && std::fabs(q.x - s.v[i].x) < 1e-6 && std::fabs(q.y - s.v[i].y) < 1e-6 && std::fabs(q.z - s.v[i].z) < 1e-6;
        const ON_3dVector n(nrm[i].point.x, nrm[i].point.y, nrm[i].point.z), t(tan[i].point.x, tan[i].point.y, tan[i].point.z), e(rot[i].point.x, rot[i].point.y, rot[i].point.z);
        units = units && nrm[i].kind == Kind::Vector && tan[i].kind == Kind::Vector && rot[i].kind == Kind::Vector && std::fabs(n.Length() - 1) < 1e-6 && std::fabs(t.Length() - 1) < 1e-6;
        ortho = ortho && std::fabs(ON_DotProduct(n, t)) < 1e-6;
        const auto R = EulerXYZ(e.x, e.y, e.z);
        const ON_3dVector b = ON_CrossProduct(n, t);
        frame = frame && Dist(Col(R, 0), t) < 1e-6 && Dist(Col(R, 1), b) < 1e-6 && Dist(Col(R, 2), n) < 1e-6;
        ON_3dVector en, et; bool have = false;
        expect_for(s, i, en, et, have);
        if (have) analytic = analytic && Dist(n, en) < 1e-5 && Dist(t, et) < 1e-5;
      }
      Chk(positions, w + ": the points are at the vertices, in vertex order");
      Chk(units, w + ": Normal and Tangent are unit vectors within 1e-6");
      Chk(ortho, w + ": Tangent is perpendicular to Normal within 1e-6");
      Chk(frame, w + ": the Rotation Euler angles map X, Y, Z to Tangent, Normal x Tangent, Normal within 1e-6");
      Chk(analytic, w + ": Normal and Tangent equal the analytic values worked out for this mesh");
    });
  }
  // the loose vertex also has the identity rotation
  {
    Rig r("Mesh to Points");
    r.Feed(0, L({MeshValue(solids[9])}));
    r.Solve();
    const std::vector<Value> rot = r.Items(3);
    Chk(rot.size() == 4 && std::fabs(rot[3].point.x) < 1e-12 && std::fabs(rot[3].point.y) < 1e-12 && std::fabs(rot[3].point.z) < 1e-12, "a vertex with no face has the identity rotation (0,0,0)");
  }
  // square -Z: a half turn about X, written as the matrix diag(1,-1,-1) within 1e-6
  {
    Rig r("Mesh to Points");
    r.Feed(0, L({MeshValue(solids[1])}));
    r.Solve();
    const Value e = r.Item(3);
    const auto R = EulerXYZ(e.point.x, e.point.y, e.point.z);
    Chk(std::fabs(R[0][0] - 1) < 1e-6 && std::fabs(R[1][1] + 1) < 1e-6 && std::fabs(R[2][2] + 1) < 1e-6, "the -Z square's Rotation is the half turn about X (matrix diag(1,-1,-1))");
  }
  // degenerate input: a zero-area face and a zero-length edge contribute nothing and do not stop the faces and corners after them.
  //  (a) vertices (0,0,0) (1,0,0) (2,0,0) (0,1,0), faces [0 1 2] (collinear, zero area) and [0 3 1] ((0,1,0) x (1,0,0) = (0,0,-1)): vertices 0, 1 and 3 have Normal -Z, vertex 2 only
  //      belongs to the zero-area face and gets +Z; Tangent (1,0,0) everywhere (X is already perpendicular to a Z normal).
  //  (b) quad [0 1 2 3] with vertices (0,0,0) (0,1,0) (0,1,0) (1,0,0): the Newell z sum is (0-1)(1+0) = -1 so the face normal is -Z; the corners at vertices 0 and 3 have angles 90 and 45
  //      degrees, the two coincident vertices have a zero-length edge and no corner angle: vertices 0 and 3 get Normal -Z.
  {
    Solid a; a.name = "zero-area face first"; a.v = {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {0, 1, 0}}; a.f = {{0, 1, 2}, {0, 3, 1}};
    Rig r("Mesh to Points");
    r.Feed(0, L({MeshValue(a)}));
    r.Solve();
    const std::vector<Value> nrm = r.Items(1), tan = r.Items(2);
    bool ok = nrm.size() == 4 && tan.size() == 4;
    const double want_z[4] = {-1, -1, 1, -1};
    for (size_t i = 0; ok && i < 4; ++i) ok = std::fabs(nrm[i].point.x) < 1e-6 && std::fabs(nrm[i].point.y) < 1e-6 && std::fabs(nrm[i].point.z - want_z[i]) < 1e-6 && std::fabs(tan[i].point.x - 1) < 1e-6;
    Chk(ok, "a zero-area face first: Normals -Z, -Z, +Z (only the zero-area face), -Z and Tangent (1,0,0) at all four vertices");
    Solid b; b.name = "zero-length edge"; b.v = {{0, 0, 0}, {0, 1, 0}, {0, 1, 0}, {1, 0, 0}}; b.f = {{0, 1, 2, 3}};
    Rig q("Mesh to Points");
    q.Feed(0, L({MeshValue(b)}));
    q.Solve();
    const std::vector<Value> nq = q.Items(1);
    Chk(nq.size() == 4 && std::fabs(nq[0].point.z + 1) < 1e-6 && std::fabs(nq[3].point.z + 1) < 1e-6 && std::fabs(nq[0].point.x) < 1e-6 && std::fabs(nq[3].point.y) < 1e-6,
        "a quad with a zero-length edge: the corners at vertices 0 and 3 still give Normal -Z (a degenerate corner does not stop the later corners)");
  }
  // negative controls: the cube's corner normals are not along an axis, and the +Z and -Z squares have opposite normals
  {
    Rig a("Mesh to Points"), b("Mesh to Points");
    a.Feed(0, L({MeshValue(solids[0])}));
    b.Feed(0, L({MeshValue(solids[1])}));
    a.Solve(); b.Solve();
    Chk(a.Item(1).point.z == 1 && b.Item(1).point.z == -1 && a.Item(1).point.z != b.Item(1).point.z, "negative control: flipping the winding flips the Normal (0,0,1) -> (0,0,-1)");
    Rig c("Mesh to Points");
    c.Feed(0, L({MeshValue(solids[4])}));
    c.Solve();
    Chk(std::fabs(c.Item(1).point.x) > 0.5 && std::fabs(c.Item(1).point.y) > 0.5 && std::fabs(c.Item(1).point.z) > 0.5, "negative control: a cube corner's Normal has all three components away from 0 (not a face normal)");
  }
  // not a mesh
  {
    Rig r("Mesh to Points");
    r.Set(0, N(2));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "something that is not a mesh is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-SPLIT-0071 Merge by Distance: the position of a welded group is the mean of its vertices, the faces are rebuilt on the welded vertices, and the Distance setting survives save and reload.
// Oracle (all coordinates are multiples of 1/32, so the float mesh holds them exactly and the expected values are exact decimals worked by hand):
//  * two quads side by side with a seam of duplicated vertices 1/16 apart: quad A (0,0,0)(1,0,0)(1,1,0)(0,1,0), quad B (1.0625,0,0)(2,0,0)(2,1,0)(1.0625,1,0). Distance 0.1 welds the two seam
//    pairs: 8 -> 6 vertices, the welded ones at the pair means (1.03125,0,0) and (1.03125,1,0); the other four stay where they were; both faces survive;
//  * a 3-D cluster (1,2,3), (1.0625,2.125,3.25) (distance sqrt(1/256 + 1/64 + 1/16) = 0.2850...) welded at Distance 0.3 gives the single point (1.03125, 2.0625, 3.125): all three
//    components are averaged, not just one;
//  * a group of three with unequal spacing, x = 0, 1/16, 1/16 (the last two coincide; chain 0 - 1/16 at exactly the Distance 1/16, inclusive) gives x = (0 + 1/16 + 1/16) / 3 = 1/24,
//    not the midpoint of the extremes 1/32 and not any member;
//  * chain of three at x = 0, 1/16, 1/8 with Distance 1/16: all three join (each neighbour is exactly 1/16 away) and the mean is 1/16; Distance 0.06 welds nothing (3 vertices stay).
D8_EXTRA_TEST(Sq11FlowMergeByDistanceWeldedGroupIsAtTheMean) {
  Chk(InPalette("Merge by Distance", "Blender Geometry", "Mesh"), "Merge by Distance is in the palette under Blender Geometry > Mesh");
  auto weld = [&](const Solid& s, double dist, std::vector<ON_3dPoint>* out, int* faces, bool* ok) {
    Rig r("Merge by Distance");
    r.Feed(0, L({MeshValue(s)}));
    r.Set(1, N(dist));
    r.Solve();
    if (ok) *ok = r.node->error.empty() && r.Item(0).kind == Kind::Mesh && r.Item(0).mesh;
    if (out) {
      out->clear();
      if (r.Item(0).mesh) for (int i = 0; i < r.Item(0).mesh->raw().VertexCount(); ++i) { const ON_3fPoint q = r.Item(0).mesh->raw().m_V[i]; out->push_back(ON_3dPoint(q.x, q.y, q.z)); }
    }
    if (faces) *faces = r.Item(0).mesh ? r.Item(0).mesh->raw().FaceCount() : -1;
    return r.Item(0);
  };
  auto has = [](const std::vector<ON_3dPoint>& v, double x, double y, double z) {
    int n = 0;
    for (const ON_3dPoint& p : v) if (std::fabs(p.x - x) < 1e-6 && std::fabs(p.y - y) < 1e-6 && std::fabs(p.z - z) < 1e-6) ++n;
    return n;
  };
  {
    Solid s; s.name = "two quads"; s.v = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1.0625, 0, 0}, {2, 0, 0}, {2, 1, 0}, {1.0625, 1, 0}}; s.f = {{0, 1, 2, 3}, {4, 5, 6, 7}};
    std::vector<ON_3dPoint> v; int faces = 0; bool ok = false;
    weld(s, 0.1, &v, &faces, &ok);
    Chk(ok && v.size() == 6 && faces == 2, "two quads with a 1/16 seam gap weld from 8 to 6 vertices and keep 2 faces (got " + std::to_string(v.size()) + " vertices, " + std::to_string(faces) + " faces)");
    Chk(has(v, 1.03125, 0, 0) == 1 && has(v, 1.03125, 1, 0) == 1 && has(v, 0, 0, 0) == 1 && has(v, 0, 1, 0) == 1 && has(v, 2, 0, 0) == 1 && has(v, 2, 1, 0) == 1 &&
            has(v, 1, 0, 0) == 0 && has(v, 1.0625, 0, 0) == 0,
        "the welded seam vertices are at the pair means (1.03125,0,0) and (1.03125,1,0); the other four vertices did not move; neither seam original remains");
    weld(s, 0.05, &v, &faces, &ok);
    Chk(ok && v.size() == 8, "negative control: Distance 0.05 is below the 1/16 gap, nothing welds (8 vertices)");
  }
  {
    Solid s; s.name = "3-D pair"; s.v = {{1, 2, 3}, {1.0625, 2.125, 3.25}}; s.f = {};
    std::vector<ON_3dPoint> v; bool ok = false;
    weld(s, 0.3, &v, nullptr, &ok);
    Chk(ok && v.size() == 1 && has(v, 1.03125, 2.0625, 3.125) == 1, "a 3-D pair 0.285 apart welds at Distance 0.3 to its mean (1.03125, 2.0625, 3.125)");
    weld(s, 0.28, &v, nullptr, &ok);
    Chk(ok && v.size() == 2, "negative control: Distance 0.28 is below 0.285, the pair stays two points");
  }
  {
    Solid s; s.name = "unequal group"; s.v = {{0, 0, 0}, {0.0625, 0, 0}, {0.0625, 0, 0}}; s.f = {};
    std::vector<ON_3dPoint> v; bool ok = false;
    weld(s, 0.0625, &v, nullptr, &ok);
    Chk(ok && v.size() == 1 && std::fabs(v[0].x - 1.0 / 24.0) < 1e-6 && v[0].y == 0 && v[0].z == 0, "a group of three (x = 0, 1/16, 1/16) welds to x = 1/24 (the mean), not 1/32 (midpoint of the extremes) nor a member");
  }
  {
    Solid s; s.name = "chain"; s.v = {{0, 0, 0}, {0.0625, 0, 0}, {0.125, 0, 0}}; s.f = {};
    std::vector<ON_3dPoint> v; bool ok = false;
    weld(s, 0.0625, &v, nullptr, &ok);
    Chk(ok && v.size() == 1 && std::fabs(v[0].x - 0.0625) < 1e-6, "a chain 0, 1/16, 1/8 at Distance 1/16 (neighbours exactly Distance apart) joins into one vertex at the mean 1/16");
    weld(s, 0.06, &v, nullptr, &ok);
    Chk(ok && v.size() == 3, "negative control: Distance 0.06 welds nothing in the chain (3 vertices)");
  }
  {  // far-apart and reversed-order pairs: the welding must not depend on where the points sit relative to the search cells
    // Distance 100: (0,0,0) and (60,0,0) are 60 apart (the same for y and z) and weld at the mean (30,0,0); (-60,0,0) with (0,0,0) at mean (-30,0,0).
    for (int axis = 0; axis < 3; ++axis) {
      for (double sgn : {1.0, -1.0}) {
        Solid s; s.name = "far pair"; s.f = {};
        V3 b{0, 0, 0}; (axis == 0 ? b.x : axis == 1 ? b.y : b.z) = 60 * sgn;
        s.v = {{0, 0, 0}, b};
        std::vector<ON_3dPoint> v; bool ok = false;
        weld(s, 100, &v, nullptr, &ok);
        Chk(ok && v.size() == 1 && has(v, b.x / 2, b.y / 2, b.z / 2) == 1, "axis " + std::to_string(axis) + " sign " + std::to_string(static_cast<int>(sgn)) + ": two points 60 apart weld at Distance 100 to their mean");
      }
      // Distance 1: the earlier vertex lies in the neighbouring cell on the positive side: 1.5 then 0.9 are 0.6 apart and weld at 1.2; at Distance 0.5 they stay two points.
      Solid t; t.name = "reversed pair"; t.f = {};
      V3 a{0, 0, 0}, b{0, 0, 0}; (axis == 0 ? a.x : axis == 1 ? a.y : a.z) = 1.5; (axis == 0 ? b.x : axis == 1 ? b.y : b.z) = 0.9;
      t.v = {a, b};
      std::vector<ON_3dPoint> v; bool ok = false;
      weld(t, 1, &v, nullptr, &ok);
      Chk(ok && v.size() == 1 && has(v, (a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2) == 1, "axis " + std::to_string(axis) + ": 1.5 then 0.9 (0.6 apart, neighbouring cells) weld at Distance 1 to the mean 1.2");
      weld(t, 0.5, &v, nullptr, &ok);
      Chk(ok && v.size() == 2, "axis " + std::to_string(axis) + ": negative control, Distance 0.5 leaves 1.5 and 0.9 apart");
    }
  }
  {  // faces after a weld, worked by hand (all coordinates dyadic, Distance 0.1; pairs 1/16 apart weld, everything else is at least 0.9 apart)
     //  F0 quad (0,0,0)(1/16,0,0)(1,1,0)(0,1,0): its first two corners weld at (1/32,0,0), so it becomes the triangle (1/32,0,0)(1,1,0)(0,1,0);
     //  F1 triangle (5,0,0)(6,0,0)(5,1,0) and F2 triangle (5+1/16,0,0)(6+1/16,0,0)(5+1/16,1,0) weld to the same three points: F2 repeats F1 and is removed, F1 sits at
     //     (5+1/32,0,0)(6+1/32,0,0)(5+1/32,1,0);
     //  F3 triangle (10,0,0)(10+1/16,0,0)(11,1,0) has two corners weld into one: only two distinct corners remain and the face is removed;
     //  F4 quad (20,0,0)(21,0,0)(20+1/16,0,0)(21,1,0) welds its opposite corners 0 and 2 into one point visited twice: the face is removed;
     //  F5 triangle (30,0,0)(31,0,0)(30,1,0) is untouched and comes last. Result: 14 vertices, faces F0, F1, F5 in that order, all three triangles.
    const double u = 0.0625;
    Solid s; s.name = "faces";
    s.v = {{0, 0, 0}, {u, 0, 0}, {1, 1, 0}, {0, 1, 0},
           {5, 0, 0}, {6, 0, 0}, {5, 1, 0}, {5 + u, 0, 0}, {6 + u, 0, 0}, {5 + u, 1, 0},
           {10, 0, 0}, {10 + u, 0, 0}, {11, 1, 0},
           {20, 0, 0}, {21, 0, 0}, {20 + u, 0, 0}, {21, 1, 0},
           {30, 0, 0}, {31, 0, 0}, {30, 1, 0}};
    s.f = {{0, 1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {10, 11, 12}, {13, 14, 15, 16}, {17, 18, 19}};
    Rig r("Merge by Distance");
    r.Feed(0, L({MeshValue(s)}));
    r.Set(1, N(0.1));
    r.Solve();
    const Value m = r.Item(0);
    Chk(r.node->error.empty() && m.kind == Kind::Mesh && m.mesh && m.mesh->raw().VertexCount() == 14 && m.mesh->raw().FaceCount() == 3, "the face test mesh welds to 14 vertices and 3 faces");
    Chk(r.node->warning.empty(), "an ordinary triangle and quad mesh gives no warning (the N-gon warning is for meshes with N-gon groups)");
    if (m.mesh && m.mesh->raw().FaceCount() == 3) {
      const ON_Mesh& om = m.mesh->raw();
      auto corner = [&](int face, int k) { const ON_3fPoint q = om.m_V[om.m_F[face].vi[k]]; return ON_3dPoint(q.x, q.y, q.z); };
      auto near3 = [&](const ON_3dPoint& p, double x, double y, double z) { return std::fabs(p.x - x) < 1e-6 && std::fabs(p.y - y) < 1e-6 && std::fabs(p.z - z) < 1e-6; };
      const double h = u / 2;
      const bool f0 = near3(corner(0, 0), h, 0, 0) && near3(corner(0, 1), 1, 1, 0) && near3(corner(0, 2), 0, 1, 0) && om.m_F[0].vi[3] == om.m_F[0].vi[2];
      const bool f1 = near3(corner(1, 0), 5 + h, 0, 0) && near3(corner(1, 1), 6 + h, 0, 0) && near3(corner(1, 2), 5 + h, 1, 0) && om.m_F[1].vi[3] == om.m_F[1].vi[2];
      const bool f2 = near3(corner(2, 0), 30, 0, 0) && near3(corner(2, 1), 31, 0, 0) && near3(corner(2, 2), 30, 1, 0) && om.m_F[2].vi[3] == om.m_F[2].vi[2];
      Chk(f0, "the quad that lost a corner to the weld is the triangle (1/32,0,0) (1,1,0) (0,1,0), corners in the original order");
      Chk(f1, "the first of two faces that coincide after the weld stays, at the welded positions, as a triangle");
      Chk(f2, "the face after the removed ones (collapsed to two corners, repeated corner set, bow-tie) is the untouched triangle (30,0,0) (31,0,0) (30,1,0)");
    }
    Solid q; q.name = "quad intact"; q.v = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {u, 0, 0}}; q.f = {{0, 1, 2, 3}};
    Rig w("Merge by Distance");
    w.Feed(0, L({MeshValue(q)}));
    w.Set(1, N(0.1));
    w.Solve();
    const Value mq = w.Item(0);
    Chk(mq.mesh && mq.mesh->raw().FaceCount() == 1 && mq.mesh->raw().VertexCount() == 4 && mq.mesh->raw().m_F[0].vi[0] != mq.mesh->raw().m_F[0].vi[3] && mq.mesh->raw().m_F[0].vi[2] != mq.mesh->raw().m_F[0].vi[3],
        "a quad none of whose corners weld stays a quad with four distinct corners (the loose fifth point welds into the first corner: 4 vertices)");
  }
  {  // the default Distance is 0.001, and so is the Distance of an input that is not a number: (0,0,0) and (0.0005,0,0) weld at their mean 0.00025; (1,0,0) and (1.0015,0,0) are 0.0015 apart and stay
    Solid s; s.name = "default distance"; s.v = {{0, 0, 0}, {0.0005, 0, 0}, {1, 0, 0}, {1.0015, 0, 0}}; s.f = {};
    for (int variant = 0; variant < 2; ++variant) {
      Rig r("Merge by Distance");
      r.Feed(0, L({MeshValue(s)}));
      if (variant == 1) r.Set(1, T("not a number"));
      r.Solve();
      std::vector<ON_3dPoint> v;
      if (r.Item(0).mesh) for (int i = 0; i < r.Item(0).mesh->raw().VertexCount(); ++i) { const ON_3fPoint q = r.Item(0).mesh->raw().m_V[i]; v.push_back(ON_3dPoint(q.x, q.y, q.z)); }
      Chk(v.size() == 3 && has(v, 0.00025, 0, 0) == 1 && has(v, 1, 0, 0) == 1 && has(v, 1.0015, 0, 0) == 1, std::string(variant == 0 ? "nothing typed" : "a text as Distance") + ": Distance 0.001 welds the 0.0005 pair at 0.00025 and leaves the 0.0015 pair (3 vertices, got " + std::to_string(v.size()) + ")");
    }
  }
  {  // Distance typed in the graph survives save and reload
    Solid s; s.name = "pair"; s.v = {{0, 0, 0}, {0.5, 0, 0}, {5, 0, 0}}; s.f = {};
    Rig r("Merge by Distance");
    r.Feed(0, L({MeshValue(s)}));
    r.Set(1, N(0.75));
    BothWays(r, "Merge by Distance typed Distance", [&](Rig& x, const std::string& w) {
      const Value m = x.Item(0);
      Chk(m.kind == Kind::Mesh && m.mesh && m.mesh->raw().VertexCount() == 2, w + ": Distance 0.75 welds the first two vertices and leaves the far one (2 vertices)");
      if (m.mesh && m.mesh->raw().VertexCount() == 2) {
        const ON_3fPoint a = m.mesh->raw().m_V[0], b = m.mesh->raw().m_V[1];
        const double lo = std::min(a.x, b.x), hi = std::max(a.x, b.x);
        Chk(std::fabs(lo - 0.25) < 1e-6 && std::fabs(hi - 5) < 1e-6, w + ": the welded vertex is at the mean 0.25 and the far one at 5");
      }
    });
  }
  {
    Rig r("Merge by Distance");
    r.Set(0, N(1));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "something that is not a mesh is flagged");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
