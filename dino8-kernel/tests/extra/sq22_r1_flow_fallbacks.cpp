// SQ22 repair squad r1: extra assertions for the node rows D8-BLENDER-SPLIT-0042 (Curve Line), D8-BLENDER-SPLIT-0073 (Mesh Circle) and D8-BLENDER-SPLIT-0078 (Ico Sphere).
// Oracle: the defaults named in each node's own description and in the row statements. An input that holds no number (or no point, no vector) reads as the node's default
// value, exactly as the same input left untouched does: Curve Line End (0,0,1), Direction (0,0,1), Length 1; Mesh Circle Vertices 32, Radius 1, Fill Type 0 (none); Ico Sphere Radius 1,
// Subdivisions 1 (the icosahedron: 12 vertices, 20 triangles, every vertex on the unit sphere, poles on the Z axis). The inputs are typed with a text that is neither a number nor a point
// (the fallback path of every node reader), so the default must come from the node, not from the port.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>

#include "flow/FlowBlenderCommon.h"
#include "sq6_splits_flow.h"

namespace {
using namespace sq6s;
const double kPiF = 3.14159265358979323846;
Value NotAValue() { return Value::Text("none"); }
}  // namespace

D8_EXTRA_TEST(Sq22R1CurveLineReadsMissingInputsAsItsDefaults) {
  // Points mode: Start and End are not points -> the defaults (0,0,0) and (0,0,1): the line is 1 long along +z.
  {
    Graph g;
    Node* line = g.Add("Curve Line", 0, 0);
    Type(line, 0, I(0));
    Type(line, 1, NotAValue());
    Type(line, 2, NotAValue());
    Solve(g);
    const PolyPts c = ReadPoly(Item(*line, 0));
    Chk(c.ok && c.pts.size() == 2 && Near(c.pts[0].x, 0) && Near(c.pts[0].y, 0) && Near(c.pts[0].z, 0) && Near(c.pts[1].x, 0) && Near(c.pts[1].y, 0) && Near(c.pts[1].z, 1),
        "Points mode with a Start and an End that are not points: the line runs from (0,0,0) to the default end (0,0,1)");
  }
  // Direction mode: Direction and Length are not usable -> direction (0,0,1), length 1: end (0,0,1) from the typed start (2,3,4) is (2,3,5).
  {
    Graph g;
    Node* line = g.Add("Curve Line", 0, 0);
    Type(line, 0, I(1));
    Type(line, 1, P(2, 3, 4));
    Type(line, 3, NotAValue());
    Type(line, 4, NotAValue());
    Solve(g);
    const PolyPts c = ReadPoly(Item(*line, 0));
    Chk(c.ok && c.pts.size() == 2 && Near(c.pts[1].x, 2) && Near(c.pts[1].y, 3) && Near(c.pts[1].z, 5), "Direction mode with an unusable Direction and Length: the end is start + (0,0,1) x 1 = (2,3,5)");
  }
  // Direction typed, Length not usable: the default length 1 along the typed direction (3,4,12)/13 from the origin: the end is (3/13, 4/13, 12/13).
  {
    Graph g;
    Node* line = g.Add("Curve Line", 0, 0);
    Type(line, 0, I(1));
    Type(line, 3, V(3, 4, 12));
    Type(line, 4, NotAValue());
    Solve(g);
    const PolyPts c = ReadPoly(Item(*line, 0));
    Chk(c.ok && c.pts.size() == 2 && Near(c.pts[1].x, 3.0 / 13.0, 1e-12) && Near(c.pts[1].y, 4.0 / 13.0, 1e-12) && Near(c.pts[1].z, 12.0 / 13.0, 1e-12), "an unusable Length reads as 1 along the typed direction");
  }
  // Length typed, Direction not usable: the default direction +z times the typed length 2.5.
  {
    Graph g;
    Node* line = g.Add("Curve Line", 0, 0);
    Type(line, 0, I(1));
    Type(line, 3, NotAValue());
    Type(line, 4, N(2.5));
    Solve(g);
    const PolyPts c = ReadPoly(Item(*line, 0));
    Chk(c.ok && c.pts.size() == 2 && Near(c.pts[1].x, 0) && Near(c.pts[1].y, 0) && Near(c.pts[1].z, 2.5), "an unusable Direction reads as +z: the end is (0,0,2.5)");
  }
}

