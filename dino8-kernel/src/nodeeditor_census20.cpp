#include "dino8/kernel/nodeeditor_census20.h"

#include <algorithm>
#include <stdexcept>

namespace dino8::kernel::nodeeditor_census20 {

namespace {

bool SameNode(const EditorNode& a, const EditorNode& b) {
  return a.id == b.id && a.type == b.type && a.x == b.x && a.y == b.y && a.selected == b.selected && a.muted == b.muted &&
         a.collapsed == b.collapsed && a.preview == b.preview && a.options == b.options && a.hide_sockets == b.hide_sockets &&
         a.partner == b.partner && a.items == b.items && a.active_item == b.active_item && a.next_serial == b.next_serial;
}
bool SameLink(const EditorLink& a, const EditorLink& b) {
  return a.from_node == b.from_node && a.from_socket == b.from_socket && a.to_node == b.to_node && a.to_socket == b.to_socket;
}
bool SameDoc(const EditorDoc& a, const EditorDoc& b) {
  if (a.active != b.active || a.next_id != b.next_id || a.nodes.size() != b.nodes.size() || a.links.size() != b.links.size()) return false;
  for (std::size_t i = 0; i < a.nodes.size(); ++i)
    if (!SameNode(a.nodes[i], b.nodes[i])) return false;
  for (std::size_t i = 0; i < a.links.size(); ++i)
    if (!SameLink(a.links[i], b.links[i])) return false;
  return true;
}

bool& FlagOf(EditorNode& n, NodeFlag f) {
  switch (f) {
    case NodeFlag::Muted: return n.muted;
    case NodeFlag::Collapsed: return n.collapsed;
    case NodeFlag::Preview: return n.preview;
    case NodeFlag::Options: return n.options;
    case NodeFlag::HideSockets: return n.hide_sockets;
  }
  throw std::invalid_argument("unknown node flag");
}

}  // namespace

int ZoneInputType(int kind) {
  if (kind < 1 || kind > kZoneKinds) throw std::invalid_argument("zone kind out of range");
  return 100 * kind + 1;
}
int ZoneOutputType(int kind) {
  if (kind < 1 || kind > kZoneKinds) throw std::invalid_argument("zone kind out of range");
  return 100 * kind + 2;
}

EditorNode* EditorSession::Find(int id) {
  for (EditorNode& n : doc_.nodes)
    if (n.id == id) return &n;
  return nullptr;
}
EditorNode* EditorSession::FindOfKind(int id, int kind) {
  EditorNode* n = Find(id);
  return n && n->type == kind ? n : nullptr;
}
void EditorSession::Commit(const EditorDoc& before) {
  if (!SameDoc(before, doc_)) undo_.push_back(before);
}

int EditorSession::AddNode(int type, double x, double y) {
  if (type <= 0) throw std::invalid_argument("node type must be positive");
  const EditorDoc before = doc_;
  for (EditorNode& n : doc_.nodes) n.selected = false;
  EditorNode n;
  n.id = doc_.next_id++;
  n.type = type;
  n.x = x;
  n.y = y;
  n.selected = true;
  doc_.nodes.push_back(n);
  doc_.active = n.id;
  Commit(before);
  return n.id;
}

int EditorSession::AddZone(int kind, double x, double y) {
  const int in_type = ZoneInputType(kind), out_type = ZoneOutputType(kind);
  const EditorDoc before = doc_;
  for (EditorNode& n : doc_.nodes) n.selected = false;
  EditorNode a, b;
  a.id = doc_.next_id++;
  b.id = doc_.next_id++;
  a.type = in_type;
  b.type = out_type;
  a.x = x;
  b.x = x + kZoneGap;
  a.y = b.y = y;
  a.selected = b.selected = true;
  a.partner = b.id;
  b.partner = a.id;
  doc_.nodes.push_back(a);
  doc_.nodes.push_back(b);
  doc_.active = a.id;
  Commit(before);
  return a.id;
}

bool EditorSession::AddLink(int from_node, int from_socket, int to_node, int to_socket) {
  if (from_node == to_node || !Find(from_node) || !Find(to_node)) return false;
  EditorLink l;
  l.from_node = from_node;
  l.from_socket = from_socket;
  l.to_node = to_node;
  l.to_socket = to_socket;
  for (const EditorLink& e : doc_.links)
    if (SameLink(e, l)) return false;
  const EditorDoc before = doc_;
  doc_.links.push_back(l);
  Commit(before);
  return true;
}

bool EditorSession::DeleteSelected() {
  const EditorDoc before = doc_;
  std::vector<int> gone;
  for (const EditorNode& n : doc_.nodes)
    if (n.selected) gone.push_back(n.id);
  if (gone.empty()) return false;
  auto is_gone = [&](int id) { return std::find(gone.begin(), gone.end(), id) != gone.end(); };
  doc_.nodes.erase(std::remove_if(doc_.nodes.begin(), doc_.nodes.end(), [&](const EditorNode& n) { return n.selected; }), doc_.nodes.end());
  doc_.links.erase(std::remove_if(doc_.links.begin(), doc_.links.end(),
                                  [&](const EditorLink& l) { return is_gone(l.from_node) || is_gone(l.to_node); }),
                   doc_.links.end());
  for (EditorNode& n : doc_.nodes)
    if (is_gone(n.partner)) n.partner = 0;
  if (is_gone(doc_.active)) doc_.active = 0;
  Commit(before);
  return true;
}

int EditorSession::DuplicateSelected(double dx, double dy) {
  const EditorDoc before = doc_;
  std::vector<int> src_ids, copy_ids;
  std::vector<EditorNode> copies;
  for (const EditorNode& n : doc_.nodes) {
    if (!n.selected) continue;
    EditorNode c = n;
    c.id = doc_.next_id++;
    c.x = n.x + dx;
    c.y = n.y + dy;
    c.selected = true;
    src_ids.push_back(n.id);
    copy_ids.push_back(c.id);
    copies.push_back(c);
  }
  if (copies.empty()) return 0;
  auto copy_of = [&](int id) {
    for (std::size_t i = 0; i < src_ids.size(); ++i)
      if (src_ids[i] == id) return copy_ids[i];
    return 0;
  };
  for (EditorNode& c : copies) c.partner = copy_of(c.partner);
  std::vector<EditorLink> new_links;
  for (const EditorLink& l : doc_.links) {
    const int a = copy_of(l.from_node), b = copy_of(l.to_node);
    if (a && b) {
      EditorLink k = l;
      k.from_node = a;
      k.to_node = b;
      new_links.push_back(k);
    }
  }
  const int new_active = doc_.active && copy_of(doc_.active) ? copy_of(doc_.active) : copy_ids.back();
  for (EditorNode& n : doc_.nodes) n.selected = false;
  for (const EditorNode& c : copies) doc_.nodes.push_back(c);
  for (const EditorLink& k : new_links) doc_.links.push_back(k);
  doc_.active = new_active;
  Commit(before);
  return static_cast<int>(copies.size());
}

bool EditorSession::ToggleFlag(NodeFlag flag) {
  const int code = static_cast<int>(flag);
  if (code < 0 || code > 4) throw std::invalid_argument("unknown node flag");
  const EditorDoc before = doc_;
  bool any = false;
  for (EditorNode& n : doc_.nodes) {
    if (!n.selected) continue;
    bool& f = FlagOf(n, flag);
    f = !f;
    any = true;
  }
  if (!any) return false;
  Commit(before);
  return true;
}

bool EditorSession::Select(int id, SelectMode mode) {
  if (mode != SelectMode::Replace && mode != SelectMode::Extend && mode != SelectMode::Toggle) throw std::invalid_argument("unknown select mode");
  const EditorDoc before = doc_;
  if (id == 0) {
    if (mode == SelectMode::Replace) {
      for (EditorNode& n : doc_.nodes) n.selected = false;
      Commit(before);
      return true;
    }
    return false;
  }
  EditorNode* hit = Find(id);
  if (!hit) return false;
  if (mode == SelectMode::Replace) {
    for (EditorNode& n : doc_.nodes) n.selected = (n.id == id);
  } else if (mode == SelectMode::Extend) {
    hit->selected = true;
  } else {
    hit->selected = !hit->selected;
  }
  if (hit->selected) doc_.active = id;
  Commit(before);
  return true;
}

bool EditorSession::SelectAll(SelectAllAction action) {
  const int code = static_cast<int>(action);
  if (code < 0 || code > 3) throw std::invalid_argument("unknown select-all action");
  const EditorDoc before = doc_;
  bool any = false;
  for (const EditorNode& n : doc_.nodes) any = any || n.selected;
  for (EditorNode& n : doc_.nodes) {
    switch (action) {
      case SelectAllAction::Select: n.selected = true; break;
      case SelectAllAction::Deselect: n.selected = false; break;
      case SelectAllAction::Invert: n.selected = !n.selected; break;
      case SelectAllAction::Toggle: n.selected = !any; break;
      default: break;
    }
  }
  Commit(before);
  return !SameDoc(before, doc_);
}

bool EditorSession::AddItem(int node, int kind) {
  EditorNode* n = FindOfKind(node, kind);
  if (!n || static_cast<int>(n->items.size()) >= kMaxItems) return false;
  const EditorDoc before = doc_;
  const int pos = n->active_item + 1;
  n->items.insert(n->items.begin() + pos, n->next_serial++);
  n->active_item = pos;
  Commit(before);
  return true;
}

bool EditorSession::MoveItem(int node, int kind, int index, int step) {
  if (step != -1 && step != 1) throw std::invalid_argument("item move step must be -1 or 1");
  EditorNode* n = FindOfKind(node, kind);
  const int count = n ? static_cast<int>(n->items.size()) : 0;
  const int to = index + step;
  if (!n || index < 0 || index >= count || to < 0 || to >= count) return false;
  const EditorDoc before = doc_;
  std::swap(n->items[static_cast<std::size_t>(index)], n->items[static_cast<std::size_t>(to)]);
  if (n->active_item == index) n->active_item = to;
  else if (n->active_item == to) n->active_item = index;
  Commit(before);
  return true;
}

bool EditorSession::RemoveItem(int node, int kind, int index) {
  EditorNode* n = FindOfKind(node, kind);
  if (!n || index < 0 || index >= static_cast<int>(n->items.size())) return false;
  const EditorDoc before = doc_;
  n->items.erase(n->items.begin() + index);
  const int count = static_cast<int>(n->items.size());
  if (n->active_item > index) n->active_item -= 1;
  else if (n->active_item == index) n->active_item = std::min(index, count - 1);
  Commit(before);
  return true;
}

bool EditorSession::Undo() {
  if (undo_.empty()) return false;
  doc_ = undo_.back();
  undo_.pop_back();
  return true;
}

}  // namespace dino8::kernel::nodeeditor_census20
