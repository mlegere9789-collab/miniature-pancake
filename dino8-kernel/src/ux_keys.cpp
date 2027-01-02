#include "dino8/kernel/ux_keys.h"

#include <algorithm>
#include <cctype>

namespace dino8::kernel::ux {

const ShortcutMap& DefaultShortcuts() {
  static const ShortcutMap map = [] {
    ShortcutMap m;
    m.Bind("F1", "help.open");
    m.Bind("F6", "ucs.dynamic.toggle");
    m.Bind("F7", "grid.toggle");
    m.Bind("F8", "ortho.toggle");
    m.Bind("Ctrl+K", "hyperlink.insert");
    m.Bind("Ctrl+R", "viewport.cycle");
    m.Bind("Ctrl+Shift+C", "clipboard.copy_base");
    m.Bind("Ctrl+4", "palette.sheetset.toggle");
    return m;
  }();
  return map;
}

std::string DrawingWindow::Press(const std::string& chord) {
  const std::string cmd = map_.CommandFor(chord);
  if (cmd == "help.open") {
    help_open_ = true;
    help_topic_ = running_command_.empty() ? "contents" : running_command_;
  } else if (cmd == "ucs.dynamic.toggle") {
    dynamic_ucs_ = !dynamic_ucs_;
  } else if (cmd == "grid.toggle") {
    grid_ = !grid_;
  } else if (cmd == "ortho.toggle") {
    ortho_ = !ortho_;
  } else if (cmd == "viewport.cycle") {
    active_viewport_ = (active_viewport_ + 1) % viewports_;
  } else if (cmd == "palette.sheetset.toggle") {
    sheet_set_ = !sheet_set_;
  } else if (cmd == "hyperlink.insert" || cmd == "clipboard.copy_base") {
    // These two need a target or a base point from the user: the window reports the command and the dialog calls InsertHyperlink / CopyWithBase.
  } else {
    return "";
  }
  return cmd;
}

int DrawingWindow::InsertHyperlink(const std::string& target) {
  size_t b = 0, e = target.size();
  while (b < e && std::isspace(static_cast<unsigned char>(target[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(target[e - 1]))) --e;
  const std::string t = target.substr(b, e - b);
  if (t.empty() || selection_.empty()) return 0;
  int n = 0;
  std::vector<int> done;
  for (int id : selection_) {
    if (std::find(done.begin(), done.end(), id) != done.end()) continue;
    done.push_back(id);
    auto it = std::find_if(links_.begin(), links_.end(), [id](const std::pair<int, std::string>& l) { return l.first == id; });
    if (it == links_.end()) links_.push_back({id, t});
    else it->second = t;
    ++n;
  }
  return n;
}

std::string DrawingWindow::HyperlinkOf(int id) const {
  for (const auto& l : links_) if (l.first == id) return l.second;
  return "";
}

void DrawingWindow::CopyWithBase(const std::vector<ClipboardItem>& selected, Point3d base) {
  clip_ = selected;
  clip_base_ = base;
  has_clip_ = true;
}

std::vector<ClipboardItem> DrawingWindow::PasteAt(Point3d at) const {
  std::vector<ClipboardItem> out;
  if (!has_clip_) return out;
  const ON_3dVector d = at - clip_base_;
  for (const ClipboardItem& c : clip_) out.push_back({c.id, c.position + d});
  return out;
}

}  // namespace dino8::kernel::ux
