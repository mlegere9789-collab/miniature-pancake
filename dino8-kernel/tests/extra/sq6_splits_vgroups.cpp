// Register rows of the SPLIT remainder for the vertex-group operators of vertex_weights.h: Select Ungrouped (Extend and the three select modes),
// Assign to Vertex Group (selection, active group, weight default 1), Clean Vertex Group Weights (all groups, a subset, the inclusive limit),
// Remove from Vertex Group (active group, all groups, all vertices) and the tie case of Quantize Vertex Weights.
//
// Oracle: every membership table is written out by hand from the weights the test sets (which vertex has which weight in which group), the mesh is a
// 3 x 3 vertex grid whose faces and edges are listed by hand. Blender conventions that could not be read from the manual here (a quantize tie goes up, the
// clean limit is inclusive, the default tool weight is 1, select-mode flush) are the definitions the tests pin down and are flagged in the rows as
// recalled, needs owner check.
#include <cstdio>
#include <functional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/vertex_weights.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

// Membership of a vertex as "A:0.5,B:1" text in group order (a separate rendering of set.weights, written here).
std::string Members(const VertexGroupSet& set, int v) {
  std::string s;
  for (int g = 0; g < set.GroupCount(); ++g) {
    float w = 0;
    if (!set.Weight(v, g, w)) continue;
    if (!s.empty()) s += ",";
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", static_cast<double>(w));
    s += set.names[static_cast<size_t>(g)] + ":" + buf;
  }
  return s.empty() ? "-" : s;
}

std::string All(const VertexGroupSet& set) {
  std::string s;
  for (int v = 0; v < set.VertexCount(); ++v) s += (v ? " | " : "") + Members(set, v);
  return s;
}

bool Throws(const std::function<void()>& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// A 3 x 3 vertex grid: vertex (i, j) = 3 j + i; quads q0 (0,1,4,3), q1 (1,2,5,4), q2 (3,4,7,6), q3 (4,5,8,7).
Mesh Grid3() {
  Mesh m;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) m.raw().m_V.Append(ON_3fPoint(static_cast<float>(i), static_cast<float>(j), 0.0f));
  const int q[4][4] = {{0, 1, 4, 3}, {1, 2, 5, 4}, {3, 4, 7, 6}, {4, 5, 8, 7}};
  for (const auto& f : q) {
    ON_MeshFace face;
    for (int k = 0; k < 4; ++k) face.vi[k] = f[k];
    m.raw().m_F.Append(face);
  }
  return m;
}

using E = MeshEdgeKey;
}  // namespace

