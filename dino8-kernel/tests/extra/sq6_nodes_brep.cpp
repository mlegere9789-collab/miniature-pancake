// Squad "nodes", second batch: Mesh Subdivide, Construct Point, Brep Wireframe, Solid Union, Brep x Curve, Merge Faces, Rebuild Surface.
// One test per Register row. Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads
// it, solves again and compares BOTH results with values worked out by hand (or by a second formula) in the comment above the test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/boolean_general.h"
#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
using dino8::kernel::Brep;

struct Pt3 { double x, y, z; };

// Every vertex of `m` matched to exactly one of `want` within tol (and no vertex or expected point left over).
bool SamePointSet(const dino8::kernel::Mesh& m, std::vector<Pt3> want, double tol) {
  const ON_Mesh& r = m.raw();
  if (static_cast<size_t>(r.VertexCount()) != want.size()) return false;
  for (int i = 0; i < r.VertexCount(); ++i) {
    const ON_3fPoint p = r.m_V[i];
    bool hit = false;
    for (size_t k = 0; k < want.size() && !hit; ++k)
      if (Near(p.x, want[k].x, tol) && Near(p.y, want[k].y, tol) && Near(p.z, want[k].z, tol)) { want.erase(want.begin() + static_cast<long>(k)); hit = true; }
    if (!hit) return false;
  }
  return want.empty();
}

const ON_NurbsCurve* RawCurve(const Value& v) { return v.kind == Kind::Curve && v.curve ? &v.curve->raw() : nullptr; }

dino8::kernel::Mesh UnitCube() {
  bl::MB mb;
  for (int k = 0; k < 8; ++k) mb.V((k & 1) ? 1 : 0, (k & 2) ? 1 : 0, (k & 4) ? 1 : 0);
  mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
  return mb.Build();
}

