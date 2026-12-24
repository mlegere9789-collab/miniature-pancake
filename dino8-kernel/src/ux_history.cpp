#include "dino8/kernel/ux_history.h"

#include <cctype>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

std::string Trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string CleanLabel(const std::string& raw) {
  std::string s = Trim(raw);
  for (char& c : s) if (c == '\n' || c == '\r') c = ' ';
  return s.empty() ? "Edit" : s;
}

}  // namespace

int UndoTimeline::Record(const std::string& label) {
  labels_.resize(static_cast<size_t>(position_));
  labels_.push_back(CleanLabel(label));
  position_ = static_cast<int>(labels_.size());
  return position_;
}

std::vector<int> UndoTimeline::Search(const std::string& query) const {
  const std::string q = Lower(Trim(query));
  std::vector<int> hits;
  for (size_t i = 0; i < labels_.size(); ++i) {
    if (q.empty() || Lower(labels_[i]).find(q) != std::string::npos) hits.push_back(static_cast<int>(i) + 1);
  }
  return hits;
}

std::optional<int> UndoTimeline::JumpTo(int state) {
  if (state < 0 || state > Count()) return std::nullopt;
  const int moved = state - position_;
  position_ = state;
  return moved;
}

std::string UndoTimeline::ToText() const {
  std::string s = "position=" + std::to_string(position_) + "\n";
  for (const std::string& l : labels_) s += "edit=" + l + "\n";
  return s;
}

bool UndoTimeline::FromText(const std::string& text, UndoTimeline& out) {
  UndoTimeline t;
  bool have_pos = false;
  int pos = 0;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind("position=", 0) == 0) {
      if (have_pos) return false;
      const std::string v = line.substr(9);
      if (v.empty() || v.size() > 9) return false;
      for (char c : v) if (!std::isdigit(static_cast<unsigned char>(c))) return false;
      pos = std::stoi(v);
      have_pos = true;
    } else if (line.rfind("edit=", 0) == 0) {
      t.labels_.push_back(line.substr(5));
    } else {
      return false;
    }
  }
  if (!have_pos || pos > t.Count()) return false;
  t.position_ = pos;
  out = t;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
DeltaDocument::EditCost DeltaDocument::Apply(const std::string& label, const std::vector<Change>& changes) {
  Record rec;
  rec.label = label;
  std::map<std::string, size_t> index;   // key -> position in rec.changes
  for (const Change& c : changes) {
    const auto it = contents_.find(c.key);
    const std::optional<std::string> old = it == contents_.end() ? std::nullopt : std::optional<std::string>(it->second);
    const auto ix = index.find(c.key);
    if (ix == index.end()) {
      index[c.key] = rec.changes.size();
      rec.changes.push_back({c.key, {old, c.value}});
    } else {
      rec.changes[ix->second].second.second = c.value;
    }
    if (c.value) contents_[c.key] = *c.value;
    else contents_.erase(c.key);
  }
  // Drop the keys that ended with the value they started with.
  std::vector<std::pair<std::string, std::pair<std::optional<std::string>, std::optional<std::string>>>> kept;
  EditCost cost;
  for (auto& ch : rec.changes) {
    if (ch.second.first == ch.second.second) continue;
    cost.entries += 1;
    cost.bytes += ch.first.size() + (ch.second.first ? ch.second.first->size() : 0) + (ch.second.second ? ch.second.second->size() : 0);
    kept.push_back(ch);
  }
  if (kept.empty()) return cost;
  rec.changes = kept;
  redo_.clear();
  undo_.push_back(rec);
  return cost;
}

void DeltaDocument::Swap(const Record& r, bool forward) {
  for (const auto& ch : r.changes) {
    const std::optional<std::string>& target = forward ? ch.second.second : ch.second.first;
    if (target) contents_[ch.first] = *target;
    else contents_.erase(ch.first);
  }
}

bool DeltaDocument::Undo() {
  if (undo_.empty()) return false;
  Swap(undo_.back(), false);
  redo_.push_back(undo_.back());
  undo_.pop_back();
  return true;
}

bool DeltaDocument::Redo() {
  if (redo_.empty()) return false;
  Swap(redo_.back(), true);
  undo_.push_back(redo_.back());
  redo_.pop_back();
  return true;
}

bool DeltaDocument::RestoreToDepth(size_t depth) {
  if (depth > undo_.size() + redo_.size()) return false;
  while (undo_.size() > depth) Undo();
  while (undo_.size() < depth) Redo();
  return true;
}

std::uint64_t DeltaDocument::HistoryBytes() const {
  std::uint64_t total = 0;
  for (const std::vector<Record>* list : {&undo_, &redo_}) {
    for (const Record& r : *list) {
      for (const auto& ch : r.changes) {
        total += ch.first.size() + (ch.second.first ? ch.second.first->size() : 0) + (ch.second.second ? ch.second.second->size() : 0);
      }
    }
  }
  return total;
}

}  // namespace dino8::kernel::ux
