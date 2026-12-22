// Squad "flow", wave 27, data and text components: Reroute, Rotation to Quaternion, Text Fragment, Stream Gate and Split Tree.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a hand-listed tree,
// a hand-counted text, or a rotation matrix worked out in the test; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }
const double kNaN = std::nan("");
const double kInf = 1.0 / 0.0 * 1.0;
const double kPi = 3.14159265358979323846;

// ---------------------------------------------------------------------------------------------------------------------
// Reroute. Clauses: (1) one input Input and one output Output, both any kind, in Blender Geometry > Layout; (2) every item comes out exactly as it went in: same kind, same value, same branch path and order: a tree with the branches {0}, {1;0} and {2} holding a number, an integer, a boolean, a text,
// a point, a vector and a curve comes out as the same text dump with the kinds in the same order, and the curve is the very same shared object; (3) an empty input gives an empty output without an error; (4) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowRerouteKeepsEveryItem) {
  Chk(InPalette("Reroute", "Blender Geometry", "Layout"), "Reroute is in the palette under Blender Geometry > Layout");
  Chk(Palette("Reroute") && PortSignature(Palette("Reroute")->inputs) == "Input:Any:tree" && PortSignature(Palette("Reroute")->outputs) == "Output:Any:item", "Reroute: ports");
  dino8::kernel::NurbsCurve crv = dino8::flow::bl::PolyCurve({Point3d(0, 0, 0), Point3d(1, 2, 3)}, false);
  const Value curve = Value::Curve(crv);
  Tree t;
  t.Add(N(2.5), {0});
  t.Add(I(7), {0});
  t.Add(B(true), {0});
  t.Add(T("hello"), {1, 0});
  t.Add(P(1, -2, 3), {1, 0});
  t.Add(V(0.5, 0.25, -8), {2});
  t.Add(curve, {2});
  t.Add(N(-1), {2});
  Rig r("Reroute");
  r.Feed(0, t);
  BothWays(r, "Reroute", [&](Rig& x, const std::string& what) {
    const Tree& o = x.Out(0);
    Chk(x.node->error.empty() && o.branches.size() == 3 && Dump(o) == Dump(t), what + ": the same tree (got " + Dump(o) + ")");
    if (o.branches.size() != 3) return;
    const Kind want0[3] = {Kind::Number, Kind::Integer, Kind::Boolean}, want1[2] = {Kind::Text, Kind::Point}, want2[3] = {Kind::Vector, Kind::Curve, Kind::Number};
    bool kinds = o.branches[0].items.size() == 3 && o.branches[1].items.size() == 2 && o.branches[2].items.size() == 3;
    for (size_t i = 0; kinds && i < 3; ++i) kinds = o.branches[0].items[i].kind == want0[i] && o.branches[2].items[i].kind == want2[i];
    for (size_t i = 0; kinds && i < 2; ++i) kinds = o.branches[1].items[i].kind == want1[i];
    Chk(kinds, what + ": every kind is kept");
    Chk(kinds && o.branches[2].items[1].curve.get() == curve.curve.get(), what + ": the curve is the same object");
    Chk(kinds && o.branches[0].items[0].num == 2.5 && o.branches[0].items[1].num == 7 && o.branches[0].items[2].num == 1 && o.branches[1].items[0].text == "hello" && PointIs(o.branches[1].items[1], 1, -2, 3, 0) &&
            o.branches[2].items[0].point.x == 0.5 && o.branches[2].items[0].point.y == 0.25 && o.branches[2].items[0].point.z == -8 && o.branches[2].items[2].num == -1,
        what + ": every value is kept exactly");
    Chk(kinds && o.branches[0].path == std::vector<int>({0}) && o.branches[1].path == std::vector<int>({1, 0}) && o.branches[2].path == std::vector<int>({2}), what + ": the paths are kept");
  });
  Rig e("Reroute");
  e.Solve();
  Chk(e.node->error.empty() && e.Out(0).ItemCount() == 0, "Reroute: nothing in, nothing out, no error");
}

