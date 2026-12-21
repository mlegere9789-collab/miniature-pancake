// SQ17 mesh squad: object selection operators (by type, by name pattern, along the hierarchy, by shared collection) and the selection history. The expected
// selections are read off the fixture scene by hand; the history sequences are traced by hand in the comments.
#include <stdexcept>
#include <vector>

#include "dino8/kernel/select_sq17.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using Ids = std::vector<int>;
using Sel = std::vector<SelItem>;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// 0 "Cube" (type 1, root, collection 0), 1 "Cube.001" (type 1, child of 0, collection 0), 2 "Camera" (type 2, root, collection 1), 3 "Lamp.L" (type 3, child of 2,
// collections 0 and 1), 4 "Lamp.R" (type 3, child of 2, collection 1), 5 "cube_small" (type 1, child of 1, collection 2), 6 "Empty" (type 4, root, no collection)
std::vector<SceneObj> Scene() {
  return {{"Cube", 1, -1, {0}}, {"Cube.001", 1, 0, {0}}, {"Camera", 2, -1, {1}}, {"Lamp.L", 3, 2, {0, 1}}, {"Lamp.R", 3, 2, {1}}, {"cube_small", 1, 1, {2}}, {"Empty", 4, -1, {}}};
}

Sel S(std::initializer_list<SelItem> l) { return Sel(l); }

}  // namespace

// Clause list for Select by Type: (1) the objects of the type are selected: type 1 gives 0, 1, 5; type 3 gives 3, 4; a type nobody has gives none; (2) with extend
// the old selection stays (current 2, 6 gives 0, 1, 2, 5, 6), without it the old selection is dropped; (3) the result is sorted and has no duplicates (current 6, 2, 6,
// 1 with extend: 1, 2, 6 once each); (4) the scene is not changed; (5) an index outside the scene in the current selection is refused, extend or not.
D8_EXTRA_TEST(Sq17SelectByTypeSelectsEveryObjectOfTheType) {
  const std::vector<SceneObj> scene = Scene();
  d8test::Check(SelectObjectsByType(scene, 1, false, {}) == Ids({0, 1, 5}), "type 1: objects 0, 1, 5");
  d8test::Check(SelectObjectsByType(scene, 3, false, {}) == Ids({3, 4}) && SelectObjectsByType(scene, 4, false, {}) == Ids({6}) && SelectObjectsByType(scene, 2, false, {}) == Ids({2}), "type 3: 3, 4; type 4: 6; type 2: 2");
  d8test::Check(SelectObjectsByType(scene, 9, false, {2}).empty(), "a type nobody has, without extend: nothing selected (the old selection is dropped)");
  d8test::Check(SelectObjectsByType(scene, 9, true, {2, 6}) == Ids({2, 6}), "a type nobody has, with extend: the old selection stays");
  d8test::Check(SelectObjectsByType(scene, 1, true, {2, 6}) == Ids({0, 1, 2, 5, 6}), "type 1 with extend on 2, 6: 0, 1, 2, 5, 6");
  d8test::Check(SelectObjectsByType(scene, 1, false, {2, 6}) == Ids({0, 1, 5}), "type 1 without extend on 2, 6: only 0, 1, 5");
  d8test::Check(SelectObjectsByType(scene, 3, true, {6, 2, 6, 3}) == Ids({2, 3, 4, 6}), "unsorted current with repeats and an overlap: sorted, once each: 2, 3, 4, 6");
  d8test::Check(SelectObjectsByType({}, 1, true, {}).empty(), "an empty scene selects nothing");
  d8test::Check(Throws([&] { SelectObjectsByType(scene, 1, true, {7}); }) && Throws([&] { SelectObjectsByType(scene, 1, false, {-1}); }) && !Throws([&] { SelectObjectsByType(scene, 1, true, {6}); }), "a current index of 7 (scene size) or -1 is refused, 6 is fine");
  d8test::Check(scene.size() == 7 && scene[3].name == "Lamp.L", "the scene is unchanged");
}

