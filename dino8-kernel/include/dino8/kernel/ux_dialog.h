#pragma once

// The keyboard rules every dialog follows (namespace dino8::kernel::ux), kept in one place so that no dialog has rules of its own:
//  * Tab moves the focus to the next control that can take it, Shift+Tab to the previous one, both wrapping around the ends;
//  * Enter presses the focused button; in a one-line field or a list, a check box or with nothing focused it presses the default button;
//    in a multi-line text field it inserts a line break;
//  * Escape always cancels, whatever has the focus;
//  * Space presses the focused button or flips the focused check box.
// A control takes the focus only if it is enabled, visible and not a label.

#include <string>
#include <vector>

namespace dino8::kernel::ux {

enum class ControlKind { Label, Button, CheckBox, TextLine, TextMulti, List };

struct DialogControl {
  std::string id;
  ControlKind kind = ControlKind::Button;
  bool enabled = true;
  bool visible = true;
  bool is_default = false;   // the button Enter presses (at most one is used: the first enabled, visible one)
  bool checked = false;      // CheckBox only
};

enum class DialogKey { Enter, Escape, Tab, ShiftTab, Space };

struct DialogOutcome {
  enum class Action { None, Accept, Cancel, Press, MoveFocus, InsertLineBreak, Toggle };
  Action action = Action::None;
  std::string target;   // Press: the button; MoveFocus: the control now focused; Toggle: the check box; Accept: the default button
};

class DialogKeys {
 public:
  void Add(const DialogControl& c) { controls_.push_back(c); }
  DialogControl* Find(const std::string& id);
  // Focuses a control; false (nothing changes) if it does not exist or cannot take the focus.
  bool SetFocus(const std::string& id);
  const std::string& Focused() const { return focus_; }   // empty if nothing has the focus
  DialogOutcome Press(DialogKey key);

 private:
  static bool Focusable(const DialogControl& c) { return c.enabled && c.visible && c.kind != ControlKind::Label; }
  const DialogControl* DefaultButton() const;
  std::vector<DialogControl> controls_;
  std::string focus_;
};

}  // namespace dino8::kernel::ux