// D8-BLENDER-MESH-0141 (Select Ungrouped: Extend and the select modes). Grid3 with groups A {2, 3, 5} and B {6, 7 (vertex 7 at weight 0: still a member)}: the ungrouped
// vertices are U = {0, 1, 4, 8}. Mesh edges between two U vertices: (0,1) and (1,4) ((0,4) and (4,8) are diagonals); no face has all four corners in U.
//   Vertex mode: vertices 0 1 4 8, edges (0,1) (1,4), no face.   Edge mode: vertices 0 1 4 (8 has no complete edge), the same edges.   Face mode: nothing.
// Extend with vertex 2 selected before: U + {2}: Vertex mode vertices 0 1 2 4 8, edges (0,1) (1,2) (1,4); Edge mode 0 1 2 4 with the same edges; without Extend the 2 is dropped.
// With the groups A {2, 5, 6, 7}: U2 = {0, 1, 3, 4, 8}: Vertex mode vertices 0 1 3 4 8, edges (0,1) (0,3) (1,4) (3,4), face q0; Edge mode vertices 0 1 3 4, those edges, face q0;
// Face mode face q0 with the same four edges and corners.
D8_EXTRA_TEST(Sq6SplVgSelectUngroupedExtendAndModes) {
  const Mesh grid = Grid3();
  VertexGroupSet set(9);
  const int a = AddVertexGroup(set, "A"), b = AddVertexGroup(set, "B");
  AssignToGroup(set, a, {2, 3, 5}, 0.5f);
  AssignToGroup(set, b, {6}, 0.5f);
  AssignToGroup(set, b, {7}, 0.0f);
  d8test::Check(UngroupedVertices(set) == std::vector<int>({0, 1, 4, 8}), "the ungrouped vertices are 0 1 4 8 (a weight of 0 is still a member)");
  const std::vector<int> v0148 = {0, 1, 4, 8}, v014 = {0, 1, 4};
  const std::vector<E> e01_14 = {{0, 1}, {1, 4}};
  MeshSelection s = SelectUngrouped(grid, set, SelectMode::Vertex, false, {});
  d8test::Check(s.vertices == v0148 && s.edges == e01_14 && s.faces.empty(), "vertex mode: vertices 0 1 4 8, edges (0,1) (1,4), no face");
  s = SelectUngrouped(grid, set, SelectMode::Edge, false, {});
  d8test::Check(s.vertices == v014 && s.edges == e01_14 && s.faces.empty(), "edge mode: vertices 0 1 4 (8 has no complete edge), edges (0,1) (1,4)");
  s = SelectUngrouped(grid, set, SelectMode::Face, false, {});
  d8test::Check(s.vertices.empty() && s.edges.empty() && s.faces.empty(), "face mode: no complete face, nothing selected");
  s = SelectUngrouped(grid, set, SelectMode::Vertex, false, {2});
  d8test::Check(s.vertices == v0148, "without Extend the earlier selection (vertex 2) is dropped");
  s = SelectUngrouped(grid, set, SelectMode::Vertex, true, {2});
  d8test::Check(s.vertices == std::vector<int>({0, 1, 2, 4, 8}) && s.edges == std::vector<E>({{0, 1}, {1, 2}, {1, 4}}) && s.faces.empty(), "Extend, vertex mode: vertices 0 1 2 4 8, edges (0,1) (1,2) (1,4)");
  s = SelectUngrouped(grid, set, SelectMode::Edge, true, {2});
  d8test::Check(s.vertices == std::vector<int>({0, 1, 2, 4}) && s.edges == std::vector<E>({{0, 1}, {1, 2}, {1, 4}}), "Extend, edge mode: vertices 0 1 2 4 (8 still has no complete edge)");
  // a second grouping: A {2, 5, 6, 7}, so the ungrouped vertices are 0 1 3 4 8 and the face q0 is complete
  VertexGroupSet set2(9);
  const int a2 = AddVertexGroup(set2, "A");
  AssignToGroup(set2, a2, {2, 5, 6, 7}, 1.0f);
  const std::vector<E> q0 = {{0, 1}, {0, 3}, {1, 4}, {3, 4}};
  s = SelectUngrouped(grid, set2, SelectMode::Vertex, false, {});
  d8test::Check(s.vertices == std::vector<int>({0, 1, 3, 4, 8}) && s.edges == q0 && s.faces == std::vector<int>({0}), "vertex mode: vertices 0 1 3 4 8, the four edges of q0, face 0");
  s = SelectUngrouped(grid, set2, SelectMode::Edge, false, {});
  d8test::Check(s.vertices == std::vector<int>({0, 1, 3, 4}) && s.edges == q0 && s.faces == std::vector<int>({0}), "edge mode: vertices 0 1 3 4, four edges, face 0");
  s = SelectUngrouped(grid, set2, SelectMode::Face, false, {});
  d8test::Check(s.vertices == std::vector<int>({0, 1, 3, 4}) && s.edges == q0 && s.faces == std::vector<int>({0}), "face mode: face 0 with its four edges and corners (vertex 8 dropped)");
  // errors
  VertexGroupSet wrong(5);
  d8test::Check(Throws([&] { SelectUngrouped(grid, wrong, SelectMode::Vertex, false, {}); }) && Throws([&] { SelectUngrouped(grid, set, SelectMode::Vertex, true, {9}); }),
                "a group set of the wrong size and a previous vertex out of range are clear errors");
  // the selection is only computed: the group set is unchanged
  d8test::Check(Members(set, 0) == "-" && Members(set, 2) == "A:0.5" && Members(set, 7) == "B:0", "negative control: Select Ungrouped does not touch any weight");
}

