#include "dino8/kernel/ux_prefs.h"

#include <cctype>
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

bool IsAbsolute(const std::string& p) {
  if (p.size() >= 1 && p[0] == '/') return true;
  if (p.size() >= 2 && p[0] == '\\' && p[1] == '\\') return true;
  if (p.size() >= 3 && std::isalpha(static_cast<unsigned char>(p[0])) && p[1] == ':' && (p[2] == '\\' || p[2] == '/')) return true;
  return false;
}

// Is `p` just a root ("/", "C:\", "C:/")?
bool IsRoot(const std::string& p) { return p == "/" || (p.size() == 3 && p[1] == ':'); }

const char* const kKeys[kLocationKindCount] = {"components", "materials", "styles", "templates", "textures", "watermarks"};
const char* const kNames[kLocationKindCount] = {"Components", "Materials", "Styles", "Templates", "Textures", "Watermarks"};

}  // namespace

const char* LocationKindKey(LocationKind k) { return kKeys[static_cast<size_t>(k)]; }

bool FileLocations::Set(LocationKind k, const std::string& path) {
  std::string p = Trim(path);
  while (p.size() > 1 && (p.back() == '/' || p.back() == '\\') && !IsRoot(p)) p.pop_back();
  if (!IsAbsolute(p)) return false;
  custom_[static_cast<size_t>(k)] = p;
  return true;
}

std::string FileLocations::Folder(LocationKind k) const {
  const std::string& c = custom_[static_cast<size_t>(k)];
  if (!c.empty()) return c;
  return root_ + "/" + kNames[static_cast<size_t>(k)];
}

std::string FileLocations::PathFor(LocationKind k, const std::string& file_name) const {
  if (file_name.empty()) return "";
  const std::string f = Folder(k);
  if (f.back() == '/' || f.back() == '\\') return f + file_name;
  const char sep = (f.find('\\') != std::string::npos && f.find('/') == std::string::npos) ? '\\' : '/';
  return f + sep + file_name;
}

std::string FileLocations::ToText() const {
  std::string s;
  for (int i = 0; i < kLocationKindCount; ++i) {
    if (!custom_[static_cast<size_t>(i)].empty()) s += std::string("location.") + kKeys[i] + "=" + custom_[static_cast<size_t>(i)] + "\n";
  }
  return s;
}

bool FileLocations::FromText(const std::string& text, const std::string& data_root, FileLocations& out) {
  FileLocations f(data_root);
  std::istringstream in(text);
  std::string line;
  bool seen[kLocationKindCount] = {};
  while (std::getline(in, line)) {
    if (Trim(line).empty()) continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos || line.rfind("location.", 0) != 0) return false;
    const std::string key = line.substr(9, eq - 9);
    int idx = -1;
    for (int i = 0; i < kLocationKindCount; ++i) if (key == kKeys[i]) idx = i;
    if (idx < 0 || seen[idx]) return false;
    seen[idx] = true;
    if (!f.Set(static_cast<LocationKind>(idx), line.substr(eq + 1))) return false;
  }
  out = f;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
DisplayColours::DisplayColours() {
  background_ = Rgb{0xF0, 0xF0, 0xF0};
  thick_grid_ = Rgb{0x80, 0x80, 0x80};
  thin_grid_ = Rgb{0xC8, 0xC8, 0xC8};
  locked_ = Rgb{0x96, 0x96, 0x96};
  selection_ = Rgb{0xFF, 0xA5, 0x00};
  grips_ = {Rgb{0x00, 0x00, 0xFF}, Rgb{0xFF, 0x80, 0x00}, Rgb{0xFF, 0x00, 0x00}};
}

bool DisplayColours::SetThickEvery(int n) {
  if (n < 1 || n > 100) return false;
  thick_every_ = n;
  return true;
}

Rgb DisplayColours::GridLineColour(int k) const { return k % thick_every_ == 0 ? thick_grid_ : thin_grid_; }

bool DisplayColours::SetSelectionOpacity(int percent) {
  if (percent < 0 || percent > 100) return false;
  opacity_ = percent;
  return true;
}

Rgb DisplayColours::Highlighted(Rgb object) const {
  if (!translucent_) return selection_;
  auto mix = [this](int sel, int obj) { return static_cast<std::uint8_t>((opacity_ * sel + (100 - opacity_) * obj + 50) / 100); };
  return Rgb{mix(selection_.r, object.r), mix(selection_.g, object.g), mix(selection_.b, object.b)};
}

std::string DisplayColours::ToText() const {
  std::string s;
  s += "colour.background=" + FormatHexColour(background_) + "\n";
  s += "colour.grid_thick=" + FormatHexColour(thick_grid_) + "\n";
  s += "colour.grid_thin=" + FormatHexColour(thin_grid_) + "\n";
  s += "colour.locked=" + FormatHexColour(locked_) + "\n";
  s += "colour.selection=" + FormatHexColour(selection_) + "\n";
  s += "colour.grip_unselected=" + FormatHexColour(grips_[0]) + "\n";
  s += "colour.grip_hover=" + FormatHexColour(grips_[1]) + "\n";
  s += "colour.grip_selected=" + FormatHexColour(grips_[2]) + "\n";
  s += "grid.thick_every=" + std::to_string(thick_every_) + "\n";
  s += std::string("selection.translucent=") + (translucent_ ? "1" : "0") + "\n";
  s += "selection.opacity=" + std::to_string(opacity_) + "\n";
  return s;
}

bool DisplayColours::FromText(const std::string& text, DisplayColours& out) {
  DisplayColours d;
  std::map<std::string, std::string> kv;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (Trim(line).empty()) continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos) return false;
    const std::string k = Trim(line.substr(0, eq));
    if (kv.count(k) != 0) return false;
    kv[k] = Trim(line.substr(eq + 1));
  }
  auto colour = [&kv](const char* key, Rgb& c) {
    const auto it = kv.find(key);
    if (it == kv.end()) return false;
    const bool ok = ParseHexColour(it->second, c);
    kv.erase(it);
    return ok;
  };
  auto integer = [&kv](const char* key, int& v) {
    const auto it = kv.find(key);
    if (it == kv.end() || it->second.empty() || it->second.size() > 9) return false;
    for (char c : it->second) if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    v = std::stoi(it->second);
    kv.erase(it);
    return true;
  };
  int te = 0, tr = 0, op = 0;
  if (!colour("colour.background", d.background_) || !colour("colour.grid_thick", d.thick_grid_) || !colour("colour.grid_thin", d.thin_grid_) ||
      !colour("colour.locked", d.locked_) || !colour("colour.selection", d.selection_) || !colour("colour.grip_unselected", d.grips_[0]) ||
      !colour("colour.grip_hover", d.grips_[1]) || !colour("colour.grip_selected", d.grips_[2]) || !integer("grid.thick_every", te) ||
      !integer("selection.translucent", tr) || !integer("selection.opacity", op)) return false;
  if (!kv.empty() || tr > 1 || !d.SetThickEvery(te) || !d.SetSelectionOpacity(op)) return false;
  d.translucent_ = tr == 1;
  out = d;
  return true;
}

}  // namespace dino8::kernel::ux
