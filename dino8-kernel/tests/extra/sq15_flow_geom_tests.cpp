// Squad "flow", wave 15: Mesh Volume, Divide Domain2 and Length Domain. Each test builds a real Flow graph, solves it headlessly, saves it to .dflow text
// and reloads it. Expected values are closed forms derived in the comment above each test (a box volume, a determinant, an arc-length integral).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
const double kPi15 = 3.14159265358979323846;

bool Flagged15g(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }

// The faces of a box [x0,x1] x [y0,y1] x [z0,z1], every face counter-clockwise seen from outside (normals out). `flip` reverses all of them,
// `tris` splits each quad into two triangles.
dino8::kernel::Mesh Box(double x0, double y0, double z0, double x1, double y1, double z1, bool flip = false, bool tris = false, int skip_face = -1) {
  dino8::flow::bl::MB mb;
  const int v0 = mb.V(x0, y0, z0), v1 = mb.V(x1, y0, z0), v2 = mb.V(x1, y1, z0), v3 = mb.V(x0, y1, z0);
  const int v4 = mb.V(x0, y0, z1), v5 = mb.V(x1, y0, z1), v6 = mb.V(x1, y1, z1), v7 = mb.V(x0, y1, z1);
  const int faces[6][4] = {{v0, v3, v2, v1}, {v4, v5, v6, v7}, {v0, v1, v5, v4}, {v3, v7, v6, v2}, {v0, v4, v7, v3}, {v1, v2, v6, v5}};
  for (int f = 0; f < 6; ++f) {
    if (f == skip_face) continue;
    int a = faces[f][0], b = faces[f][1], c = faces[f][2], d = faces[f][3];
    if (flip) { std::swap(b, d); }
    if (tris) { mb.Tri(a, b, c); mb.Tri(a, c, d); }
    else mb.Quad(a, b, c, d);
  }
  return mb.Build();
}
Value MeshVal(const dino8::kernel::Mesh& m) { return Value::MeshV(m); }
double VolOf(const dino8::kernel::Mesh& m, Point3d* centroid = nullptr, bool* flagged = nullptr, bool* warned = nullptr) {
  Rig r("Mesh Volume");
  r.Feed(0, L({MeshVal(m)}));
  r.Solve();
  if (flagged) *flagged = Flagged15g(r);
  if (warned) *warned = !r.node->warning.empty();
  if (centroid) { const Value c = r.Item(1); *centroid = c.point; }
  return r.Num(0);
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MESH-0008 Mesh Volume: the volume and the centroid of a closed mesh.
// Clauses: (1) a box x0..x1, y0..y1, z0..z1 has volume (x1-x0)(y1-y0)(z1-z0) and centroid at its middle: side 2 cube at the origin corner -> 8, (1,1,1); 2 x 3 x 5 at (10,-20,30) -> 30, (11,-18.5,32.5); the same with triangles instead of quads;
// the same box as n-gons; (2) a tetrahedron (0,0,0),(1,0,0),(0,1,0),(0,0,1) has volume 1/6 and centroid (1/4,1/4,1/4); (3) a non-convex L prism (three unit squares in an L, height 2) has volume 6 and centroid (5/6,5/6,1);
// (4) a slanted box spanned by (2,0,0),(1,2,0),(0.5,0.5,2) from (1,2,3) has volume |det| = 8 and centroid (1,2,3) + (a+b+c)/2 = (2.75,3.25,4); (5) faces pointing inward give the positive volume and the same centroid with a warning;
// (6) an open mesh (a face missing), a mesh with one face wound the wrong way, a face listed twice, a closed cube with one loose edge, a mesh with no faces and a mesh with zero volume (two triangles back to back) are flagged, no output; (7) a list of meshes gives lists in order;
// (8) the value is the volume, not the area: a 1 x 1 x 10 box has volume 10 (area 42); (9) tolerance 1e-9 (inputs here are exact in single precision); (10) .dflow save.
D8_EXTRA_TEST(Sq15FlowMeshVolumeAndCentroidOfClosedMeshes) {
  Chk(InPalette("Mesh Volume", "Mesh", "Analysis"), "Mesh Volume is in the palette under Mesh > Analysis");
  Chk(Palette("Mesh Volume") && PortSignature(Palette("Mesh Volume")->inputs) == "Mesh:Mesh:item" && PortSignature(Palette("Mesh Volume")->outputs) == "Volume:Number:item, Centroid:Point:item", "Mesh Volume: the ports, in order, with their kinds");
  Chk(Palette("Mesh Volume") && Palette("Mesh Volume")->description.size() > 100, "Mesh Volume carries a description in the palette");
  struct Row { const char* name; dino8::kernel::Mesh m; double vol, cx, cy, cz; };
  std::vector<Row> rows;
  rows.push_back({"cube side 2", Box(0, 0, 0, 2, 2, 2), 8, 1, 1, 1});
  rows.push_back({"box 2x3x5 away from the origin", Box(10, -20, 30, 12, -17, 35), 30, 11, -18.5, 32.5});
  rows.push_back({"box of triangles", Box(10, -20, 30, 12, -17, 35, false, true), 30, 11, -18.5, 32.5});
  rows.push_back({"long thin box", Box(0, 0, 0, 1, 1, 10), 10, 0.5, 0.5, 5});
  rows.push_back({"box far away", Box(100000, 200000, -300000, 100002, 200002, -299998), 8, 100001, 200001, -299999});
  {
    dino8::flow::bl::MB mb;
    const int a = mb.V(0, 0, 0), b = mb.V(1, 0, 0), c = mb.V(0, 1, 0), d = mb.V(0, 0, 1);
    mb.Tri(a, c, b); mb.Tri(a, b, d); mb.Tri(a, d, c); mb.Tri(b, c, d);   // outward normals: (0,0,-1), (0,-1,0), (-1,0,0), (1,1,1)
    rows.push_back({"tetrahedron", mb.Build(), 1.0 / 6, 0.25, 0.25, 0.25});
  }
  {
    // L prism: unit squares at (0,0), (1,0), (0,1), height 2.
    dino8::flow::bl::MB mb;
    const double gx[8] = {0, 1, 2, 0, 1, 2, 0, 1}, gy[8] = {0, 0, 0, 1, 1, 1, 2, 2};
    int lo[8], hi[8];
    for (int i = 0; i < 8; ++i) { lo[i] = mb.V(gx[i], gy[i], 0); hi[i] = mb.V(gx[i], gy[i], 2); }
    // grid vertices: 0 (0,0) 1 (1,0) 2 (2,0) 3 (0,1) 4 (1,1) 5 (2,1) 6 (0,2) 7 (1,2)
    const int sq[3][4] = {{0, 1, 4, 3}, {1, 2, 5, 4}, {3, 4, 7, 6}};
    for (const auto& q : sq) { mb.Quad(hi[q[0]], hi[q[1]], hi[q[2]], hi[q[3]]); mb.Quad(lo[q[0]], lo[q[3]], lo[q[2]], lo[q[1]]); }
    const int ring[8] = {0, 1, 2, 5, 4, 7, 6, 3};   // the outline, counter-clockwise seen from +z
    for (int i = 0; i < 8; ++i) { const int a = ring[i], b = ring[(i + 1) % 8]; mb.Quad(lo[a], lo[b], hi[b], hi[a]); }
    rows.push_back({"L prism", mb.Build(), 6, 5.0 / 6, 5.0 / 6, 1});
  }
  {
    // slanted box: origin (1,2,3), edges a = (2,0,0), b = (1,2,0), c = (0.5,0.5,2); det [a;b;c] = 2 * (2*2 - 0*0.5) = 8
    dino8::flow::bl::MB mb;
    const double o[3] = {1, 2, 3}, a[3] = {2, 0, 0}, b[3] = {1, 2, 0}, c[3] = {0.5, 0.5, 2};
    int id[2][2][2];
    for (int i = 0; i < 2; ++i) for (int j = 0; j < 2; ++j) for (int k = 0; k < 2; ++k)
      id[i][j][k] = mb.V(o[0] + i * a[0] + j * b[0] + k * c[0], o[1] + i * a[1] + j * b[1] + k * c[1], o[2] + i * a[2] + j * b[2] + k * c[2]);
    // a, b, c is right-handed (det > 0): the face at i = 0 faces -a side: order (j,k) = (0,0),(0,1),(1,1),(1,0) seen from outside
    mb.Quad(id[0][0][0], id[0][0][1], id[0][1][1], id[0][1][0]);
    mb.Quad(id[1][0][0], id[1][1][0], id[1][1][1], id[1][0][1]);
    mb.Quad(id[0][0][0], id[1][0][0], id[1][0][1], id[0][0][1]);
    mb.Quad(id[0][1][0], id[0][1][1], id[1][1][1], id[1][1][0]);
    mb.Quad(id[0][0][0], id[0][1][0], id[1][1][0], id[1][0][0]);
    mb.Quad(id[0][0][1], id[1][0][1], id[1][1][1], id[0][1][1]);
    rows.push_back({"slanted box", mb.Build(), 8, 2.75, 3.25, 4});
  }
  {
    // the cube of side 2 as six n-gons
    dino8::flow::bl::MB mb;
    const int v0 = mb.V(0, 0, 0), v1 = mb.V(2, 0, 0), v2 = mb.V(2, 2, 0), v3 = mb.V(0, 2, 0), v4 = mb.V(0, 0, 2), v5 = mb.V(2, 0, 2), v6 = mb.V(2, 2, 2), v7 = mb.V(0, 2, 2);
    mb.Ngon({v0, v3, v2, v1}); mb.Ngon({v4, v5, v6, v7}); mb.Ngon({v0, v1, v5, v4}); mb.Ngon({v3, v7, v6, v2}); mb.Ngon({v0, v4, v7, v3}); mb.Ngon({v1, v2, v6, v5});
    rows.push_back({"cube of n-gons", mb.Build(), 8, 1, 1, 1});
  }
  for (const Row& w : rows) {
    Rig r("Mesh Volume");
    if (!r.node) { Chk(false, "Mesh Volume can be added to a graph"); return; }
    r.Feed(0, L({MeshVal(w.m)}));
    BothWays(r, std::string("Mesh Volume ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.node->warning.empty(), what + ": no error or warning");
      Chk(Near(x.Num(0), w.vol, 1e-9), what + ": volume " + std::to_string(w.vol) + " (got " + std::to_string(x.Num(0)) + ")");
      const Value c = x.Item(1);
      Chk(c.kind == Kind::Point && Near(c.point.x, w.cx, 1e-9) && Near(c.point.y, w.cy, 1e-9) && Near(c.point.z, w.cz, 1e-9),
          what + ": centroid (" + std::to_string(w.cx) + ", " + std::to_string(w.cy) + ", " + std::to_string(w.cz) + ") (got " + std::to_string(c.point.x) + ", " + std::to_string(c.point.y) + ", " + std::to_string(c.point.z) + ")");
    });
  }
  // (5) inward faces
  {
    Point3d c;
    bool fl = false, wa = false;
    const double v = VolOf(Box(10, -20, 30, 12, -17, 35, true), &c, &fl, &wa);
    Chk(!fl && wa && Near(v, 30, 1e-9) && Near(c.x, 11, 1e-9) && Near(c.y, -18.5, 1e-9) && Near(c.z, 32.5, 1e-9), "faces pointing inward: volume 30 (positive), the same centroid, and a warning");
    const double vt = VolOf(Box(0, 0, 0, 2, 2, 2, true, true), &c, &fl, &wa);
    Chk(!fl && wa && Near(vt, 8, 1e-9) && Near(c.x, 1, 1e-9), "an inward cube of triangles: volume 8 with a warning");
  }
  // (6) meshes that are not closed solids
  {
    bool fl = false;
    VolOf(Box(0, 0, 0, 2, 2, 2, false, false, 1), nullptr, &fl);
    Chk(fl, "a cube with its top face missing is flagged, no volume");
    VolOf(Box(0, 0, 0, 2, 2, 2, false, true, 0), nullptr, &fl);
    Chk(fl, "a cube of triangles with a missing bottom is flagged");
    {
      dino8::flow::bl::MB mb;   // a cube with the top face wound the wrong way
      const int v0 = mb.V(0, 0, 0), v1 = mb.V(2, 0, 0), v2 = mb.V(2, 2, 0), v3 = mb.V(0, 2, 0), v4 = mb.V(0, 0, 2), v5 = mb.V(2, 0, 2), v6 = mb.V(2, 2, 2), v7 = mb.V(0, 2, 2);
      mb.Quad(v0, v3, v2, v1); mb.Quad(v4, v7, v6, v5); mb.Quad(v0, v1, v5, v4); mb.Quad(v3, v7, v6, v2); mb.Quad(v0, v4, v7, v3); mb.Quad(v1, v2, v6, v5);
      VolOf(mb.Build(), nullptr, &fl);
      Chk(fl, "a cube with one face wound against the others is flagged");
    }
    {
      dino8::flow::bl::MB mb;   // a cube with one face listed twice
      const int v0 = mb.V(0, 0, 0), v1 = mb.V(2, 0, 0), v2 = mb.V(2, 2, 0), v3 = mb.V(0, 2, 0), v4 = mb.V(0, 0, 2), v5 = mb.V(2, 0, 2), v6 = mb.V(2, 2, 2), v7 = mb.V(0, 2, 2);
      mb.Quad(v0, v3, v2, v1); mb.Quad(v4, v5, v6, v7); mb.Quad(v0, v1, v5, v4); mb.Quad(v3, v7, v6, v2); mb.Quad(v0, v4, v7, v3); mb.Quad(v1, v2, v6, v5); mb.Quad(v1, v2, v6, v5);
      VolOf(mb.Build(), nullptr, &fl);
      Chk(fl, "a cube with a face listed twice is flagged");
    }
    {
      dino8::flow::bl::MB mb;   // two triangles back to back: closed, zero volume
      const int a = mb.V(0, 0, 0), b = mb.V(1, 0, 0), c = mb.V(0, 1, 0);
      mb.Tri(a, b, c); mb.Tri(a, c, b);
      VolOf(mb.Build(), nullptr, &fl);
      Chk(fl, "two triangles back to back enclose nothing: flagged");
    }
    {
      dino8::flow::bl::MB mb;   // a closed cube plus one loose edge (a wire between two corners)
      const int v0 = mb.V(0, 0, 0), v1 = mb.V(2, 0, 0), v2 = mb.V(2, 2, 0), v3 = mb.V(0, 2, 0), v4 = mb.V(0, 0, 2), v5 = mb.V(2, 0, 2), v6 = mb.V(2, 2, 2), v7 = mb.V(0, 2, 2);
      mb.Quad(v0, v3, v2, v1); mb.Quad(v4, v5, v6, v7); mb.Quad(v0, v1, v5, v4); mb.Quad(v3, v7, v6, v2); mb.Quad(v0, v4, v7, v3); mb.Quad(v1, v2, v6, v5);
      mb.Wire(v0, v6);
      VolOf(mb.Build(), nullptr, &fl);
      Chk(fl, "a closed cube with a loose edge is not a solid: flagged");
    }
    {
      dino8::flow::bl::MB mb;   // vertices only
      mb.V(0, 0, 0); mb.V(1, 0, 0);
      VolOf(mb.Build(), nullptr, &fl);
      Chk(fl, "a mesh with no faces is flagged");
    }
    Rig t("Mesh Volume");
    t.Set(0, T("not a mesh"));
    t.Solve();
    Chk(Flagged15g(t), "a value that is not a mesh is flagged");
  }
  // (7) a list
  {
    Rig r("Mesh Volume");
    r.FeedList(0, {MeshVal(Box(0, 0, 0, 1, 1, 1)), MeshVal(Box(0, 0, 0, 2, 2, 2)), MeshVal(Box(5, 5, 5, 8, 6, 6))});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {1, 8, 3}, 1e-9), "a list of three boxes gives volumes 1, 8, 3 in order");
    const std::vector<Value> cs = r.Items(1);
    Chk(cs.size() == 3 && Near(cs[2].point.x, 6.5, 1e-9) && Near(cs[2].point.y, 5.5, 1e-9) && Near(cs[2].point.z, 5.5, 1e-9), "and centroids in order (the third at 6.5, 5.5, 5.5)");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0007 Divide Domain2 (Divide Domain squared): a 2D domain divided into U Count x V Count equal cells, one branch per V row.
// Clauses: (1) the unit domain divided 3 x 2 gives 6 cells in the branches {0} and {1} of 3 cells each; row 0 has V from 0 to 1/2, row 1 from 1/2 to 1; inside a row U runs 0..1/3, 1/3..2/3, 2/3..1;
// (2) the four outputs are the lower U, upper U, lower V and upper V of every cell, in the same tree shape; (3) the domain U 2..8 x V -1..1 divided 3 x 4 gives cell widths 2 and heights 0.5, e.g. cell (column 1, row 2) is U 4..6, V 0..0.5;
// (4) the cells tile the domain: the last upper bound is exactly the domain maximum (0..0.3 into 7 gives exactly 0.3) and the widths add up to the domain width within 1e-12; (5) a reversed domain (8..2) is divided the same way running backwards: cells 8..6, 6..4, 4..2;
// (6) one cell by one cell is the whole domain; (7) counts of 0, -1 and 1001, and a NaN or infinite bound, are flagged with no output; (8) the defaults are 0..1 x 0..1 divided 10 x 10: 10 branches of 10 cells, and a count that is not a number counts as 10; (9) a zero-width domain gives zero-width cells; (10) .dflow save; tolerance 1e-12.
D8_EXTRA_TEST(Sq15FlowDivideDomain2GivesRowsOfEqualCells) {
  Chk(InPalette("Divide Domain2", "Maths", "Domain"), "Divide Domain2 is in the palette under Maths > Domain");
  Chk(Palette("Divide Domain2") && PortSignature(Palette("Divide Domain2")->inputs) == "U Min:Number:item, U Max:Number:item, V Min:Number:item, V Max:Number:item, U Count:Integer:item, V Count:Integer:item" && PortSignature(Palette("Divide Domain2")->outputs) == "Cell U Min:Number:item, Cell U Max:Number:item, Cell V Min:Number:item, Cell V Max:Number:item", "Divide Domain2: the ports, in order, with their kinds");
  Chk(Palette("Divide Domain2") && Palette("Divide Domain2")->description.size() > 100, "Divide Domain2 carries a description in the palette");
  struct Dom { const char* name; double u0, u1, v0, v1; int nu, nv; };
  const Dom doms[] = {
      {"unit 3x2", 0, 1, 0, 1, 3, 2},
      {"2..8 x -1..1, 3x4", 2, 8, -1, 1, 3, 4},
      {"reversed U", 8, 2, 0, 1, 3, 1},
      {"reversed V", 0, 1, 5, -5, 2, 5},
      {"single cell", -3, 7, 10, 20, 1, 1},
      {"0..0.3 into 7", 0, 0.3, 0, 0.7, 7, 3},
      {"zero width", 5, 5, 2, 2, 3, 2},
      {"one column many rows", 0, 4, 0, 9, 1, 9},
      {"ends not exact by addition", 0.3, 0.9, 0.7, 0.1, 3, 3},
  };
  for (const Dom& d : doms) {
    Rig r("Divide Domain2");
    if (!r.node) { Chk(false, "Divide Domain2 can be added to a graph"); return; }
    r.Set(0, N(d.u0)); r.Set(1, N(d.u1)); r.Set(2, N(d.v0)); r.Set(3, N(d.v1)); r.Set(4, I(d.nu)); r.Set(5, I(d.nv));
    BothWays(r, std::string("Divide Domain2 ") + d.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty(), what + ": no error");
      for (int port = 0; port < 4; ++port) {
        const Tree& t = x.Out(port);
        bool shape = t.branches.size() == static_cast<size_t>(d.nv);
        for (size_t j = 0; shape && j < t.branches.size(); ++j) shape = t.branches[j].path == std::vector<int>({static_cast<int>(j)}) && t.branches[j].items.size() == static_cast<size_t>(d.nu);
        Chk(shape, what + ": output " + std::to_string(port) + " has " + std::to_string(d.nv) + " branches {0}..{" + std::to_string(d.nv - 1) + "} of " + std::to_string(d.nu) + " cells");
        if (!shape) return;
        for (int j = 0; j < d.nv; ++j)
          for (int i = 0; i < d.nu; ++i) {
            // the cell's bounds from the edge positions of the equal division, worked from the cell's index (not from the node)
            const double ulo = d.u0 + (d.u1 - d.u0) * i / d.nu, uhi = (i + 1 == d.nu) ? d.u1 : d.u0 + (d.u1 - d.u0) * (i + 1) / d.nu;
            const double vlo = d.v0 + (d.v1 - d.v0) * j / d.nv, vhi = (j + 1 == d.nv) ? d.v1 : d.v0 + (d.v1 - d.v0) * (j + 1) / d.nv;
            const double want[4] = {ulo, uhi, vlo, vhi};
            const Value& v = t.branches[static_cast<size_t>(j)].items[static_cast<size_t>(i)];
            Chk(v.kind == Kind::Number && Near(v.num, want[port], 1e-12), what + ": output " + std::to_string(port) + " of cell (" + std::to_string(i) + "," + std::to_string(j) + ") is " + std::to_string(want[port]) + " (got " + std::to_string(v.num) + ")");
          }
      }
      // the cells tile the domain: widths add up, the last bound is the maximum
      double wsum = 0;
      const std::vector<Value>& lo = x.Out(0).branches[0].items;
      const std::vector<Value>& hi = x.Out(1).branches[0].items;
      for (size_t i = 0; i < lo.size(); ++i) wsum += hi[i].num - lo[i].num;
      Chk(Near(wsum, d.u1 - d.u0, 1e-12) && hi.back().num == d.u1 && lo.front().num == d.u0, what + ": the cells of a row add up to the domain width and end exactly at its bounds");
    });
  }
  // (1) written out by hand for the unit 3 x 2 case
  {
    Rig r("Divide Domain2");
    r.Set(0, N(0)); r.Set(1, N(1)); r.Set(2, N(0)); r.Set(3, N(1)); r.Set(4, I(3)); r.Set(5, I(2));
    r.Solve();
    const Tree& u0 = r.Out(0);
    const Tree& v1 = r.Out(3);
    Chk(r.Out(0).ItemCount() == 6 && Near(u0.branches[0].items[1].num, 1.0 / 3, 1e-12) && Near(u0.branches[1].items[2].num, 2.0 / 3, 1e-12), "3 x 2 cells: six cells, the second of row 0 starts at U = 1/3, the third of row 1 at 2/3");
    Chk(Near(v1.branches[0].items[0].num, 0.5, 1e-12) && Near(v1.branches[1].items[0].num, 1.0, 1e-12), "3 x 2 cells: the cells of row 0 end at V = 1/2, those of row 1 at V = 1");
  }
  // the default domain and counts
  {
    Rig r("Divide Domain2");
    r.Solve();
    Chk(r.Out(0).branches.size() == 10 && r.Out(0).ItemCount() == 100 && Near(r.Out(1).branches[9].items[9].num, 1, 1e-12) && Near(r.Out(0).branches[0].items[1].num, 0.1, 1e-12), "nothing typed: the unit domain in 10 x 10 cells");
  }
  // refusals
  {
    const int bad[][2] = {{0, 3}, {3, 0}, {-1, 2}, {2, -4}, {1001, 1}, {1, 1001}};
    for (const auto& b : bad) {
      Rig r("Divide Domain2");
      r.Set(4, I(b[0])); r.Set(5, I(b[1]));
      r.Solve();
      Chk(Flagged15g(r), "counts " + std::to_string(b[0]) + " x " + std::to_string(b[1]) + " are flagged, no cells");
    }
    Rig tx("Divide Domain2");   // a count that is not a number counts as the default 10
    tx.Set(4, T("x")); tx.Set(5, T("y"));
    tx.Solve();
    Chk(tx.node->error.empty() && tx.Out(0).branches.size() == 10 && tx.Out(0).ItemCount() == 100, "counts that are not numbers count as 10: 10 branches of 10 cells");
    Rig ok("Divide Domain2");
    ok.Set(4, I(1000)); ok.Set(5, I(1));
    ok.Solve();
    Chk(ok.node->error.empty() && ok.Out(0).ItemCount() == 1000, "a count of 1000 is the largest allowed");
    const double badv[] = {std::nan(""), HUGE_VAL, -HUGE_VAL};
    for (int port = 0; port < 4; ++port)
      for (double v : badv) {
        Rig r("Divide Domain2");
        r.Set(port, N(v));
        r.Solve();
        Chk(Flagged15g(r), "a non-finite bound on input " + std::to_string(port) + " is flagged");
      }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0021 Length Domain: the length of the part of a curve between two of its parameters.
// Clauses: (1) with Start and End left empty the whole curve counts; (2) a straight line of length 5 from parameter 0 to 1: [0.25,0.75] -> 2.5, whole -> 5; a line whose domain is 10..20: [12,15] -> 5 x 3/10 = 1.5 (parameters are the curve's own, not fractions);
// (3) a three-segment polyline with lengths 3, 4, 12 on knots 0,1,2,3: [0.5,2.25] -> 1.5 + 4 + 3 = 8.5, [1,2] -> 4, [0,3] -> 19; (4) the parabola y = x^2 as a Bezier (0,0),(0.5,0),(1,1), x = t: from a to b the length is F(b) - F(a) with F(t) = t sqrt(1+4t^2)/2 + asinh(2t)/4, and the steep parabolas y = k x^2 (k = 20, 50, 200) with F_k(t) = t sqrt(1+4k^2t^2)/2 + asinh(2kt)/(4k);
// (5) the rational quarter circle of radius 2 (symmetric, so parameter 1/2 is 45 degrees): [0,0.5] -> pi/4 x 2, [0.5,1] -> pi/2, whole -> pi; (6) only Start given: the part to the end of the curve; only End given: from the start;
// (7) a reversed domain gives the same length; (8) parameters outside the curve's domain are moved to its ends: [-5,0.5] equals [0,0.5], [0.5,9] equals [0.5,1], [2,3] on a 0..1 curve is empty (0); (9) a domain of zero width has length 0;
// (10) lengths add: L(a,b) + L(b,c) = L(a,c) on the parabola within 1e-9; (11) no curve, NaN parameter: flagged; (12) tolerance 1e-9 absolute; (13) .dflow save.
D8_EXTRA_TEST(Sq15FlowLengthDomainMeasuresTheSubCurve) {
  using dino8::kernel::NurbsCurve;
  Chk(InPalette("Length Domain", "Curve", "Analysis"), "Length Domain is in the palette under Curve > Analysis");
  Chk(Palette("Length Domain") && PortSignature(Palette("Length Domain")->inputs) == "Curve:Curve:item, Domain Start:Number:item, Domain End:Number:item" && PortSignature(Palette("Length Domain")->outputs) == "Length:Number:item", "Length Domain: the ports, in order, with their kinds");
  Chk(Palette("Length Domain") && Palette("Length Domain")->description.size() > 100, "Length Domain carries a description in the palette");
  auto line = [](double lo, double hi) {
    ON_NurbsCurve nc(3, false, 2, 2);
    nc.SetCV(0, ON_3dPoint(0, 0, 0));
    nc.SetCV(1, ON_3dPoint(3, 4, 0));   // length 5
    nc.SetKnot(0, lo);
    nc.SetKnot(1, hi);
    NurbsCurve c;
    c.raw() = nc;
    return Value::Curve(c);
  };
  auto poly = []() {
    ON_NurbsCurve nc(3, false, 2, 4);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(3, 0, 0)); nc.SetCV(2, ON_3dPoint(3, 4, 0)); nc.SetCV(3, ON_3dPoint(3, 4, 12));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 1.0); nc.SetKnot(2, 2.0); nc.SetKnot(3, 3.0);
    NurbsCurve c;
    c.raw() = nc;
    return Value::Curve(c);
  };
  auto parabola = []() {
    ON_NurbsCurve nc(3, false, 3, 3);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(0.5, 0, 0)); nc.SetCV(2, ON_3dPoint(1, 1, 0));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 0.0); nc.SetKnot(2, 1.0); nc.SetKnot(3, 1.0);
    NurbsCurve c;
    c.raw() = nc;
    return Value::Curve(c);
  };
  auto quarter = []() {
    // radius 2, from (2,0) to (0,2): CVs (2,0), (2,2) with weight sqrt(2)/2, (0,2)
    ON_NurbsCurve nc(3, true, 3, 3);
    const double w = std::sqrt(2.0) / 2;
    nc.SetCV(0, ON_4dPoint(2, 0, 0, 1)); nc.SetCV(1, ON_4dPoint(2 * w, 2 * w, 0, w)); nc.SetCV(2, ON_4dPoint(0, 2, 0, 1));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 0.0); nc.SetKnot(2, 1.0); nc.SetKnot(3, 1.0);
    NurbsCurve c;
    c.raw() = nc;
    return Value::Curve(c);
  };
  auto F = [](double t) { return t * std::sqrt(1 + 4 * t * t) / 2 + std::asinh(2 * t) / 4; };
  // the steep parabola y = k x^2 (Bezier (0,0), (0.5,0), (1,k)), length from 0 to t: t sqrt(1 + 4 k^2 t^2) / 2 + asinh(2 k t) / (4 k)
  auto steep = [](double k) {
    ON_NurbsCurve nc(3, false, 3, 3);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(0.5, 0, 0)); nc.SetCV(2, ON_3dPoint(1, k, 0));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 0.0); nc.SetKnot(2, 1.0); nc.SetKnot(3, 1.0);
    NurbsCurve c; c.raw() = nc; return Value::Curve(c);
  };
  auto Fk = [](double k, double t) { return t * std::sqrt(1 + 4 * k * k * t * t) / 2 + std::asinh(2 * k * t) / (4 * k); };
  const double nan_ = std::nan("");
  struct Row { const char* name; Value curve; double a, b; double want; };   // a or b NaN = left empty
  const std::vector<Row> rows = {
      {"line whole", line(0, 1), nan_, nan_, 5},
      {"line quarter..three quarters", line(0, 1), 0.25, 0.75, 2.5},
      {"line on 10..20", line(10, 20), 12, 15, 1.5},
      {"line on 10..20 whole", line(10, 20), nan_, nan_, 5},
      {"polyline whole", poly(), nan_, nan_, 19},
      {"polyline 0.5..2.25", poly(), 0.5, 2.25, 8.5},
      {"polyline exactly the middle segment", poly(), 1, 2, 4},
      {"polyline inside one segment", poly(), 2.25, 2.75, 6},
      {"parabola whole", parabola(), nan_, nan_, F(1) - F(0)},
      {"parabola 0.3..0.9", parabola(), 0.3, 0.9, F(0.9) - F(0.3)},
      {"parabola reversed 0.9..0.3", parabola(), 0.9, 0.3, F(0.9) - F(0.3)},
      {"parabola start only", parabola(), 0.4, nan_, F(1) - F(0.4)},
      {"parabola end only", parabola(), nan_, 0.6, F(0.6) - F(0)},
      {"steep parabola k=20 whole", steep(20), nan_, nan_, Fk(20, 1)},
      {"steep parabola k=20, 0.1..0.8", steep(20), 0.1, 0.8, Fk(20, 0.8) - Fk(20, 0.1)},
      {"steep parabola k=50, 0.25..0.95", steep(50), 0.25, 0.95, Fk(50, 0.95) - Fk(50, 0.25)},
      {"steep parabola k=200, 0.02..0.5", steep(200), 0.02, 0.5, Fk(200, 0.5) - Fk(200, 0.02)},
      {"quarter circle first half", quarter(), 0, 0.5, kPi15 / 4 * 2},
      {"quarter circle second half", quarter(), 0.5, 1, kPi15 / 4 * 2},
      {"quarter circle whole", quarter(), nan_, nan_, kPi15},
      {"outside low", quarter(), -5, 0.5, kPi15 / 4 * 2},
      {"outside high", quarter(), 0.5, 9, kPi15 / 4 * 2},
      {"both outside high", line(0, 1), 2, 3, 0},
      {"zero width", parabola(), 0.5, 0.5, 0},
      {"zero width at the end", line(0, 1), 1, 1, 0},
  };
  for (const Row& w : rows) {
    Rig r("Length Domain");
    if (!r.node) { Chk(false, "Length Domain can be added to a graph"); return; }
    r.Feed(0, L({w.curve}));
    if (!std::isnan(w.a)) r.Set(1, N(w.a));
    if (!std::isnan(w.b)) r.Set(2, N(w.b));
    BothWays(r, std::string("Length Domain ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty(), what + ": no error (" + x.node->error + ")");
      Chk(Near(x.Num(0), w.want, 1e-9), what + ": length " + std::to_string(w.want) + " (got " + std::to_string(x.Num(0)) + ")");
    });
  }
  // (10) lengths add
  {
    auto len = [&](double a, double b) { Rig r("Length Domain"); r.Feed(0, L({parabola()})); r.Set(1, N(a)); r.Set(2, N(b)); r.Solve(); return r.Num(0); };
    Chk(Near(len(0.1, 0.45) + len(0.45, 0.8), len(0.1, 0.8), 1e-9), "L(0.1,0.45) + L(0.45,0.8) = L(0.1,0.8) on the parabola");
    Chk(len(0.2, 0.6) > 0.4 && len(0.2, 0.6) < len(0.2, 0.7), "a longer domain is longer");
  }
  // (11) refusals
  {
    Rig none("Length Domain");
    none.Solve();
    Chk(Flagged15g(none), "no curve: flagged, no length");
    Rig t("Length Domain");
    t.Set(0, T("not a curve"));
    t.Solve();
    Chk(Flagged15g(t), "a value that is not a curve is flagged");
    Rig nn("Length Domain");
    nn.Feed(0, L({line(0, 1)})); nn.Set(1, N(nan_));
    nn.Solve();
    Chk(Flagged15g(nn), "a NaN parameter is flagged");
  }
  // a list of curves
  {
    Rig r("Length Domain");
    r.FeedList(0, {line(0, 1), poly(), quarter()});
    r.Solve();
    Chk(r.Items(0).size() == 3 && Near(r.Num(0, 0), 5, 1e-9) && Near(r.Num(0, 1), 19, 1e-9) && Near(r.Num(0, 2), kPi15, 1e-9), "a list of three curves gives their lengths 5, 19, pi in order");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
