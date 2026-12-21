#include "dino8/kernel/ux_select.h"

#include <algorithm>

namespace dino8::kernel::ux {

int SelectionModel::Add(SceneObject obj) {
  obj.id = static_cast<int>(objects_.size()) + 1;
  objects_.push_back(std::move(obj));
  return objects_.back().id;
}

const SceneObject* SelectionModel::Find(int id) const {
  if (id < 1 || id > static_cast<int>(objects_.size())) return nullptr;
  return &objects_[static_cast<size_t>(id) - 1];
}

int SelectionModel::DeselectAll() {
  const int n = static_cast<int>(selected_.size());
  selected_.clear();
  return n;
}

bool SelectionModel::PassesFilters(const SceneObject& o) const {
  if ((kind_mask_ & KindBit(o.kind)) == 0) return false;
  if (!category_filter_.empty() && o.category != category_filter_) return false;
  if (!type_filter_.empty() && o.type != type_filter_) return false;
  return true;
}

bool SelectionModel::IsVisible(int id) const {
  if (Find(id) == nullptr) return false;
  return perm_hidden_.count(id) == 0 && temp_hidden_.count(id) == 0;
}

int SelectionModel::Pick(const std::vector<int>& ids) {
  int added = 0;
  for (int id : ids) {
    const SceneObject* o = Find(id);
    if (o == nullptr) continue;
    if (!reveal_ && !IsVisible(id)) continue;
    if (!PassesFilters(*o)) continue;
    if (selected_.insert(id).second) ++added;
  }
  return added;
}

bool SelectionModel::InBox(const SceneObject& o, double x0, double y0, double x1, double y1, bool crossing) const {
  if (crossing) return o.max_x >= x0 && o.min_x <= x1 && o.max_y >= y0 && o.min_y <= y1;
  return o.min_x >= x0 && o.max_x <= x1 && o.min_y >= y0 && o.max_y <= y1;
}

int SelectionModel::BoxSelect(double x0, double y0, double x1, double y1, bool crossing) {
  if (x0 > x1) std::swap(x0, x1);
  if (y0 > y1) std::swap(y0, y1);
  std::vector<int> hit;
  for (const SceneObject& o : objects_) {
    if (InBox(o, x0, y0, x1, y1, crossing)) hit.push_back(o.id);
  }
  return Pick(hit);
}

std::vector<int> SelectionModel::Match(const Criteria& c) const {
  std::vector<int> out;
  for (const SceneObject& o : objects_) {
    if ((c.kinds & KindBit(o.kind)) == 0) continue;
    if (!c.category.empty() && o.category != c.category) continue;
    if (!c.type.empty() && o.type != c.type) continue;
    if (c.display_rgb && (!o.display_rgb || *o.display_rgb != *c.display_rgb)) continue;
    if (c.diffuse_rgb && (!o.diffuse_rgb || *o.diffuse_rgb != *c.diffuse_rgb)) continue;
    if (!c.material.empty() && o.material != c.material) continue;
    out.push_back(o.id);
  }
  return out;
}

bool SelectionModel::Click(int id, bool shift_held, bool shift_adds) {
  const SceneObject* o = Find(id);
  if (o == nullptr || (!reveal_ && !IsVisible(id)) || !PassesFilters(*o)) return false;
  const std::set<int> before = selected_;
  if (shift_adds) {
    if (!shift_held) selected_.clear();
    selected_.insert(id);
  } else if (shift_held) {
    selected_.erase(id);
  } else {
    selected_.insert(id);
  }
  return selected_ != before;
}

bool SelectionModel::Connect(int a, int b) {
  if (a == b || Find(a) == nullptr || Find(b) == nullptr) return false;
  return links_.insert({std::min(a, b), std::max(a, b)}).second;
}

int SelectionModel::QuickSelect(int id) {
  if (Find(id) == nullptr) return 0;
  std::set<int> seen{id};
  std::vector<int> todo{id};
  while (!todo.empty()) {
    const int cur = todo.back();
    todo.pop_back();
    for (const auto& l : links_) {
      const int other = l.first == cur ? l.second : l.second == cur ? l.first : 0;
      if (other != 0 && seen.insert(other).second) todo.push_back(other);
    }
  }
  return Pick(std::vector<int>(seen.begin(), seen.end()));
}

int SelectionModel::SelectMatching(const Criteria& c) { return Pick(Match(c)); }

int SelectionModel::SubtractMatching(const Criteria& c) {
  int removed = 0;
  for (int id : Match(c)) removed += static_cast<int>(selected_.erase(id));
  return removed;
}

void SelectionModel::HidePermanently(const std::vector<int>& ids) {
  for (int id : ids) {
    if (Find(id) == nullptr) continue;
    perm_hidden_.insert(id);
    selected_.erase(id);
  }
}

void SelectionModel::HideObjects(const std::vector<int>& ids) {
  bool any = false;
  for (int id : ids) {
    if (!IsVisible(id)) continue;
    temp_hidden_.insert(id);
    selected_.erase(id);
    any = true;
  }
  if (any) mode_ = Mode::Hide;
}

void SelectionModel::IsolateObjects(const std::vector<int>& ids) {
  const std::set<int> keep(ids.begin(), ids.end());
  for (const SceneObject& o : objects_) {
    if (keep.count(o.id) != 0 || !IsVisible(o.id)) continue;
    temp_hidden_.insert(o.id);
    selected_.erase(o.id);
  }
  mode_ = Mode::Isolate;
}

void SelectionModel::HideType(const std::string& type) {
  std::vector<int> ids;
  for (const SceneObject& o : objects_) if (o.type == type) ids.push_back(o.id);
  HideObjects(ids);
}

void SelectionModel::IsolateType(const std::string& type) {
  std::vector<int> ids;
  for (const SceneObject& o : objects_) if (o.type == type) ids.push_back(o.id);
  IsolateObjects(ids);
}

void SelectionModel::HideSelection() { HideObjects(std::vector<int>(selected_.begin(), selected_.end())); }

void SelectionModel::IsolateSelection() { IsolateObjects(std::vector<int>(selected_.begin(), selected_.end())); }

void SelectionModel::ResetTemporary() {
  temp_hidden_.clear();
  mode_ = Mode::None;
}

void SelectionModel::ApplyTemporary() {
  perm_hidden_.insert(temp_hidden_.begin(), temp_hidden_.end());
  temp_hidden_.clear();
  mode_ = Mode::None;
}

int SelectionModel::UnhideSelection() {
  int n = 0;
  for (int id : selected_) {
    const bool was_perm = perm_hidden_.erase(id) != 0;
    const bool was_temp = temp_hidden_.erase(id) != 0;
    if (was_perm || was_temp) ++n;
  }
  if (n > 0 && temp_hidden_.empty()) mode_ = Mode::None;
  return n;
}

TemporaryIndicator SelectionModel::Indicator() const {
  TemporaryIndicator t;
  t.active = mode_ != Mode::None;
  t.label = mode_ == Mode::Hide ? "Temporary Hide" : mode_ == Mode::Isolate ? "Temporary Isolate" : "";
  t.hidden_count = static_cast<int>(temp_hidden_.size());
  return t;
}

}  // namespace dino8::kernel::ux
