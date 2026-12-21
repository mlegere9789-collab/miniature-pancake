// SQ20 r3 test repair (rows D8-GH-SETS-0090 Merge 3 and D8-GH-SETS-0091 Merge 8).
//
// The wired tests cannot reach three corners of the merge: a data tree that comes off a wire never holds an EMPTY branch, an unconnected input is an empty tree rather than a
// missing one, and a component only ever sees as many trees as it has input ports. These tests call the component's evaluator directly with a hand-made list of input trees
// (the same call the solver makes) so that those corners are exercised:
//  - a branch with no items adds nothing and does not claim a place in the order of the output branches: A = {0}[] and {1}[x], B = {0}[y] gives {1}[x];{0}[y]
//    (branches come out in the order their paths FIRST APPEAR WITH AN ITEM; the empty branch {0} of A has no item), and the branches after the empty one are still merged;
//  - an input that is missing altogether (a null tree) adds nothing and the inputs after it are still merged: A = [a], null, C = [c] gives [a, c];
//  - the merge takes exactly its three (eight) inputs: a further tree handed to the evaluator is not merged.
// Expected values are written out by hand from those three rules.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

// Runs the evaluator of component `type` on the given trees and writes the output tree like Dump(): "{path}[items]" per run of one path, ";" between.
std::string RunMerge(const char* type, const std::vector<const Tree*>& trees) {
  Rig r(type);
  if (!r.node) return "no node";
  const NodeDef* d = Palette(type);
  if (!d || !d->eval) return "no evaluator";
  EvalContext c(r.g, *r.node, nullptr);
  c.trees = trees;
  d->eval(c);
  if (c.outputs.empty()) return "no output port";
  std::string s;
  std::vector<int> cur;
  bool open = false;
  for (const auto& pv : c.outputs[0]) {
    if (!open || pv.first != cur) {
      if (open) s += "];";
      s += PathString(pv.first) + "[";
      cur = pv.first;
      open = true;
    } else {
      s += ",";
    }
    s += pv.second.AsText();
  }
  if (open) s += "]";
  return s;
}

Tree Br(const std::vector<std::pair<std::vector<int>, std::vector<std::string>>>& bs) {
  Tree t;
  for (const auto& b : bs) {
    Branch br;
    br.path = b.first;
    for (const std::string& x : b.second) br.items.push_back(T(x));
    t.branches.push_back(br);  // a branch with no items stays in the tree
  }
  return t;
}

// The input ports: one per merged tree, named A, B, C, ..., every one optional (an input may stay unconnected), each taking a whole tree.
bool PortsAreOptionalTrees(const char* type, size_t n) {
  const NodeDef* d = Palette(type);
  if (!d || d->inputs.size() != n) return false;
  static const char* names[] = {"A", "B", "C", "D", "E", "F", "G", "H"};
  for (size_t i = 0; i < n; ++i)
    if (!d->inputs[i].optional || d->inputs[i].access != Access::Tree || d->inputs[i].name != names[i]) return false;
  return d->outputs.size() == 1;
}

}  // namespace

D8_EXTRA_TEST(Sq20R3Merge3SkipsEmptyBranchesAndMissingInputsAndTakesOnlyThreeInputs) {
  const Tree a = Br({{{0}, {}}, {{1}, {"x"}}}), b = Br({{{0}, {"y"}}}), c = Br({{{2}, {"z"}}});
  Chk(RunMerge("Merge 3", {&a, &b, &c}) == "{1}[x];{0}[y];{2}[z]", "Merge 3: an empty branch adds nothing and takes no place in the order: {1}[x];{0}[y];{2}[z] (got " + RunMerge("Merge 3", {&a, &b, &c}) + ")");
  const Tree p = Br({{{0}, {"a"}}}), q = Br({{{0}, {"c"}}});
  Chk(RunMerge("Merge 3", {&p, nullptr, &q}) == "{0}[a,c]", "Merge 3: a missing second input adds nothing and the third is still merged: {0}[a,c] (got " + RunMerge("Merge 3", {&p, nullptr, &q}) + ")");
  Chk(RunMerge("Merge 3", {nullptr, nullptr, &q}) == "{0}[c]" && RunMerge("Merge 3", {nullptr, nullptr, nullptr}).empty(), "Merge 3: only the third input present gives {0}[c]; no input at all gives nothing");
  const Tree d = Br({{{0}, {"d"}}});
  Chk(RunMerge("Merge 3", {&p, &p, &q, &d}) == "{0}[a,a,c]", "Merge 3 has three inputs: a fourth tree is not merged: {0}[a,a,c] (got " + RunMerge("Merge 3", {&p, &p, &q, &d}) + ")");
  const Tree e = Br({{{0}, {}}, {{1}, {}}});
  Chk(RunMerge("Merge 3", {&e, &e, &e}).empty(), "Merge 3 of trees whose branches are all empty gives nothing");
  Chk(PortsAreOptionalTrees("Merge 3", 3), "Merge 3 has three optional tree inputs A, B, C and one output");
}

D8_EXTRA_TEST(Sq20R3Merge8SkipsEmptyBranchesAndMissingInputsAndTakesOnlyEightInputs) {
  const Tree a = Br({{{0}, {}}, {{1}, {"x"}}}), b = Br({{{0}, {"y"}}});
  std::vector<const Tree*> t(8, nullptr);
  t[0] = &a;
  t[7] = &b;
  Chk(RunMerge("Merge 8", t) == "{1}[x];{0}[y]", "Merge 8: A has an empty branch, B..G are missing, H has {0}[y]: {1}[x];{0}[y] (got " + RunMerge("Merge 8", t) + ")");
  std::vector<const Tree*> u(8, nullptr);
  const Tree one[8] = {Br({{{0}, {"1"}}}), Br({{{0}, {"2"}}}), Br({{{0}, {"3"}}}), Br({{{0}, {"4"}}}), Br({{{0}, {"5"}}}), Br({{{0}, {"6"}}}), Br({{{0}, {"7"}}}), Br({{{0}, {"8"}}})};
  for (int i = 0; i < 8; i += 2) u[static_cast<size_t>(i)] = &one[i];  // inputs 1, 3, 5, 7 present, the others missing
  Chk(RunMerge("Merge 8", u) == "{0}[1,3,5,7]", "Merge 8: inputs A, C, E, G present, B, D, F, H missing: {0}[1,3,5,7] (got " + RunMerge("Merge 8", u) + ")");
  std::vector<const Tree*> w;
  for (int i = 0; i < 8; ++i) w.push_back(&one[i]);
  const Tree ninth = Br({{{0}, {"9"}}});
  w.push_back(&ninth);
  Chk(RunMerge("Merge 8", w) == "{0}[1,2,3,4,5,6,7,8]", "Merge 8 has eight inputs: a ninth tree is not merged: {0}[1..8] (got " + RunMerge("Merge 8", w) + ")");
  Chk(PortsAreOptionalTrees("Merge 8", 8), "Merge 8 has eight optional tree inputs A to H and one output");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