// Clause list for Select Pattern: (1) a name must match the whole pattern; `*` is any run of characters (also none), `?` exactly one, `[abc]` one of the listed, `[a-c]` a range,
// `[!abc]` any other; (2) matching is case sensitive on request and otherwise ignores the case of A-Z; (3) extend keeps the old selection, otherwise it is dropped;
// (4) a pattern nobody matches selects nothing; the empty pattern matches only an empty name; (5) a `[` that has no closing `]` is an ordinary character; (6) the result is sorted and
// has no duplicates; a current index outside the scene is refused.
D8_EXTRA_TEST(Sq17SelectPatternMatchesNamesWithWildcards) {
  const std::vector<SceneObj> scene = Scene();
  const auto sel = [&](const char* pat, bool cs) { return SelectObjectsByPattern(scene, pat, cs, false, {}); };
  d8test::Check(sel("Cube*", true) == Ids({0, 1}), "Cube* (case sensitive): Cube, Cube.001 but not cube_small");
  d8test::Check(sel("cube*", false) == Ids({0, 1, 5}), "cube* ignoring case: 0, 1, 5");
  d8test::Check(sel("cube*", true) == Ids({5}), "cube* (case sensitive): only cube_small");
  d8test::Check(sel("Lamp.?", true) == Ids({3, 4}) && sel("Lamp.??", true).empty() && sel("Lamp?", true).empty(), "Lamp.? matches both lamps; two ? or no dot match none");
  d8test::Check(sel("Lamp.[LR]", true) == Ids({3, 4}) && sel("Lamp.[L]", true) == Ids({3}) && sel("Lamp.[!L]", true) == Ids({4}) && sel("Lamp.[!LR]", true).empty(), "sets: [LR] both, [L] only the left one, [!L] the right one, [!LR] none");
  d8test::Check(sel("Lamp.[l]", true).empty() && sel("Lamp.[l]", false) == Ids({3}), "[l] does not match L when case sensitive and does when not");
  d8test::Check(sel("[A-C]*", true) == Ids({0, 1, 2}) && sel("[a-c]*", false) == Ids({0, 1, 2, 5}) && sel("[a-c]*", true) == Ids({5}), "ranges: [A-C]* gives 0, 1, 2; [a-c]* ignoring case also cube_small; case sensitive only cube_small");
  d8test::Check(sel("*.0??", true) == Ids({1}) && sel("*.00", true).empty(), "*.0?? matches Cube.001 only; *.00 matches nothing");
  d8test::Check(sel("*", true) == Ids({0, 1, 2, 3, 4, 5, 6}) && sel("*a*", true) == Ids({2, 3, 4, 5}) && sel("*u*e*", true) == Ids({0, 1, 5}) && sel("*e*u*", true).empty(), "* matches all; *a* names with an a: 2, 3, 4, 5; *u*e* a u before an e: Cube, Cube.001, cube_small (and none with the e first)");
  d8test::Check(sel("Empty", true) == Ids({6}) && sel("Em?ty", true) == Ids({6}) && sel("Emp", true).empty() && sel("mpty", true).empty(), "the whole name must match: Empty yes, Emp and mpty no");
  d8test::Check(sel("", true).empty() && NameMatchesPattern("", "", true) && !NameMatchesPattern("", "x", true) && NameMatchesPattern("*", "", true) && !NameMatchesPattern("?", "", true), "the empty pattern matches only the empty name; * matches it, ? does not");
  d8test::Check(NameMatchesPattern("a[1", "a[1", true) && !NameMatchesPattern("a[1", "a1", true) && NameMatchesPattern("a[", "a[", true), "a [ without its ] is an ordinary character");
  d8test::Check(NameMatchesPattern("[a-c]", "a", true) && NameMatchesPattern("[a-c]", "b", true) && NameMatchesPattern("[a-c]", "c", true) && !NameMatchesPattern("[a-c]", "d", true) && !NameMatchesPattern("[a-c]", "-", true) && !NameMatchesPattern("[a-c]", "B", true) &&
                    NameMatchesPattern("[a-c]", "B", false) && NameMatchesPattern("[X-Z]", "z", false) && NameMatchesPattern("z", "Z", false) && NameMatchesPattern("Z", "z", false) && !NameMatchesPattern("z", "Z", true),
                "a range includes both ends and the letters between (a, b, c but not d or -); ignoring case B matches [a-c] and z matches Z in both directions, case sensitive it does not");
  d8test::Check(NameMatchesPattern("[a-cx]", "x", true) && NameMatchesPattern("[a-cx]", "b", true) && !NameMatchesPattern("[a-cx]", "y", true) && !NameMatchesPattern("[a]", "]", true) && NameMatchesPattern("[a]b", "ab", true) && !NameMatchesPattern("[a]", "ab", true),
                "a set can list a character after a range ([a-cx] takes x), its closing ] is not part of the set, and the text after the set must follow");
  d8test::Check(NameMatchesPattern("[a-]", "-", true) && NameMatchesPattern("[a-]", "a", true) && !NameMatchesPattern("[a-]", "b", true) && NameMatchesPattern("[]a]", "]", true), "a trailing - is a literal and a ] right after [ belongs to the set");
  d8test::Check(SelectObjectsByPattern(scene, "Lamp.L", true, true, {6}) == Ids({3, 6}) && SelectObjectsByPattern(scene, "Lamp.L", true, false, {6}) == Ids({3}), "extend keeps the old selection (3, 6), otherwise only the match (3)");
  d8test::Check(SelectObjectsByPattern(scene, "zzz", true, false, {6}).empty() && SelectObjectsByPattern(scene, "zzz", true, true, {6}) == Ids({6}), "no match: nothing, or with extend the old selection");
  d8test::Check(Throws([&] { SelectObjectsByPattern(scene, "*", true, true, {7}); }) && Throws([&] { SelectObjectsByPattern(scene, "*", true, false, {-1}); }), "a current index outside the scene is refused");
}

