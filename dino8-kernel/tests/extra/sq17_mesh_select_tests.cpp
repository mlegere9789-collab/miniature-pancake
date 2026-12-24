// SQ17 mesh squad: selection operators on a mesh (select loose geometry, (de)select all, select random). Expected values are worked out
// by hand from the definitions in mesh_sq17.h; no result of the code under test is copied. Float positions are never compared here.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq17.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

bool Same(const std::vector<int>& a, std::initializer_list<int> b) { return a == std::vector<int>(b); }

int CountTrue(const std::vector<bool>& s) { return int(std::count(s.begin(), s.end(), true)); }

}  // namespace

// Clause list for Select Loose Geometry: (1) a vertex no face uses is loose; (2) a face that shares no edge with another face is loose (a triangle on
// its own, and a triangle that touches another face only at one corner); (3) a face that shares one edge is not loose, whatever the winding of the two
// faces along that edge; (4) extend (the default) keeps the given selection and adds the loose elements; without extend the result is only the loose
// elements; (5) the lists are sorted and free of duplicates, also when the given selection was unsorted or already held a loose element; (6) the mesh is
// not modified; (7) a closed mesh and an empty mesh have nothing loose; (8) an index out of range in the given selection is refused; (9) a first vertex that no face uses is found too.
// Fixture: A = quad (0,1,2,3) and B = quad (1,4,5,2) share edge 1-2 (written 1-2 in A and 2-1 in B); E = triangle (0,3,11) shares edge 0-3 with A;
// D = triangle (9,4,10) touches B only at vertex 4; C = triangle (6,7,8) stands alone; vertices 12 and 13 belong to no face.
D8_EXTRA_TEST(Sq17SelectLooseGeometryFindsUnusedVerticesAndIsolatedFaces) {
  Mesh m;
  const double p[14][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {2, 0, 0}, {2, 1, 0}, {5, 0, 0}, {6, 0, 0}, {5, 1, 0}, {3, 2, 0}, {2, 2, 0}, {-1, 0.5, 0}, {-3, 0, 0}, {9, 9, 9}};
  for (const auto& q : p) m.raw().m_V.Append(ON_3fPoint(float(q[0]), float(q[1]), float(q[2])));
  AddQuad(m, 0, 1, 2, 3);  // face 0 = A
  AddQuad(m, 1, 4, 5, 2);  // face 1 = B
  AddTri(m, 9, 4, 10);     // face 2 = D
  AddTri(m, 6, 7, 8);      // face 3 = C
  AddTri(m, 0, 3, 11);     // face 4 = E
  const ON_Mesh before = m.raw();
  {
    const LooseSelection s = SelectLoose(m, {}, {}, false);
    d8test::Check(Same(s.vertices, {12, 13}), "loose vertices are exactly the two that no face uses (12, 13)");
    d8test::Check(Same(s.faces, {2, 3}), "loose faces are the corner-touching triangle D (2) and the lone triangle C (3); A, B and E share an edge");
  }
  {
    const LooseSelection s = SelectLoose(m, {0}, {0});
    d8test::Check(Same(s.vertices, {0, 12, 13}) && Same(s.faces, {0, 2, 3}), "extend is the default: the given vertex 0 and face 0 stay and the loose ones are added");
    const LooseSelection t = SelectLoose(m, {0}, {0}, false);
    d8test::Check(Same(t.vertices, {12, 13}) && Same(t.faces, {2, 3}), "without extend the given selection is dropped");
  }
  {
    const LooseSelection s = SelectLoose(m, {13, 5, 12}, {3, 1, 3}, true);
    d8test::Check(Same(s.vertices, {5, 12, 13}) && Same(s.faces, {1, 2, 3}), "an unsorted selection that repeats loose elements gives a sorted list without duplicates");
  }
  {
    const ON_Mesh& after = m.raw();
    bool same = after.m_V.Count() == before.m_V.Count() && after.m_F.Count() == before.m_F.Count();
    for (int i = 0; same && i < before.m_V.Count(); ++i) same = after.m_V[i] == before.m_V[i];
    for (int i = 0; same && i < before.m_F.Count(); ++i)
      for (int k = 0; k < 4; ++k) same = same && after.m_F[i].vi[k] == before.m_F[i].vi[k];
    d8test::Check(same, "the mesh is not modified");
  }
  {
    const Mesh cube = QuadBox(0, 0, 0, 1, 1, 1);
    const LooseSelection c = SelectLoose(cube, {}, {}, true);
    d8test::Check(c.vertices.empty() && c.faces.empty(), "a closed box has nothing loose");
    const LooseSelection e = SelectLoose(Mesh(), {}, {}, true);
    d8test::Check(e.vertices.empty() && e.faces.empty(), "an empty mesh has nothing loose");
    Mesh first_unused;  // vertex 0 belongs to no face
    for (int i = 0; i < 4; ++i) first_unused.raw().m_V.Append(ON_3fPoint(float(i), 0, 0));
    AddTri(first_unused, 1, 2, 3);
    const LooseSelection fu = SelectLoose(first_unused, {}, {}, false);
    d8test::Check(Same(fu.vertices, {0}) && Same(fu.faces, {0}), "a mesh whose first vertex is unused: vertex 0 is loose (and the triangle)");
    Mesh one;
    one.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    one.raw().m_V.Append(ON_3fPoint(1, 0, 0));
    one.raw().m_V.Append(ON_3fPoint(0, 1, 0));
    AddTri(one, 0, 1, 2);
    const LooseSelection t = SelectLoose(one, {}, {}, false);
    d8test::Check(t.vertices.empty() && Same(t.faces, {0}), "a mesh of one triangle: the triangle is loose, its vertices are used");
  }
  d8test::Check(Throws([&] { SelectLoose(m, {14}, {}, true); }) && Throws([&] { SelectLoose(m, {-1}, {}, true); }) && Throws([&] { SelectLoose(m, {}, {5}, true); }) &&
                    Throws([&] { SelectLoose(m, {}, {-1}, false); }),
                "a vertex index of 14 or -1 and a face index of 5 or -1 are refused");
  d8test::Check(!Throws([&] { SelectLoose(m, {13}, {4}, true); }), "the last valid vertex (13) and face (4) are accepted");
}