D8_EXTRA_TEST(Sq22R1MeshCircleReadsMissingInputsAsItsDefaults) {
  // Vertices, Radius and Fill Type are not usable: the default circle of 32 points of radius 1 starting at (1,0,0), 32 edges and no face.
  Graph g;
  Node* mc = g.Add("Mesh Circle", 0, 0);
  Type(mc, 0, NotAValue());
  Type(mc, 1, NotAValue());
  Type(mc, 2, NotAValue());
  Solve(g);
  const Value m = Item(*mc, 0);
  const dino8::flow::bl::MeshCounts k = m.mesh ? dino8::flow::bl::CountMesh(m.mesh->raw()) : dino8::flow::bl::MeshCounts{};
  Chk(m.mesh && k.points == 32 && k.edges == 32 && k.faces == 0, "Vertices, Radius and Fill Type that are not usable read as 32 points, 32 edges, no face");
  bool on_circle = m.mesh != nullptr;
  if (m.mesh) {
    const ON_Mesh& r = m.mesh->raw();
    for (int j = 0; j < 32 && j < r.VertexCount(); ++j)
      on_circle = on_circle && std::fabs(r.m_V[j].x - std::cos(2.0 * kPiF * j / 32.0)) < 1e-6 && std::fabs(r.m_V[j].y - std::sin(2.0 * kPiF * j / 32.0)) < 1e-6 && std::fabs(r.m_V[j].z) < 1e-9;
  }
  Chk(on_circle, "vertex j of the default circle is (cos(2 pi j / 32), sin(2 pi j / 32), 0): radius 1, counter-clockwise from (1,0,0)");
  // A usable Vertices with an unusable Radius keeps the count and uses radius 1; a usable Radius with unusable Vertices keeps the radius and uses 32 points.
  Graph g2;
  Node* a = g2.Add("Mesh Circle", 0, 0);
  Type(a, 0, I(6));
  Type(a, 1, NotAValue());
  Solve(g2);
  const Value ma = Item(*a, 0);
  bool six = ma.mesh && ma.mesh->VertexCount() == 6;
  for (int j = 0; six && j < 6; ++j) six = std::fabs(ma.mesh->raw().m_V[j].x - std::cos(2.0 * kPiF * j / 6.0)) < 1e-6 && std::fabs(ma.mesh->raw().m_V[j].y - std::sin(2.0 * kPiF * j / 6.0)) < 1e-6;
  Chk(six, "6 vertices with an unusable Radius: the hexagon of radius 1");
  Graph g3;
  Node* b = g3.Add("Mesh Circle", 0, 0);
  Type(b, 0, NotAValue());
  Type(b, 1, N(4));
  Solve(g3);
  const Value mb = Item(*b, 0);
  Chk(mb.mesh && mb.mesh->VertexCount() == 32 && std::fabs(mb.mesh->raw().m_V[0].x - 4.0) < 1e-6 && std::fabs(mb.mesh->raw().m_V[8].y - 4.0) < 1e-5, "unusable Vertices with Radius 4: 32 points, the first at (4,0,0) and the point at a quarter turn at (0,4,0)");
}

D8_EXTRA_TEST(Sq22R1IcoSphereReadsMissingInputsAsItsDefaults) {
  // Radius and Subdivisions are not usable: the unit icosahedron, 12 vertices, 20 triangles, vertex 0 the north pole (0,0,1) and vertex 11 the south pole (0,0,-1).
  Graph g;
  Node* ico = g.Add("Ico Sphere", 0, 0);
  Type(ico, 0, NotAValue());
  Type(ico, 1, NotAValue());
  Solve(g);
  const Value m = Item(*ico, 0);
  Chk(m.mesh && m.mesh->VertexCount() == 12 && m.mesh->FaceCount() == 20, "Radius and Subdivisions that are not usable read as the icosahedron: 12 vertices, 20 triangles");
  bool unit = m.mesh != nullptr;
  if (m.mesh) {
    const ON_Mesh& r = m.mesh->raw();
    for (int i = 0; i < r.VertexCount(); ++i) unit = unit && std::fabs(std::sqrt(double(r.m_V[i].x) * r.m_V[i].x + double(r.m_V[i].y) * r.m_V[i].y + double(r.m_V[i].z) * r.m_V[i].z) - 1.0) < 1e-6;
    unit = unit && r.VertexCount() == 12 && std::fabs(r.m_V[0].z - 1.0) < 1e-6 && std::fabs(r.m_V[11].z + 1.0) < 1e-6;
  }
  Chk(unit, "every vertex of the default icosahedron is on the unit sphere, with the poles on the Z axis");
  // A typed Radius 2.5 with an unusable Subdivisions: still 12 vertices, all at distance 2.5; a typed Subdivisions 2 with an unusable Radius: 42 vertices and 80 triangles on the unit sphere.
  Graph g2;
  Node* a = g2.Add("Ico Sphere", 0, 0);
  Type(a, 0, N(2.5));
  Type(a, 1, NotAValue());
  Solve(g2);
  const Value ma = Item(*a, 0);
  bool r25 = ma.mesh && ma.mesh->VertexCount() == 12;
  for (int i = 0; r25 && i < 12; ++i) {
    const ON_3fPoint& p = ma.mesh->raw().m_V[i];
    r25 = std::fabs(std::sqrt(double(p.x) * p.x + double(p.y) * p.y + double(p.z) * p.z) - 2.5) < 1e-5;
  }
  Chk(r25, "a typed Radius 2.5 with an unusable Subdivisions: the icosahedron of radius 2.5");
  Graph g3;
  Node* b = g3.Add("Ico Sphere", 0, 0);
  Type(b, 0, NotAValue());
  Type(b, 1, I(2));
  Solve(g3);
  const Value mb = Item(*b, 0);
  bool s2 = mb.mesh && mb.mesh->VertexCount() == 42 && mb.mesh->FaceCount() == 80;
  for (int i = 0; s2 && i < 42; ++i) {
    const ON_3fPoint& p = mb.mesh->raw().m_V[i];
    s2 = std::fabs(std::sqrt(double(p.x) * p.x + double(p.y) * p.y + double(p.z) * p.z) - 1.0) < 1e-6;
  }
  Chk(s2, "Subdivisions 2 with an unusable Radius: 42 vertices, 80 triangles, all on the unit sphere");
}