// Clause list for Select Hierarchy: (1) Parent selects the parent of the active object (1 -> 0, 5 -> 1, 3 -> 2), Child selects every direct child (0 -> 1, 2 -> 3 and 4, 1 -> 5;
// grandchildren are not included); (2) with extend the old selection stays, without it is dropped; (3) when nothing is found (a root asked for its parent, a leaf for its children)
// the selection stays exactly as it was; (4) the result is sorted without repeats; (5) an active object or a current index outside the scene is refused.
D8_EXTRA_TEST(Sq17SelectHierarchySelectsParentOrChildren) {
  const std::vector<SceneObj> scene = Scene();
  const auto up = [&](int a, bool ext, Ids cur) { return SelectObjectsInHierarchy(scene, a, HierarchyDirection::Parent, ext, cur); };
  const auto down = [&](int a, bool ext, Ids cur) { return SelectObjectsInHierarchy(scene, a, HierarchyDirection::Child, ext, cur); };
  d8test::Check(up(1, false, {}) == Ids({0}) && up(5, false, {}) == Ids({1}) && up(3, false, {}) == Ids({2}), "parent of 1 is 0, of 5 is 1, of 3 is 2");
  d8test::Check(down(0, false, {}) == Ids({1}) && down(2, false, {}) == Ids({3, 4}) && down(1, false, {}) == Ids({5}), "children of 0: 1; of 2: 3 and 4; of 1: 5 (not 0's grandchild 5)");
  d8test::Check(up(5, true, {6}) == Ids({1, 6}) && up(5, false, {6}) == Ids({1}) && down(2, true, {6, 0}) == Ids({0, 3, 4, 6}) && down(2, false, {6}) == Ids({3, 4}), "extend keeps the old selection, otherwise it is replaced");
  d8test::Check(up(0, false, {5, 6}) == Ids({5, 6}) && up(6, true, {1}) == Ids({1}) && down(6, false, {5, 6}) == Ids({5, 6}) && down(5, false, {4}) == Ids({4}), "a root has no parent and a leaf no children: the selection stays as it was");
  d8test::Check(up(0, false, {}).empty(), "nothing found and nothing selected: still empty");
  d8test::Check(down(2, true, {4, 3}) == Ids({3, 4}), "found objects already selected are not doubled");
  {
    // an object added last (index 7, a child of 2): it is found as a child like the others
    std::vector<SceneObj> more = Scene();
    more.push_back({"Late", 1, 2, {1}});
    d8test::Check(SelectObjectsInHierarchy(more, 2, HierarchyDirection::Child, false, {}) == Ids({3, 4, 7}) && SelectObjectsInHierarchy(more, 7, HierarchyDirection::Parent, false, {}) == Ids({2}), "an object added last (7, child of 2) is found among the children of 2, and its parent is 2");
  }
  d8test::Check(Throws([&] { up(7, false, {}); }) && Throws([&] { down(-1, false, {}); }) && Throws([&] { up(0, false, {9}); }), "an active object 7 or -1 and a current index 9 are refused");
}

