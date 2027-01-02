#include "dino8/kernel/ux_theme.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

std::string Trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

int HexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

double Linear(std::uint8_t v) {
  const double c = v / 255.0;
  return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

Rgb Hex(unsigned v) { return Rgb{static_cast<std::uint8_t>((v >> 16) & 255), static_cast<std::uint8_t>((v >> 8) & 255), static_cast<std::uint8_t>(v & 255)}; }

const char* const kRoles[3] = {"background", "text", "border"};

}  // namespace

bool ParseHexColour(const std::string& text, Rgb& out) {
  std::string t = Trim(text);
  if (!t.empty() && t[0] == '#') t.erase(0, 1);
  int d[6];
  if (t.size() == 3) {
    for (int i = 0; i < 3; ++i) {
      const int v = HexDigit(t[static_cast<size_t>(i)]);
      if (v < 0) return false;
      d[2 * i] = d[2 * i + 1] = v;
    }
  } else if (t.size() == 6) {
    for (int i = 0; i < 6; ++i) {
      d[i] = HexDigit(t[static_cast<size_t>(i)]);
      if (d[i] < 0) return false;
    }
  } else {
    return false;
  }
  out.r = static_cast<std::uint8_t>(d[0] * 16 + d[1]);
  out.g = static_cast<std::uint8_t>(d[2] * 16 + d[3]);
  out.b = static_cast<std::uint8_t>(d[4] * 16 + d[5]);
  return true;
}

std::string FormatHexColour(Rgb c) {
  static const char* digits = "0123456789ABCDEF";
  std::string s = "#";
  for (std::uint8_t v : {c.r, c.g, c.b}) {
    s.push_back(digits[v >> 4]);
    s.push_back(digits[v & 15]);
  }
  return s;
}

double RelativeLuminance(Rgb c) { return 0.2126 * Linear(c.r) + 0.7152 * Linear(c.g) + 0.0722 * Linear(c.b); }

