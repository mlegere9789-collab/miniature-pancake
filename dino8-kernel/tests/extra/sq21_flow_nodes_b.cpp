// Squad "flow", wave 21, file B: Vector 2Pt, List Length, Colour Swatch, Unit Vector on lists and trees, Volume and the two moment components (Area Moments, Volume Moments).
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a closed form,
// a textbook formula or a hand-worked example written next to it; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;

bool Flagged(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
bool Vec3(const Value& v, double x, double y, double z, double tol) { return v.kind == Kind::Vector && Near(v.point.x, x, tol) && Near(v.point.y, y, tol) && Near(v.point.z, z, tol); }

// A closed box mesh from (x0,y0,z0) to (x1,y1,z1); outward = faces counter-clockwise seen from outside, inward = the opposite winding.
dino8::kernel::Mesh BoxMesh(double x0, double y0, double z0, double x1, double y1, double z1, bool outward = true) {
  bl::MB mb;
  for (int k = 0; k < 8; ++k) mb.V((k & 1) ? x1 : x0, (k & 2) ? y1 : y0, (k & 4) ? z1 : z0);
  if (outward) { mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5); }
  else { mb.Quad(0, 1, 3, 2); mb.Quad(4, 6, 7, 5); mb.Quad(0, 4, 5, 1); mb.Quad(2, 3, 7, 6); mb.Quad(0, 2, 6, 4); mb.Quad(1, 5, 7, 3); }
  return mb.Build();
}
// A tetrahedron from four vertices, wound so its signed volume is positive (outward) or, with flip, negative.
dino8::kernel::Mesh TetraMesh(const std::array<std::array<double, 3>, 4>& p, bool flip = false) {
  auto triple = [&](int a, int b, int c) {
    const double ux = p[b][0] - p[a][0], uy = p[b][1] - p[a][1], uz = p[b][2] - p[a][2], vx = p[c][0] - p[a][0], vy = p[c][1] - p[a][1], vz = p[c][2] - p[a][2];
    return std::array<double, 3>{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
  };
  // the sign of (b-a) x (c-a) . (d-a) tells which way round (a, b, c) must be wound so d is behind it
  const auto n = triple(0, 1, 2);
  const double s = n[0] * (p[3][0] - p[0][0]) + n[1] * (p[3][1] - p[0][1]) + n[2] * (p[3][2] - p[0][2]);
  bl::MB mb;
  for (int i = 0; i < 4; ++i) mb.V(p[i][0], p[i][1], p[i][2]);
  const bool pos = (s < 0) != flip;  // (a,b,c) with d on the negative side of its normal is counter-clockwise from outside
  if (pos) { mb.Tri(0, 1, 2); mb.Tri(0, 3, 1); mb.Tri(1, 3, 2); mb.Tri(0, 2, 3); }
  else { mb.Tri(0, 2, 1); mb.Tri(0, 1, 3); mb.Tri(1, 2, 3); mb.Tri(0, 3, 2); }
  return mb.Build();
}
// The L-shaped prism: three unit squares (0..2 x 0..1 split in two, and 0..1 x 1..2) extruded by h in z from z0, closed with shared vertices.
dino8::kernel::Mesh LPrism(double h, double z0) {
  bl::MB mb;
  const double xy[8][2] = {{0, 0}, {1, 0}, {2, 0}, {2, 1}, {1, 1}, {1, 2}, {0, 2}, {0, 1}};
  for (int i = 0; i < 8; ++i) mb.V(xy[i][0], xy[i][1], z0);
  for (int i = 0; i < 8; ++i) mb.V(xy[i][0], xy[i][1], z0 + h);
  // squares (counter-clockwise seen from +z): Q1 = 0,1,4,7  Q2 = 1,2,3,4  Q3 = 7,4,5,6
  const int q[3][4] = {{0, 1, 4, 7}, {1, 2, 3, 4}, {7, 4, 5, 6}};
  for (const auto& s : q) { mb.Quad(s[3], s[2], s[1], s[0]); mb.Quad(s[0] + 8, s[1] + 8, s[2] + 8, s[3] + 8); }
  const int ring[8] = {0, 1, 2, 3, 4, 5, 6, 7};
  const int lo[8] = {0, 1, 2, 3, 4, 5, 6, 7};
  (void)lo;
  // boundary edges in order: 0-1, 1-2, 2-3, 3-4(inner corner at 4), 4-5, 5-6, 6-7, 7-0
  for (int i = 0; i < 8; ++i) {
    const int a = ring[i], b = ring[(i + 1) % 8];
    mb.Quad(a, b, b + 8, a + 8);
  }
  return mb.Build();
}
// The shape of the octahedral second moments of a tetrahedron: integral of x_i x_j over the simplex = V / 20 (S_i S_j + sum_a v_ai v_aj), S_i = sum_a v_ai.
struct Moments { double vol, c[3], ixx, iyy, izz, ixy, iyz, ixz; };
Moments TetraReference(const std::array<std::array<double, 3>, 4>& p) {
  Moments m{};
  const double ux = p[1][0] - p[0][0], uy = p[1][1] - p[0][1], uz = p[1][2] - p[0][2], vx = p[2][0] - p[0][0], vy = p[2][1] - p[0][1], vz = p[2][2] - p[0][2], wx = p[3][0] - p[0][0], wy = p[3][1] - p[0][1], wz = p[3][2] - p[0][2];
  m.vol = std::fabs(ux * (vy * wz - vz * wy) - uy * (vx * wz - vz * wx) + uz * (vx * wy - vy * wx)) / 6.0;
  double S[3] = {0, 0, 0};
  for (int i = 0; i < 3; ++i) { for (int a = 0; a < 4; ++a) S[i] += p[a][i]; m.c[i] = S[i] / 4.0; }
  auto second = [&](int i, int j) {
    double sum = 0;
    for (int a = 0; a < 4; ++a) sum += p[a][i] * p[a][j];
    return m.vol / 20.0 * (S[i] * S[j] + sum) - m.vol * m.c[i] * m.c[j];  // about the centroid
  };
  const double xx = second(0, 0), yy = second(1, 1), zz = second(2, 2);
  m.ixx = yy + zz; m.iyy = xx + zz; m.izz = xx + yy;
  m.ixy = second(0, 1); m.iyz = second(1, 2); m.ixz = second(0, 2);
  return m;
}
// Eigenvalues of the symmetric 3x3 inertia tensor [[ixx,-ixy,-ixz],[-ixy,iyy,-iyz],[-ixz,-iyz,izz]] by the trigonometric solution of its characteristic cubic, ascending.
std::array<double, 3> Eigen3(double ixx, double iyy, double izz, double ixy, double iyz, double ixz) {
  const double a = ixx, b = iyy, c = izz, d = -ixy, e = -iyz, f = -ixz;  // matrix [[a,d,f],[d,b,e],[f,e,c]]
  const double p1 = d * d + f * f + e * e;
  const double q = (a + b + c) / 3.0;
  const double p2 = (a - q) * (a - q) + (b - q) * (b - q) + (c - q) * (c - q) + 2 * p1;
  const double p = std::sqrt(p2 / 6.0);
  if (p < 1e-300) return {q, q, q};
  const double B[3][3] = {{(a - q) / p, d / p, f / p}, {d / p, (b - q) / p, e / p}, {f / p, e / p, (c - q) / p}};
  const double det = B[0][0] * (B[1][1] * B[2][2] - B[1][2] * B[2][1]) - B[0][1] * (B[1][0] * B[2][2] - B[1][2] * B[2][0]) + B[0][2] * (B[1][0] * B[2][1] - B[1][1] * B[2][0]);
  const double r = std::max(-1.0, std::min(1.0, det / 2.0));
  const double phi = std::acos(r) / 3.0;
  const double e1 = q + 2 * p * std::cos(phi), e3 = q + 2 * p * std::cos(phi + 2.0 * 3.14159265358979323846 / 3.0);
  const double e2 = 3 * q - e1 - e3;
  return {e3, e2, e1};
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0002 Vector 2Pt (Vector > Vector): the vector between two points, optionally unitized.
// Clauses: (1) ports: Base, Tip (points), Unitize (boolean) in; Vector, Length out; (2) Vector = Tip - Base and Length = |Tip - Base|: (1,2,3) to (4,6,9) -> (3,4,6), sqrt 61; (0,0,0) to (3,4,0) -> (3,4,0), 5; (5,5,5) to (2,1,-1) -> (-3,-4,-6);
// the order matters: swapping the points negates the vector and keeps the length; (3) Unitize true gives the vector divided by its length (3,4,12)/13 for (1,1,1) to (4,5,13) while Length stays the length before unitizing (13); Unitize false leaves it; a vector of length 1e-6 is unitized too;
// (4) a zero vector (Base = Tip) stays zero with Length 0 whatever Unitize says, and so does a vector of length 1e-12 exactly (no longer than 1e-12 counts as zero) whereas one of 2e-12 is unitized; (5) the defaults are Base (0,0,0), Tip (0,0,1), Unitize false;
// (6) lists pair item by item and a list of bases against one tip works; (7) the same after .dflow save and load; within 1e-12.
D8_EXTRA_TEST(Sq21FlowVector2PtIsTipMinusBaseOptionallyUnitized) {
  Chk(InPalette("Vector 2Pt", "Vector", "Vector"), "Vector 2Pt is in the palette under Vector > Vector");
  Chk(Palette("Vector 2Pt") && PortSignature(Palette("Vector 2Pt")->inputs) == "Base:Point:item, Tip:Point:item, Unitize:Boolean:item" && PortSignature(Palette("Vector 2Pt")->outputs) == "Vector:Vector:item, Length:Number:item", "Vector 2Pt: the ports, in order, with their kinds");
  struct Row { const char* name; double a[3], b[3]; bool unit; double v[3]; double len; };
  const Row rows[] = {
      {"plain", {1, 2, 3}, {4, 6, 9}, false, {3, 4, 6}, std::sqrt(61.0)},
      {"3-4-5", {0, 0, 0}, {3, 4, 0}, false, {3, 4, 0}, 5},
      {"negative", {5, 5, 5}, {2, 1, -1}, false, {-3, -4, -6}, std::sqrt(61.0)},
      {"swapped", {4, 6, 9}, {1, 2, 3}, false, {-3, -4, -6}, std::sqrt(61.0)},
      {"unitized", {1, 1, 1}, {4, 5, 13}, true, {3.0 / 13, 4.0 / 13, 12.0 / 13}, 13},
      {"unitized negative", {4, 5, 13}, {1, 1, 1}, true, {-3.0 / 13, -4.0 / 13, -12.0 / 13}, 13},
      {"unit flag off", {1, 1, 1}, {4, 5, 13}, false, {3, 4, 12}, 13},
      {"tiny", {0, 0, 0}, {6e-7, 8e-7, 0}, true, {0.6, 0.8, 0}, 1e-6},
      {"zero", {2, 2, 2}, {2, 2, 2}, false, {0, 0, 0}, 0},
      {"zero unitized", {2, 2, 2}, {2, 2, 2}, true, {0, 0, 0}, 0},
      {"length 1e-12 unitized", {0, 0, 0}, {0, 0, 1e-12}, true, {0, 0, 1e-12}, 1e-12},
      {"length 2e-12 unitized", {0, 0, 0}, {0, 0, 2e-12}, true, {0, 0, 1}, 2e-12},
  };
  for (const Row& w : rows) {
    Rig r("Vector 2Pt");
    if (!r.node) { Chk(false, "Vector 2Pt can be added to a graph"); return; }
    r.Set(0, P(w.a[0], w.a[1], w.a[2])); r.Set(1, P(w.b[0], w.b[1], w.b[2])); r.Set(2, B(w.unit));
    BothWays(r, std::string("Vector 2Pt ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && Vec3(x.Item(0), w.v[0], w.v[1], w.v[2], 1e-12), what + ": the vector");
      Chk(Near(x.Num(1), w.len, 1e-12) && x.Item(1).kind == Kind::Number, what + ": the length before unitizing (" + Join({x.Num(1), w.len}) + ")");
    });
  }
  {
    Rig d("Vector 2Pt");
    d.Solve();
    Chk(d.node->error.empty() && Vec3(d.Item(0), 0, 0, 1, 1e-12) && Near(d.Num(1), 1, 1e-12), "the defaults: (0,0,0) to (0,0,1), not unitized: vector (0,0,1), length 1");
    Rig e("Vector 2Pt");
    e.Set(1, P(0, 0, 3));
    e.Solve();
    Chk(Vec3(e.Item(0), 0, 0, 3, 1e-12) && Near(e.Num(1), 3, 1e-12), "Unitize is off by default: (0,0,0) to (0,0,3) stays (0,0,3)");
  }
  {
    Rig r("Vector 2Pt");
    r.FeedList(0, {P(0, 0, 0), P(1, 1, 1), P(2, 0, 0)});
    r.Set(1, P(0, 3, 4)); r.Set(2, B(true));
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    const std::vector<double> len = r.Numbers(1);
    Chk(v.size() == 3 && Vec3(v[0], 0, 0.6, 0.8, 1e-12) && Vec3(v[1], -1 / std::sqrt(14.0), 2 / std::sqrt(14.0), 3 / std::sqrt(14.0), 1e-12) && Vec3(v[2], -2 / std::sqrt(29.0), 3 / std::sqrt(29.0), 4 / std::sqrt(29.0), 1e-12), "a list of bases against one tip gives three unit vectors in order");
    Chk(len.size() == 3 && Near(len[0], 5, 1e-12) && Near(len[1], std::sqrt(14.0), 1e-12) && Near(len[2], std::sqrt(29.0), 1e-12), "and three lengths in order");
  }
  {
    Rig r("Vector 2Pt");
    r.FeedList(0, {P(0, 0, 0), P(1, 0, 0)});
    r.FeedList(1, {P(0, 0, 2), P(1, 5, 0)});
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    Chk(v.size() == 2 && Vec3(v[0], 0, 0, 2, 1e-12) && Vec3(v[1], 0, 5, 0, 1e-12), "two bases and two tips pair item by item");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0001 List Length (Sets > List): the number of items in a list.
// Clauses: (1) ports: List (any, taken as a whole tree) in; Length (whole number) out; palette Sets > List; (2) a list of 10 numbers gives 10, of 1 item gives 1, of 3 equal items [7, 7, 7] gives 3 (duplicates count), of mixed kinds [number, point, text, boolean] gives 4, of 1000 items gives 1000;
// (3) an empty list gives 0; (4) on a tree each branch gets its own length at its own path: {0} with 3 items, {1;2} with 5 and {4} with 1 give {0}: 3, {1;2}: 5, {4}: 1 in that order; nothing wired gives the single length 0; (5) the length is a whole number kind (Integer), exact;
// (6) the same after .dflow save and load.
D8_EXTRA_TEST(Sq21FlowListLengthCountsTheItemsOfEachBranch) {
  Chk(InPalette("List Length", "Sets", "List"), "List Length is in the palette under Sets > List");
  Chk(Palette("List Length") && PortSignature(Palette("List Length")->inputs) == "List:Any:tree" && PortSignature(Palette("List Length")->outputs) == "Length:Integer:item", "List Length: the ports, in order, with their kinds");
  auto numbers = [](int n) { std::vector<Value> v; for (int i = 0; i < n; ++i) v.push_back(N(i * 0.5)); return v; };
  struct Row { const char* name; std::vector<Value> items; long long want; };
  const Row rows[] = {
      {"ten numbers", numbers(10), 10},
      {"one item", {N(4)}, 1},
      {"duplicates", {N(7), N(7), N(7)}, 3},
      {"mixed kinds", {N(1), P(1, 2, 3), T("x"), B(true)}, 4},
      {"a thousand", numbers(1000), 1000},
      {"empty", {}, 0},
  };
  for (const Row& w : rows) {
    Rig r("List Length");
    if (!r.node) { Chk(false, "List Length can be added to a graph"); return; }
    r.FeedList(0, w.items);
    BothWays(r, std::string("List Length ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Integer && v.num == static_cast<double>(w.want), what + ": the length is " + std::to_string(w.want) + " (got " + Join({v.num}) + ")");
    });
  }
  {
    Rig r("List Length");
    Tree t;
    t.Add(N(1), {0}); t.Add(N(2), {0}); t.Add(N(3), {0});
    for (int i = 0; i < 5; ++i) t.Add(P(i, 0, 0), {1, 2});
    t.Add(T("only"), {4});
    r.Feed(0, t);
    BothWays(r, "List Length of a tree", [&](Rig& x, const std::string& what) {
      const Tree& o = x.Out(0);
      Chk(o.branches.size() == 3 && o.branches[0].path == std::vector<int>({0}) && o.branches[1].path == std::vector<int>({1, 2}) && o.branches[2].path == std::vector<int>({4}), what + ": a length at every path, in order (" + Dump(o) + ")");
      if (o.branches.size() == 3) {
        Chk(o.branches[0].items.size() == 1 && o.branches[0].items[0].num == 3 && o.branches[1].items.size() == 1 && o.branches[1].items[0].num == 5 && o.branches[2].items.size() == 1 && o.branches[2].items[0].num == 1,
            what + ": {0} has 3, {1;2} has 5 and {4} has 1");
      }
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-PARAMS-0045 Colour Swatch (Params > Input): a single colour parameter.
// Clauses: (1) no inputs, one output Colour (colour), palette Params > Input; (2) the output is exactly the colour held by the swatch, red, green, blue and alpha, for (0.1234567, 0.7654321, 1/3, 0.25), for black and for white; (3) changing the swatch and solving again changes the output;
// (4) the default swatch is the opaque orange (0.86, 0.42, 0.18, 1); (5) the colour survives .dflow save and load bit for bit in every channel (the six-digit rounding of the older file text is gone), including every one of the 256 eight-bit levels k/255 of each channel; (6) a file that holds only three
// channels loads as opaque; (7) a wired Split ARGB reads the swatch as 8-bit channels (alpha, red, green, blue) = round(255 x each channel): (0.2, 0.4, 0.6, 1) -> 255, 51, 102, 153.
D8_EXTRA_TEST(Sq21FlowColourSwatchHoldsItsColourExactly) {
  Chk(InPalette("Colour Swatch", "Params", "Input"), "Colour Swatch is in the palette under Params > Input");
  Chk(Palette("Colour Swatch") && Palette("Colour Swatch")->inputs.empty() && PortSignature(Palette("Colour Swatch")->outputs) == "Colour:Colour:item", "Colour Swatch: no inputs, one colour output");
  auto same = [](const Colour& a, float r, float g, float b, float al) { return a.r == r && a.g == g && a.b == b && a.a == al; };
  {
    Rig d("Colour Swatch");
    d.Solve();
    const Value v = d.Item(0);
    Chk(v.kind == Kind::Colour && same(v.colour, 0.86f, 0.42f, 0.18f, 1.f), "the default swatch is the opaque orange (0.86, 0.42, 0.18, 1)");
  }
  const float cols[][4] = {{0.1234567f, 0.7654321f, 1.0f / 3.0f, 0.25f}, {0, 0, 0, 1}, {1, 1, 1, 1}, {0.5f, 0.25f, 0.125f, 0.0f}};
  for (const auto& c : cols) {
    Rig r("Colour Swatch");
    r.node->colour = Colour{c[0], c[1], c[2], c[3]};
    BothWays(r, "Colour Swatch " + Join({c[0], c[1], c[2], c[3]}), [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Colour && same(v.colour, c[0], c[1], c[2], c[3]), what + ": the output is exactly the swatch colour (got " + Join({v.colour.r, v.colour.g, v.colour.b, v.colour.a}) + ")");
    });
  }
  {
    Rig r("Colour Swatch");
    r.node->colour = Colour{0.1f, 0.2f, 0.3f, 1.f};
    r.Solve();
    const Value a = r.Item(0);
    r.node->colour = Colour{0.9f, 0.8f, 0.7f, 0.5f};
    r.g.MarkAllDirty();
    r.g.Solve(nullptr);
    const Value b = r.Item(0);
    Chk(same(a.colour, 0.1f, 0.2f, 0.3f, 1.f) && same(b.colour, 0.9f, 0.8f, 0.7f, 0.5f), "changing the swatch and solving again changes the output");
  }
  {
    // all 256 eight-bit levels, per channel, survive a save and a load unchanged
    int bad = 0;
    for (int k = 0; k < 256; ++k) {
      const float f = static_cast<float>(k) / 255.0f;
      Rig r("Colour Swatch");
      r.node->colour = Colour{f, static_cast<float>(255 - k) / 255.0f, f, static_cast<float>(k) / 255.0f};
      std::unique_ptr<Rig> again = r.Reload();
      if (!again->node) { ++bad; continue; }
      again->Solve();
      const Colour c = again->Item(0).colour;
      if (!same(c, f, static_cast<float>(255 - k) / 255.0f, f, static_cast<float>(k) / 255.0f)) ++bad;
    }
    Chk(bad == 0, "all 256 eight-bit levels survive save and load bit for bit (" + std::to_string(bad) + " differ)");
  }
  {
    Rig r("Colour Swatch");
    r.node->colour = Colour{0.25f, 0.5f, 0.75f, 0.5f};
    std::string json;
    r.Reload(&json);
    const std::string key = "\"colour\":[";
    const size_t at = json.find(key);
    Chk(at != std::string::npos, "the saved text holds the colour");
    if (at != std::string::npos) {
      const size_t end = json.find(']', at);
      std::string legacy = json.substr(0, at) + key + "0.25,0.5,0.75" + json.substr(end);
      Graph g2;
      std::string err;
      Chk(g2.FromJson(legacy, err, false), "a file with a three-channel colour loads");
      Node* sw = nullptr;
      for (auto& n : g2.Nodes()) if (n->type == "Colour Swatch") sw = n.get();
      Chk(sw && sw->colour.r == 0.25f && sw->colour.g == 0.5f && sw->colour.b == 0.75f && sw->colour.a == 1.f, "and gives the opaque colour (0.25, 0.5, 0.75, 1)");
    }
  }
  {
    Rig r("Colour Swatch");
    r.node->colour = Colour{0.2f, 0.4f, 0.6f, 1.f};
    Node* s = r.g.Add("Split ARGB", 200, 0);
    Chk(s && r.g.Connect(r.node->id, 0, s->id, 0), "the swatch wires into Split ARGB");
    if (s) {
      r.Solve();
      Chk(s->outputs[0].data.AllItems().size() == 1 && s->outputs[0].data.AllItems()[0].num == 255 && s->outputs[1].data.AllItems()[0].num == 51 && s->outputs[2].data.AllItems()[0].num == 102 && s->outputs[3].data.AllItems()[0].num == 153, "Split ARGB reads (0.2, 0.4, 0.6, 1) as 255, 51, 102, 153");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0007 Unit Vector on lists and trees (the part of D8-GH-VECTOR-0003 its own test leaves out).
// Clauses: (1) a list of vectors gives a list of unit vectors in the same order, each the vector divided by its length: [(3,4,0), (0,0,5), (1,2,2), (-2,0,0)] -> [(0.6,0.8,0), (0,0,1), (1/3,2/3,2/3), (-1,0,0)]; (2) a tree keeps its shape: branches {0}: [(3,4,0), (0,0,2)], {1;2}: [(1,2,2)], {5}: [(0,-7,0), (6,0,8)]
// give the same paths and positions with unit vectors; (3) a zero vector inside a list flags the node and drops its own slot only: [(3,4,0), (0,0,0), (0,0,5)] gives [(0.6,0.8,0), (0,0,1)] and the error; a vector of exactly 1e-12 counts as zero while 2e-12 is unitized; (4) every output has length 1 within 1e-12 also for
// lengths 1e-6 and 1e6; (5) the same after .dflow save and load.
D8_EXTRA_TEST(Sq21FlowUnitVectorOnListsAndTrees) {
  Chk(InPalette("Unit Vector", "Vector", "Vector"), "Unit Vector is in the palette under Vector > Vector");
  {
    Rig r("Unit Vector");
    r.FeedList(0, {V(3, 4, 0), V(0, 0, 5), V(1, 2, 2), V(-2, 0, 0)});
    BothWays(r, "Unit Vector list", [&](Rig& x, const std::string& what) {
      const std::vector<Value> v = x.Items(0);
      Chk(x.node->error.empty() && v.size() == 4 && Vec3(v[0], 0.6, 0.8, 0, 1e-12) && Vec3(v[1], 0, 0, 1, 1e-12) && Vec3(v[2], 1.0 / 3, 2.0 / 3, 2.0 / 3, 1e-12) && Vec3(v[3], -1, 0, 0, 1e-12), what + ": four unit vectors in order");
    });
  }
  {
    Rig r("Unit Vector");
    Tree t;
    t.Add(V(3, 4, 0), {0}); t.Add(V(0, 0, 2), {0});
    t.Add(V(1, 2, 2), {1, 2});
    t.Add(V(0, -7, 0), {5}); t.Add(V(6, 0, 8), {5});
    r.Feed(0, t);
    BothWays(r, "Unit Vector tree", [&](Rig& x, const std::string& what) {
      const Tree& o = x.Out(0);
      Chk(o.branches.size() == 3 && o.branches[0].path == std::vector<int>({0}) && o.branches[1].path == std::vector<int>({1, 2}) && o.branches[2].path == std::vector<int>({5}), what + ": the branches keep their paths (" + Dump(o) + ")");
      if (o.branches.size() == 3 && o.branches[0].items.size() == 2 && o.branches[1].items.size() == 1 && o.branches[2].items.size() == 2) {
        Chk(Vec3(o.branches[0].items[0], 0.6, 0.8, 0, 1e-12) && Vec3(o.branches[0].items[1], 0, 0, 1, 1e-12) && Vec3(o.branches[1].items[0], 1.0 / 3, 2.0 / 3, 2.0 / 3, 1e-12) && Vec3(o.branches[2].items[0], 0, -1, 0, 1e-12) && Vec3(o.branches[2].items[1], 0.6, 0, 0.8, 1e-12), what + ": every item is its vector over its length, in place");
      } else Chk(false, what + ": the branches hold 2, 1 and 2 items");
    });
  }
  {
    Rig r("Unit Vector");
    r.FeedList(0, {V(3, 4, 0), V(0, 0, 0), V(0, 0, 5)});
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    Chk(!r.node->error.empty() && v.size() == 2 && Vec3(v[0], 0.6, 0.8, 0, 1e-12) && Vec3(v[1], 0, 0, 1, 1e-12), "a zero vector inside a list flags the node and drops only its own slot");
    Rig a("Unit Vector");
    a.FeedList(0, {V(1e-12, 0, 0), V(0, 2e-12, 0)});
    a.Solve();
    const std::vector<Value> w = a.Items(0);
    Chk(!a.node->error.empty() && w.size() == 1 && Vec3(w[0], 0, 1, 0, 1e-12), "a vector of exactly 1e-12 counts as zero (flagged) while 2e-12 is unitized");
  }
  {
    Rig r("Unit Vector");
    r.FeedList(0, {V(6e-7, 0, 8e-7), V(6e5, 8e5, 0)});
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    Chk(v.size() == 2 && Vec3(v[0], 0.6, 0, 0.8, 1e-12) && Vec3(v[1], 0.6, 0.8, 0, 1e-12), "lengths 1e-6 and 1e6 give unit vectors too");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0020 Volume (Surface > Analysis): the volume and the centroid of a closed solid.
// Clauses: (1) ports: Geometry (any) in; Volume (number), Centroid (point) out; palette Surface > Analysis; (2) a box mesh from (1,2,3) to (3,4,5) (side 2) has volume 8 and centroid (2,3,4); a box brep BoxWelded(0,0,0,4,2,3) has volume 24 and centroid (2,1,1.5); a tetrahedron (0,0,0), (4,0,0), (0,2,0), (0,0,6) has
// volume 8 and centroid (1, 0.5, 1.5) (the mean of its vertices); the concave L-shaped prism of three unit squares and height 2 (z 1..3) has volume 6 and centroid (5/6, 5/6, 2) - not the middle of its bounding box; (3) the volume is signed (negative for inward-pointing faces) and the centroid the same whichever way the faces point (inward-wound box: volume -8, centroid
// (2,3,4)); (4) an open mesh (the box without its top), a surface and a missing input have volume 0 and give no centroid; (5) a list of two solids gives two volumes and two centroids in order; (6) the same after .dflow save and load; within 1e-12.
D8_EXTRA_TEST(Sq21FlowVolumeGivesVolumeAndCentroidOfASolid) {
  Chk(InPalette("Volume", "Surface", "Analysis"), "Volume is in the palette under Surface > Analysis");
  Chk(Palette("Volume") && PortSignature(Palette("Volume")->inputs) == "Geometry:Any:item" && PortSignature(Palette("Volume")->outputs) == "Volume:Number:item, Centroid:Point:item", "Volume: the ports, in order, with their kinds");
  const std::array<std::array<double, 3>, 4> tet = {{{0, 0, 0}, {4, 0, 0}, {0, 2, 0}, {0, 0, 6}}};
  struct Row { const char* name; Value g; double vol; double c[3]; };
  std::vector<Row> rows;
  rows.push_back({"box mesh", Value::MeshV(BoxMesh(1, 2, 3, 3, 4, 5)), 8, {2, 3, 4}});
  rows.push_back({"inward box mesh", Value::MeshV(BoxMesh(1, 2, 3, 3, 4, 5, false)), -8, {2, 3, 4}});
  rows.push_back({"box brep", Value::BrepV(dino8::kernel::Brep::BoxWelded(0, 0, 0, 4, 2, 3)), 24, {2, 1, 1.5}});
  rows.push_back({"tetrahedron", Value::MeshV(TetraMesh(tet)), 8, {1, 0.5, 1.5}});
  rows.push_back({"inward tetrahedron", Value::MeshV(TetraMesh(tet, true)), -8, {1, 0.5, 1.5}});
  rows.push_back({"L prism", Value::MeshV(LPrism(2, 1)), 6, {5.0 / 6, 5.0 / 6, 2}});
  for (const Row& w : rows) {
    Rig r("Volume");
    if (!r.node) { Chk(false, "Volume can be added to a graph"); return; }
    r.FeedList(0, {w.g});
    BothWays(r, std::string("Volume ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && Near(x.Num(0), w.vol, 1e-12), what + ": volume " + Join({w.vol}) + " (got " + Join({x.Num(0)}) + ")");
      Chk(PointIs(x.Item(1), w.c[0], w.c[1], w.c[2], 1e-12), what + ": centroid (" + Join({w.c[0], w.c[1], w.c[2]}) + ")");
    });
  }
  {
    bl::MB mb;
    for (int k = 0; k < 8; ++k) mb.V((k & 1) ? 3 : 1, (k & 2) ? 4 : 2, (k & 4) ? 5 : 3);
    mb.Quad(0, 2, 3, 1); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);  // no top
    Rig r("Volume");
    r.FeedList(0, {Value::MeshV(mb.Build())});
    r.Solve();
    Chk(r.node->error.empty() && r.Num(0) == 0 && r.Items(1).empty(), "an open mesh has volume 0 and no centroid");
    Rig s("Volume");
    s.FeedList(0, {Value::Surface(dino8::kernel::NurbsSurface::FromControlGrid({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 0)}, 2, 2, 1, 1))});
    s.Solve();
    Chk(s.Num(0) == 0 && s.Items(1).empty(), "a surface has volume 0 and no centroid");
    Rig n("Volume");
    n.Solve();
    Chk(n.Num(0) == 0 && n.Items(1).empty(), "a missing input has volume 0 and no centroid");
  }
  {
    Rig r("Volume");
    r.FeedList(0, {Value::MeshV(BoxMesh(0, 0, 0, 1, 1, 1)), Value::MeshV(BoxMesh(10, 10, 10, 12, 14, 16))});
    r.Solve();
    const std::vector<double> v = r.Numbers(0);
    const std::vector<Value> c = r.Items(1);
    Chk(v.size() == 2 && Near(v[0], 1, 1e-12) && Near(v[1], 48, 1e-12) && c.size() == 2 && PointIs(c[0], 0.5, 0.5, 0.5, 1e-12) && PointIs(c[1], 11, 12, 13, 1e-12), "a list of two solids gives two volumes and two centroids in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0021 Volume Moments (Surface > Analysis): the volume, centroid and second moments of a closed solid at unit density.
// Clauses: (1) ports: Geometry (any) in; Volume, Centroid, Inertia (list), Principal (list), Gyration (list) out; (2) the box (1,-2,4) to (3,1,10) (2 x 3 x 6): volume 36, centroid (2,-0.5,7), Inertia [Ixx, Iyy, Izz, Ixy, Iyz, Ixz] about the centroid = [V (b^2 + c^2)/12, V (a^2 + c^2)/12, V (a^2 + b^2)/12, 0, 0, 0] =
// [135, 120, 39, 0, 0, 0], Principal [39, 120, 135] ascending, Gyration sqrt(each / 36); a brep box gives the same; (3) a skew tetrahedron (0,0,0), (4,0,0), (1,2,0), (1,1,6) with every second moment from the simplex formula integral x_i x_j = V/20 (S_i S_j + sum v_i v_j) about the centroid, products positive-sign
// (integral of the coordinates multiplied) and the principal moments as the eigenvalues of [[Ixx,-Ixy,-Ixz],[-Ixy,Iyy,-Iyz],[-Ixz,-Iyz,Izz]] by the trigonometric solution of the cubic; (4) a box 10 x 20 x 6 turned about Z by the 3-4-5 angle (cos 0.6, sin 0.8) has Inertia [24400, 32800, 50000, -14400, 0, 0], the principal moments
// [13600, 43600, 50000] of the unturned box and volume 1200; (5) faces pointing inward give the same positive volume and moments, also for a small cube (0,0,0)-(0.5,0.5,0.5) of volume 1/8 and every inertia 1/192; (6) an open mesh, a curve and a missing input are flagged with no output; (7) the same after .dflow save and load; relative 1e-9.
D8_EXTRA_TEST(Sq21FlowVolumeMomentsOfBoxesAndATetrahedron) {
  Chk(InPalette("Volume Moments", "Surface", "Analysis"), "Volume Moments is in the palette under Surface > Analysis");
  Chk(Palette("Volume Moments") && PortSignature(Palette("Volume Moments")->inputs) == "Geometry:Any:item" && PortSignature(Palette("Volume Moments")->outputs) == "Volume:Number:item, Centroid:Point:item, Inertia:Number:item, Principal:Number:item, Gyration:Number:item", "Volume Moments: the ports, in order, with their kinds");
  auto rel = [](double got, double want) { return std::fabs(got - want) <= 1e-9 * std::max(1.0, std::fabs(want)); };
  auto all = [&](const std::vector<double>& got, const std::vector<double>& want) {
    if (got.size() != want.size()) return false;
    for (size_t i = 0; i < got.size(); ++i) if (!rel(got[i], want[i])) return false;
    return true;
  };
  auto check = [&](Rig& x, const std::string& what, double vol, const double c[3], const std::vector<double>& inertia, const std::vector<double>& principal) {
    Chk(x.node->error.empty() && rel(x.Num(0), vol), what + ": volume " + Join({vol}) + " (got " + Join({x.Num(0)}) + ")");
    Chk(PointIs(x.Item(1), c[0], c[1], c[2], 1e-9), what + ": centroid");
    Chk(all(x.Numbers(2), inertia), what + ": Inertia [Ixx,Iyy,Izz,Ixy,Iyz,Ixz] = " + Join(inertia) + " (got " + Join(x.Numbers(2)) + ")");
    Chk(all(x.Numbers(3), principal), what + ": Principal " + Join(principal) + " (got " + Join(x.Numbers(3)) + ")");
    std::vector<double> gy;
    for (double p : principal) gy.push_back(std::sqrt(p / vol));
    Chk(all(x.Numbers(4), gy), what + ": Gyration sqrt(moment / volume) (got " + Join(x.Numbers(4)) + ")");
  };
  {
    const double c[3] = {2, -0.5, 7};
    for (int kind = 0; kind < 3; ++kind) {
      Rig r("Volume Moments");
      Value g = kind == 0 ? Value::MeshV(BoxMesh(1, -2, 4, 3, 1, 10)) : kind == 1 ? Value::MeshV(BoxMesh(1, -2, 4, 3, 1, 10, false)) : Value::BrepV(dino8::kernel::Brep::BoxWelded(1, -2, 4, 3, 1, 10));
      r.FeedList(0, {g});
      const char* nm[] = {"box mesh", "inward box mesh", "box brep"};
      BothWays(r, std::string("Volume Moments ") + nm[kind], [&](Rig& x, const std::string& what) { check(x, what, 36, c, {135, 120, 39, 0, 0, 0}, {39, 120, 135}); });
    }
  }
  {
    // a small solid, volume below 1: the cube (0,0,0)-(0.5,0.5,0.5), V = 1/8, every inertia V (0.25 + 0.25) / 12 = 1/192
    const double c[3] = {0.25, 0.25, 0.25};
    for (int inward = 0; inward < 2; ++inward) {
      Rig r("Volume Moments");
      r.FeedList(0, {Value::MeshV(BoxMesh(0, 0, 0, 0.5, 0.5, 0.5, inward == 0))});
      BothWays(r, inward ? "Volume Moments small inward cube" : "Volume Moments small cube", [&](Rig& x, const std::string& what) { check(x, what, 0.125, c, {1.0 / 192, 1.0 / 192, 1.0 / 192, 0, 0, 0}, {1.0 / 192, 1.0 / 192, 1.0 / 192}); });
    }
  }
  {
    const std::array<std::array<double, 3>, 4> tet = {{{0, 0, 0}, {4, 0, 0}, {1, 2, 0}, {1, 1, 6}}};
    const Moments m = TetraReference(tet);
    const auto pr = Eigen3(m.ixx, m.iyy, m.izz, m.ixy, m.iyz, m.ixz);
    Chk(std::fabs(m.vol - 8) < 1e-12 && std::fabs(m.c[0] - 1.5) < 1e-12, "the tetrahedron reference has volume 8 and centroid x 1.5");
    for (int flip = 0; flip < 2; ++flip) {
      Rig r("Volume Moments");
      r.FeedList(0, {Value::MeshV(TetraMesh(tet, flip != 0))});
      BothWays(r, flip ? "Volume Moments inward tetrahedron" : "Volume Moments tetrahedron", [&](Rig& x, const std::string& what) { check(x, what, m.vol, m.c, {m.ixx, m.iyy, m.izz, m.ixy, m.iyz, m.ixz}, {pr[0], pr[1], pr[2]}); });
    }
  }
  {
    // box 10 x 20 x 6 turned about Z by (0.6, 0.8): half extents (5, 10, 3); corner (u, v) -> (0.6 u - 0.8 v, 0.8 u + 0.6 v)
    bl::MB mb;
    for (int k = 0; k < 8; ++k) {
      const double u = (k & 1) ? 5 : -5, v = (k & 2) ? 10 : -10, z = (k & 4) ? 3 : -3;
      mb.V(0.6 * u - 0.8 * v, 0.8 * u + 0.6 * v, z);
    }
    mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
    Rig r("Volume Moments");
    r.FeedList(0, {Value::MeshV(mb.Build())});
    const double c[3] = {0, 0, 0};
    BothWays(r, "Volume Moments turned box", [&](Rig& x, const std::string& what) { check(x, what, 1200, c, {24400, 32800, 50000, -14400, 0, 0}, {13600, 43600, 50000}); });
  }
  {
    bl::MB mb;
    for (int k = 0; k < 8; ++k) mb.V((k & 1) ? 3 : 1, (k & 2) ? 4 : 2, (k & 4) ? 5 : 3);
    mb.Quad(0, 2, 3, 1); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
    Rig r("Volume Moments");
    r.FeedList(0, {Value::MeshV(mb.Build())});
    r.Solve();
    Chk(Flagged(r), "an open mesh is flagged, no output");
    Rig cv("Volume Moments");
    cv.FeedList(0, {Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0)}, false))});
    cv.Solve();
    Chk(Flagged(cv), "a curve is flagged, no output");
    Rig n("Volume Moments");
    n.Solve();
    Chk(Flagged(n), "a missing input is flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0028 Area Moments (Curve > Analysis): the area, centroid and second moments of the flat region a closed planar curve bounds.
// Clauses: (1) ports: Curve in; Area, Centroid, Polar Moment, Min Moment, Max Moment out; (2) the 6 x 3 rectangle (0,0,0)..(6,3,0): area 18, centroid (3,1.5,0), Polar = A (a^2 + b^2)/12 = 67.5, Min = 6 x 27/12 = 13.5, Max = 3 x 216/12 = 54; the same rectangle walked clockwise gives the same numbers; (3) the rectangle turned
// into a tilted plane (corners (1,1,1), (3,5,5), (5,6,3), (3,2,-1): edges 6 along (1/3,2/3,2/3) and 3 along (2/3,1/3,-2/3)): area 18, centroid (3,3.5,2) and the same Polar, Min and Max (the moments do not depend on how the curve lies in space); (4) the circle of radius 2 about (1,-1,0): area 4 pi, centroid (1,-1,0), Polar pi r^4/2 = 8 pi,
// Min = Max = pi r^4/4 = 4 pi, to 1e-6; (5) the right triangle (0,0,0), (4,0,0), (0,3,0): area 6, centroid (4/3,1,0), centroidal Ixx = 3 and Iyy = 16/3 and product -2 -> Polar 25/3 and principal moments (25 -/+ sqrt 193)/6; (6) the concave L (0,0), (2,0), (2,1), (1,1), (1,2), (0,2): area 3, centroid (5/6,5/6,0), Polar 11/6, Min 7/12, Max 5/4;
// (7) a region smaller than 1e-12 in area is refused as bounding no area (a square of side 1e-7) while the square of side 1e-5 (area 1e-10, polar moment A (a^2 + a^2) / 12) is measured; an open polyline, a closed twisted (non-flat) polyline and a closed curve with no area (a line there and back) are flagged with no output; a missing curve too; (8) the same after .dflow save and load; within 1e-9 for polygons.
D8_EXTRA_TEST(Sq21FlowAreaMomentsOfClosedPlanarCurves) {
  Chk(InPalette("Area Moments", "Curve", "Analysis"), "Area Moments is in the palette under Curve > Analysis");
  Chk(Palette("Area Moments") && PortSignature(Palette("Area Moments")->inputs) == "Curve:Curve:item" && PortSignature(Palette("Area Moments")->outputs) == "Area:Number:item, Centroid:Point:item, Polar Moment:Number:item, Min Moment:Number:item, Max Moment:Number:item", "Area Moments: the ports, in order, with their kinds");
  auto poly = [](const std::vector<Point3d>& p, bool closed) { return Value::Curve(bl::PolyCurve(p, closed)); };
  auto check = [&](Rig& x, const std::string& what, double area, const double c[3], double polar, double mn, double mx, double tol) {
    Chk(x.node->error.empty() && Near(x.Num(0), area, tol), what + ": area " + Join({area}) + " (got " + Join({x.Num(0)}) + ")");
    Chk(PointIs(x.Item(1), c[0], c[1], c[2], tol), what + ": centroid");
    Chk(Near(x.Num(2), polar, tol), what + ": polar moment " + Join({polar}) + " (got " + Join({x.Num(2)}) + ")");
    Chk(Near(x.Num(3), mn, tol) && Near(x.Num(4), mx, tol), what + ": min and max moments " + Join({mn, mx}) + " (got " + Join({x.Num(3), x.Num(4)}) + ")");
  };
  struct Poly { const char* name; std::vector<Point3d> p; double area; double c[3]; double polar, mn, mx; };
  const double r193 = std::sqrt(193.0);
  const Poly polys[] = {
      {"rectangle", {Point3d(0, 0, 0), Point3d(6, 0, 0), Point3d(6, 3, 0), Point3d(0, 3, 0)}, 18, {3, 1.5, 0}, 67.5, 13.5, 54},
      {"rectangle clockwise", {Point3d(0, 0, 0), Point3d(0, 3, 0), Point3d(6, 3, 0), Point3d(6, 0, 0)}, 18, {3, 1.5, 0}, 67.5, 13.5, 54},
      {"tilted rectangle", {Point3d(1, 1, 1), Point3d(3, 5, 5), Point3d(5, 6, 3), Point3d(3, 2, -1)}, 18, {3, 3.5, 2}, 67.5, 13.5, 54},
      {"right triangle", {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 3, 0)}, 6, {4.0 / 3, 1, 0}, 25.0 / 3, (25 - r193) / 6, (25 + r193) / 6},
      {"L shape", {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 1, 0), Point3d(1, 1, 0), Point3d(1, 2, 0), Point3d(0, 2, 0)}, 3, {5.0 / 6, 5.0 / 6, 0}, 11.0 / 6, 7.0 / 12, 5.0 / 4},
  };
  for (const Poly& w : polys) {
    Rig r("Area Moments");
    if (!r.node) { Chk(false, "Area Moments can be added to a graph"); return; }
    r.FeedList(0, {poly(w.p, true)});
    BothWays(r, std::string("Area Moments ") + w.name, [&](Rig& x, const std::string& what) { check(x, what, w.area, w.c, w.polar, w.mn, w.mx, 1e-9); });
  }
  {
    const double pi = 3.14159265358979323846;
    ON_Circle circ(ON_Plane(ON_3dPoint(1, -1, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0)), 2.0);
    ON_NurbsCurve cn;
    circ.GetNurbForm(cn);
    dino8::kernel::NurbsCurve ck;
    ck.raw() = cn;
    Rig r("Area Moments");
    r.FeedList(0, {Value::Curve(ck)});
    const double c[3] = {1, -1, 0};
    BothWays(r, "Area Moments circle", [&](Rig& x, const std::string& what) { check(x, what, 4 * pi, c, 8 * pi, 4 * pi, 4 * pi, 1e-6); });
  }
  {
    // a small region still counts: the 1e-5 square has area 1e-10 (above the 1e-12 limit) and the 1e-7 square (area 1e-14) is refused as bounding no area
    const double a = 1e-5;
    Rig r("Area Moments");
    r.FeedList(0, {poly({Point3d(0, 0, 0), Point3d(a, 0, 0), Point3d(a, a, 0), Point3d(0, a, 0)}, true)});
    r.Solve();
    Chk(r.node->error.empty() && std::fabs(r.Num(0) - a * a) <= 1e-6 * a * a && std::fabs(r.Num(2) - a * a * (a * a + a * a) / 12) <= 1e-6 * a * a * a * a, "the 1e-5 square has area 1e-10 and polar moment A (a^2 + a^2) / 12 (got " + Join({r.Num(0), r.Num(2)}) + ")");
    const double b = 1e-7;
    Rig q("Area Moments");
    q.FeedList(0, {poly({Point3d(0, 0, 0), Point3d(b, 0, 0), Point3d(b, b, 0), Point3d(0, b, 0)}, true)});
    q.Solve();
    Chk(Flagged(q), "the 1e-7 square, area 1e-14, is refused as bounding no area");
  }
  {
    struct Bad { const char* name; Value c; };
    const Bad bads[] = {
        {"open polyline", poly({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0)}, false)},
        {"twisted closed polyline", poly({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 1), Point3d(0, 1, 0)}, true)},
        {"line there and back", poly({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0)}, true)},
    };
    for (const Bad& b : bads) {
      Rig r("Area Moments");
      r.FeedList(0, {b.c});
      r.Solve();
      Chk(Flagged(r), std::string("Area Moments ") + b.name + ": flagged, no output");
    }
    Rig n("Area Moments");
    n.Solve();
    Chk(Flagged(n), "a missing curve is flagged, no output");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
