#pragma once

// Preference settings as pure logic (namespace dino8::kernel::ux): default folders for the kinds of library file, and the display colours.

#include <array>
#include <cstdint>
#include <string>

#include "dino8/kernel/ux_theme.h"

namespace dino8::kernel::ux {

// ---------------------------------------------------------------------------------------------------------------------------------
enum class LocationKind { Components, Materials, Styles, Templates, Textures, Watermarks };
constexpr int kLocationKindCount = 6;
const char* LocationKindKey(LocationKind k);   // "components", "materials", "styles", "templates", "textures", "watermarks"

// The folder each kind of file is looked for and saved in by default. Until the user sets one it is "<data root>/<Name>" with the capitalised kind
// name ("/home/u/Dino8/Components"); the data root has no separator at its end. A folder set by the user is an absolute path: it starts with "/", with a
// drive and a separator ("C:\" or "C:/") or with two backslashes; blanks around it are removed and a separator at its end (not the root itself) is dropped.
class FileLocations {
 public:
  explicit FileLocations(const std::string& data_root) : root_(data_root) {}
  // False (unchanged) for a path that is not absolute after trimming.
  bool Set(LocationKind k, const std::string& path);
  void Reset(LocationKind k) { custom_[static_cast<size_t>(k)].clear(); }
  bool IsCustom(LocationKind k) const { return !custom_[static_cast<size_t>(k)].empty(); }
  std::string Folder(LocationKind k) const;
  // Where a file of that kind goes: the folder, one separator, the file name. The separator already used in the folder ('\' if the folder contains a
  // backslash and no slash, else '/'). An empty file name gives "".
  std::string PathFor(LocationKind k, const std::string& file_name) const;
  // One "location.<kind>=<folder>" line per kind that is custom, in the kind order.
  std::string ToText() const;
  // Loads those lines onto a fresh object; false (out untouched) for an unknown kind, a repeated line or a path that is not absolute.
  static bool FromText(const std::string& text, const std::string& data_root, FileLocations& out);

 private:
  std::string root_;
  std::array<std::string, kLocationKindCount> custom_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
enum class GripState { Unselected, Hover, Selected };

class DisplayColours {
 public:
  DisplayColours();
  // Colour of the drawing area behind everything.
  Rgb Background() const { return background_; }
  void SetBackground(Rgb c) { background_ = c; }

  // Grid lines: line k (k = 0 the axis, then 1, 2, ... counted outwards) is drawn in the thick colour when k is a multiple of ThickEvery(), else in the thin one.
  Rgb ThickGridLine() const { return thick_grid_; }
  Rgb ThinGridLine() const { return thin_grid_; }
  void SetThickGridLine(Rgb c) { thick_grid_ = c; }
  void SetThinGridLine(Rgb c) { thin_grid_ = c; }
  int ThickEvery() const { return thick_every_; }
  bool SetThickEvery(int n);            // 1 to 100 inclusive, else refused (false, unchanged)
  Rgb GridLineColour(int k) const;      // k >= 0

  // Objects: a locked object is drawn in the locked colour whatever its own colour is.
  Rgb LockedObject() const { return locked_; }
  void SetLockedObject(Rgb c) { locked_ = c; }
  Rgb ObjectColour(Rgb own, bool locked) const { return locked ? locked_ : own; }

  // Grips (the small handles on a selected object): each state has its own colour; an unselected ("cold") grip is the default state.
  Rgb Grip(GripState s) const { return grips_[static_cast<size_t>(s)]; }
  void SetGrip(GripState s, Rgb c) { grips_[static_cast<size_t>(s)] = c; }

  // Selection highlight: with `translucent` on, the selection colour is laid over the object colour at `opacity` percent (0 to 100):
  // each channel = round((opacity x selection + (100 - opacity) x object) / 100), halves up; with it off the selection colour covers the object.
  bool SelectionTranslucent() const { return translucent_; }
  void SetSelectionTranslucent(bool on) { translucent_ = on; }
  int SelectionOpacity() const { return opacity_; }
  bool SetSelectionOpacity(int percent);   // 0 to 100 inclusive, else refused
  Rgb SelectionColour() const { return selection_; }
  void SetSelectionColour(Rgb c) { selection_ = c; }
  Rgb Highlighted(Rgb object) const;

  // One "colour.<name>=#RRGGBB" line per colour setting plus "grid.thick_every", "selection.translucent" (0/1) and "selection.opacity".
  std::string ToText() const;
  // False (out untouched) if any line is missing, repeated, unknown or invalid.
  static bool FromText(const std::string& text, DisplayColours& out);

 private:
  Rgb background_, thick_grid_, thin_grid_, locked_, selection_;
  std::array<Rgb, 3> grips_;
  int thick_every_ = 5;
  bool translucent_ = false;
  int opacity_ = 50;
};

}  // namespace dino8::kernel::ux
