// KD1 defect 5 (Register D8-GH-SPLIT-5001): Dino Flow data matching must give exactly the branch paths of the tree inputs.
//
// Oracle (worked by hand): three Series lists of 4 numbers (X = 1,2,3,4; Y = -1,-3,-5,-7; Z = 0.5 x4) feed the first three inputs of a Vector XYZ
// component, each GRAFTED, so each is a tree of four branches {0;0}..{0;3} with one number each. A fourth typed single value sits beside them
// (see below). Data matching of one value against four branches repeats the value in every branch, so the output tree has exactly the four paths
// {0;0}..{0;3} (one vector each, in order), never a fifth branch {0}.
#include "sq6_splits_flow.h"

#ifdef DINO8_TEST_HAS_FLOW_ENGINE

using namespace sq6s;

namespace {
Node* Series3(Graph& g, double start, double step, int count, int y) {
  Node* s = g.Add("Series", -600, y);
  Type(s, 0, N(start));
  Type(s, 1, N(step));
  Type(s, 2, I(count));
  return s;
}

bool PathIs(const Branch& b, int k) { return b.path.size() == 2 && b.path[0] == 0 && b.path[1] == k; }
}  // namespace

// Vector XYZ with X and Y wired from grafted Series and Z typed (0.5): the typed value is the single value beside two grafted trees.
D8_EXTRA_TEST(Kd1FlowTypedScalarBesideGraftedTreesAddsNoBranch) {
  Graph g;
  Node* sx = Series3(g, 1, 1, 4, 0);
  Node* sy = Series3(g, -1, -2, 4, 100);
  Node* vec = g.Add("Vector XYZ", -400, 0);
  Link(g, sx, 0, vec, 0);
  Link(g, sy, 0, vec, 1);
  Type(vec, 2, N(0.5));
  vec->inputs[0].graft = true;
  vec->inputs[1].graft = true;
  Solve(g);
  const Tree& t = vec->outputs[0].data;
  Why w;
  w.Num("branch count", static_cast<double>(t.branches.size()), 4, 0);
  for (size_t k = 0; k < t.branches.size() && k < 4; ++k) {
    const Branch& b = t.branches[k];
    w.Is("a branch path is not {0;k}", PathIs(b, static_cast<int>(k)));
    w.Num("items in the branch", static_cast<double>(b.items.size()), 1, 0);
    if (b.items.size() == 1) {
      w.Num("x", b.items[0].point.x, static_cast<double>(k) + 1.0, 0);
      w.Num("y", b.items[0].point.y, -(2.0 * static_cast<double>(k) + 1.0), 0);
      w.Num("z", b.items[0].point.z, 0.5, 0);
    }
  }
  Chk(w.first.empty(), "Vector XYZ: two grafted trees and a typed Z give exactly the four branches {0;0}..{0;3}, no branch {0} [" + w.first + "]");
}