// D8-BLENDER-OBJECT-0218 (Assign to Vertex Group: selection, active group, default weight 1). Six vertices, groups A (0) and B (1), B active. Selected vertices 0, 2, 3 (flags 101100):
// they become members of B with weight 1 (the default); A and the unselected vertices keep what they had (v1: A 0.25; v2: B 0.25 is replaced by 1). With weight 0.5 they get 0.5.
// Make A active: the same selection assigns to A (vertices 0 2 3 at weight 1, v1 keeps A 0.25). A weight of 1.5, a flag list of the wrong length and no active group are refused.
D8_EXTRA_TEST(Sq6SplVgAssignSelectedToActiveGroup) {
  VertexGroupSet set(6);
  const int a = AddVertexGroup(set, "A"), b = AddVertexGroup(set, "B");
  AssignToGroup(set, a, {1}, 0.25f);
  AssignToGroup(set, b, {2}, 0.25f);
  set.active = b;
  const std::vector<bool> sel = {true, false, true, true, false, false};
  VertexGroupSet w1 = set;
  AssignSelectedToActiveGroup(w1, sel);
  d8test::Check(All(w1) == "B:1 | A:0.25 | B:1 | B:1 | - | -", ("assign to B, default weight 1: " + All(w1)).c_str());
  VertexGroupSet w2 = set;
  AssignSelectedToActiveGroup(w2, sel, 0.5f);
  d8test::Check(All(w2) == "B:0.5 | A:0.25 | B:0.5 | B:0.5 | - | -", ("assign to B at 0.5: " + All(w2)).c_str());
  VertexGroupSet wa = set;
  wa.active = a;
  AssignSelectedToActiveGroup(wa, sel);
  d8test::Check(All(wa) == "A:1 | A:0.25 | A:1,B:0.25 | A:1 | - | -", ("assign to A when A is active: " + All(wa)).c_str());
  VertexGroupSet none = set;
  AssignSelectedToActiveGroup(none, std::vector<bool>(6, false));
  d8test::Check(All(none) == All(set), "negative control: nothing selected assigns nothing");
  VertexGroupSet before = set;
  d8test::Check(Throws([&] { AssignSelectedToActiveGroup(before, sel, 1.5f); }) && Throws([&] { AssignSelectedToActiveGroup(before, {true, false}); }) && All(before) == All(set),
                "a weight of 1.5 and a flag list of the wrong length are refused and change nothing");
  VertexGroupSet noactive(3);
  d8test::Check(Throws([&] { AssignSelectedToActiveGroup(noactive, {true, true, true}); }), "no vertex group at all: refused");
}

