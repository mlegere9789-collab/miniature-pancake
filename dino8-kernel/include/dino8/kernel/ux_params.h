#pragma once

// The layout of a parameter list as pure logic (namespace dino8::kernel::ux): parameters sit in groups the user defines and orders; each parameter can be
// hidden, pinned to the top of its group, carry a help text, and be moved within its group or sorted. Every dialog that lists parameters takes its
// order from this one layout, so the order is the same everywhere.

#include <optional>
#include <string>
#include <vector>

namespace dino8::kernel::ux {

class ParameterLayout {
 public:
  static constexpr const char* kDefaultGroup = "Other";   // always exists, first group at the start; cannot be removed or renamed

  ParameterLayout();
  // --- groups ---
  // A new group goes to the end of the group order. False (unchanged) for a name that is empty after trimming blanks, or that already exists (letter case
  // ignored for ASCII). Names are kept as written, trimmed.
  bool AddGroup(const std::string& name);
  // Moves a group to position `index` (0 = first) in the group order; the others keep their order. False for an unknown group or an index outside 0..Count-1.
  bool MoveGroup(const std::string& name, int index);
  // Removes a group; its parameters move to the default group, after the ones already there, in their own order. False for an unknown group or the default group.
  bool RemoveGroup(const std::string& name);
  std::vector<std::string> Groups() const;     // in order
  // --- parameters ---
  // Adds a parameter (a name unique ignoring ASCII letter case, not empty after trimming) at the end of a group; false for a repeat, an empty name or an
  // unknown group.
  bool AddParameter(const std::string& name, const std::string& group);
  bool SetGroup(const std::string& name, const std::string& group);   // moves it to the end of that group; false for an unknown name or group
  bool SetHidden(const std::string& name, bool hidden);               // false for an unknown name
  bool SetPinned(const std::string& name, bool pinned);
  bool SetHelp(const std::string& name, const std::string& text);     // inline help shown with the parameter (any text, kept as it is)
  std::string Help(const std::string& name) const;                    // "" if none or unknown
  // Moves a parameter to position `index` among the parameters of its own group (0 = first, counting hidden and pinned ones); false for an unknown name or an
  // index outside the group.
  bool MoveParameter(const std::string& name, int index);
  // Sorts the parameters of a group by name (ASCII letter case ignored; ties keep their order) ascending or descending. False for an unknown group.
  bool SortGroup(const std::string& group, bool ascending);
  size_t ParameterCount() const { return params_.size(); }

  struct Row {
    std::string group;
    std::string name;
    bool pinned = false;
    std::string help;
  };
  // What a dialog shows: groups in order; inside a group the pinned parameters first, then the others, each part in the group's own order; hidden parameters
  // are left out (shown with `show_hidden`), and a group with nothing to show is left out. With `only` given, just the parameters named there (any letter
  // case) are listed, in the same relative order as in the full list.
  std::vector<Row> Display(bool show_hidden = false, const std::vector<std::string>* only = nullptr) const;

  // Text: "group=<name>" lines in group order, then one "param=<name>|<group>|<hidden 0/1>|<pinned 0/1>|<help>" line per parameter in the order of
  // the groups and inside each group. Help may not contain a line break (it becomes a blank when set).
  std::string ToText() const;
  static bool FromText(const std::string& text, ParameterLayout& out);   // false (out untouched) for a malformed, repeated or inconsistent line

 private:
  struct Param { std::string name, group, help; bool hidden = false, pinned = false; };
  int FindParam(const std::string& name) const;
  int FindGroup(const std::string& name) const;
  std::vector<std::string> groups_;
  std::vector<Param> params_;   // all parameters; within one group their relative order is the group's order
};

}  // namespace dino8::kernel::ux