// Nodes left exactly as they are placed (no input typed, none wired) read the defaults of their input ports, which are the defaults named in each node's description: Ico Sphere Radius 1 and
// Subdivisions 1; Mesh Circle Vertices 32, Radius 1, Fill Type 0; Curve Line Mode 0 (Points) with Start (0,0,0) and End (0,0,1).
D8_EXTRA_TEST(Sq22R1UntouchedNodesReadTheDefaultsOfTheirPorts) {
  {
    Graph g;
    Node* ico = g.Add("Ico Sphere", 0, 0);
    Solve(g);
    const Value m = Item(*ico, 0);
    bool unit = m.mesh && m.mesh->VertexCount() == 12 && m.mesh->FaceCount() == 20;
    for (int i = 0; unit && i < 12; ++i) {
      const ON_3fPoint& p = m.mesh->raw().m_V[i];
      unit = std::fabs(std::sqrt(double(p.x) * p.x + double(p.y) * p.y + double(p.z) * p.z) - 1.0) < 1e-6;
    }
    Chk(unit, "an untouched Ico Sphere is the unit icosahedron: 12 vertices on the unit sphere, 20 triangles");
  }
  {
    Graph g;
    Node* mc = g.Add("Mesh Circle", 0, 0);
    Solve(g);
    const Value m = Item(*mc, 0);
    const dino8::flow::bl::MeshCounts k = m.mesh ? dino8::flow::bl::CountMesh(m.mesh->raw()) : dino8::flow::bl::MeshCounts{};
    Chk(m.mesh && k.points == 32 && k.edges == 32 && k.faces == 0 && std::fabs(m.mesh->raw().m_V[0].x - 1.0) < 1e-6 && std::fabs(m.mesh->raw().m_V[8].y - 1.0) < 1e-5,
        "an untouched Mesh Circle has 32 points of radius 1 from (1,0,0), 32 edges and no face");
  }
  {
    Graph g;
    Node* line = g.Add("Curve Line", 0, 0);
    Solve(g);
    const PolyPts c = ReadPoly(Item(*line, 0));
    Chk(c.ok && c.pts.size() == 2 && Near(c.pts[0].x, 0) && Near(c.pts[0].y, 0) && Near(c.pts[0].z, 0) && Near(c.pts[1].x, 0) && Near(c.pts[1].y, 0) && Near(c.pts[1].z, 1),
        "an untouched Curve Line runs from (0,0,0) to (0,0,1)");
  }
  {
    // Direction mode with Direction and Length untouched: the default direction (0,0,1) and length 1 from the typed start (2,3,4) end at (2,3,5).
    Graph g;
    Node* line = g.Add("Curve Line", 0, 0);
    Type(line, 0, I(1));
    Type(line, 1, P(2, 3, 4));
    Solve(g);
    const PolyPts c = ReadPoly(Item(*line, 0));
    Chk(c.ok && c.pts.size() == 2 && Near(c.pts[0].x, 2) && Near(c.pts[0].y, 3) && Near(c.pts[0].z, 4) && Near(c.pts[1].x, 2) && Near(c.pts[1].y, 3) && Near(c.pts[1].z, 5),
        "an untouched Direction and Length in Direction mode are (0,0,1) and 1: the line from (2,3,4) ends at (2,3,5)");
  }
}

// Subdivisions is limited to 1..7: below 1 reads as 1 (the icosahedron), above 7 reads as 7. With V = 10 * 4^(s-1) + 2 and F = 20 * 4^(s-1) (the closed forms of the description): s = 7 gives
// 40962 vertices and 81920 triangles.
D8_EXTRA_TEST(Sq22R1IcoSphereLimitsItsSubdivisionsToOneThroughSeven) {
  for (long long sub : {0LL, -3LL, 1LL}) {
    Graph g;
    Node* ico = g.Add("Ico Sphere", 0, 0);
    Type(ico, 1, I(sub));
    Solve(g);
    const Value m = Item(*ico, 0);
    Chk(m.mesh && m.mesh->VertexCount() == 12 && m.mesh->FaceCount() == 20, "a Subdivisions of 1 or below gives the icosahedron: 12 vertices, 20 triangles");
  }
  for (long long sub : {7LL, 9LL, 100LL}) {
    Graph g;
    Node* ico = g.Add("Ico Sphere", 0, 0);
    Type(ico, 1, I(sub));
    Solve(g);
    const Value m = Item(*ico, 0);
    Chk(m.mesh && m.mesh->VertexCount() == 40962 && m.mesh->FaceCount() == 81920, "a Subdivisions of 7 or above gives 40962 vertices and 81920 triangles");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