// ---------------------------------------------------------------------------------------------------------------------
// Rotation to Quaternion. Clauses: (1) input Rotation (vector of angles in radians about X, Y, Z; default 0,0,0), outputs W, X, Y, Z (numbers), in Blender Geometry > Utilities; (2) the Euler rotation applies X first, then Y, then Z: the quaternion rotates a vector exactly as the matrix Rz Ry Rx does (a separate matrix
// product written in the test, 3 vectors x 14 angle triples including every order of 90, 30, 60 degrees, so a swapped order shows), and it has unit length; (3) hand-worked values (half angles 45 degrees, c = s = sqrt 2 / 2): about X by 90 degrees (c, s, 0, 0), about Y (c, 0, s, 0), about Z (c, 0, 0, s), about Z by -90 (c, 0, 0, -s), by pi about X
// (0, 1, 0, 0), Y (0, 0, 1, 0), Z (0, 0, 0, 1); X by 90 then Y by 90 is (0.5, 0.5, 0.5, -0.5) (the product qy qx: w = c c, x = c s, y = s c, z = -s s with the half-angle products 1/2); the identity for no rotation; the sign is not normalised: a turn of 2 pi about X gives (-1, ~0, 0, 0);
// (3b) a point is read as the vector of angles; (4) text, a number, NaN and infinite angles are flagged with no output; (5) after .dflow save and load.
struct Q4 { double w, x, y, z; };
Q4 QMul(const Q4& a, const Q4& b) {
  return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
// v rotated by the unit quaternion q: q (0,v) q*.
void RotateByQ(const Q4& q, const double v[3], double out[3]) {
  const Q4 p = QMul(QMul(q, {0, v[0], v[1], v[2]}), {q.w, -q.x, -q.y, -q.z});
  out[0] = p.x; out[1] = p.y; out[2] = p.z;
}
// v rotated by Rz(c) Ry(b) Rx(a) with the usual right-handed matrices.
void RotateByMatrices(double a, double b, double c, const double v[3], double out[3]) {
  const double x1 = v[0], y1 = std::cos(a) * v[1] - std::sin(a) * v[2], z1 = std::sin(a) * v[1] + std::cos(a) * v[2];  // about X
  const double x2 = std::cos(b) * x1 + std::sin(b) * z1, y2 = y1, z2 = -std::sin(b) * x1 + std::cos(b) * z1;           // about Y
  out[0] = std::cos(c) * x2 - std::sin(c) * y2; out[1] = std::sin(c) * x2 + std::cos(c) * y2; out[2] = z2;              // about Z
}
D8_EXTRA_TEST(Sq27FlowRotationToQuaternionEulerXyz) {
  Chk(InPalette("Rotation to Quaternion", "Blender Geometry", "Utilities"), "Rotation to Quaternion is in the palette under Blender Geometry > Utilities");
  Chk(Palette("Rotation to Quaternion") && PortSignature(Palette("Rotation to Quaternion")->inputs) == "Rotation:Vector:item" && PortSignature(Palette("Rotation to Quaternion")->outputs) == "W:Number:item, X:Number:item, Y:Number:item, Z:Number:item",
      "Rotation to Quaternion: ports in order");
  auto run = [&](double a, double b, double c) {
    auto r = std::make_unique<Rig>("Rotation to Quaternion");
    r->FeedList(0, {V(a, b, c)});
    return r;
  };
  const double d90 = kPi / 2, d30 = kPi / 6, d60 = kPi / 3, h = std::sqrt(0.5);
  {  // against the matrices
    const double ang[][3] = {{d90, 0, 0}, {0, d90, 0}, {0, 0, d90}, {d90, d90, 0}, {d90, 0, d90}, {0, d90, d90}, {d90, d30, d60}, {d90, d60, d30}, {d30, d90, d60}, {d30, d60, d90}, {d60, d90, d30}, {d60, d30, d90}, {-0.7, 1.9, 2.6}, {3.0, -2.0, 0.4}};
    const double axes[3][3] = {{1, 0, 0}, {0, 1, 0}, {0.3, -0.5, 0.8}};
    for (const auto& a : ang) {
      auto r = run(a[0], a[1], a[2]);
      BothWays(*r, "Rotation to Quaternion (" + F(a[0]) + "," + F(a[1]) + "," + F(a[2]) + ")", [&](Rig& x, const std::string& what) {
        const Q4 q = {x.Num(0), x.Num(1), x.Num(2), x.Num(3)};
        bool ok = x.node->error.empty() && Near(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z, 1.0, 1e-12);
        Chk(ok, what + ": unit length");
        for (const auto& v : axes) {
          double want[3], got[3];
          RotateByMatrices(a[0], a[1], a[2], v, want);
          RotateByQ(q, v, got);
          ok = ok && Near(got[0], want[0], 1e-12) && Near(got[1], want[1], 1e-12) && Near(got[2], want[2], 1e-12);
        }
        Chk(ok, what + ": rotates like Rz Ry Rx");
      });
    }
  }
  struct Hand { double a, b, c; Q4 q; };
  const Hand hands[] = {{0, 0, 0, {1, 0, 0, 0}},        {d90, 0, 0, {h, h, 0, 0}},   {0, d90, 0, {h, 0, h, 0}},  {0, 0, d90, {h, 0, 0, h}},  {0, 0, -d90, {h, 0, 0, -h}}, {kPi, 0, 0, {0, 1, 0, 0}}, {0, kPi, 0, {0, 0, 1, 0}},
                        {0, 0, kPi, {0, 0, 0, 1}},   {d90, d90, 0, {0.5, 0.5, 0.5, -0.5}}, {2 * kPi, 0, 0, {-1, 0, 0, 0}}};
  for (const Hand& hd : hands) {
    auto r = run(hd.a, hd.b, hd.c);
    BothWays(*r, "Rotation to Quaternion hand case (" + F(hd.a) + "," + F(hd.b) + "," + F(hd.c) + ")", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && Near(x.Num(0), hd.q.w, 1e-12) && Near(x.Num(1), hd.q.x, 1e-12) && Near(x.Num(2), hd.q.y, 1e-12) && Near(x.Num(3), hd.q.z, 1e-12),
          what + ": (" + F(hd.q.w) + "," + F(hd.q.x) + "," + F(hd.q.y) + "," + F(hd.q.z) + ") (got " + F(x.Num(0)) + "," + F(x.Num(1)) + "," + F(x.Num(2)) + "," + F(x.Num(3)) + ")");
    });
  }
  {
    Rig d("Rotation to Quaternion");
    d.Solve();
    Chk(d.node->error.empty() && Near(d.Num(0), 1, 1e-15) && Near(d.Num(1), 0, 1e-15) && Near(d.Num(2), 0, 1e-15) && Near(d.Num(3), 0, 1e-15), "Rotation to Quaternion: the default rotation is the identity");
    Rig p("Rotation to Quaternion");
    p.FeedList(0, {P(d90, 0, 0)});
    p.Solve();
    Chk(p.node->error.empty() && Near(p.Num(0), h, 1e-12) && Near(p.Num(1), h, 1e-12), "Rotation to Quaternion: a point is read as the vector of angles");
  }
  {
    const double bad[][3] = {{kNaN, 0, 0}, {0, kInf, 0}, {0, 0, -kInf}};
    for (const auto& b : bad) {
      auto r = run(b[0], b[1], b[2]);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0 && r->Out(3).ItemCount() == 0, "Rotation to Quaternion refuses a non-finite angle");
    }
    Rig t("Rotation to Quaternion");
    t.FeedList(0, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Rotation to Quaternion refuses text");
    Rig n("Rotation to Quaternion");
    n.FeedList(0, {N(1.5)});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "Rotation to Quaternion refuses a number");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Text Fragment. Clauses: (1) ports Text (default empty), Start (default 0), Length (default 1) in; Fragment out; in Sets > Text; (2) the Length characters from index Start (0 is the first character): "Hello, World" (12 characters) gives (0,5) "Hello", (7,5) "World", (5,2) ", ", (11,1) "d", (0,12) the whole text, (3,0) "" and (0,0) "";
