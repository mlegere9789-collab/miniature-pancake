// Squad "flow", wave 17: the Number Slider parameter (float, whole-number, even and odd modes, limits and rounding) and the Rectangular Array tree/geometry remainder.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again.
// Every expected value is a closed form or a hand-worked example written next to it; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;

dino8::kernel::Mesh UnitCubeMesh() {
  bl::MB mb;
  for (int k = 0; k < 8; ++k) mb.V((k & 1) ? 1 : 0, (k & 2) ? 1 : 0, (k & 4) ? 1 : 0);
  mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
  return mb.Build();
}

bool Flagged(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }

// A slider set up the way the user sets it: limits, value, whole-number flag, parity (0 any, 1 even, 2 odd), digits (-1 none).
void Setup(Rig& r, double lo, double hi, double v, bool integer, int parity, int decimals) {
  r.node->slider_min = lo;
  r.node->slider_max = hi;
  r.node->slider_value = v;
  r.node->slider_integer = integer;
  r.node->slider_parity = parity;
  r.node->slider_decimals = decimals;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-PARAMS-0052 Number Slider (Params > Input): a slider with float, whole-number, even and odd modes, limits and rounding.
// Clauses: (1) no inputs, one output N (a number), in Params > Input; the node as added is a float slider on 0..10 at 5 with no rounding and gives 5;
// (2) float mode gives the value kept inside the limits (the smaller and the larger of min and max, so a reversed pair works): 2.718281828 on 0..10 -> 2.718281828; 12 -> 10; -3 -> 0; the limits themselves pass (0 -> 0, 10 -> 10); 3 on the reversed pair 10..0 -> 3, 11 on 10..0 -> 10;
// (3) rounding in float mode keeps d digits after the point, halves away from zero, and the result stays inside the limits: 3.14159 at 2 digits -> 3.14; 0.125 at 2 -> 0.13; -0.125 at 2 on -1..1 -> -0.13; 2.5 at 0 -> 3 and -2.5 at 0 -> -3 (on -5..5);
// 7.96 at 1 -> 8; 2.5 at 0 on 0..2.5 -> 2.5 (the rounded 3 is brought back inside the limits); 1.23456789 at 6 -> 1.234568; 0.1234567890123456 at 15 -> 0.123456789012346 and at 14 -> 0.12345678901235 (up to 15 digits can be asked for); -7.96 at 1 -> -8; 0 digits is a whole number kept as a number;
// (4) whole-number mode gives a whole number (kind integer): 4.4 -> 4, 4.5 -> 5, -4.5 -> -5 on -10..10, 4.6 -> 5, -4.4 -> -4; inside the whole numbers of the limits: 99 -> 10 on 0..10, -99 -> 0; limits 0.5..3.5 allow 1, 2, 3: 0 -> 1, 3.4 -> 3, 100 -> 3, 2.2 -> 2;
// limits with no whole number inside (0.2..0.8) are flagged with no output; (5) even mode gives the nearest even whole number, a tie going up: on 0..10: 5 -> 6, 4.9 -> 4, 5.1 -> 6, 3 -> 4, 2 -> 2, 2.5 -> 2, 3.5 -> 4, 7.9 -> 8; below zero (on -10..10): -3 -> -2, -3.5 -> -4,
// -2 -> -2, -5 -> -4; kept inside the limits: 11 -> 10, 100 -> 10, -1 on 0..10 -> 0; limits 1..9 allow 2, 4, 6, 8: 0 -> 2, 9 -> 8, 1 -> 2; limits 3..3.5 hold no even number: flagged;
// (6) odd mode gives the nearest odd whole number, a tie going up: on 0..10: 4 -> 5, 4.5 -> 5, 3.2 -> 3, 0 -> 1, 3 -> 3, 6 -> 7, 8.9 -> 9; -2 on -10..10 -> -1; kept inside the limits: -2 on 0..10 -> 1, 10 -> 9, 99 -> 9; limits 3..3.5 hold the odd 3: any value -> 3; limits 4..4.5 hold no odd number: flagged;
// (6b) whole-number results stop at plus or minus 9e18 (value 1e300 on limits -1e300..1e300 gives 9e18 in whole-number, even and -9e18 in odd mode for -1e300); (7) a value or a limit that is not finite is flagged with no output; (8) the limits, value, mode and digits survive the .dflow save and load exactly (0.1234567891 and 1/3 as typed) and the reloaded slider gives the same output.
D8_EXTRA_TEST(Sq17FlowNumberSliderModesLimitsAndRounding) {
  Chk(InPalette("Number Slider", "Params", "Input"), "Number Slider is in the palette under Params > Input");
  Chk(Palette("Number Slider") && Palette("Number Slider")->inputs.empty() && PortSignature(Palette("Number Slider")->outputs) == "N:Number:item", "Number Slider: no inputs, one output N (a number)");
  {
    Rig d("Number Slider");
    if (!d.node) { Chk(false, "Number Slider can be added to a graph"); return; }
    d.Solve();
    Chk(d.node->error.empty() && d.Item(0).kind == Kind::Number && d.Num(0) == 5 && d.node->slider_min == 0 && d.node->slider_max == 10 && !d.node->slider_integer && d.node->slider_parity == 0 && d.node->slider_decimals == -1, "the slider as added is a float slider on 0..10 at 5, no rounding, and gives 5");
  }
  struct Row { const char* name; double lo, hi, v; bool integer; int parity; int dec; double want; bool is_int; };
  const Row rows[] = {
      // float mode
      {"float inside", 0, 10, 2.718281828, false, 0, -1, 2.718281828, false},
      {"float above", 0, 10, 12, false, 0, -1, 10, false},
      {"float below", 0, 10, -3, false, 0, -1, 0, false},
      {"float at min", 0, 10, 0, false, 0, -1, 0, false},
      {"float at max", 0, 10, 10, false, 0, -1, 10, false},
      {"float reversed limits inside", 10, 0, 3, false, 0, -1, 3, false},
      {"float reversed limits above", 10, 0, 11, false, 0, -1, 10, false},
      // rounding
      {"round 3.14159 to 2", 0, 10, 3.14159, false, 0, 2, 3.14, false},
      {"round 0.125 to 2", 0, 10, 0.125, false, 0, 2, 0.13, false},
      {"round -0.125 to 2", -1, 1, -0.125, false, 0, 2, -0.13, false},
      {"round 2.5 to 0", -5, 5, 2.5, false, 0, 0, 3, false},
      {"round -2.5 to 0", -5, 5, -2.5, false, 0, 0, -3, false},
      {"round 7.96 to 1", 0, 10, 7.96, false, 0, 1, 8, false},
      {"round back inside the limits", 0, 2.5, 2.5, false, 0, 0, 2.5, false},
      {"round to 6", 0, 10, 1.23456789, false, 0, 6, 1.234568, false},
      {"round to 15", 0, 10, 0.1234567890123456, false, 0, 15, 0.123456789012346, false},
      {"round to 14", 0, 10, 0.1234567890123456, false, 0, 14, 0.12345678901235, false},
      {"round to 1 below zero", -10, 10, -7.96, false, 0, 1, -8, false},
      // whole numbers
      {"int 4.4", -10, 10, 4.4, true, 0, -1, 4, true},
      {"int 4.5", -10, 10, 4.5, true, 0, -1, 5, true},
      {"int -4.5", -10, 10, -4.5, true, 0, -1, -5, true},
      {"int 4.6", -10, 10, 4.6, true, 0, -1, 5, true},
      {"int -4.4", -10, 10, -4.4, true, 0, -1, -4, true},
      {"int above", 0, 10, 99, true, 0, -1, 10, true},
      {"int below", 0, 10, -99, true, 0, -1, 0, true},
      {"int half limits low", 0.5, 3.5, 0, true, 0, -1, 1, true},
      {"int half limits 3.4", 0.5, 3.5, 3.4, true, 0, -1, 3, true},
      {"int half limits high", 0.5, 3.5, 100, true, 0, -1, 3, true},
      {"int half limits 2.2", 0.5, 3.5, 2.2, true, 0, -1, 2, true},
      // even
      {"even 5", 0, 10, 5, false, 1, -1, 6, true},
      {"even 4.9", 0, 10, 4.9, false, 1, -1, 4, true},
      {"even 5.1", 0, 10, 5.1, false, 1, -1, 6, true},
      {"even 3", 0, 10, 3, false, 1, -1, 4, true},
      {"even 2", 0, 10, 2, false, 1, -1, 2, true},
      {"even 2.5", 0, 10, 2.5, false, 1, -1, 2, true},
      {"even 3.5", 0, 10, 3.5, false, 1, -1, 4, true},
      {"even 7.9", 0, 10, 7.9, false, 1, -1, 8, true},
      {"even -3", -10, 10, -3, false, 1, -1, -2, true},
      {"even -3.5", -10, 10, -3.5, false, 1, -1, -4, true},
      {"even -2", -10, 10, -2, false, 1, -1, -2, true},
      {"even -5", -10, 10, -5, false, 1, -1, -4, true},
      {"even 11", 0, 10, 11, false, 1, -1, 10, true},
      {"even 100", 0, 10, 100, false, 1, -1, 10, true},
      {"even -1 on 0..10", 0, 10, -1, false, 1, -1, 0, true},
      {"even limits 1..9 low", 1, 9, 0, false, 1, -1, 2, true},
      {"even limits 1..9 high", 1, 9, 9, false, 1, -1, 8, true},
      {"even limits 1..9 at 1", 1, 9, 1, false, 1, -1, 2, true},
      // odd
      {"odd 4", 0, 10, 4, false, 2, -1, 5, true},
      {"odd 4.5", 0, 10, 4.5, false, 2, -1, 5, true},
      {"odd 3.2", 0, 10, 3.2, false, 2, -1, 3, true},
      {"odd 0", 0, 10, 0, false, 2, -1, 1, true},
      {"odd 3", 0, 10, 3, false, 2, -1, 3, true},
      {"odd 6", 0, 10, 6, false, 2, -1, 7, true},
      {"odd 8.9", 0, 10, 8.9, false, 2, -1, 9, true},
      {"odd -2", -10, 10, -2, false, 2, -1, -1, true},
      {"odd -2 on 0..10", 0, 10, -2, false, 2, -1, 1, true},
      {"odd 10", 0, 10, 10, false, 2, -1, 9, true},
      {"odd 99", 0, 10, 99, false, 2, -1, 9, true},
      {"odd limits 3..3.5", 3, 3.5, 0, false, 2, -1, 3, true},
      {"odd limits 3..3.5 high", 3, 3.5, 77, false, 2, -1, 3, true},
      // huge limits: whole numbers stop at 9e18
      {"int huge", -1e300, 1e300, 1e300, true, 0, -1, 9e18, true},
      {"int huge negative", -1e300, 1e300, -1e300, true, 0, -1, -9e18, true},
      {"even huge", -1e300, 1e300, 1e300, false, 1, -1, 9e18, true},
      {"odd huge negative", -1e300, 1e300, -1e300, false, 2, -1, -9e18, true},
  };
  for (const Row& w : rows) {
    Rig r("Number Slider");
    Setup(r, w.lo, w.hi, w.v, w.integer, w.parity, w.dec);
    BothWays(r, std::string("Number Slider ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == (w.is_int ? Kind::Integer : Kind::Number) && v.num == w.want, what + ": " + Join({w.want}) + (w.is_int ? " (whole)" : "") + " (got " + Join({v.num}) + ")");
    });
  }
  struct Bad { const char* name; double lo, hi, v; bool integer; int parity; };
  const Bad bads[] = {
      {"no whole number", 0.2, 0.8, 0.5, true, 0},
      {"no even number", 3, 3.5, 3.2, false, 1},
      {"no odd number", 4, 4.5, 4.2, false, 2},
      {"not-a-number value", 0, 10, std::nan(""), false, 0},
      {"infinite value", 0, 10, HUGE_VAL, false, 0},
      {"infinite limit", 0, HUGE_VAL, 3, false, 0},
      {"not-a-number value in whole mode", 0, 10, std::nan(""), true, 0},
  };
  for (const Bad& w : bads) {
    Rig r("Number Slider");
    Setup(r, w.lo, w.hi, w.v, w.integer, w.parity, -1);
    r.Solve();
    Chk(Flagged(r), std::string("Number Slider ") + w.name + ": flagged, no output");
  }
  {
    // (8) settings survive the save: typed literals compared as written
    Rig r("Number Slider");
    Setup(r, -1.0 / 3.0, 0.1234567891 + 20, 0.1234567891, false, 0, 7);
    r.Solve();
    std::unique_ptr<Rig> again = r.Reload();
    Chk(again->node != nullptr, "the slider reloads");
    if (again->node) {
      const Node& n = *again->node;
      Chk(n.slider_min == -1.0 / 3.0 && n.slider_max == 0.1234567891 + 20 && n.slider_value == 0.1234567891 && !n.slider_integer && n.slider_parity == 0 && n.slider_decimals == 7, "the limits, value and digits come back exactly as typed (1/3, 0.1234567891)");
      again->Solve();
      Chk(again->Num(0) == 0.1234568, "the reloaded slider gives the value rounded to 7 digits, 0.1234568");
    }
    Rig e("Number Slider");
    Setup(e, 0, 100, 41.5, false, 1, -1);
    e.Solve();
    std::unique_ptr<Rig> ea = e.Reload();
    Chk(ea->node && ea->node->slider_parity == 1 && ea->node->slider_decimals == -1 && ea->node->slider_max == 100 && ea->node->slider_value == 41.5, "an even slider reloads as an even slider with its limits and value");
    if (ea->node) { ea->Solve(); Chk(ea->Item(0).kind == Kind::Integer && ea->Num(0) == 42, "and gives the nearest even number, 42"); }
    Rig o("Number Slider");
    Setup(o, 0, 100, 41.5, false, 2, -1);
    o.Solve();
    std::unique_ptr<Rig> oa = o.Reload();
    Chk(oa->node && oa->node->slider_parity == 2, "an odd slider reloads as an odd slider");
    if (oa->node) { oa->Solve(); Chk(oa->Num(0) == 41, "and gives the nearest odd number, 41 (41.5 is 0.5 from 41 and 1.5 from 43)"); }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-6102 (rest of D8-GH-XFORM-0016) Rectangular Array: several geometries or a data tree in, and geometry that is not a point or a line.
// Clauses: (1) a list of two points (0,0,0) and (10,0,0) with Count X 2, Count Y 2, Count Z 1 and units (1,0,0), (0,1,0) gives ONE lattice per input item, one after the other in the output branch {0}: (0,0,0), (1,0,0), (0,1,0), (1,1,0), then (10,0,0), (11,0,0),
// (10,1,0), (11,1,0) (i fastest); (2) a tree with the branches {0}[P (0,0,0)] and {1}[Q (0,5,0), R (0,7,0)], Count X 2, Count Y 1, unit X (3,0,0): the output keeps the paths: {0} holds P and P + (3,0,0), {1} holds Q, Q + (3,0,0), R, R + (3,0,0) in that order;
// (3) other kinds: a text keeps its text in every copy (3 copies of "hi"), a number 4.5 and a colour are repeated unchanged, a vector (1,2,3) is not moved by the lattice (3 copies of (1,2,3)), a plane with origin (0,0,1) moves its origin to (0,0,1), (5,0,1), (10,0,1)
// with its axes kept, a circle of radius 1 about the origin starts at (1,0,0), (6,0,0), (11,0,0) with unit X (5,0,0) and Count X 3, a cube mesh has vertex box [0,1] x [0,1] x [0,1], [5,6] x ..., [10,11] x ... for the same lattice; (3b) a 2 x 2 x 2 lattice with slanted units (1,0,1/2), (0,2,1/4), (1/8,1/4,4) puts the copies at i UnitX + j UnitY + k UnitZ (i fastest), Count X 1 with Count Y 2 gives two copies, 100 x 100 x 1 gives 10000 copies while 100 x 100 x 2 and 101 in one direction are flagged with no output; (4) a count of 0 in any direction gives no items;
// (5) the same after .dflow save and load; exact for points, 1e-9 for the circle, 1e-6 for the mesh.
D8_EXTRA_TEST(Sq17FlowRectangularArrayCopiesEveryInputAndKind) {
  Chk(InPalette("Rectangular Array", "Transform", "Array"), "Rectangular Array is in the palette under Transform > Array");
  {
    Rig r("Rectangular Array");
    if (!r.node) { Chk(false, "Rectangular Array can be added to a graph"); return; }
    r.FeedList(0, {P(0, 0, 0), P(10, 0, 0)});
    r.Set(1, V(1, 0, 0)); r.Set(2, V(0, 1, 0)); r.Set(3, V(0, 0, 1)); r.Set(4, I(2)); r.Set(5, I(2)); r.Set(6, I(1));
    BothWays(r, "Rectangular Array of two points", [&](Rig& x, const std::string& what) {
      Chk(Dump(x.Out(0)) == "{0}[{0, 0, 0},{1, 0, 0},{0, 1, 0},{1, 1, 0},{10, 0, 0},{11, 0, 0},{10, 1, 0},{11, 1, 0}]", what + ": one branch {0} with two 2 x 2 lattices, the second after the first (got " + Dump(x.Out(0)) + ")");
    });
  }
  {
    Rig r("Rectangular Array");
    Tree t;
    t.Add(P(0, 0, 0), {0}); t.Add(P(0, 5, 0), {1}); t.Add(P(0, 7, 0), {1});
    r.Feed(0, t);
    r.Set(1, V(3, 0, 0)); r.Set(4, I(2)); r.Set(5, I(1)); r.Set(6, I(1));
    BothWays(r, "Rectangular Array of a tree", [&](Rig& x, const std::string& what) {
      Chk(Dump(x.Out(0)) == "{0}[{0, 0, 0},{3, 0, 0}];{1}[{0, 5, 0},{3, 5, 0},{0, 7, 0},{3, 7, 0}]", what + ": the paths {0} and {1} are kept (got " + Dump(x.Out(0)) + ")");
    });
  }
  {
    Rig r("Rectangular Array");
    r.FeedList(0, {T("hi")});
    r.Set(4, I(3)); r.Set(5, I(1)); r.Set(6, I(1));
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    Chk(v.size() == 3 && v[0].kind == Kind::Text && v[0].text == "hi" && v[1].text == "hi" && v[2].text == "hi", "text: three copies of \"hi\"");
    Rig n("Rectangular Array");
    n.FeedList(0, {N(4.5), Value::ColourV(Colour{0.25f, 0.5f, 0.75f, 1.f})});
    n.Set(4, I(2)); n.Set(5, I(1)); n.Set(6, I(1));
    n.Solve();
    const std::vector<Value> w = n.Items(0);
    Chk(w.size() == 4 && w[0].kind == Kind::Number && w[0].num == 4.5 && w[1].num == 4.5 && w[2].kind == Kind::Colour && w[2].colour.r == 0.25f && w[3].colour.g == 0.5f && w[3].colour.b == 0.75f, "a number and a colour: two unchanged copies of each");
    Rig vv("Rectangular Array");
    vv.FeedList(0, {V(1, 2, 3)});
    vv.Set(1, V(5, 0, 0)); vv.Set(4, I(3)); vv.Set(5, I(1)); vv.Set(6, I(1));
    vv.Solve();
    const std::vector<Value> vs = vv.Items(0);
    Chk(vs.size() == 3 && vs[0].kind == Kind::Vector && vs[1].point.x == 1 && vs[2].point.x == 1 && vs[2].point.y == 2 && vs[2].point.z == 3, "a vector is not moved: three copies of (1,2,3)");
  }
  {
    Plane pl; pl.origin = Point3d(0, 0, 1);
    Rig r("Rectangular Array");
    r.FeedList(0, {Value::PlaneV(pl)});
    r.Set(1, V(5, 0, 0)); r.Set(4, I(3)); r.Set(5, I(1)); r.Set(6, I(1));
    BothWays(r, "Rectangular Array of a plane", [&](Rig& x, const std::string& what) {
      const std::vector<Value> v = x.Items(0);
      Chk(v.size() == 3, what + ": three copies");
      for (size_t i = 0; i < v.size() && i < 3; ++i)
        Chk(v[i].kind == Kind::Plane && Near(v[i].plane.origin.x, 5.0 * static_cast<double>(i), 0) && v[i].plane.origin.y == 0 && v[i].plane.origin.z == 1 && v[i].plane.x.x == 1 && v[i].plane.y.y == 1, what + ": copy " + std::to_string(i) + " has origin (" + std::to_string(5 * i) + ",0,1) and its axes kept");
    });
    ON_Circle circ(ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0)), 1.0);
    ON_NurbsCurve cn;
    circ.GetNurbForm(cn);
    dino8::kernel::NurbsCurve ck;
    ck.raw() = cn;
    Rig c("Rectangular Array");
    c.FeedList(0, {Value::Curve(ck)});
    c.Set(1, V(5, 0, 0)); c.Set(4, I(3)); c.Set(5, I(1)); c.Set(6, I(1));
    c.Solve();
    const std::vector<Value> cs = c.Items(0);
    bool ok = cs.size() == 3;
    for (size_t i = 0; ok && i < 3; ++i) { const Point3d s = cs[i].curve->PointAt(cs[i].curve->Domain().min); ok = Near(s.x, 1.0 + 5.0 * static_cast<double>(i), 1e-9) && Near(s.y, 0, 1e-9) && Near(s.z, 0, 1e-9); }
    Chk(ok, "a circle of radius 1 about the origin: the copies start at (1,0,0), (6,0,0), (11,0,0)");
  }
  {
    Rig m("Rectangular Array");
    m.FeedList(0, {Value::MeshV(UnitCubeMesh())});
    m.Set(1, V(5, 0, 0)); m.Set(4, I(3)); m.Set(5, I(1)); m.Set(6, I(1));
    m.Solve();
    const std::vector<Value> ms = m.Items(0);
    bool ok = ms.size() == 3;
    for (size_t i = 0; ok && i < 3; ++i) {
      if (!ms[i].mesh) { ok = false; break; }
      double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
      const ON_Mesh& rm = ms[i].mesh->raw();
      for (int k = 0; k < rm.VertexCount(); ++k) { x0 = std::min(x0, static_cast<double>(rm.m_V[k].x)); x1 = std::max(x1, static_cast<double>(rm.m_V[k].x)); y0 = std::min(y0, static_cast<double>(rm.m_V[k].y)); y1 = std::max(y1, static_cast<double>(rm.m_V[k].y)); }
      ok = Near(x0, 5.0 * static_cast<double>(i), 1e-6) && Near(x1, 5.0 * static_cast<double>(i) + 1, 1e-6) && Near(y0, 0, 1e-6) && Near(y1, 1, 1e-6);
    }
    Chk(ok, "a cube mesh: three copies with vertex boxes x in [0,1], [5,6], [10,11] and y in [0,1]");
  }
  {
    // a full 3D lattice with slanted units: copy (i, j, k) is moved by i UnitX + j UnitY + k UnitZ, i running fastest
    Rig r("Rectangular Array");
    r.FeedList(0, {P(0, 0, 0)});
    r.Set(1, V(1, 0, 0.5)); r.Set(2, V(0, 2, 0.25)); r.Set(3, V(0.125, 0.25, 4)); r.Set(4, I(2)); r.Set(5, I(2)); r.Set(6, I(2));
    BothWays(r, "Rectangular Array 2 x 2 x 2", [&](Rig& x, const std::string& what) {
      const double w[8][3] = {{0, 0, 0}, {1, 0, 0.5}, {0, 2, 0.25}, {1, 2, 0.75}, {0.125, 0.25, 4}, {1.125, 0.25, 4.5}, {0.125, 2.25, 4.25}, {1.125, 2.25, 4.75}};
      const std::vector<Value> v = x.Items(0);
      Chk(v.size() == 8, what + ": eight copies");
      for (size_t i = 0; i < v.size() && i < 8; ++i) Chk(PointIs(v[i], w[i][0], w[i][1], w[i][2], 0), what + ": copy " + std::to_string(i) + " is at (" + Join({w[i][0], w[i][1], w[i][2]}) + ")");
    });
    // a single column: Count X 1 still gives its copies
    Rig c("Rectangular Array");
    c.FeedList(0, {P(5, 5, 5)});
    c.Set(1, V(1, 0, 0)); c.Set(2, V(0, 3, 0)); c.Set(4, I(1)); c.Set(5, I(2)); c.Set(6, I(1));
    c.Solve();
    const std::vector<Value> cv = c.Items(0);
    Chk(cv.size() == 2 && PointIs(cv[0], 5, 5, 5, 0) && PointIs(cv[1], 5, 8, 5, 0), "Count X 1, Count Y 2: two copies, at (5,5,5) and (5,8,5)");
    // the limits: 100 per direction and 10000 in all
    Rig big("Rectangular Array");
    big.FeedList(0, {P(0, 0, 0)});
    big.Set(4, I(100)); big.Set(5, I(100)); big.Set(6, I(1));
    big.Solve();
    Chk(big.node->error.empty() && big.Items(0).size() == 10000, "100 x 100 x 1 is allowed: 10000 copies");
    Rig tm("Rectangular Array");
    tm.FeedList(0, {P(0, 0, 0)});
    tm.Set(4, I(100)); tm.Set(5, I(100)); tm.Set(6, I(2));
    tm.Solve();
    Chk(Flagged(tm), "100 x 100 x 2 (20000 copies) is flagged, no output");
    Rig tx("Rectangular Array");
    tx.FeedList(0, {P(0, 0, 0)});
    tx.Set(4, I(101)); tx.Set(5, I(1)); tx.Set(6, I(1));
    tx.Solve();
    Chk(Flagged(tx), "101 in one direction is flagged, no output");
  }
  {
    Rig z("Rectangular Array");
    z.FeedList(0, {P(1, 1, 1)});
    z.Set(4, I(0)); z.Set(5, I(2)); z.Set(6, I(1));
    z.Solve();
    Chk(z.Items(0).empty(), "Count X 0 gives no items");
    Rig y("Rectangular Array");
    y.FeedList(0, {P(1, 1, 1)});
    y.Set(4, I(2)); y.Set(5, I(0)); y.Set(6, I(1));
    y.Solve();
    Chk(y.Items(0).empty(), "Count Y 0 gives no items");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
