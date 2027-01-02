#pragma once

// Interface themes as pure logic (namespace dino8::kernel::ux): colour parsing, the WCAG 2 contrast measure, the three presets (light, dark,
// high contrast) with a colour for every surface of the interface, a custom theme that can be edited and saved, and the check that lists
// every colour pair that falls short of a contrast target.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "dino8/kernel/ux_settings.h"

namespace dino8::kernel::ux {

struct Rgb {
  std::uint8_t r = 0, g = 0, b = 0;
  bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
  bool operator!=(const Rgb& o) const { return !(*this == o); }
};

// "#RRGGBB", "RRGGBB", "#RGB" or "RGB" (each digit doubled), hexadecimal digits in either case, blanks around ignored. False (out untouched) otherwise.
bool ParseHexColour(const std::string& text, Rgb& out);
std::string FormatHexColour(Rgb c);   // "#RRGGBB" with upper case digits

// Relative luminance of an sRGB colour as WCAG 2 defines it: 0.2126 R + 0.7152 G + 0.0722 B on the linearised channels
// (c / 12.92 up to 0.04045, else ((c + 0.055) / 1.055)^2.4), black 0, white 1.
double RelativeLuminance(Rgb c);
// (L1 + 0.05) / (L2 + 0.05) with L1 the larger luminance of the two: 1 for equal colours, 21 for black on white, in either order.
double ContrastRatio(Rgb a, Rgb b);

enum class ThemePreset { Light, Dark, HighContrast };
const char* PresetName(ThemePreset p);                          // "light", "dark", "high-contrast"
bool ParsePreset(const std::string& text, ThemePreset& out);    // those names in any letter case, blanks around ignored

// The preset in force for the user's choice (ux_settings.h ThemeChoice) and the environment: Light and Dark are taken as chosen; FollowSystem gives
// HighContrast when the system asks for high contrast, else Dark when the system prefers a dark scheme, else Light.
ThemePreset ChoosePreset(ThemeChoice choice, bool system_prefers_dark, bool system_high_contrast);

// Every kind of surface the interface draws.
enum class Surface { Panel, Dialog, Viewport, Canvas, Menu, StatusBar };
constexpr int kSurfaceCount = 6;
const char* SurfaceName(Surface s);                             // "panel", "dialog", "viewport", "canvas", "menu", "statusbar"

struct SurfaceColours {
  Rgb background;
  Rgb text;      // body text on the background
  Rgb border;    // outlines and control edges
};

class Theme {
 public:
  static Theme FromPreset(ThemePreset p);
  const SurfaceColours& Colours(Surface s) const { return colours_[static_cast<size_t>(s)]; }
  // Replaces one colour of one surface (a custom theme). role: "background", "text" or "border". False (unchanged) for another role.
  bool SetColour(Surface s, const std::string& role, Rgb c);
  const std::string& Name() const { return name_; }
  void SetName(const std::string& name) { name_ = name; }

  // One line "<name>.<surface>.<role>=#RRGGBB" per colour after a "theme=<name>" line; surfaces in the Surface order, roles background, text, border.
  std::string ToText() const;
  // False (out untouched) unless every one of the 18 colours is present exactly once and valid; unknown or repeated lines are errors.
  static bool FromText(const std::string& text, Theme& out);

  struct Shortfall {
    Surface surface;
    std::string role;       // "text" or "border"
    double ratio;
    double required;
  };
  // The pairs below target: text on its background must reach `text_ratio` and the border on the background `border_ratio`
  // (WCAG: 4.5 and 3 for level AA, 7 for text at level AAA). Empty when the theme passes. Surfaces in order, text before border.
  std::vector<Shortfall> ContrastShortfalls(double text_ratio, double border_ratio) const;

 private:
  std::array<SurfaceColours, kSurfaceCount> colours_{};
  std::string name_ = "custom";
};

// The active theme of a window: changing the preset or editing the custom theme takes effect for every surface at once.
class ThemeSwitcher {
 public:
  ThemeSwitcher();
  // Makes the preset active; returns the surfaces whose colours (any of the three) changed, in the Surface order.
  std::vector<Surface> Select(ThemePreset p);
  // Makes a custom theme active; same return.
  std::vector<Surface> SelectCustom(const Theme& t);
  const Theme& Active() const { return active_; }
  // The colours a surface is drawn with now.
  const SurfaceColours& Drawn(Surface s) const { return active_.Colours(s); }

 private:
  std::vector<Surface> Replace(const Theme& t);
  Theme active_;
};

}  // namespace dino8::kernel::ux
