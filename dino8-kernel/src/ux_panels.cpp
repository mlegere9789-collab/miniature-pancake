#include "dino8/kernel/ux_panels.h"

#include <cctype>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

bool ParseMode(const std::string& s, PanelMode& m) {
  if (s == "pinned") { m = PanelMode::Pinned; return true; }
  if (s == "autohide") { m = PanelMode::AutoHide; return true; }
  return false;
}

const char* ModeName(PanelMode m) { return m == PanelMode::Pinned ? "pinned" : "autohide"; }

}  // namespace

bool PanelDock::SetHideDelay(int ms) {
  if (ms < 0 || ms > kMaxDelayMs) return false;
  delay_ms_ = ms;
  return true;
}

bool PanelDock::Add(const std::string& id, int width_px) {
  if (id.empty() || width_px <= 0 || panels_.count(id) != 0) return false;
  Panel p;
  p.width = width_px;
  p.mode = default_mode_;
  panels_[id] = p;
  return true;
}

bool PanelDock::SetMode(const std::string& id, PanelMode m, long long now) {
  const auto it = panels_.find(id);
  if (it == panels_.end()) return false;
  Panel& p = it->second;
  p.mode = m;
  if (m == PanelMode::AutoHide) p.visible_until = (p.pointer || p.focus) ? p.visible_until : now;
  return true;
}

PanelMode PanelDock::Mode(const std::string& id) const {
  const auto it = panels_.find(id);
  return it == panels_.end() ? PanelMode::Pinned : it->second.mode;
}

void PanelDock::PointerEnter(const std::string& id, long long) {
  const auto it = panels_.find(id);
  if (it != panels_.end()) it->second.pointer = true;
}

void PanelDock::PointerLeave(const std::string& id, long long now) {
  const auto it = panels_.find(id);
  if (it == panels_.end()) return;
  it->second.pointer = false;
  Left(it->second, now);
}

void PanelDock::FocusIn(const std::string& id, long long) {
  const auto it = panels_.find(id);
  if (it != panels_.end()) it->second.focus = true;
}

void PanelDock::FocusOut(const std::string& id, long long now) {
  const auto it = panels_.find(id);
  if (it == panels_.end()) return;
  it->second.focus = false;
  Left(it->second, now);
}

bool PanelDock::Visible(const std::string& id, long long now) const {
  const auto it = panels_.find(id);
  if (it == panels_.end()) return false;
  const Panel& p = it->second;
  if (p.mode == PanelMode::Pinned) return true;
  return p.pointer || p.focus || now < p.visible_until;
}

int PanelDock::DockedWidth() const {
  int w = 0;
  for (const auto& kv : panels_) if (kv.second.mode == PanelMode::Pinned) w += kv.second.width;
  return w;
}

int PanelDock::OverlayWidth(long long now) const {
  int w = 0;
  for (const auto& kv : panels_) if (kv.second.mode == PanelMode::AutoHide && Visible(kv.first, now)) w += kv.second.width;
  return w;
}

std::string PanelDock::ToText() const {
  std::string s = std::string("panel.default=") + ModeName(default_mode_) + "\n";
  s += "panel.hide_delay_ms=" + std::to_string(delay_ms_) + "\n";
  for (const auto& kv : panels_) s += "panel." + kv.first + "=" + ModeName(kv.second.mode) + "\n";
  return s;
}

bool PanelDock::ApplyText(const std::string& text, long long now) {
  int delay = delay_ms_;
  PanelMode def = default_mode_;
  std::map<std::string, PanelMode> modes;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos || line.rfind("panel.", 0) != 0) return false;
    const std::string key = line.substr(6, eq - 6), val = line.substr(eq + 1);
    if (key == "default") {
      if (!ParseMode(val, def)) return false;
    } else if (key == "hide_delay_ms") {
      if (val.empty() || val.size() > 6) return false;
      for (char c : val) if (!std::isdigit(static_cast<unsigned char>(c))) return false;
      delay = std::stoi(val);
      if (delay > kMaxDelayMs) return false;
    } else {
      PanelMode m;
      if (key.empty() || panels_.count(key) == 0 || modes.count(key) != 0 || !ParseMode(val, m)) return false;
      modes[key] = m;
    }
  }
  delay_ms_ = delay;
  default_mode_ = def;
  for (const auto& kv : modes) SetMode(kv.first, kv.second, now);
  return true;
}

}  // namespace dino8::kernel::ux
