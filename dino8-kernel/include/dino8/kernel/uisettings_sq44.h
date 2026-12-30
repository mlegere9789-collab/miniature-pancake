// Kernel model of user-interface settings: typed properties with declared ranges, keymaps, workspace tabs and a
// properties-editor context, all behind one undo/redo history (closed rules written for Dino 8; no vendor code).
// Every command either succeeds and records one undo step, or is refused with a message and changes nothing.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace dino8 {
namespace kernel {
namespace uisettings {

struct Outcome {
  bool ok = false;
  std::string message;  // set when refused
  std::string detail;   // set by commands that return something (a new id, a new name, a list)
};

enum class Kind { Boolean, Integer, Float, String, Enum };

struct Decl {
  Kind kind = Kind::Boolean;
  long long lo = 0, hi = 0;    // integer range (inclusive); for an enum the item index range
  double flo = 0, fhi = 0;     // float range (inclusive)
  std::size_t max_len = 0;     // string length limit
  std::vector<std::string> items;
};

struct Value {
  long long i = 0;  // boolean (0/1), integer, enum item index
  double d = 0;
  std::string s;
};

struct KeyItem {
  int id = 0;
  std::string op, key, mods;  // mods in canonical order c, s, a or "-"
  bool factory = false, removed = false;
  std::string fop, fkey, fmods;  // the factory definition of a factory item
};

struct KeyMap {
  std::string name;
  std::vector<KeyItem> items;
};

struct Workspace {
  std::string name;
  bool pinned = false;
};

struct State {
  std::vector<Value> values;  // one per declared property, in declaration order
  std::vector<bool> is_set;
  std::vector<KeyMap> keymaps;
  int next_id = 1;
  std::vector<Workspace> workspaces;
  std::size_t active = 0;
  std::string status_text;
  std::vector<std::string> contexts;
  std::size_t context = 0;
  bool context_pinned = false;
  std::string filter;
};

class Model {
 public:
  // ---- setup (not undoable; each clears the undo and redo history) ----
  Outcome DeclareBool(const std::string& name, bool def);
  Outcome DeclareInt(const std::string& name, long long lo, long long hi, long long def);
  Outcome DeclareFloat(const std::string& name, double lo, double hi, double def);
  Outcome DeclareString(const std::string& name, std::size_t max_len, const std::string& def);
  Outcome DeclareEnum(const std::string& name, const std::vector<std::string>& items, std::size_t def_index);
  Outcome DefineKeymap(const std::string& name);
  Outcome DefineFactoryItem(const std::string& map, const std::string& op, const std::string& key, const std::string& mods);
  Outcome DefineWorkspace(const std::string& name);
  Outcome DefineContexts(const std::vector<std::string>& names);

  // ---- property commands ----
  Outcome SetBool(const std::string& name, bool v);
  Outcome SetInt(const std::string& name, long long v);
  Outcome SetFloat(const std::string& name, double v);
  Outcome SetString(const std::string& name, const std::string& v);
  Outcome SetEnum(const std::string& name, const std::string& item);
  Outcome Toggle(const std::string& name);
  Outcome CycleInt(const std::string& name, bool forward, bool wrap);
  Outcome CycleEnum(const std::string& name, bool forward, bool wrap);
  Outcome ScaleInt(const std::string& name, double factor);
  Outcome ScaleFloat(const std::string& name, double factor);
  Outcome ResetToDefault(const std::string& name);
  Outcome Unset(const std::string& name);
  Outcome OperatorDefaults(const std::string& prefix);
  // text of a property's value ("true", "12", "0.25", a quoted string, an item name) and whether it was set by a command
  Outcome Describe(const std::string& name) const;
  Outcome IsSet(const std::string& name) const;

  // ---- keymap commands ----
  Outcome KeyitemAdd(const std::string& map, const std::string& op, const std::string& key, const std::string& mods);
  Outcome KeyitemRemove(const std::string& map, int id);
  Outcome KeyitemEdit(const std::string& map, int id, const std::string& key, const std::string& mods);
  Outcome KeyitemRestore(const std::string& map, int id);
  Outcome KeymapRestore(const std::string& map);
  Outcome Conflicts(const std::string& map) const;
  Outcome ListKeymap(const std::string& map) const;
  std::string ExportKeymaps() const;
  Outcome ImportKeymaps(const std::string& text);

  // ---- workspace commands ----
  Outcome WorkspaceDuplicate(const std::string& name);
  Outcome WorkspaceDelete(const std::string& name);
  Outcome WorkspaceToFront(const std::string& name);
  Outcome WorkspaceToBack(const std::string& name);
  Outcome WorkspaceCycle(bool forward);
  Outcome ScreenSet(const std::string& name);
  Outcome ScenePinToggle(const std::string& name);
  Outcome StatusTextSet(const std::string& text);
  std::string ListWorkspaces() const;

  // ---- properties editor commands ----
  Outcome TogglePin();
  Outcome SpaceContextCycle(bool forward);
  Outcome ContextChange(const std::string& name);
  Outcome StartFilter(const std::string& text);
  Outcome ClearFilter();
  std::string DescribeEditor() const;

  // ---- history ----
  Outcome Undo();
  Outcome Redo();
  std::size_t UndoDepth() const { return undo_.size(); }
  std::size_t RedoDepth() const { return redo_.size(); }
  const State& state() const { return state_; }

 private:
  Outcome Commit(const State& next, const std::string& detail = std::string());
  void ClearHistory();
  const Decl* Lookup(const std::string& name, Kind kind, Outcome& fail, std::size_t& index) const;
  Outcome AddDecl(const std::string& name, const Decl& d, const Value& def);
  Outcome WriteValue(const std::string& name, Kind kind, const Value& v, bool mark_set);

  std::vector<std::string> decl_names_;
  std::vector<Decl> decls_;
  std::vector<Value> defaults_;
  State state_;
  std::vector<State> undo_, redo_;
};

}  // namespace uisettings
}  // namespace kernel
}  // namespace dino8
