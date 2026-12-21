#pragma once

// Wave 17 mesh squad: object selection helpers (by type, by name pattern, along the parent hierarchy, by shared collection) and the selection history behind
// UndoSelection, RedoSelection and ClearUndoSelection. Headless logic on plain data; nothing here changes the scene.

#include <optional>
#include <string>
#include <vector>

namespace dino8::kernel {

// One selected thing: kind 0 object, 1 sub-object (a vertex, edge or face of an object), 2 grip (a control point); `id` identifies it within its kind.
struct SelItem {
  int kind = 0;
  int id = 0;
  bool operator==(const SelItem& o) const { return kind == o.kind && id == o.id; }
  bool operator<(const SelItem& o) const { return kind != o.kind ? kind < o.kind : id < o.id; }
};

// The steps of selection change. The history starts with the empty selection as its only entry. Record adds a new selection (items sorted, duplicates dropped) after
// a change; a selection equal to the current one is not a change and is not recorded; recording after undo drops every step that was undone. Undo moves one step
// back and returns the selection to restore (nothing when at the first step); Redo moves one step forward again (nothing when at the last step). Clear forgets every
// step, undo and redo, and keeps the current selection as the only entry.
class SelectionHistory {
 public:
  bool Record(std::vector<SelItem> selection);
  std::optional<std::vector<SelItem>> Undo();
  std::optional<std::vector<SelItem>> Redo();
  void Clear();
  bool CanUndo() const { return pos_ > 0; }
  bool CanRedo() const { return pos_ + 1 < steps_.size(); }
  size_t UndoDepth() const { return pos_; }
  size_t RedoDepth() const { return steps_.size() - 1 - pos_; }
  const std::vector<SelItem>& Current() const { return steps_[pos_]; }

 private:
  std::vector<std::vector<SelItem>> steps_{std::vector<SelItem>()};
  size_t pos_ = 0;
};

// An object of the scene as the selection operators see it: its name, a type number, the index of its parent (-1 for none) and the collections it is in.
struct SceneObj {
  std::string name;
  int type = 0;
  int parent = -1;
  std::vector<int> collections;
};

// Select by Type: the objects of type `type`. With `extend` the objects of `current` stay selected too, without it the old selection is dropped. The result is sorted
// without duplicates. Throws std::invalid_argument for an index of `current` outside the scene.
std::vector<int> SelectObjectsByType(const std::vector<SceneObj>& scene, int type, bool extend, const std::vector<int>& current);

// Name matching with the shell wildcards: `*` any run of characters (also none), `?` exactly one, `[abc]` one of the listed characters, `[a-c]` a range, `[!abc]` any
// character but those listed; a `[` without its closing `]` is an ordinary character. The whole name must match. Without `case_sensitive` letters compare equal
// whatever their case (A to Z only).
bool NameMatchesPattern(const std::string& pattern, const std::string& name, bool case_sensitive);

// Select Pattern: the objects whose name matches the pattern; extend and result as in SelectObjectsByType. Throws std::invalid_argument for a bad index in `current`.
std::vector<int> SelectObjectsByPattern(const std::vector<SceneObj>& scene, const std::string& pattern, bool case_sensitive, bool extend, const std::vector<int>& current);

// Select Hierarchy relative to the active object: Parent finds its parent, Child its direct children (every object whose parent it is). When something is found the
// result is that (plus `current` with `extend`); when nothing is found (no parent, no children) the selection stays as it was. Sorted, no duplicates. Throws
// std::invalid_argument for an active object or an index of `current` outside the scene.
enum class HierarchyDirection { Parent, Child };
std::vector<int> SelectObjectsInHierarchy(const std::vector<SceneObj>& scene, int active, HierarchyDirection direction, bool extend, const std::vector<int>& current);

// Select Same Collection: the objects that share at least one collection with `source` (the source included); an object in no collection finds nothing and the
// selection stays as it was. Extend, result and errors as above (a source outside the scene is refused too).
std::vector<int> SelectObjectsInSameCollection(const std::vector<SceneObj>& scene, int source, bool extend, const std::vector<int>& current);

}  // namespace dino8::kernel
