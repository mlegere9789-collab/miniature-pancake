// Node-editor document state with undo (census 20): nodes with selection, mute, collapse, preview, option and socket-visibility state, links,
// zone pairs, per-node ordered item lists, and the create / remove / duplicate / toggle / select operators that change them. Every operator
// that changes the document stores one undo step; an operator that changes nothing stores none. Pure data, so a table can drive it.
// Invalid arguments throw std::invalid_argument; an operator that has no valid target returns false (or 0) and leaves the document alone.
#pragma once

#include <cstddef>
#include <vector>

namespace dino8::kernel::nodeeditor_census20 {

enum class NodeFlag { Muted = 0, Collapsed = 1, Preview = 2, Options = 3, HideSockets = 4 };
enum class SelectMode { Replace = 0, Extend = 1, Toggle = 2 };
enum class SelectAllAction { Select = 0, Deselect = 1, Invert = 2, Toggle = 3 };

constexpr int kMaxItems = 8;       // an item list holds at most this many items
constexpr double kZoneGap = 300.0;  // the output node of a zone sits this far to the right of its input node
constexpr int kZoneKinds = 4;       // zone kinds 1..4

struct EditorNode {
  int id = 0;
  int type = 0;
  double x = 0, y = 0;
  bool selected = false, muted = false, collapsed = false, preview = true, options = true, hide_sockets = false;
  int partner = 0;           // the other node of a zone pair, 0 when none
  std::vector<int> items;    // item serials, in list order
  int active_item = -1;      // index into items, -1 when the list is empty
  int next_serial = 1;
};
struct EditorLink {
  int from_node = 0, from_socket = 0, to_node = 0, to_socket = 0;
};
struct EditorDoc {
  std::vector<EditorNode> nodes;
  std::vector<EditorLink> links;
  int active = 0;
  int next_id = 1;
};

// The node type codes of a zone of the given kind (1..4): input 100 * kind + 1, output 100 * kind + 2.
int ZoneInputType(int kind);
int ZoneOutputType(int kind);

class EditorSession {
 public:
  const EditorDoc& Doc() const { return doc_; }
  std::size_t UndoDepth() const { return undo_.size(); }

  // New node of a positive type code at (x, y): it is the only selected node and the active node. Returns its id.
  int AddNode(int type, double x, double y);
  // New zone pair of a kind 1..4: input at (x, y), output kZoneGap to the right, each the partner of the other, both selected (all others
  // deselected), the input active. Returns the input id.
  int AddZone(int kind, double x, double y);
  // New link between existing different nodes; a duplicate link or an unknown node returns false.
  bool AddLink(int from_node, int from_socket, int to_node, int to_socket);
  // Removes every selected node and every link that touches one; a zone partner left behind loses its partner; the active node is cleared
  // when it was removed. Returns false when nothing is selected.
  bool DeleteSelected();
  // Copies every selected node (new ids, same values, moved by (dx, dy)), copies the links whose two ends are both selected, deselects the
  // sources, selects the copies; the active node becomes the copy of the old active node, or the last copy. Returns the number of copies.
  int DuplicateSelected(double dx, double dy);
  // Flips the flag of every selected node. Returns false when nothing is selected.
  bool ToggleFlag(NodeFlag flag);
  // Select by id: Replace (only that node; id 0 deselects all), Extend (adds it), Toggle (flips it). The node becomes active when it ends up
  // selected. An unknown nonzero id returns false.
  bool Select(int id, SelectMode mode);
  bool SelectAll(SelectAllAction action);
  // Item list of a node whose type code equals kind: add after the active item (it becomes active), move one step, remove.
  bool AddItem(int node, int kind);
  bool MoveItem(int node, int kind, int index, int step);
  bool RemoveItem(int node, int kind, int index);
  // Restores the document as it was before the latest step. Returns false when there is no step.
  bool Undo();

 private:
  EditorNode* Find(int id);
  EditorNode* FindOfKind(int id, int kind);
  void Commit(const EditorDoc& before);
  EditorDoc doc_;
  std::vector<EditorDoc> undo_;
};

}  // namespace dino8::kernel::nodeeditor_census20