// Clause list for Select Same Collection: (1) the objects sharing at least one collection with the source are selected, the source included: 3 (collections 0 and 1) gives 0, 1, 2, 3, 4;
// 0 gives 0, 1, 3; 4 gives 2, 3, 4; 5 gives 5; (2) with extend the old selection stays, otherwise it is dropped; (3) an object in no collection finds nothing and the selection stays as it
// was; (4) the result is sorted without repeats; (5) a source or a current index outside the scene is refused.
D8_EXTRA_TEST(Sq17SelectSameCollectionSelectsTheSharedCollections) {
  const std::vector<SceneObj> scene = Scene();
  const auto same = [&](int s, bool ext, Ids cur) { return SelectObjectsInSameCollection(scene, s, ext, cur); };
  d8test::Check(same(3, false, {}) == Ids({0, 1, 2, 3, 4}), "source 3 (collections 0 and 1): objects 0, 1, 2, 3, 4");
  d8test::Check(same(0, false, {}) == Ids({0, 1, 3}) && same(1, false, {}) == Ids({0, 1, 3}), "source 0 or 1 (collection 0): objects 0, 1, 3");
  d8test::Check(same(4, false, {}) == Ids({2, 3, 4}) && same(5, false, {}) == Ids({5}), "source 4 (collection 1): 2, 3, 4; source 5 (collection 2): only itself");
  d8test::Check(same(5, true, {6, 0}) == Ids({0, 5, 6}) && same(5, false, {6, 0}) == Ids({5}), "extend keeps the old selection (0, 6)");
  d8test::Check(same(6, false, {2}) == Ids({2}) && same(6, true, {0, 2}) == Ids({0, 2}), "an object in no collection finds nothing: the selection stays");
  {
    std::vector<SceneObj> more = Scene();
    more.push_back({"Late", 1, 2, {1}});
    d8test::Check(SelectObjectsInSameCollection(more, 4, false, {}) == Ids({2, 3, 4, 7}) && SelectObjectsInSameCollection(more, 7, false, {}) == Ids({2, 3, 4, 7}), "an object added last (7, collection 1) shares collection 1 with 2, 3, 4 and is found from them and as a source");
  }
  d8test::Check(Throws([&] { same(7, false, {}); }) && Throws([&] { same(-1, true, {}); }) && Throws([&] { same(0, true, {8}); }), "a source 7 or -1 and a current index 8 are refused");
}

// Clause list for UndoSelection: (1) the history starts with the empty selection and nothing to undo; (2) a recorded change is one step: undo returns the selection before it
// (a change of the objects, of the sub-objects and of the grips alike: kinds 0, 1, 2); (3) undo steps back through every change in reverse order and then answers nothing; (4) a
// selection equal to the current one (also in another order, or with a repeated item) is not a change and makes no step; (5) the same id of another kind is another item;
// (6) undo does not change what a step holds: the step before is returned exactly (sorted, no repeats); (7) the depths count the steps; (8) a change after an undo is a new step on top of
// the state undone to, and the undone steps are gone.
// Trace: record {obj 1}, {obj 1, obj 2}, {obj 1, obj 2, sub 4}, {sub 4, grip 0}, {sub 4, grip 0, obj 4}, {sub 4, grip 0, obj 5}: 6 steps; two undos give {obj 4, sub 4, grip 0} and {sub 4, grip 0};
// recording {obj 7} then makes 5 steps; undo gives {sub 4, grip 0}, {obj 1, obj 2, sub 4}, {obj 1, obj 2}, {obj 1}, {} and then nothing.
D8_EXTRA_TEST(Sq17UndoSelectionRevertsTheMostRecentSelectionChange) {
  SelectionHistory h;
  d8test::Check(h.Current().empty() && !h.CanUndo() && !h.CanRedo() && h.UndoDepth() == 0 && h.RedoDepth() == 0 && !h.Undo().has_value(), "a new history: empty selection, nothing to undo or redo");
  d8test::Check(!h.Record({}), "recording the empty selection again is no change");
  d8test::Check(h.Record(S({{0, 1}})) && h.Record(S({{0, 1}, {0, 2}})) && h.Record(S({{0, 1}, {0, 2}, {1, 4}})) && h.Record(S({{2, 0}, {1, 4}})), "four different selections are four changes");
  d8test::Check(h.UndoDepth() == 4 && h.CanUndo() && !h.CanRedo(), "four steps to undo");
  d8test::Check(!h.Record(S({{1, 4}, {2, 0}})) && !h.Record(S({{2, 0}, {1, 4}, {1, 4}})) && h.UndoDepth() == 4, "the same selection in another order, or with a repeat, is no change");
  d8test::Check(h.Record(S({{2, 0}, {1, 4}, {0, 4}})) && h.UndoDepth() == 5, "the same ids of another kind make a different selection: a change (5 steps)");
  d8test::Check(h.Record(S({{2, 0}, {1, 4}, {0, 5}})) && h.UndoDepth() == 6, "a selection of the same size with another id is a change too (6 steps)");
  auto u = h.Undo();
  d8test::Check(u && *u == S({{0, 4}, {1, 4}, {2, 0}}) && h.UndoDepth() == 5 && h.RedoDepth() == 1, "undo 1: back to {obj 4, sub 4, grip 0}");
  u = h.Undo();
  d8test::Check(u && *u == S({{1, 4}, {2, 0}}) && h.UndoDepth() == 4 && h.RedoDepth() == 2, "undo 2: back to {sub 4, grip 0}");
  d8test::Check(h.Record(S({{0, 7}})) && h.UndoDepth() == 5 && h.RedoDepth() == 0, "a new change after two undos is one new step on top of the state undone to (the two undone steps are gone)");
  u = h.Undo();
  d8test::Check(u && *u == S({{1, 4}, {2, 0}}) && h.UndoDepth() == 4, "undo of that change returns to {sub 4, grip 0}, not to a dropped step");
  u = h.Undo();
  d8test::Check(u && *u == S({{0, 1}, {0, 2}, {1, 4}}) && h.Current() == *u, "undo: back to {obj 1, obj 2, sub 4} (and Current agrees)");
  u = h.Undo();
  d8test::Check(u && *u == S({{0, 1}, {0, 2}}), "undo: {obj 1, obj 2}");
  u = h.Undo();
  d8test::Check(u && *u == S({{0, 1}}), "undo: {obj 1}");
  u = h.Undo();
  d8test::Check(u && u->empty() && !h.CanUndo() && h.UndoDepth() == 0 && h.RedoDepth() == 5, "undo: the empty selection, nothing more to undo");
  d8test::Check(!h.Undo().has_value() && h.UndoDepth() == 0, "undo with nothing left answers nothing");
  SelectionHistory g;
  g.Record(S({{1, 3}, {1, 1}, {1, 1}}));
  d8test::Check(g.Current() == S({{1, 1}, {1, 3}}) && g.UndoDepth() == 1, "a recorded selection is sorted without repeats");
}

