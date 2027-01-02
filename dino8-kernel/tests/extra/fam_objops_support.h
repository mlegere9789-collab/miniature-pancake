// Shared checks of the objops family: one function per clause kind, each looping over the cases of one Register row.
// Expected values are in data/fam_objops_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstddef>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/objops_sq29.h"
#include "fam_harness.h"
#include "fam_objops_types.h"
#include "test_registry.h"

namespace famob {

using namespace dino8::kernel;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) {
  const std::string msg = famh::Where(row, label, what.c_str());
  d8test::Check(ok, msg.c_str());
}

inline ElementFlags Fl(const std::vector<int>& v) {
  ElementFlags out;
  for (int x : v) out.push_back(x != 0);
  return out;
}

inline std::vector<int> Ints(const ElementFlags& f) {
  std::vector<int> out;
  for (bool b : f) out.push_back(b ? 1 : 0);
  return out;
}

inline std::vector<ElementEdge> Edges(const std::vector<int>& v) {
  std::vector<ElementEdge> out;
  for (std::size_t i = 0; i + 1 < v.size(); i += 2) out.emplace_back(v[i], v[i + 1]);
  return out;
}

inline std::vector<PointChain> Chains(const std::vector<int>& v) {
  std::vector<PointChain> out;
  for (std::size_t i = 0; i + 2 < v.size(); i += 3) out.push_back(PointChain{v[i], v[i + 1], v[i + 2] != 0});
  return out;
}

inline PickMode Mode(int m) { return m == 0 ? PickMode::Set : (m == 1 ? PickMode::Add : PickMode::Subtract); }

inline std::vector<int> Both(const VisibilityState& v) {
  std::vector<int> out = Ints(v.hidden);
  const std::vector<int> s = Ints(v.selected);
  out.insert(out.end(), s.begin(), s.end());
  return out;
}

// What each op reads (all lists are the Case fields): 
//  0 SelectAllElements(a, mode b0)            1 SelectMoreElements(count c0, edges b, a)   2 SelectLessElements(same)
//  3 SelectRandomElements(a, ratio x, seed, deselect c0)
//  4 SelectSimilarElements(values d, a, compare b0, threshold x)
//  5 SelectMirrorElements(partners b, a, extend c0)   6 MirrorPartners(names s)
//  7 HideElements(hidden a, selected b, unselected c0) -> hidden then selected   8 RevealElements(hidden a, selected b, select c0)
//  9 SelectChainNeighbours(total c0, chains b, a, next c1)   10 ToggleChainEnds(total c0, chains b, a, last c1)
// 11 CheckerDeselectElements(a, skip b0, nth b1, offset b2)   12 SelectHierarchyElements(parents b, a, children c0, extend c1)
// 13 BoxSelectPoints(x d, y e, a, mode b0, corners x y z w)   14 CircleSelectPoints(d, e, a, mode b0, centre x y, radius z)
// 15 LassoSelectPoints(d, e, a, mode b0, polygon f g)   16 SelectFacesByWinding(u d, v e, faces, ccw c0)
// 17 SelectTilePoints(u d, v e, tile b0 b1)   18 SelectSplitCorners(ids a, u d, v e, eps x)
// 19 ShortestPathElements(count c0, edges b, costs d, from c1, to c2)
inline std::vector<int> Run(const Case& k) {
  switch (k.op) {
    case 0: return Ints(SelectAllElements(Fl(k.a), static_cast<SelectAllMode>(k.b.at(0))));
    case 1: return Ints(SelectMoreElements(k.c.at(0), Edges(k.b), Fl(k.a)));
    case 2: return Ints(SelectLessElements(k.c.at(0), Edges(k.b), Fl(k.a)));
    case 3: return Ints(SelectRandomElements(Fl(k.a), k.x, k.seed, k.c.at(0) != 0));
    case 4: return Ints(SelectSimilarElements(k.d, Fl(k.a), static_cast<SimilarCompare>(k.b.at(0)), k.x));
    case 5: return Ints(SelectMirrorElements(k.b, Fl(k.a), k.c.at(0) != 0));
    case 6: return MirrorPartners(k.s);
    case 7: return Both(HideElements(Fl(k.a), Fl(k.b), k.c.at(0) != 0));
    case 8: return Both(RevealElements(Fl(k.a), Fl(k.b), k.c.at(0) != 0));
    case 9: return Ints(SelectChainNeighbours(k.c.at(0), Chains(k.b), Fl(k.a), k.c.at(1) != 0));
    case 10: return Ints(ToggleChainEnds(k.c.at(0), Chains(k.b), Fl(k.a), k.c.at(1) != 0));
    case 11: return Ints(CheckerDeselectElements(Fl(k.a), k.b.at(0), k.b.at(1), k.b.at(2)));
    case 12: return Ints(SelectHierarchyElements(k.b, Fl(k.a), k.c.at(0) != 0, k.c.at(1) != 0));
    case 13: return Ints(BoxSelectPoints(k.d, k.e, Fl(k.a), k.x, k.y, k.z, k.w, Mode(k.b.at(0))));
    case 14: return Ints(CircleSelectPoints(k.d, k.e, Fl(k.a), k.x, k.y, k.z, Mode(k.b.at(0))));
    case 15: return Ints(LassoSelectPoints(k.d, k.e, Fl(k.a), k.f, k.g, Mode(k.b.at(0))));
    case 16: return Ints(SelectFacesByWinding(k.d, k.e, k.faces, k.c.at(0) != 0));
    case 17: return Ints(SelectTilePoints(k.d, k.e, k.b.at(0), k.b.at(1)));
    case 18: return Ints(SelectSplitCorners(k.a, k.d, k.e, k.x));
    case 19: return ShortestPathElements(k.c.at(0), Edges(k.b), k.d, k.c.at(1), k.c.at(2));
    default: throw std::logic_error("unknown op in the table");
  }
}

inline std::string Show(const std::vector<int>& v) {
  std::string out;
  for (int x : v) out += std::to_string(x) + ",";
  return "[" + out + "]";
}

// Every case of clause group `g` returns exactly the expected list (and the group is not empty).
inline void CheckGroup(const char* row, const std::vector<Case>& cases, int g) {
  int seen = 0;
  for (const Case& k : cases) {
    if (k.grp != g || k.throws) continue;
    ++seen;
    try {
      const std::vector<int> got = Run(k);
      Ck(got == k.exp, row, k.label, "got " + Show(got) + " expected " + Show(k.exp));
    } catch (const std::exception& e) {
      Ck(false, row, k.label, std::string("the operation threw: ") + e.what());
    }
  }
  Ck(seen > 0, row, "group", "clause group " + std::to_string(g) + " has cases");
}

// Every case marked as refused throws std::invalid_argument (and no other exception type).
inline void CheckRefusals(const char* row, const std::vector<Case>& cases) {
  int seen = 0;
  for (const Case& k : cases) {
    if (!k.throws) continue;
    ++seen;
    bool refused = false;
    try {
      Run(k);
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (...) {
    }
    Ck(refused, row, k.label, "refused with an invalid-argument error");
  }
  Ck(seen > 0, row, "refusals", "the row has refusal cases");
}

}  // namespace famob
