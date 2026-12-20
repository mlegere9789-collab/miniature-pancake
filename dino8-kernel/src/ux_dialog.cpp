#include "dino8/kernel/ux_dialog.h"

namespace dino8::kernel::ux {

DialogControl* DialogKeys::Find(const std::string& id) {
  for (DialogControl& c : controls_) if (c.id == id) return &c;
  return nullptr;
}

bool DialogKeys::SetFocus(const std::string& id) {
  const DialogControl* c = Find(id);
  if (c == nullptr || !Focusable(*c)) return false;
  focus_ = id;
  return true;
}

const DialogControl* DialogKeys::DefaultButton() const {
  for (const DialogControl& c : controls_) {
    if (c.kind == ControlKind::Button && c.is_default && c.enabled && c.visible) return &c;
  }
  return nullptr;
}

DialogOutcome DialogKeys::Press(DialogKey key) {
  using A = DialogOutcome::Action;
  DialogOutcome out;
  const int n = static_cast<int>(controls_.size());
  int cur = -1;
  for (int i = 0; i < n; ++i) if (controls_[static_cast<size_t>(i)].id == focus_ && !focus_.empty()) cur = i;
  const DialogControl* fc = cur >= 0 ? &controls_[static_cast<size_t>(cur)] : nullptr;
  if (fc != nullptr && !Focusable(*fc)) fc = nullptr;   // the focused control was disabled or hidden meanwhile
  switch (key) {
    case DialogKey::Escape:
      out.action = A::Cancel;
      return out;
    case DialogKey::Tab:
    case DialogKey::ShiftTab: {
      const int step = key == DialogKey::Tab ? 1 : -1;
      int start = cur;
      if (start < 0) start = step > 0 ? -1 : n;
      for (int k = 1; k <= n; ++k) {
        const int i = ((start + step * k) % n + n) % n;
        if (Focusable(controls_[static_cast<size_t>(i)])) {
          focus_ = controls_[static_cast<size_t>(i)].id;
          out.action = A::MoveFocus;
          out.target = focus_;
          return out;
        }
      }
      return out;
    }
    case DialogKey::Space:
      if (fc != nullptr && fc->kind == ControlKind::Button) { out.action = A::Press; out.target = fc->id; }
      else if (fc != nullptr && fc->kind == ControlKind::CheckBox) {
        controls_[static_cast<size_t>(cur)].checked = !controls_[static_cast<size_t>(cur)].checked;
        out.action = A::Toggle;
        out.target = fc->id;
      }
      return out;
    case DialogKey::Enter:
      if (fc != nullptr && fc->kind == ControlKind::Button) { out.action = A::Press; out.target = fc->id; return out; }
      if (fc != nullptr && fc->kind == ControlKind::TextMulti) { out.action = A::InsertLineBreak; out.target = fc->id; return out; }
      if (const DialogControl* d = DefaultButton()) { out.action = A::Accept; out.target = d->id; }
      return out;
  }
  return out;
}

}  // namespace dino8::kernel::ux
