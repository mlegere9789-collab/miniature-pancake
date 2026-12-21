#include "dino8/kernel/select_sq17.h"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace dino8::kernel {

namespace {

std::vector<SelItem> Normalised(std::vector<SelItem> v) {
  std::sort(v.begin(), v.end());
  v.erase(std::unique(v.begin(), v.end()), v.end());
  return v;
}

void CheckIndex(const std::vector<SceneObj>& scene, int i, const char* what) {
  if (i < 0 || i >= static_cast<int>(scene.size())) throw std::invalid_argument(what);
}

std::vector<int> Combine(const std::vector<SceneObj>& scene, const std::vector<int>& found, bool extend, const std::vector<int>& current) {
  for (const int c : current) CheckIndex(scene, c, "dino8::kernel: a selected index is outside the scene");
  std::set<int> out(found.begin(), found.end());
  if (extend) out.insert(current.begin(), current.end());
  return std::vector<int>(out.begin(), out.end());
}

char Fold(char c, bool case_sensitive) { return (!case_sensitive && c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

// true when pattern[p..] matches text[t..]
bool Match(const std::string& pat, size_t p, const std::string& text, size_t t, bool cs) {
  if (p == pat.size()) return t == text.size();
  const char c = pat[p];
  if (c == '*') {
    for (size_t k = t; k <= text.size(); ++k)
      if (Match(pat, p + 1, text, k, cs)) return true;
    return false;
  }
  if (t == text.size()) return false;
  if (c == '?') return Match(pat, p + 1, text, t + 1, cs);
  if (c == '[') {
    const size_t close = pat.find(']', p + 2);  // a ']' right after '[' (or '[!') belongs to the set
    if (close != std::string::npos) {
      size_t i = p + 1;
      const bool negate = pat[i] == '!';
      if (negate) ++i;
      const char x = Fold(text[t], cs);
      bool in = false;
      for (; i < close; ++i) {
        if (i + 2 < close && pat[i + 1] == '-') {
          if (x >= Fold(pat[i], cs) && x <= Fold(pat[i + 2], cs)) in = true;
          i += 2;
        } else if (x == Fold(pat[i], cs)) {
          in = true;
        }
      }
      return in != negate && Match(pat, close + 1, text, t + 1, cs);
    }
  }
  return Fold(c, cs) == Fold(text[t], cs) && Match(pat, p + 1, text, t + 1, cs);
}

}  // namespace

bool SelectionHistory::Record(std::vector<SelItem> selection) {
  selection = Normalised(std::move(selection));
  if (selection == steps_[pos_]) return false;
  steps_.resize(pos_ + 1);
  steps_.push_back(std::move(selection));
  ++pos_;
  return true;
}

std::optional<std::vector<SelItem>> SelectionHistory::Undo() {
  if (pos_ == 0) return std::nullopt;
  --pos_;
  return steps_[pos_];
}

std::optional<std::vector<SelItem>> SelectionHistory::Redo() {
  if (pos_ + 1 >= steps_.size()) return std::nullopt;
  ++pos_;
  return steps_[pos_];
}

void SelectionHistory::Clear() {
  std::vector<SelItem> keep = steps_[pos_];
  steps_.assign(1, keep);
  pos_ = 0;
}

std::vector<int> SelectObjectsByType(const std::vector<SceneObj>& scene, int type, bool extend, const std::vector<int>& current) {
  std::vector<int> found;
  for (size_t i = 0; i < scene.size(); ++i)
    if (scene[i].type == type) found.push_back(static_cast<int>(i));
  return Combine(scene, found, extend, current);
}

bool NameMatchesPattern(const std::string& pattern, const std::string& name, bool case_sensitive) { return Match(pattern, 0, name, 0, case_sensitive); }

std::vector<int> SelectObjectsByPattern(const std::vector<SceneObj>& scene, const std::string& pattern, bool case_sensitive, bool extend, const std::vector<int>& current) {
  std::vector<int> found;
  for (size_t i = 0; i < scene.size(); ++i)
    if (NameMatchesPattern(pattern, scene[i].name, case_sensitive)) found.push_back(static_cast<int>(i));
  return Combine(scene, found, extend, current);
}

std::vector<int> SelectObjectsInHierarchy(const std::vector<SceneObj>& scene, int active, HierarchyDirection direction, bool extend, const std::vector<int>& current) {
  CheckIndex(scene, active, "dino8::kernel::SelectObjectsInHierarchy: the active object is outside the scene");
  std::vector<int> found;
  if (direction == HierarchyDirection::Parent) {
    if (scene[static_cast<size_t>(active)].parent >= 0) found.push_back(scene[static_cast<size_t>(active)].parent);
  } else {
    for (size_t i = 0; i < scene.size(); ++i)
      if (scene[i].parent == active) found.push_back(static_cast<int>(i));
  }
  return Combine(scene, found, extend || found.empty(), current);
}

std::vector<int> SelectObjectsInSameCollection(const std::vector<SceneObj>& scene, int source, bool extend, const std::vector<int>& current) {
  CheckIndex(scene, source, "dino8::kernel::SelectObjectsInSameCollection: the source object is outside the scene");
  std::vector<int> found;
  const std::vector<int>& mine = scene[static_cast<size_t>(source)].collections;
  for (size_t i = 0; i < scene.size(); ++i)
    for (const int c : scene[i].collections)
      if (std::find(mine.begin(), mine.end(), c) != mine.end()) {
        found.push_back(static_cast<int>(i));
        break;
      }
  return Combine(scene, found, extend || found.empty(), current);
}

}  // namespace dino8::kernel