// H7: every face of `m` has its normal (cross product of the diagonals of a quad, or of two edges of a triangle) pointing the way `out` says
// relative to the point (cx,cy,cz): outward is a positive dot product of the normal with (face centre - that point).
bool FacesAwayFrom(const dino8::kernel::Mesh& m, double cx, double cy, double cz, bool away) {
  const ON_Mesh& r = m.raw();
  if (r.FaceCount() == 0) return false;
  for (int f = 0; f < r.FaceCount(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    const ON_3dPoint a(r.m_V[q.vi[0]]), b(r.m_V[q.vi[1]]), c(r.m_V[q.vi[2]]), d(r.m_V[q.vi[3]]);
    const bool tri = q.vi[2] == q.vi[3];
    const ON_3dVector u = tri ? b - a : c - a, v = tri ? c - a : d - b;
    const ON_3dVector n = ON_CrossProduct(u, v);
    const ON_3dPoint ctr = tri ? ON_3dPoint((a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3, (a.z + b.z + c.z) / 3)
                               : ON_3dPoint((a.x + b.x + c.x + d.x) / 4, (a.y + b.y + c.y + d.y) / 4, (a.z + b.z + c.z + d.z) / 4);
    const double dot = n.x * (ctr.x - cx) + n.y * (ctr.y - cy) + n.z * (ctr.z - cz);
    if (away ? !(dot > 0) : !(dot < 0)) return false;
  }
  return true;
}

std::string CountsText(const bl::MeshCounts& c) {
  return std::to_string(c.points) + " points, " + std::to_string(c.edges) + " edges, " + std::to_string(c.faces) + " faces";
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MESH-0050 Mesh Subdivide (Mesh > Util): Catmull-Clark style mesh subdivision.
// Oracle: the Catmull-Clark rules (Catmull and Clark 1978) worked by hand on the unit cube [0,1]^3 (8 corners of valence 3, 12 edges, 6 faces):
//  face point = centroid, e.g. (0.5,0.5,0); edge point = (end + end + the two face points)/4, e.g. edge (0,0,0)-(1,0,0): (0.5, 1/8, 1/8);
//  corner (Q + 2R + (n-3)P)/n with n = 3, Q = mean of its 3 face points = (1/3,1/3,1/3), R = mean of its 3 edge midpoints = (1/6,1/6,1/6)
//  -> (2/9, 2/9, 2/9). The 26 new points are the corners (2/9 or 7/9 per axis), the edge points (0.5 along the edge, 1/8 or 7/8 across)
//  and the face points; counts V' = V + E + F = 26, E' = 2E + corners = 48, F' = corners = 24 quads. A second level: 98 points, 192 edges, 96 faces.
//  The mesh stores 32-bit coordinates, so points are compared at the row's tolerance 1e-6.
//  Open meshes: one quad [0,1]^2 -> 9 points: corners (6P + A + B)/8 = (1/8,1/8) and its mirror images, edge midpoints, centre (1/2,1/2); 4 faces.
//  One triangle (0,0) (1,0) (0,1) -> 7 points: corners (1/8,1/8) (3/4,1/8) (1/8,3/4), edge midpoints (1/2,0) (1/2,1/2) (0,1/2), centre (1/3,1/3); 3 quads.
//  One regular pentagon (an n-gon): see the check below. Level 0 changes nothing. Something that is not a mesh is flagged.
D8_EXTRA_TEST(Sq6NodesMeshSubdivideCatmullClark) {
  Chk(InPalette("Mesh Subdivide", "Mesh", "Util"), "Mesh Subdivide is in the palette under Mesh > Util");
  std::vector<Pt3> want;
  for (int k = 0; k < 8; ++k) want.push_back({(k & 1) ? 7.0 / 9 : 2.0 / 9, (k & 2) ? 7.0 / 9 : 2.0 / 9, (k & 4) ? 7.0 / 9 : 2.0 / 9});
  for (int a = 0; a < 3; ++a)
    for (int u = 0; u < 2; ++u)
      for (int v = 0; v < 2; ++v) {
        double p[3];
        p[a] = 0.5;
        p[(a + 1) % 3] = u ? 7.0 / 8 : 1.0 / 8;
        p[(a + 2) % 3] = v ? 7.0 / 8 : 1.0 / 8;
        want.push_back({p[0], p[1], p[2]});
      }
  for (int a = 0; a < 3; ++a)
    for (int side = 0; side < 2; ++side) {
      double p[3] = {0.5, 0.5, 0.5};
      p[a] = side;
      want.push_back({p[0], p[1], p[2]});
    }
  Rig r("Mesh Subdivide");
  r.Feed(0, L({Value::MeshV(UnitCube())}));
  r.Set(1, I(1));
  BothWays(r, "Mesh Subdivide cube", [&](Rig& x, const std::string& w) {
    const std::vector<Value> m = x.Items(0);
    Chk(m.size() == 1 && m[0].mesh, w + ": a mesh comes out");
    if (m.size() != 1 || !m[0].mesh) return;
    const bl::MeshCounts c = bl::CountMesh(m[0].mesh->raw());
    Chk(c.points == 26 && c.edges == 48 && c.faces == 24 && c.corners == 96, w + ": 26 points, 48 edges, 24 quads (got " + CountsText(c) + ")");
    Chk(SamePointSet(*m[0].mesh, want, 1e-6), w + ": the 26 points are the hand-worked corner, edge and face points");
  });
  {
    // H7 hardening. Level 2 of the unit cube: all 98 points against the Catmull-Clark rules applied twice, worked in exact rational arithmetic by an
    // independent reference implementation of the 1978 rules (written outside the code under test); the valence-4 face point of the level-1 mesh moves
    // to (Q + 2R + P)/4 with P = (1/2,1/2,1), R = (1/2,1/2,15/16) (mean of the midpoints of its four edges), Q = (1/2,1/2,127/144) (mean of its four face
    // points) and so to (1/2, 1/2, 541/576), worked by hand below. The counts are V+E+F: 98 points, 2*48+96 = 192 edges, 96 quads.
    const std::vector<Pt3> cube2 = {
          {53.0/216, 53.0/216, 53.0/216},
          {163.0/216, 53.0/216, 53.0/216},
          {53.0/216, 163.0/216, 53.0/216},
          {163.0/216, 163.0/216, 53.0/216},
          {53.0/216, 53.0/216, 163.0/216},
          {163.0/216, 53.0/216, 163.0/216},
          {53.0/216, 163.0/216, 163.0/216},
          {163.0/216, 163.0/216, 163.0/216},
          {1.0/2, 137.0/768, 137.0/768},
          {137.0/768, 1.0/2, 137.0/768},
          {137.0/768, 137.0/768, 1.0/2},
          {631.0/768, 1.0/2, 137.0/768},
          {631.0/768, 137.0/768, 1.0/2},
          {1.0/2, 631.0/768, 137.0/768},
          {137.0/768, 631.0/768, 1.0/2},
          {631.0/768, 631.0/768, 1.0/2},
          {1.0/2, 137.0/768, 631.0/768},
          {137.0/768, 1.0/2, 631.0/768},
          {631.0/768, 1.0/2, 631.0/768},
          {1.0/2, 631.0/768, 631.0/768},
          {1.0/2, 1.0/2, 35.0/576},
          {1.0/2, 1.0/2, 541.0/576},
          {1.0/2, 35.0/576, 1.0/2},
          {1.0/2, 541.0/576, 1.0/2},
          {35.0/576, 1.0/2, 1.0/2},
          {541.0/576, 1.0/2, 1.0/2},
          {67.0/192, 77.0/384, 77.0/384},
          {77.0/384, 67.0/192, 77.0/384},
          {77.0/384, 77.0/384, 67.0/192},
          {125.0/192, 77.0/384, 77.0/384},
          {307.0/384, 67.0/192, 77.0/384},
          {307.0/384, 77.0/384, 67.0/192},
          {77.0/384, 125.0/192, 77.0/384},
          {67.0/192, 307.0/384, 77.0/384},
          {77.0/384, 307.0/384, 67.0/192},
          {307.0/384, 125.0/192, 77.0/384},
          {125.0/192, 307.0/384, 77.0/384},
          {307.0/384, 307.0/384, 67.0/192},
          {77.0/384, 77.0/384, 125.0/192},
          {67.0/192, 77.0/384, 307.0/384},
          {77.0/384, 67.0/192, 307.0/384},
          {307.0/384, 77.0/384, 125.0/192},
          {125.0/192, 77.0/384, 307.0/384},
          {307.0/384, 67.0/192, 307.0/384},
          {77.0/384, 307.0/384, 125.0/192},
          {77.0/384, 125.0/192, 307.0/384},
          {67.0/192, 307.0/384, 307.0/384},
          {307.0/384, 307.0/384, 125.0/192},
          {307.0/384, 125.0/192, 307.0/384},
          {125.0/192, 307.0/384, 307.0/384},
          {1.0/2, 187.0/576, 13.0/144},
          {1.0/2, 13.0/144, 187.0/576},
          {187.0/576, 1.0/2, 13.0/144},
          {13.0/144, 1.0/2, 187.0/576},
          {187.0/576, 13.0/144, 1.0/2},
          {13.0/144, 187.0/576, 1.0/2},
          {389.0/576, 1.0/2, 13.0/144},
          {131.0/144, 1.0/2, 187.0/576},
          {389.0/576, 13.0/144, 1.0/2},
          {131.0/144, 187.0/576, 1.0/2},
          {1.0/2, 389.0/576, 13.0/144},
          {1.0/2, 131.0/144, 187.0/576},
          {187.0/576, 131.0/144, 1.0/2},
          {13.0/144, 389.0/576, 1.0/2},
          {389.0/576, 131.0/144, 1.0/2},
          {131.0/144, 389.0/576, 1.0/2},
          {1.0/2, 187.0/576, 131.0/144},
          {1.0/2, 13.0/144, 389.0/576},
          {187.0/576, 1.0/2, 131.0/144},
          {13.0/144, 1.0/2, 389.0/576},
          {389.0/576, 1.0/2, 131.0/144},
          {131.0/144, 1.0/2, 389.0/576},
          {1.0/2, 389.0/576, 131.0/144},
          {1.0/2, 131.0/144, 389.0/576},
          {97.0/288, 97.0/288, 17.0/144},
          {97.0/288, 191.0/288, 17.0/144},
          {191.0/288, 191.0/288, 17.0/144},
          {191.0/288, 97.0/288, 17.0/144},
          {97.0/288, 97.0/288, 127.0/144},
          {191.0/288, 97.0/288, 127.0/144},
          {191.0/288, 191.0/288, 127.0/144},
          {97.0/288, 191.0/288, 127.0/144},
          {97.0/288, 17.0/144, 97.0/288},
          {191.0/288, 17.0/144, 97.0/288},
          {191.0/288, 17.0/144, 191.0/288},
          {97.0/288, 17.0/144, 191.0/288},
          {97.0/288, 127.0/144, 97.0/288},
          {97.0/288, 127.0/144, 191.0/288},
          {191.0/288, 127.0/144, 191.0/288},
          {191.0/288, 127.0/144, 97.0/288},
          {17.0/144, 97.0/288, 97.0/288},
          {17.0/144, 97.0/288, 191.0/288},
          {17.0/144, 191.0/288, 191.0/288},
          {17.0/144, 191.0/288, 97.0/288},
          {127.0/144, 97.0/288, 97.0/288},
          {127.0/144, 191.0/288, 97.0/288},
          {127.0/144, 191.0/288, 191.0/288},
          {127.0/144, 97.0/288, 191.0/288},
      };  // 98 points, 96 faces
      const std::vector<Pt3> quad2 = {
          {5.0/32, 5.0/32, 0},
          {27.0/32, 5.0/32, 0},
          {27.0/32, 27.0/32, 0},
          {5.0/32, 27.0/32, 0},
          {1.0/2, 1.0/32, 0},
          {1.0/32, 1.0/2, 0},
          {31.0/32, 1.0/2, 0},
          {1.0/2, 31.0/32, 0},
          {1.0/2, 1.0/2, 0},
          {5.0/16, 1.0/16, 0},
          {1.0/16, 5.0/16, 0},
          {11.0/16, 1.0/16, 0},
          {15.0/16, 5.0/16, 0},
          {15.0/16, 11.0/16, 0},
          {11.0/16, 15.0/16, 0},
          {1.0/16, 11.0/16, 0},
          {5.0/16, 15.0/16, 0},
          {1.0/2, 17.0/64, 0},
          {17.0/64, 1.0/2, 0},
          {47.0/64, 1.0/2, 0},
          {1.0/2, 47.0/64, 0},
          {9.0/32, 9.0/32, 0},
          {23.0/32, 9.0/32, 0},
          {23.0/32, 23.0/32, 0},
          {9.0/32, 23.0/32, 0},
      };  // 25 points, 16 faces
      const std::vector<Pt3> tri2 = {
          {5.0/32, 5.0/32, 0},
          {11.0/16, 5.0/32, 0},
          {5.0/32, 11.0/16, 0},
          {31.0/64, 1.0/32, 0},
          {1.0/32, 31.0/64, 0},
          {31.0/64, 31.0/64, 0},
          {1.0/3, 1.0/3, 0},
          {5.0/16, 1.0/16, 0},
          {1.0/16, 5.0/16, 0},
          {5.0/8, 1.0/16, 0},
          {5.0/8, 5.0/16, 0},
          {1.0/16, 5.0/8, 0},
          {5.0/16, 5.0/8, 0},
          {51.0/128, 13.0/64, 0},
          {13.0/64, 51.0/128, 0},
          {51.0/128, 51.0/128, 0},
          {23.0/96, 23.0/96, 0},
          {25.0/48, 23.0/96, 0},
          {23.0/96, 25.0/48, 0},
      };  // 19 points, 12 faces
      const std::vector<Pt3> pent2 = {
          {0.784067810742, -0.0, 0.0},
          {0.242290278262, 0.745692800624, 0.0},
          {-0.634324183633, 0.460863495951, 0.0},
          {-0.634324183633, -0.460863495951, 0.0},
          {0.242290278262, -0.745692800624, 0.0},
          {0.62624260665, 0.45499188658, 0.0},
          {0.62624260665, -0.45499188658, 0.0},
          {-0.239203390537, 0.736192337093, 0.0},
          {-0.774078432227, 0.0, 0.0},
          {-0.239203390537, -0.736192337093, 0.0},
          {-0.0, 0.0, 0.0},
          {0.740881372891, 0.237764129074, 0.0},
          {0.740881372891, -0.237764129074, 0.0},
          {0.455072059336, 0.631146900953, 0.0},
          {0.002817810742, 0.778093214026, 0.0},
          {-0.459631372891, 0.627834365757, 0.0},
          {-0.739139870078, 0.24312392361, 0.0},
          {-0.739139870078, -0.24312392361, 0.0},
          {-0.459631372891, -0.627834365757, 0.0},
          {0.455072059336, -0.631146900953, 0.0},
          {0.002817810742, -0.778093214026, 0.0},
          {0.338403084399, 0.245864232424, 0.0},
          {0.338403084399, -0.245864232424, 0.0},
          {-0.129258476343, 0.397816684681, 0.0},
          {-0.418289216113, 0.0, 0.0},
          {-0.129258476343, -0.397816684681, 0.0},
          {0.534067810742, -0.0, 0.0},
          {0.165036029668, 0.50792867155, 0.0},
          {-0.432069935039, 0.313917182878, 0.0},
          {-0.432069935039, -0.313917182878, 0.0},
          {0.165036029668, -0.50792867155, 0.0},
    };
    r.Set(1, I(2));
    r.Solve();
    const std::vector<Value> m = r.Items(0);
    const bl::MeshCounts c = m.size() == 1 && m[0].mesh ? bl::CountMesh(m[0].mesh->raw()) : bl::MeshCounts();
    Chk(c.points == 98 && c.edges == 192 && c.faces == 96, "level 2: 98 points, 192 edges, 96 quads (got " + CountsText(c) + ")");
    Chk(m.size() == 1 && m[0].mesh && SamePointSet(*m[0].mesh, cube2, 1e-6), "level 2: all 98 points match the doubly subdivided cube (valence-3 corners, valence-4 edge and face points)");
    {
      std::vector<Pt3> one = {{0.5, 0.5, 541.0 / 576}};
      bool found = false;
      if (m.size() == 1 && m[0].mesh)
        for (int i = 0; i < m[0].mesh->raw().VertexCount(); ++i) {
          const ON_3fPoint pt = m[0].mesh->raw().m_V[i];
          if (Near(pt.x, 0.5, 1e-6) && Near(pt.y, 0.5, 1e-6) && Near(pt.z, 541.0 / 576, 1e-6)) found = true;
        }
      Chk(found, "level 2 holds the hand-worked point (1/2, 1/2, 541/576): the rule (Q + 2R + (n-3)P)/n for a vertex of valence n = 4");
    }
    Chk(m.size() == 1 && m[0].mesh && FacesAwayFrom(*m[0].mesh, 0.5, 0.5, 0.5, true), "level 2: every quad is wound like the input cube (normals point out of the solid)");
    r.Set(1, I(0));
    r.Solve();
    const std::vector<Value> m0 = r.Items(0);
    const bl::MeshCounts c0 = m0.size() == 1 && m0[0].mesh ? bl::CountMesh(m0[0].mesh->raw()) : bl::MeshCounts();
    Chk(c0.points == 8 && c0.faces == 6 && m0.size() == 1 && SamePointSet(*m0[0].mesh, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}}, 1e-12),
        "level 0 leaves the cube as it was");
    // H7 hardening. The level is limited to 0..4: level 4 gives F = 6*4^4 = 1536 quads and V = F + 2 = 1538 points (Euler, a closed sphere-like quad mesh);
    // level 7 is read as 4 (the same counts) and level -3 as 0 (the cube).
    for (int lv : {4, 7}) {
      r.Set(1, I(lv));
      r.Solve();
      const std::vector<Value> m4 = r.Items(0);
      const bl::MeshCounts c4 = m4.size() == 1 && m4[0].mesh ? bl::CountMesh(m4[0].mesh->raw()) : bl::MeshCounts();
      Chk(c4.points == 1538 && c4.faces == 1536, "level " + std::to_string(lv) + " gives 1538 points and 1536 quads (got " + CountsText(c4) + ")");
    }
    r.Set(1, I(-3));
    r.Solve();
    const std::vector<Value> mneg = r.Items(0);
    Chk(mneg.size() == 1 && mneg[0].mesh && bl::CountMesh(mneg[0].mesh->raw()).points == 8, "level -3 is read as 0: the cube's 8 points");
    r.Set(1, I(1));
    r.Solve();
    const std::vector<Value> m1 = r.Items(0);
    Chk(m1.size() == 1 && m1[0].mesh && FacesAwayFrom(*m1[0].mesh, 0.5, 0.5, 0.5, true), "level 1: every quad is wound like the input cube (normals point out of the solid)");
  }
  {
    bl::MB mb;
    mb.V(0, 0, 0); mb.V(1, 0, 0); mb.V(1, 1, 0); mb.V(0, 1, 0);
    mb.Quad(0, 1, 2, 3);
    Rig q("Mesh Subdivide");
    q.Feed(0, L({Value::MeshV(mb.Build())}));
    q.Solve();
    const std::vector<Value> m = q.Items(0);
    Chk(m.size() == 1 && m[0].mesh && SamePointSet(*m[0].mesh, {{0.125, 0.125, 0}, {0.875, 0.125, 0}, {0.875, 0.875, 0}, {0.125, 0.875, 0}, {0.5, 0, 0}, {1, 0.5, 0}, {0.5, 1, 0}, {0, 0.5, 0}, {0.5, 0.5, 0}}, 1e-6) &&
            bl::CountMesh(m[0].mesh->raw()).faces == 4,
        "one quad: 4 corners (1/8 or 7/8), 4 edge midpoints and the centre, 4 faces");
  }
  {
    bl::MB mb;
    mb.V(0, 0, 0); mb.V(1, 0, 0); mb.V(0, 1, 0);
    mb.Tri(0, 1, 2);
    Rig q("Mesh Subdivide");
    q.Feed(0, L({Value::MeshV(mb.Build())}));
    q.Solve();
    const std::vector<Value> m = q.Items(0);
    Chk(m.size() == 1 && m[0].mesh &&
            SamePointSet(*m[0].mesh, {{0.125, 0.125, 0}, {0.75, 0.125, 0}, {0.125, 0.75, 0}, {0.5, 0, 0}, {0.5, 0.5, 0}, {0, 0.5, 0}, {1.0 / 3, 1.0 / 3, 0}}, 1e-6) &&
            bl::CountMesh(m[0].mesh->raw()).faces == 3,
        "one triangle: 3 corners, 3 edge midpoints and the centroid, 3 quads");
  }
  {
    // an n-gon: a regular pentagon of radius 1 (an open mesh, one face of 5 corners). Corner k at angle 72k degrees moves to (6P + prev + next)/8, which for a
    // regular polygon is P * (6 + 2 cos 72deg)/8 = 0.82725425 P; the edge points are the edge midpoints at radius cos 36deg = 0.80901699, at angles 36 + 72k degrees;
    // the face point is the centre. 5 + 5 + 1 = 11 points and 5 quads.
    bl::MB mb;
    std::vector<int> ring;
    for (int k = 0; k < 5; ++k) ring.push_back(mb.V(std::cos(2 * 3.14159265358979323846 * k / 5), std::sin(2 * 3.14159265358979323846 * k / 5), 0));
    mb.Ngon(ring);
    Rig q("Mesh Subdivide");
    q.Feed(0, L({Value::MeshV(mb.Build())}));
    q.Solve();
    const std::vector<Value> m = q.Items(0);
    const double deg = 3.14159265358979323846 / 180, kc = (6 + 2 * std::cos(72 * deg)) / 8, ke = std::cos(36 * deg);
    std::vector<Pt3> w5 = {{0, 0, 0}};
    for (int k = 0; k < 5; ++k) {
      w5.push_back({kc * std::cos(72 * k * deg), kc * std::sin(72 * k * deg), 0});
      w5.push_back({ke * std::cos((36 + 72 * k) * deg), ke * std::sin((36 + 72 * k) * deg), 0});
    }
    Chk(m.size() == 1 && m[0].mesh && SamePointSet(*m[0].mesh, w5, 1e-6) && bl::CountMesh(m[0].mesh->raw()).faces == 5,
        "a regular pentagon (one n-gon): 5 corners at 0.82725425 of the radius, 5 edge midpoints at cos 36 degrees, the centre, 5 quads");
  }
  {
    // H7 hardening. The quad, the triangle and the regular pentagon at levels 0, 1 and 2 (level 1 also after save and reload). Level 0 leaves them as they were.
    // The level-2 points (25 for the quad, 19 for the triangle, 31 for the pentagon) are the Catmull-Clark rules applied twice, from the same independent
    // reference implementation as the cube; at level 2 the centre of the pentagon has valence 5 and moves by (Q + 2R + 2P)/5. All faces keep their
    // counter-clockwise winding seen from +z (normals +z).
    const std::vector<Pt3> quad2 = {
          {5.0/32, 5.0/32, 0},
          {27.0/32, 5.0/32, 0},
          {27.0/32, 27.0/32, 0},
          {5.0/32, 27.0/32, 0},
          {1.0/2, 1.0/32, 0},
          {1.0/32, 1.0/2, 0},
          {31.0/32, 1.0/2, 0},
          {1.0/2, 31.0/32, 0},
          {1.0/2, 1.0/2, 0},
          {5.0/16, 1.0/16, 0},
          {1.0/16, 5.0/16, 0},
          {11.0/16, 1.0/16, 0},
          {15.0/16, 5.0/16, 0},
          {15.0/16, 11.0/16, 0},
          {11.0/16, 15.0/16, 0},
          {1.0/16, 11.0/16, 0},
          {5.0/16, 15.0/16, 0},
          {1.0/2, 17.0/64, 0},
          {17.0/64, 1.0/2, 0},
          {47.0/64, 1.0/2, 0},
          {1.0/2, 47.0/64, 0},
          {9.0/32, 9.0/32, 0},
          {23.0/32, 9.0/32, 0},
          {23.0/32, 23.0/32, 0},
          {9.0/32, 23.0/32, 0},
    };
    const std::vector<Pt3> tri2 = {
          {5.0/32, 5.0/32, 0},
          {11.0/16, 5.0/32, 0},
          {5.0/32, 11.0/16, 0},
          {31.0/64, 1.0/32, 0},
          {1.0/32, 31.0/64, 0},
          {31.0/64, 31.0/64, 0},
          {1.0/3, 1.0/3, 0},
          {5.0/16, 1.0/16, 0},
          {1.0/16, 5.0/16, 0},
          {5.0/8, 1.0/16, 0},
          {5.0/8, 5.0/16, 0},
          {1.0/16, 5.0/8, 0},
          {5.0/16, 5.0/8, 0},
          {51.0/128, 13.0/64, 0},
          {13.0/64, 51.0/128, 0},
          {51.0/128, 51.0/128, 0},
          {23.0/96, 23.0/96, 0},
          {25.0/48, 23.0/96, 0},
          {23.0/96, 25.0/48, 0},
    };
    const std::vector<Pt3> pent2 = {
          {0.784067810742, -0.0, 0.0},
          {0.242290278262, 0.745692800624, 0.0},
          {-0.634324183633, 0.460863495951, 0.0},
          {-0.634324183633, -0.460863495951, 0.0},
          {0.242290278262, -0.745692800624, 0.0},
          {0.62624260665, 0.45499188658, 0.0},
          {0.62624260665, -0.45499188658, 0.0},
          {-0.239203390537, 0.736192337093, 0.0},
          {-0.774078432227, 0.0, 0.0},
          {-0.239203390537, -0.736192337093, 0.0},
          {-0.0, 0.0, 0.0},
          {0.740881372891, 0.237764129074, 0.0},
          {0.740881372891, -0.237764129074, 0.0},
          {0.455072059336, 0.631146900953, 0.0},
          {0.002817810742, 0.778093214026, 0.0},
          {-0.459631372891, 0.627834365757, 0.0},
          {-0.739139870078, 0.24312392361, 0.0},
          {-0.739139870078, -0.24312392361, 0.0},
          {-0.459631372891, -0.627834365757, 0.0},
          {0.455072059336, -0.631146900953, 0.0},
          {0.002817810742, -0.778093214026, 0.0},
          {0.338403084399, 0.245864232424, 0.0},
          {0.338403084399, -0.245864232424, 0.0},
          {-0.129258476343, 0.397816684681, 0.0},
          {-0.418289216113, 0.0, 0.0},
          {-0.129258476343, -0.397816684681, 0.0},
          {0.534067810742, -0.0, 0.0},
          {0.165036029668, 0.50792867155, 0.0},
          {-0.432069935039, 0.313917182878, 0.0},
          {-0.432069935039, -0.313917182878, 0.0},
          {0.165036029668, -0.50792867155, 0.0},
    };
    const double a72 = 2 * 3.14159265358979323846 / 5;
    std::vector<Pt3> pent0;
    for (int k = 0; k < 5; ++k) pent0.push_back({std::cos(a72 * k), std::sin(a72 * k), 0});
    auto make = [](const std::vector<Pt3>& pts, bool ngon) {
      bl::MB mb;
      std::vector<int> ring;
      for (const Pt3& p : pts) ring.push_back(mb.V(p.x, p.y, p.z));
      if (ngon) mb.Ngon(ring);
      else if (ring.size() == 3) mb.Tri(ring[0], ring[1], ring[2]);
      else mb.Quad(ring[0], ring[1], ring[2], ring[3]);
      return mb.Build();
    };
    const std::vector<Pt3> quad0 = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}, tri0 = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    struct Case { const char* name; const std::vector<Pt3>* l0; const std::vector<Pt3>* l2; bool ngon; int faces2; };
    const Case cases[] = {{"quad", &quad0, &quad2, false, 16}, {"triangle", &tri0, &tri2, false, 12}, {"pentagon", &pent0, &pent2, true, 20}};
    for (const Case& cs : cases) {
      Rig q("Mesh Subdivide");
      q.Feed(0, L({Value::MeshV(make(*cs.l0, cs.ngon))}));
      q.Set(1, I(0));
      q.Solve();
      const std::vector<Value> m0 = q.Items(0);
      Chk(m0.size() == 1 && m0[0].mesh && SamePointSet(*m0[0].mesh, *cs.l0, 1e-6), std::string("level 0 leaves the ") + cs.name + " as it was");
      q.Set(1, I(2));
      q.Solve();
      const std::vector<Value> m2 = q.Items(0);
      Chk(m2.size() == 1 && m2[0].mesh && SamePointSet(*m2[0].mesh, *cs.l2, 1e-6) && bl::CountMesh(m2[0].mesh->raw()).faces == cs.faces2,
          std::string("level 2 of the ") + cs.name + ": the Catmull-Clark points applied twice and " + std::to_string(cs.faces2) + " quads");
      Chk(m2.size() == 1 && m2[0].mesh && [&] {
        const ON_Mesh& rm = m2[0].mesh->raw();
        for (int f = 0; f < rm.FaceCount(); ++f) {
          const ON_MeshFace& fc = rm.m_F[f];
          const ON_3dVector n = ON_CrossProduct(ON_3dPoint(rm.m_V[fc.vi[2]]) - ON_3dPoint(rm.m_V[fc.vi[0]]), ON_3dPoint(rm.m_V[fc.vi[3]]) - ON_3dPoint(rm.m_V[fc.vi[1]]));
          if (!(n.z > 0)) return false;
        }
        return rm.FaceCount() > 0;
      }(), std::string("level 2 of the ") + cs.name + ": every quad is counter-clockwise seen from +z like the input");
      q.Set(1, I(1));
      BothWays(q, std::string("Mesh Subdivide ") + cs.name + " level 1", [&](Rig& x, const std::string& w) {
        const std::vector<Value> m1 = x.Items(0);
        Chk(m1.size() == 1 && m1[0].mesh && bl::CountMesh(m1[0].mesh->raw()).points == (cs.ngon ? 11 : cs.l0->size() == 4 ? 9 : 7), w + ": the level-1 point count");
      });
    }
  }
  Rig bad("Mesh Subdivide");
  bad.Set(0, N(1));
  bad.Solve();
  Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "something that is not a mesh is flagged and gives no output");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0017 Construct Point (Vector > Point): Point from X,Y,Z.