// The row's own shape: Colour HSL has four inputs, Hue, Saturation and Lightness wired from GRAFTED Series (four branches {0;k} each) and Alpha typed (0.75).
// Hue = 0, 1/4, 2/4, 3/4 (Series(0, 0.25, 4)), Saturation 1 and Lightness 1/2 (Series(1, 0, 4) and Series(0.5, 0, 4)). By the HSL definition, with
// C = (1 - |2L - 1|) S = 1 and m = L - C/2 = 0, hue h gives the sector h * 6 = 0, 1.5, 3, 4.5 and X = C (1 - |sector mod 2 - 1|) = 0, 0.5, 1, 0.5, so
// RGB = (C, X, 0), (X, C, 0), (0, C, X), (X, 0, C) for the sectors 0, 1, 3, 4: (1, 0, 0), (0.5, 1, 0), (0, 1, 1), (0.5, 0, 1), each with alpha 0.75.
// Four branches {0;0}..{0;3}, one colour each, and no fifth branch {0}.
D8_EXTRA_TEST(Kd1FlowTypedAlphaBesideThreeGraftedTreesGivesFourBranches) {
  Graph g;
  Node* sh = Series3(g, 0, 0.25, 4, 0);
  Node* ss = Series3(g, 1, 0, 4, 100);
  Node* sl = Series3(g, 0.5, 0, 4, 200);
  Node* hsl = g.Add("Colour HSL", -400, 0);
  Link(g, sh, 0, hsl, 0);
  Link(g, ss, 0, hsl, 1);
  Link(g, sl, 0, hsl, 2);
  Type(hsl, 3, N(0.75));
  for (int i = 0; i < 3; ++i) hsl->inputs[static_cast<size_t>(i)].graft = true;
  Solve(g);
  const Tree& t = hsl->outputs[0].data;
  const double want[4][3] = {{1, 0, 0}, {0.5, 1, 0}, {0, 1, 1}, {0.5, 0, 1}};
  Why w;
  w.Num("branch count", static_cast<double>(t.branches.size()), 4, 0);
  for (size_t k = 0; k < t.branches.size() && k < 4; ++k) {
    const Branch& b = t.branches[k];
    w.Is("a branch path is not {0;k}", PathIs(b, static_cast<int>(k)));
    w.Num("items in the branch", static_cast<double>(b.items.size()), 1, 0);
    if (b.items.size() == 1) {
      w.Num("r", b.items[0].colour.r, want[k][0], 1e-6);
      w.Num("g", b.items[0].colour.g, want[k][1], 1e-6);
      w.Num("b", b.items[0].colour.b, want[k][2], 1e-6);
      w.Num("alpha", b.items[0].colour.a, 0.75, 1e-6);
    }
  }
  Chk(w.first.empty(), "Colour HSL: three grafted trees and a typed Alpha give exactly the four branches {0;0}..{0;3}, no branch {0} [" + w.first + "]");
}

// Control: Vector XYZ with all three inputs grafted (no typed value) gave four branches before the fix, and still does.
D8_EXTRA_TEST(Kd1FlowAllGraftedTreesKeepTheirFourBranches) {
  Graph g;
  Node* sx = Series3(g, 1, 1, 4, 0);
  Node* sy = Series3(g, -1, -2, 4, 100);
  Node* sz = Series3(g, 0.5, 0, 4, 200);
  Node* vec = g.Add("Vector XYZ", -400, 0);
  Link(g, sx, 0, vec, 0);
  Link(g, sy, 0, vec, 1);
  Link(g, sz, 0, vec, 2);
  for (int i = 0; i < 3; ++i) vec->inputs[static_cast<size_t>(i)].graft = true;
  Solve(g);
  const Tree& t = vec->outputs[0].data;
  Chk(t.branches.size() == 4, "negative control: three grafted trees still give four branches");
  for (size_t k = 0; k < t.branches.size() && k < 4; ++k) Chk(PathIs(t.branches[k], static_cast<int>(k)), "negative control: branch path {0;k}");
}

// Two typed values and no tree at all: still one branch {0} (the fallback path must survive), with one vector (3, 4, 0.5) in it.
D8_EXTRA_TEST(Kd1FlowAllTypedInputsStillGiveOneBranch) {
  Graph g;
  Node* vec = g.Add("Vector XYZ", 0, 0);
  Type(vec, 0, N(3));
  Type(vec, 1, N(4));
  Type(vec, 2, N(0.5));
  Solve(g);
  const Tree& t = vec->outputs[0].data;
  Chk(t.branches.size() == 1 && t.branches[0].path == std::vector<int>({0}) && t.branches[0].items.size() == 1 && Near(t.branches[0].items[0].point.x, 3.0) &&
          Near(t.branches[0].items[0].point.y, 4.0) && Near(t.branches[0].items[0].point.z, 0.5),
      "three typed values: one branch {0} holding the vector (3, 4, 0.5)");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