// Clause list for RedoSelection: (1) redo reapplies, in order, the changes that were undone, and answers nothing at the end; (2) after redo the same steps can be undone again; (3) a new
// change after an undo drops the undone steps (redo then has nothing); (4) a recording that is no change after an undo keeps the redo steps; (5) with nothing undone, redo answers
// nothing; (6) a redone step is the selection as recorded, sorted by kind then id without repeats. Trace: steps {1}, {1,2}, {1,2,3}; undo twice (at {1}); redo gives {1,2}, then {1,2,3}, then nothing; undo once (at {1,2}) and record {9}: redo has nothing, the steps are {}, {1}, {1,2}, {9}.
D8_EXTRA_TEST(Sq17RedoSelectionReappliesUndoneChanges) {
  SelectionHistory h;
  d8test::Check(!h.Redo().has_value(), "a new history has nothing to redo");
  h.Record(S({{0, 1}}));
  h.Record(S({{0, 1}, {0, 2}}));
  h.Record(S({{0, 1}, {0, 2}, {0, 3}}));
  d8test::Check(!h.Redo().has_value() && h.RedoDepth() == 0, "with nothing undone, redo answers nothing");
  h.Undo();
  h.Undo();
  d8test::Check(h.Current() == S({{0, 1}}) && h.RedoDepth() == 2 && h.CanRedo(), "after two undos: at {obj 1} with 2 steps to redo");
  d8test::Check(!h.Record(S({{0, 1}})) && h.RedoDepth() == 2, "recording the current selection again is no change and keeps the redo steps");
  auto r = h.Redo();
  d8test::Check(r && *r == S({{0, 1}, {0, 2}}) && h.Current() == *r && h.RedoDepth() == 1 && h.UndoDepth() == 2, "redo 1: {obj 1, obj 2}");
  r = h.Redo();
  d8test::Check(r && *r == S({{0, 1}, {0, 2}, {0, 3}}) && !h.CanRedo() && h.UndoDepth() == 3, "redo 2: {obj 1, obj 2, obj 3}, nothing left to redo");
  d8test::Check(!h.Redo().has_value(), "redo past the end answers nothing");
  auto u = h.Undo();
  d8test::Check(u && *u == S({{0, 1}, {0, 2}}) && h.RedoDepth() == 1, "the redone steps can be undone again: back to {obj 1, obj 2}");
  {
    SelectionHistory n;
    n.Record(S({{1, 2}, {0, 9}, {1, 2}, {0, 3}}));
    n.Record(S({{0, 3}}));
    n.Undo();
    n.Undo();
    const auto back = n.Redo();
    d8test::Check(back && *back == S({{0, 3}, {0, 9}, {1, 2}}) && n.RedoDepth() == 1, "redo returns a step as recorded: sorted by kind then id, repeats dropped: {obj 3, obj 9, sub 2}");
  }
  d8test::Check(h.Record(S({{0, 9}})) && h.RedoDepth() == 0 && !h.CanRedo() && !h.Redo().has_value(), "a new change drops the undone step: nothing to redo");
  u = h.Undo();
  d8test::Check(u && *u == S({{0, 1}, {0, 2}}), "undo after the new change goes to {obj 1, obj 2}, not to the dropped step");
  u = h.Undo();
  d8test::Check(u && *u == S({{0, 1}}), "and then {obj 1}");
  u = h.Undo();
  d8test::Check(u && u->empty() && !h.Undo().has_value(), "then the empty selection, and the history has exactly the steps {}, {1}, {1,2}, {9}");
}

