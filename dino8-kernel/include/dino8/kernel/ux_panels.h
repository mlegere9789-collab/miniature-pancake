#pragma once

// Panel docking behaviour (namespace dino8::kernel::ux): every panel is either pinned (always shown, its width is taken out of the work area) or
// auto-hide (collapsed to its tab; shown above the work area while the pointer or the keyboard focus is in it and for a short delay after both
// have left). The mode of each panel is a setting saved as text. Times are milliseconds on any steady clock the caller keeps.

#include <map>
#include <string>
#include <vector>

namespace dino8::kernel::ux {

enum class PanelMode { Pinned, AutoHide };

class PanelDock {
 public:
  static constexpr int kDefaultDelayMs = 400;
  static constexpr int kMaxDelayMs = 5000;

  bool SetHideDelay(int ms);                    // 0..5000 inclusive, else refused (false, unchanged)
  int HideDelay() const { return delay_ms_; }
  void SetDefaultMode(PanelMode m) { default_mode_ = m; }   // the mode panels added later start in (initially Pinned)
  PanelMode DefaultMode() const { return default_mode_; }
  // Adds a panel `width_px` wide (above 0). False for an empty or repeated id or a width of 0 or less. An auto-hide panel starts collapsed.
  bool Add(const std::string& id, int width_px);
  size_t Count() const { return panels_.size(); }
  // Sets the mode of one panel at time `now`. Pinned: the panel is shown from then on. AutoHide: if neither the pointer nor the focus is in it, it
  // collapses at once; if one is, it stays shown until both have left (and the delay has passed). False for an unknown id.
  bool SetMode(const std::string& id, PanelMode m, long long now);
  PanelMode Mode(const std::string& id) const;   // Pinned for an unknown id
  void PointerEnter(const std::string& id, long long now);
  void PointerLeave(const std::string& id, long long now);
  void FocusIn(const std::string& id, long long now);
  void FocusOut(const std::string& id, long long now);
  // Is the panel shown at time `now`? A pinned panel always; an auto-hide panel while the pointer or the focus is in it, and until `delay` ms after both
  // had left (it is hidden again at exactly `delay` ms). False for an unknown id.
  bool Visible(const std::string& id, long long now) const;
  // The width taken out of the work area: the pinned panels' widths added. Auto-hide panels, shown or not, take none.
  int DockedWidth() const;
  // The width of the auto-hide panels shown at `now`, drawn over the work area.
  int OverlayWidth(long long now) const;

  // "panel.default=pinned|autohide", "panel.hide_delay_ms=<n>" and one "panel.<id>=pinned|autohide" per panel, sorted by id.
  std::string ToText() const;
  // Applies such text: the delay, the default mode for later panels and the modes of the panels that exist. All or nothing: false (nothing changes) if a
  // line is malformed, a mode word or the delay is invalid, a panel id is repeated, or it names a panel that does not exist. Missing lines leave their setting as it is.
  bool ApplyText(const std::string& text, long long now);

 private:
  struct Panel {
    int width = 0;
    PanelMode mode = PanelMode::Pinned;
    bool pointer = false, focus = false;
    long long visible_until = 0;   // an auto-hide panel is shown while now < visible_until (after the pointer and focus left)
  };
  void Left(Panel& p, long long now) { if (!p.pointer && !p.focus) p.visible_until = now + delay_ms_; }
  std::map<std::string, Panel> panels_;
  int delay_ms_ = kDefaultDelayMs;
  PanelMode default_mode_ = PanelMode::Pinned;
};

}  // namespace dino8::kernel::ux