// D8-BLENDER-OBJECT-0220 (Clean Vertex Group Weights: all groups, a subset, an inclusive limit). Four vertices, groups A B C:
//   v0: A 0.05, B 0.5   v1: A 0.1, B 0.1   v2: A 0.3, C 0.08   v3: C 0.02;   limit 0.1 (a weight AT the limit goes too).
//  All groups, keep_single off:  v0 B:0.5 | v1 none | v2 A:0.3 | v3 none.
//  All groups, keep_single on:   v1 keeps A 0.1 (largest removed, tie -> lowest group), v3 keeps C 0.02; v0 and v2 as above.
//  Active group A only:          v0 B:0.5 | v1 B:0.1 | v2 A:0.3,C:0.08 | v3 C:0.02.
//  Subset {B, C}, keep off:      v0 A:0.05,B:0.5 | v1 A:0.1 | v2 A:0.3 | v3 none;  keep on: v3 keeps C:0.02, v1 still has A.
//  Limit 0.0 removes nothing here; a one-group scope gives what CleanGroup gives.
D8_EXTRA_TEST(Sq6SplVgCleanGroupsAllActiveSubset) {
  VertexGroupSet base(4);
  const int a = AddVertexGroup(base, "A"), b = AddVertexGroup(base, "B"), c = AddVertexGroup(base, "C");
  AssignToGroup(base, a, {0}, 0.05f); AssignToGroup(base, b, {0}, 0.5f);
  AssignToGroup(base, a, {1}, 0.1f);  AssignToGroup(base, b, {1}, 0.1f);
  AssignToGroup(base, a, {2}, 0.3f);  AssignToGroup(base, c, {2}, 0.08f);
  AssignToGroup(base, c, {3}, 0.02f);
  const float limit = 0.1f;
  VertexGroupSet s = base;
  CleanGroups(s, CleanScope::AllGroups, {}, limit, false);
  d8test::Check(All(s) == "B:0.5 | - | A:0.3 | -", ("all groups: " + All(s)).c_str());
  s = base;
  CleanGroups(s, CleanScope::AllGroups, {}, limit, true);
  d8test::Check(All(s) == "B:0.5 | A:0.1 | A:0.3 | C:0.02", ("all groups, keep single: " + All(s)).c_str());
  s = base;
  s.active = a;
  CleanGroups(s, CleanScope::ActiveGroup, {}, limit, false);
  d8test::Check(All(s) == "B:0.5 | B:0.1 | A:0.3,C:0.08 | C:0.02", ("active group A: " + All(s)).c_str());
  s = base;
  CleanGroups(s, CleanScope::Subset, {b, c}, limit, false);
  d8test::Check(All(s) == "A:0.05,B:0.5 | A:0.1 | A:0.3 | -", ("subset B C: " + All(s)).c_str());
  s = base;
  CleanGroups(s, CleanScope::Subset, {b, c}, limit, true);
  d8test::Check(All(s) == "A:0.05,B:0.5 | A:0.1 | A:0.3 | C:0.02", ("subset B C, keep single: " + All(s)).c_str());
  s = base;
  CleanGroups(s, CleanScope::AllGroups, {}, 0.0f, false);
  d8test::Check(All(s) == All(base), "negative control: limit 0 removes none of these weights");
  s = base;
  s.active = c;
  VertexGroupSet t = base;
  CleanGroups(s, CleanScope::ActiveGroup, {}, limit, true);
  CleanGroup(t, c, limit, true);
  d8test::Check(All(s) == All(t), "a one-group scope gives the single-group result");
  VertexGroupSet e = base;
  e.active = -1;
  d8test::Check(Throws([&] { CleanGroups(e, CleanScope::ActiveGroup, {}, limit, false); }) && Throws([&] { CleanGroups(e, CleanScope::Subset, {}, limit, false); }) &&
                    Throws([&] { CleanGroups(e, CleanScope::Subset, {7}, limit, false); }) && All(e) == All(base),
                "no active group, an empty subset and a group out of range are refused and change nothing");
}