// Oracle: the point (X, Y, Z). Lists are matched to the longest by repeating the last item: X [1,2,3], Y [10], Z [0,5] give (1,10,0) (2,10,5) (3,10,5).
// Typed digits survive save and reload: (0.1234567890123, -2.5e-7, 12345.678901234). Wired to Deconstruct Point the coordinates come back as typed.
// The order matters: (1,2,3) is not (3,2,1).
D8_EXTRA_TEST(Sq6NodesConstructPointFromXyz) {
  Chk(InPalette("Construct Point", "Vector", "Point"), "Construct Point is in the palette under Vector > Point");
  Rig r("Construct Point");
  r.FeedNums(0, {1, 2, 3});
  r.FeedNums(1, {10});
  r.FeedNums(2, {0, 5});
  BothWays(r, "Construct Point lists", [&](Rig& x, const std::string& w) {
    const std::vector<Value> p = x.Items(0);
    Chk(p.size() == 3 && PointIs(p[0], 1, 10, 0) && PointIs(p[1], 2, 10, 5) && PointIs(p[2], 3, 10, 5), w + ": (1,10,0) (2,10,5) (3,10,5)");
  });
  Rig t("Construct Point");
  t.Set(0, N(0.1234567890123)); t.Set(1, N(-2.5e-7)); t.Set(2, N(12345.678901234));
  BothWays(t, "Construct Point typed", [&](Rig& x, const std::string& w) {
    const std::vector<Value> p = x.Items(0);
    Chk(p.size() == 1 && PointIs(p[0], 0.1234567890123, -2.5e-7, 12345.678901234, 1e-12), w + ": all digits of the three typed numbers survive");
  });
  {
    // H7 hardening. With nothing typed the point is (0,0,0); with only Z typed it is (0,0,Z); X, Y and Z are three different inputs: (7,8,9) is not (8,7,9).
    Rig z("Construct Point");
    z.Solve();
    Chk(z.Items(0).size() == 1 && PointIs(z.Items(0)[0], 0, 0, 0), "Construct Point defaults to (0,0,0)");
    Rig oz("Construct Point");
    oz.Set(2, N(4.5));
    oz.Solve();
    Chk(oz.Items(0).size() == 1 && PointIs(oz.Items(0)[0], 0, 0, 4.5), "only Z typed: (0,0,4.5)");
    Rig ord("Construct Point");
    ord.Set(0, N(7)); ord.Set(1, N(8)); ord.Set(2, N(9));
    ord.Solve();
    Chk(ord.Items(0).size() == 1 && ord.Items(0)[0].kind == Kind::Point && PointIs(ord.Items(0)[0], 7, 8, 9), "(7,8,9): X first, then Y, then Z");
  }
  Rig d("Construct Point");
  d.Set(0, N(1)); d.Set(1, N(2)); d.Set(2, N(3));
  Node* dec = d.g.Add("Deconstruct Point", 220, 0);
  Chk(dec != nullptr && d.g.Connect(d.node->id, 0, dec->id, 0), "Construct Point is wired into Deconstruct Point");
  d.Solve();
  if (dec) {
    const Tree& ox = dec->outputs[0].data;
    const Tree& oy = dec->outputs[1].data;
    const Tree& oz = dec->outputs[2].data;
    double x = -1, y = -1, z = -1;
    Chk(ox.First() && oy.First() && oz.First() && ox.First()->AsNumber(x) && oy.First()->AsNumber(y) && oz.First()->AsNumber(z) && x == 1 && y == 2 && z == 3,
        "Deconstruct Point gives back X = 1, Y = 2, Z = 3");
    Chk(d.Items(0).size() == 1 && PointIs(d.Items(0)[0], 1, 2, 3) && !PointIs(d.Items(0)[0], 3, 2, 1), "(1,2,3) is not (3,2,1): the order of the inputs is X, Y, Z");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0076 Brep Wireframe (Surface > Util): Wireframe curves of Brep.
// Oracle: the 12 edges of a box are the pairs of its 8 corners that differ in exactly one coordinate; a 1 x 2 x 3 box has four edges of each
// length 1, 2 and 3, total length 4*(1 + 2 + 3) = 24. The Box component's Brep (separate faces, no edge objects) and a Brep with real
// topology (BoxWelded) both give those 12 lines; a single unit patch gives its 4 boundary edges (total length 4).
// Something that is neither a Brep nor a surface is flagged.
D8_EXTRA_TEST(Sq6NodesBrepWireframeEdges) {
  Chk(InPalette("Brep Wireframe", "Surface", "Util"), "Brep Wireframe is in the palette under Surface > Util");
  const double dims[3] = {1, 2, 3};
  auto edges_ok = [&](const std::vector<Value>& e, std::string& why) {
    if (e.size() != 12) { why = "got " + std::to_string(e.size()) + " curves"; return false; }
    std::vector<bool> seen(12, false);
    double total = 0;
    for (const Value& v : e) {
      bl::Poly poly;
      if (!bl::CurvePoly(v, poly) || poly.pts.size() != 2) { why = "an edge is not a straight line"; return false; }
      total += bl::PolyLength(poly);
      // which of the 12 expected edges is it? corner coordinates are 0 or the dimension; the line differs in exactly one axis
      int axis = -1, fixed_a = 0, fixed_b = 0;
      double c[3][2];
      for (int k = 0; k < 3; ++k) { c[k][0] = (k == 0 ? poly.pts[0].x : k == 1 ? poly.pts[0].y : poly.pts[0].z); c[k][1] = (k == 0 ? poly.pts[1].x : k == 1 ? poly.pts[1].y : poly.pts[1].z); }
      int differing = 0;
      for (int k = 0; k < 3; ++k) if (!Near(c[k][0], c[k][1], 1e-9)) { ++differing; axis = k; }
      if (differing != 1) { why = "an edge differs in " + std::to_string(differing) + " coordinates"; return false; }
      for (int k = 0; k < 3; ++k) {
        if (k == axis) { if (!((Near(c[k][0], 0, 1e-9) && Near(c[k][1], dims[k], 1e-9)) || (Near(c[k][1], 0, 1e-9) && Near(c[k][0], dims[k], 1e-9)))) { why = "an edge does not span its box side"; return false; } continue; }
        if (!(Near(c[k][0], 0, 1e-9) || Near(c[k][0], dims[k], 1e-9))) { why = "an edge is not on the box surface"; return false; }
      }
      // slot = axis * 4 + the two fixed corner bits
      const int o1 = (axis + 1) % 3, o2 = (axis + 2) % 3;
      fixed_a = Near(c[o1][0], 0, 1e-9) ? 0 : 1;
      fixed_b = Near(c[o2][0], 0, 1e-9) ? 0 : 1;
      const size_t slot = static_cast<size_t>(axis * 4 + fixed_a * 2 + fixed_b);
      if (seen[slot]) { why = "an edge is listed twice"; return false; }
      seen[slot] = true;
    }
    if (!Near(total, 24.0, 1e-9)) { why = "total length " + std::to_string(total); return false; }
    return true;
  };
  {
    Rig r("Brep Wireframe");
    r.Feed(0, L({Value::BrepV(Brep::Box(0, 0, 0, 1, 2, 3))}));
    BothWays(r, "Brep Wireframe of a Box (separate faces)", [&](Rig& x, const std::string& w) {
      std::string why;
      Chk(edges_ok(x.Items(0), why), w + ": the 12 distinct box edges, total length 24 (" + why + ")");
    });
  }
  {
    // H7 hardening. Faces whose surface parameters run the other way still share their edges with the neighbouring face: the six surfaces of the Box component's
    // Brep are reversed in the u direction (faces 0, 2, 4) or the v direction (faces 1, 3, 5), so the shared edges are drawn in opposite directions by the two
    // faces; each of the 12 edges is still listed once.
    Brep rev = Brep::Box(0, 0, 0, 1, 2, 3);
    for (int f = 0; f < rev.raw().m_F.Count(); ++f) {
      ON_Surface* sf = const_cast<ON_Surface*>(rev.raw().m_F[f].SurfaceOf());
      if (sf) sf->Reverse(f % 2);
    }
    Rig rr("Brep Wireframe");
    rr.Feed(0, L({Value::BrepV(rev)}));
    rr.Solve();
    std::string why;
    Chk(edges_ok(rr.Items(0), why), "Brep Wireframe of a Box with reversed surface directions: the 12 distinct box edges, total length 24 (" + why + ")");
  }
  {
    Rig r("Brep Wireframe");
    r.Feed(0, L({Value::BrepV(Brep::BoxWelded(0, 0, 0, 1, 2, 3))}));
    r.Solve();
    std::string why;
    Chk(edges_ok(r.Items(0), why), "Brep Wireframe of a welded box: the 12 distinct box edges, total length 24 (" + why + ")");
  }
  {
    ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
    ns.MakeClampedUniformKnotVector(0, 1.0);
    ns.MakeClampedUniformKnotVector(1, 1.0);
    ns.SetCV(0, 0, ON_3dPoint(0, 0, 0)); ns.SetCV(1, 0, ON_3dPoint(1, 0, 0)); ns.SetCV(0, 1, ON_3dPoint(0, 1, 0)); ns.SetCV(1, 1, ON_3dPoint(1, 1, 0));
    dino8::kernel::NurbsSurface patch;
    patch.raw() = ns;
    Rig r("Brep Wireframe");
    r.Feed(0, L({Value::Surface(patch)}));
    r.Solve();
    const std::vector<Value> e = r.Items(0);
    double total = 0;
    for (const Value& v : e) { bl::Poly poly; if (bl::CurvePoly(v, poly)) total += bl::PolyLength(poly); }
    Chk(e.size() == 4 && Near(total, 4.0, 1e-9), "a unit patch gives its 4 boundary edges, total length 4");
  }
  {
    // H7 hardening. A sphere of radius 5 about the origin has ONE real edge, the seam: a half circle from pole to pole of length 5*pi = 15.707963267948966
    // (the poles themselves are collapsed edges of length 0 and are left out). Every curve listed has a positive length.
    Rig r("Brep Wireframe");
    r.Feed(0, L({Value::BrepV(Brep::Sphere(Point3d(0, 0, 0), 5.0))}));
    r.Solve();
    const std::vector<Value> e = r.Items(0);
    bool positive = true;
    double total = 0;
    for (const Value& v : e) {
      bl::Poly poly;
      const ON_NurbsCurve* nc = RawCurve(v);
      const double len = nc ? v.curve->LengthToTolerance(1e-12) : 0.0;
      if (!(len > 1e-9)) positive = false;
      total += len;
      (void)poly;
    }
    Chk(r.node->error.empty() && e.size() == 1 && positive && Near(total, 5 * 3.14159265358979323846, 1e-6), "a sphere gives its one seam edge, a half circle of length 5 pi, and no collapsed pole edge (got " + std::to_string(e.size()) + " curves)");
  }
  Rig bad("Brep Wireframe");
  bad.Set(0, N(3));
  bad.Solve();
  Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "something that is neither a Brep nor a surface is flagged");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-XSECT-0024 Solid Union (Intersect > Shape): Boolean union of solids.
// Oracle: inclusion-exclusion on boxes. A = [0,2]^3 (volume 8), B = [1,3] x [0.5,2.5] x [0.5,2.5] (8) overlap in [1,2] x [0.5,2] x [0.5,2] = 1 x 1.5 x 1.5 = 2.25:
//  union volume 8 + 8 - 2.25 = 13.75. With a distant box C = [10,11]^3 (1): 14.75. A with the disjoint box [10,12]^3 (8): 16. A with a box inside it
//  [0.5,1.5]^3 (1): 8. A alone: 8. A union volume that ignored the overlap would be 16 (negative control).
D8_EXTRA_TEST(Sq6NodesSolidUnionVolume) {
  Chk(InPalette("Solid Union", "Intersect", "Shape"), "Solid Union is in the palette under Intersect > Shape");
  auto box = [](double x0, double y0, double z0, double x1, double y1, double z1) { return Value::BrepV(Brep::Box(x0, y0, z0, x1, y1, z1)); };
  auto union_volume = [&](const std::vector<Value>& solids, double want, const std::string& what) {
    Rig r("Solid Union");
    r.Feed(0, L(solids));
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> m = x.Items(0);
      Chk(m.size() == 1 && m[0].mesh && Near(m[0].mesh->Volume(), want, 1e-9), w + ": volume " + std::to_string(want) + (m.size() == 1 && m[0].mesh ? " got " + std::to_string(m[0].mesh->Volume()) : " (no mesh)"));
    });
  };
  const Value a = box(0, 0, 0, 2, 2, 2);
  union_volume({a, box(1, 0.5, 0.5, 3, 2.5, 2.5)}, 13.75, "Solid Union overlapping boxes");
  union_volume({a, box(1, 0.5, 0.5, 3, 2.5, 2.5), box(10, 10, 10, 11, 11, 11)}, 14.75, "Solid Union three boxes");
  union_volume({a, box(10, 10, 10, 12, 12, 12)}, 16.0, "Solid Union disjoint boxes");
  union_volume({a, box(0.5, 0.5, 0.5, 1.5, 1.5, 1.5)}, 8.0, "Solid Union box inside a box");
  union_volume({a}, 8.0, "Solid Union of one solid");
  {
    // H7 hardening. The united solid's shape, not only its volume. A = [0,2]^3 and B = [1,3] x [0.5,2.5] x [0.5,2.5]: the union is one closed solid with the
    // bounding box [0,3] x [0,2.5] x [0,2.5] and the surface area 24 + 24 - 5.25 - 5.25 = 37.5 (each box loses the part of its boundary that lies inside the
    // other: for A the faces x = 2, y = 2, z = 2 inside B, 2.25 + 1.5 + 1.5; for B the faces x = 1, y = 0.5, z = 0.5 inside A, 2.25 + 1.5 + 1.5).
    // A, B and a distant C = [10,11]^3 have the bounding box [0,11]^3 and the area 37.5 + 6 = 43.5; a box inside a box is just the outer box: [0,2]^3, area 24.
    const struct { std::vector<Value> solids; double lo[3], hi[3]; double area; const char* what; } shape[] = {
        {{a, box(1, 0.5, 0.5, 3, 2.5, 2.5)}, {0, 0, 0}, {3, 2.5, 2.5}, 37.5, "overlapping boxes"},
        {{a, box(1, 0.5, 0.5, 3, 2.5, 2.5), box(10, 10, 10, 11, 11, 11)}, {0, 0, 0}, {11, 11, 11}, 43.5, "three boxes"},
        {{a, box(0.5, 0.5, 0.5, 1.5, 1.5, 1.5)}, {0, 0, 0}, {2, 2, 2}, 24.0, "a box inside a box"}};
    for (const auto& sh : shape) {
      Rig r("Solid Union");
      r.Feed(0, L(sh.solids));
      r.Solve();
      const std::vector<Value> m = r.Items(0);
      bool ok = m.size() == 1 && m[0].mesh;
      if (ok) {
        const ON_BoundingBox bb = m[0].mesh->raw().BoundingBox();
        ok = Near(bb.m_min.x, sh.lo[0], 1e-6) && Near(bb.m_min.y, sh.lo[1], 1e-6) && Near(bb.m_min.z, sh.lo[2], 1e-6) && Near(bb.m_max.x, sh.hi[0], 1e-6) &&
             Near(bb.m_max.y, sh.hi[1], 1e-6) && Near(bb.m_max.z, sh.hi[2], 1e-6) && Near(m[0].mesh->Area(), sh.area, 1e-9);
      }
      Chk(ok, std::string("Solid Union of ") + sh.what + ": bounding box and surface area as worked by hand");
    }
  }
  Rig none("Solid Union");
  none.Solve();
  Chk(none.Out(0).ItemCount() == 0, "no solids give no output");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-XSECT-0008 Brep x Curve (Intersect > Mathematical): Brep and curve intersection points.
// Oracle: the points where the curve meets the surface, worked by hand.
//  Box [0,2]^3 and the line (-1,1,1) -> (3,1,1): (0,1,1) a quarter and (2,1,1) three quarters of the way along the curve's domain.
//  The line (-1,-1,1) -> (3,3,1) runs through the vertical edges x = y = 0 and x = y = 2: (0,0,1) and (2,2,1), each listed once.
//  A line that misses: none. Sphere radius 5 about the origin and the line (-10,1,2) -> (10,1,2): x^2 + 1 + 4 = 25, x = +-sqrt 20 = +-4.4721359549995796,
//  at the fractions (10 -+ sqrt 20)/20 = 0.27639320225002106 and 0.72360679774997894 of the domain.
//  The circle of radius 1.2 about (1,1,1) in the plane z = 1 crosses the four side faces of the box at 8 points: (0, 1 +- s, 1) (2, 1 +- s, 1) (1 +- s, 0, 1) (1 +- s, 2, 1)
//  with s = sqrt(1.44 - 1) = sqrt 0.44; a circle of radius 2 lies outside the box faces: none.
D8_EXTRA_TEST(Sq6NodesBrepXCurveIntersectionPoints) {
  Chk(InPalette("Brep x Curve", "Intersect", "Mathematical"), "Brep x Curve is in the palette under Intersect > Mathematical");
  auto line = [](Point3d a, Point3d b) {
    dino8::kernel::NurbsCurve c;
    ON_NurbsCurve nc;
    ON_LineCurve(ON_3dPoint(a), ON_3dPoint(b)).GetNurbForm(nc);
    c.raw() = nc;
    return Value::Curve(c);
  };
  const Value boxv = Value::BrepV(Brep::Box(0, 0, 0, 2, 2, 2));
  {
    Rig r("Brep x Curve");
    r.Feed(0, L({boxv}));
    const Value through = line(Point3d(-1, 1, 1), Point3d(3, 1, 1));
    const ON_NurbsCurve& lc = through.curve->raw();
    r.Feed(1, L({through}));
    BothWays(r, "Brep x Curve line through a box", [&](Rig& x, const std::string& w) {
      const std::vector<Value> p = x.Items(0);
      Chk(p.size() == 2 && PointIs(p[0], 0, 1, 1, 1e-9) && PointIs(p[1], 2, 1, 1, 1e-9), w + ": entry (0,1,1) and exit (2,1,1)");
      const ON_Interval dm = lc.Domain();  // the curve's own parameter domain (the NURBS form of a line is parametrised by length)
      const std::vector<double> t = x.Numbers(1);
      Chk(t.size() == 2 && Near((t[0] - dm.Min()) / dm.Length(), 0.25, 1e-9) && Near((t[1] - dm.Min()) / dm.Length(), 0.75, 1e-9), w + ": a quarter and three quarters along the curve: " + Join(t));
    });
  }
  {
    Rig r("Brep x Curve");
    r.Feed(0, L({boxv}));
    r.Feed(1, L({line(Point3d(-1, -1, 1), Point3d(3, 3, 1))}));
    r.Solve();
    const std::vector<Value> p = r.Items(0);
    Chk(p.size() == 2 && PointIs(p[0], 0, 0, 1, 1e-9) && PointIs(p[1], 2, 2, 1, 1e-9), "a line through two vertical edges: each point is listed once, (0,0,1) and (2,2,1)");
    // H7 hardening. Lines through the box's corners and edges obliquely: (-1,-1,-1) -> (3,3,3) passes through the corners (0,0,0) and (2,2,2) (each met by three
    // faces) and gives those two points; (-1,-1,0.3) -> (3,3,2.3) passes through the edges x = y = 0 at z = 0.3 + 0.5 = 0.8 and x = y = 2 at z = 0.3 + 1.5 = 1.8.
    Rig oc("Brep x Curve");
    oc.Feed(0, L({boxv}));
    oc.Feed(1, L({line(Point3d(-1, -1, -1), Point3d(3, 3, 3))}));
    oc.Solve();
    Chk(oc.Items(0).size() == 2 && PointIs(oc.Items(0)[0], 0, 0, 0, 1e-9) && PointIs(oc.Items(0)[1], 2, 2, 2, 1e-9), "a line through two corners: each corner is listed once");
    Rig oe("Brep x Curve");
    oe.Feed(0, L({boxv}));
    oe.Feed(1, L({line(Point3d(-1, -1, 0.3), Point3d(3, 3, 2.3))}));
    oe.Solve();
    Chk(oe.Items(0).size() == 2 && PointIs(oe.Items(0)[0], 0, 0, 0.8, 1e-9) && PointIs(oe.Items(0)[1], 2, 2, 1.8, 1e-9), "an oblique line through two edges: (0,0,0.8) and (2,2,1.8), each listed once");
    Rig miss("Brep x Curve");
    miss.Feed(0, L({boxv}));
    miss.Feed(1, L({line(Point3d(-1, 5, 1), Point3d(3, 5, 1))}));
    miss.Solve();
    Chk(miss.Out(0).ItemCount() == 0 && miss.node->error.empty(), "a line that misses the box gives no points and no error");
  }
  {
    Rig r("Brep x Curve");
    r.Feed(0, L({Value::BrepV(Brep::Sphere(Point3d(0, 0, 0), 5.0))}));
    const Value through = line(Point3d(-10, 1, 2), Point3d(10, 1, 2));
    const ON_Interval dm = through.curve->raw().Domain();
    r.Feed(1, L({through}));
    r.Solve();
    const std::vector<Value> p = r.Items(0);
    const double rx = std::sqrt(20.0);
    Chk(p.size() == 2 && PointIs(p[0], -rx, 1, 2, 1e-9) && PointIs(p[1], rx, 1, 2, 1e-9), "a line through a sphere: (-sqrt 20, 1, 2) and (sqrt 20, 1, 2)");
    const std::vector<double> t = r.Numbers(1);
    Chk(t.size() == 2 && Near((t[0] - dm.Min()) / dm.Length(), (10 - rx) / 20, 1e-9) && Near((t[1] - dm.Min()) / dm.Length(), (10 + rx) / 20, 1e-9), "at the fractions (10 -+ sqrt 20)/20 of the line: " + Join(t));
    // H7 hardening. Saved to .dflow text, reloaded and solved again, the sphere case gives the same two points and parameters.
    std::unique_ptr<Rig> again = r.Reload();
    Chk(again->node != nullptr, "the sphere graph reloads");
    if (again->node) {
      again->Solve();
      const std::vector<Value> p2 = again->Items(0);
      const std::vector<double> t2 = again->Numbers(1);
      Chk(p2.size() == 2 && PointIs(p2[0], -rx, 1, 2, 1e-9) && PointIs(p2[1], rx, 1, 2, 1e-9) && t2.size() == 2 && Near(t2[0], t[0], 1e-9) && Near(t2[1], t[1], 1e-9), "after save and reload the sphere case gives the same points and parameters");
    }
  }
  {
    auto circle = [](double radius) {
      dino8::kernel::NurbsCurve c;
      ON_NurbsCurve nc;
      ON_Plane pl(ON_3dPoint(1, 1, 1), ON_3dVector(0, 0, 1));
      ON_Circle(pl, radius).GetNurbForm(nc);
      c.raw() = nc;
      return Value::Curve(c);
    };
    Rig r("Brep x Curve");
    r.Feed(0, L({boxv}));
    const Value circ = circle(1.2);
    r.Feed(1, L({circ}));
    r.Solve();
    const double s = std::sqrt(0.44);
    std::vector<Pt3> want = {{0, 1 + s, 1}, {0, 1 - s, 1}, {2, 1 + s, 1}, {2, 1 - s, 1}, {1 + s, 0, 1}, {1 - s, 0, 1}, {1 + s, 2, 1}, {1 - s, 2, 1}};
    const std::vector<Value> p = r.Items(0);
    bool ok = p.size() == 8;
    for (size_t i = 0; ok && i < p.size(); ++i) {
      bool hit = false;
      for (size_t k = 0; k < want.size() && !hit; ++k) if (PointIs(p[i], want[k].x, want[k].y, want[k].z, 1e-9)) { want.erase(want.begin() + static_cast<long>(k)); hit = true; }
      ok = hit;
    }
    Chk(ok && want.empty(), "a circle across the four side faces: the 8 hand-worked points (got " + std::to_string(p.size()) + ")");
    // H7 hardening. The parameter of every hit, taken to the circle itself (OpenNURBS evaluation, not the component), gives that hit's point, and the
    // parameters come in increasing order along the curve (the points are listed in order along the curve).
    const std::vector<double> tp = r.Numbers(1);
    bool param_ok = tp.size() == 8 && p.size() == 8 && circ.curve;
    for (size_t i = 0; param_ok && i < 8; ++i) {
      const ON_3dPoint at = circ.curve->raw().PointAt(tp[i]);
      param_ok = Near(at.x, p[i].point.x, 1e-9) && Near(at.y, p[i].point.y, 1e-9) && Near(at.z, p[i].point.z, 1e-9) && (i == 0 || tp[i] > tp[i - 1]);
    }
    Chk(param_ok, "the 8 curve parameters evaluate to the 8 points and increase along the circle");
    std::unique_ptr<Rig> again = r.Reload();
    Chk(again->node != nullptr, "the circle graph reloads");
    if (again->node) {
      again->Solve();
      Chk(again->Items(0).size() == 8 && SameNums(again->Numbers(1), tp, 1e-9), "after save and reload the circle case gives the same 8 parameters");
    }
    Rig out("Brep x Curve");
    out.Feed(0, L({boxv}));
    out.Feed(1, L({circle(2.0)}));
    out.Solve();
    Chk(out.Out(0).ItemCount() == 0, "a circle of radius 2 around the face centres misses the box faces: no points");
  }
  Rig bad("Brep x Curve");
  bad.Set(0, N(1));
  bad.Solve();
  Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "missing inputs are flagged and give no points");
}


// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-XSECT-0029 Split Brep (Intersect > Shape): Split Brep with cutters.
// Oracle: the pieces fill the solid, so their volumes add up to the original (box [0,4] x [0,2] x [0,2], volume 16) and each piece is the volume of the slab it is:
//  plane x = 1: pieces of 1*2*2 = 4 and 3*2*2 = 12.  planes x = 1 and x = 3: 4, 8, 4.  plane x = 10 misses: one piece of 16.
//  Solid cutter [1,3] x [-1,3] x [-1,3] (a slab right through the box): inside it 2*2*2 = 8, outside it two separate blocks [0,1] and [3,4] of 4 each: pieces 4, 4, 8.
// A cutter that is not a plane or a Brep, and a missing Brep, are flagged with no output.
// Not covered here: planes that cross each other (y = 1 then z = 1 gives four pieces of 4, but the kernel's second plane split is off by about 2e-6 in volume, beyond
// the row's 1e-9): that is the open SPLIT row of this row.
D8_EXTRA_TEST(Sq6NodesSplitBrepWithCutters) {
  Chk(InPalette("Split Brep", "Intersect", "Shape"), "Split Brep is in the palette under Intersect > Shape");
  const Value target = Value::BrepV(Brep::Box(0, 0, 0, 4, 2, 2));
  auto plane_at = [](Vector3d normal, Point3d origin) {
    ON_Plane op(ON_3dPoint(origin.x, origin.y, origin.z), ON_3dVector(normal.x, normal.y, normal.z));
    return Value::PlaneV(Plane::FromON(op));
  };
  auto volumes = [&](const std::vector<Value>& cutters, std::vector<double> want, const std::string& what) {
    Rig r("Split Brep");
    r.Feed(0, L({target}));
    r.Feed(1, L(cutters));
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> pieces = x.Items(0);
      std::vector<double> got;
      bool solids = true;
      for (const Value& p : pieces) {
        if (!p.brep) { solids = false; continue; }
        try { got.push_back(p.brep->VolumeOfSealedSolid()); } catch (const std::exception&) { solids = false; }
      }
      std::sort(got.begin(), got.end());
      std::sort(want.begin(), want.end());
      double total = 0;
      for (double v : got) total += v;
      Chk(solids && got.size() == want.size() && SameNums(got, want, 1e-9), w + ": piece volumes " + Join(want) + " (got " + Join(got) + ")");
      Chk(Near(total, 16.0, 1e-9), w + ": the pieces fill the solid, total volume 16");
    });
  };
  // H7 hardening. The ORDER of the pieces: for a plane the part on the opposite side of its normal comes first and the part the normal points to comes second.
  auto ordered = [&](const std::vector<Value>& cutters, const std::vector<double>& want, const std::string& what) {
    Rig r("Split Brep");
    r.Feed(0, L({target}));
    r.Feed(1, L(cutters));
    r.Solve();
    std::vector<double> got;
    for (const Value& p : r.Items(0)) {
      try { got.push_back(p.brep ? p.brep->VolumeOfSealedSolid() : -1.0); } catch (const std::exception&) { got.push_back(-2.0); }
    }
    Chk(SameNums(got, want, 1e-9), what + ": pieces in order " + Join(want) + " (got " + Join(got) + ")");
  };
  ordered({plane_at(Vector3d(1, 0, 0), Point3d(1, 0, 0))}, {12, 4}, "plane x = 1, normal +x (x above 1: 3*2*2 = 12)");
  ordered({plane_at(Vector3d(-1, 0, 0), Point3d(1, 0, 0))}, {4, 12}, "plane x = 1, normal -x (the side the normal points to is x below 1: 4)");
  ordered({plane_at(Vector3d(0, 1, 0), Point3d(2, 0.5, 1.5))}, {12, 4}, "plane y = 0.5, normal +y (y above 0.5: 4*1.5*2 = 12)");
  ordered({plane_at(Vector3d(0, 0, 1), Point3d(2, 1, 1.5))}, {4, 12}, "plane z = 1.5, normal +z (z above 1.5: 4*2*0.5 = 4)");
  ordered({plane_at(Vector3d(1, 0, 0), Point3d(1, 0, 0)), plane_at(Vector3d(1, 0, 0), Point3d(3, 0, 0))}, {4, 8, 4}, "planes x = 1 then x = 3 (above 1: 12 -> above 3: 4, below 3: 8; then below 1: 4)");
  ordered({plane_at(Vector3d(1, 0, 0), Point3d(3, 0, 0)), plane_at(Vector3d(1, 0, 0), Point3d(1, 0, 0))}, {4, 8, 4}, "planes x = 3 then x = 1 (each cutter splits every piece)");
  {
    // the oblique plane x + y = 2.5 (normal (1,1,0), through (2.5,0,0)): the part x + y < 2.5 has the cross-section area integral of (2.5 - y) dy for y in
    // [0,2] = 5 - 2 = 3, times the depth 2 = 6; the part x + y > 2.5 has 16 - 6 = 10; the normal points to the larger-x side, which comes first.
    ordered({plane_at(Vector3d(1, 1, 0), Point3d(2.5, 0, 0))}, {10, 6}, "oblique plane x + y = 2.5");
    // a plane given with long axes: X (0,2,0), Y (0,0,2) have the normal (4,0,0) (not a unit vector), through (1,0,0): it still cuts at x = 1
    Plane big;
    big.origin = Point3d(1, 0, 0);
    big.x = Vector3d(0, 2, 0);
    big.y = Vector3d(0, 0, 2);
    ordered({Value::PlaneV(big)}, {12, 4}, "plane with non-unit axes, cutting at x = 1");
    // a solid slab [1,3.5] x [-1,3] x [-1,3]: inside it 2.5*2*2 = 10; outside, two blocks [0,1] (4) and [3.5,4] (2): the pieces outside come first, the inside last
    Rig r("Split Brep");
    r.Feed(0, L({target}));
    r.Feed(1, L({Value::BrepV(Brep::Box(1, -1, -1, 3.5, 3, 3))}));
    r.Solve();
    std::vector<double> got;
    for (const Value& p : r.Items(0)) { try { got.push_back(p.brep ? p.brep->VolumeOfSealedSolid() : -1.0); } catch (const std::exception&) { got.push_back(-2.0); } }
    std::vector<double> head(got.begin(), got.size() >= 1 ? got.end() - 1 : got.end());
    std::sort(head.begin(), head.end());
    Chk(got.size() == 3 && SameNums(head, {2, 4}, 1e-9) && Near(got.back(), 10.0, 1e-9), "solid cutter: the two outside pieces (2 and 4) first, the inside piece (10) last: " + Join(got));
    // H7: surface areas worked by hand: the inside piece is the box [1,3.5] x [0,2] x [0,2], area 2*(2.5*2 + 2.5*2 + 2*2) = 28; the outside blocks [0,1] x [0,2]^2
    // and [3.5,4] x [0,2]^2 have the areas 2*(2 + 2 + 4) = 16 and 2*(1 + 1 + 4) = 12.
    std::vector<double> areas;
    for (const Value& pc : r.Items(0)) areas.push_back(pc.brep ? pc.brep->Area() : -1.0);
    std::vector<double> ahead(areas.begin(), areas.size() >= 1 ? areas.end() - 1 : areas.end());
    std::sort(ahead.begin(), ahead.end());
    Chk(areas.size() == 3 && SameNums(ahead, {12, 16}, 1e-9) && Near(areas.back(), 28.0, 1e-9), "the pieces' surface areas: outside 12 and 16, inside 28 (the box [1,3.5] x [0,2] x [0,2]): " + Join(areas));
  }
  volumes({plane_at(Vector3d(1, 0, 0), Point3d(1, 0, 0))}, {4, 12}, "Split Brep one plane");
  volumes({plane_at(Vector3d(1, 0, 0), Point3d(1, 0, 0)), plane_at(Vector3d(1, 0, 0), Point3d(3, 0, 0))}, {4, 8, 4}, "Split Brep two parallel planes");
  volumes({plane_at(Vector3d(1, 0, 0), Point3d(10, 0, 0))}, {16}, "Split Brep plane that misses");
  volumes({Value::BrepV(Brep::Box(1, -1, -1, 3, 3, 3))}, {4, 4, 8}, "Split Brep solid cutter");
  {
    Rig r("Split Brep");
    r.Feed(0, L({target}));
    r.Feed(1, L({N(3)}));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "a cutter that is not a plane or a Brep is flagged");
    Rig n("Split Brep");
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "a missing Brep is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0055 Merge Faces (Surface > Primitive): Merge coplanar faces in a Brep.
// Oracle: two boxes [0,2]^3 and [2,4] x [0,2] x [0,2] that share a face have the union box [0,4] x [0,2] x [0,2]: after merging it has 6 faces, area
// 2*(8 + 8 + 4) = 40 and volume 16. The raw union keeps the coplanar pieces apart, so the count of joins is (faces before) - 6.
//  An L-shaped union [0,2]^3 + [2,4] x [0,2] x [0,1] has 8 faces once merged (bottom, two long sides, back, top of A, top of B, the step, front),
//  volume 8 + 4 = 12 and area 24 + 16 - 2*2 = 36. A box has nothing to merge: 0 joins, 6 faces. The input Brep itself is not changed.
D8_EXTRA_TEST(Sq6NodesMergeFacesJoinsCoplanarFaces) {
  Chk(InPalette("Merge Faces", "Surface", "Primitive"), "Merge Faces is in the palette under Surface > Primitive");
  using dino8::kernel::BooleanOp;
  Brep two = dino8::kernel::BooleanCombineGeneral(Brep::Box(0, 0, 0, 2, 2, 2), Brep::Box(2, 0, 0, 4, 2, 2), BooleanOp::Union);
  const int before = two.LiveFaceCount();
  Chk(before > 6, "the raw union of the two boxes keeps more than 6 faces (" + std::to_string(before) + ")");
  Rig r("Merge Faces");
  const Value two_value = Value::BrepV(two);
  r.Feed(0, L({two_value}));
  BothWays(r, "Merge Faces two boxes", [&](Rig& x, const std::string& w) {
    const std::vector<Value> b = x.Items(0);
    Chk(b.size() == 1 && b[0].brep, w + ": a Brep comes out");
    if (b.size() != 1 || !b[0].brep) return;
    Chk(b[0].brep->LiveFaceCount() == 6, w + ": 6 faces remain (got " + std::to_string(b[0].brep->LiveFaceCount()) + ")");
    Chk(x.Numbers(1).size() == 1 && x.Num(1) == before - 6, w + ": the number of joins is faces before - 6 = " + std::to_string(before - 6));
    Chk(Near(b[0].brep->Area(), 40.0, 1e-9) && Near(b[0].brep->Volume(), 16.0, 1e-9), w + ": area 40 and volume 16");
  });
  Chk(two.LiveFaceCount() == before && two_value.brep && two_value.brep->LiveFaceCount() == before, "the input Brep (the object the component was given) still has its original faces");
  {
    Brep l_shape = dino8::kernel::BooleanCombineGeneral(Brep::Box(0, 0, 0, 2, 2, 2), Brep::Box(2, 0, 0, 4, 2, 1), BooleanOp::Union);
    Rig q("Merge Faces");
    q.Feed(0, L({Value::BrepV(l_shape)}));
    q.Solve();
    const std::vector<Value> b = q.Items(0);
    Chk(b.size() == 1 && b[0].brep && b[0].brep->LiveFaceCount() == 8 && Near(b[0].brep->Area(), 36.0, 1e-9) && Near(b[0].brep->Volume(), 12.0, 1e-9),
        "the L-shaped union merges to 8 faces with area 36 and volume 12 (pieces in different planes stay apart)");
  }
  {
    Rig q("Merge Faces");
    q.Feed(0, L({Value::BrepV(Brep::BoxWelded(0, 0, 0, 1, 2, 3))}));
    q.Solve();
    const std::vector<Value> b = q.Items(0);
    Chk(b.size() == 1 && b[0].brep && b[0].brep->LiveFaceCount() == 6 && q.Num(1) == 0, "a box has nothing to merge: 0 joins and 6 faces");
    Rig bad("Merge Faces");
    bad.Set(0, N(1));
    bad.Solve();
    Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "something that is not a Brep is flagged");
    Rig tol("Merge Faces");
    tol.Feed(0, L({Value::BrepV(Brep::BoxWelded(0, 0, 0, 1, 2, 3))}));
    tol.Set(1, N(0));
    tol.Solve();
    Chk(!tol.node->error.empty() && tol.Out(0).ItemCount() == 0, "a tolerance of 0 is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0069 Rebuild Surface (Surface > Util): Rebuild surface with point counts and degrees.
// Oracle: a surface that the new net can represent exactly is reproduced: the bilinear patch z = x + y (corner heights 0, 1, 1, 2) rebuilt to 5 x 4
// control points of degree 3 x 2, and a bicubic Bezier patch (4 x 4 control points, heights below) rebuilt to 4 x 4 (the same control points) or 6 x 5 degree 3 x 3:
// the control net has exactly the requested counts and degrees, the rebuilt surface passes through the same point at every (u, v) of a 9 x 9 grid
// (within 1e-9) and the reported deviation is about 0 (within 1e-9). The same bicubic patch refitted to degree 2 with 3 x 3 points cannot be exact:
// the deviation is reported (above 1e-3, and an independent 33 x 33 grid measurement agrees within 25 percent).
// A count that is not above its degree and a degree of 0 are flagged with no output.
D8_EXTRA_TEST(Sq6NodesRebuildSurfaceNet) {
  Chk(InPalette("Rebuild Surface", "Surface", "Util"), "Rebuild Surface is in the palette under Surface > Util");
  using dino8::kernel::NurbsSurface;
  auto bilinear = [](double z00, double z10, double z01, double z11) {
    ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
    ns.MakeClampedUniformKnotVector(0, 1.0); ns.MakeClampedUniformKnotVector(1, 1.0);
    ns.SetCV(0, 0, ON_3dPoint(0, 0, z00)); ns.SetCV(1, 0, ON_3dPoint(1, 0, z10)); ns.SetCV(0, 1, ON_3dPoint(0, 1, z01)); ns.SetCV(1, 1, ON_3dPoint(1, 1, z11));
    NurbsSurface s; s.raw() = ns; return s;
  };
  const double h[4][4] = {{0, 1, 0.5, 0}, {1, 3, 2, 0.5}, {0.5, 2, 3, 1}, {0, 0.5, 1, 0}};
  auto bicubic = [&]() {
    ON_NurbsSurface ns(3, false, 4, 4, 4, 4);
    ns.MakeClampedUniformKnotVector(0, 1.0); ns.MakeClampedUniformKnotVector(1, 1.0);
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) ns.SetCV(i, j, ON_3dPoint(i / 3.0 * 4.0, j / 3.0 * 4.0, h[i][j]));
    NurbsSurface s; s.raw() = ns; return s;
  };
  auto grid_dev = [](const NurbsSurface& a, const NurbsSurface& b, int n) {
    const ON_Interval du = a.raw().Domain(0), dv = a.raw().Domain(1);
    double worst = 0;
    for (int i = 0; i <= n; ++i)
      for (int j = 0; j <= n; ++j) {
        const double u = du.ParameterAt(static_cast<double>(i) / n), v = dv.ParameterAt(static_cast<double>(j) / n);
        const ON_3dPoint pa = a.raw().PointAt(u, v), pb = b.raw().PointAt(u, v);
        worst = std::max(worst, std::sqrt((pa.x - pb.x) * (pa.x - pb.x) + (pa.y - pb.y) * (pa.y - pb.y) + (pa.z - pb.z) * (pa.z - pb.z)));
      }
    return worst;
  };
  auto run = [&](const NurbsSurface& src, int uc, int vc, int ud, int vd, const std::string& what, bool exact) {
    Rig r("Rebuild Surface");
    r.Feed(0, L({Value::Surface(src)}));
    r.Set(1, I(uc)); r.Set(2, I(vc)); r.Set(3, I(ud)); r.Set(4, I(vd));
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> s = x.Items(0);
      Chk(s.size() == 1 && s[0].surface, w + ": a surface comes out");
      if (s.size() != 1 || !s[0].surface) return;
      Chk(s[0].surface->CVCountU() == uc && s[0].surface->CVCountV() == vc && s[0].surface->DegreeU() == ud && s[0].surface->DegreeV() == vd,
          w + ": " + std::to_string(uc) + " x " + std::to_string(vc) + " control points of degree " + std::to_string(ud) + " x " + std::to_string(vd));
      const double measured = grid_dev(src, *s[0].surface, exact ? 8 : 32);
      if (exact) {
        Chk(measured < 1e-9 && x.Num(1) < 1e-9, w + ": same point at every (u,v) of a 9 x 9 grid and a reported deviation of about 0 (measured " + std::to_string(measured) + ", reported " + std::to_string(x.Num(1)) + ")");
      } else {
        Chk(x.Num(1) > 1e-3 && measured > 1e-3 && measured <= x.Num(1) * 1.25 && measured >= x.Num(1) * 0.75,
            w + ": the deviation is reported and agrees with an independent measurement (measured " + std::to_string(measured) + ", reported " + std::to_string(x.Num(1)) + ")");
      }
    });
  };
  run(bilinear(0, 1, 1, 2), 5, 4, 3, 2, "Rebuild Surface tilted patch to 5x4 degree 3x2", true);
  run(bicubic(), 4, 4, 3, 3, "Rebuild Surface bicubic to 4x4", true);
  run(bicubic(), 6, 5, 3, 3, "Rebuild Surface bicubic to 6x5", true);
  run(bicubic(), 3, 3, 2, 2, "Rebuild Surface bicubic to 3x3 degree 2", false);
  {
    Rig r("Rebuild Surface");
    r.Feed(0, L({Value::Surface(bicubic())}));
    r.Set(1, I(4)); r.Set(2, I(4)); r.Set(3, I(3)); r.Set(4, I(3));
    r.Solve();
    const std::vector<Value> s = r.Items(0);
    bool same_net = s.size() == 1 && s[0].surface;
    for (int i = 0; same_net && i < 4; ++i)
      for (int j = 0; j < 4; ++j) {
        ON_3dPoint p;
        s[0].surface->raw().GetCV(i, j, p);
        if (!(Near(p.x, i / 3.0 * 4.0, 1e-9) && Near(p.y, j / 3.0 * 4.0, 1e-9) && Near(p.z, h[i][j], 1e-9))) same_net = false;
      }
    Chk(same_net, "rebuilding a bicubic patch to 4 x 4 degree 3 gives back its own control points");
    r.Set(1, I(3));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "3 control points for degree 3 are flagged and give no surface");
    Chk(r.node->error.find("more control points than the degree") != std::string::npos, "the refusal says that more control points than the degree are needed: " + r.node->error);
    r.Set(1, I(4)); r.Set(3, I(0));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "degree 0 is flagged and gives no surface");
    Chk(r.node->error.find("degrees of 1 or more") != std::string::npos, "the refusal of degree 0 says degrees of 1 or more: " + r.node->error);
    // H7 hardening. The same limits in V: V Count equal to V Degree (3 and 3) and V Degree 0 are flagged, and a V Degree 0 is flagged on its own.
    r.Set(3, I(3));
    r.Set(2, I(3));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.node->error.find("more control points than the degree") != std::string::npos, "3 control points in V for degree 3 are flagged (more control points than the degree are needed) and give no surface");
    r.Set(2, I(4)); r.Set(4, I(0));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.node->error.find("degrees of 1 or more") != std::string::npos, "V degree 0 is flagged (degrees of 1 or more) and gives no surface");
    r.Set(4, I(3));
    r.Solve();
    Chk(r.node->error.empty() && r.Out(0).ItemCount() == 1, "with every count above its degree the bicubic patch is rebuilt without an error");
  }
  {
    // H7 hardening. The parameter domain is kept: the bilinear patch z = x + y over the domain [2,5] x [-1,1] rebuilt to 4 x 3 points of degree 3 x 2 keeps
    // the domain [2,5] x [-1,1], and the same point at every (u,v) of the grid (the patch is representable, deviation about 0).
    ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
    ns.MakeClampedUniformKnotVector(0, 1.0); ns.MakeClampedUniformKnotVector(1, 1.0);
    ns.SetCV(0, 0, ON_3dPoint(0, 0, 0)); ns.SetCV(1, 0, ON_3dPoint(1, 0, 1)); ns.SetCV(0, 1, ON_3dPoint(0, 1, 1)); ns.SetCV(1, 1, ON_3dPoint(1, 1, 2));
    ns.SetDomain(0, 2.0, 5.0);
    ns.SetDomain(1, -1.0, 1.0);
    NurbsSurface src;
    src.raw() = ns;
    Rig r("Rebuild Surface");
    r.Feed(0, L({Value::Surface(src)}));
    r.Set(1, I(4)); r.Set(2, I(3)); r.Set(3, I(3)); r.Set(4, I(2));
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    Chk(out.size() == 1 && out[0].surface && Near(out[0].surface->raw().Domain(0).Min(), 2.0, 1e-12) && Near(out[0].surface->raw().Domain(0).Max(), 5.0, 1e-12) &&
            Near(out[0].surface->raw().Domain(1).Min(), -1.0, 1e-12) && Near(out[0].surface->raw().Domain(1).Max(), 1.0, 1e-12),
        "the rebuilt surface keeps the parameter domain [2,5] x [-1,1]");
    Chk(out.size() == 1 && out[0].surface && grid_dev(src, *out[0].surface, 8) < 1e-9 && r.Num(1) < 1e-9, "and passes through the same points at every (u,v) of the grid");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