double ContrastRatio(Rgb a, Rgb b) {
  const double la = RelativeLuminance(a), lb = RelativeLuminance(b);
  return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

const char* PresetName(ThemePreset p) {
  switch (p) {
    case ThemePreset::Light: return "light";
    case ThemePreset::Dark: return "dark";
    case ThemePreset::HighContrast: return "high-contrast";
  }
  return "";
}

bool ParsePreset(const std::string& text, ThemePreset& out) {
  const std::string t = Lower(Trim(text));
  if (t == "light") { out = ThemePreset::Light; return true; }
  if (t == "dark") { out = ThemePreset::Dark; return true; }
  if (t == "high-contrast") { out = ThemePreset::HighContrast; return true; }
  return false;
}

ThemePreset ChoosePreset(ThemeChoice choice, bool system_prefers_dark, bool system_high_contrast) {
  switch (choice) {
    case ThemeChoice::Light: return ThemePreset::Light;
    case ThemeChoice::Dark: return ThemePreset::Dark;
    case ThemeChoice::FollowSystem: break;
  }
  if (system_high_contrast) return ThemePreset::HighContrast;
  return system_prefers_dark ? ThemePreset::Dark : ThemePreset::Light;
}

const char* SurfaceName(Surface s) {
  switch (s) {
    case Surface::Panel: return "panel";
    case Surface::Dialog: return "dialog";
    case Surface::Viewport: return "viewport";
    case Surface::Canvas: return "canvas";
    case Surface::Menu: return "menu";
    case Surface::StatusBar: return "statusbar";
  }
  return "";
}

Theme Theme::FromPreset(ThemePreset p) {
  Theme t;
  t.name_ = PresetName(p);
  // background, text, border per surface in the Surface order.
  static const unsigned kLight[6][3] = {
      {0xF5F5F5, 0x1A1A1A, 0x767676}, {0xFFFFFF, 0x1A1A1A, 0x767676}, {0xE8EAED, 0x202124, 0x6B6B6B},
      {0xFAFAFA, 0x1F1F1F, 0x757575}, {0xFFFFFF, 0x222222, 0x757575}, {0xE0E0E0, 0x202020, 0x666666}};
  static const unsigned kDark[6][3] = {
      {0x2B2B2B, 0xE6E6E6, 0x8A8A8A}, {0x333333, 0xF0F0F0, 0x909090}, {0x1E1F22, 0xE0E0E0, 0x8C8C8C},
      {0x252526, 0xE8E8E8, 0x8E8E8E}, {0x2D2D2D, 0xEDEDED, 0x909090}, {0x1B1B1B, 0xDCDCDC, 0x888888}};
  static const unsigned kHigh[6][3] = {
      {0x000000, 0xFFFFFF, 0xFFFFFF}, {0x000000, 0xFFFFFF, 0xFFFF00}, {0x000000, 0xFFFFFF, 0xFFFFFF},
      {0x000000, 0xFFFFFF, 0xFFFFFF}, {0x000000, 0xFFFFFF, 0x00FFFF}, {0x000000, 0xFFFFFF, 0xFFFFFF}};
  const unsigned(*src)[3] = p == ThemePreset::Light ? kLight : p == ThemePreset::Dark ? kDark : kHigh;
  for (int i = 0; i < kSurfaceCount; ++i) {
    t.colours_[static_cast<size_t>(i)] = SurfaceColours{Hex(src[i][0]), Hex(src[i][1]), Hex(src[i][2])};
  }
  return t;
}

bool Theme::SetColour(Surface s, const std::string& role, Rgb c) {
  SurfaceColours& sc = colours_[static_cast<size_t>(s)];
  if (role == "background") sc.background = c;
  else if (role == "text") sc.text = c;
  else if (role == "border") sc.border = c;
  else return false;
  return true;
}

std::string Theme::ToText() const {
  std::string s = "theme=" + name_ + "\n";
  for (int i = 0; i < kSurfaceCount; ++i) {
    const SurfaceColours& c = colours_[static_cast<size_t>(i)];
    const Rgb v[3] = {c.background, c.text, c.border};
    for (int r = 0; r < 3; ++r) {
      s += std::string(SurfaceName(static_cast<Surface>(i))) + "." + kRoles[r] + "=" + FormatHexColour(v[r]) + "\n";
    }
  }
  return s;
}

bool Theme::FromText(const std::string& text, Theme& out) {
  Theme t;
  bool have_name = false;
  std::map<std::string, Rgb> seen;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (Trim(line).empty()) continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos) return false;
    const std::string key = Trim(line.substr(0, eq)), val = Trim(line.substr(eq + 1));
    if (key == "theme") {
      if (have_name || val.empty()) return false;
      have_name = true;
      t.name_ = val;
      continue;
    }
    Rgb c;
    if (!ParseHexColour(val, c) || seen.count(key) != 0) return false;
    seen[key] = c;
  }
  if (!have_name) return false;
  size_t used = 0;
  for (int i = 0; i < kSurfaceCount; ++i) {
    for (int r = 0; r < 3; ++r) {
      const auto it = seen.find(std::string(SurfaceName(static_cast<Surface>(i))) + "." + kRoles[r]);
      if (it == seen.end()) return false;
      t.SetColour(static_cast<Surface>(i), kRoles[r], it->second);
      ++used;
    }
  }
  if (used != seen.size()) return false;
  out = t;
  return true;
}

std::vector<Theme::Shortfall> Theme::ContrastShortfalls(double text_ratio, double border_ratio) const {
  std::vector<Shortfall> v;
  for (int i = 0; i < kSurfaceCount; ++i) {
    const SurfaceColours& c = colours_[static_cast<size_t>(i)];
    const double rt = ContrastRatio(c.text, c.background), rb = ContrastRatio(c.border, c.background);
    if (rt < text_ratio) v.push_back({static_cast<Surface>(i), "text", rt, text_ratio});
    if (rb < border_ratio) v.push_back({static_cast<Surface>(i), "border", rb, border_ratio});
  }
  return v;
}

ThemeSwitcher::ThemeSwitcher() : active_(Theme::FromPreset(ThemePreset::Light)) {}

std::vector<Surface> ThemeSwitcher::Replace(const Theme& t) {
  std::vector<Surface> changed;
  for (int i = 0; i < kSurfaceCount; ++i) {
    const SurfaceColours& a = active_.Colours(static_cast<Surface>(i));
    const SurfaceColours& b = t.Colours(static_cast<Surface>(i));
    if (a.background != b.background || a.text != b.text || a.border != b.border) changed.push_back(static_cast<Surface>(i));
  }
  active_ = t;
  return changed;
}

std::vector<Surface> ThemeSwitcher::Select(ThemePreset p) { return Replace(Theme::FromPreset(p)); }

std::vector<Surface> ThemeSwitcher::SelectCustom(const Theme& t) { return Replace(t); }

}  // namespace dino8::kernel::ux