// Clause list for (De)select All: (1) Toggle selects everything when nothing is selected; (2) Toggle deselects everything when one or more elements are
// selected (also when only the last, or only the first, is); (3) Select makes everything selected whatever was selected; (4) Deselect makes nothing
// selected; (5) Invert flips every element, and twice is the identity; (6) the size is kept, an empty selection stays empty; (7) the input is not modified;
// (8) on a mesh the mask is one entry per vertex, face and so on, and acts on whatever size the mesh has.
D8_EXTRA_TEST(Sq17SelectAllActionsToggleSelectDeselectInvert) {
  const std::vector<bool> none(6, false), all(6, true);
  const std::vector<bool> some = {false, true, false, false, true, false};
  const std::vector<bool> last = {false, false, false, false, false, true};
  const std::vector<bool> first = {true, false, false, false, false, false};
  d8test::Check(SelectAllAction(none, SelectAction::Toggle) == all, "toggle with nothing selected selects all six");
  d8test::Check(SelectAllAction(some, SelectAction::Toggle) == none, "toggle with two selected deselects all");
  d8test::Check(SelectAllAction(all, SelectAction::Toggle) == none, "toggle with everything selected deselects all");
  d8test::Check(SelectAllAction(last, SelectAction::Toggle) == none && SelectAllAction(first, SelectAction::Toggle) == none, "toggle with only the last, or only the first, selected still deselects all");
  d8test::Check(SelectAllAction(none, SelectAction::Select) == all && SelectAllAction(some, SelectAction::Select) == all && SelectAllAction(all, SelectAction::Select) == all, "select gives all selected from any state");
  d8test::Check(SelectAllAction(none, SelectAction::Deselect) == none && SelectAllAction(some, SelectAction::Deselect) == none && SelectAllAction(all, SelectAction::Deselect) == none, "deselect gives none selected from any state");
  const std::vector<bool> flipped = {true, false, true, true, false, true};
  d8test::Check(SelectAllAction(some, SelectAction::Invert) == flipped, "invert flips each element: 1 and 4 off, the others on");
  d8test::Check(SelectAllAction(SelectAllAction(some, SelectAction::Invert), SelectAction::Invert) == some, "inverting twice gives the original");
  d8test::Check(SelectAllAction(none, SelectAction::Invert) == all && SelectAllAction(all, SelectAction::Invert) == none, "invert of none is all and of all is none");
  const std::vector<bool> copy = some;
  SelectAllAction(some, SelectAction::Toggle);
  SelectAllAction(some, SelectAction::Invert);
  d8test::Check(some == copy, "the input mask is not modified");
  const std::vector<bool> empty;
  d8test::Check(SelectAllAction(empty, SelectAction::Toggle).empty() && SelectAllAction(empty, SelectAction::Invert).empty() && SelectAllAction(empty, SelectAction::Select).empty(), "an empty selection stays empty");
  const Mesh sheet = FlatSheet(3, 1.0);  // 16 vertices, 9 faces
  std::vector<bool> verts(size_t(sheet.raw().m_V.Count()), false);
  const std::vector<bool> r = SelectAllAction(verts, SelectAction::Toggle);
  d8test::Check(r.size() == 16 && CountTrue(r) == 16, "a vertex mask of a 3 x 3 sheet has 16 entries and toggles to 16 selected");
  verts[7] = true;
  d8test::Check(CountTrue(SelectAllAction(verts, SelectAction::Invert)) == 15 && CountTrue(SelectAllAction(verts, SelectAction::Toggle)) == 0, "with vertex 7 selected, invert leaves 15 selected and toggle none");
}

