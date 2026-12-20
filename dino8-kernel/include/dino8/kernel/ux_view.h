#pragma once

// Viewport framing and view switching as pure maths (namespace dino8::kernel::ux), plus the custom length unit and the list filters of the
// interface. View changes never touch model data: every function here takes the model by value or not at all.

#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/types.h"
#include "dino8/kernel/units.h"

namespace dino8::kernel::ux {

// ---------------------------------------------------------------------------------------------------------------------------------
struct Box3 { double min_x, min_y, min_z, max_x, max_y, max_z; };

struct PerspectiveView {
  Point3d eye;
  Point3d target;
  double fov_degrees = 50.0;   // the full angle of view across the narrower side of the picture
};

// Frames a set of boxes: the target becomes the centre of the box that contains them all; the eye moves along its existing viewing direction (target
// - eye, kept as it was) to the distance at which the bounding sphere of that box (radius = half its diagonal) just fits the angle of view:
// d = radius / sin(fov / 2). Refused (nullopt; the caller keeps its view) for no boxes, a box with a minimum above its maximum, a union
// of zero size (radius 0), a field of view outside 0 to 180 degrees (exclusive) or a view whose eye and target coincide.
std::optional<PerspectiveView> FrameBoxes(const PerspectiveView& view, const std::vector<Box3>& boxes);

// The visible rectangle of a perspective view on the plane through the target at right angles to the view: half its height = d tan(fov / 2) with d the
// distance from eye to target; half its width = that times the aspect ratio (width / height of the picture).
struct PlanArea { double centre_x, centre_y, half_width, half_height; };
PlanArea VisibleAreaOnTargetPlane(const PerspectiveView& v, double aspect);

// The plan (top, orthographic) view that shows the same area: centre = target x and y, half sizes = the visible area.
// And back: an eye above the target at the distance that gives the same visible half height with the angle `fov_degrees`.
struct PlanView { double centre_x, centre_y, half_width, half_height; };
PlanView ToPlan(const PerspectiveView& v, double aspect);
PerspectiveView ToPerspective(const PlanView& plan, double target_z, double fov_degrees);

struct ViewToggle {
  bool plan = false;
  PerspectiveView perspective;
  PlanView plan_view{0, 0, 1, 1};
  std::vector<int> selection;   // the same ids whichever view is shown
};
// Switches between the two views of a ViewToggle, the visible area and the selection carried over.
void TogglePlanPerspective(ViewToggle& t, double aspect);

// ---------------------------------------------------------------------------------------------------------------------------------
// A length unit the user defines: a name, an abbreviation and its size in metres.
class CustomUnit {
 public:
  // Refused (nullopt) for a blank name or abbreviation, or a size that is not a finite number above zero.
  static std::optional<CustomUnit> Make(const std::string& name, const std::string& abbreviation, double metres_per_unit);
  const std::string& Name() const { return name_; }
  const std::string& Abbreviation() const { return abbr_; }
  double MetresPerUnit() const { return metres_; }
  double ToMetres(double v) const { return v * metres_; }
  double FromMetres(double m) const { return m / metres_; }
  // A length in this unit as a length in a built-in unit, and back (0 for UnitSystem::None, which has no length).
  double ToUnit(double v, UnitSystem u) const { return MetersPerUnit(u) > 0.0 ? v * metres_ / MetersPerUnit(u) : 0.0; }
  double FromUnit(double v, UnitSystem u) const { return v * MetersPerUnit(u) / metres_; }
  // Text of a value: fixed point with `decimals` digits (0 to 12), a blank and the abbreviation, "12.50 fur".
  std::string Format(double v, int decimals) const;
  // "custom_unit=<name>|<abbreviation>|<metres>" with the size in the shortest form that reads back exactly. A '|' inside a name is not allowed (refused by Make).
  std::string ToText() const;
  static std::optional<CustomUnit> FromText(const std::string& text);

 private:
  std::string name_, abbr_;
  double metres_ = 1.0;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// The names that contain `query` (letter case ignored for ASCII letters; blanks around the query removed), in their order. An empty query keeps all.
std::vector<std::string> FilterNames(const std::vector<std::string>& names, const std::string& query);

// A filter box fed one keystroke at a time: the visible list after each key is exactly FilterNames of the whole list for the text typed so far.
class TypeAheadFilter {
 public:
  explicit TypeAheadFilter(std::vector<std::string> names) : all_(std::move(names)), visible_(all_) {}
  const std::vector<std::string>& Visible() const { return visible_; }
  const std::string& Text() const { return text_; }
  void Type(char c);
  void Backspace();
  void Clear();

 private:
  void Refilter();
  std::vector<std::string> all_, visible_;
  std::string text_;
};

// Recent files matching a search: an entry matches when `query` (case ignored for ASCII letters, blanks around removed) occurs anywhere in its path, the
// file name included; the order of the list is kept. An empty query keeps all.
std::vector<std::string> SearchRecentFiles(const std::vector<std::string>& recent, const std::string& query);

}  // namespace dino8::kernel::ux
