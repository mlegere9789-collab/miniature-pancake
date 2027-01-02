// Squad "flow", wave 13: Angle with a plane (signed angle), the order of parameter modifiers (reverse, flatten, graft, simplify) and
// their persistence in .dflow, and the textual path format. Expected values are closed forms and hand-worked tables written in the test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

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

const double kTwoPi = 6.283185307179586476925286766559;
const double kPiV = 3.14159265358979323846;

// The letters of the modifiers that are on, in the fixed order R F G S.
std::string Letters(const std::string& mods) {
  std::string l;
  for (char c : std::string("RFGS")) if (mods.find(c) != std::string::npos) l += c;
  return l;
}

Value PlaneOf(double ox, double oy, double oz, Vector3d x, Vector3d y) {
  Plane p;
  p.origin = Point3d(ox, oy, oz);
  p.x = x;
  p.y = y;
  return Value::PlaneV(p);
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0010 Angle between vectors, optional Plane input (signed angle).
// Clauses: (1) with a plane the vectors are projected onto it (the part along the normal x cross y is dropped) and the angle runs from A to B counter-clockwise seen from the normal's tip, in [0, 2 pi];
// (2) Reflex = 2 pi - Angle; (3) without a plane the result is unsigned in [0, pi] as before; (4) the length of the plane axes does not matter (only the direction of the normal);
// (5) a vector along the normal (nothing left after projecting), a zero vector and a plane with parallel axes are flagged with no output; (6) the plane survives the .dflow save.
// Oracle (hand-worked, XY plane, normal +Z): X to Y = pi/2, Y to X = 3 pi/2, X to X = 0, X to -X = pi, X to (1,-1,0) = 7 pi/4, X to (-1,1,0) = 3 pi/4, X to (-1,-1,0) = 5 pi/4, (1,1,0) to (-1,1,0) = pi/2;
// z components are ignored: (1,0,5) to (0,1,-3) = pi/2. Normal -Z (axes X and -Y): X to Y = 3 pi/2 (the sense of rotation reverses with the normal). Axes (2,0,0) and (0,3,0) give the same as unit axes.
// Tilted plane, x = (1,0,0), y = (0,s,s) with s = 1/sqrt 2, normal n = x cross y = (0,-s,s): world Y projects to (0, 1/2, 1/2): X to world Y = pi/2; the z axis projects to (0,1/2,1/2) too: world Z to X = 3 pi/2 (n . (Z' x X) = -s).
// An origin offset does not change vectors. Negative control: the unsigned angle of Y to X in the plane would be pi/2, the signed one is 3 pi/2.
D8_EXTRA_TEST(Sq13FlowAngleWithPlaneIsSigned) {
  Chk(InPalette("Angle", "Vector", "Vector"), "Angle is in the palette under Vector > Vector");
  Chk(Documented("Angle"), "Angle carries a description in the palette");
  const Value xy = PlaneOf(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0));
  const Value flipped = PlaneOf(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, -1, 0));
  const Value big = PlaneOf(7, -3, 2, Vector3d(2, 0, 0), Vector3d(0, 3, 0));
  const double s = 1.0 / std::sqrt(2.0);
  const Value tilted = PlaneOf(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, s, s));
  struct Row { const char* name; Value plane; Value a, b; double angle; };
  const Row rows[] = {
      {"X to Y", xy, V(1, 0, 0), V(0, 1, 0), kPiV / 2},
      {"Y to X", xy, V(0, 1, 0), V(1, 0, 0), 3 * kPiV / 2},
      {"X to X", xy, V(1, 0, 0), V(1, 0, 0), 0},
      {"X to -X", xy, V(1, 0, 0), V(-1, 0, 0), kPiV},
      {"X to (1,-1,0)", xy, V(1, 0, 0), V(1, -1, 0), 7 * kPiV / 4},
      {"X to (-1,1,0)", xy, V(1, 0, 0), V(-1, 1, 0), 3 * kPiV / 4},
      {"X to (-1,-1,0)", xy, V(1, 0, 0), V(-1, -1, 0), 5 * kPiV / 4},
      {"(1,1,0) to (-1,1,0)", xy, V(1, 1, 0), V(-1, 1, 0), kPiV / 2},
      {"z ignored", xy, V(1, 0, 5), V(0, 1, -3), kPiV / 2},
      {"lengths ignored", xy, V(100, 0, 0), V(0, 0.01, 0), kPiV / 2},
      {"flipped normal X to Y", flipped, V(1, 0, 0), V(0, 1, 0), 3 * kPiV / 2},
      {"flipped normal X to -Y", flipped, V(1, 0, 0), V(0, -1, 0), kPiV / 2},
      {"long axes", big, V(1, 0, 0), V(0, 1, 0), kPiV / 2},
      {"long axes Y to X", big, V(0, 1, 0), V(1, 0, 0), 3 * kPiV / 2},
      {"long axes X to (1,1,0)", big, V(1, 0, 0), V(1, 1, 0), kPiV / 4},
      {"long axes X to (-1,1,0)", big, V(1, 0, 0), V(-1, 1, 0), 3 * kPiV / 4},
      {"long axes (1,1,0) to X", big, V(1, 1, 0), V(1, 0, 0), 7 * kPiV / 4},
      {"almost along the normal", xy, V(2e-12, 0, 5), V(1, 0, 0), 0},
      {"tiny axis", PlaneOf(0, 0, 0, Vector3d(2e-12, 0, 0), Vector3d(0, 1, 0)), V(1, 0, 0), V(0, 1, 0), kPiV / 2},
      {"tiny vectors", xy, V(2e-12, 0, 0), V(0, 3e-12, 0), kPiV / 2},
      {"tilted X to world Y", tilted, V(1, 0, 0), V(0, 1, 0), kPiV / 2},
      {"tilted world Z to X", tilted, V(0, 0, 1), V(1, 0, 0), 3 * kPiV / 2},
  };
  for (const Row& w : rows) {
    Rig r("Angle");
    if (!r.node) { Chk(false, "Angle can be added to a graph"); return; }
    r.Set(0, w.a); r.Set(1, w.b); r.Set(2, w.plane);
    BothWays(r, std::string("Angle ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(Near(x.Num(0), w.angle, 1e-12), what + ": angle " + std::to_string(w.angle) + " (got " + std::to_string(x.Num(0)) + ")");
      Chk(Near(x.Num(1), kTwoPi - w.angle, 1e-12), what + ": reflex is 2 pi minus it (got " + std::to_string(x.Num(1)) + ")");
    });
  }
  // without a plane: unsigned, as before
  {
    Rig r("Angle");
    r.Set(0, V(0, 1, 0)); r.Set(1, V(1, 0, 0));
    r.Solve();
    Chk(Near(r.Num(0), kPiV / 2, 1e-12) && Near(r.Num(1), 3 * kPiV / 2, 1e-12), "negative control: without a plane Y to X is pi/2 (unsigned), reflex 3 pi/2");
    Rig q("Angle");
    q.Set(0, V(1, 0, 0)); q.Set(1, V(1, -1, 0));
    q.Solve();
    Chk(Near(q.Num(0), kPiV / 4, 1e-12), "without a plane X to (1,-1,0) is pi/4");
  }
  // flagged
  {
    Rig n("Angle");   // vector along the normal
    n.Set(0, V(0, 0, 2)); n.Set(1, V(1, 0, 0)); n.Set(2, xy);
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "a vector along the plane normal is flagged and gives no output");
    Rig m("Angle");
    m.Set(0, V(1, 0, 0)); m.Set(1, V(0, 0, -1)); m.Set(2, xy);
    m.Solve();
    Chk(!m.node->error.empty() && m.Out(0).ItemCount() == 0, "B along the plane normal is flagged too");
    Rig z("Angle");
    z.Set(0, V(0, 0, 0)); z.Set(1, V(1, 0, 0)); z.Set(2, xy);
    z.Solve();
    Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "a zero vector is flagged");
    // the thresholds are exact: a vector (or a projection, or a cross product of the axes) of exactly 1e-12 is too short, 2e-12 is not
    Rig e1("Angle"), e2("Angle"), e3("Angle"), e4("Angle"), e5("Angle");
    e1.Set(0, V(1e-12, 0, 0)); e1.Set(1, V(0, 1, 0)); e1.Set(2, xy);
    e2.Set(0, V(1, 0, 0)); e2.Set(1, V(0, 1e-12, 0)); e2.Set(2, xy);
    e3.Set(0, V(1e-12, 0, 5)); e3.Set(1, V(1, 0, 0)); e3.Set(2, xy);
    e4.Set(0, V(1, 0, 0)); e4.Set(1, V(0, 1, 0)); e4.Set(2, PlaneOf(0, 0, 0, Vector3d(1e-12, 0, 0), Vector3d(0, 1, 0)));
    e5.Set(0, V(1e-12, 0, 0)); e5.Set(1, V(0, 1, 0));
    for (Rig* x : {&e1, &e2, &e3, &e4, &e5}) x->Solve();
    Chk(!e1.node->error.empty() && !e2.node->error.empty(), "a vector of length exactly 1e-12 has no direction: flagged (A and B)");
    Chk(!e3.node->error.empty() && e3.Out(0).ItemCount() == 0, "a projection of exactly 1e-12 is too short: flagged");
    Chk(!e4.node->error.empty() && e4.Out(0).ItemCount() == 0, "axes with a cross product of exactly 1e-12 are parallel: flagged");
    Chk(!e5.node->error.empty() && e5.Out(0).ItemCount() == 0, "without a plane a vector of exactly 1e-12 is flagged too");
    Rig p("Angle");
    p.Set(0, V(1, 0, 0)); p.Set(1, V(0, 1, 0)); p.Set(2, PlaneOf(0, 0, 0, Vector3d(1, 0, 0), Vector3d(2, 0, 0)));
    p.Solve();
    Chk(!p.node->error.empty() && p.Out(0).ItemCount() == 0, "a plane with parallel axes is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0006 Parameter modifiers combined: on one input the modifiers are applied in the order reverse, then flatten or graft, then simplify, and are saved in and restored from the .dflow file.
// Clauses: (1) Reverse + Flatten gives the branch items reversed first, then joined into branch {0}; (2) Reverse + Graft reverses within each branch, then every item gets its own branch (path + item index); (3) Reverse + Simplify: the common leading path elements are dropped after the reverse;
// (4) Graft + Simplify on a single branch: the graft happens first and simplify then drops the shared prefix (so {0;0}[a,b,c] becomes {0}[a], {1}[b], {2}[c]); (5) Reverse + Graft + Simplify on the same single branch gives {0}[c], {1}[b], {2}[a];
// (6) a modifier is switched on, off or toggled by name in any case, an unknown name is refused, flags saved as false load as off, Simplify drops the shared leading path elements; turning Graft on turns Flatten off and the other way round (the letters of the modifiers show it); when a file holds both flags, Flatten wins; (7) the modifier flags of the input are written to the .dflow text and restored by a reload with the same output;
// (8) a modifier acts on its own input only. Oracle (worked by hand on the tree {0;0} = [a,b,c], {0;1} = [d,e]): R: {0;0}[c,b,a] {0;1}[e,d]; R+F: {0}[c,b,a,e,d] (flatten before reverse would give e,d,c,b,a); R+G: {0;0;0}[c] {0;0;1}[b] {0;0;2}[a] {0;1;0}[e] {0;1;1}[d];
// R+S: {0}[c,b,a] {1}[e,d]; F alone {0}[a,b,c,d,e]; G alone {0;0;0}[a] ...; S alone {0}[a,b,c] {1}[d,e]. A modifier-free input is unchanged (negative control).
D8_EXTRA_TEST(Sq13FlowModifiersApplyInOrderAndAreSaved) {
  Tree two;
  for (const char* s : {"a", "b", "c"}) two.Add(T(s), {0, 0});
  for (const char* s : {"d", "e"}) two.Add(T(s), {0, 1});
  Tree one;
  for (const char* s : {"a", "b", "c"}) one.Add(T(s), {0, 0});
  struct Row { const char* mods; const Tree* tree; const char* want; };
  const Row rows[] = {
      {"", &two, "{0;0}[a,b,c];{0;1}[d,e]"},
      {"R", &two, "{0;0}[c,b,a];{0;1}[e,d]"},
      {"RF", &two, "{0}[c,b,a,e,d]"},
      {"RG", &two, "{0;0;0}[c];{0;0;1}[b];{0;0;2}[a];{0;1;0}[e];{0;1;1}[d]"},
      {"RS", &two, "{0}[c,b,a];{1}[e,d]"},
      {"F", &two, "{0}[a,b,c,d,e]"},
      {"G", &two, "{0;0;0}[a];{0;0;1}[b];{0;0;2}[c];{0;1;0}[d];{0;1;1}[e]"},
      {"S", &two, "{0}[a,b,c];{1}[d,e]"},
      {"GS", &one, "{0}[a];{1}[b];{2}[c]"},
      {"RGS", &one, "{0}[c];{1}[b];{2}[a]"},
      {"FS", &two, "{0}[a,b,c,d,e]"},
      {"S", &one, "{0}[a,b,c]"},
      {"G", &one, "{0;0;0}[a];{0;0;1}[b];{0;0;2}[c]"},
  };
  for (const Row& w : rows) {
    Rig r("Text");
    if (!r.node) { Chk(false, "Text can be added to a graph"); return; }
    r.Feed(0, *w.tree);
    std::string err;
    for (const char* m = w.mods; *m; ++m) {
      const char* name = *m == 'R' ? "reverse" : *m == 'F' ? "flatten" : *m == 'G' ? "graft" : "simplify";
      Chk(r.g.SetPortModifier(r.node->id, 0, name, 1, err), std::string("the modifier ") + name + " can be switched on");
    }
    Chk(PortModifierLetters(r.node->inputs[0]) == Letters(w.mods), std::string("the modifier letters show ") + w.mods);
    BothWays(r, std::string("modifiers '") + w.mods + "'", [&](Rig& x, const std::string& what) {
      Chk(Dump(x.Out(0)) == w.want, what + ": want " + w.want + " got " + Dump(x.Out(0)));
      Chk(PortModifierLetters(x.node->inputs[0]) == Letters(w.mods), what + ": the modifier letters are kept (" + PortModifierLetters(x.node->inputs[0]) + ")");
    });
  }
  // switching: on (1), off (0), toggle (2); names in any case; unknown names refused; the graph is marked modified and the node is re-solved without a full re-solve
  {
    Rig r("Text");
    r.Feed(0, two);
    std::string err;
    r.Solve();
    r.g.ClearModified();
    Chk(r.g.SetPortModifier(r.node->id, 0, "Reverse", 1, err) && PortModifierLetters(r.node->inputs[0]) == "R", "the name Reverse (any case) switches the modifier on");
    Chk(r.g.Modified(), "switching a modifier marks the graph as modified");
    r.g.Solve(nullptr);   // no MarkAllDirty: the node itself must have been marked dirty
    Chk(Dump(r.Out(0)) == "{0;0}[c,b,a];{0;1}[e,d]", "the node is solved again after the switch (got " + Dump(r.Out(0)) + ")");
    Chk(r.g.SetPortModifier(r.node->id, 0, "REVERSE", 2, err) && PortModifierLetters(r.node->inputs[0]).empty(), "toggle switches an active modifier off");
    Chk(r.g.SetPortModifier(r.node->id, 0, "reverse", 2, err) && PortModifierLetters(r.node->inputs[0]) == "R", "toggle switches an inactive modifier on");
    Chk(r.g.SetPortModifier(r.node->id, 0, "reverse", 0, err) && PortModifierLetters(r.node->inputs[0]).empty(), "mode 0 switches it off");
    Chk(r.g.SetPortModifier(r.node->id, 0, "reverse", 0, err) && PortModifierLetters(r.node->inputs[0]).empty(), "switching off an inactive modifier keeps it off");
    Chk(r.g.SetPortModifier(r.node->id, 0, "Simplify", 1, err) && r.g.SetPortModifier(r.node->id, 0, "graft", 1, err) && PortModifierLetters(r.node->inputs[0]) == "GS", "several modifiers can be on together");
    err.clear();
    Chk(!r.g.SetPortModifier(r.node->id, 0, "rotate", 1, err) && err.find("unknown modifier") != std::string::npos, "an unknown modifier name is refused with a message");
    err.clear();
    Chk(!r.g.SetPortModifier(r.node->id, 5, "reverse", 1, err) && !err.empty(), "an input that does not exist is refused");
    err.clear();
    Chk(!r.g.SetPortModifier(r.node->id, 1, "reverse", 1, err) && !err.empty(), "the input just past the last one is refused (the Text node has one input)");
    err.clear();
    Chk(!r.g.SetPortModifier(r.node->id, -1, "reverse", 1, err) && !err.empty(), "a negative input number is refused");
    err.clear();
    Chk(!r.g.SetPortModifier(r.node->id + 999, 0, "reverse", 1, err) && !err.empty(), "a node that does not exist is refused");
    // a saved flag written as false stays off
    Rig f("Text");
    f.Feed(0, two);
    std::string err2;
    f.g.SetPortModifier(f.node->id, 0, "reverse", 1, err2);
    std::string json = f.g.ToJson();
    const size_t at = json.find("\"reverse\":true");
    Chk(at != std::string::npos, "the saved text holds the reverse flag");
    if (at != std::string::npos) {
      json.replace(at, std::string("\"reverse\":true").size(), "\"reverse\":false,\"flatten\":false,\"graft\":false,\"simplify\":false");
      Graph g2;
      std::string ferr;
      Chk(g2.FromJson(json, ferr, false), "the text with explicit false flags loads");
      bool off = false;
      for (auto& n : g2.Nodes()) if (n->type == "Text") off = PortModifierLetters(n->inputs[0]).empty();
      Chk(off, "flags written as false load as off");
    }
  }
  // Simplify drops the leading path elements shared by every branch and gives a single branch the path {0}
  {
    Tree t;
    t.Add(T("a"), {1, 2, 3});
    t.Add(T("b"), {1, 2, 4});
    t.Add(T("c"), {1, 2, 4});
    Tree u;
    u.Add(T("a"), {0, 1});
    u.Add(T("b"), {0, 2});
    u.Add(T("c"), {3, 0});
    Tree one1;
    one1.Add(T("a"), {4, 5});
    one1.Add(T("b"), {4, 5});
    Tree sh;   // a path that is entirely shared (shorter than the shared prefix of the others) keeps its path
    sh.Add(T("a"), {1, 2, 3});
    sh.Add(T("b"), {1});
    struct Sc { const Tree* t; const char* want; };
    const Sc sc[] = {{&t, "{3}[a];{4}[b,c]"}, {&u, "{0;1}[a];{0;2}[b];{3;0}[c]"}, {&one1, "{0}[a,b]"}, {&sh, "{2;3}[a];{1}[b]"}};
    for (const Sc& x : sc) {
      Rig r("Text");
      r.Feed(0, *x.t);
      std::string err;
      r.g.SetPortModifier(r.node->id, 0, "simplify", 1, err);
      r.Solve();
      Chk(Dump(r.Out(0)) == x.want, std::string("Simplify gives ") + x.want + " (got " + Dump(r.Out(0)) + ")");
    }
  }
  // flatten and graft exclude each other
  {
    Rig r("Text");
    r.Feed(0, two);
    std::string err;
    r.g.SetPortModifier(r.node->id, 0, "flatten", 1, err);
    r.g.SetPortModifier(r.node->id, 0, "graft", 1, err);
    Chk(PortModifierLetters(r.node->inputs[0]) == "G", "graft on turns flatten off (got " + PortModifierLetters(r.node->inputs[0]) + ")");
    r.g.SetPortModifier(r.node->id, 0, "flatten", 1, err);
    Chk(PortModifierLetters(r.node->inputs[0]) == "F", "flatten on turns graft off (got " + PortModifierLetters(r.node->inputs[0]) + ")");
    // a file with both flags: flatten wins
    r.node->inputs[0].graft = true;
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0}[a,b,c,d,e]", "when both flags are set Flatten wins (got " + Dump(r.Out(0)) + ")");
  }
  // modifiers act on their own input only: Concatenate-like two-input node
  {
    Rig r("Vector XYZ");
    r.Feed(0, Nums({1, 2, 3}));
    r.Feed(1, Nums({10, 20, 30}));
    std::string err;
    r.g.SetPortModifier(r.node->id, 0, "reverse", 1, err);
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    Chk(out.size() == 3 && Near(out[0].point.x, 3) && Near(out[0].point.y, 10) && Near(out[2].point.x, 1) && Near(out[2].point.y, 30), "Reverse on X only: x runs 3,2,1 while y stays 10,20,30");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-TREES-0021 and D8-GH-SETS-0065 Path text format and parser (Path Lexer, Path Format): a path is written {i;j;k} (semicolon separated, non-negative whole numbers, between braces).
// Clauses: (1) the formatter (Construct Path) writes indices 0,1,3 as {0;1;3}, one index as {5}, no spaces, large indices in full, and refuses an empty list, a negative or fractional index; (2) the parser (Deconstruct Path) reads {0;1;3} to 0,1,3 and the length;
// blanks around the braces and around the numbers are allowed, leading zeros read as the number; (3) text that is not a path is flagged with no output: empty, {}, { }, {;}, {1;}, {;1}, {1;;2}, {-1}, {1.5}, {a}, {1 2}, 1;2, {1;2, 1;2}, {1,2}, {1;2}x, x{1;2}, {{1}}, {1e3}, {+1}, an index above 1000000000;
// (4) round trip: formatting what the parser read gives the same text for 20 canonical paths, and parsing what the formatter wrote gives the same indices; (5) the text is the same text a branch path prints (Tree path {2;0;7} dumps as {2;0;7}), and the Flatten Tree node
// puts its items into the branch of the path text given ({3;1;4} -> branch 3;1;4), flags a bad path and keeps {0} without one; (6) .dflow save. Negative controls: comma is not a separator; {1;2} and {2;1} are different paths.
D8_EXTRA_TEST(Sq13FlowPathTextFormatAndParser) {
  Chk(InPalette("Construct Path", "Sets", "Tree") && InPalette("Deconstruct Path", "Sets", "Tree"), "Construct Path and Deconstruct Path are in the palette under Sets > Tree");
  Chk(Documented("Construct Path"), "Construct Path carries a description in the palette");
  const std::vector<std::vector<long long>> paths = {{0}, {5}, {0, 1, 3}, {2, 0, 7}, {10, 20}, {1000000}, {1000000000}, {0, 0, 0, 0}, {9, 8, 7, 6, 5, 4, 3, 2, 1, 0}, {123456789, 1}, {1, 2}, {2, 1}, {12, 3}, {1, 23}, {100, 0}, {0, 100},
                                                     {3, 1, 4, 1, 5, 9, 2, 6}, {7, 7}, {42}, {99, 100, 101}};
  auto want_text = [](const std::vector<long long>& p) {
    std::string s = "{";
    for (size_t i = 0; i < p.size(); ++i) s += (i ? ";" : "") + std::to_string(p[i]);
    return s + "}";
  };
  for (const auto& p : paths) {
    std::vector<Value> idx;
    for (long long v : p) idx.push_back(I(v));
    Rig f("Construct Path");
    if (!f.node) { Chk(false, "Construct Path can be added to a graph"); return; }
    f.FeedList(0, idx);
    BothWays(f, "Construct Path " + want_text(p), [&](Rig& x, const std::string& w) {
      Chk(x.Texts(0) == std::vector<std::string>{want_text(p)}, w + ": the path text is " + want_text(p) + " (got " + (x.Texts(0).empty() ? "nothing" : x.Texts(0)[0]) + ")");
    });
    Rig d("Deconstruct Path");
    d.Set(0, T(want_text(p)));
    BothWays(d, "Deconstruct Path " + want_text(p), [&](Rig& x, const std::string& w) {
      const std::vector<Value> out = x.Items(0);
      bool same = out.size() == p.size();
      for (size_t i = 0; same && i < p.size(); ++i) same = out[i].kind == Kind::Integer && static_cast<long long>(out[i].num) == p[i];
      Chk(same, w + ": the indices are read back");
      Chk(x.Items(1).size() == 1 && static_cast<size_t>(x.Num(1)) == p.size(), w + ": the length is " + std::to_string(p.size()));
    });
    // round trip: parser output into formatter
    Rig rt("Construct Path");
    Node* dec = rt.g.Add("Deconstruct Path", -300, 0);
    dec->inputs[0].user_value = T(want_text(p)); dec->inputs[0].has_user_value = true;
    rt.g.Connect(dec->id, 0, rt.node->id, 0);
    rt.Solve();
    Chk(rt.Texts(0) == std::vector<std::string>{want_text(p)}, "round trip text -> indices -> text for " + want_text(p));
  }
  // blanks and leading zeros
  struct Lax { const char* text; std::vector<long long> idx; };
  const Lax lax[] = {{" { 0 ; 1 } ", {0, 1}}, {"{ 3}", {3}}, {"{3 }", {3}}, {"\t{4;5}\n", {4, 5}}, {"{007}", {7}}, {"{00;010}", {0, 10}}, {"{ 1 ;2; 3 }", {1, 2, 3}}};
  for (const Lax& l : lax) {
    Rig d("Deconstruct Path");
    d.Set(0, T(l.text));
    d.Solve();
    const std::vector<Value> out = d.Items(0);
    bool same = d.node->error.empty() && out.size() == l.idx.size();
    for (size_t i = 0; same && i < l.idx.size(); ++i) same = static_cast<long long>(out[i].num) == l.idx[i];
    Chk(same, std::string("'") + l.text + "' is read as " + want_text(l.idx));
  }
  // not paths
  const char* bad[] = {"", "{}", "{ }", "{;}", "{1;}", "{;1}", "{1;;2}", "{-1}", "{1.5}", "{a}", "{1 2}", "1;2", "{1;2", "1;2}", "{1,2}", "{1;2}x", "x{1;2}", "{{1}}", "{1e3}", "{+1}", "{1000000001}", "(1;2)", "[1;2]", "{ ; }", "{1;2;}", "{1;2x", "{12x", "{1;2;3 x", "{1;2)", "{{1;2"};
  for (const char* b : bad) {
    Rig d("Deconstruct Path");
    d.Set(0, T(b));
    d.Solve();
    Chk(!d.node->error.empty() && d.Out(0).ItemCount() == 0, std::string("'") + b + "' is not a path: flagged, no indices");
  }
  // formatter refusals
  {
    Rig e("Construct Path");
    e.Solve();
    Chk(!e.node->error.empty() && e.Out(0).ItemCount() == 0, "an empty index list is flagged");
    Rig n("Construct Path");
    n.FeedList(0, {I(1), I(-2)});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "a negative index is flagged");
    // an index that is not a number, not finite, or beyond 1e9 is refused
    for (const Value& badv : {T("abc"), N(std::nan("")), N(HUGE_VAL), N(1e9 + 1), N(-0.6)}) {
      Rig q("Construct Path");
      q.FeedList(0, {I(1), badv});
      q.Solve();
      Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, "the index " + badv.AsText() + " is refused");
    }
    {
      Rig q("Construct Path");
      q.FeedList(0, {I(1), N(1e9)});
      q.Solve();
      Chk(q.Texts(0) == std::vector<std::string>{"{1;1000000000}"}, "the index 1000000000 is the largest and is accepted");
      Rig z("Construct Path");
      z.FeedList(0, {N(-0.4)});
      z.Solve();
      Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "any negative index is refused, even -0.4 that would round to 0");
      Rig h("Construct Path");
      h.FeedList(0, {N(2.6), N(0.4)});
      h.Solve();
      Chk(h.Texts(0) == std::vector<std::string>{"{3;0}"}, "a fractional index is rounded to the nearest whole number: 2.6 -> 3, 0.4 -> 0");
    }
    Rig fr("Construct Path");
    fr.FeedList(0, {N(1.5)});
    fr.Solve();
    // 1.5 rounds to the nearest whole index (the integer port): the text has a whole number only
    Chk(fr.Texts(0).empty() || fr.Texts(0)[0].find('.') == std::string::npos, "the formatter never writes a fraction");
  }
  // negative controls: the comma form is not a path; {1;2} and {2;1} differ
  {
    Rig a("Deconstruct Path"), b("Deconstruct Path");
    a.Set(0, T("{1;2}")); b.Set(0, T("{2;1}"));
    a.Solve(); b.Solve();
    Chk(a.Numbers(0) == std::vector<double>({1, 2}) && b.Numbers(0) == std::vector<double>({2, 1}), "{1;2} and {2;1} are different paths");
  }
  // the text is the text a branch path prints, and Flatten Tree uses it
  {
    Tree t;
    t.Add(N(1), {2, 0, 7});
    Chk(Dump(t) == "{2;0;7}[1]", "a tree branch with path 2;0;7 prints as {2;0;7}");
    Rig f("Flatten Tree");
    f.Feed(0, Nums({1, 2, 3}, {0, 1}));
    f.Set(1, T("{3;1;4}"));
    BothWays(f, "Flatten Tree with a path", [&](Rig& x, const std::string& w) {
      Chk(Dump(x.Out(0)) == "{3;1;4}[1,2,3]", w + ": the items sit in branch {3;1;4} (got " + Dump(x.Out(0)) + ")");
    });
    Rig g("Flatten Tree");
    g.Feed(0, Nums({1, 2, 3}, {0, 1}));
    g.Solve();
    Chk(Dump(g.Out(0)) == "{0}[1,2,3]", "without a path text the items go to {0}");
    Rig h("Flatten Tree");
    h.Feed(0, Nums({1, 2, 3}, {0, 1}));
    h.Set(1, T("{3;x}"));
    h.Solve();
    Chk(!h.node->error.empty() && h.Out(0).ItemCount() == 0, "Flatten Tree with a bad path text is flagged");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
