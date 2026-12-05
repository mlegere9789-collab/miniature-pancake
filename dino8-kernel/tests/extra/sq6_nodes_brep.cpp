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

dino8::kernel::Mesh UnitCube() {
  bl::MB mb;
  for (int k = 0; k < 8; ++k) mb.V((k & 1) ? 1 : 0, (k & 2) ? 1 : 0, (k & 4) ? 1 : 0);
  mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
  return mb.Build();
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
    r.Set(1, I(2));
    r.Solve();
    const std::vector<Value> m = r.Items(0);
    const bl::MeshCounts c = m.size() == 1 && m[0].mesh ? bl::CountMesh(m[0].mesh->raw()) : bl::MeshCounts();
    Chk(c.points == 98 && c.edges == 192 && c.faces == 96, "level 2: 98 points, 192 edges, 96 quads (got " + CountsText(c) + ")");
    r.Set(1, I(0));
    r.Solve();
    const std::vector<Value> m0 = r.Items(0);
    const bl::MeshCounts c0 = m0.size() == 1 && m0[0].mesh ? bl::CountMesh(m0[0].mesh->raw()) : bl::MeshCounts();
    Chk(c0.points == 8 && c0.faces == 6 && m0.size() == 1 && SamePointSet(*m0[0].mesh, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}}, 1e-12),
        "level 0 leaves the cube as it was");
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
    r.Feed(1, L({circle(1.2)}));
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
  r.Feed(0, L({Value::BrepV(two)}));
  BothWays(r, "Merge Faces two boxes", [&](Rig& x, const std::string& w) {
    const std::vector<Value> b = x.Items(0);
    Chk(b.size() == 1 && b[0].brep, w + ": a Brep comes out");
    if (b.size() != 1 || !b[0].brep) return;
    Chk(b[0].brep->LiveFaceCount() == 6, w + ": 6 faces remain (got " + std::to_string(b[0].brep->LiveFaceCount()) + ")");
    Chk(x.Numbers(1).size() == 1 && x.Num(1) == before - 6, w + ": the number of joins is faces before - 6 = " + std::to_string(before - 6));
    Chk(Near(b[0].brep->Area(), 40.0, 1e-9) && Near(b[0].brep->Volume(), 16.0, 1e-9), w + ": area 40 and volume 16");
  });
  Chk(two.LiveFaceCount() == before, "the input Brep still has its original faces");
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
    r.Set(1, I(4)); r.Set(3, I(0));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "degree 0 is flagged and gives no surface");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
