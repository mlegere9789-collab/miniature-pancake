#pragma once

// The default keyboard shortcuts of the drawing window and what they do to the window state (namespace dino8::kernel::ux).
//   F1           help.open               opens help (on the running command's topic, else the contents)
//   F6           ucs.dynamic.toggle      switches the dynamic drawing plane on and off
//   F7           grid.toggle             shows and hides the grid
//   F8           ortho.toggle            switches ortho mode (cursor locked to the axes) on and off
//   Ctrl+K       hyperlink.insert        attaches a link to every selected object
//   Ctrl+R       viewport.cycle          makes the next viewport the active one
//   Ctrl+Shift+C clipboard.copy_base     copies the selection together with a base point
//   Ctrl+4       palette.sheetset.toggle shows and hides the sheet set palette
// The map is an ordinary ShortcutMap: users can rebind any chord and the window follows the map.

#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/types.h"
#include "dino8/kernel/ux_settings.h"

namespace dino8::kernel::ux {

const ShortcutMap& DefaultShortcuts();

struct ClipboardItem {
  int id = 0;
  Point3d position;
};

class DrawingWindow {
 public:
  explicit DrawingWindow(const ShortcutMap& map = DefaultShortcuts(), int viewports = 1) : map_(map), viewports_(viewports < 1 ? 1 : viewports) {}
  // A key chord (any spelling) is pressed: looks the chord up in the map and runs the command. Returns the command name run, or "" if the chord is
  // unbound or its command is not one of the commands above (nothing changes then).
  std::string Press(const std::string& chord);

  bool GridOn() const { return grid_; }
  bool OrthoOn() const { return ortho_; }
  bool DynamicUcsOn() const { return dynamic_ucs_; }
  bool HelpOpen() const { return help_open_; }
  const std::string& HelpTopic() const { return help_topic_; }
  void SetRunningCommand(const std::string& name) { running_command_ = name; }
  bool SheetSetOn() const { return sheet_set_; }
  int ActiveViewport() const { return active_viewport_; }       // 0-based
  int ViewportCount() const { return viewports_; }
  void SetActiveViewport(int i) { if (i >= 0 && i < viewports_) active_viewport_ = i; }

  // Selection (ids) and the links of objects.
  void SetSelection(const std::vector<int>& ids) { selection_ = ids; }
  // Attaches `target` to every selected object (an existing link is replaced). Returns the number of different objects linked; 0 (nothing changes) for an empty
  // selection or a target that is empty after trimming blanks. Ctrl+K asks for the target through this call.
  int InsertHyperlink(const std::string& target);
  std::string HyperlinkOf(int id) const;                          // "" if none

  // Ctrl+Shift+C: remembers the selected objects (their positions are given) and the base point picked for them. Replaces the clipboard.
  void CopyWithBase(const std::vector<ClipboardItem>& selected, Point3d base);
  bool ClipboardHasBase() const { return has_clip_; }
  // The clipboard objects moved so that the base point lands on `at` (every position + (at - base)); empty if nothing was copied.
  std::vector<ClipboardItem> PasteAt(Point3d at) const;

 private:
  ShortcutMap map_;
  int viewports_;
  int active_viewport_ = 0;
  bool grid_ = false, ortho_ = false, dynamic_ucs_ = false, help_open_ = false, sheet_set_ = false, has_clip_ = false;
  std::string help_topic_, running_command_;
  std::vector<int> selection_;
  std::vector<std::pair<int, std::string>> links_;
  std::vector<ClipboardItem> clip_;
  Point3d clip_base_;
};

}  // namespace dino8::kernel::ux