// (3) a fragment that runs past the end is cut there: (7,100) "World", and Start 12 (the number of characters) gives "" for any Length; (4) a character is a Unicode character of the UTF-8 text: "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80z" (a, e-acute 2 bytes, euro 3 bytes, grinning face 4 bytes, z: 5 characters) gives (1,3) the three middle characters, (3,1) the 4-byte one,
// (4,1) "z", (0,2) "a" and e-acute, (5,1) "", (2,100) "euro, face, z"; (5) defaults: Start 0 and Length 1 give the first character; an empty text gives ""; (6) Start -1, Start beyond the number of characters (13 for 12), a negative Length, a fractional or NaN Start or Length, and a text input that is not text are flagged with no output; (7) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowTextFragmentStartLength) {
  Chk(InPalette("Text Fragment", "Sets", "Text"), "Text Fragment is in the palette under Sets > Text");
  Chk(Palette("Text Fragment") && PortSignature(Palette("Text Fragment")->inputs) == "Text:Text:item, Start:Integer:item, Length:Integer:item" && PortSignature(Palette("Text Fragment")->outputs) == "Fragment:Text:item", "Text Fragment: ports in order");
  const std::string hello = "Hello, World";
  const std::string uni = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80z";
  struct Case { const std::string* s; double start, len; std::string want; };
  const Case cases[] = {{&hello, 0, 5, "Hello"},   {&hello, 7, 5, "World"},   {&hello, 5, 2, ", "},     {&hello, 11, 1, "d"},    {&hello, 0, 12, hello}, {&hello, 3, 0, ""},   {&hello, 0, 0, ""},        {&hello, 7, 100, "World"},
                        {&hello, 12, 3, ""},       {&hello, 12, 0, ""},       {&hello, 10, 2, "ld"},   {&hello, 1, 1, "e"},
                        {&uni, 1, 3, "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80"}, {&uni, 3, 1, "\xF0\x9F\x98\x80"}, {&uni, 4, 1, "z"}, {&uni, 0, 2, "a\xC3\xA9"}, {&uni, 5, 1, ""}, {&uni, 2, 100, "\xE2\x82\xAC\xF0\x9F\x98\x80z"}, {&uni, 0, 5, uni}};
  for (const Case& cs : cases) {
    Rig r("Text Fragment");
    r.FeedList(0, {T(*cs.s)});
    r.FeedNums(1, {cs.start});
    r.FeedNums(2, {cs.len});
    BothWays(r, "Text Fragment (" + F(cs.start) + "," + F(cs.len) + ") of a " + std::to_string(cs.s->size()) + " byte text", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.Item(0).kind == Kind::Text && x.Item(0).text == cs.want, what + ": expected " + std::to_string(cs.want.size()) + " bytes (got " + std::to_string(x.Item(0).text.size()) + ")");
    });
  }
  {
    Rig d("Text Fragment");
    d.FeedList(0, {T("xyz")});
    d.Solve();
    Chk(d.node->error.empty() && d.Item(0).kind == Kind::Text && d.Item(0).text == "x", "Text Fragment: the defaults Start 0 and Length 1 give the first character");
    Rig e("Text Fragment");
    e.Solve();
    Chk(e.node->error.empty() && e.Item(0).kind == Kind::Text && e.Item(0).text.empty(), "Text Fragment: the default empty text gives an empty fragment");
    Rig s("Text Fragment");
    s.FeedList(0, {T("xyz")});
    s.Set(1, I(2));
    s.Solve();
    Chk(s.node->error.empty() && s.Item(0).text == "z", "Text Fragment: Start 2 with the default Length 1 gives the third character");
  }
  {
    struct Bad { double start, len; const char* name; };
    const Bad bad[] = {{-1, 1, "Start -1"}, {13, 1, "Start 13 of 12 characters"}, {0, -1, "Length -1"}, {1.5, 1, "Start 1.5"}, {0, 2.5, "Length 2.5"}, {kNaN, 1, "NaN Start"}, {0, kNaN, "NaN Length"}, {kInf, 1, "infinite Start"}, {0, kInf, "infinite Length"}};
    for (const Bad& b : bad) {
      Rig r("Text Fragment");
      r.FeedList(0, {T(hello)});
      r.FeedNums(1, {b.start});
      r.FeedNums(2, {b.len});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, std::string("Text Fragment refuses ") + b.name);
    }
    Rig t("Text Fragment");
    t.FeedList(0, {N(5)});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Text Fragment refuses a number as the text");
    Rig q("Text Fragment");
    q.FeedList(0, {T("abc")});
    q.FeedList(1, {T("x")});
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, "Text Fragment refuses text as Start");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Stream Gate. Clauses: (1) ports Stream (tree) and Gate (integer, default 0) in; four outputs Out 0 to Out 3, in Sets > Tree; (2) Gate g (0, 1, 2, 3) sends the whole stream to Out g with branch paths and item order unchanged ({0}[a,b];{1;0}[c];{2}[d] stays as it is) and leaves the other three outputs empty;
// (3) the default Gate is 0; (4) an empty stream gives four empty outputs without error; (5) a Gate of 4, -1, 1.5, NaN or text is flagged and gives no output on any port; (6) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowStreamGateRoutesTheWholeStream) {
  Chk(InPalette("Stream Gate", "Sets", "Tree"), "Stream Gate is in the palette under Sets > Tree");
  Chk(Palette("Stream Gate") && PortSignature(Palette("Stream Gate")->inputs) == "Stream:Any:tree, Gate:Integer:item" && PortSignature(Palette("Stream Gate")->outputs) == "Out 0:Any:item, Out 1:Any:item, Out 2:Any:item, Out 3:Any:item", "Stream Gate: ports in order");
  Tree t;
  t.Add(T("a"), {0});
  t.Add(T("b"), {0});
  t.Add(T("c"), {1, 0});
  t.Add(N(4), {2});
  const std::string want = "{0}[a,b];{1;0}[c];{2}[4]";
  for (int g = 0; g < 4; ++g) {
    Rig r("Stream Gate");
    r.Feed(0, t);
    r.FeedList(1, {I(g)});
    BothWays(r, "Stream Gate gate " + std::to_string(g), [&](Rig& x, const std::string& what) {
      bool ok = x.node->error.empty();
      for (int p = 0; p < 4; ++p) ok = ok && (p == g ? Dump(x.Out(p)) == want : x.Out(p).ItemCount() == 0);
      Chk(ok, what + ": the whole stream on Out " + std::to_string(g) + " only (got " + Dump(x.Out(g)) + ")");
    });
  }
  {
    Rig d("Stream Gate");
    d.Feed(0, t);
    d.Solve();
    Chk(d.node->error.empty() && Dump(d.Out(0)) == want && d.Out(1).ItemCount() == 0 && d.Out(2).ItemCount() == 0 && d.Out(3).ItemCount() == 0, "Stream Gate: the default Gate is 0");
    Rig e("Stream Gate");
    e.FeedList(1, {I(2)});
    e.Solve();
    Chk(e.node->error.empty() && e.Out(0).ItemCount() == 0 && e.Out(1).ItemCount() == 0 && e.Out(2).ItemCount() == 0 && e.Out(3).ItemCount() == 0, "Stream Gate: an empty stream gives empty outputs and no error");
  }
  {
    const double bad[] = {4, -1, 1.5, kNaN, kInf};
    for (double g : bad) {
      Rig r("Stream Gate");
      r.Feed(0, t);
      r.FeedNums(1, {g});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0 && r.Out(2).ItemCount() == 0 && r.Out(3).ItemCount() == 0, "Stream Gate refuses the Gate " + F(g));
    }
    Rig q("Stream Gate");
    q.Feed(0, t);
    q.FeedList(1, {T("abc")});
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, "Stream Gate refuses text as Gate");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Split Tree. Clauses: (1) ports Tree and Mask (text, default {**}) in; outputs Positive and Negative, in Sets > Tree; (2) a mask is {e0;e1;...} with one element per path index: a whole number matches that index, * matches any one index and ** any run of indices (none included); the whole path must fit; blanks around elements are ignored;
// (3) Positive gets the branches that fit with paths and items unchanged and Negative all the others; for the tree with the branches {0}[a], {1}[b], {0;0}[c], {0;1}[d], {1;0}[e], {1;1;1}[f], {2;0;5}[g], {9;19}[h] (hand-checked against each mask): {0} -> a; {*} -> a, b; {0;*} -> c, d; {*;0} -> c, e; {1;1;1} -> f; {**} -> everything (a to h);
// {**;1} -> b, d, f; {1;**} -> b, e, f; {*;**;5} -> g; {0;**;1} -> d; {**;0;**} -> a, c, d, e, g; {**;**} everything; {*;*;*} -> f, g; {*;*} -> c, d, e, h; {9;19} -> h; {9;*} -> h; {*;19} -> h; {19;9} -> nothing (index 19 is not 9); with blanks "{ 0 ; * }" -> c, d; (4) the default mask {**} puts everything into Positive; (5) a mask without braces, {} , {0;}, {;0}, {0;;1}, {-1}, {a}, {1.5}, {0 1}, {***}, {*x} or a number is flagged with no output;
// (6) an empty tree gives two empty outputs without error; (7) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowSplitTreeByPathMask) {
  Chk(InPalette("Split Tree", "Sets", "Tree"), "Split Tree is in the palette under Sets > Tree");
  Chk(Palette("Split Tree") && PortSignature(Palette("Split Tree")->inputs) == "Tree:Any:tree, Mask:Text:item" && PortSignature(Palette("Split Tree")->outputs) == "Positive:Any:item, Negative:Any:item", "Split Tree: ports in order");
  struct Br { std::vector<int> path; const char* item; };
  const Br branches[] = {{{0}, "a"}, {{1}, "b"}, {{0, 0}, "c"}, {{0, 1}, "d"}, {{1, 0}, "e"}, {{1, 1, 1}, "f"}, {{2, 0, 5}, "g"}, {{9, 19}, "h"}};
  Tree t;
  for (const Br& b : branches) t.Add(T(b.item), b.path);
  struct Case { const char* mask; std::string hit; };  // the items that fit, in tree order
  const Case cases[] = {{"{0}", "a"},        {"{*}", "ab"},       {"{0;*}", "cd"},   {"{*;0}", "ce"},   {"{1;1;1}", "f"},   {"{**}", "abcdefgh"},    {"{**;1}", "bdf"},  {"{1;**}", "bef"},  {"{*;**;5}", "g"},
                        {"{0;**;1}", "d"}, {"{**;**}", "abcdefgh"}, {"{*;*;*}", "fg"}, {"{*;*}", "cdeh"},   {"{ 0 ; * }", "cd"}, {"{5}", ""},          {"{3;**}", ""},    {"{**;7}", ""},    {"{0;0;0;0}", ""}, {"  {1;*}  ", "e"}, {"{**;0;**}", "acdeg"}, {"{9;19}", "h"}, {"{9;*}", "h"}, {"{*;19}", "h"}, {"{19;9}", ""}};
  auto expect = [&](const std::string& items, bool positive) {
    std::string s;
    for (const Br& b : branches) {
      const bool in = items.find(b.item[0]) != std::string::npos;
      if (in != positive) continue;
      s += (s.empty() ? "" : ";") + PathString(b.path) + "[" + b.item + "]";
    }
    return s;
  };
  for (const Case& cs : cases) {
    Rig r("Split Tree");
    r.Feed(0, t);
    r.FeedList(1, {T(cs.mask)});
    BothWays(r, std::string("Split Tree mask ") + cs.mask, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && Dump(x.Out(0)) == expect(cs.hit, true) && Dump(x.Out(1)) == expect(cs.hit, false), what + ": positive " + expect(cs.hit, true) + " (got " + Dump(x.Out(0)) + "), negative " + expect(cs.hit, false) + " (got " + Dump(x.Out(1)) + ")");
    });
  }
  {
    Rig d("Split Tree");
    d.Feed(0, t);
    d.Solve();
    Chk(d.node->error.empty() && Dump(d.Out(0)) == expect("abcdefgh", true) && d.Out(1).ItemCount() == 0, "Split Tree: the default mask {**} puts every branch into Positive");
    Rig e("Split Tree");
    e.FeedList(1, {T("{0}")});
    e.Solve();
    Chk(e.node->error.empty() && e.Out(0).ItemCount() == 0 && e.Out(1).ItemCount() == 0, "Split Tree: an empty tree gives empty outputs and no error");
  }
  {
    const char* bad[] = {"0;1", "{}", "{0;}", "{;0}", "{0;;1}", "{-1}", "{a}", "{1.5}", "{0 1}", "{***}", "{*x}", "", "{0", "0}", "{ }"};
    for (const char* m : bad) {
      Rig r("Split Tree");
      r.Feed(0, t);
      r.FeedList(1, {T(m)});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, std::string("Split Tree refuses the mask '") + m + "'");
    }
    Rig n("Split Tree");
    n.Feed(0, t);
    n.FeedList(1, {N(5)});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0 && n.Out(1).ItemCount() == 0, "Split Tree refuses a number as the mask");
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
