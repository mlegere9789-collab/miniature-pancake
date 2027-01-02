// Squad "flow", wave 21, file E: the parameter modifiers of a Flow input (Reverse, Flatten, Graft, Simplify): their order, the switch by name, and the save in .dflow.
// A real graph is built around the pass-through component Merge 3 (one tree in, the same tree out), the modifier is set with Graph::SetPortModifier, the graph is solved headlessly,
// saved to .dflow text and reloaded. Every expected tree is worked by hand from the definition of each modifier and written next to it.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

Tree Sample() {
  Tree t;
  t.Add(N(1), {0, 0}); t.Add(N(2), {0, 0}); t.Add(N(3), {0, 0});
  t.Add(N(4), {0, 1}); t.Add(N(5), {0, 1});
  t.Add(N(6), {0, 2});
  return t;
}
bool Set(Rig& r, const std::string& what, int mode, std::string* err = nullptr) {
  std::string e;
  const bool ok = r.g.SetPortModifier(r.node->id, 0, what, mode, e);
  if (err) *err = e;
  return ok;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0004 Port modifiers Reverse, Flatten, Graft, Simplify (the part of D8-GH-TREES-0010 its own test leaves out: the order they apply in, the switching, and the save).
// Clauses: on the tree {0;0}: [1,2,3], {0;1}: [4,5], {0;2}: [6] fed to Merge 3: (1) no modifier gives the tree unchanged; Reverse turns the items of every branch back to front and leaves the branch order: {0;0}: [3,2,1], {0;1}: [5,4], {0;2}: [6]; Flatten gives one branch {0}: [1,2,3,4,5,6];
// Graft gives every item its own branch with the item index added to the path: {0;0;0}: [1], {0;0;1}: [2], {0;0;2}: [3], {0;1;0}: [4], {0;1;1}: [5], {0;2;0}: [6]; Simplify removes the leading path indices every branch shares (here the leading 0): {0}: [1,2,3], {1}: [4,5], {2}: [6]; (2) the modifiers apply in the order
// Reverse, then Flatten or Graft, then Simplify: Reverse + Flatten gives {0}: [3,2,1,5,4,6] (flattening first would give 6,5,4,3,2,1); Reverse + Graft gives {0;0;0}: [3], {0;0;1}: [2], {0;0;2}: [1], {0;1;0}: [5], {0;1;1}: [4], {0;2;0}: [6]; Graft + Simplify gives {0;0}: [1], {0;1}: [2], {0;2}: [3], {1;0}: [4], {1;1}: [5], {2;0}: [6]
// (here either order gives this tree; the single branch {0;0}: [1,2,3] tells the order: Graft + Simplify gives {0}: [1], {1}: [2], {2}: [3] since grafting makes {0;0;0}, {0;0;1}, {0;0;2} whose shared {0;0} is then taken off, while simplifying first would leave {0;0}, {0;1}, {0;2}); Flatten + Simplify gives {0}: [1,...,6]; Reverse + Graft + Simplify gives {0;0}: [3], {0;1}: [2], {0;2}: [1], {1;0}: [5], {1;1}: [4], {2;0}: [6]; Reverse + Flatten + Simplify gives {0}: [3,2,1,5,4,6]; (3) Simplify takes off every shared leading index (paths that differ in the first index stay as they are, {0;0}, {1;0}, {2;1} give the same; {0;1;2} and {0;1} give {2} and {0;1}, a path that is no longer than the shared part keeps its indices; an empty path becomes {0}): {2;5;0}: [1], {2;5;1}: [2] gives
// {0}: [1], {1}: [2]; and a single branch {3;4}: [7,8] gives {0}: [7,8]; (4) a modifier is set by name without regard to case, mode 1 switches it on, 0 off and 2 toggles: Reverse on, off, toggled twice; (5) Flatten and Graft exclude each other: switching Graft on while Flatten is on turns Flatten off and the other way round; switching one off leaves the
// other alone; (6) the letters of the set modifiers read R, F, G, S in that order ("RS" for Reverse and Simplify, "RFS", "RGS"); (7) an unknown modifier name, an unknown node and an input that does not exist are refused (false, a message) and change nothing; (8) the settings are saved with the input in the .dflow text and are there again after loading, with the same result
// when solved; (9) changing a modifier changes the next solve without the graph being marked dirty by hand.
D8_EXTRA_TEST(Sq21FlowPortModifiersApplyInOrderAndAreSaved) {
  struct Row { const char* name; const char* mods; const char* want; };
  const Row rows[] = {
      {"none", "", "{0;0}[1,2,3];{0;1}[4,5];{0;2}[6]"},
      {"Reverse", "R", "{0;0}[3,2,1];{0;1}[5,4];{0;2}[6]"},
      {"Flatten", "F", "{0}[1,2,3,4,5,6]"},
      {"Graft", "G", "{0;0;0}[1];{0;0;1}[2];{0;0;2}[3];{0;1;0}[4];{0;1;1}[5];{0;2;0}[6]"},
      {"Simplify", "S", "{0}[1,2,3];{1}[4,5];{2}[6]"},
      {"Reverse Flatten", "RF", "{0}[3,2,1,5,4,6]"},
      {"Reverse Graft", "RG", "{0;0;0}[3];{0;0;1}[2];{0;0;2}[1];{0;1;0}[5];{0;1;1}[4];{0;2;0}[6]"},
      {"Graft Simplify", "GS", "{0;0}[1];{0;1}[2];{0;2}[3];{1;0}[4];{1;1}[5];{2;0}[6]"},
      {"Flatten Simplify", "FS", "{0}[1,2,3,4,5,6]"},
      {"Reverse Graft Simplify", "RGS", "{0;0}[3];{0;1}[2];{0;2}[1];{1;0}[5];{1;1}[4];{2;0}[6]"},
      {"Reverse Flatten Simplify", "RFS", "{0}[3,2,1,5,4,6]"},
      {"Reverse Simplify", "RS", "{0}[3,2,1];{1}[5,4];{2}[6]"},
  };
  for (const Row& w : rows) {
    Rig r("Merge 3");
    if (!r.node) { Chk(false, "Merge 3 can be added to a graph"); return; }
    r.Feed(0, Sample());
    bool ok = true;
    for (const char* m = w.mods; *m; ++m) ok = Set(r, *m == 'R' ? "Reverse" : *m == 'F' ? "Flatten" : *m == 'G' ? "Graft" : "Simplify", 1) && ok;
    Chk(ok, std::string("modifiers ") + w.mods + " can be set");
    BothWays(r, std::string("modifiers ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(Dump(x.Out(0)) == w.want, what + ": the tree is " + w.want + " (got " + Dump(x.Out(0)) + ")");
      Chk(PortModifierLetters(x.node->inputs[0]) == w.mods, what + ": the letters of the set modifiers read " + w.mods + " (got " + PortModifierLetters(x.node->inputs[0]) + ")");
    });
  }
  {
    // the order of Graft and Simplify: graft first, then simplify
    Rig r("Merge 3");
    Tree one;
    one.Add(N(1), {0, 0}); one.Add(N(2), {0, 0}); one.Add(N(3), {0, 0});
    r.Feed(0, one);
    Set(r, "Graft", 1);
    Set(r, "Simplify", 1);
    BothWays(r, "Graft and Simplify on a single branch", [&](Rig& x, const std::string& what) { Chk(Dump(x.Out(0)) == "{0}[1];{1}[2];{2}[3]", what + ": {0;0}: [1,2,3] gives {0}: [1], {1}: [2], {2}: [3] (got " + Dump(x.Out(0)) + ")"); });
    Rig f("Merge 3");
    f.Feed(0, one);
    Set(f, "Graft", 1);
    f.Solve();
    Chk(Dump(f.Out(0)) == "{0;0;0}[1];{0;0;1}[2];{0;0;2}[3]", "Graft alone on it gives {0;0;0}, {0;0;1}, {0;0;2} (got " + Dump(f.Out(0)) + ")");
  }
  {
    // Simplify with paths that differ in the first index (nothing is shared, nothing is taken off) and with paths of different lengths
    Rig r("Merge 3");
    Tree t;
    t.Add(N(1), {0, 0}); t.Add(N(2), {1, 0}); t.Add(N(3), {2, 1});
    r.Feed(0, t);
    Set(r, "Simplify", 1);
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0;0}[1];{1;0}[2];{2;1}[3]", "paths that differ in the first index stay as they are (got " + Dump(r.Out(0)) + ")");
    Rig q("Merge 3");
    Tree u;
    u.Add(N(1), {0, 1, 2}); u.Add(N(2), {0, 1});
    q.Feed(0, u);
    Set(q, "Simplify", 1);
    q.Solve();
    Chk(Dump(q.Out(0)) == "{2}[1];{0;1}[2]", "{0;1;2} and {0;1} share {0;1}: the longer path loses it and becomes {2}, the path that is no longer than the shared part stays {0;1} (got " + Dump(q.Out(0)) + ")");
    Rig e("Merge 3");
    Tree w;
    w.Add(N(1), {}); w.Add(N(2), {1});
    e.Feed(0, w);
    Set(e, "Simplify", 1);
    e.Solve();
    Chk(Dump(e.Out(0)) == "{0}[1];{1}[2]", "an empty path becomes {0} (got " + Dump(e.Out(0)) + ")");
  }
  {
    Rig r("Merge 3");
    Tree t;
    t.Add(N(1), {2, 5, 0}); t.Add(N(2), {2, 5, 1});
    r.Feed(0, t);
    Set(r, "Simplify", 1);
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0}[1];{1}[2]", "Simplify takes off every shared leading index: {2;5;0}, {2;5;1} -> {0}, {1} (got " + Dump(r.Out(0)) + ")");
    Rig s("Merge 3");
    Tree one;
    one.Add(N(7), {3, 4}); one.Add(N(8), {3, 4});
    s.Feed(0, one);
    Set(s, "Simplify", 1);
    s.Solve();
    Chk(Dump(s.Out(0)) == "{0}[7,8]", "a single branch {3;4} simplifies to {0} (got " + Dump(s.Out(0)) + ")");
  }
  {
    Rig r("Merge 3");
    r.Feed(0, Sample());
    std::string err;
    Chk(Set(r, "reverse", 1) && r.node->inputs[0].reverse && Set(r, "REVERSE", 0) && !r.node->inputs[0].reverse && Set(r, "ReVeRsE", 2) && r.node->inputs[0].reverse && Set(r, "reverse", 2) && !r.node->inputs[0].reverse, "a name is read without regard to case; mode 1 is on, 0 off, 2 toggles");
    Chk(Set(r, "Flatten", 1) && r.node->inputs[0].flatten && Set(r, "Graft", 1) && r.node->inputs[0].graft && !r.node->inputs[0].flatten, "Graft on turns Flatten off");
    Chk(Set(r, "Flatten", 1) && r.node->inputs[0].flatten && !r.node->inputs[0].graft, "Flatten on turns Graft off");
    Chk(Set(r, "Graft", 0) && r.node->inputs[0].flatten && !r.node->inputs[0].graft, "switching Graft off leaves Flatten as it was");
    Chk(Set(r, "Flatten", 0) && Set(r, "Graft", 1) && Set(r, "Flatten", 0) && r.node->inputs[0].graft && !r.node->inputs[0].flatten, "switching Flatten off leaves Graft as it was");
    Chk(Set(r, "Graft", 2) && !r.node->inputs[0].graft && Set(r, "Flatten", 2) && r.node->inputs[0].flatten && Set(r, "Graft", 2) && r.node->inputs[0].graft && !r.node->inputs[0].flatten, "toggling one on turns the other off too");
    Chk(!r.g.SetPortModifier(r.node->id, 0, "Shuffle", 1, err) && !err.empty() && err.find("Shuffle") != std::string::npos, "an unknown modifier is refused with a message naming it");
    Chk(!r.g.SetPortModifier(r.node->id + 999, 0, "Reverse", 1, err) && !err.empty(), "an unknown node is refused with a message");
    Chk(!r.g.SetPortModifier(r.node->id, 99, "Reverse", 1, err) && !err.empty() && !r.g.SetPortModifier(r.node->id, -1, "Reverse", 1, err) && !r.g.SetPortModifier(r.node->id, 3, "Reverse", 1, err), "an input that does not exist (-1, 3 of 3 inputs, 99) is refused with a message");
    Chk(PortModifierLetters(r.node->inputs[0]) == "G", "the refused calls changed nothing: only Graft is set");
    r.g.ClearModified();
    Chk(!r.g.Modified(), "the graph is not modified after ClearModified");
    Chk(Set(r, "Simplify", 1) && r.g.Modified(), "a modifier change marks the graph as modified");
  }
  {
    // a change of modifier reaches the next solve without MarkAllDirty
    Rig r("Merge 3");
    r.Feed(0, Sample());
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0;0}[1,2,3];{0;1}[4,5];{0;2}[6]", "unchanged before the modifier");
    Set(r, "Flatten", 1);
    r.g.Solve(nullptr);
    Chk(Dump(r.Out(0)) == "{0}[1,2,3,4,5,6]", "after Flatten the next solve gives one branch (got " + Dump(r.Out(0)) + ")");
    Set(r, "Flatten", 0);
    r.g.Solve(nullptr);
    Chk(Dump(r.Out(0)) == "{0;0}[1,2,3];{0;1}[4,5];{0;2}[6]", "and the tree is back after Flatten is switched off (got " + Dump(r.Out(0)) + ")");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