// D8-BLENDER-OBJECT-0234 (Remove from Vertex Group: active group, all groups, all vertices). Four vertices, groups A B C, B active:
//   v0: A B C   v1: A B   v2: B   v3: A C.
//  Listed 0 1, defaults:                 v0 A,C | v1 A | v2 B | v3 A,C         (only the active group B, only listed vertices)
//  Listed 0 3, all groups:               v0 none | v1 A,B | v2 B | v3 none
//  Listed anything, all vertices:        v0 A,C | v1 A | v2 none | v3 A,C      (B emptied everywhere)
//  All groups and all vertices:          every vertex in no group.
D8_EXTRA_TEST(Sq6SplVgRemoveFromActiveAllGroupsAllVertices) {
  VertexGroupSet base(4);
  const int a = AddVertexGroup(base, "A"), b = AddVertexGroup(base, "B"), c = AddVertexGroup(base, "C");
  AssignToGroup(base, a, {0, 1, 3}, 1.0f);
  AssignToGroup(base, b, {0, 1, 2}, 1.0f);
  AssignToGroup(base, c, {0, 3}, 1.0f);
  base.active = b;
  VertexGroupSet s = base;
  RemoveFromGroups(s, {0, 1}, false, false);
  d8test::Check(All(s) == "A:1,C:1 | A:1 | B:1 | A:1,C:1", ("active group, listed vertices: " + All(s)).c_str());
  s = base;
  RemoveFromGroups(s, {0, 3}, true, false);
  d8test::Check(All(s) == "- | A:1,B:1 | B:1 | -", ("all groups, listed vertices: " + All(s)).c_str());
  s = base;
  RemoveFromGroups(s, {1}, false, true);
  d8test::Check(All(s) == "A:1,C:1 | A:1 | - | A:1,C:1", ("active group, all vertices: " + All(s)).c_str());
  s = base;
  RemoveFromGroups(s, {}, true, true);
  d8test::Check(All(s) == "- | - | - | -", ("all groups, all vertices: " + All(s)).c_str());
  s = base;
  RemoveFromGroups(s, {2, 3}, false, false);
  d8test::Check(All(s) == "A:1,B:1,C:1 | A:1,B:1 | - | A:1,C:1", ("listed 2 3, active B: v3 was not in B, so only v2 changes: " + All(s)).c_str());
  VertexGroupSet bad = base;
  d8test::Check(Throws([&] { RemoveFromGroups(bad, {9}, false, false); }) && All(bad) == All(base), "a vertex out of range is refused and nothing is removed");
  VertexGroupSet noactive = base;
  noactive.active = -1;
  d8test::Check(Throws([&] { RemoveFromGroups(noactive, {0}, false, false); }), "no active group: the default mode is refused");
  RemoveFromGroups(noactive, {0}, true, false);
  d8test::Check(Members(noactive, 0) == "-" && Members(noactive, 1) == "A:1,B:1", "no active group: all-groups mode still works");
}

// D8-BLENDER-OBJECT-0232 (Quantize Vertex Weights, the tie case). Quantize is round(w x steps) / steps with a tie (w x steps = k + 1/2) going UP (floor(x + 1/2); the
// tie rule is recalled, needs owner check). Exactly representable weights: 2 steps: 0.25 -> 0.5, 0.75 -> 1; 4 steps: 0.125 -> 0.25, 0.375 -> 0.5, 0.625 -> 0.75, 0.875 -> 1.
// Round half to even would give 0, 1, 0.5 (2.5 -> 2), 0.5, 1 for 0.125 / 0.375 / 0.625 / 0.875, so the 0.625 and 0.125 cases tell the two rules apart. Away from a tie
// 0.3 -> 0.25 (4 steps). Quantizing twice changes nothing more.
D8_EXTRA_TEST(Sq6SplVgQuantizeTieRoundsUp) {
  auto run = [](const std::vector<float>& ws, int steps) {
    VertexGroupSet set(static_cast<int>(ws.size()));
    const int g = AddVertexGroup(set, "G");
    for (size_t v = 0; v < ws.size(); ++v) AssignToGroup(set, g, {static_cast<int>(v)}, ws[v]);
    QuantizeGroup(set, g, steps);
    std::vector<float> out;
    for (size_t v = 0; v < ws.size(); ++v) {
      float w = -1;
      set.Weight(static_cast<int>(v), g, w);
      out.push_back(w);
    }
    return out;
  };
  d8test::Check(run({0.25f, 0.75f}, 2) == std::vector<float>({0.5f, 1.0f}), "2 steps: the ties 0.25 and 0.75 go up to 0.5 and 1");
  d8test::Check(run({0.125f, 0.375f, 0.625f, 0.875f}, 4) == std::vector<float>({0.25f, 0.5f, 0.75f, 1.0f}), "4 steps: the ties 0.125 0.375 0.625 0.875 go up to 0.25 0.5 0.75 1");
  d8test::Check(run({0.3f}, 4) == std::vector<float>({0.25f}), "away from a tie: 0.3 with 4 steps -> 0.25");
  const std::vector<float> once = run({0.125f, 0.375f, 0.625f, 0.875f, 0.3f}, 4);
  d8test::Check(run(once, 4) == once, "negative control: quantizing a quantized group changes nothing");
  d8test::Check(run({0.625f}, 4) != std::vector<float>({0.5f}), "negative control: round half to even (0.625 -> 0.5) is not what the operator does");
}