// Clause list for Select Random: (1) exactly floor(ratio * n + 0.5) elements are picked (n = 10, ratio 0.25: 3; n = 2, ratio 0.25: 1; n = 100, ratio 0.3: 30);
// (2) the same seed gives the same selection and another seed another one; (3) over many seeds every element is picked with probability ratio; (4) select adds
// the picked elements to the existing selection and the picks are drawn from all elements, selected or not; (5) deselect removes them; (6) ratio 0 changes nothing,
// ratio 1 selects (or deselects) everything; (7) an empty selection stays empty; (8) the input is not modified; (9) a ratio below 0, above 1 or not a number is refused.
D8_EXTRA_TEST(Sq17SelectRandomPicksTheExactCountDeterministically) {
  const std::vector<bool> none10(10, false);
  d8test::Check(CountTrue(SelectRandom(none10, 0.25, 7)) == 3, "n = 10 ratio 0.25: 2.5 picks round up to 3");
  d8test::Check(CountTrue(SelectRandom(std::vector<bool>(2, false), 0.25, 7)) == 1, "n = 2 ratio 0.25: 0.5 picks round up to 1");
  d8test::Check(CountTrue(SelectRandom(std::vector<bool>(10, false), 0.75, 3)) == 8, "n = 10 ratio 0.75: 7.5 picks round up to 8");
  d8test::Check(CountTrue(SelectRandom(std::vector<bool>(100, false), 0.3, 11)) == 30, "n = 100 ratio 0.3: exactly 30 picked");
  const std::vector<bool> none100(100, false);
  const std::vector<bool> a = SelectRandom(none100, 0.3, 1), b = SelectRandom(none100, 0.3, 1), c = SelectRandom(none100, 0.3, 2);
  d8test::Check(a == b, "the same seed gives the same selection");
  d8test::Check(a != c, "another seed gives another selection");
  // every element is picked with probability ratio: n = 20, ratio 0.25 (5 picks), 2000 seeds -> 500 +- 5 sigma (sigma = sqrt(2000 * 0.25 * 0.75) = 19.4)
  {
    std::vector<int> freq(20, 0);
    bool exact = true;
    for (unsigned seed = 0; seed < 2000; ++seed) {
      const std::vector<bool> s = SelectRandom(std::vector<bool>(20, false), 0.25, seed);
      exact = exact && CountTrue(s) == 5;
      for (int i = 0; i < 20; ++i) freq[size_t(i)] += s[size_t(i)] ? 1 : 0;
    }
    int lo = 1 << 30, hi = 0;
    for (const int f : freq) {
      lo = std::min(lo, f);
      hi = std::max(hi, f);
    }
    d8test::Check(exact && lo >= 403 && hi <= 597, W("2000 seeds, 5 of 20: every pick count is 5 and each element is picked 403..597 times (got %.0f..%.0f)", lo, hi));
  }
  // select adds to the selection, drawing from all elements: 50 selected of 100, 50 picks: the union has 50 + (picks among the 50 unselected) elements,
  // 75 on average (hypergeometric mean 25); drawing only from the unselected would always give 100, only from the selected always 50.
  {
    std::vector<bool> half(100, false);
    for (int i = 0; i < 50; ++i) half[size_t(i)] = true;
    double sum = 0;
    bool keeps = true;
    for (unsigned seed = 0; seed < 200; ++seed) {
      const std::vector<bool> s = SelectRandom(half, 0.5, seed, true);
      sum += CountTrue(s);
      for (int i = 0; i < 50; ++i) keeps = keeps && s[size_t(i)];
    }
    d8test::Check(keeps && sum / 200 > 74.2 && sum / 200 < 75.8, W("select keeps the old selection and the picks come from all elements: mean count %.2f (75 expected)", sum / 200));
  }
  // deselect removes the picks: 100 selected, ratio 0.4 -> 60 left; from the half selection the mean left is 50 - 20 = 30
  {
    d8test::Check(CountTrue(SelectRandom(std::vector<bool>(100, true), 0.4, 5, false)) == 60, "deselect with ratio 0.4 of 100 selected leaves 60");
    std::vector<bool> half(100, false);
    for (int i = 0; i < 50; ++i) half[size_t(i)] = true;
    double sum = 0;
    bool only_old = true;
    for (unsigned seed = 0; seed < 200; ++seed) {
      const std::vector<bool> s = SelectRandom(half, 0.4, seed, false);
      sum += CountTrue(s);
      for (int i = 50; i < 100; ++i) only_old = only_old && !s[size_t(i)];
    }
    d8test::Check(only_old && sum / 200 > 29.2 && sum / 200 < 30.8, W("deselect removes the picks that were selected: mean left %.2f (30 expected)", sum / 200));
  }
  d8test::Check(SelectRandom(none100, 0.0, 9) == none100 && SelectRandom(std::vector<bool>(100, true), 0.0, 9, false) == std::vector<bool>(100, true), "ratio 0 changes nothing");
  d8test::Check(CountTrue(SelectRandom(none100, 1.0, 9)) == 100 && CountTrue(SelectRandom(std::vector<bool>(100, true), 1.0, 9, false)) == 0, "ratio 1 selects, or deselects, everything");
  d8test::Check(SelectRandom({}, 0.5, 1).empty(), "an empty selection stays empty");
  const std::vector<bool> keep(none100);
  SelectRandom(none100, 0.5, 4);
  d8test::Check(none100 == keep, "the input is not modified");
  d8test::Check(Throws([&] { SelectRandom(none100, -0.01, 1); }) && Throws([&] { SelectRandom(none100, 1.01, 1); }) && Throws([&] { SelectRandom(none100, std::nan(""), 1); }), "a ratio of -0.01, 1.01 or NaN is refused");
}