// Clause list for ClearUndoSelection: (1) after Clear no step can be undone or redone (depths 0 and 0), undo and redo answer nothing; (2) the current selection is kept (also when some steps
// were undone: the selection at that point stays current); (3) later changes record afresh and undo goes back only as far as the cleared state; (4) clearing a new history changes nothing;
// (5) clearing twice is the same as once; (6) a change after Clear and an undo drops the undone step as usual, and the selection kept by Clear is sorted without repeats. Trace: steps {1}, {1,2}, {3}; undo once (at {1,2}); Clear; Current {1,2}; undo none; record {5}; undo gives {1,2}; undo none.
D8_EXTRA_TEST(Sq17ClearUndoSelectionForgetsTheHistory) {
  SelectionHistory fresh;
  fresh.Clear();
  d8test::Check(fresh.Current().empty() && !fresh.CanUndo() && !fresh.CanRedo() && fresh.UndoDepth() == 0 && fresh.RedoDepth() == 0, "clearing a new history changes nothing");
  SelectionHistory h;
  h.Record(S({{0, 1}}));
  h.Record(S({{0, 1}, {0, 2}}));
  h.Record(S({{0, 3}}));
  h.Undo();
  d8test::Check(h.UndoDepth() == 2 && h.RedoDepth() == 1, "before clearing: 2 steps to undo, 1 to redo");
  h.Clear();
  d8test::Check(h.UndoDepth() == 0 && h.RedoDepth() == 0 && !h.CanUndo() && !h.CanRedo(), "after Clear no step can be undone or redone");
  d8test::Check(h.Current() == S({{0, 1}, {0, 2}}), "the selection at the time of Clear stays current");
  d8test::Check(!h.Undo().has_value() && !h.Redo().has_value() && h.Current() == S({{0, 1}, {0, 2}}), "undo and redo answer nothing and change nothing");
  h.Clear();
  d8test::Check(h.UndoDepth() == 0 && h.RedoDepth() == 0 && h.Current() == S({{0, 1}, {0, 2}}), "clearing twice is the same as once");
  d8test::Check(!h.Record(S({{0, 2}, {0, 1}})) && h.UndoDepth() == 0, "recording the current selection is still no change");
  d8test::Check(h.Record(S({{0, 5}})) && h.UndoDepth() == 1, "a new change after Clear records one step");
  auto u = h.Undo();
  d8test::Check(u && *u == S({{0, 1}, {0, 2}}) && !h.Undo().has_value(), "undo goes back to the cleared state and no further (not to {1} or {})");
  d8test::Check(h.Redo().has_value() && h.Current() == S({{0, 5}}), "and redo returns to {obj 5}");
  h.Undo();
  d8test::Check(h.Record(S({{0, 6}})) && h.RedoDepth() == 0 && h.UndoDepth() == 1, "a change after Clear and an undo drops the undone step as usual");
  SelectionHistory dup;
  dup.Record(S({{0, 4}, {0, 4}, {0, 2}}));
  dup.Clear();
  d8test::Check(dup.Current() == S({{0, 2}, {0, 4}}) && dup.UndoDepth() == 0, "the selection kept by Clear is the sorted one without repeats");
}
