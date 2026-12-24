#pragma once

// Undo history views (namespace dino8::kernel::ux):
//  * UndoTimeline: a linear history of labelled states that can be searched by label, jumped through in one step and saved with the document;
//  * DeltaDocument: a keyed document whose undo records hold only the entries an edit really changed.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dino8::kernel::ux {

// States are numbered 0 (the state before the first recorded edit) to Count() (the newest). Edit k (1-based) takes state k - 1 to state k and is
// shown under its label. Position() is the state the document is in now.
class UndoTimeline {
 public:
  // Records an edit: the redo part (edits after the position) is dropped, the edit is appended and becomes the current state. A label is trimmed;
  // an empty label becomes "Edit"; a line break inside a label becomes a blank. Returns the new position.
  int Record(const std::string& label);
  int Count() const { return static_cast<int>(labels_.size()); }
  int Position() const { return position_; }
  const std::string& LabelOfEdit(int k) const { return labels_[static_cast<size_t>(k) - 1]; }   // 1 <= k <= Count()
  // Edits whose label contains `query` (letter case ignored, ASCII), as edit numbers in increasing order. An empty (or blank) query matches all.
  std::vector<int> Search(const std::string& query) const;
  // Moves to the state after edit `state` (0 = before all of them) in one step. Returns the signed number of edits undone (negative) or redone
  // (positive); refuses (std::nullopt, nothing changes) a state outside 0..Count().
  std::optional<int> JumpTo(int state);
  bool Undo() { return position_ > 0 && JumpTo(position_ - 1).has_value(); }
  bool Redo() { return position_ < Count() && JumpTo(position_ + 1).has_value(); }

  // "position=<n>" then one "edit=<label>" per edit, oldest first. FromText gives the same timeline (labels, edit order, position, the redo tail
  // included); false (out untouched) if the position line is missing, repeated or not within 0..number of edits, or a line is neither of the two forms.
  std::string ToText() const;
  static bool FromText(const std::string& text, UndoTimeline& out);

 private:
  std::vector<std::string> labels_;
  int position_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class DeltaDocument {
 public:
  struct Change {
    std::string key;
    std::optional<std::string> value;   // the new value; std::nullopt removes the entry
  };
  struct EditCost {
    int entries = 0;               // keys whose value really changed (a change to the value an entry already has is dropped)
    std::uint64_t bytes = 0;       // sum over those keys of: key size + old value size (0 if it did not exist) + new value size (0 if removed)
  };
  // Loads an entry without recording anything (opening a file).
  void Load(const std::string& key, const std::string& value) { contents_[key] = value; }
  // Applies the changes in order (a key named twice ends with its last value) as one undoable edit. An edit that changes nothing is not recorded
  // (cost 0, 0). A new edit ends the redo chain.
  EditCost Apply(const std::string& label, const std::vector<Change>& changes);
  bool Undo();
  bool Redo();
  // Restores the document, in this object, to the state after `depth` edits of the history list (0 = as loaded): undoes or redoes as many edits as needed in one call. The list itself
  // is not changed (no entry is added, none is dropped), so every later state can still be restored afterwards. False (nothing changes) for a depth above UndoDepth() + RedoDepth().
  bool RestoreToDepth(size_t depth);
  const std::map<std::string, std::string>& Contents() const { return contents_; }
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }
  // Bytes held by all undo and redo records, by the same measure as EditCost::bytes.
  std::uint64_t HistoryBytes() const;
  std::string LastUndoLabel() const { return undo_.empty() ? "" : undo_.back().label; }

 private:
  struct Record {
    std::string label;
    std::vector<std::pair<std::string, std::pair<std::optional<std::string>, std::optional<std::string>>>> changes;   // key, (old, new)
  };
  void Swap(const Record& r, bool forward);
  std::map<std::string, std::string> contents_;
  std::vector<Record> undo_, redo_;
};

}  // namespace dino8::kernel::ux
